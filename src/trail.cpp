// The lasting trail of the engines: smoke, contrail and the bell of gas high up. See trail.h.

#include "config.h"
#include "util.h"
#include "trail.h"
#include "approach.h"
#include "renderer.h"
#include "moon.h"

namespace
{
struct Puff
{
    Vector3 pos;
    Vector3 blow;        // how fast the gas travels on by itself
    float born, size, thick, glow, wait;
    unsigned seed;
};
std::vector<Puff> puffs;
const size_t MOST = 5200;

struct Source { bool on = false; float x = 0, y = 0, z = 0, t = 0; } last[2];      // where the last puff of each vehicle was made, and when the last one of the bell

float Hash(unsigned n) { n = (n ^ 61u) ^ (n >> 16); n *= 9u; n ^= n >> 4; n *= 0x27d4eb2du; n ^= n >> 15; return (n & 0xffffffu) / 16777215.0f; }

// How much stays visible of the smoke at this height (10 m units).
float Thickness(float h)
{
    const float column = 0.50f * expf(-h / 260.0f) + 0.10f * expf(-h / 1100.0f);
    const float damp = expf(-powf((h - 1020.0f) / 270.0f, 2.0f));          // 7 to 13 km: contrail
    return (column + 0.46f * damp) * (1.0f - Smooth01((h - 1700.0f) / 1100.0f));
}

void Add(Vector3 at, Vector3 blow, float born, float speed, float amount, float radius, bool bell)
{
    if (puffs.size() >= MOST) return;
    const float h = std::max(at.y, 0.0f);
    Puff p;
    p.seed = (unsigned)puffs.size() * 2654435761u + 77u;
    const float a = 6.2832f * Hash(p.seed), r = radius * 0.45f * Hash(p.seed + 5u);
    p.pos = {at.x + r * cosf(a), at.y, at.z + r * sinf(a)};
    p.blow = blow;
    p.born = born;
    p.size = radius * (0.85f + 0.4f * Hash(p.seed + 9u));
    p.thick = bell ? 0.0f : Thickness(h) * amount;
    p.glow = bell ? Smooth01((h - 2000.0f) / 2200.0f) * std::min(amount * 1.4f, 1.0f) : 0.0f;
    p.wait = bell ? 0.22f : ClampF(14.0f / std::max(speed, 6.0f), 0.05f, 1.2f);          // first the flame itself, then the smoke
    if (p.thick > 0.008f || p.glow > 0.008f) puffs.push_back(p);
}

void Follow(int k, const Simulation &s, bool burning, Vector3 nozzle, Vector3 axis, Vector3 speed, float amount, float width)
{
    Source &w = last[k];
    if (!burning) { w.on = false; return; }
    const float h = std::max(nozzle.y, 0.0f);
    // The bell: a few puffs that become huge.
    if (h > 2000.0f && (s.missionTime - w.t > 0.12f || s.missionTime < w.t))
    {
        w.t = s.missionTime;
        Add({nozzle.x + axis.x * 6.0f, nozzle.y + axis.y * 6.0f, nozzle.z + axis.z * 6.0f}, {speed.x * 0.6f + axis.x * 60.0f, speed.y * 0.6f + axis.y * 60.0f, speed.z * 0.6f + axis.z * 60.0f}, s.missionTime, 0.0f, amount, 3.0f, true);
    }
    const float radius = width * (1.0f + ClampF(h / 700.0f, 0.0f, 2.6f)), step = std::max(radius * 0.62f, 1.1f);
    if (!w.on) { w = {true, nozzle.x, nozzle.y, nozzle.z}; return; }
    const float dx = nozzle.x - w.x, dy = nozzle.y - w.y, dz = nozzle.z - w.z, gone = sqrtf(dx * dx + dy * dy + dz * dz);
    if (gone < step) return;
    const int n = std::min((int)(gone / step), 40);
    const float v = sqrtf(speed.x * speed.x + speed.y * speed.y + speed.z * speed.z);
    for (int i = 1; i <= n; ++i)
    {
        const float u = (float)i * step / gone;
        const Vector3 at = {w.x + dx * u + axis.x * 3.0f, w.y + dy * u + axis.y * 3.0f, w.z + dz * u + axis.z * 3.0f};
        if (at.y < GROUND_Y + 3.0f) continue;
        Add(at, {axis.x * 5.0f, axis.y * 3.0f, axis.z * 5.0f}, s.missionTime, v, amount, radius, false);
    }
    w.x += dx * n * step / gone; w.y += dy * n * step / gone; w.z += dz * n * step / gone;
}
} // namespace

namespace trail
{
void Clear() { puffs.clear(); last[0] = last[1] = Source{}; }
int Count() { return (int)puffs.size(); }
void After(float t)
{
    while (!puffs.empty() && puffs.back().born > t) puffs.pop_back();
    last[0] = last[1] = Source{};
}

void Feed(const Simulation &s)
{
    const float air = AirOf(s);
    if (!s.launched || air < 0.02f || s.luna || (MarsMission(s) && s.planet == 1) || (s.orbit != ORB_NONE && (s.orbit != ORB_FREE || s.shipRemote))) { last[0].on = last[1].on = false; return; }
    const float dust = std::min(0.35f + 0.65f * air, 1.0f);

    const bool apart = s.separated;
    const float by = apart ? s.boosterY : s.stackY, bv = apart ? s.boosterVelocity : s.stackVelocity;
    const float half = BOOSTER_HEIGHT * 0.5f, sn = sinf(s.boosterRotation), cs = cosf(s.boosterRotation);
    const ShipPlace low = BoosterPlace(s);
    Follow(0, s, !s.boosterCrashed && !s.boosterCaught && s.boosterThrottle > 0.05f && by < 9000.0f,
           low.At({s.boosterX - sn * half, by + half - cs * half, 0.0f}), low.Aim({-sn, -cs, 0.0f}), {s.boosterVX, bv, s.boosterOut.vz},
           dust * s.boosterThrottle * (0.10f + 0.90f * std::min(ActiveBoosterEngines(s) / 33.0f, 1.0f)), 2.3f);

    if (!apart) { last[1].on = false; return; }
    const ShipPlace place = PlaceOf(s);
    const float shalf = SHIP_HEIGHT * 0.5f, ss = sinf(s.shipPitch), sc = cosf(s.shipPitch);
    Follow(1, s, !s.shipCrashed && !s.shipCaught && s.shipThrottleActual > 0.05f && s.shipY < 9000.0f,
           place.At({s.shipX - ss * shalf, s.shipY + shalf - sc * shalf, 0.0f}), place.Aim({-ss, -sc, 0.0f}), place.Turn({s.shipVX, s.shipVelocity, s.shipOut.vz}),
           dust * s.shipThrottleActual * std::min(0.16f * ActiveShipEngines(s), 1.0f), 1.7f);
}

void Draw(const Simulation &s, Vector3 eye, float lit, float fade)
{
    const float now = s.missionTime;
    for (const Puff &p : puffs)
    {
        const float age = now - p.born;
        if (age < 0.0f) break;                                    // in a replay: not made yet
        const float in = Smooth01((age - p.wait) / (p.wait * 2.0f + 0.15f));
        if (in <= 0.0f) continue;

        // The wind is different at every height, so the column bends and breaks up.
        const float h = p.pos.y, slow = 2.6f * (1.0f - expf(-age / 2.6f));
        const float wind = 0.35f + ClampF(h / 900.0f, 0.0f, 1.6f);
        const float wx = wind * (0.55f * sinf(h * 0.0061f + 0.7f) + 0.40f * sinf(h * 0.023f + 2.1f) + 0.18f * sinf(h * 0.071f)) + 0.35f * s.windNow;
        const float wz = wind * (0.60f * sinf(h * 0.0074f + 4.0f) + 0.35f * sinf(h * 0.027f + 0.4f) + 0.18f * sinf(h * 0.083f + 1.0f));
        const Vector3 at = {p.pos.x + p.blow.x * slow + wx * age, p.pos.y + p.blow.y * slow + 0.10f * age, p.pos.z + p.blow.z * slow + wz * age};

        if (p.thick > 0.01f)
        {
            const float life = 95.0f + 60.0f * ClampF(h / 900.0f, 0.0f, 1.0f), left = 1.0f - age / life;
            if (left > 0.0f)
            {
                const float size = p.size * (1.0f + 0.62f * powf(age, 0.55f));
                const float warm = expf(-age * 2.2f);
                const Color c = {(unsigned char)(226 + 26 * warm), (unsigned char)(228 - 18 * warm), (unsigned char)(231 - 60 * warm), 255};
                render::Smoke(at, size, c, fade * p.thick * in * Smooth01(left * 1.5f) / (1.0f + 0.030f * age), p.seed);
            }
        }
        if (p.glow > 0.01f && lit > 0.01f)
        {
            const float left = 1.0f - age / 17.0f;
            if (left > 0.0f)
            {
                // Right behind the rocket one looks through it, from far away it is a cloud as wide as a city.
                const float dx = at.x - eye.x, dy = at.y - eye.y, dz = at.z - eye.z;
                const float away = ClampF(sqrtf(dx * dx + dy * dy + dz * dz) / 1500.0f, 0.10f, 1.0f);
                const float size = 6.0f + (40.0f + 80.0f * away) * powf(age, 0.68f);
                const float edge = Smooth01(age / 7.0f);           // white close to the flame, blue further out
                const Color c = {(unsigned char)(225 - 120 * edge), (unsigned char)(232 - 70 * edge), 255, 255};
                render::Flame(at, size, c, fade * lit * p.glow * in * away * left * std::min((5.0f + 9.0f * away) / size, 0.16f), p.seed);
            }
        }
    }
}
} // namespace trail
