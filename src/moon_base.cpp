// The landing site on the Moon (see moon_base.h).
//
// Like the people of Starbase everything follows from the clock alone, so replays just work.

#include "moon_base.h"
#include "moon.h"
#include "mars.h"
#include "crew.h"
#include "geo.h"
#include "renderer.h"
#include "util.h"
#include "raymath.h"

namespace
{
const Color METAL_C = {176, 180, 186, 255}, DARK = {46, 50, 56, 255}, WHITE_C = {226, 228, 230, 255}, FOIL = {196, 150, 58, 255};

struct Frame
{
    Frame() { rlPushMatrix(); }
    ~Frame() { rlPopMatrix(); }
};

float Since(const Simulation &s) { return s.landClock >= 0.0 ? (float)(s.clock - s.landClock) : -1.0f; }
float Called(const Simulation &s) { return s.boardClock >= 0.0 ? (float)(s.boardClock - s.landClock) : -1.0f; }
float Gone(const Simulation &s) { return s.orbit == ORB_MOON_LIFTOFF ? s.orbitT : (s.orbit > ORB_MOON_LIFTOFF ? 99.0f : -1.0f); }

} // namespace

void DrawLeg(float a, float k)
{
    // Folded up along the hull it swings out and down about a hinge above the engines.
    const float c = cosf(a), n = sinf(a), turn = LerpF(84.0f, -44.5f, k) * DEG2RAD, len = 1.77f;
    auto at = [&](float r, float y) { return Vector3{r * c, y, r * n}; };
    const float hr = 1.05f, hy = 0.29f, fr = hr + len * cosf(turn), fy = hy + len * sinf(turn);
    const Vector3 foot = at(fr, fy + 0.10f), hinge = at(hr, hy), slide = at(1.06f, LerpF(2.7f, 1.85f, k)), knee = at(hr + 0.62f * len * cosf(turn), hy + 0.62f * len * sinf(turn));
    geo::CylinderEx(hinge, foot, 0.115f, 0.075f, 10, METAL_C);
    geo::CylinderEx(slide, knee, 0.065f, 0.050f, 8, WHITE_C);
    for (int i = -1; i <= 1; i += 2)       // braces to both sides
        geo::CylinderEx({1.05f * cosf(a + 0.36f * i), 0.32f, 1.05f * sinf(a + 0.36f * i)}, knee, 0.040f, 0.040f, 6, METAL_C);
    geo::SphereEx(hinge, 0.14f, 6, 10, DARK);
    Frame f;
    rlTranslatef(foot.x, foot.y - 0.10f, foot.z);
    const float fold = 0.45f + 0.55f * Smooth01(k * 2.5f);      // the foot turns flat only once it is out
    rlScalef(fold, fold, fold);
    const Vector2 rim[5] = {{0.24f, 0.0f}, {0.40f, 0.045f}, {0.40f, 0.075f}, {0.12f, 0.13f}, {0.001f, 0.16f}};
    geo::Lathe({0, 0, 0}, rim, 5, 16, FOIL);
}

float LegsOut(const Simulation &s)
{
    switch (s.orbit)
    {
        case ORB_MOON_DOWN: return Smooth01((14.0f - s.windowTime) / 6.0f) * (s.windowTime > 0.0f ? 1.0f : 0.0f);
        case ORB_DESCENT: case ORB_TOUCHDOWN: case ORB_SURFACE: return 1.0f;
        case ORB_MOON_LIFTOFF: return 1.0f - Smooth01((s.orbitT - 9.0f) / 6.0f);
        default: return 0.0f;
    }
}

void DrawMoonGear(const Simulation &s, float roll)
{
    if (s.shipCrashed) return;
    const float legs = MarsMission(s) ? LegsOutMars(s) : LegsOut(s), since = Since(s), gone = Gone(s);
    const bool stands = s.orbit == ORB_SURFACE || OnMars(s);
    if (legs <= 0.0f && !stands) return;
    Frame f;
    rlTranslatef(s.shipX, s.shipY + SHIP_HEIGHT * 0.5f, 0.0f);
    rlRotatef(-s.shipPitch * RAD2DEG, 0.0f, 0.0f, 1.0f);
    rlRotatef(roll * RAD2DEG, 0.0f, 1.0f, 0.0f);
    rlTranslatef(0.0f, -SHIP_HEIGHT * 0.5f, 0.0f);
    for (int i = 0; i < 4; ++i) DrawLeg((45.0f + 90.0f * i) * DEG2RAD, legs);

    // The hatch, and the lift that runs down from it on two rails.
    const float a = atan2f(MOON_LIFT.x, MOON_LIFT.z) * RAD2DEG, up = MoonLiftAt(since, Called(s));
    const float open = stands ? Smooth01((since - 6.0f) / 2.0f) * (Called(s) >= 0.0f ? 1.0f - Smooth01((since - Called(s) - BOARDING + 1.0f) / 0.8f) : 1.0f) : 0.0f;
    rlRotatef(a, 0.0f, 1.0f, 0.0f);         // from here on +z is outwards
    geo::Cube({0.0f, HATCH_Y + 0.33f, 1.045f}, 0.66f, 0.78f, 0.06f, METAL_C);
    {
        geo::Glowing lit(0.85f * open);
        geo::Cube({0.0f, HATCH_Y + 0.33f, 1.062f}, 0.52f, 0.62f, 0.05f, open > 0.02f ? Color{255, 236, 200, 255} : DARK);
    }
    geo::Cube({0.52f * open, HATCH_Y + 0.33f, 1.085f}, 0.52f, 0.62f, 0.03f, WHITE_C);
    if (gone > 7.0f) return;
    const float reach = stands ? Smooth01((since - 3.0f) / 5.0f) * (Called(s) >= 0.0f ? 1.0f - Smooth01((since - Called(s) - BOARDING + 0.9f) / 0.9f) : 1.0f) : 0.0f;
    if (reach <= 0.01f) return;
    const float foot = LerpF(HATCH_Y - 0.1f, -LEG_HEIGHT + 0.02f, reach);
    for (int i = -1; i <= 1; i += 2)
    {
        geo::Beam({0.30f * i, HATCH_Y - 0.02f, 1.12f}, {0.30f * i, foot, 1.12f}, 0.045f, 0.045f, METAL_C);
        for (float y = HATCH_Y - 0.6f; y > foot + 0.2f && i > 0; y -= 0.72f) geo::Cube({0.0f, y, 1.12f}, 0.60f, 0.025f, 0.025f, METAL_C);
    }
    const float py = std::max(LerpF(-LEG_HEIGHT + 0.03f, HATCH_Y, up), foot + 0.01f);
    geo::Cube({0.0f, py, 1.60f}, 0.86f, 0.045f, 0.86f, DARK);
    for (int i = -1; i <= 1; i += 2)
    {
        geo::Cube({0.42f * i, py + 0.27f, 1.60f}, 0.022f, 0.022f, 0.84f, FOIL);
        for (float z : {1.20f, 1.60f, 2.00f}) geo::Cube({0.42f * i, py + 0.14f, z}, 0.022f, 0.27f, 0.022f, FOIL);
    }
}

void DrawMoonBase(const Simulation &s, float now, Vector3 eye)
{
    const float since = Since(s), called = Called(s), gone = Gone(s);
    if (since < 0.0f) return;
    const Vector3 at = {MOON_SITE_X + s.moonX, GROUND_Y, 0.0f};
    DrawMoonCrew(at, since, called, gone, now, eye);

    const float seen = called >= 0.0f ? std::min(since, called) : since;
    const float planted = Smooth01((seen - 32.5f) / 3.5f), spread = Smooth01((seen - 35.5f) / 1.6f);
    if (planted > 0.0f)
    {
        // The wash of the engines tears at it when Starship leaves.
        const float blow = gone >= 0.0f ? Smooth01(gone / 0.6f) * (1.0f - Smooth01((gone - 6.0f) / 6.0f)) : 0.0f, bent = gone >= 0.0f ? Smooth01((gone - 0.5f) / 2.0f) : 0.0f;
        Frame f;
        rlTranslatef(at.x + MOON_FLAG.x, at.y, at.z + MOON_FLAG.z);
        rlRotatef(9.0f * bent + 5.0f * blow * sinf(now * 31.0f), 0.0f, 0.0f, 1.0f);
        rlRotatef(LerpF(38.0f, 0.0f, planted), 1.0f, 0.0f, 0.0f);
        geo::CylinderEx({0, -0.05f, 0}, {0, 1.02f, 0}, 0.011f, 0.009f, 8, WHITE_C);
        if (spread > 0.02f)
        {
            // A bar along the top holds it out: there is no wind. A few creases stay in it.
            rlRotatef(-14.0f + 24.0f * blow * sinf(now * 23.0f), 0.0f, 1.0f, 0.0f);
            const float w = 0.86f * spread;
            geo::CylinderEx({0, 1.0f, 0}, {w, 1.0f, 0}, 0.007f, 0.007f, 6, WHITE_C);
            const int N = 16;
            auto wave = [&](float u) { return (0.020f + 0.030f * blow) * sinf(u * 11.0f + 0.7f + blow * now * 40.0f) * u; };
            for (int i = 0; i < N; ++i)
            {
                const float u0 = (float)i / N, u1 = (float)(i + 1) / N, x0 = w * u0, x1 = w * u1;
                auto strip = [&](float y0, float y1, float z, Color c) { geo::Beam({x0, 0.5f * (y0 + y1), wave(u0) + z}, {x1 + 0.002f, 0.5f * (y0 + y1), wave(u1) + z}, 0.010f + fabsf(z), y1 - y0, c); };
                strip(0.44f, 1.0f, 0.0f, {22, 40, 104, 255});
                // The Earth on it, with a white ring round it.
                const float d = (u0 + u1) * 0.5f * 0.86f - 0.43f;
                auto half = [&](float r) { return r * r > d * d ? sqrtf(r * r - d * d) : 0.0f; };
                const float ring = half(0.215f), ball = half(0.165f), land = half(0.10f);
                if (ring > 0.0f) strip(0.72f - ring, 0.72f + ring, 0.003f, {236, 238, 240, 255});
                if (ball > 0.0f) strip(0.72f - ball, 0.72f + ball, 0.006f, {52, 128, 214, 255});
                if (land > 0.0f) strip(0.72f - 0.6f * land, 0.74f + 0.7f * land, 0.009f, {74, 158, 84, 255});
            }
        }
    }

    // A seismometer with solar wings, a mirror for laser light and the box they came in.
    const float set = Smooth01((seen - 31.0f) / 1.0f), wings = Smooth01((seen - 37.0f) / 3.0f);
    if (set > 0.0f)
    {
        Frame f;
        rlTranslatef(at.x + MOON_GEAR.x, at.y, at.z + MOON_GEAR.z);
        rlRotatef(24.0f, 0.0f, 1.0f, 0.0f);
        geo::Cylinder({0, 0.02f, 0}, 0.075f, 0.085f, 0.14f * set, 12, FOIL);
        geo::Cylinder({0, 0.16f * set, 0}, 0.03f, 0.05f, 0.05f, 10, WHITE_C);
        for (int i = -1; i <= 1 && wings > 0.02f; i += 2)
        {
            geo::Surface solar(geo::SOLAR);
            Frame w;
            rlTranslatef(0.09f * i, 0.13f, 0.0f);
            rlRotatef(i * LerpF(86.0f, 24.0f, wings), 0.0f, 0.0f, 1.0f);
            geo::Cube({0.14f * i, 0, 0}, 0.27f, 0.012f, 0.22f, {40, 60, 120, 255});
        }
        geo::Cube({-0.52f, 0.055f, 0.22f}, 0.20f, 0.11f, 0.15f, WHITE_C);
        Frame m;
        rlTranslatef(0.50f, 0.07f, 0.16f);
        rlRotatef(-28.0f, 1.0f, 0.0f, 0.0f);
        geo::Cube({0, 0, 0}, 0.19f, 0.19f, 0.03f, METAL_C);
        geo::Surface glass(geo::GLASS);
        geo::Cube({0, 0, 0.017f}, 0.16f, 0.16f, 0.006f, {150, 170, 190, 255});
    }
}

void DrawMoonDust(const Simulation &s)
{
    if (!NearMoonGround(s) || s.shipCrashed) return;
    // Nothing holds it back: thin sheets that shoot out flat along the ground, and are gone the moment the engine is.
    const float ground = GROUND_Y, h = std::max(s.shipY - ground - LEG_HEIGHT, 0.0f), k = s.shipThrottleActual * (1.0f - Smooth01(h / 42.0f)) * (HighThrusters(s) ? 0.65f : ActiveShipEngines(s) >= 3 ? 1.0f : 0.8f);
    const float after = s.orbit == ORB_SURFACE ? expf(-s.orbitT * 1.1f) * (s.orbitT < 5.0f ? 1.0f : 0.0f) : 0.0f, amount = std::max(ClampF(k * 1.7f, 0.0f, 1.0f), after);
    if (amount < 0.01f) return;
    const float t = (float)s.missionTime, x = s.shipX - sinf(s.shipPitch) * h * 0.8f;
    const Vector3 sun = render::Env().sunDir;
    for (int i = 0; i < 300; ++i)
    {
        const unsigned id = (unsigned)i * 97u;
        const float life = 0.9f + 1.1f * Hash01(id + 1u), cycle = t / life + Hash01(id + 2u), u = cycle - floorf(cycle);
        const unsigned turn = id + 7919u * (unsigned)(int)floorf(cycle);
        const float a = 6.2832f * Hash01(turn + 3u), streak = 0.45f + 0.55f * Smooth01((sinf(a * 7.0f + t * 0.4f) + 0.4f) / 1.1f);
        const float r = 1.2f + (after > k ? u * 14.0f + s.orbitT * 7.0f : u * (17.0f + 15.0f * Hash01(turn + 4u))), y = 0.12f + r * (0.02f + 0.10f * Hash01(turn + 5u) * Hash01(turn + 6u));
        const float lit = 0.72f + 0.28f * (cosf(a) * sun.x + sinf(a) * sun.z);
        const unsigned char c = (unsigned char)(206.0f * lit);
        render::Smoke({x + r * cosf(a), ground + y, r * sinf(a)}, 0.7f + r * 0.075f, {c, (unsigned char)(c * 0.985f), (unsigned char)(c * 0.95f), 255}, amount * streak * 0.42f * (1.0f - u) * (1.0f - u) * Smooth01(u / 0.08f), turn);
    }
}

bool MoonwalkCamera(Camera3D &camera, const Simulation &s)
{
    const float t = Since(s), called = Called(s);
    if (!(s.orbit == ORB_SURFACE || OnMars(s)) || t < 11.0f || t > 66.0f || (called >= 0.0f && t > called)) return false;
    const Vector3 at = {OnMars(s) ? s.moonX : MOON_SITE_X + s.moonX, GROUND_Y, 0.0f};
    camera.up = {0, 1, 0};
    if (t < 21.0f)          // the lift, from below
    {
        const float u = (t - 11.0f) / 10.0f;
        camera.position = {at.x - 4.4f + 0.5f * u, at.y + 0.42f, 5.6f};
        camera.target = {at.x + LerpF(-0.8f, -1.3f, u), at.y + LerpF(3.6f, 1.0f, Smooth01(u)) + 0.6f, 1.2f};
        camera.fovy = 62.0f;
        return true;
    }
    const float u = (t - 21.0f) / 45.0f;            // at the flag, with Starship and the Earth behind
    camera.position = {at.x - 6.1f + 0.9f * u, at.y + 0.44f, 12.9f - 0.7f * u};
    camera.target = {camera.position.x + 0.36f, camera.position.y + 0.92f, camera.position.z - 5.0f};
    camera.fovy = 54.0f;
    return true;
}