// Atmosphere effects: speed streaks, Max-Q vapour, ground glow.

#include "config.h"
#include "util.h"
#include "effects.h"
#include "renderer.h"

// Air streaks that rush past the camera when moving fast in thick air.
void DrawSpeedStreaks(float phase, float speed, float altitude, float cx)
{
    float rho = expf(-std::max(altitude, 0.0f) / SCALE_HEIGHT);
    float a = ClampF((fabsf(speed) - 8.0f) / 25.0f, 0.0f, 1.0f) * ClampF(rho * 1.5f, 0.0f, 1.0f);
    if (a < 0.02f) return;

    const float SPAN = 60.0f;
    float len = ClampF(fabsf(speed) * 0.08f, 1.0f, 6.0f);

    BeginBlendMode(BLEND_ADDITIVE);
    for (int i = 0; i < 48; ++i)
    {
        float ang  = Hash01(i * 3 + 1) * 2.0f * MY_PI;
        float rad  = 3.5f + Hash01(i * 3 + 2) * 10.0f;
        float base = Hash01(i * 3 + 3) * SPAN;

        float y = fmodf(base - phase, SPAN);
        if (y < 0.0f) y += SPAN;
        y -= SPAN * 0.5f;

        float fade = 1.0f - fabsf(y) / (SPAN * 0.5f);
        Vector3 p = {cx + cosf(ang) * rad, y, sinf(ang) * rad};
        Vector3 q = {p.x, p.y + (speed < 0.0f ? -len : len), p.z};
        DrawLine3D(p, q, Fade(WHITE, a * fade * 0.5f));
    }
    EndBlendMode();
}

// Max-Q condensation: a vapour cone that hugs the nose, a collar where the shock
// sits and wisps streaming back along the hull. Position = ship base, world space.
void DrawMaxQ(const ShipPlace &at, float y, float amount, float time)
{
    if (amount < 0.03f) return;
    const float a = ClampF(amount * (0.90f + 0.10f * sinf(time * 21.0f)), 0.0f, 1.0f);
    const Color vap = {244, 248, 255, 255};

    for (int ring = 0; ring < 7; ++ring)
    {
        const float u = ring / 6.0f;                    // 0 near the nose, 1 at the collar
        const float r = LerpF(0.75f, 2.5f, u) * (0.8f + 0.2f * a);
        const float py = y + LerpF(10.4f, 6.4f, u);
        const int n = 8 + ring;
        for (int i = 0; i < n; ++i)
        {
            const float ang = i * 6.2832f / n + ring * 0.7f + time * 0.6f;
            const float wob = 0.12f * sinf(time * 9.0f + i * 2.1f + ring);
            render::Smoke(at.At({at.from + (r + wob) * cosf(ang), py + wob, (r + wob) * sinf(ang)}),
                          0.65f + 0.75f * u, vap, 0.34f * a * (0.4f + 0.6f * u), (unsigned)(i * 31 + ring * 7));
        }
    }
    for (int i = 0; i < 22; ++i)
    {
        const float u = fmodf(Hash01(i * 7u + 3u) + time * 1.8f, 1.0f), ang = i * 2.39996f;
        const float r = 2.3f + 0.6f * u;
        render::Smoke(at.At({at.from + r * cosf(ang), y + 6.0f - 13.0f * u, r * sinf(ang)}), 0.8f + 1.0f * u,
                      vap, 0.22f * a * (1.0f - u), (unsigned)i * 53u);
    }
}

// The diverter splits the exhaust in two; it runs along the trench and bursts
// out at both ends.
void DrawTrenchFire(float amount, float time)
{
    if (amount < 0.03f) return;
    for (int s = -1; s <= 1; s += 2)
    {
        for (int i = 0; i < 34; ++i)
        {
            const float u = fmodf(Hash01(i * 7u + 2u) + time * 1.9f, 1.0f);
            const float x = 1.2f + 13.0f * u * (0.45f + 0.55f * amount);
            const float side = (Hash01(i * 7u + 3u) - 0.5f) * (2.4f + 2.6f * u);
            const float y = LerpF(GROUND_Y + 1.5f, GROUND_Y + 0.7f, std::min(u * 2.0f, 1.0f)) + 1.6f * u * u * Hash01(i * 7u + 4u);
            render::Flame({s * x, y, side}, 0.75f + 1.35f * u,
                          {255, (unsigned char)(196 - 110 * u), (unsigned char)(120 - 88 * u), 255}, 0.62f * amount * (1.0f - u), (unsigned)(i * 41 + s));
        }
        render::Glow({s * 6.0f, GROUND_Y + 1.2f, 0.0f}, 4.2f, {255, 150, 80, 255}, 0.34f * amount);
    }
}

// Exhaust hitting the ground: a bright pool of fire that spreads sideways.
void DrawPlumeGroundWash(float x, float groundY, float altitude, float thr, float radius, float z)
{
    float k = 1.0f - altitude / 26.0f;
    if (k <= 0.0f || thr < 0.05f) return;
    k = k * k * thr;
    const float tm = (float)SceneTime();
    render::Glow({x, groundY + 0.6f, z}, radius * 3.4f, {255, 150, 80, 255}, 0.40f * k);
    for (int i = 0; i < 26; ++i)
    {
        const float ang = i * 2.39996f, u = fmodf(Hash01(i * 5u + 1u) + tm * 2.6f, 1.0f);
        const float r = radius * (0.3f + 2.2f * u);
        render::Flame({x + r * cosf(ang), groundY + 0.35f + 0.5f * u, z + r * sinf(ang)}, radius * (0.35f + 0.45f * u),
                      {255, (unsigned char)(170 - 90 * u), (unsigned char)(110 - 80 * u), 255}, 0.42f * k * (1.0f - u), (unsigned)i * 41u);
    }
}
