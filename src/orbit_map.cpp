// The orbit map (see orbit_map.h).
//
// Everything is in planet radii around the centre of the planet, with the launch site on top
// at (0, 1, 0). The flight is flat: it stays in the X/Y plane and goes clockwise, seen from +Z.

#include "orbit_map.h"
#include "orbit.h"
#include "approach.h"
#include "moon.h"
#include "mars.h"
#include "mars_base.h"
#include "renderer.h"
#include "free_flight.h"
#include "environment.h"
#include "weather.h"
#include "shaders.h"
#include "util.h"
#include "ui.h"
#include "raymath.h"

namespace
{
const Color INK = {8, 12, 18, 255}, SHIP_C = {120, 210, 255, 255}, AIR_C = {255, 132, 72, 255}, BOOSTER_C = {255, 196, 96, 255},
            GOOD = {120, 235, 150, 255}, BAD = {255, 96, 84, 255}, SOFT = {168, 182, 198, 255};

struct Craft { bool there = false, flat = false; double y = 0, s = 0, up = 0, fast = 0; float tilt = 0; };
struct Box { Vector2 lo = {1e9f, 1e9f}, hi = {-1e9f, -1e9f}; };

Craft g_ship, g_booster;
std::vector<PathPoint> g_path, g_leave, g_back;       // Starship, Starship after a deorbit burn now, Super Heavy
bool g_down = false;                                  // the path ends on the ground
orbitmap::Facts g_facts;
Vector2 g_apex = {0, 0}, g_low = {0, 0};              // highest and lowest point: ground distance, height
bool g_round = false;                                 // they are far enough apart to tell them from each other

bool g_open = false, g_fresh = true;
float g_shown = 0.0f, g_yaw = 0.0f, g_pitch = 0.0f, g_zoom = 1.0f, g_yawGoal = 0.0f, g_pitchGoal = 0.0f, g_zoomGoal = 1.0f;
Vector2 g_at = {0, 0}, g_size = {1, 1};               // middle and half size of what has to be in the picture
float g_roll = 0.0f;                                  // the picture is turned by this much, clockwise; dies away
Vector2 g_pointer = {-1, -1};

bool g_wide = false;                                  // Earth, Moon and the way between them, in Earth radii
bool g_sun = false;                  // g_sun: wide, but round the Sun: the way to Mars, 100 = as far as the Earth is from it
std::vector<SunPoint> g_way, g_gone;                  // ahead, and flown
std::vector<MoonPoint> g_trip;                        // that way
double g_clock = 0.0;

Shader g_sh{};
bool g_tried = false;
int g_loc[14];

// ---------- where things are ----------
Vector3 Place(double R, double s, double y)
{
    const double a = s / R, r = 1.0 + y / R;
    return {(float)(r * sin(a)), (float)(r * cos(a)), 0.0f};
}

const double EARTH_R = 64000.0, SUN_UNIT = EARTH_ORBIT / 100.0;
Vector3 SunSpot(const SunPoint &p) { return {(float)(p.x / SUN_UNIT), (float)(p.y / SUN_UNIT), 0.0f}; }

bool WideNow(const Simulation &s)
{
    if (MarsFlight(s) && !s.shipCrashed) return s.realm == REALM_SUN || (s.realm == REALM_EARTH ? s.orbY > 700000.0 : s.orbY > 500000.0);
    if (!MoonFlight(s) || s.shipCrashed) return false;
    return s.luna ? s.orbY > 110000.0 : (s.orbY > 250000.0 || (s.orbVr > 0.0 && s.orbitHigh > 250000.0f));
}

Vector3 MoonSpot(double clock) { const double a = MoonAngle(clock), d = MOON_AWAY / EARTH_R; return {(float)(d * sin(a)), (float)(d * cos(a)), 0.0f}; }
Vector3 TripSpot(const MoonPoint &p)
{
    const Vector3 at = {(float)(p.x / EARTH_R), (float)(p.y / EARTH_R), 0.0f};
    return p.luna ? Vector3Add(at, MoonSpot(g_clock + p.t)) : at;
}

// As far as the world it is going to, not what would come after that.
void PlanTrip(const Simulation &s)
{
    g_trip.clear();
    MoonPath(s, g_trip);
    const bool home = s.orbit == ORB_HOMEBOUND || s.orbit == ORB_HOME_BURN;
    for (size_t i = 1; i < g_trip.size(); ++i)
    {
        const MoonPoint &p = g_trip[i], &q = g_trip[i - 1];
        const double d = hypot(p.x, p.y), before = hypot(q.x, q.y);
        if (p.luna == q.luna && p.luna != home && d > before && before < (home ? 8.0 * EARTH_R : 1e9)) { g_trip.resize(i); break; }
    }
}

bool RoundWorld(const Simulation &s) { return FreeMission(s) || (s.mission != MISSION_HOP && !TestFlight(s) && OrbitAvailable(s.planet)); }

Craft ShipNow(const Simulation &s)
{
    Craft c;
    c.there = s.launched && !s.shipCrashed && !s.shipCaught && !s.shipSplashed;
    c.tilt = s.separated ? s.shipPitch : s.boosterRotation;
    if (s.orbit != ORB_NONE) { c.y = s.orbY; c.s = DownrangeOf(s); c.up = s.orbVr; c.fast = s.orbVt; }
    else if (s.separated) { c.flat = true; c.y = s.shipY; c.s = s.shipRemote ? s.landingMiss : PlaceOf(s).x; c.up = s.shipVelocity; c.fast = s.shipVX * PlaceOf(s).c; }
    else { c.flat = !RoundWorld(s); c.y = StackedShipY(s); c.s = s.boosterX; c.up = s.stackVelocity; c.fast = s.boosterVX; }
    return c;
}

Craft BoosterNow(const Simulation &s)
{
    Craft c;
    c.there = s.separated && !s.boosterCrashed && !s.boosterCaught && !s.boosterSplashed;
    c.flat = true;
    c.y = s.boosterY; c.s = s.boosterX; c.up = s.boosterVelocity; c.fast = s.boosterVX; c.tilt = s.boosterRotation;
    return c;
}

// Close to the pad the game flies over level ground.
void Throw(const Simulation &s, const Craft &c, std::vector<PathPoint> &out)
{
    out.clear();
    if (s.swoop && s.shipX < -20.0f && c.y > 60.0 && fabs(c.y - s.shipY) < 1.0)         // round over the sea and back
    {
        const float h = s.shipY - 45.0f;
        for (int i = 0; i <= 60; ++i)
        {
            const float left = s.shipX * (1.0f - i / 60.0f);
            out.push_back({i * 0.5, 45.0 + h * powf(left / s.shipX, 1.0f / SWOOP_BEND), TrackAt(left, s.swoopSize).x, false});
        }
        return;
    }
    const double g = s.gravity, T = (c.up + sqrt(std::max(c.up * c.up + 2.0 * g * std::max(c.y, 0.0), 0.0))) / g;
    for (int i = 0; i <= 60; ++i)
    {
        const double t = T * i / 60.0;
        out.push_back({t, std::max(c.y + c.up * t - 0.5 * g * t * t, 0.0), c.s + c.fast * t, false});
    }
}

void WorkOutFacts(const Simulation &s)
{
    g_facts = orbitmap::Facts{};
    g_round = false;
    const Craft &c = g_ship;
    if (!c.there) return;
    if (c.flat)
    {
        if (c.up <= 0.0) return;
        const double t = c.up / s.gravity;
        g_facts.toHigh = (float)t;
        g_facts.high = (float)(c.y + 0.5 * c.up * t);
        g_apex = {(float)(c.s + c.fast * t), g_facts.high};
        return;
    }
    const double R = PlanetRadius(s), mu = s.gravity * R * R, r = R + c.y, E = 0.5 * (c.up * c.up + c.fast * c.fast) - mu / r;
    if (E > -mu / (80.0 * R)) return;                 // leaving for good, or nearly
    const double a = -mu / (2.0 * E), ec = 1.0 - r / a, es = r * c.up / sqrt(mu * a), e = std::min(sqrt(ec * ec + es * es), 0.99999), E0 = atan2(es, ec);
    const double n = sqrt(mu / (a * a * a)), M = E0 - es, b = e / (1.0 + sqrt(1.0 - e * e)), pi = 3.14159265358979, way = c.fast < 0.0 ? -1.0 : 1.0;
    const double now = E0 + 2.0 * atan2(b * sin(E0), 1.0 - b * cos(E0));            // angle flown since the lowest point
    const double high = a * (1.0 + e) - R, low = a * (1.0 - e) - R;
    g_facts.high = (float)high;
    g_apex = {(float)(c.s + way * (pi - now) * R), (float)high};
    g_low = {(float)(c.s - way * now * R), (float)low};
    if (!g_down) { g_facts.toHigh = (float)((pi - M) / n); g_facts.toLow = (float)((M > 0.0 ? 2.0 * pi - M : -M) / n); g_facts.period = (float)(2.0 * pi / n); }
    else if (c.up > 0.0) g_facts.toHigh = (float)((pi - M) / n);
    g_round = high - low > 150.0;
}

// ---------- what has to be in the picture ----------
void Take(Box &b, Vector2 p) { b.lo = {std::min(b.lo.x, p.x), std::min(b.lo.y, p.y)}; b.hi = {std::max(b.hi.x, p.x), std::max(b.hi.y, p.y)}; }

void Settle(const Box &b, float least, float dt)
{
    const Vector2 at = {0.5f * (b.lo.x + b.hi.x), 0.5f * (b.lo.y + b.hi.y)}, size = {std::max(0.5f * (b.hi.x - b.lo.x), least), std::max(0.5f * (b.hi.y - b.lo.y), least)};
    const float k = g_fresh ? 1.0f : SmoothAlpha(2.2f, dt), before = std::max(g_size.x, g_size.y), goal = std::max(size.x, size.y);
    g_size = {g_size.x * powf(size.x / g_size.x, k), g_size.y * powf(size.y / g_size.y, k)};
    // Zooming a long way in or out, the place it zooms to stays where it is in the picture.
    const float now = std::max(g_size.x, g_size.y), left = g_fresh ? 0.0f : (fabsf(before - goal) > 0.02f * goal ? ClampF((now - goal) / (before - goal), 0.0f, 1.0f) : 1.0f - k);
    g_at = {LerpF(at.x, g_at.x, left), LerpF(at.y, g_at.y, left)};
    g_roll *= g_fresh ? 0.0f : 1.0f - k;
    g_fresh = false;
}

void FrameWide(float dt)
{
    Box b;
    if (g_sun) { const float far = (float)(MARS_ORBIT / SUN_UNIT); Take(b, {-far, -far}); Take(b, {far, far}); Settle(b, 4.0f, dt); return; }
    const Vector3 m = MoonSpot(g_clock);
    Take(b, {-3, -3}); Take(b, {3, 3});
    Take(b, {m.x - 2, m.y - 2}); Take(b, {m.x + 2, m.y + 2});
    for (const MoonPoint &p : g_trip) { const Vector3 q = TripSpot(p); Take(b, {q.x, q.y}); }
    Settle(b, 4.0f, dt);
}

void Frame(const Simulation &s, float dt)
{
    const double R = PlanetRadius(s);
    Box b;
    float reach = 0.0f;                               // how much of the planet the path spans: 1 = show all of it
    auto take = [&](double ground, double y)
    {
        const Vector3 p = Place(R, ground, y);
        Take(b, {p.x, p.y});
        reach = std::max(reach, std::max((float)(fabs(ground) / R) / 0.9f, g_ship.flat ? 0.0f : (float)(y / R) / 0.16f));     // a hop is looked at from close up
    };
    take(0.0, 0.0);
    if (g_ship.there || s.separated) take(g_ship.s, g_ship.y);
    for (const PathPoint &p : g_path) take(p.s, std::min(p.y, 6.0 * R));
    if (g_booster.there) for (const PathPoint &p : g_back) take(p.s, p.y);
    const float all = Smooth01((reach - 0.35f) / 0.65f);
    if (all > 0.0f)
    {
        b.lo = {LerpF(b.lo.x, std::min(b.lo.x, -1.0f), all), LerpF(b.lo.y, std::min(b.lo.y, -1.0f), all)};
        b.hi = {LerpF(b.hi.x, std::max(b.hi.x, 1.0f), all), LerpF(b.hi.y, std::max(b.hi.y, 1.0f), all)};
    }
    Settle(b, (float)(420.0 / R), dt);
}

// From the picture of one world to the one of the whole way, or back: the same piece of space as before, so
// that it can zoom on from there.
void ChangePicture(const Simulation &s, bool wide)
{
    const bool mars = MarsMission(s);
    const SunPoint w = mars ? WorldPlace(s, MarsScene(s) ? WORLD_MARS : WORLD_EARTH, 0.0) : SunPoint{0.0, 0.0, 0.0};
    const Vector3 mid = mars ? SunSpot(w) : (s.luna ? MoonSpot(s.clock) : Vector3{0, 0, 0});
    const float unit = (float)(PlanetRadius(s) / (mars ? SUN_UNIT : EARTH_R)), turn = (float)(mars ? (MarsScene(s) ? s.marsTurn : 0.0) : (s.luna ? SiteAngle(s.clock) : 0.0));
    const float a = wide ? turn : -turn, c = cosf(a), n = sinf(a);
    auto turned = [&](Vector2 p) { return Vector2{p.x * c + p.y * n, p.y * c - p.x * n}; };
    if (wide)
    {
        const Vector2 p = turned(g_at);
        g_at = {mid.x + p.x * unit, mid.y + p.y * unit}; g_size = {g_size.x * unit, g_size.y * unit};
    }
    else
    {
        g_at = turned({(g_at.x - mid.x) / unit, (g_at.y - mid.y) / unit}); g_size = {g_size.x / unit, g_size.y / unit};
    }
    g_roll = (float)remainder(g_roll + a, 2.0 * 3.14159265358979);
}

// ---------- looking at it ----------
struct View
{
    Vector3 P{}, F{}, R{}, U{};
    float tan = 0.3f, half = 100.0f;                  // half = pixels from the middle to the upper edge
    Vector2 mid = {0, 0};
    Rectangle area = {0, 0, 1, 1};
};

View Look(Vector2 at, float span, float yaw, float pitch, Rectangle area, Vector2 mid, float half)
{
    View v;
    const float c = cosf(g_roll), n = sinf(g_roll);
    auto rolled = [&](Vector3 q) { return Vector3{q.x * c + q.y * n, q.y * c - q.x * n, q.z}; };
    const Vector3 level = {cosf(yaw), 0.0f, -sinf(yaw)}, from = {sinf(yaw) * cosf(pitch), sinf(pitch), cosf(yaw) * cosf(pitch)}, back = rolled(from);
    v.R = rolled(level);
    v.U = rolled(Vector3CrossProduct(from, level));
    v.F = Vector3Negate(back);
    // Zoomed in the lens gets longer: the eye itself never comes close to the ground.
    const float away = std::max(span / 0.30f, 3.2f);
    v.tan = span / away;
    v.P = Vector3Add({at.x, at.y, 0.0f}, Vector3Scale(back, away));
    v.area = area; v.mid = mid; v.half = half;
    return v;
}

struct Spot { Vector2 p; bool seen; };

Spot On(const View &v, Vector3 w)
{
    const Vector3 d = Vector3Subtract(w, v.P);
    const float z = std::max(Vector3DotProduct(d, v.F), 0.01f), k = v.half / (z * v.tan), len = Vector3Length(d);
    Spot o;
    o.p = {v.mid.x + Vector3DotProduct(d, v.R) * k, v.mid.y - Vector3DotProduct(d, v.U) * k};
    const Vector3 n = Vector3Scale(d, 1.0f / std::max(len, 1e-6f));
    const float along = -Vector3DotProduct(v.P, n);
    const Vector3 c = Vector3Add(v.P, Vector3Scale(n, along));
    const float b2 = Vector3DotProduct(c, c);
    o.seen = !(b2 < 0.9999f && len > along - sqrtf(1.0f - b2) + 0.004f);              // or is the planet in front of it?
    return o;
}

const Vector3 TRIP_SUN = Vector3Normalize({-0.52f, 0.60f, 0.61f});

void Build()
{
    if (g_tried) return;
    g_tried = true;
    g_sh = LoadShaderFromMemory(nullptr, MAP_FS);
    static const char *NAMES[14] = {"middle", "halfH", "tanF", "camP", "camF", "camR", "camU", "sun", "world", "radius", "groundCol", "atm", "overcast", "time"};
    for (int i = 0; i < 14; ++i) g_loc[i] = GetShaderLocation(g_sh, NAMES[i]);
}

void Globe(const View &v, const Simulation &s, float alpha)
{
    Build();
    if (!IsShaderValid(g_sh)) { DrawRectangleRec(v.area, Fade(INK, alpha)); return; }
    // The sun of the launch site; at night it stands below the horizon there.
    const SkyPreset sky = GetSkyPreset();
    const bool trip = g_wide || s.luna || MarsScene(s);
    const Vector3 sun = trip ? TRIP_SUN : Vector3Normalize(VLerp(sky.sunDir, {0.50f, -0.76f, 0.40f}, Smooth01((sky.night - 0.3f) / 0.5f)));
    static const Vector3 GROUND[PLANET_COUNT + 1] = {{0.47f, 0.46f, 0.44f}, {0.62f, 0.43f, 0.31f}, {0.40f, 0.45f, 0.27f}, {0.30f, 0.44f, 0.36f}, {0.60f, 0.585f, 0.56f}};
    static const float ATM[PLANET_COUNT + 1] = {0.0f, 0.55f, 1.0f, 1.35f, 0.0f};
    const int world = g_wide ? 2 : (s.luna ? 4 : s.planet);
    const Vector2 middle = {v.mid.x, (float)GetRenderHeight() - v.mid.y};
    const float radius = g_wide ? (float)EARTH_R : (float)PlanetRadius(s), grey = trip ? 0.0f : WeatherSkyOvercast(), time = fmodf((float)SceneTime(), 50000.0f);
    SetShaderValue(g_sh, g_loc[0], &middle, SHADER_UNIFORM_VEC2);
    SetShaderValue(g_sh, g_loc[1], &v.half, SHADER_UNIFORM_FLOAT);
    SetShaderValue(g_sh, g_loc[2], &v.tan, SHADER_UNIFORM_FLOAT);
    SetShaderValue(g_sh, g_loc[3], &v.P, SHADER_UNIFORM_VEC3);
    SetShaderValue(g_sh, g_loc[4], &v.F, SHADER_UNIFORM_VEC3);
    SetShaderValue(g_sh, g_loc[5], &v.R, SHADER_UNIFORM_VEC3);
    SetShaderValue(g_sh, g_loc[6], &v.U, SHADER_UNIFORM_VEC3);
    SetShaderValue(g_sh, g_loc[7], &sun, SHADER_UNIFORM_VEC3);
    SetShaderValue(g_sh, g_loc[8], &world, SHADER_UNIFORM_INT);
    SetShaderValue(g_sh, g_loc[9], &radius, SHADER_UNIFORM_FLOAT);
    SetShaderValue(g_sh, g_loc[10], &GROUND[world], SHADER_UNIFORM_VEC3);
    SetShaderValue(g_sh, g_loc[11], &ATM[world], SHADER_UNIFORM_FLOAT);
    SetShaderValue(g_sh, g_loc[12], &grey, SHADER_UNIFORM_FLOAT);
    SetShaderValue(g_sh, g_loc[13], &time, SHADER_UNIFORM_FLOAT);
    BeginShaderMode(g_sh);
    DrawRectangleRec(v.area, Fade(WHITE, alpha));
    EndShaderMode();
}

// ---------- lines with soft edges ----------
struct Bead { Vector2 p; Color c; };

void Strip(const std::vector<Bead> &in, float width)
{
    std::vector<Bead> b;
    b.reserve(in.size());
    for (const Bead &q : in)
        if (b.empty() || fabsf(q.p.x - b.back().p.x) + fabsf(q.p.y - b.back().p.y) > 1.2f) b.push_back(q);
    if (b.size() < 2) return;
    std::vector<Vector2> side(b.size());
    for (size_t i = 0; i < b.size(); ++i)
    {
        const Vector2 d = Vector2Normalize(Vector2Subtract(b[std::min(i + 1, b.size() - 1)].p, b[i ? i - 1 : 0].p));
        side[i] = {-d.y, d.x};
    }
    const float in0 = 0.5f * width - 0.5f, out0 = 0.5f * width + 0.7f, at[4] = {-out0, -in0, in0, out0};
    rlDrawRenderBatchActive();
    rlDisableBackfaceCulling();
    rlBegin(RL_TRIANGLES);
    auto corner = [&](size_t i, int k)
    {
        const Color c = b[i].c;
        rlColor4ub(c.r, c.g, c.b, (k == 1 || k == 2) ? c.a : 0);
        rlVertex2f(b[i].p.x + side[i].x * at[k], b[i].p.y + side[i].y * at[k]);
    };
    for (size_t i = 0; i + 1 < b.size(); ++i)
        for (int k = 0; k < 3; ++k)
        {
            corner(i, k); corner(i + 1, k); corner(i + 1, k + 1);
            corner(i, k); corner(i + 1, k + 1); corner(i, k + 1);
        }
    rlEnd();
    rlDrawRenderBatchActive();
    rlEnableBackfaceCulling();
}

// A path on the map; brightest where the vehicle is now. dash = every so many pieces a gap.
void Trail(const View &v, double R, const std::vector<PathPoint> &path, Color c, float width, float alpha, int dash)
{
    std::vector<Bead> b;
    for (size_t i = 0; i < path.size(); ++i)
    {
        const Spot o = On(v, Place(R, path[i].s, path[i].y));
        const float k = alpha * (1.0f - 0.55f * (float)i / (float)path.size()) * (o.seen ? 1.0f : 0.16f);
        b.push_back({o.p, Fade(path[i].air ? AIR_C : c, k)});
        if (dash && (int)i % (2 * dash) == dash) { Strip(b, width); b.clear(); }
        else if (dash && (int)i % (2 * dash) > dash) b.clear();
    }
    Strip(b, width);
}

void Ring(const View &v, double R, double height, Color c, float width)
{
    std::vector<Bead> b;
    for (int i = 0; i <= 360; ++i)
    {
        const Spot o = On(v, Place(R, 2.0 * 3.14159265358979 * R * i / 360.0, height));
        b.push_back({o.p, Fade(c, (c.a / 255.0f) * (o.seen ? 1.0f : 0.2f))});
        if (i % 5 == 3) { Strip(b, width); b.clear(); }
        else if (i % 5 == 4) b.clear();
    }
}

// ---------- marks and names ----------
void Dot(Vector2 p, float r, Color c)       // round, with a soft edge
{
    DrawCircleGradient({p.x, p.y}, r * 2.6f, Fade(c, 0.38f * c.a / 255.0f), Fade(c, 0.0f));
    DrawCircleV(p, r, c);
}

void Diamond(Vector2 p, float r, Color c)
{
    DrawPoly(p, 4, r + 1.6f, 0.0f, Fade(BLACK, 0.55f * c.a / 255.0f));
    DrawPoly(p, 4, r, 0.0f, c);
}

// An arrowhead that points where the nose does.
void ArrowAt(const View &v, Vector3 at, Vector3 nose, float size, Color col);
void Arrow(const View &v, double R, const Craft &c, float size, Color col)
{
    const double a = c.s / R;
    const float up = cosf(c.tilt), on = sinf(c.tilt);
    ArrowAt(v, Place(R, c.s, c.y), {(float)(sin(a) * up + cos(a) * on), (float)(cos(a) * up - sin(a) * on), 0.0f}, size, col);
}
void ArrowAt(const View &v, Vector3 at, Vector3 nose, float size, Color col)
{
    const Spot o = On(v, at), q = On(v, Vector3Add(at, Vector3Scale(nose, 0.05f * v.tan)));
    Vector2 d = Vector2Subtract(q.p, o.p);
    const float len = Vector2Length(d), full = 0.05f * v.half / std::max(Vector3Distance(at, v.P), 0.01f);        // how long it would be seen from the side
    d = len > 0.01f ? Vector2Scale(d, 1.0f / len) : Vector2{0, -1};
    const float seen = ClampF(len / std::max(full, 0.001f), 0.35f, 1.0f), alpha = o.seen ? 1.0f : 0.35f;           // end on it gets shorter
    const Vector2 n = {-d.y, d.x};
    DrawCircleGradient({o.p.x, o.p.y}, size * 2.4f, Fade(col, 0.45f * alpha), Fade(col, 0.0f));
    auto shape = [&](float k, Color f)
    {
        const Vector2 tip = Vector2Add(o.p, Vector2Scale(d, size * 1.35f * seen + (k - 1.0f) * size * 1.6f)), back = Vector2Subtract(o.p, Vector2Scale(d, size * 0.9f * seen + (k - 1.0f) * size));
        const Vector2 l = Vector2Add(back, Vector2Scale(n, size * 0.80f * k)), r = Vector2Subtract(back, Vector2Scale(n, size * 0.80f * k));
        DrawTriangle(tip, r, l, f); DrawTriangle(tip, l, r, f);
    };
    shape(1.28f, Fade(BLACK, 0.7f * alpha));
    shape(1.0f, Fade(WHITE, alpha));
}

std::vector<Rectangle> g_taken;             // room that names already stand on
std::vector<Rectangle> g_clear;             // and what the readouts need

void Tag(const View &v, Vector2 at, const std::string &name, const std::string &more, Color c)
{
    const float w = (float)std::max(UiMeasure(name.c_str(), 15), more.empty() ? 0 : UiMeasure(more.c_str(), 13)) + 14.0f, h = more.empty() ? 21.0f : 37.0f;
    const Vector2 tries[8] = {{16, -h - 8}, {16, 8}, {-w - 16, -h - 8}, {-w - 16, 8}, {16, -2 * h - 14}, {-w - 16, -2 * h - 14}, {16, h + 14}, {-w - 16, h + 14}};
    Rectangle r = {at.x + tries[0].x, at.y + tries[0].y, w, h};
    for (const Vector2 &t : tries)
    {
        const Rectangle q = {at.x + t.x, at.y + t.y, w, h};
        bool free = q.x > v.area.x + 4 && q.y > v.area.y + 4 && q.x + w < v.area.x + v.area.width - 4 && q.y + h < v.mid.y + v.half;
        for (const Rectangle &o : g_taken) free = free && !CheckCollisionRecs(q, o);
        if (free) { r = q; break; }
    }
    g_taken.push_back(r);
    const bool right = r.x > at.x;
    std::vector<Bead> line = {{at, Fade(c, 0.0f)}, {{(right ? r.x : r.x + w), r.y + 0.5f * h}, Fade(c, 0.8f)}};
    Strip(line, 1.3f);
    DrawRectangleRec(r, Fade(INK, 0.66f));
    DrawRectangleRec({right ? r.x : r.x + w - 2, r.y, 2, h}, c);
    UiText(name.c_str(), (int)r.x + 8, (int)r.y + 3, 15, WHITE);
    if (!more.empty()) UiText(more.c_str(), (int)r.x + 8, (int)r.y + 20, 13, c);
}

std::string Clock(double t)
{
    if (t >= 172800.0) return TextFormat("%.0f DAYS", t / 86400.0);
    const int n = (int)std::max(t, 0.0);
    return n >= 3600 ? TextFormat("%d:%02d:%02d", n / 3600, n / 60 % 60, n % 60) : TextFormat("%d:%02d", n / 60, n % 60);
}
std::string Km(double units) { return fabs(units) >= 1e8 ? TextFormat("%.1f MILLION KM", units / 1e8) : fabs(units) < 995.0 ? TextFormat("%.1f KM", units / 100.0) : TextFormat("%.0f KM", units / 100.0); }

// The way down: is that where it should be going?
Color Verdict(const Simulation &s, double miss)
{
    const double off = fabs(miss);
    if (off < 450.0) return GOOD;
    if (s.orbit == ORB_WAIT) return off < 0.012 * Circumference(s) ? GOOD : SOFT;
    if (s.orbit != ORB_ENTRY) return AIR_C;         // on the way up, or by hand: it is not a miss yet
    return off < 3000.0 ? BOOSTER_C : BAD;
}

double Wrapped(const Simulation &s, double d) { const double C = Circumference(s); return d - C * floor(d / C + 0.5); }

// Earth and Moon, and the way between them.
void WayToMars(const View &v, const Simulation &s, bool big)
{
    g_taken = big ? g_clear : std::vector<Rectangle>{};
    g_clear.clear();
    const Color EARTH_C = {92, 156, 232, 255}, MARS_C = {236, 128, 74, 255}, SUN_C = {255, 220, 140, 255};
    Ring(v, 1.0, 99.0, Fade(EARTH_C, big ? 0.55f : 0.45f), big ? 1.5f : 1.2f);
    Ring(v, 1.0, MARS_ORBIT / SUN_UNIT - 1.0, Fade(MARS_C, big ? 0.60f : 0.50f), big ? 1.5f : 1.2f);

    const Spot sun = On(v, {0, 0, 0});
    DrawCircleGradient({sun.p.x, sun.p.y}, big ? 46.0f : 20.0f, Fade(SUN_C, 0.55f), Fade(SUN_C, 0.0f));
    Dot(sun.p, big ? 8.0f : 4.0f, {255, 246, 214, 255});

    std::vector<Bead> beads;
    for (size_t i = 0; i < g_gone.size(); ++i) beads.push_back({On(v, SunSpot(g_gone[i])).p, Fade(SHIP_C, 0.42f - 0.24f * (float)i / (float)g_gone.size())});
    Strip(beads, big ? 2.2f : 1.6f);
    beads.clear();
    for (size_t i = 0; i < g_way.size(); ++i) beads.push_back({On(v, SunSpot(g_way[i])).p, Fade(SHIP_C, 1.0f - 0.35f * (float)i / (float)g_way.size())});
    Strip(beads, big ? 2.8f : 2.0f);

    const Spot earth = On(v, SunSpot(WorldPlace(s, WORLD_EARTH, 0.0))), mars = On(v, SunSpot(WorldPlace(s, WORLD_MARS, 0.0)));
    Dot(earth.p, big ? 5.5f : 3.6f, EARTH_C);
    Dot(mars.p, big ? 5.0f : 3.4f, MARS_C);
    const double wait = std::max(s.marsDue - s.clock, 0.0);
    const Spot then = On(v, SunSpot(WorldPlace(s, WORLD_MARS, wait)));
    const bool meets = s.realm != REALM_MARS && wait > 86400.0;
    if (meets) DrawRing(then.p, big ? 7.5f : 5.0f, big ? 9.2f : 6.3f, 0.0f, 360.0f, 32, Fade(GOOD, 0.9f));
    if (g_way.size() < 2) return;
    const Vector3 ship = SunSpot(g_way[0]);
    const Spot here = On(v, ship);
    ArrowAt(v, ship, Vector3Normalize(Vector3Subtract(SunSpot(g_way[std::min<size_t>(2, g_way.size() - 1)]), ship)), big ? 9.0f : 6.0f, SHIP_C);
    if (!big) return;

    g_taken.push_back({here.p.x - 12, here.p.y - 12, 24, 24});
    Tag(v, here.p, "RUZSHIP", TextFormat("DAY %d", CruiseDay(s)), SHIP_C);
    if (meets) Tag(v, then.p, "MARS WHEN YOU GET THERE", "IN " + Clock(wait), GOOD);
    Tag(v, mars.p, "MARS", Km(SeeWorld(s, WORLD_MARS).away) + " AWAY", MARS_C);
    Tag(v, earth.p, "EARTH", Km(SeeWorld(s, WORLD_EARTH).away) + " BEHIND", {120, 180, 245, 255});
    Tag(v, sun.p, "SUN", "", SUN_C);
    if (g_pointer.x < 0.0f || g_pointer.y < 0.0f || g_pointer.y >= v.mid.y + v.half) return;
    float best = 16.0f;
    size_t hit = 0;
    for (size_t i = 1; i < g_way.size(); ++i) { const float d = Vector2Distance(beads[i].p, g_pointer); if (d < best) { best = d; hit = i; } }
    if (!hit) return;
    Dot(beads[hit].p, 4.0f, WHITE);
    Tag(v, beads[hit].p, TextFormat("DAY %.0f", CruiseDay(s) + g_way[hit].t / 86400.0), "IN " + Clock(g_way[hit].t), WHITE);
}

void WholeWay(const View &v, const Simulation &s, bool big)
{
    if (g_sun) { WayToMars(v, s, big); return; }
    g_taken = big ? g_clear : std::vector<Rectangle>{};
    g_clear.clear();
    const float w = big ? 2.6f : 1.9f;
    Ring(v, EARTH_R, MOON_AWAY - EARTH_R, Fade(SOFT, big ? 0.34f : 0.30f), big ? 1.4f : 1.1f);

    auto size = [&](Vector3 at, float r) { return r * v.half / (std::max(Vector3DotProduct(Vector3Subtract(at, v.P), v.F), 0.01f) * v.tan); };      // in pixels
    const Spot earth = On(v, {0, 0, 0});
    const float er = size({0, 0, 0}, 1.0f), least = big ? 5.0f : 3.4f;
    if (er < least) Dot(earth.p, least, {92, 156, 232, 255});

    const Vector3 at = MoonSpot(g_clock);
    const Spot moon = On(v, at);
    const float k = (float)(MOON_RADIUS / EARTH_R), mr = size(at, k), leastM = big ? 4.0f : 2.8f;
    if (mr < leastM) { if (moon.seen) Dot(moon.p, leastM, {196, 194, 188, 255}); }
    else
    {
        BodyLook b;
        const double a = SiteAngle(g_clock);
        b.world = 4; b.radius = (float)MOON_RADIUS;
        b.Y = {(float)sin(a), (float)cos(a), 0.0f}; b.X = {(float)cos(a), (float)-sin(a), 0.0f}; b.Z = {0, 0, 1};
        b.eye = Vector3Scale(Vector3Subtract(v.P, at), 1.0f / k);
        b.sun = TRIP_SUN;
        b.high = Vector3Length(b.eye) - 1.0f;
        render::DrawBody(b, v.F, v.R, v.U, v.tan, {v.mid.x, (float)GetRenderHeight() - v.mid.y}, v.half, v.area);
    }

    std::vector<Bead> beads;
    for (size_t i = 0; i < g_trip.size(); ++i)
    {
        const Spot o = On(v, TripSpot(g_trip[i]));
        beads.push_back({o.p, Fade(SHIP_C, (1.0f - 0.5f * (float)i / (float)g_trip.size()) * (o.seen ? 1.0f : 0.2f))});
    }
    Strip(beads, w);
    if (g_trip.size() < 2) return;

    // Where the Moon will be when it gets there.
    const bool meets = g_trip.back().luna && !s.luna && s.orbit != ORB_HOMEBOUND && s.orbit != ORB_HOME_BURN;
    const Spot then = On(v, MoonSpot(g_clock + g_trip.back().t));
    if (meets)
    {
        const float r = std::max(mr, leastM) + 2.0f;
        DrawRing(then.p, r - 0.8f, r + 0.8f, 0.0f, 360.0f, 32, Fade(GOOD, 0.9f));
    }

    const Vector3 ship = TripSpot(g_trip[0]);
    const Spot here = On(v, ship);
    ArrowAt(v, ship, Vector3Normalize(Vector3Subtract(TripSpot(g_trip[1]), ship)), big ? 9.0f : 6.0f, SHIP_C);
    if (!big) return;

    g_taken.push_back({here.p.x - 12, here.p.y - 12, 24, 24});
    Tag(v, here.p, "RUZSHIP", Km(EarthDistance(s) - EARTH_R) + " FROM THE EARTH", SHIP_C);
    if (meets) Tag(v, then.p, "THE MOON WHEN YOU GET THERE", "IN " + Clock(g_trip.back().t), GOOD);
    if (moon.seen) Tag(v, moon.p, "MOON", Km(SeeMoon(s).away - MOON_RADIUS) + " AWAY", SOFT);
    Tag(v, earth.p, "EARTH", !s.luna && !meets && g_trip.size() > 2 && s.orbit == ORB_HOMEBOUND ? "THERE IN " + Clock(g_trip.back().t) : std::string(), {120, 180, 245, 255});

    if (g_pointer.x >= 0.0f && g_pointer.y >= 0.0f && g_pointer.y < v.mid.y + v.half)
    {
        float best = 16.0f;
        size_t hit = 0;
        for (size_t i = 1; i < g_trip.size(); ++i)
        {
            const float d = Vector2Distance(beads[i].p, g_pointer);
            if (d < best) { best = d; hit = i; }
        }
        if (hit)
        {
            const MoonPoint &p = g_trip[hit];
            Dot(beads[hit].p, 4.0f, WHITE);
            Tag(v, beads[hit].p, Km(hypot(p.x, p.y) - (p.luna ? MOON_RADIUS : EARTH_R)) + (p.luna ? " FROM THE MOON" : " FROM THE EARTH"), "IN " + Clock(p.t), WHITE);
        }
    }
}

// On an orbit: the place of the next burn.
bool NextBurn(const Simulation &s, const View &v, Spot &at, double &wait)
{
    if (s.orbit != ORB_MOON_WAIT && s.orbit != ORB_MOON_ORBIT && s.orbit != ORB_MOON_DOWN && s.orbit != ORB_HOME_WAIT && s.orbit != ORB_MOON_UP && s.orbit != ORB_MARS_WAIT) return false;
    wait = ToNextEvent(s);
    if (wait <= 0.0 || wait > 9e5 || g_path.size() < 3 || g_path.back().t <= 0.0) return false;
    const double once = g_path.back().t, t = fmod(wait, once), R = PlanetRadius(s);
    for (size_t i = 1; i < g_path.size(); ++i)
        if (g_path[i].t >= t)
        {
            const PathPoint &a = g_path[i - 1], &b = g_path[i];
            const double u = (t - a.t) / std::max(b.t - a.t, 1e-6);
            at = On(v, Place(R, a.s + (b.s - a.s) * u, a.y + (b.y - a.y) * u));
            return true;
        }
    return false;
}

void Everything(const View &v, const Simulation &s, bool big)
{
    if (g_wide) { WholeWay(v, s, big); return; }
    const double R = PlanetRadius(s);
    const float w = big ? 2.6f : 1.9f;
    g_taken = big ? g_clear : std::vector<Rectangle>{};
    g_clear.clear();

    // The height an orbit is flown at, until there is one.
    if (RoundWorld(s) && !s.orbitReached && !s.orbitDone && !s.orbitFailed) Ring(v, R, OrbitHeight(s), Fade(SOFT, big ? 0.50f : 0.42f), big ? 1.5f : 1.2f);

    if (g_booster.there) Trail(v, R, g_back, BOOSTER_C, w * 0.8f, 0.85f, 0);
    if (!g_leave.empty()) Trail(v, R, g_leave, AIR_C, w * 0.75f, 0.80f, 4);
    if (g_ship.there) Trail(v, R, g_path, SHIP_C, w, 1.0f, 0);

    // The tower.
    const Vector3 up = {0.0f, 1.0f, 0.0f};
    const Spot foot = On(v, up);
    const float k0 = foot.seen ? 1.0f : 0.3f;
    {
        const Spot q = On(v, {0.0f, 1.0f + 0.1f * v.tan, 0.0f});
        Vector2 d = Vector2Subtract(q.p, foot.p);
        d = Vector2Length(d) > 0.01f ? Vector2Normalize(d) : Vector2{0, -1};
        const Vector2 top = Vector2Add(foot.p, Vector2Scale(d, big ? 15.0f : 9.0f));
        Strip({{foot.p, Fade(GOOD, k0)}, {top, Fade(GOOD, k0)}}, big ? 3.0f : 2.4f);
        DrawCircleV(top, big ? 3.6f : 2.6f, Fade(GOOD, k0));
    }

    // Where it comes down. Not on a hop: the autopilot steers all the way to the tower.
    const std::vector<PathPoint> &way = g_leave.empty() ? g_path : g_leave;
    const bool lands = g_ship.there && way.size() > 1 && (g_down || !g_leave.empty()) && !g_ship.flat && !NearMoonGround(s);
    Spot hit{};
    double miss = 0.0;
    if (lands)
    {
        miss = Wrapped(s, way.back().s);
        hit = On(v, Place(R, way.back().s, 0.0));
        const Color c = Fade(Verdict(s, miss), hit.seen ? 1.0f : 0.35f);
        const float a = big ? 6.0f : 4.0f;
        Strip({{{hit.p.x - a, hit.p.y - a}, c}, {{hit.p.x + a, hit.p.y + a}, c}}, big ? 2.6f : 2.0f);
        Strip({{{hit.p.x - a, hit.p.y + a}, c}, {{hit.p.x + a, hit.p.y - a}, c}}, big ? 2.6f : 2.0f);
    }

    const bool top = g_ship.there && g_facts.toHigh >= 0.0f && (g_ship.flat || g_round) && g_facts.high < 40.0f * (float)R, low = g_ship.there && g_facts.toLow >= 0.0f && g_round;
    const Spot ap = top ? On(v, Place(R, g_apex.x, g_apex.y)) : Spot{}, pe = low ? On(v, Place(R, g_low.x, g_low.y)) : Spot{};
    if (top) Diamond(ap.p, big ? 6.0f : 4.0f, Fade(SHIP_C, ap.seen ? 1.0f : 0.35f));
    if (low) Diamond(pe.p, big ? 6.0f : 4.0f, Fade(SHIP_C, pe.seen ? 1.0f : 0.35f));

    Spot burn{};
    double wait = 0.0;
    const bool burns = g_ship.there && NextBurn(s, v, burn, wait);
    if (burns) Diamond(burn.p, big ? 7.0f : 4.6f, Fade(BOOSTER_C, burn.seen ? 1.0f : 0.35f));

    Spot back{};
    if (g_booster.there)
    {
        back = On(v, Place(R, g_booster.s, g_booster.y));
        Dot(back.p, big ? 4.5f : 3.0f, Fade(BOOSTER_C, back.seen ? 1.0f : 0.35f));
    }
    Spot ship{};
    if (g_ship.there)
    {
        Arrow(v, R, g_ship, big ? 9.0f : 6.0f, SHIP_C);
        ship = On(v, Place(R, g_ship.s, g_ship.y));
    }
    else if (s.shipCrashed)
    {
        ship = On(v, Place(R, g_ship.s, std::max(g_ship.y, 0.0)));
        Dot(ship.p, big ? 4.5f : 3.0f, BAD);
    }

    if (!big)
    {
        auto letter = [&](Vector2 p, const char *t)
        {
            const int x = (int)ClampF(p.x + 7.0f, v.area.x + 3.0f, v.area.x + v.area.width - 18.0f), y = (int)ClampF(p.y - 15.0f, v.area.y + 2.0f, v.area.y + v.area.height - 14.0f);
            UiText(t, x + 1, y + 1, 12, Fade(BLACK, 0.8f));
            UiText(t, x, y, 12, SHIP_C);
        };
        if (top) letter(ap.p, "AP");
        if (low) letter(pe.p, "PE");
        return;
    }

    // Names last, the most important first: they keep out of each other's way.
    g_taken.push_back({ship.p.x - 12, ship.p.y - 12, 24, 24});
    if (burns) Tag(v, burn.p, NextName(s), "IN " + Clock(wait), BOOSTER_C);
    if (top) Tag(v, ap.p, "AP  " + Km(g_facts.high), "IN " + Clock(g_facts.toHigh), SHIP_C);
    if (low) Tag(v, pe.p, "PE  " + Km(g_low.y), "IN " + Clock(g_facts.toLow), SHIP_C);
    if (lands && g_ship.y > 60.0)
    {
        const std::string place = MarsScene(s) ? "THE BASE" : s.luna ? "THE SITE" : "THE TOWER", off = fabs(miss) < 450.0 ? "AT " + place : Km(fabs(miss)) + (miss > 0.0 ? " PAST " : " SHORT OF ") + place;
        Tag(v, hit.p, g_leave.empty() ? "COMES DOWN HERE" : "LANDS HERE IF IT LEAVES NOW", off, Verdict(s, miss));
    }
    if (g_ship.there) Tag(v, ship.p, s.separated ? "RUZSHIP" : "RUZSHIP AND BIG RUZ", Km(g_ship.y) + " UP", SHIP_C);
    else if (s.shipCrashed) Tag(v, ship.p, "RUZSHIP LOST", "", BAD);
    if (g_booster.there) Tag(v, back.p, "BIG RUZ", Km(g_booster.y) + " UP", BOOSTER_C);
    if (foot.seen) Tag(v, foot.p, MarsScene(s) ? "THE BASE" : s.luna ? "LANDING SITE" : "TOWER", "", GOOD);

    // Point at the path to read it off.
    if (g_ship.there && g_pointer.x >= 0.0f && g_pointer.y >= 0.0f && g_pointer.y < v.mid.y + v.half)
    {
        const Vector2 m = g_pointer;
        float best = 16.0f;
        size_t at = 0;
        for (size_t i = 1; i < g_path.size(); ++i)
        {
            if (g_path[i].t < 0.0) continue;
            const Spot o = On(v, Place(R, g_path[i].s, g_path[i].y));
            const float d = Vector2Distance(o.p, m);
            if (o.seen && d < best) { best = d; at = i; }
        }
        if (at)
        {
            const Spot o = On(v, Place(R, g_path[at].s, g_path[at].y));
            Dot(o.p, 4.0f, WHITE);
            Tag(v, o.p, Km(g_path[at].y) + " UP", "IN " + Clock(g_path[at].t), WHITE);
        }
    }
}
} // namespace

namespace orbitmap
{
void Prepare() { Build(); }
void Reset()
{
    g_open = false;
    g_shown = 0.0f;
    g_fresh = true;
    g_path.clear(); g_leave.clear(); g_back.clear();
    g_ship = g_booster = Craft{};
    g_facts = Facts{};
    g_trip.clear(); g_way.clear(); g_gone.clear();
    g_wide = g_sun = false;
    g_roll = 0.0f;
}

bool Wide() { return g_wide; }

void Open(bool on)
{
    if (on && !g_open) { g_yaw = g_yawGoal = 0.0f; g_pitch = g_pitchGoal = 0.0f; g_zoom = g_zoomGoal = 1.0f; }
    g_open = on;
}

bool IsOpen() { return g_open; }
bool Covers() { return g_open && g_shown >= 1.0f; }

bool Worthwhile(const Simulation &s)
{
    if (!s.launched || s.challenge != CHALLENGE_NONE || OnMoon(s) || OnMars(s)) return false;
    return g_booster.there || (g_ship.there && (g_ship.y > 160.0 || s.orbit != ORB_NONE));
}

const Facts &Now() { return g_facts; }
void KeepClear(Rectangle r) { if (g_clear.size() < 16) g_clear.push_back(r); }

void Update(const Simulation &s, const Hand &hand, float dt)
{
    if (!s.launched) { if (g_open || !g_fresh) Reset(); return; }

    g_ship = ShipNow(s);
    g_booster = BoosterNow(s);
    g_path.clear(); g_leave.clear(); g_back.clear();
    g_down = false;
    const bool wide = WideNow(s);
    if (wide != g_wide) { if (!g_fresh) ChangePicture(s, wide); g_wide = wide; }
    g_sun = wide && MarsMission(s);
    g_clock = s.clock;
    if (g_sun)
    {
        MarsPath(s, g_way);
        MarsTrail(s, g_gone);
        g_facts = Facts{};
        FrameWide(dt);
    }
    else if (wide)
    {
        PlanTrip(s);
        g_facts = Facts{};
        FrameWide(dt);
    }
    else if (g_ship.there)
    {
        if (g_ship.flat) { Throw(s, g_ship, g_path); g_down = true; }
        else g_down = PredictPath(s, g_ship.y, g_ship.s, g_ship.up, g_ship.fast, false, g_path);
        if (s.orbit == ORB_WAIT) PredictPath(s, g_ship.y, g_ship.s, g_ship.up, g_ship.fast, true, g_leave);
    }
    if (g_booster.there) Throw(s, g_booster, g_back);
    if (!wide)
    {
        WorkOutFacts(s);
        g_facts.miss = g_down && !g_path.empty() ? (float)Wrapped(s, g_path.back().s) : s.landingMiss;
        Frame(s, dt);
    }

    g_pointer = hand.pointer;
    g_shown = ClampF(g_shown + (g_open ? 5.0f : -5.0f) * dt, 0.0f, 1.0f);
    if (hand.reset) { g_yawGoal = g_pitchGoal = 0.0f; g_zoomGoal = 1.0f; }
    g_yawGoal -= hand.turn.x;
    g_pitchGoal = ClampF(g_pitchGoal + hand.turn.y, -1.45f, 1.45f);
    if (g_yawGoal > MY_PI) { g_yawGoal -= 2.0f * MY_PI; g_yaw -= 2.0f * MY_PI; }
    if (g_yawGoal < -MY_PI) { g_yawGoal += 2.0f * MY_PI; g_yaw += 2.0f * MY_PI; }
    const float span = std::max(g_size.x, g_size.y);
    g_zoomGoal = ClampF(g_zoomGoal * expf(-0.16f * hand.zoom), std::min((g_sun ? 5.0f : g_wide ? 0.8f : (float)(260.0 / PlanetRadius(s))) / span, 1.0f), std::max((g_sun ? 330.0f : g_wide ? 130.0f : 7.0f) / span, 1.0f));
    const float k = SmoothAlpha(12.0f, dt);
    g_yaw = LerpF(g_yaw, g_yawGoal, k); g_pitch = LerpF(g_pitch, g_pitchGoal, k); g_zoom = g_zoom * powf(g_zoomGoal / g_zoom, k);
}

void DrawSmall(const Simulation &s, Rectangle area)
{
    const float half = area.height * 0.5f, span = std::max(g_size.y, g_size.x * area.height / area.width) * 1.24f;
    const View v = Look(g_at, span, 0.0f, 0.0f, area, {area.x + area.width * 0.5f, area.y + half}, half);
    BeginScissorMode((int)area.x, (int)area.y, (int)area.width, (int)area.height);
    Globe(v, s, 1.0f);
    Everything(v, s, false);
    EndScissorMode();
}

void DrawBig(const Simulation &s, int sw, int sh, int below)
{
    if (g_shown <= 0.0f) return;
    const Rectangle area = {0, 0, (float)sw, (float)sh};
    const float room = (float)std::max(sh - below, sh / 3), half = room * 0.5f;
    const float span = std::max(g_size.y, g_size.x * room / sw) * 1.22f * g_zoom;
    // Closer in it moves over to Starship, further out to the middle of the planet.
    const Vector3 ship = g_sun ? (g_way.empty() ? Vector3{} : SunSpot(g_way[0])) : g_wide && !g_trip.empty() ? TripSpot(g_trip[0]) : Place(PlanetRadius(s), g_ship.s, g_ship.y);
    const float near = 1.0f - std::min(g_zoom, 1.0f), far = Smooth01((g_zoom - 1.0f) / 2.5f);
    const Vector2 at = {LerpF(LerpF(g_at.x, ship.x, near), 0.0f, far), LerpF(LerpF(g_at.y, ship.y, near), 0.0f, far)};
    const View v = Look(at, span, g_yaw, g_pitch, area, {sw * 0.5f, half}, half);
    Globe(v, s, g_shown);
    if (g_shown > 0.6f) Everything(v, s, true);
}

void Unload()
{
    if (g_tried && IsShaderValid(g_sh)) UnloadShader(g_sh);
    g_tried = false;
}
}
