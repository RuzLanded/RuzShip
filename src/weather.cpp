// V24.3 weather system. Every height here is a REAL altitude; the floating origin
// shift (originY) is applied only when something is actually drawn.
#include "config.h"
#include "util.h"
#include "weather.h"
#include "mechazilla.h"
#include "rlgl.h"
#include "renderer.h"
#include "geo.h"
#include "ui.h"
#include "pad_draw.h"
#include <cmath>
#include <cstdio>

namespace
{
struct WState { float cloud, rain, fog, storm; };
const WState PRESETS[4] = {
    {0.00f, 0.0f, 0.05f, 0.0f},   // clear
    {0.75f, 0.0f, 0.25f, 0.0f},   // cloudy
    {0.95f, 0.7f, 0.40f, 0.0f},   // rain
    {1.00f, 1.0f, 0.50f, 1.0f},   // storm
};
const char *NAMES[4] = {"CLEAR", "CLOUDY", "RAIN", "STORM"}, *DUSTY[4] = {"CLEAR", "HAZY", "DUSTY", "DUST STORM"};

const float CLOUD_BASE = 320.0f;      // same as in cloud_shaders.cpp

int g_w = 0, g_world = 2;
WState cur = PRESETS[0];
float g_alt = 0.0f;
double g_labelT = -10.0;
float g_flash = 0.0f, g_nextBolt = 3.0f;
unsigned g_boltSeed = 1;
float g_boltDX = 0.0f, g_boltDZ = -120.0f;

float WrapF(float v, float L) { return v - L * floorf(v / L); }
float Mix(float a, float b, float t) { return a + (b - a) * t; }
} // namespace

void CycleWeather() { g_w = (g_w + 1) % 4; g_labelT = GetTime(); }
void ToWeather(int w) { g_w = w & 3; }

int GetWeather() { return g_w; }
void WeatherWorld(int planet) { g_world = planet; }
const char *WeatherName() { return g_world == 1 ? DUSTY[g_w] : g_world == 0 ? "NO AIR, NO WEATHER" : NAMES[g_w]; }
const char *WeatherWhat() { return g_world == 1 ? "Haze, blowing dust, or a storm that hides the sun." : "Clouds, rain and lightning."; }
float WeatherDust()
{
    if (g_world != 1) return 0.0f;
    return ClampF(0.22f * cur.cloud + 0.26f * cur.rain + 0.52f * cur.storm, 0.0f, 1.0f) * (1.0f - Smooth01((g_alt - 900.0f) / 2600.0f));
}

void UpdateWeather(float dt, float altitude, bool frozen)
{
    g_alt = altitude;
    const WState &T = PRESETS[g_w];
    float k = ClampF(dt * (frozen ? 3.0f : 0.6f), 0.0f, 1.0f);
    cur.cloud = Mix(cur.cloud, T.cloud, k);
    cur.rain  = Mix(cur.rain, T.rain, k);
    cur.fog   = Mix(cur.fog, T.fog, k);
    cur.storm = Mix(cur.storm, T.storm, k);

    if (frozen) return;
    // Lightning: random strikes while the storm is strong.
    g_flash = fmaxf(0.0f, g_flash - dt * 3.2f);
    if (cur.storm > 0.5f && altitude < 700.0f && g_world >= 2)
    {
        g_nextBolt -= dt;
        if (g_nextBolt <= 0.0f)
        {
            g_flash = 1.0f;
            g_nextBolt = 3.0f + (float)GetRandomValue(0, 70) / 10.0f;
            g_boltSeed = (unsigned)GetRandomValue(1, 100000);
            g_boltDX = (float)GetRandomValue(-140, 140);
            g_boltDZ = (float)GetRandomValue(-220, -90);
        }
    }
}

float WeatherSkyOvercast()
{
    if (g_world < 2) return 0.0f;
    return ClampF(cur.cloud * (1.0f - ClampF((g_alt - 380.0f) / 260.0f, 0.0f, 1.0f)), 0.0f, 1.0f);
}
float WeatherFog() { return g_world < 2 ? 0.0f : fmaxf(cur.fog - 0.05f, cur.rain * 0.5f) * ClampF(1.0f - g_alt / 400.0f, 0.0f, 1.0f); }
float WeatherStorm() { return g_world < 2 ? 0.0f : cur.storm; }
float WeatherWetness() { return g_world < 2 ? 0.0f : ClampF(fmaxf(cur.cloud * 0.8f, cur.rain), 0.0f, 1.0f); }

// What the renderer needs to build the cloud layer.
CloudLook WeatherClouds(Camera3D cam, float time)
{
    CloudLook c;
    c.on = true;
    c.cover = 0.20f + 0.69f * std::min(cur.cloud, 0.75f) + 2.5f * std::max(cur.cloud - 0.75f, 0.0f);   // a few fair-weather clouds even when clear
    c.storm = cur.storm;
    c.drift = time * 2.5f;
    c.bolt = {cam.position.x + g_boltDX, CLOUD_BASE + 50.0f, cam.position.z + g_boltDZ, g_flash};
    return c;
}
void DrawWeather3D(Camera3D cam, float altitude, float originY, float windNow, float time)
{
    const float camX = cam.position.x, camZ = cam.position.z;
    rlDisableDepthMask();

    if (g_world == 1)
    {
        // Grains that race past close to the camera; the rest of the storm is in the air itself (fogK, WORLD_FS).
        const float dust = WeatherDust() * ClampF(1.0f - (altitude - 250.0f) / 250.0f, 0.0f, 1.0f), way = windNow < 0.0f ? -1.0f : 1.0f;
        const int n = dust > 0.30f ? (int)(700.0f * dust) : 0;
        for (int i = 0; i < n; ++i)
        {
            const float speed = way * (15.0f + 13.0f * Hash01(i * 5u + 4u)), len = 0.35f + 0.75f * Hash01(i * 5u + 5u);
            const float u = WrapF(Hash01(i * 5u + 1u) * 60.0f + speed * time - camX + 30.0f, 60.0f) - 30.0f, v = WrapF(Hash01(i * 5u + 2u) * 60.0f - camZ + 30.0f, 60.0f) - 30.0f;
            const float rel = WrapF(Hash01(i * 5u + 3u) * 30.0f + 0.5f * sinf(time * 1.7f + i) - altitude + 15.0f, 30.0f) - 15.0f, far_ = sqrtf(u * u + v * v + rel * rel);
            if (far_ < 2.5f || cam.position.y + rel + originY < GROUND_Y + 0.05f) continue;
            const Vector3 p = {camX + u, cam.position.y + rel, camZ + v};
            DrawLine3D(p, {p.x - way * len, p.y - 0.05f * len, p.z + 0.12f * len}, Fade({236, 186, 138, 255}, 0.34f * dust * ClampF((30.0f - far_) / 14.0f, 0.0f, 1.0f)));
        }
        rlDrawRenderBatchActive();
        rlEnableDepthMask();
        return;
    }

    // --- Rain streaks (world-anchored, so climbing makes them rush past) ------
    float rainK = cur.rain * ClampF(1.0f - (altitude - 200.0f) / 120.0f, 0.0f, 1.0f);
    if (rainK > 0.03f)
    {
        int n = (int)(900.0f * rainK);
        const float fall = 38.0f, len = 1.7f;
        float slant = windNow * 0.35f * len;
        Color rc = Fade({195, 210, 235, 255}, 0.30f * rainK);
        for (int i = 0; i < n; ++i)
        {
            float bx = Hash01(i * 3u + 1u) * 80.0f, bz = Hash01(i * 3u + 2u) * 80.0f, by = Hash01(i * 3u + 3u) * 50.0f;
            float u = WrapF(bx - camX + 40.0f, 80.0f) - 40.0f;
            float v = WrapF(bz - camZ + 40.0f, 80.0f) - 40.0f;
            float rel = WrapF(by - fall * time - altitude + 25.0f, 50.0f) - 25.0f;
            Vector3 p = {camX + u, cam.position.y + rel, camZ + v};
            DrawLine3D(p, {p.x - slant, p.y + len, p.z}, rc);
        }
        // Ripples on the ground near the pad.
        if (altitude < 40.0f && rainK > 0.1f)
            for (int i = 0; i < 50; ++i)
            {
                float gx = Hash01(i * 5u + 11u) * 60.0f - 30.0f, gz = Hash01(i * 5u + 12u) * 60.0f - 35.0f;
                float ph = WrapF(time * 1.9f + Hash01(i * 5u + 13u) * 7.0f, 1.0f);
                if (fabsf(gx) < 7.6f && fabsf(gz) < 3.9f) continue;      // the mount
                float gy = GROUND_Y + ((fabsf(gx) < 3.2f && gz > -9.9f && gz < -4.1f) ? 1.02f : 0.08f);
                DrawCircle3D({gx, gy + 0.02f - originY, gz}, 0.08f + 0.42f * ph, {1, 0, 0}, 90.0f,
                             Fade({210, 225, 245, 255}, 0.5f * (1.0f - ph) * rainK));
            }
    }

    // --- Lightning bolt ----------------------------------------------------------
    if (g_flash > 0.25f && altitude < 650.0f)
    {
        BeginBlendMode(BLEND_ADDITIVE);
        float x0 = camX + g_boltDX, z0 = camZ + g_boltDZ;
        Vector3 prev = {x0, CLOUD_BASE + 20.0f - originY, z0};
        const int N = 14;
        for (int i = 1; i <= N; ++i)
        {
            float t = (float)i / N;
            float jx = (Hash01(g_boltSeed + i * 2u) - 0.5f) * 36.0f * (1.0f - 0.5f * t);
            float jz = (Hash01(g_boltSeed + i * 2u + 1u) - 0.5f) * 36.0f * (1.0f - 0.5f * t);
            Vector3 nxt = {x0 + jx, Mix(CLOUD_BASE + 20.0f, GROUND_Y, t) - originY, z0 + jz};
            if (i == N) nxt.x = prev.x, nxt.z = prev.z;
            DrawCylinderEx(prev, nxt, 0.7f, 0.7f, 5, Fade({225, 235, 255, 255}, g_flash));
            DrawCylinderEx(prev, nxt, 2.4f, 2.4f, 5, Fade({150, 180, 255, 255}, 0.25f * g_flash));
            prev = nxt;
        }
        EndBlendMode();
    }

    rlEnableDepthMask();
}

void DrawWeatherVeil(float altitude)
{
    int W = GetScreenWidth(), H = GetScreenHeight();
    if (g_world < 2) return;

    // Rain makes everything a little darker.
    float rainDark = cur.rain * ClampF(1.0f - (altitude - 150.0f) / 200.0f, 0.0f, 1.0f);
    if (rainDark > 0.02f)
        DrawRectangle(0, 0, W, H, Fade({20, 26, 38, 255}, 0.16f * rainDark));
}

void DrawWeatherLabel()
{
    const float since = (float)(GetTime() - g_labelT);
    if (since >= 2.5f) return;
    const char *text = TextFormat(pad::Say("WEATHER: %s{|  (J)}"), WeatherName());
    UiText(text, (GetScreenWidth() - UiMeasure(text, 20)) / 2, GetScreenHeight() - 216 - PadBarRoom(GetScreenHeight()), 20, Fade(RAYWHITE, ClampF(2.5f - since, 0.0f, 1.0f)));
}

void DrawWeatherFlash()
{
    if (g_flash < 0.02f) return;
    float f = g_flash * (0.65f + 0.35f * sinf(g_flash * 38.0f));
    BeginBlendMode(BLEND_ADDITIVE);
    DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), Fade({205, 222, 255, 255}, ClampF(f * 0.5f, 0.0f, 0.6f)));
    EndBlendMode();
}

void DrawWindFlags(float time, float windNow)
{
    geo::Moving moving;
    float s = ClampF(fabsf(windNow) / 0.9f, 0.08f, 1.0f);
    float dir = (windNow >= 0.0f) ? 1.0f : -1.0f;
    auto flag = [&](Vector3 base, float h, Color c)
    {
        geo::Cylinder({base.x, base.y, base.z}, 0.05f, 0.05f, h, 6, {190, 194, 200, 255});
        const int N = 7;
        const float L = 1.7f;
        float lift = 0.18f + 0.82f * s;
        for (int i = 0; i < N; ++i)
        {
            float t = (i + 0.5f) / N, along = t * L;
            float x = base.x + dir * along * lift;
            float y = base.y + h - 0.28f - (1.0f - lift) * along * 0.95f + sinf(time * 7.0f - t * 5.0f) * 0.10f * s * t;
            float z = base.z + sinf(time * 6.0f - t * 4.0f) * 0.15f * s * t;
            geo::Cube({x, y, z}, L / N * 1.08f, 0.52f * (1.0f - 0.35f * t), 0.03f, (i % 3 == 1) ? RAYWHITE : c);
        }
    };
    flag({-1.45f, tower::TOP + 0.6f, tower::Z - 1.45f}, 2.6f, {235, 110, 35, 255});            // tower top
    for (int sd = -1; sd <= 1; sd += 2)
    {
        flag({sd * 13.0f, GROUND_Y + 0.05f, 6.0f}, 5.0f, {235, 110, 35, 255});   // pad
        flag({-26.0f + sd * 1.6f, GROUND_Y + 0.05f, -52.5f}, 5.5f, {200, 40, 40, 255});  // behind the sign
    }
}
