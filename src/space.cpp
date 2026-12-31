// The Earth, the Moon and Mars as whole worlds in the sky (see space.h).

#include "space.h"
#include "moon.h"
#include "mars.h"
#include "ui.h"
#include "orbit.h"
#include "environment.h"
#include "util.h"
#include "raymath.h"

namespace
{
const double TURN = 6.28318530717958648;
const float DEG = DEG2RAD;

double Wrap(double a) { return a - TURN * floor(a / TURN + 0.5); }
// az = to the right of straight into the picture, el = above the horizon
Vector3 Way(float az, float el) { return {sinf(az) * cosf(el), sinf(el), -cosf(az) * cosf(el)}; }

Vector3 Swing(Vector3 a, Vector3 b, float t)        // along the shortest arc
{
    const float c = ClampF(Vector3DotProduct(a, b), -1.0f, 1.0f), w = acosf(c);
    if (w < 1e-4f) return a;
    return Vector3Normalize(Vector3Add(Vector3Scale(a, sinf((1.0f - t) * w)), Vector3Scale(b, sinf(t * w))));
}

// The world the ship is at, or 1 = none: it is on its way round the Sun.
double Measure(const Simulation &s) { return MarsScene(s) ? MARS_RADIUS : (s.luna ? MOON_RADIUS : 64000.0); }
bool Nowhere(const Simulation &s) { return MarsScene(s) && s.realm == REALM_SUN; }

// From where on the globes take over from the painted planet of the usual sky, and the light out there from the light at home.
float Share(const Simulation &s) { return s.luna || Nowhere(s) ? 1.0f : Smooth01(((float)s.orbY - 18000.0f) / 6500.0f); }
float Lit(const Simulation &s) { return s.luna || Nowhere(s) ? 1.0f : Smooth01((float)(log(std::max(s.orbY, 18000.0) / 18000.0) / log(14.0))); }

// Real sizes, but once it is small in the sky a world is drawn a little larger, as the eye sees it.
// On the way to Mars they are smaller than any star: there they stay a dot of light.
const double DOT = 300.0;
double Nearer(double d) { return std::min(d / (1.0 + 1.5 * Smooth01((float)(log(std::max(d, 8.0) / 8.0) / log(12.5)))), DOT); }
double Size(double d) { return asin(std::min(1.0 / d, 1.0)); }         // from its middle to its edge, as an angle

// Height of the eye over the world it is at, in its radii. The painted planet is as big as the real Earth, ten
// times ours: on the way out one turns into the other, by the same share with every doubling of the height.
const double PAINTED = 637100.0, PAINT_FROM = 16000.0, PAINT_TO = 160000.0;
double Above(const Simulation &s, double cameraY)
{
    const double R = Measure(s), real = std::max((s.orbY + cameraY - s.shipY) / R, 0.4 / R);
    if (s.luna) return real;
    const double low = cameraY / PAINTED;
    return low + (real - low) * Smooth01((float)(log(std::max(s.orbY, PAINT_FROM) / PAINT_FROM) / log(PAINT_TO / PAINT_FROM)));
}

// How far the ship has left the ground below it behind: 0 = down is down, 1 = deep space. The bigger the world
// gets in the picture the further it sinks, so that its edge always stays in sight and glides down to the horizon.
float Deep(const Simulation &s)
{
    if (Nowhere(s)) return 1.0f;
    return 1.0f - Smooth01(((float)Size(Nearer(1.0 + Above(s, s.shipY))) / DEG - 4.0f) / (s.luna ? 54.0f : 62.0f));
}

enum Globe { GLOBE_EARTH, GLOBE_MOON, GLOBE_MARS };

// A ball in the direction "to", seen from over the place phi on it (as an angle of the flight, 0 = its site).
BodyLook Ball(Globe w, Vector3 to, double phi, double distance)
{
    BodyLook b;
    b.world = w == GLOBE_MOON ? 4 : (w == GLOBE_MARS ? 1 : 2);
    b.radius = w == GLOBE_MOON ? (float)MOON_RADIUS : (w == GLOBE_MARS ? (float)MARS_RADIUS : 64000.0f);
    // Straight below, its axis points at the viewer. It swings to its place without turning about the line of sight.
    const Vector3 up = Vector3Negate(to);
    b.Z = Vector3Normalize(Vector3RotateByQuaternion({0, 0, 1}, QuaternionFromVector3ToVector3({0, -1, 0}, to)));
    const Vector3 along = Vector3CrossProduct(up, b.Z);
    const float c = (float)cos(phi), n = (float)sin(phi);
    b.X = Vector3Add(Vector3Scale(along, c), Vector3Scale(up, n));
    b.Y = Vector3Subtract(Vector3Scale(up, c), Vector3Scale(along, n));
    b.eye = Vector3Scale(up, (float)distance);
    b.high = (float)(distance - 1.0);
    return b;
}

// Where the two stand in the picture far out: the one behind to the left, the one ahead to the right.
Vector3 Seat(const Simulation &s, Globe w)
{
    const bool home = !MarsMission(s) && s.orbit >= ORB_MOON_ORBIT, ahead = (w != GLOBE_EARTH) != home;
    return ahead ? Way(19.0f * DEG, -6.0f * DEG) : Way(-17.0f * DEG, -19.0f * DEG);
}
// And seen from close to the other one: up in the sky, always on the far side of the scene.
Vector3 InSky(const Heavenly &h)
{
    const float a = (float)Wrap(h.zenith), el = 0.5f * MY_PI - fabsf(a);
    return Way(sinf(a) * 15.0f * DEG, el > 0.0f ? 0.37f * el : el);
}
Vector3 Sun(const Simulation &s)
{
    // Low over the landing site, from the left behind the camera; higher on the other side of the Moon.
    // On the way round the Sun it wanders slowly along the ship.
    const float a = s.luna ? (float)(s.orbS / MOON_RADIUS) : 0.0f, trip = MarsScene(s) && s.marsDue > s.leftEarth ? ClampF((float)((s.clock - s.leftEarth) / (s.marsDue - s.leftEarth)), 0.0f, 1.0f) : 0.0f;
    return Way(MY_PI + 0.80f - 0.45f * sinf(a) - 1.35f * trip, 0.31f + 0.20f * (1.0f - cosf(a)) + 0.18f * sinf(trip * MY_PI));
}
Globe Behind(const Simulation &s) { return MarsMission(s) ? (s.realm == REALM_MARS ? GLOBE_EARTH : GLOBE_MARS) : (s.luna ? GLOBE_EARTH : GLOBE_MOON); }      // the far one of the two
Heavenly See(const Simulation &s, Globe w)
{
    if (w == GLOBE_MOON) return SeeMoon(s);
    if (MarsMission(s)) return SeeWorld(s, w == GLOBE_MARS ? WORLD_MARS : WORLD_EARTH);
    return SeeEarth(s);
}
Vector3 FarWay(const Simulation &s, Globe w) { return Swing(InSky(See(s, w)), Seat(s, w), Deep(s)); }
Globe Here(const Simulation &s) { return MarsScene(s) ? GLOBE_MARS : (s.luna ? GLOBE_MOON : GLOBE_EARTH); }

struct Spot { Vector3 to; float size; };        // place and size in the picture, degrees
Spot Where(const Simulation &s, Globe w)
{
    if (w == Here(s) && !Nowhere(s)) return {Swing({0, -1, 0}, Seat(s, w), Deep(s)), (float)Size(Nearer(1.0 + Above(s, s.shipY))) / DEG};
    const Heavenly h = See(s, w);
    return {FarWay(s, w), (float)Size(Nearer(h.away / h.radius)) / DEG};
}
float Between(Vector3 a, Vector3 b) { return 2.0f * asinf(std::min(0.5f * Vector3Distance(a, b), 1.0f)) / DEG; }

// How much the picture changes from one moment to another. 1 = as much as the eye follows with pleasure in a second.
const float TURN_MOST = 24.0f, GROW_MOST = 19.0f, ROUND_MOST = 70.0f;       // degrees a second
float Moved(const Simulation &a, const Simulation &b)
{
    const bool same = a.luna == b.luna && a.realm == b.realm;
    float most = same && !Nowhere(a) ? (float)(fabs(b.orbS - a.orbS) / Measure(a)) / DEG / ROUND_MOST : 0.0f;          // the ground going by
    if (!space::On(a) || !space::On(b)) return most;
    const Globe near = Here(b), far = Behind(b);
    const Spot n0 = Where(a, near), n1 = Where(b, near), f0 = Where(a, far), f1 = Where(b, far);
    auto change = [&](const Spot &p, const Spot &q) { return hypotf(Between(p.to, q.to) / TURN_MOST, (q.size - p.size) / GROW_MOST) * ClampF(0.5f * std::max(p.size, q.size), 0.0f, 1.0f); };
    most = std::max(most, change(n0, n1));
    const bool behind = Between(n0.to, f0.to) < n0.size - f0.size && Between(n1.to, f1.to) < n1.size - f1.size;        // out of sight
    return behind ? most : std::max(most, change(f0, f1) * (n1.size > 40.0f ? 0.6f : 1.0f));
}
} // namespace

namespace space
{
bool On(const Simulation &s) { return LongMission(s) && s.separated && (s.luna || Nowhere(s) || ((MoonFlight(s) || MarsFlight(s)) && s.orbY > PAINT_FROM)); }

double Pace(const Simulation &s, double want, float dt, double &pace)
{
    double jump = std::min(want, std::max(pace, 1.0) * exp(4.0 * dt) * dt);         // time gathers speed, it does not leap
    for (int i = 0; i < 5; ++i)
    {
        Simulation then = s;
        if (Rush(then, jump) <= 0.0) break;
        const double much = Moved(s, then) / dt;
        if (much <= 1.01) break;
        jump = std::max(jump / much, (double)dt);
    }
    pace = jump / dt;
    return jump;
}

float SiteX(const Simulation &s) { return s.shipX - (float)(MOON_RADIUS * Wrap(s.orbS / MOON_RADIUS)); }
bool SiteInSight(const Simulation &s) { return s.luna && s.orbY < 4000.0 && fabs(MOON_RADIUS * Wrap(s.orbS / MOON_RADIUS)) < 13000.0; }

SceneEnv Light(const Simulation &s, const SceneEnv &usual, float cameraY)
{
    if (!On(s)) return usual;
    const float k = Lit(s), y = (float)s.orbY;
    const Vector3 there = Sun(s), sun = k >= 1.0f ? there : Swing(Vector3Normalize(usual.sunDir), there, k);
    SceneEnv e = BuildSceneEnv(0, cameraY, 0.0f, &sun);
    // The ground lights the ship from below, less and less as it falls behind.
    const float R = (float)Measure(s), big = Nowhere(s) ? 0.0f : R / (R + y), below = std::max(big * big, 0.12f);
    const Vector3 tint = MarsScene(s) ? Vector3{1.10f, 0.78f, 0.58f} : Vector3{0.55f, 0.75f, 1.05f};
    e.ambDown = Vector3Scale(e.ambDown, below);
    if (!s.luna) e.ambDown = {e.ambDown.x * tint.x, e.ambDown.y * tint.y, e.ambDown.z * tint.z};
    e.ambUp = Vector3Scale(e.ambUp, 1.6f);
    if (k >= 1.0f) { e.space = true; return e; }

    // On the way up from the Earth, or falling back to it, or to Mars.
    SceneEnv m = usual;
    auto mix = [&](Vector3 a, Vector3 b) { return Vector3Lerp(a, b, k); };
    m.sunDir = sun;
    m.sunCol = mix(usual.sunCol, e.sunCol); m.sunTint = mix(usual.sunTint, e.sunTint);
    m.ambUp = mix(usual.ambUp, e.ambUp); m.ambDown = mix(usual.ambDown, e.ambDown);
    m.night = LerpF(usual.night, 0.0f, k);
    m.skyHigh = (float)(PAINTED * Above(s, cameraY));
    m.space = Share(s) >= 1.0f;
    return m;
}

void Draw(const Simulation &s, Vector3 camera)
{
    if (!On(s)) return;
    const float deep = Deep(s), dx = camera.x - s.shipX;
    const Vector3 sun = Vector3Normalize(render::Env().sunDir);

    // The far one first: it can go behind the near one. Between the two both are far.
    auto faraway = [&](Globe w)
    {
        const Heavenly h = See(s, w);
        const double phi = Wrap(ShipAngle(s) + h.zenith + 0.5 * TURN - (w == GLOBE_MOON ? SiteAngle(s.clock) : 0.0));
        BodyLook b = Ball(w, FarWay(s, w), phi, Nearer(h.away / h.radius));
        b.sun = sun;
        b.alpha = Share(s);
        render::DrawBody(b);
    };
    faraway(Behind(s));
    if (Nowhere(s)) { faraway(GLOBE_EARTH); return; }

    const double R = Measure(s);
    const double d = Nearer(1.0 + Above(s, camera.y));
    const Globe here = Here(s);
    BodyLook b = Ball(here, Swing({0, -1, 0}, Seat(s, here), deep), s.orbS / R, d);
    // The camera is not where the ship is; close to the ground that shows.
    const float near = (1.0f - deep) / (float)R;
    b.eye = Vector3Add(b.eye, {dx * near, 0.0f, camera.z * near});
    b.high = (float)(d - 1.0 + 0.5 * (double)(dx * dx + camera.z * camera.z) * near * near);
    b.sun = sun;
    b.alpha = Share(s);
    // Low over the landing site the real ground covers it as far as the horizon.
    const double x = fabs(MOON_RADIUS * Wrap(s.orbS / MOON_RADIUS));
    b.plain = s.luna && camera.y < 850.0f && x + sqrt(2.0 * MOON_RADIUS * std::max(camera.y, 0.0f)) < 5000.0;
    render::DrawBody(b);
}

void Names(const Simulation &s, const Camera3D &camera, float alpha)
{
    if (!On(s) || !MarsMission(s) || alpha <= 0.0f) return;
    const Vector3 ahead = Vector3Normalize(Vector3Subtract(camera.target, camera.position));
    auto name = [&](Globe w, const char *text, Color c)
    {
        const Heavenly h = See(s, w);
        const double size = h.away / h.radius;
        const bool near = (w == GLOBE_MARS) == (s.realm == REALM_MARS) && !Nowhere(s);          // that one fills the sky
        const float k = alpha * Share(s) * Smooth01((float)((size - 30.0) / 60.0));
        if (k <= 0.01f) return;
        const Vector3 to = near ? Swing({0, -1, 0}, Seat(s, w), Deep(s)) : FarWay(s, w);
        if (Vector3DotProduct(to, ahead) < 0.2f) return;
        const Vector2 p = GetWorldToScreen(Vector3Add(camera.position, Vector3Scale(to, 1000.0f)), camera);
        const float r = 13.0f;
        SoftRing(p, r, 1.4f, Fade(c, 0.75f * k));
        SoftLine({p.x + r * 0.72f, p.y - r * 0.72f}, {p.x + 26.0f, p.y - 26.0f}, 1.4f, Fade(c, 0.75f * k));
        const double km = h.away / 100.0;
        UiText(text, (int)p.x + 30, (int)p.y - 42, 16, Fade(WHITE, 0.95f * k));
        UiText(km < 995000.0 ? TextFormat("%.0f 000 KM", km / 1000.0) : TextFormat("%.1f MILLION KM", km / 1e6), (int)p.x + 30, (int)p.y - 23, 13, Fade(c, 0.95f * k));
    };
    name(GLOBE_EARTH, "EARTH", {140, 190, 250, 255});
    name(GLOBE_MARS, "MARS", {246, 158, 106, 255});
}
} // namespace space
