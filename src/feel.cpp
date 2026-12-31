// What the rocket feels like (see feel.h).

#include "feel.h"
#include "util.h"

namespace
{
float g_used = 0.0f;                    // the level the hand has got used to
float g_level = 0.0f, g_crackle = 0.0f, g_time = 0.0f;
struct Knock { float low = 0.0f, high = 0.0f, left = 0.0f, of = 1.0f; } g_knock;

// Smooth noise, -1 .. 1, that never repeats noticeably.
float Noise(float t, float seed)
{
    const float i = floorf(t), f = t - i, a = Hash01((unsigned)(i + 4096.0f) * 31u + (unsigned)(seed * 977.0f)), b = Hash01((unsigned)(i + 4097.0f) * 31u + (unsigned)(seed * 977.0f));
    return 2.0f * LerpF(a, b, f * f * (3.0f - 2.0f * f)) - 1.0f;
}
} // namespace

const char *ShakeName(int level)
{
    static const char *NAMES[SHAKE_LEVELS] = {"OFF", "SOFT", "NORMAL", "STRONG"};
    return NAMES[level < 0 || level >= SHAKE_LEVELS ? 2 : level];
}
float ShakeForce(int level)
{
    static const float FORCE[SHAKE_LEVELS] = {0.0f, 0.5f, 1.0f, 1.45f};
    return FORCE[level < 0 || level >= SHAKE_LEVELS ? 2 : level];
}

float ThrustFelt(float throttle, float engines)
{
    return ClampF(throttle, 0.0f, 1.0f) * powf(ClampF(engines / 33.0f, 0.0f, 1.0f), 0.55f);
}

void Tap(float low, float high, float seconds)
{
    if (g_knock.left > 0.0f && g_knock.low + g_knock.high > low + high) return;
    g_knock.low = low; g_knock.high = high; g_knock.left = g_knock.of = std::max(seconds, 0.02f);
}

Feel UpdateFeel(const Ride &r, float force, float dt)
{
    Feel f;
    g_time = fmodf(g_time + dt, 4000.0f);
    if (r.still) { g_used = g_crackle = 0.0f; g_level = 0.0f; g_knock.left = 0.0f; return f; }

    const float t = g_time;
    const float body = r.thrust > 0.012f ? 0.13f + 0.87f * powf(r.thrust, 0.85f) : 0.0f;
    // Up at once, down in a blink. What stays the same fades to two thirds, and heavier
    // acceleration brings a part of it back.
    g_level = LerpF(g_level, body, SmoothAlpha(body > g_level ? 22.0f : 12.0f, dt));
    g_used = LerpF(g_used, g_level, SmoothAlpha(g_level < g_used ? 1.2f : 0.17f, dt));
    const float heavy = ClampF((r.g - 1.6f) / 3.0f, 0.0f, 1.0f) * ClampF(r.thrust * 3.0f, 0.0f, 1.0f);
    const float now = g_level * (1.0f + 0.12f * r.near) - 0.36f * std::min(g_used, g_level) * (1.0f - 0.6f * heavy) * (1.0f - 0.45f * r.near);

    // Never a steady hum: the thrust flutters, and the exhaust crackles.
    const float flutter = 0.60f * Noise(t * 6.3f, 1.0f) + 0.40f * Noise(t * 14.0f, 2.0f);
    g_crackle *= expf(-24.0f * dt);
    if (RandF(0.0f, 1.0f) < (4.0f + 22.0f * r.thrust) * dt * (body > 0.0f ? 1.0f : 0.0f)) g_crackle = std::max(g_crackle, RandF(0.45f, 1.0f));

    f.low = now * (0.86f + 0.17f * flutter);
    f.high = now * (0.16f + 0.62f * g_crackle);

    const float gust = 0.55f + 0.45f * Noise(t * 3.4f, 3.0f);
    f.low += 0.42f * r.air * gust;
    f.high += 0.20f * r.air * (0.5f + 0.5f * Noise(t * 11.0f, 4.0f));
    const float boil = 0.62f + 0.38f * Noise(t * 9.0f, 5.0f);
    f.low += 0.30f * r.heat * r.heat * (0.7f + 0.3f * gust);
    f.high += 0.52f * r.heat * boil;
    if (r.jets > 0.05f) f.high = std::max(f.high, 0.24f * r.jets * (sinf(t * 46.0f) > -0.2f ? 1.0f : 0.25f));

    // The heart beats faster and harder until the engines drown it.
    if (r.countdown > 3.0f && r.countdown <= 10.5f)
    {
        const float u = r.countdown - floorf(r.countdown), k = 0.24f + 0.30f * ClampF((10.0f - r.countdown) / 7.0f, 0.0f, 1.0f);
        const auto beat = [](float x) { return x < 0.0f ? 0.0f : expf(-x * 17.0f); };
        f.low = std::max(f.low, k * std::max(beat(1.0f - u), 0.7f * beat(0.76f - u)));
    }

    const float jolt = ClampF(r.jolt * 0.62f, 0.0f, 1.0f);
    f.low = std::max(f.low, jolt);
    f.high = std::max(f.high, 0.80f * jolt);
    if (g_knock.left > 0.0f)
    {
        const float k = 0.35f + 0.65f * g_knock.left / g_knock.of;
        f.low = std::max(f.low, k * g_knock.low); f.high = std::max(f.high, k * g_knock.high);
        g_knock.left -= dt;
    }
    f.low = ClampF(f.low * force, 0.0f, 1.0f);
    f.high = ClampF(f.high * force, 0.0f, 1.0f);

    f.shake = force * ClampF(powf(std::max(now, 0.0f), 1.35f) * (0.62f + 0.38f * r.near) + 0.30f * r.air * (0.6f + 0.4f * gust) + 0.34f * r.heat * boil, 0.0f, 1.3f);

    // Blue in space, orange with the engines, red in the plasma.
    const float fire = ClampF(1.2f * now, 0.0f, 1.0f) * (0.8f + 0.2f * flutter), hot = ClampF(r.heat, 0.0f, 1.0f), calm = 1.0f - std::max(fire, hot);
    const float red = 6.0f * calm + 255.0f * std::max(fire, hot), green = 20.0f * calm + 92.0f * fire * (1.0f - hot), blue = 74.0f * calm + 8.0f * fire + 34.0f * hot;
    f.light[0] = (unsigned char)ClampF(red, 0.0f, 255.0f); f.light[1] = (unsigned char)ClampF(green, 0.0f, 255.0f); f.light[2] = (unsigned char)ClampF(blue, 0.0f, 255.0f);
    return f;
}
