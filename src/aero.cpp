// Aerodynamics (see aero.h).

#include "aero.h"
#include "util.h"
#include "orbit.h"

namespace
{
// ---- The air ---------------------------------------------------------------------------------
struct Layer { float from, lapse; };            // geopotential height (m), change of temperature with height (K/m)
struct Sky
{
    float ground, gas, gamma;                   // temperature at the ground (K), gas constant (J/kg K), ratio of specific heats
    const Layer *layers;
    int count;
};
const Layer ISA[] = {{0, -0.0065f}, {11000, 0}, {20000, 0.001f}, {32000, 0.0028f}, {47000, 0}, {51000, -0.0028f}, {71000, -0.002f}, {84852, 0}};
const Layer THIN[] = {{0, -0.0012f}, {22000, -0.0004f}, {60000, 0}};
const Layer SUPER[] = {{0, -0.0072f}, {10000, 0}, {17000, 0.001f}, {27000, 0.0028f}, {40000, 0}, {44000, -0.0028f}, {61000, -0.002f}, {73000, 0}};
const Sky SKIES[PLANET_COUNT] = {{250.0f, 287.05f, 1.40f, nullptr, 0}, {214.0f, 188.9f, 1.29f, THIN, 3}, {288.15f, 287.05f, 1.40f, ISA, 8}, {296.0f, 287.05f, 1.40f, SUPER, 8}};

const int STEPS = 4096;
const float STEP = 4.0f;                        // units between two entries
struct Table
{
    float temp[STEPS + 1], ln[STEPS + 1];       // temperature, and the logarithm of the density
    Table(int planet)
    {
        const Sky &k = SKIES[planet];
        double t = k.ground, h = 0.0, lnRatio = 0.0;            // lnRatio: of the pressure
        const double dh = STEP * 10.0 * aero::AIR_SQUEEZE, fine = dh / 8.0;
        for (int i = 0; i <= STEPS; ++i)
        {
            temp[i] = (float)t;
            ln[i] = (float)(lnRatio + log(k.ground / t) + log(std::max(PLANETS[planet].air, 1e-9f)));
            for (int j = 0; j < 8; ++j)
            {
                float lapse = 0.0f;
                for (int l = 0; l < k.count; ++l) if (h + 0.5 * fine >= k.layers[l].from) lapse = k.layers[l].lapse;
                const double mid = t + 0.5 * fine * lapse;
                lnRatio -= PLANETS[planet].g * fine / (k.gas * mid);
                t += fine * lapse; h += fine;
            }
        }
    }
};
const Table &Of(int planet)
{
    static const Table all[PLANET_COUNT] = {Table(0), Table(1), Table(2), Table(3)};
    return all[planet];
}

// ---- The hulls -------------------------------------------------------------------------------
const float A = aero::SECTION;
const float FORE_FLAPS = 22.0f, FORE_AT = 42.0f, AFT_FLAPS = 44.0f, AFT_AT = 5.0f;     // both of a pair (m2), from the engine end (m)
const float GRID_FINS = 32.0f, GRID_AT = 64.0f;
const float BOOSTER_LENGTH = 71.0f;
const aero::Body BODIES[3] = {
    {123.1f, A * 117.2f, 1069.0f, 59.6f, 51.0f, 0.74f},
    {BOOSTER_LENGTH, A * BOOSTER_LENGTH, 639.0f, 35.5f, 26.0f, 0.67f},
    {52.1f, A * 46.2f, 430.0f, 24.2f, 23.4f, 0.64f},
};
const float RUSH = 10.0f;               // speeds change this much faster than in reality, so turning does as well

struct Point { float at, v; };
template <int N> float Curve(const Point (&p)[N], float x)
{
    if (x <= p[0].at) return p[0].v;
    for (int i = 1; i < N; ++i) if (x < p[i].at) return LerpF(p[i - 1].v, p[i].v, (x - p[i - 1].at) / (p[i].at - p[i - 1].at));
    return p[N - 1].v;
}
// Drag of a cylinder across the flow, by the Mach number across it: highest where that is 1, and
// towards Newton's value for hypersonic flow above.
const Point CROSS[] = {{0.0f, 0.80f}, {0.4f, 0.88f}, {0.7f, 1.12f}, {0.9f, 1.52f}, {1.0f, 1.74f}, {1.2f, 1.72f}, {1.5f, 1.60f}, {2.0f, 1.43f}, {3.0f, 1.35f}, {5.0f, 1.30f}, {8.0f, 1.28f}};
// Drag of the nose of Starship ahead of a long hull.
const Point SLIM[] = {{0.0f, 0.24f}, {0.7f, 0.25f}, {0.9f, 0.34f}, {1.05f, 0.53f}, {1.3f, 0.50f}, {2.0f, 0.38f}, {3.0f, 0.31f}, {5.0f, 0.25f}, {10.0f, 0.22f}};

// Pressure on a blunt end: compressible flow brought to rest, behind a shock wave above Mach 1.
float Stagnation(float m)
{
    if (m < 1.0f) return 1.0f + 0.25f * m * m + 0.025f * m * m * m * m;
    const float k = 1.0f / (m * m);
    return 1.84f - 0.76f * k + 0.166f * k * k + 0.035f * k * k * k;
}
float Suction(float m) { return m < 1.0f ? 0.12f + 0.13f * m * m : 0.25f / m; }        // behind the other end
// The cells of the grid fins choke around the speed of sound: more drag, less grip.
float Choke(float m) { return expf(-powf((m - 1.0f) / 0.28f, 2.0f)); }
float GridDrag(float m) { return 0.15f + 0.22f * Choke(m) + 0.05f * Smooth01((m - 1.0f) / 1.5f); }

float EndDrag(aero::Hull h, float m, bool tail)
{
    const float fins = h == aero::SHIP ? 0.0f : GridDrag(m);
    if (h != aero::BOOSTER && !tail) return Curve(SLIM, m) + 0.5f * fins;
    return 0.68f * Stagnation(m) + Suction(m) + 0.05f + fins;
}
float Crossflow(aero::Hull h, float mn) { return Curve(CROSS, mn) * LerpF(BODIES[h].spread, 1.0f, Smooth01((mn - 0.75f) / 0.45f)); }
// A flap against the wind: a flat plate.
float Plate(float mn, float sn, float cs)
{
    return LerpF(1.30f, 1.75f, Smooth01((mn - 0.6f) / 0.6f)) * sn * sn + 1.3f * sn * cs / std::max(1.0f, 1.2f * mn);
}
float Inertia(aero::Hull h, float mass) { const float l = BODIES[h].length; return mass * l * l / 12.0f; }
}

namespace aero
{
const Body &BodyOf(Hull h) { return BODIES[h]; }

float Rho(int planet, float y)
{
    if (PLANETS[planet].air <= 0.0f) return 0.0f;
    const Table &t = Of(planet);
    const float f = std::max(y, 0.0f) / STEP;
    if (f >= (float)STEPS) return expf(t.ln[STEPS] + (f - STEPS) * (t.ln[STEPS] - t.ln[STEPS - 1]));
    const int i = (int)f;
    return expf(LerpF(t.ln[i], t.ln[i + 1], f - i));
}

Air At(int planet, float y)
{
    const Sky &k = SKIES[planet];
    const Table &t = Of(planet);
    const float f = ClampF(std::max(y, 0.0f) / STEP, 0.0f, STEPS - 0.001f);
    const int i = (int)f;
    Air a;
    a.temp = LerpF(t.temp[i], t.temp[i + 1], f - i);
    a.rho = RHO0 * Rho(planet, y);
    a.press = a.rho * k.gas * a.temp;
    a.sound = sqrtf(k.gamma * k.gas * a.temp);
    return a;
}

float HeightOf(int planet, float rho)
{
    const Table &t = Of(planet);
    const float want = logf(std::max(rho, 1e-30f));
    int lo = 0, hi = STEPS;
    if (want >= t.ln[0]) return 0.0f;
    if (want <= t.ln[STEPS]) return STEPS * STEP + (t.ln[STEPS] - want) / (t.ln[STEPS - 1] - t.ln[STEPS]) * STEP;
    while (hi - lo > 1) { const int m = (lo + hi) / 2; (t.ln[m] > want ? lo : hi) = m; }
    return STEP * (lo + (t.ln[lo] - want) / (t.ln[lo] - t.ln[hi]));
}

// The more propellant is gone, the lighter it is: that is how its thrust pulls harder as it burns off.
float ShipMass(float fuel, int planet) { return (planet == 1 ? 180000.0f : 440000.0f) / (1.0f + 0.5f * (1.0f - ClampF(fuel / 100.0f, 0.0f, 1.0f))); }

Load Shape(Hull h, float alpha, float mach, float fore, float aft)
{
    const Body &b = BODIES[h];
    Load l;
    l.alpha = alpha; l.mach = mach;
    const bool tail = fabsf(alpha) > 0.5f * MY_PI;                 // which end goes first
    const float a = tail ? MY_PI - fabsf(alpha) : fabsf(alpha), sn = sinf(a), cs = cosf(a), mn = mach * sn, side = alpha < 0.0f ? -1.0f : 1.0f;
    // Along the hull.
    l.ca = EndDrag(h, mach, tail) * cs * cs * (tail ? -1.0f : 1.0f);
    // Across it, each part with the place where it acts, from the engine end.
    const float slender = sinf(2.0f * a) * cosf(0.5f * a), cross = Crossflow(h, mn) * b.side / A * sn * sn;
    float n = slender + cross, m = slender * (tail ? b.length - b.volume / A : b.volume / A) + cross * b.middle;
    if (h != SHIP)
    {
        const float grid = GRID_FINS / A * 1.1f * sinf(2.0f * a) * (1.0f - 0.35f * Choke(mach));
        n += grid; m += grid * GRID_AT;
    }
    if (h != BOOSTER)
    {
        const float up = h == STACK ? BOOSTER_LENGTH : 0.0f, plate = Plate(mn, sn, cs) / A, f = FORE_FLAPS * fore * plate, r = AFT_FLAPS * aft * plate;
        n += f + r; m += f * (FORE_AT + up) + r * (AFT_AT + up);
    }
    l.cn = side * n;
    l.cop = n > 1e-4f ? m / n : (tail ? b.length - b.volume / A : b.volume / A);
    l.cd = fabsf(l.ca) * cs + n * sn;
    l.cl = side * (n * cs - fabsf(l.ca) * sn) * (tail ? -1.0f : 1.0f);
    return l;
}

Load On(Hull h, int planet, float mass, float y, float vx, float vy, float rotation, float fore, float aft)
{
    Load l;
    l.mass = mass;
    const float rho = Rho(planet, y), v = sqrtf(vx * vx + vy * vy);
    if (rho <= 0.0f || v < 0.02f) return l;
    const float ux = sinf(rotation), uy = cosf(rotation), nx = uy, ny = -ux;            // nose, and the side with the heat shield
    const float alpha = atan2f(vx * nx + vy * ny, vx * ux + vy * uy);
    const float temp = Of(planet).temp[(int)ClampF(y / STEP, 0.0f, (float)STEPS)], mach = 10.0f * v / sqrtf(SKIES[planet].gamma * SKIES[planet].gas * temp);
    l = Shape(h, alpha, mach, fore, aft);
    l.mass = mass;
    l.q = 0.5f * RHO0 * rho * 100.0f * v * v;
    const float k = l.q * A / mass;
    l.along = -k * l.ca; l.across = -k * l.cn;
    l.ax = l.along * ux + l.across * nx;
    l.ay = l.along * uy + l.across * ny;
    l.drag = -(l.ax * vx + l.ay * vy) / v;
    l.lift = (l.ay * vx - l.ax * vy) / v;
    const Body &b = BODIES[h];
    const float inertia = Inertia(h, mass);
    l.spin = RUSH * mass * l.across * (l.cop - b.cg) / inertia;
    l.damp = sqrtf(RUSH) * 0.5f * RHO0 * rho * 10.0f * v * (2.0f * A * 0.16f + 0.7f * b.side / 12.0f) * b.length * b.length / inertia;
    return l;
}

float EndOn(Hull h, float mass, float mach, bool tailFirst) { return 0.5f * RHO0 * 100.0f * A / mass * EndDrag(h, fabsf(mach), tailFirst); }
float Broadside(Hull h, float mass, float mach) { return 0.5f * RHO0 * 100.0f * A / mass * fabsf(Shape(h, 0.5f * MY_PI, fabsf(mach), 0.8f, 0.8f).cn); }

float Terminal(Hull h, int planet, float g, float mass, float y)
{
    const float rho = Rho(planet, y), sound = At(planet, y).sound / 10.0f;
    if (rho <= 1e-9f) return 1e4f;
    float v = 0.5f * sound;
    for (int i = 0; i < 12; ++i)
    {
        const float m = v / sound, k = h == SHIP ? Broadside(h, mass, m) : EndOn(h, mass, m, true);
        v += 0.6f * (sqrtf(g / (k * rho)) - v);
    }
    return v;
}

float Grip(Hull h, float q)
{
    const Body &b = BODIES[h];
    if (h == SHIP) return RUSH * q * 1.3f * 0.5f * (FORE_FLAPS * (FORE_AT - b.cg) + AFT_FLAPS * (b.cg - AFT_AT)) / Inertia(h, 150000.0f);
    return RUSH * q * 0.9f * GRID_FINS * fabsf(GRID_AT - b.cg) / Inertia(h, h == STACK ? STACK_FULL : BOOSTER_MASS);
}

float Wind(const Simulation &s, float y)
{
    const float w = 3.0f * WindAccel(s.missionTime, y, WindOf(s));
    return w * ClampF(1.0f - y / 3000.0f, 0.0f, 1.0f);
}

Load Now(const Simulation &s, Hull h)
{
    if (s.luna || s.realm == 1 || (h != BOOSTER && LongMission(s) && s.orbY > 1e6)) return Load{};
    if (h == STACK) return On(STACK, s.planet, STACK_FULL * StackMass(s), s.stackY, s.boosterVX - Wind(s, s.stackY), s.stackVelocity, s.boosterRotation, 0.3f, 0.3f);
    if (h == BOOSTER) return On(BOOSTER, s.planet, BOOSTER_MASS * BoosterWeight(s), s.boosterY, s.boosterVX - Wind(s, s.boosterY), s.boosterVelocity, s.boosterRotation);
    const bool far = s.orbit != ORB_NONE;
    const float fore = 0.5f * (cosf(s.flap[2]) + cosf(s.flap[3])), aft = 0.5f * (cosf(s.flap[0]) + cosf(s.flap[1]));
    return On(SHIP, s.planet, ShipMass(s.shipFuel, s.planet), s.shipY, far ? (float)s.orbVt - Wind(s, s.shipY) : s.shipVX, far ? (float)s.orbVr : s.shipVelocity, s.shipPitch, fore, aft);
}

float HeatFlux(int planet, float y, float speed)
{
    const float v = 10.0f * speed;
    return (planet == 1 ? 1.9027e-4f : 1.7415e-4f) * sqrtf(RHO0 * Rho(planet, y) / (0.5f * CALIBRE)) * v * v * v;
}
float WallTemp(int planet, float y, float flux)
{
    const float air = At(planet, y).temp;
    return powf(flux / (0.85f * 5.670e-8f) + air * air * air * air, 0.25f);
}
float Glow(int planet, float y, float speed)
{
    return powf(HeatFlux(planet, y, speed) / 250000.0f, 0.4f) * Smooth01((speed - 95.0f) / 130.0f);
}
}