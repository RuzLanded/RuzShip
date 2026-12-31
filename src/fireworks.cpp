// Fireworks: shells climb from the beach and the field behind the tower and burst.

#include "config.h"
#include "util.h"
#include "audio.h"
#include "fireworks.h"
#include "raymath.h"

namespace
{
enum { PEONY, RING, WILLOW, CRACKLE, KINDS };
const size_t MAX_STARS = 1800;
const Color PALETTE[] = {{255, 70, 60, 255}, {80, 170, 255, 255}, {90, 255, 130, 255}, {255, 200, 80, 255},
                         {225, 100, 255, 255}, {255, 255, 255, 255}, {70, 240, 235, 255}, {255, 130, 40, 255}};
Color Pick() { return PALETTE[GetRandomValue(0, 7)]; }

Vector3 OnSphere()
{
    const float z = RandF(-1.0f, 1.0f), a = RandF(0.0f, 2.0f * MY_PI), r = sqrtf(1.0f - z * z);
    return {r * cosf(a), z, r * sinf(a)};
}

void Burst(Fireworks &f, const Fireworks::Shell &s)
{
    const int n = s.kind == RING ? 64 : (s.kind == WILLOW ? 90 : 125);
    const float speed = s.kind == WILLOW ? 24.0f : RandF(32.0f, 46.0f);
    const float tilt = RandF(-0.9f, 0.9f), turn = RandF(0.0f, MY_PI);
    for (int i = 0; i < n && f.stars.size() < MAX_STARS; ++i)
    {
        Vector3 d;
        float v = speed;
        if (s.kind == RING)
        {
            const float a = 2.0f * MY_PI * i / n, x = cosf(a), y = sinf(a) * cosf(tilt), z = sinf(a) * sinf(tilt);
            d = {x * cosf(turn) + z * sinf(turn), y, -x * sinf(turn) + z * cosf(turn)};
        }
        else { d = OnSphere(); v *= RandF(0.82f, 1.0f); }
        const bool heart = s.kind == PEONY && i % 4 == 0;       // a second colour inside
        if (heart) v *= 0.5f;
        const float life = s.kind == WILLOW ? RandF(2.8f, 3.8f) : RandF(1.8f, 2.6f);
        f.stars.push_back({s.pos, {d.x * v, d.y * v + 2.0f, d.z * v}, life, life, s.kind == WILLOW ? 1.0f : 1.35f,
                           s.kind == WILLOW ? Color{255, 190, 90, 255} : (heart ? s.late : s.color), heart ? s.color : s.late,
                           s.kind == WILLOW, s.kind == CRACKLE});
    }
    f.flashes.push_back({s.pos, s.kind == WILLOW ? Color{255, 200, 120, 255} : s.color, 1.0f});
    PlayBoom(RandF(0.22f, 0.36f));
}
}

void ClearFireworks(Fireworks &f) { f.stars.clear(); f.shells.clear(); f.flashes.clear(); f.next = 0.0f; }

void UpdateFireworks(Fireworks &f, float dt, int launch)
{
    if (dt <= 0.0f) return;
    f.next -= dt;
    if (launch > 0 && f.next <= 0.0f)
    {
        f.next = launch > 1 ? RandF(0.14f, 0.34f) : RandF(0.35f, 0.8f);
        const float up = RandF(50.0f, 74.0f), fuse = RandF(1.3f, 1.7f);
        f.shells.push_back({{RandF(-45.0f, 130.0f), GROUND_Y, RandF(-150.0f, -80.0f)}, {RandF(-5.0f, 5.0f), up, RandF(-4.0f, 4.0f)},
                            fuse, GetRandomValue(0, KINDS - 1), Pick(), Pick()});
    }
    for (size_t i = 0; i < f.shells.size();)
    {
        Fireworks::Shell &s = f.shells[i];
        s.fuse -= dt;
        s.vel.y -= 8.0f * dt;
        s.pos = VAdd(s.pos, Vector3Scale(s.vel, dt));
        if (s.fuse > 0.0f) { ++i; continue; }
        Burst(f, s);
        f.shells[i] = f.shells.back(); f.shells.pop_back();
    }
    for (size_t i = 0; i < f.stars.size();)
    {
        Fireworks::Star &s = f.stars[i];
        s.life -= dt;
        if (s.life <= 0.0f) { f.stars[i] = f.stars.back(); f.stars.pop_back(); continue; }
        const float d = expf(-(s.willow ? 0.9f : 1.5f) * dt);
        s.vel = Vector3Scale(s.vel, d);
        s.vel.y -= (s.willow ? 5.0f : 3.6f) * dt;
        s.pos = VAdd(s.pos, Vector3Scale(s.vel, dt));
        ++i;
    }
    for (size_t i = 0; i < f.flashes.size();)
    {
        f.flashes[i].left -= 1.6f * dt;
        if (f.flashes[i].left <= 0.0f) { f.flashes[i] = f.flashes.back(); f.flashes.pop_back(); }
        else ++i;
    }
}

void DrawFireworks(const Fireworks &f)
{
    for (const Fireworks::Shell &s : f.shells)
        for (int k = 0; k < 6; ++k)
            render::Lamp(VAdd(s.pos, Vector3Scale(s.vel, -0.022f * k)), 0.6f - 0.07f * k, {255, 205, 140, 255}, 0.85f - 0.14f * k, 1.5f);
    for (const Fireworks::Star &s : f.stars)
    {
        const float left = s.life / s.maxLife;
        float a = ClampF(left * 2.4f, 0.0f, 1.0f);
        if (s.crackle && left < 0.45f) a *= GetRandomValue(0, 2) ? 0.15f : 1.6f;
        const Color c = LerpColor(s.late, s.color, Smooth01((left - 0.35f) / 0.35f));
        const int tail = s.willow ? 7 : 4;
        for (int k = 0; k < tail; ++k)
        {
            const float fade = 1.0f - (float)k / tail;
            render::Lamp(VAdd(s.pos, Vector3Scale(s.vel, -(s.willow ? 0.055f : 0.035f) * k)), s.size * (0.45f + 0.55f * fade), c, 1.5f * a * fade * fade, 2.0f);
        }
    }
    for (const Fireworks::Flash &b : f.flashes)
        render::Glow(b.pos, 55.0f, b.color, 0.45f * b.left * b.left);
}

void FireworkLights(const Fireworks &f, std::vector<PointLight> &lights)
{
    // The newest two; they are far off, so the light is brought closer to the tower.
    for (size_t i = f.flashes.size(), n = 0; i-- > 0 && n < 2; ++n)
    {
        const Fireworks::Flash &b = f.flashes[i];
        const float k = 1.5f * b.left * b.left / 255.0f;
        lights.push_back({{b.pos.x * 0.6f, b.pos.y, b.pos.z * 0.45f}, 90.0f, {b.color.r * k, b.color.g * k, b.color.b * k}});
    }
}