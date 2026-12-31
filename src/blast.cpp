// Explosions (see blast.h).
//
// The fireball is not simulated: every puff follows a fixed path worked out from its age, so
// it costs nothing to keep and looks the same in a replay.

#include "blast.h"
#include "audio.h"
#include "util.h"
#include "raymath.h"

namespace
{
const float BIG_LIFE = 30.0f, SMALL_LIFE = 5.0f;

float Radius(float power) { return 9.5f * cbrtf(power); }

// Evenly spread directions.
Vector3 Direction(int i, int n, bool upper)
{
    const float y = 1.0f - 2.0f * (i + 0.5f) / n, a = i * 2.39996f, r = sqrtf(std::max(1.0f - y * y, 0.0f));
    return {r * cosf(a), upper ? 0.04f + 0.96f * fabsf(y) : y, r * sinf(a)};
}

Color Heat(float h)     // 1 = white hot .. 0 = dull red
{
    return {255, (unsigned char)(62.0f + 138.0f * powf(h, 0.9f)), (unsigned char)(14.0f + 106.0f * h * h * h), 255};
}

void DrawBall(const Blasts::Ball &b)
{
    const float R = Radius(b.power), T = b.age / powf(std::max(b.power, 0.05f), 0.25f);      // big ones are slower
    const bool vacuum = b.air < 0.04f;
    const int q = render::Quality();
    const int n = b.small ? (q ? 16 : 9) : (q ? 58 : 30);
    const Vector3 c = VAdd(b.pos, Vector3Scale(b.vel, (1.0f - expf(-1.4f * b.age)) / 1.4f));

    // The flash.
    if (b.age < 0.35f) render::Glow(c, R * (b.small ? 3.0f : 5.5f), {255, 240, 214, 255}, 0.95f * (1.0f - b.age / 0.35f));
    render::Glow(c, R * 2.6f, {255, 140, 62, 255}, 0.30f * expf(-T * 1.5f));

    for (int i = 0; i < n; ++i)
    {
        const float h1 = Hash01(b.seed + i * 7u + 1u), h2 = Hash01(b.seed + i * 7u + 2u), h3 = Hash01(b.seed + i * 7u + 3u), h4 = Hash01(b.seed + i * 7u + 4u);
        Vector3 d = Direction(i, n, b.low);
        d = {d.x + 0.35f * (h1 - 0.5f), d.y + 0.25f * (h2 - 0.5f), d.z + 0.35f * (h3 - 0.5f)};
        const float far = 0.30f + 0.80f * h4;
        if (vacuum)
        {
            // Nothing holds it together: it flies apart and is gone.
            const float k = expf(-b.age * (1.0f + 0.8f * h2));
            const Vector3 p = VAdd(c, Vector3Scale(d, R * far * 1.7f * b.age));
            render::Flame(p, R * (0.25f + 0.55f * b.age), Heat(k), 0.60f * k, b.seed + i);
            continue;
        }
        const float grow = 1.0f - expf(-T * (3.0f + 1.8f * h2));
        Vector3 p = VAdd(c, Vector3Scale(d, R * far * grow));
        // Hot gas rises, the top faster than the rest, and rolls over outwards.
        const float lift = 1.0f - expf(-T * 0.20f), top = 0.35f + 0.65f * ClampF(d.y * 0.6f + 0.4f, 0.0f, 1.0f);
        p.y += R * (b.small ? 1.2f : 2.7f) * lift * top * (0.75f + 0.5f * h3);
        const float roll = R * 0.55f * (1.0f - expf(-std::max(T - 0.8f, 0.0f) * 0.35f));
        p.x += d.x * roll + b.wind * (0.6f * T + 0.03f * T * T);
        p.z += d.z * roll;
        p.y = std::max(p.y, GROUND_Y + 0.3f);

        const float size = R * (0.27f + 0.24f * h2) * (0.30f + 0.70f * grow) * (1.0f + 0.75f * Smooth01(T / 9.0f));
        const float hot = ClampF(1.20f - T * (0.50f + 0.75f * h3) - 0.22f * far, 0.0f, 1.0f);
        const float life = b.small ? 1.0f - Smooth01((T - 1.2f) / 3.2f) : 1.0f - Smooth01((T - 9.0f - 6.0f * h1) / 13.0f);
        const float soot = Smooth01((T - 0.10f - 0.35f * h1) / 0.8f) * life * (0.55f + 0.30f * std::min(b.air, 1.0f));
        if (soot > 0.01f)
        {
            const float g = 38.0f + 26.0f * h2 + 34.0f * Smooth01(T / 14.0f), w = hot * (1.0f - hot) * 4.0f;
            render::Smoke(p, size * 1.15f, {(unsigned char)std::min(g + 150.0f * w, 255.0f), (unsigned char)(g * 0.96f + 58.0f * w), (unsigned char)(g * 0.92f + 14.0f * w), 255}, soot * 0.80f, b.seed + i);
        }
        if (hot > 0.01f) render::Flame(p, size * (0.95f + 0.35f * hot), Heat(hot), 0.40f * powf(hot, 0.7f) * std::min(b.age * 14.0f, 1.0f), b.seed + i * 3);
    }

    // The stem: it keeps burning on the ground and the smoke is drawn up after the cap.
    if (b.low && !b.small && !vacuum)
    {
        const float most = 1.0f - Smooth01((b.age - 14.0f) / 15.0f), H = R * 3.1f * (1.0f - expf(-T * 0.22f));
        const int m = q ? 26 : 13;
        for (int i = 0; i < m; ++i)
        {
            const float u = fmodf(Hash01(b.seed + i * 5u + 900u) + b.age * 0.075f, 1.0f), a = i * 2.39996f + u * 2.0f;
            const float r = R * (0.10f + 0.20f * u) * Hash01(b.seed + i * 5u + 901u);
            const Vector3 p = {c.x + r * cosf(a) + b.wind * (0.6f * T + 0.03f * T * T) * u, GROUND_Y + 0.8f + H * u, c.z + r * sinf(a)};
            const float g = 40.0f + 34.0f * u, warm = (1.0f - u) * (1.0f - u) * 80.0f * most;
            render::Smoke(p, R * (0.20f + 0.30f * u), {(unsigned char)(g + warm), (unsigned char)(g + warm * 0.4f), (unsigned char)g, 255},
                          0.62f * most * std::min(u * 9.0f, 1.0f) * (1.0f - 0.7f * u) * Smooth01((T - 0.4f) / 1.2f), b.seed + i * 11);
        }
    }
}
} // namespace

void ClearBlasts(Blasts &b) { b = Blasts{}; }

void Detonate(Blasts &b, std::vector<Particle> &P, Vector3 pos, Vector3 vel, float power, int planet)
{
    const float air = PLANETS[planet].air * expf(-std::max(pos.y, 0.0f) / 700.0f), R = Radius(power);
    const bool sea = OverSea(planet, pos.x), low = pos.y < R * 0.9f + 4.0f;
    const unsigned seed = (unsigned)GetRandomValue(1, 1000000);
    const float side = 2.0f * MY_PI * RandF(0, 1);
    b.balls.push_back({pos, Vector3Scale(vel, 0.5f), power, air, 0.0f, 0.0f, low && !sea, false, seed});
    b.thumps.push_back({pos, std::min(0.75f + 0.75f * power, 2.2f), 0.0f});

    // Tanks and lines that go off one after the other.
    const int pops = 3 + (int)(4.0f * std::min(power, 1.6f));
    for (int i = 0; i < pops; ++i)
    {
        const float a = side + i * 2.4f, r = R * RandF(0.25f, 0.95f);
        const Vector3 at = {pos.x + r * cosf(a), std::max(pos.y + R * RandF(-0.2f, 0.9f), GROUND_Y + 1.0f), pos.z + r * sinf(a)};
        b.later.push_back({0.18f + 3.4f * RandF(0, 1) * RandF(0, 1), at, Vector3Scale(vel, 0.6f), power * RandF(0.02f, 0.10f)});
    }

    // Glowing bits thrown out in arcs.
    for (int i = 0; i < 90; ++i)
    {
        const float a = RandF(0.0f, 2.0f * MY_PI), v = RandF(9.0f, 34.0f) * cbrtf(power);
        SpawnParticle(P, pos, {vel.x + cosf(a) * v, vel.y * 0.5f + RandF(-0.1f, 1.0f) * v, vel.z + sinf(a) * v}, RandF(0.8f, 3.2f), RandF(0.10f, 0.26f), i % 3 ? P_SPARK : P_DEBRIS);
    }

    if (!low || sea) return;
    // Dust that races outwards over the ground.
    if (PLANETS[planet].air > 0.02f) Shockwave(P, {pos.x, GROUND_Y + 0.4f, pos.z}, 0.75f * cbrtf(power));
    const float mark = R * 1.25f;
    bool there = false;
    for (Blasts::Mark &m : b.marks)
        if (hypotf(m.x - pos.x, m.z - pos.z) < m.reach * 0.35f) { m.reach = std::max(m.reach, mark); m.strength = 1.0f; there = true; }
    if (!there && b.marks.size() < 4) b.marks.push_back({pos.x, pos.z, mark, 1.0f});
    b.embers = 1.0f; b.embersFor = 26.0f;
    if (PLANETS[planet].air < 0.02f) return;        // nothing burns on without air
    const int fires = 8 + (int)(9.0f * std::min(power, 1.6f));
    for (int i = 0; i < fires && b.fires.size() < 40; ++i)
    {
        const float a = side + i * 2.39996f, r = R * 0.95f * sqrtf((i + 0.5f) / fires), t = RandF(16.0f, 46.0f) * std::min(PLANETS[planet].air + 0.35f, 1.0f);
        b.fires.push_back({{pos.x + r * cosf(a), GROUND_Y + 0.1f, pos.z + r * sinf(a)}, RandF(0.7f, 1.9f), t, t, seed + (unsigned)i * 17u});
    }
}

float UpdateBlasts(Blasts &b, std::vector<Particle> &P, float dt, Vector3 eye, float wind, int planet)
{
    if (dt <= 0.0f) return 0.0f;
    float shake = 0.0f;
    for (size_t i = 0; i < b.later.size();)
    {
        Blasts::Later &l = b.later[i];
        l.in -= dt;
        l.pos = VAdd(l.pos, Vector3Scale(l.vel, dt));
        if (l.in > 0.0f) { ++i; continue; }
        const float air = PLANETS[planet].air * expf(-std::max(l.pos.y, 0.0f) / 700.0f);
        b.balls.push_back({l.pos, Vector3Scale(l.vel, 0.5f), l.power, air, 0.0f, 0.0f, false, true, (unsigned)GetRandomValue(1, 1000000)});
        b.thumps.push_back({l.pos, 0.30f + 1.6f * l.power, 0.0f});
        for (int k = 0; k < 14; ++k)
        {
            const float a = RandF(0.0f, 2.0f * MY_PI), v = RandF(6.0f, 20.0f);
            SpawnParticle(P, l.pos, {l.vel.x + cosf(a) * v, RandF(-0.1f, 1.0f) * v, l.vel.z + sinf(a) * v}, RandF(0.6f, 1.9f), RandF(0.08f, 0.18f), k % 4 ? P_SPARK : P_DEBRIS);
        }
        l = b.later.back();
        b.later.pop_back();
    }
    for (size_t i = 0; i < b.balls.size();)
    {
        Blasts::Ball &a = b.balls[i];
        a.age += dt;
        a.wind = wind;
        if (a.age > (a.small ? SMALL_LIFE : BIG_LIFE) || (a.air < 0.04f && a.age > 6.0f)) { a = b.balls.back(); b.balls.pop_back(); }
        else ++i;
    }
    // You see it before you hear it; never so late that it feels broken.
    for (size_t i = 0; i < b.thumps.size();)
    {
        Blasts::Thump &t = b.thumps[i];
        t.age += dt;
        const float d = Vector3Distance(t.pos, eye);
        if (t.age < std::min(d / 260.0f, 0.65f)) { ++i; continue; }
        const float near = 1.0f / (1.0f + d / 420.0f);
        PlayBoom(t.strength * near);
        shake = std::max(shake, 2.3f * t.strength * near * near);
        t = b.thumps.back();
        b.thumps.pop_back();
    }
    for (size_t i = 0; i < b.fires.size();)
    {
        Blasts::Fire &f = b.fires[i];
        f.left -= dt;
        if (f.left <= 0.0f) { f = b.fires.back(); b.fires.pop_back(); continue; }
        if (RandF(0, 1) < 2.6f * dt * std::min(f.left / 6.0f, 1.0f))
            SpawnParticle(P, {f.pos.x, f.pos.y + f.size, f.pos.z}, {RandF(-0.4f, 0.4f), RandF(1.8f, 3.6f), RandF(-0.4f, 0.4f)}, RandF(3.0f, 6.0f), f.size * RandF(0.5f, 0.9f), P_SOOT, 0.55f);
        ++i;
    }
    b.embersFor = std::max(b.embersFor - dt, 0.0f);
    b.embers = std::min(b.embersFor / 20.0f, 1.0f);
    return shake;
}

void DrawBlasts(const Blasts &b, float time)
{
    for (const Blasts::Ball &a : b.balls) DrawBall(a);
    for (const Blasts::Fire &f : b.fires)
    {
        const float k = std::min(f.left / 7.0f, 1.0f) * std::min((f.total - f.left) * 1.5f, 1.0f), s = f.size * (0.45f + 0.55f * k);
        for (int i = 0; i < 6; ++i)
        {
            const float u = fmodf(Hash01(f.seed + i * 3u) + time * (0.9f + 0.5f * Hash01(f.seed + i * 3u + 1u)), 1.0f), a = 6.28f * Hash01(f.seed + i * 3u + 2u);
            const Vector3 p = {f.pos.x + 0.45f * s * cosf(a) * (1.0f - 0.7f * u), f.pos.y + 0.25f * s + 1.5f * s * u, f.pos.z + 0.45f * s * sinf(a) * (1.0f - 0.7f * u)};
            render::Flame(p, s * (0.75f - 0.42f * u), {255, (unsigned char)(172 - 98 * u), (unsigned char)(84 - 62 * u), 255}, 0.62f * k * (1.0f - u) * std::min(u * 7.0f, 1.0f), f.seed + i * 7u);
        }
        render::Glow({f.pos.x, f.pos.y + 0.5f * s, f.pos.z}, s * 3.4f, {255, 130, 58, 255}, 0.16f * k);
    }
}

void BlastLights(const Blasts &b, float time, std::vector<PointLight> &lights)
{
    std::vector<PointLight> mine;
    const Blasts::Ball *best = nullptr;
    float most = 0.02f;
    for (const Blasts::Ball &a : b.balls)
    {
        const float k = a.power * expf(-a.age / powf(std::max(a.power, 0.05f), 0.25f) * 1.25f);
        if (k > most) { most = k; best = &a; }
    }
    if (best)
    {
        const float T = best->age / powf(std::max(best->power, 0.05f), 0.25f), R = Radius(best->power);
        const float flash = best->age < 0.25f ? 15.0f * (1.0f - best->age * 4.0f) : 0.0f, k = (8.0f * expf(-T * 1.1f) * (0.88f + 0.12f * sinf(time * 31.0f)) + flash) * std::min(best->power * 3.0f, 1.0f);
        mine.push_back({{best->pos.x, best->pos.y + R * (0.4f + 0.5f * std::min(T, 3.0f)), best->pos.z + R * 0.4f}, 30.0f + R * 6.0f, {1.0f * k, 0.52f * k, 0.22f * k}});
    }
    if (!b.fires.empty())
    {
        Vector3 c = {0, 0, 0};
        float sum = 0.0f;
        for (const Blasts::Fire &f : b.fires) { const float w = f.size * std::min(f.left / 7.0f, 1.0f); c = VAdd(c, Vector3Scale(f.pos, w)); sum += w; }
        c = Vector3Scale(c, 1.0f / std::max(sum, 0.01f));
        const float k = std::min(sum * 0.30f, 3.0f) * (0.80f + 0.12f * sinf(time * 11.0f) + 0.08f * sinf(time * 27.0f));
        mine.push_back({{c.x, c.y + 3.0f, c.z + 1.5f}, 34.0f, {1.0f * k, 0.46f * k, 0.16f * k}});
    }
    lights.insert(lights.begin(), mine.begin(), mine.end());
}

void BlastMarks(const Blasts &b)
{
    Vector4 m[4] = {};
    for (size_t i = 0; i < b.marks.size() && i < 4; ++i) m[i] = {b.marks[i].x, b.marks[i].z, b.marks[i].reach, b.marks[i].strength};
    render::Scorch(m, b.embers);
}

Vector4 BlastRing(const Blasts &b, const Camera3D &camera, float originY, float aspect)
{
    const Blasts::Ball *a = nullptr;
    for (const Blasts::Ball &x : b.balls) if (!x.small && x.air > 0.1f && x.age < 1.6f && (!a || x.age < a->age)) a = &x;
    if (!a) return {0, 0, 0, 0};
    const Vector3 F = Vector3Normalize(Vector3Subtract(camera.target, camera.position)), S = Vector3Normalize(Vector3CrossProduct(F, camera.up)), U = Vector3CrossProduct(S, F);
    const Vector3 d = {a->pos.x - camera.position.x, a->pos.y - originY - camera.position.y, a->pos.z - camera.position.z};
    const float z = Vector3DotProduct(d, F), t = tanf(camera.fovy * 0.5f * DEG2RAD), reach = 95.0f * powf(a->age, 0.85f);
    if (z < 1.0f || reach > z * 0.96f) return {0, 0, 0, 0};
    return {0.5f + 0.5f * Vector3DotProduct(d, S) / (z * t * aspect), 0.5f + 0.5f * Vector3DotProduct(d, U) / (z * t), 0.5f * reach / (z * t),
            std::min(cbrtf(a->power), 1.3f) * expf(-a->age * 2.6f) * std::min(a->air * 1.5f, 1.0f)};
}
