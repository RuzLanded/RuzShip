// Orbital flight of Starship: insertion, work in orbit, deorbit and guided entry.

#include "orbit.h"
#include "aero.h"
#include "anomaly.h"
#include "moon.h"
#include "mars.h"
#include "util.h"
#include "missions.h"

namespace
{
const double RADII[PLANET_COUNT] = {250000.0, 100000.0, 64000.0, 48000.0};
const float HEIGHTS[PLANET_COUNT] = {30000.0f, 22000.0f, 16000.0f, 16000.0f};

const float VAC_BURN = 1.60f;           // propellant per second at full thrust; vacuum engines sip
// From here it holds the entry attitude and steers. Below the other one the landing autopilot has it.
float Top(const Simulation &s) { return EntryTop(s.planet); }
float Handover(const Simulation &s) { return EntryEnd(s.planet); }
const float REACH = 450.0f;             // it can still slide this far to the tower from there
const float NEAR_PAD = 12000.0f;        // coming in, from here on it has its real place on screen
const float HOLD_DRAG = 26.0f;          // braking that a return from the Moon is held at (units/s2)
const float ENTRY_AIR = 0.0073f;        // density at the lowest point the deorbit burn aims for

struct Orb { double y, s, vr, vt; };

Orb Read(const Simulation &s) { return {s.orbY, s.orbS, s.orbVr, s.orbVt}; }

// Angle between the nose and the path. It comes in nose up, at 65 degrees, which gives some lift to
// steer with, and the steeper it falls the flatter it lies in the air. down: angle of the path below level.
float EntryAngle(float down) { return LerpF(1.13f, 1.50f, Smooth01(down / 1.5f)); }

// Acceleration by the air at this height and speed, flying belly first: against the flight, and
// across it. Rolling to one side or the other turns the lift up or down.
struct Belly { double drag, lift; };
Belly EntryAir(const Simulation &s, double y, double vr, double vt)
{
    const double v2 = vr * vr + vt * vt;
    const float rho = aero::Rho(s.planet, (float)y), sound = v2 > 1e6 ? 30.0f : aero::At(s.planet, (float)y).sound / 10.0f;
    const aero::Load l = aero::Shape(aero::SHIP, EntryAngle(atan2f((float)-vr, (float)std::max(vt, 0.01))), (float)sqrt(v2) / sound, 0.8f, 0.8f);
    const double k = 0.5 * aero::RHO0 * 100.0 * aero::SECTION / ShipKg(s) * rho * v2;
    return {k * l.cd, k * l.cl};
}

// One step with a given thrust (radial, along) and, in the air, a share of the lift.
void Step(const Simulation &s, Orb &o, double aR, double aT, double lift, bool air, double h)
{
    const double R = PlanetRadius(s), g = s.gravity;
    auto rate = [&](const Orb &q, Orb &d)
    {
        const double r = R + q.y;
        double ar = q.vt * q.vt / r - g * R * R / (r * r) + aR, at = -q.vr * q.vt / r + aT;
        if (air)
        {
            const double v = sqrt(q.vr * q.vr + q.vt * q.vt);
            if (v > 0.01)
            {
                const Belly b = EntryAir(s, q.y, q.vr, q.vt);
                const double D = b.drag, L = lift * b.lift;
                ar += (-D * q.vr + L * q.vt) / v;
                at += (-D * q.vt - L * q.vr) / v;
            }
        }
        d = {q.vr, q.vt * R / r, ar, at};
    };
    Orb d1, d2;
    rate(o, d1);
    const Orb m = {o.y + d1.y * h * 0.5, o.s + d1.s * h * 0.5, o.vr + d1.vr * h * 0.5, o.vt + d1.vt * h * 0.5};
    rate(m, d2);
    o.y += d2.y * h; o.s += d2.s * h; o.vr += d2.vr * h; o.vt += d2.vt * h;
}

double CircularSpeed(const Simulation &s, double y)
{
    const double R = PlanetRadius(s);
    return sqrt(s.gravity * R * R / (R + y));
}

// Highest and lowest point of the path it is on, as heights.
void Apsides(const Simulation &s, const Orb &o, double &high, double &low)
{
    const double R = PlanetRadius(s), mu = s.gravity * R * R, r = R + o.y;
    const double E = 0.5 * (o.vr * o.vr + o.vt * o.vt) - mu / r, h = r * o.vt;
    if (E >= 0.0) { high = 1e9; low = o.y; return; }
    const double a = -mu / (2.0 * E), e = sqrt(std::max(0.0, 1.0 - h * h / (mu * a)));
    high = a * (1.0 + e) - R;
    low = a * (1.0 - e) - R;
}

// Back from the Moon, or coming in to Mars, it is much faster than an orbit and would bounce out of the air again. Until
// it has slowed down the lift holds it at a height where the drag is bearable.
bool TooFast(const Simulation &s, const Orb &o) { return LongMission(s) && o.vt > 1.05 * CircularSpeed(s, o.y); }
double HoldDown(const Simulation &s, const Orb &o)
{
    const double R = PlanetRadius(s), r = R + o.y, v2 = o.vr * o.vr + o.vt * o.vt;
    const Belly b = EntryAir(s, o.y, o.vr, o.vt);
    const double level = aero::HeightOf(s.planet, (float)(HOLD_DRAG * aero::Rho(s.planet, (float)o.y) / std::max(b.drag, 1e-9)));
    const double want = s.gravity * R * R / (r * r) - o.vt * o.vt / r + 0.030 * (level - o.y) - 0.35 * o.vr;
    (void)v2;
    return std::max(-1.0, std::min(want / std::max(b.lift, 0.01), 1.0));
}

double DeorbitKick(const Simulation &s, const Orb &o)       // speed to lose so that it dips into the air
{
    const double R = PlanetRadius(s), ra = R + o.y, rp = R + aero::HeightOf(s.planet, ENTRY_AIR);
    return std::max(o.vt - sqrt(2.0 * s.gravity * R * R * rp / (ra * (ra + rp))), 1.0);
}

// From the handover to the ground: the landing autopilot glides on, by hand it falls almost straight down.
double Glide(const Simulation &s, const Orb &o)
{
    if (AirOf(s) <= 0.5f) return o.vt * 6.0;
    return s.orbit == ORB_FREE ? o.vt * 4.0 : (double)GLIDE_REACH;
}

double AirStep(const Orb &o) { return std::max(0.10, std::min(35.0 / std::max(fabs(o.vr), 1.0), 0.4)); }

// Flies on without power and with constant lift; returns the ground distance where it arrives.
double Arrival(const Simulation &s, Orb o, double lift)
{
    for (int i = 0; i < 6000 && o.y > Handover(s); ++i)
    {
        const bool air = o.y < Top(s) + 600.0;
        const bool fast = o.y < Top(s) && TooFast(s, o);
        Step(s, o, 0.0, 0.0, fast ? HoldDown(s, o) : (o.y < Top(s) ? lift : 0.0), air, fast ? 0.1 : (air ? AirStep(o) : std::min(2.0, std::max((o.y - Top(s) - 500.0) / std::max(-o.vr, 1.0), 0.2))));
        if (o.y > 200000.0) break;
    }
    return o.s + Glide(s, o);
}

void Enter(Simulation &s, OrbitPhase p) { s.orbit = p; s.orbitT = 0.0f; }

double Wrap(const Simulation &s, double d)
{
    const double C = Circumference(s);
    return d - C * floor(d / C + 0.5);
}

void Attitude(Simulation &s, float want, float dt, float rate = 0.35f)
{
    s.shipPitchTarget = want;
    const float d = want - s.shipPitch;
    s.shipPitch += ClampF(d, -rate * dt * ClampF(fabsf(d) / 0.2f, 0.1f, 1.0f), rate * dt * ClampF(fabsf(d) / 0.2f, 0.1f, 1.0f));
}

// Below the entry: hand the ship to the landing autopilot, near the tower or far from it.
void Land(Simulation &s)
{
    const double miss = DownrangeOf(s);
    const bool reach = fabs(miss + (AirOf(s) > 0.5f ? GLIDE_REACH : 0.0f)) <= REACH;
    const float before = s.shipX;
    s.orbit = ORB_NONE;
    s.orbitDone = true;
    s.shipEntry = 1;
    s.shipSeco = true;
    s.landingMiss = (float)miss;
    s.shipRemote = !reach;                  // flown by hand before, it may still count as far away: that hides the whole base
    if (MarsMission(s) && s.realm == REALM_MARS)
    {
        // There is no tower: it stands on its own legs, at the base or on the open plain.
        s.shipDivert = true;
        s.shipDivertTime = s.missionTime - 100.0f;      // as planned: nothing to announce
        s.shipTargetX = s.shipRemote ? DIVERT_X : 0.0f;
        s.shipX = s.shipRemote ? DIVERT_X : (float)miss;
    }
    else if (reach) s.shipX = (float)miss;
    else
    {
        // It comes down somewhere else on the planet: open water, or a level plain.
        s.shipDivert = true;
        s.shipDivertTime = s.missionTime;
        s.shipTargetX = HasSea(s.planet) ? 1500.0f : DIVERT_X;
        s.shipX = s.shipTargetX;
    }
    s.shipVX = (float)s.orbVt * (s.shipRemote ? 0.4f : 1.0f);
    s.shipShift = s.shipX - before;
}
} // namespace

bool OrbitAvailable(int planet) { return planet != 0; }
double PlanetRadius(int planet) { return RADII[planet]; }
double Circumference(int planet) { return 2.0 * 3.14159265358979 * RADII[planet]; }
float OrbitHeight(int planet) { return HEIGHTS[planet]; }
double DownrangeOf(const Simulation &s) { return Wrap(s, s.orbS); }
void OrbitApsides(const Simulation &s, double &high, double &low) { Apsides(s, Read(s), high, low); }
double PlanetRadius(const Simulation &s) { return s.luna ? MOON_RADIUS : (s.realm == REALM_MARS ? MARS_RADIUS : RADII[s.planet]); }
double Circumference(const Simulation &s) { return 2.0 * 3.14159265358979 * PlanetRadius(s); }
float OrbitHeight(const Simulation &s) { return s.luna ? MOON_ORBIT : HEIGHTS[s.planet]; }
double PredictEntry(const Simulation &s) { return Wrap(s, Arrival(s, Read(s), 0.25)); }
double PredictArrival(const Simulation &s) { return Wrap(s, Arrival(s, Read(s), 0.0)); }
float EntryTop(int planet)
{
    static float y[PLANET_COUNT] = {};
    if (y[planet] <= 0.0f) y[planet] = PLANETS[planet].air > 0.0f ? aero::HeightOf(planet, 1e-7f) : 1.0f;
    return y[planet];
}
float EntryEnd(int planet)
{
    static float y[PLANET_COUNT] = {};
    if (y[planet] <= 0.0f) y[planet] = PLANETS[planet].air > 0.0f ? aero::HeightOf(planet, PLANETS[planet].air > 0.5f ? 0.029f : 0.0125f) : 1.0f;
    return y[planet];
}
float OrbitSpeed(const Simulation &s) { return (float)sqrt(s.orbVr * s.orbVr + s.orbVt * s.orbVt); }

bool PredictPath(const Simulation &s, double y, double along, double up, double fast, bool leaveNow, std::vector<PathPoint> &out)
{
    out.clear();
    Orb o = {y, along, up, fast};
    double lift = 0.0, high, low;
    if (leaveNow) { o.vt -= DeorbitKick(s, o); lift = 0.25; }
    else if (s.orbit == ORB_ENTRY) lift = o.y < Top(s) ? s.entryLift : 0.25;        // what the guidance counts on
    Apsides(s, o, high, low);

    const double R = PlanetRadius(s), mu = s.gravity * R * R, C = Circumference(s);
    const bool closed = high < 40.0 * R;
    if (closed && (low > (AirOf(s) > 0.0f ? Top(s) - 600.0 : 0.0) || high > 5.0 * R))
    {
        // It stays up: the ellipse itself, in steps of the eccentric anomaly. They are finest
        // where the ship is, because that is where the map is looked at from close up.
        const double r = R + o.y, a = R + 0.5 * (high + low), ec = 1.0 - r / a, es = r * o.vr / sqrt(mu * a);
        const double e = std::min(sqrt(ec * ec + es * es), 0.99999), E0 = atan2(es, ec), n = sqrt(mu / (a * a * a)), b = e / (1.0 + sqrt(1.0 - e * e));
        auto angle = [&](double E) { return E + 2.0 * atan2(b * sin(E), 1.0 - b * cos(E)); };
        const int N = 240;
        for (int i = 0; i <= N; ++i)
        {
            const double u = 2.0 * 3.14159265358979 * i / N, E = E0 + u - 0.9 * sin(u), h = a * (1.0 - e * cos(E)) - R;
            const PathPoint p = {(E - E0 - e * (sin(E) - sin(E0))) / n, std::max(h, 0.0), o.s + (angle(E) - angle(E0)) * R * (o.vt < 0.0 ? -1.0 : 1.0), false};
            out.push_back(p);
            if (h < 0.0 && i > 0) return true;
        }
        return false;
    }

    // It comes down, or leaves for good: step by step, braked by the air on the way down.
    const double from = o.s, hop = 2.0 * std::max(o.vr, 0.0) / s.gravity + sqrt(2.0 * std::max(o.y, 1.0) / s.gravity), step = std::min(std::max(hop / 50.0, 0.05), 2.0);
    double t = 0.0;
    int kept = 0;
    bool dipped = false;                    // on the way up nose first the air hardly brakes; skipping off it belly first it does
    for (int i = 0; i < 9000; ++i)
    {
        const bool inside = AirOf(s) > 0.0f && o.y < Top(s) + 600.0, air = inside && (o.vr < 0.0 || dipped);
        dipped = air;
        if (!air || kept++ % 2 == 0) out.push_back({t, std::max(o.y, 0.0), o.s, air});
        if (i > 0 && o.y <= 0.0) return true;
        if (air && o.y < Handover(s))           // from here on it is the landing
        {
            out.push_back({-1.0, 0.0, o.s + Glide(s, o) * std::min(o.y / Handover(s), 1.0), true});
            return true;
        }
        if (fabs(o.s - from) > C || o.y > 5.0 * R) return false;
        const double h = air ? std::min(step, AirStep(o)) : step * std::max(1.0, pow(1.0 + o.y / R, 1.5));
        Step(s, o, 0.0, 0.0, o.y < Top(s) ? (air && TooFast(s, o) ? HoldDown(s, o) : lift) : 0.0, air, h);
        t += h;
    }
    return false;
}

const char *OrbitPhaseName(const Simulation &s)
{
    if (MoonFlight(s)) return MoonPhaseName(s);
    if (MarsFlight(s)) return MarsPhaseName(s);
    switch (s.orbit)
    {
        case ORB_ASCENT: return "ORBITAL BURN";
        case ORB_COAST_UP: return "COASTING UP";
        case ORB_CIRCULARIZE: return "INSERTION BURN";
        case ORB_ARRIVED: return "IN ORBIT";
        case ORB_DEPLOY: return "DEPLOYING";
        case ORB_RENDEZVOUS: return "RENDEZVOUS";
        case ORB_DOCKED: return "REFUELLING";
        case ORB_STATION: return s.aboard ? "CREW ABOARD" : "DOCKED";
        case ORB_UNDOCK: return "UNDOCKING";
        case ORB_WAIT: return "IN ORBIT";
        case ORB_DEORBIT: return "DEORBIT BURN";
        case ORB_FREE: return s.shipHeat > 0.05f ? "RE-ENTRY" : (s.shipThrottleActual > 0.02f ? "POWERED FLIGHT" : (s.orbitLow > Top(s) ? "IN ORBIT" : "COASTING"));
        case ORB_ENTRY: return s.shipHeat > 0.05f ? "RE-ENTRY" : "COASTING DOWN";
        default: return "";
    }
}

int SatellitesOut(const Simulation &s)
{
    if (s.deployTime < 0.0f || s.missionTime < s.deployTime || s.mission != MISSION_STARLINK) return 0;
    return std::min(SATELLITES, 1 + (int)((s.missionTime - s.deployTime) / SAT_INTERVAL));
}

Vector3 SatellitePosition(const Simulation &s, int i, float &age)
{
    age = s.missionTime - s.deployTime - i * SAT_INTERVAL;
    // Out of the slot on the back of the ship (upwards when it flies level), then drifting off.
    const float out = 0.9f * std::min(age, 1.6f) + 0.55f * std::max(age - 1.6f, 0.0f);
    return {2.25f + 0.22f * age * (0.6f + 0.8f * Hash01(i * 7u + 3u)), 0.9f + out, 0.10f * age * (Hash01(i * 5u + 1u) - 0.5f)};
}

void BeginOrbitFlight(Simulation &s)
{
    if (s.mission == MISSION_HOP || s.mission == MISSION_FREE || TestFlight(s) || !OrbitAvailable(s.planet)) return;
    s.orbY = s.shipY; s.orbS = s.shipX; s.orbVr = s.shipVelocity; s.orbVt = s.shipVX;
    s.deployTime = -1.0f;
    Enter(s, ORB_ASCENT);
}

const float SKIP_END = 17.0f;            // seconds before the window: the ship turns round at 14
float SkipLeft(const Simulation &s)
{
    if (s.orbit == ORB_WAIT) return s.windowTime - SKIP_END;
    if (s.orbit != ORB_ENTRY || MoonFlight(s) || MarsFlight(s)) return 0.0f;
    // After the deorbit burn: the fall down to a little above the air.
    const double R = PlanetRadius(s), r = R + s.orbY, h = s.orbY - (Top(s) + 1000.0), v = -s.orbVr;
    if (h <= 0.0) return 0.0f;
    const double g = std::max(s.gravity * R * R / (r * r) - s.orbVt * s.orbVt / r, 0.02);
    return (float)((sqrt(v * v + 2.0 * g * h) - v) / g) - 2.0f;
}
bool CanSkip(const Simulation &s)
{
    return (s.orbit == ORB_WAIT || s.orbit == ORB_ENTRY) && s.autoEntry && (s.orbit == ORB_ENTRY || !s.deorbitNow) && !s.shipCrashed && s.orbitT > 1.0f && SkipLeft(s) > 0.0f &&
           (s.boosterCaught || s.boosterCrashed || s.boosterSplashed);
}
float SkipScale(const Simulation &s, float before, float dt)
{
    const float left = SkipLeft(s);
    return ClampF(1.6f * left + 1.0f, 1.0f, std::min(std::max(before, 1.0f) * expf(3.0f * dt), ClampF(left / 7.0f, 64.0f, 200.0f)));
}

void OrbitAction(Simulation &s)
{
    if (MoonFlight(s)) { MoonAction(s); return; }
    if (MarsFlight(s)) { MarsAction(s); return; }
    if (s.orbit == ORB_ARRIVED) { if (s.orbitT < 900.0f) s.orbitT = 900.0f; }
    else if (s.orbit == ORB_STATION) { if (s.orbitT > 2.0f && !s.aboard) { if (s.beenAboard) s.castOff = true; else s.aboard = true; } }
    else if (s.orbit == ORB_WAIT)
    {
        // Leaving at once would only miss the tower. Who wants that takes the ship into their own hands first.
        if (!s.autoEntry) s.deorbitNow = true;
        else s.rush = !s.rush && CanSkip(s);
    }
    else if (s.orbit == ORB_ENTRY) s.rush = !s.rush && CanSkip(s);
}

void UpdateOrbit(Simulation &s, float dt)
{
    s.orbitT += dt;
    Orb o = Read(s);
    const float aMax = ShipMaxAccel(s, s.shipFuel) * (1.0f - s.shipDeadEngines / 6.0f);
    const float target = OrbitHeight(s), t = s.orbitT;
    const bool fuel = s.shipFuel > 0.0f && !s.shipEngineCutoff;
    float thr = 0.0f, lift = 0.0f;
    double high, low;
    Apsides(s, o, high, low);
    s.orbitHigh = (float)std::min(high, 1e6);
    s.orbitLow = (float)std::max(low, -(double)PlanetRadius(s));

    switch (s.orbit)
    {
        case ORB_ASCENT:
        {
            // Lean over until the path tops out at the height of the orbit.
            const float lean = LerpF(0.30f, 1.30f, Smooth01(t / 16.0f));
            Attitude(s, lean, dt, 0.30f);
            thr = 1.0f;
            if (high >= target) { s.shipSeco = true; Enter(s, ORB_COAST_UP); thr = 0.0f; }
            else if (s.shipFuel < 6.0f) { s.orbitFailed = true; Enter(s, ORB_ENTRY); }
            break;
        }
        case ORB_COAST_UP:
        {
            Attitude(s, 1.50f, dt, 0.20f);
            const double missing = CircularSpeed(s, target) - o.vt;
            const double left = o.vr / std::max(s.gravity * (1.0 - o.vt * o.vt / pow(CircularSpeed(s, o.y), 2.0)), 0.2);
            if (left < 0.5 * missing / aMax || o.vr < 0.0) Enter(s, ORB_CIRCULARIZE);
            break;
        }
        case ORB_CIRCULARIZE:
        {
            const double r = PlanetRadius(s) + o.y, circ = CircularSpeed(s, o.y);
            const double hold = -0.35 * o.vr + s.gravity * pow(PlanetRadius(s) / r, 2.0) - o.vt * o.vt / r;
            const double missing = circ - o.vt;
            thr = ClampF((float)missing / 12.0f, 0.12f, 1.0f);
            const float want = acosf(ClampF((float)hold / (aMax * thr), -0.5f, 0.85f));
            Attitude(s, want, dt, 0.5f);
            if (missing <= 0.05) { thr = 0.0f; Enter(s, ORB_ARRIVED); s.orbitReached = true; }
            else if (s.shipFuel < 6.0f) { thr = 0.0f; s.orbitFailed = true; Enter(s, ORB_ENTRY); }
            break;
        }
        case ORB_ARRIVED:
        {
            Attitude(s, 1.5708f, dt);
            if (t < 8.0f) break;                    // or T
            if (s.mission == MISSION_STARLINK || ScopeMission(s))
            {
                Enter(s, ORB_DEPLOY);
            }
            else
            {
                s.tankerX = 230.0f; s.tankerY = 34.0f; s.tankerVX = s.tankerVY = 0.0f;
                Enter(s, ORB_RENDEZVOUS);
            }
            break;
        }
        case ORB_DEPLOY:
        {
            Attitude(s, 1.5708f, dt);
            const bool stuck = s.shipAnomaly == SHIP_ANOM_DOOR && s.shipAnomalyActive;
            if (ScopeMission(s))
            {
                UpdateScopeBay(s, dt);
                if (stuck ? t > 9.0f : ScopeOver(s)) { s.doorOpen = 0.0f; Enter(s, ORB_WAIT); }
                break;
            }
            const float open = s.deployTime < 0.0f ? 1.0f : (SatellitesOut(s) >= SATELLITES && s.missionTime > s.deployTime + SATELLITES * SAT_INTERVAL + 2.0f ? 0.0f : 1.0f);
            if (stuck) s.doorOpen = std::min(s.doorOpen + 0.3f * dt, 0.16f + 0.02f * sinf(t * 9.0f) * ClampF(3.0f - t, 0.0f, 1.0f));
            else s.doorOpen += ClampF(open - s.doorOpen, -0.35f * dt, 0.35f * dt);
            if (stuck) { if (t > 9.0f) { s.doorOpen = 0.0f; Enter(s, ORB_WAIT); } }
            else if (s.deployTime < 0.0f) { if (s.doorOpen > 0.99f) s.deployTime = s.missionTime + 0.8f; }
            else if (open < 0.5f && s.doorOpen < 0.01f) Enter(s, ORB_WAIT);
            break;
        }
        case ORB_RENDEZVOUS:
        {
            // The tanker, seen from the ship. Thrusters move the ship, so it goes the other way.
            Attitude(s, 1.5708f, dt);
            const float gap = DOCK_ROOM, ex = s.tankerX, ey = s.tankerY - gap;
            float ax, ay;
            if (s.autoEntry)
            {
                // Line up a little above the port first, then close in.
                const bool lined = fabsf(ex) < 1.2f + 0.4f * std::max(ey, 0.0f);
                const float wy = lined ? 0.0f : 7.0f;
                auto speed = [](float d) { const float m = fabsf(d); return (d > 0 ? 1.0f : -1.0f) * std::min(std::max(sqrtf(0.9f * m) - 0.05f, 0.35f * std::min(m, 1.0f)), 11.0f); };
                ax = ClampF(1.6f * (-speed(ex) - s.tankerVX), -1.1f, 1.1f);
                ay = ClampF(1.6f * (-std::min(speed(ey - wy), lined ? 0.7f : 6.0f) - s.tankerVY), -1.1f, 1.1f);
            }
            else
            {
                ax = -1.2f * s.shipSteer; ay = -1.2f * s.shipLift;
                // Close to the port and slow, with the keys released, the ports pull together.
                if (s.shipSteer == 0.0f && s.shipLift == 0.0f && fabsf(ex) < 2.2f && ey > -0.5f && ey < 2.2f && hypotf(s.tankerVX, s.tankerVY) < 1.3f)
                {
                    ax = ClampF(-0.40f * ex - 1.1f * s.tankerVX, -0.8f, 0.8f);
                    ay = ClampF(-0.30f * (fabsf(ex) < 0.4f ? ey : ey - 0.5f) - 1.1f * s.tankerVY, -0.8f, 0.8f);
                }
            }
            s.shipRcsX = -ax; s.shipRcsY = -ay;
            // The hulls cannot pass through each other.
            if (fabsf(ex) < 11.0f && fabsf(ex) > 0.45f && ey < 0.0f && ey > -2.6f) ay += -9.0f * ey - 2.0f * std::min(s.tankerVY, 0.0f);
            // Nor can the ship fly through the big wheel of the station.
            if (StationMission(s) && fabsf(ex + 11.0f) < 7.8f && ey < 4.2f && ey > -9.0f)
            {
                const float side = ex > -11.0f ? 1.0f : -1.0f;
                if (ey > 2.0f) ay += 6.0f * (4.2f - ey) - 2.0f * std::min(s.tankerVY, 0.0f);
                else ax += side * 6.0f * (7.8f - fabsf(ex + 11.0f)) - 2.0f * std::min(s.tankerVX * side, 0.0f) * side;
            }
            s.tankerVX += ax * dt; s.tankerVY += ay * dt;
            s.tankerX += s.tankerVX * dt; s.tankerY += s.tankerVY * dt;
            const float speed = hypotf(s.tankerVX, s.tankerVY);
            if (fabsf(ex) < 0.45f && ey < 0.12f && ey > -0.5f)
            {
                if (speed < 1.3f) { s.dockSpeed = speed; s.shipRcsX = s.shipRcsY = 0.0f; Enter(s, StationMission(s) ? ORB_STATION : ORB_DOCKED); }
                else if (s.tankerVY < 0.0f) { s.tankerVY *= -0.5f; s.tankerY = gap + 0.13f; s.shake = std::max(s.shake, 0.5f); s.dockBumps++; }
            }
            break;
        }
        case ORB_DOCKED:
        {
            Attitude(s, 1.5708f, dt);
            s.shipRcsX = s.shipRcsY = 0.0f;
            if (t < 16.0f)
            {
                s.tankerX += (0.0f - s.tankerX) * std::min(1.5f * dt, 1.0f);
                s.tankerY += (2.75f - s.tankerY) * std::min(1.5f * dt, 1.0f);
                s.tankerVX = s.tankerVY = 0.0f;
                if (t > 2.5f) s.shipFuel = std::min(100.0f, s.shipFuel + 7.5f * dt);
            }
            else                                        // cast off
            {
                s.refuelled = true;
                s.tankerVY = std::min(s.tankerVY + 0.5f * dt, 2.2f);
                s.tankerVX = std::min(s.tankerVX + 0.12f * dt, 0.8f);
                s.tankerX += s.tankerVX * dt; s.tankerY += s.tankerVY * dt;
                if (t > 27.0f) { if (MoonMission(s)) BeginMoonFlight(s); else if (MarsMission(s)) BeginMarsFlight(s); else Enter(s, ORB_WAIT); }
            }
            break;
        }
        case ORB_STATION:
        {
            Attitude(s, 1.5708f, dt);
            s.shipRcsX = s.shipRcsY = 0.0f;
            s.tankerX += (0.0f - s.tankerX) * std::min(1.5f * dt, 1.0f);
            s.tankerY += (DOCK_ROOM - s.tankerY) * std::min(1.5f * dt, 1.0f);
            s.tankerVX = s.tankerVY = 0.0f;
            if (s.aboard) { s.beenAboard = true; break; }                       // takes as long as it takes
            if (s.castOff || (s.autoEntry && !s.beenAboard && t > STATION_STAY)) Enter(s, ORB_UNDOCK);
            break;
        }
        case ORB_UNDOCK:
        {
            Attitude(s, 1.5708f, dt);
            s.undocked = true;
            if (t > 1.5f)
            {
                s.tankerVY = std::min(s.tankerVY + 0.45f * dt, 2.4f);
                s.tankerVX = std::min(s.tankerVX + 0.10f * dt, 0.8f);
                s.shipRcsY = t < 5.0f ? -0.8f : 0.0f;
            }
            s.tankerX += s.tankerVX * dt; s.tankerY += s.tankerVY * dt;
            if (t > 13.0f) Enter(s, ORB_WAIT);
            break;
        }
        case ORB_WAIT:
        {
            if (s.refuelled || s.undocked) { s.tankerX += s.tankerVX * dt; s.tankerY += s.tankerVY * dt; }
            // Where would it come down if it left now? Checked a few times a second.
            s.predictT -= dt;
            if (s.predictT <= 0.0f)
            {
                s.predictT = 0.2f;
                Orb q = o;
                q.vt -= DeorbitKick(s, o);
                const double miss = Wrap(s, Arrival(s, q, 0.25));
                const double ground = o.vt * PlanetRadius(s) / (PlanetRadius(s) + o.y);
                s.landingMiss = (float)miss;
                s.windowTime = (float)((miss > 0.0 ? Circumference(s) - miss : -miss) / std::max(ground, 1.0));
            }
            else s.windowTime = std::max(s.windowTime - dt, 0.0f);
            if (s.rush && !CanSkip(s)) s.rush = false;
            const bool leave = s.deorbitNow || (s.autoEntry && t > 3.0f && s.windowTime < 1.8f);
            Attitude(s, (leave || (s.autoEntry && s.windowTime < 14.0f)) ? -1.5708f : 1.5708f, dt, 0.5f);
            if (leave) { s.deorbitNow = true; if (s.shipPitch < -1.45f) { s.deorbitGoal = (float)DeorbitKick(s, o); Enter(s, ORB_DEORBIT); } }
            break;
        }
        case ORB_DEORBIT:
        {
            Attitude(s, -1.5708f, dt);
            thr = 0.40f;
            if (s.deorbitGoal <= 0.0f || !fuel) { thr = 0.0f; Enter(s, ORB_ENTRY); }
            break;
        }
        case ORB_ENTRY:
        {
            s.shipEntry = 1;
            if (s.rush && !CanSkip(s) && !MoonFlight(s) && !MarsFlight(s)) s.rush = false;
            const float down = atan2f((float)-o.vr, (float)std::max(o.vt, 0.01));       // path angle below level
            const float aoa = EntryAngle(down);
            Attitude(s, o.y < Top(s) + 800.0f ? 1.5708f - aoa + down : 1.2f, dt, 0.35f);
            if (o.y < Top(s))
            {
                // Steer by lift: find the constant amount that ends at the tower.
                s.predictT -= dt;
                if (s.predictT <= 0.0f && o.y > Handover(s) + 80.0f)       // right at the end it no longer matters
                {
                    s.predictT = 0.5f;
                    double lo = -1.0, hi = 1.0;
                    for (int i = 0; i < 9; ++i)
                    {
                        const double mid = 0.5 * (lo + hi);
                        (Wrap(s, Arrival(s, o, mid)) < 0.0 ? lo : hi) = mid;
                    }
                    s.entryLift = (float)(0.5 * (lo + hi));
                    s.landingMiss = (float)Wrap(s, Arrival(s, o, s.entryLift));
                }
                lift = TooFast(s, o) ? (float)HoldDown(s, o) : s.entryLift;
            }
            break;
        }
        default: break;
    }

    if (!fuel) thr = 0.0f;
    s.shipThrottleActual = thr;
    const double push = thr * aMax;
    if (s.orbit == ORB_DEORBIT) s.deorbitGoal -= (float)push * dt;
    s.shipFuel = std::max(0.0f, s.shipFuel - VAC_BURN * ShipBurn(s) * thr * dt);

    const double v0 = sqrt(o.vr * o.vr + o.vt * o.vt);
    const bool air = AirOf(s) > 0.0f && o.y < Top(s) + 600.0 && s.orbit == ORB_ENTRY;
    const Belly belly = air ? EntryAir(s, o.y, o.vr, o.vt) : Belly{0.0, 0.0};
    const float glow = air ? aero::Glow(s.planet, (float)o.y, (float)v0) : 0.0f;
    Step(s, o, push * cosf(s.shipPitch), push * sinf(s.shipPitch), lift, air, dt);
    s.orbY = o.y; s.orbS = o.s; s.orbVr = o.vr; s.orbVt = o.vt;

    s.shipG = (float)sqrt(belly.drag * belly.drag + belly.lift * belly.lift + push * push) / 9.81f;
    {
        const float want = ClampF(glow, 0.0f, 1.0f);
        s.shipHeat += (want - s.shipHeat) * ClampF((want > s.shipHeat ? 2.0f : 0.9f) * dt, 0.0f, 1.0f);
    }

    // What the rest of the game sees: the real height, and a place that stays put once
    // the ship is far from the pad.
    s.shipY = (float)o.y;
    s.shipVelocity = (float)o.vr;
    s.shipVX = (float)o.vt * (1.0f - Smooth01((s.shipY - 1800.0f) / 1400.0f)) * (s.orbit == ORB_ASCENT ? 1.0f : 0.0f);
    s.shipX += s.shipVX * dt;
    s.shipShift = 0.0f;
    if (s.orbit == ORB_ENTRY && AirOf(s) > 0.5f && s.shipY < 7000.0f && fabs(DownrangeOf(s)) < NEAR_PAD)
    {
        const float before = s.shipX;
        s.shipX = (float)DownrangeOf(s);
        s.shipVX = (float)s.orbVt;
        s.shipRemote = false;
        s.shipShift = fabsf(s.shipX - before) > 100.0f ? s.shipX - before : 0.0f;
    }
    {
        const float want = (s.orbit == ORB_ASCENT) ? 1.0f : 0.0f;       // belly towards the planet
        s.shipRoll += ClampF(want - s.shipRoll, -0.35f * dt, 0.35f * dt);
    }

    // The lander for the Moon has nothing to protect it from the heat, and nothing to steer with in the air.
    if (s.orbit == ORB_ENTRY && InLander(s) && (s.shipHeat > 0.45f || (o.y < Handover(s) && o.vr < 0.0)))
    {
        s.shipCrashed = s.shipExplodeEvent = true;
        s.shipThrottleActual = 0.0f;
        s.orbit = ORB_NONE;
        return;
    }
    if (s.orbit == ORB_ENTRY && o.y < Handover(s) && o.vr < 0.0) Land(s);
    if (o.y <= 0.0) { s.shipY = 0.0f; s.shipCrashed = s.shipExplodeEvent = true; s.orbit = ORB_NONE; }
}
