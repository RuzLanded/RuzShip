// Sky, launch pad and scenery.

#include "config.h"
#include "util.h"
#include "environment.h"
#include "town.h"
#include "site.h"
#include "starbase.h"
#include "mechazilla.h"
#include "rlgl.h"
#include "raymath.h"
#include "weather.h"
#include "nature.h"
#include "renderer.h"
#include "ui.h"
#include "pad_draw.h"
#include <cstdio>
#include "geo_draw.h"

// ---------------------------------------------------------------------------
// V24 time of day
// ---------------------------------------------------------------------------
static int g_tod = 1;                // start at noon (the classic look)
static double g_todLabelT = -10.0;
static const char *TOD_NAMES[4] = {"DAWN", "NOON", "SUNSET", "NIGHT"};
static const SkyPreset TOD_PRESETS[4] = {
    // horizon              zenith               night  sun direction            sun colour (linear)
    {{250, 186, 146, 255}, {74, 104, 168, 255},  0.15f, {-0.74f, 0.17f, 0.46f}, {2.10f, 1.22f, 0.74f}},   // dawn
    {{168, 200, 226, 255}, {44, 98, 172, 255},   0.00f, {0.55f, 0.62f, 0.46f},  {2.15f, 2.02f, 1.82f}},   // noon
    {{255, 142, 78, 255},  {58, 66, 128, 255},   0.22f, {0.79f, 0.13f, -0.56f}, {2.35f, 1.02f, 0.44f}},   // sunset
    {{20, 30, 56, 255},    {4, 8, 22, 255},      1.00f, {-0.52f, 0.52f, 0.36f}, {0.16f, 0.21f, 0.32f}},  // night
};

static Color LerpC(Color a, Color b, float t)
{
    return {(unsigned char)LerpF(a.r, b.r, t), (unsigned char)LerpF(a.g, b.g, t),
            (unsigned char)LerpF(a.b, b.b, t), 255};
}

SkyPreset GetSkyPreset()
{
    static SkyPreset cur = TOD_PRESETS[1];
    static double last = -1.0;
    double now = GetTime();
    float k = (last < 0.0) ? 1.0f : ClampF((float)(now - last) * 2.2f, 0.0f, 1.0f);
    if (now != last)
    {
        const SkyPreset &T = TOD_PRESETS[g_tod];
        cur.horizon = LerpC(cur.horizon, T.horizon, k);
        cur.zenith  = LerpC(cur.zenith, T.zenith, k);
        cur.night   = LerpF(cur.night, T.night, k);
        cur.sunDir  = VLerp(cur.sunDir, T.sunDir, k);
        cur.sunCol  = VLerp(cur.sunCol, T.sunCol, k);
        last = now;
    }
    return cur;
}

int GetTimeOfDay() { return g_tod; }
void CycleTimeOfDay() { g_tod = (g_tod + 1) % 4; g_todLabelT = GetTime(); }
void ToTimeOfDay(int t) { g_tod = t & 3; }

// The light somewhere else on the planet, where the sun stands higher or lower.
static SkyPreset SkyAt(const SkyPreset &here, float travel, float altitude)
{
    const float blend = Smooth01(fabsf(travel) / 0.15f);
    if (blend <= 0.0f) return here;
    const bool dark = here.night > 0.5f;
    const SkyPreset &D = dark ? TOD_PRESETS[1] : here, &N = TOD_PRESETS[3];
    const Vector3 sun = dark ? Vector3{0.50f, -0.76f, 0.40f} : here.sunDir;      // at night it is below the horizon
    const float c = cosf(travel), s = sinf(travel);
    const Vector3 d = {sun.x * c - sun.y * s, sun.x * s + sun.y * c, sun.z};
    const float len = sqrtf(d.x * d.x + d.y * d.y + d.z * d.z), up = d.y / len;

    // From high up the sun stays in sight below the level horizon.
    const float dip = 0.24f * Smooth01(altitude / 16000.0f), day = Smooth01((up + 0.14f) / 0.30f), seen = Smooth01((up + dip + 0.02f) / 0.05f);
    const float low = 1.0f - Smooth01((up + dip) / 0.30f);                       // reddened close to the edge
    SkyPreset P;
    P.horizon = LerpC(N.horizon, D.horizon, day);
    P.zenith = LerpC(N.zenith, D.zenith, day);
    P.night = 1.0f - day;
    if (seen > 0.0f)
    {
        P.sunDir = d;
        const Vector3 white = TOD_PRESETS[1].sunCol;
        P.sunCol = {white.x * seen, white.y * seen * (1.0f - 0.55f * low), white.z * seen * (1.0f - 0.80f * low)};
    }
    else
    {
        const float k = Smooth01((-(up + dip) - 0.02f) / 0.10f);
        P.sunDir = N.sunDir;
        P.sunCol = {N.sunCol.x * k, N.sunCol.y * k, N.sunCol.z * k};
    }
    P.horizon = LerpC(here.horizon, P.horizon, blend);
    P.zenith = LerpC(here.zenith, P.zenith, blend);
    P.night = LerpF(here.night, P.night, blend);
    P.sunCol = VLerp(here.sunCol, P.sunCol, blend);
    P.sunDir = dark ? VLerp(here.sunDir, P.sunDir, blend) : P.sunDir;
    return P;
}

SceneEnv BuildSceneEnv(int planet, float altitude, float travel, const Vector3 *sun)
{
    SkyPreset P = SkyAt(GetSkyPreset(), travel, altitude);
    if (sun) { P = TOD_PRESETS[1]; P.sunDir = *sun; }
    auto disp = [](Color c) { return Vector3{c.r / 255.0f, c.g / 255.0f, c.b / 255.0f}; };
    auto mul = [](Vector3 a, float k) { return Vector3{a.x * k, a.y * k, a.z * k}; };
    auto lin = [](Vector3 a) { return Vector3{powf(a.x, 2.2f), powf(a.y, 2.2f), powf(a.z, 2.2f)}; };

    SceneEnv e;
    e.world = planet;
    e.night = P.night;
    e.sunDir = P.sunDir;
    e.sunCol = P.sunCol;
    e.horizon = disp(P.horizon);
    e.zenith = disp(P.zenith);
    e.sunTint = (P.night > 0.5f) ? Vector3{0.80f, 0.86f, 1.0f}
                                 : lin(mul(P.sunCol, 1.0f / std::max(P.sunCol.x, 0.01f)));
    e.ground = {0.40f, 0.45f, 0.27f};
    e.fogK = 0.00030f;

    if (planet == 0)
    {
        // No air: black sky, hard sunlight, only the ground lights the shadows.
        e.atm = 0.0f;
        e.horizon = e.zenith = {0, 0, 0};
        e.sunCol = (P.night > 0.5f) ? Vector3{0.05f, 0.08f, 0.13f} : Vector3{2.5f, 2.45f, 2.35f};   // night: earthshine
        e.sunTint = {1.0f, 0.98f, 0.94f};
        e.ground = {0.47f, 0.46f, 0.44f};
        e.fogK = 0.0f;
    }
    else if (planet == 1)
    {
        const float day = LerpF(1.0f, 0.10f, P.night);
        const float low = ClampF(1.0f - P.sunDir.y / 0.5f, 0.0f, 1.0f) * (1.0f - P.night);
        e.atm = 0.8f;
        e.horizon = VLerp(mul({0.84f, 0.64f, 0.47f}, day), {0.66f, 0.55f, 0.50f}, low);
        e.zenith = VLerp(mul({0.58f, 0.40f, 0.29f}, day), {0.32f, 0.25f, 0.25f}, low);
        const float mean = (P.sunCol.x + P.sunCol.y + P.sunCol.z) / 3.0f;
        e.sunCol = mul(VLerp(P.sunCol, {mean, mean, mean}, 0.45f), 0.85f);   // dust, not reddened
        e.sunTint = VLerp({1.0f, 0.93f, 0.84f}, {0.62f, 0.80f, 1.0f}, low);      // Martian sunsets are blue
        e.ground = {0.62f, 0.43f, 0.31f};
        e.fogK = 0.00030f;
    }
    else if (planet == 3)
    {
        const float day = LerpF(1.0f, 0.12f, P.night);
        e.atm = 1.35f;
        e.horizon = VLerp(e.horizon, mul({0.62f, 0.86f, 0.80f}, day), 0.6f);
        e.zenith = VLerp(e.zenith, mul({0.12f, 0.45f, 0.52f}, day), 0.7f);
        e.ground = {0.30f, 0.44f, 0.36f};
        e.fogK = 0.00026f;
    }

    // Clouds take the sun away and turn the sky grey.
    if (e.atm > 0.0f)
    {
        const float oc = WeatherSkyOvercast(), dk = 1.0f - 0.45f * WeatherStorm() * oc;
        auto grey = [&](Vector3 c)
        {
            const float l = c.x * 0.30f + c.y * 0.59f + c.z * 0.11f;
            return mul(VLerp(c, {l, l, l}, oc * 0.85f), dk);
        };
        e.overcast = oc;
        e.horizon = grey(e.horizon);
        e.zenith = grey(e.zenith);
        e.sunCol = mul(e.sunCol, 1.0f - 0.86f * oc);
        e.fogK += 0.0011f * WeatherFog();
        e.wet = WeatherWetness() * oc;
    }
    if (const float dust = planet == 1 ? WeatherDust() : 0.0f; dust > 0.001f)
    {
        // A dust storm: the same light brown from everywhere, a dim sun, and after a kilometre or two nothing at all.
        const float day = LerpF(1.0f, 0.10f, P.night), much = 1.0f - (1.0f - dust) * (1.0f - dust);
        e.horizon = VLerp(e.horizon, mul({0.74f, 0.52f, 0.36f}, day), 0.92f * much);
        e.zenith = VLerp(e.zenith, mul({0.64f, 0.44f, 0.295f}, day), 0.92f * much);
        e.sunCol = mul(e.sunCol, 1.0f - 0.80f * dust);
        e.fogK += 0.0050f * dust * dust + 0.0006f * dust;
        e.overcast = 0.90f * dust;
        e.atm += 2.6f * dust;             // so thick that no black shows through
        e.dust = dust;
    }

    // Sky light. High up the sky goes dark, but the bright planet still lights
    // the vehicle from below.
    const float air = expf(-std::max(altitude, 0.0f) / 780.0f);
    const Vector3 sky = VLerp(lin(e.horizon), lin(e.zenith), 0.45f);
    e.ambUp = VAdd(mul(sky, 0.95f * (0.15f + 0.85f * air)), {0.014f, 0.016f, 0.022f});
    const float sunUp = std::max(e.sunDir.y, 0.05f);
    const Vector3 g = lin(e.ground);
    e.ambDown = VAdd({g.x * e.sunCol.x * sunUp * 0.55f, g.y * e.sunCol.y * sunUp * 0.55f, g.z * e.sunCol.z * sunUp * 0.55f},
                     mul(e.ambUp, 0.35f));
    return e;
}

// Time-of-day label after switching.
void DrawTimeOfDayLabel()
{
    float since = (float)(GetTime() - g_todLabelT);
    if (since >= 2.5f) return;
    char buf[48];
    snprintf(buf, sizeof(buf), "TIME OF DAY: %s", TOD_NAMES[g_tod]);
    int w = UiMeasure(buf, 20);
    UiText(buf, (GetScreenWidth() - w) / 2, GetScreenHeight() - 190 - PadBarRoom(GetScreenHeight()), 20,
           Fade(RAYWHITE, ClampF(2.5f - since, 0.0f, 1.0f)));
}

struct Tree
{
    float x, z, s;
    int type;
};

struct Rock
{
    float x, z, r;
};



void DrawScenery(int planet)
{
    static std::vector<Tree> trees, tufts;
    static std::vector<Rock> rocks;
    static bool init = false;

    const float GY = GROUND_Y;
    if (!geo::Collecting()) return;

    if (!init)
    {
        init = true;

        // Keep the line of sight of the pad tracking camera free.
        auto blocksView = [](float x, float z)
        {
            const float t = ClampF((x * -58.0f + z * 66.0f) / (58.0f * 58.0f + 66.0f * 66.0f), 0.0f, 1.15f);
            const float dx = x + 58.0f * t, dz = z - 66.0f * t;
            return dx * dx + dz * dz < 13.0f * 13.0f;
        };
        for (int i = 0; i < 900; ++i)
        {
            float a = Hash01(i * 7 + 1) * 2.0f * MY_PI;
            float r = 34.0f + 235.0f * powf(Hash01(i * 7 + 2), 0.72f);
            // Trees stand in groups: thin them out where a slow wave is low.
            const float x = cosf(a) * r, z = sinf(a) * r;
            const float grove = 0.5f + 0.25f * sinf(x * 0.047f + 1.3f) + 0.25f * sinf(z * 0.053f + x * 0.021f);
            if (Hash01(i * 7 + 6) > grove * 0.95f) continue;
            float s = 0.7f + Hash01(i * 7 + 4) * 0.9f;
            const float kind = Hash01(i * 7 + 5);
            int type = kind < 0.42f ? 0 : (kind < 0.72f ? 1 : 2);
            if (site::Built(x, z, 3.0f) || blocksView(x, z)) continue;
            if (x > Coast(z) - 13.0f) continue;
            // Only scrub grows near the beach and around the site.
            if (x > Coast(z) - 42.0f || (type == 0 && r < 175.0f)) type = 2;
            if (type != 2) continue;          // real trees grow in nature.cpp
            trees.push_back({x, z, s, type});
        }
        // Tufts of grass around the pad and thicker ones on the edge of the beach.
        for (int i = 0; i < 5200; ++i)
        {
            const bool dune = i >= 3400;
            const float a = Hash01(i * 11 + 40001) * 2.0f * MY_PI, r = 15.0f + 75.0f * Hash01(i * 11 + 40002);
            const float z = dune ? -150.0f + 300.0f * Hash01(i * 11 + 40003) : sinf(a) * r;
            const float x = dune ? Coast(z) - 12.0f - 16.0f * powf(Hash01(i * 11 + 40004), 0.7f) : cosf(a) * r;
            if (x > Coast(z) - 11.0f || site::Inside(site::SLAB, x, z) > -0.4f || site::Inside(site::ASPHALT, x, z) > -0.4f) continue;
            if (!dune && site::Inside(site::GRAVEL, x, z) > 0.0f && Hash01(i * 11 + 40006) < 0.80f) continue;
            tufts.push_back({x, z, (dune ? 0.75f : 0.45f) + 0.5f * Hash01(i * 11 + 40005), dune ? 1 : 0});
        }

        for (int i = 0; i < 50; ++i)
        {
            float a = Hash01(i * 5 + 900) * 2.0f * MY_PI;
            float r = 18.0f + 150.0f * Hash01(i * 5 + 901);
            if (site::Built(cosf(a) * r, sinf(a) * r, 1.0f) || cosf(a) * r > Coast(sinf(a) * r) - 9.0f) continue;
            rocks.push_back({cosf(a) * r, sinf(a) * r, 0.4f + Hash01(i * 5 + 902) * 0.9f});
        }
    }

    // Trees (nothing grows on the Moon or Mars)
    const bool alive = planet >= 2;
    for (const Tree &tr : trees)
    {
        if (!alive) break;
        float s = tr.s;

        const unsigned id = (unsigned)(&tr - trees.data()) * 31u + 17u;
        const float tone = 0.80f + 0.40f * Hash01(id);
        auto leaf = [&](float r, float g, float b, float k)
        {
            return Color{(unsigned char)(r * k * tone), (unsigned char)(g * k * tone), (unsigned char)(b * k * tone), 255};
        };
        if (tr.type == 0)
        {
            // Conifer: many thin skirts, each a little off-centre.
            const float H = 6.4f * s;
            DrawCylinder({tr.x, GY, tr.z}, 0.05f * s, 0.20f * s, H * 0.9f, 6, {74, 56, 42, 255});
            const int N = 9;
            for (int k = 0; k < N; ++k)
            {
                const float u = (float)k / N;
                const float rad = (1.55f * powf(1.0f - u, 0.85f) + 0.12f) * s * (0.88f + 0.24f * Hash01(id + k));
                const float ox = (Hash01(id + 20 + k) - 0.5f) * 0.22f * s, oz = (Hash01(id + 40 + k) - 0.5f) * 0.22f * s;
                DrawCylinder({tr.x + ox, GY + (0.9f * s + u * (H - 1.4f * s)), tr.z + oz}, 0.02f, rad, H * 0.20f, 9,
                             leaf(38, 62, 36, 0.72f + 0.45f * u));
            }
        }
        else if (tr.type == 1)
        {
            // Broadleaf: a crown of overlapping clumps on a forked trunk.
            DrawCylinder({tr.x, GY, tr.z}, 0.14f * s, 0.26f * s, 2.2f * s, 7, {88, 70, 54, 255});
            for (int k = 0; k < 9; ++k)
            {
                const float a = 2.399f * k + 6.28f * Hash01(id + 3), u = (k + 0.5f) / 9.0f;
                const float d = 1.25f * s * sqrtf(1.0f - u) * (0.8f + 0.4f * Hash01(id + 50 + k));
                const Vector3 c = {tr.x + d * cosf(a), GY + (2.3f + 2.2f * u) * s, tr.z + d * sinf(a)};
                if (k < 3) DrawCylinderEx({tr.x, GY + 1.6f * s, tr.z}, c, 0.09f * s, 0.05f * s, 5, {88, 70, 54, 255});
                DrawSphereEx(c, (0.78f + 0.38f * Hash01(id + 70 + k)) * s, 6, 8, leaf(66, 88, 42, 0.70f + 0.45f * u));
            }
        }
        else
        {
            // Bush
            for (int k = 0; k < 4; ++k)
            {
                const float a = 1.7f * k + 6.28f * Hash01(id + 5), d = 0.55f * s * (k > 0);
                DrawSphereEx({tr.x + d * cosf(a), GY + 0.28f * s, tr.z + d * sinf(a)}, (0.45f + 0.25f * Hash01(id + 80 + k)) * s, 5, 7,
                             leaf(78, 90, 48, 0.75f + 0.1f * k));
            }
        }
    }

    if (alive)
        for (const Tree &t : tufts)
        {
            if (!geo::Collecting()) break;
            const unsigned id = (unsigned)(&t - tufts.data()) * 13u + 70001u;
            const float tone = 0.75f + 0.5f * Hash01(id);
            const Vector3 low = t.type ? Vector3{112, 104, 62} : Vector3{74, 82, 42}, high = t.type ? Vector3{190, 176, 118} : Vector3{136, 132, 74};
            for (int b = 0; b < 6; ++b)
            {
                const float a = 1.047f * b + 6.28f * Hash01(id + 1u + b), lean = 0.10f + 0.22f * Hash01(id + 9u + b), h = t.s * (0.55f + 0.45f * Hash01(id + 17u + b));
                const float ca = cosf(a), sa = sinf(a), w = 0.035f;
                const Vector3 p[3] = {{t.x - sa * w, GY - 0.02f, t.z + ca * w}, {t.x + sa * w, GY - 0.02f, t.z - ca * w}, {t.x + ca * lean * t.s, GY + h * 0.8f, t.z + sa * lean * t.s}};
                const Vector3 q[3] = {p[1], p[0], p[2]}, n[3] = {{0, 1, 0}, {0, 1, 0}, {0, 1, 0}};
                auto shade = [&](Vector3 c) { return Color{(unsigned char)std::min(c.x * tone, 255.0f), (unsigned char)std::min(c.y * tone, 255.0f), (unsigned char)std::min(c.z * tone, 255.0f), 255}; };
                const Color c[3] = {shade(low), shade(low), shade(high)};
                geo::Triangle(p, n, c);
                geo::Triangle(q, n, c);
            }
        }

    // A marked field for boosters that cannot be caught, where there is no sea.
    if (!HasSea(planet))
    {
        DrawCylinder({DIVERT_X, GY - 0.02f, 0.0f}, 11.0f, 11.4f, 0.10f, 48, {92, 94, 98, 255});
        for (int i = 0; i < 24; ++i)
        {
            const float a = 2.0f * MY_PI * i / 24.0f;
            geo::Glowing on(0.9f);
            DrawCube({DIVERT_X + 10.6f * cosf(a), GY + 0.14f, 10.6f * sinf(a)}, 0.35f, 0.14f, 0.35f, {255, 190, 90, 255});
        }
    }

    // Rocks
    for (const Rock &rk : rocks)
        nature::Stone({rk.x, GY + rk.r * 0.18f, rk.z}, rk.r, planet == 1 ? Color{92, 54, 40, 255} : Color{78, 78, 78, 255}, planet == 1 ? Color{152, 96, 68, 255} : Color{142, 141, 138, 255},
                      (unsigned)(&rk - rocks.data()));

}


// Soft halos around the lamps at night (drawn as depth-tested sprites).
void DrawNightLights(int planet, float fade)
{
    SkyPreset P = GetSkyPreset();
    float k = P.night * fade;

    // Warning strobes on the tower, day and night: it can be found from very high up.
    {
        const float t = fmodf((float)SceneTime(), 1.6f), flash = expf(-t * 9.0f) + 0.8f * expf(-fabsf(t - 0.22f) * 22.0f);
        for (int s = -1; s <= 1; s += 2)
            render::Lamp({s * tower::HALF, tower::TOP + 1.2f, tower::Z}, 0.55f, {255, 250, 240, 255}, flash * fade * LerpF(0.55f, 1.0f, P.night), 4.5f);
    }
    DrawStarbaseLights(planet, P.night, fade);
    if (k < 0.04f) return;
    DrawTownLights(planet, P.night, fade);

    const Color warm = {255, 218, 160, 255};
    auto lamp = [&](Vector3 p, float r, Color c, float a)
    {
        render::Lamp(p, r * 2.5f, c, a * k, 1.8f);
        render::Glow(p, r * 11.0f, c, a * k * 0.16f);
    };

    // Tower: work lights under every floor, red beacons on top.
    for (int i = 1; i <= tower::SECTIONS; ++i)
        lamp({0.0f, tower::Floor(i) - 0.30f, tower::Z + 0.9f}, 0.13f, warm, 0.8f);
    float blink = 0.5f + 0.5f * sinf((float)SceneTime() * 4.5f);
    for (int sx = -1; sx <= 1; sx += 2)
        for (int sz = -1; sz <= 1; sz += 2)
            lamp({sx * tower::HALF, tower::TOP + 0.95f, tower::Z + sz * tower::HALF}, 0.16f, {255, 50, 40, 255}, blink);

}
