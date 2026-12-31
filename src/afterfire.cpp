// Leftover flames at the engine bells after they shut down, and the uneven way they light.

#include "afterfire.h"
#include "raptor.h"
#include "renderer.h"
#include "util.h"
#include "raymath.h"
#include <algorithm>

namespace
{
struct Tail             // one bell after its engine went out
{
    int engine; bool ship;
    float t, life, power;           // t < 0: not yet, they do not all quit at once
    float pop[2]; bool done[2];
    unsigned seed;
};
struct Belch { bool ship; float t, life, reach, side; bool heard; unsigned seed; };      // the whole engine end spits out a tongue of flame once more
struct Spark { int engine; bool ship; float t; unsigned seed; };        // a bell that has just lit
std::vector<Tail> tails;
std::vector<Spark> sparks;
std::vector<Belch> belches;
unsigned long long was[2] = {0, 0};
float held[2] = {-1.0f, -1.0f};     // since the catch
unsigned count = 0;

bool Held(const afterfire::Stage &s) { return s.caught && Hash01(s.seed * 13u + 7u) < 0.85f; }
float FireLife(const afterfire::Stage &s) { return 9.0f + 10.0f * Hash01(s.seed * 5u + 3u); }

// Which way loose gas drifts: out of the bell, but the air it falls through pushes it back up.
Vector3 Drift(const afterfire::Stage &s, float out)
{
    const Vector3 wind = Vector3Scale(s.going, -0.16f * std::min(s.air * 1.4f, 1.0f));
    Vector3 d = Vector3Add(Vector3Scale(s.axis, out), wind);
    d.y += 1.2f * s.air;            // hot
    return d;
}
}

namespace afterfire
{
void Update(const Stage (&s)[2], float dt, bool cut, std::vector<Particle> &P, float (&pops)[2])
{
    pops[0] = pops[1] = 0.0f;
    if (cut)
    {
        tails.clear(); sparks.clear(); belches.clear(); held[0] = held[1] = -1.0f;
        for (int k = 0; k < 2; ++k) was[k] = s[k].there ? s[k].lit : 0;
        return;
    }
    if (dt <= 0.0f) return;
    for (int k = 0; k < 2; ++k)
    {
        const unsigned long long lit = s[k].there ? s[k].lit : 0, out = was[k] & ~lit, on = lit & ~was[k];
        was[k] = lit;
        const bool gone = !s[k].there;
        if (gone || on) belches.erase(std::remove_if(belches.begin(), belches.end(), [&](const Belch &b) { return b.ship == (k == 1); }), belches.end());
        if (!gone && out && !lit && s[k].air > 0.12f)           // the last ones went out: that is never quite the end of it
        {
            const unsigned h = ++count * 6007u + s[k].seed;
            const float big = (k ? 2.6f : 4.6f) * (0.8f + 0.5f * Hash01(h));
            const int n = 2 + (Hash01(h + 1u) < 0.55f ? 1 : 0);
            float at = 0.16f + 0.10f * Hash01(h + 2u);
            for (int i = 0; i < n; ++i)
            {
                belches.push_back({k == 1, -at, 0.34f + 0.12f * Hash01(h + 10u + i), big * (1.0f - 0.26f * i) * (0.75f + 0.5f * Hash01(h + 20u + i)), 2.0f * Hash01(h + 30u + i) - 1.0f, false, h + 40u * i});
                at += 0.34f + 0.62f * Hash01(h + 50u + i);
            }
        }
        tails.erase(std::remove_if(tails.begin(), tails.end(), [&](const Tail &t) { return t.ship == (k == 1) && (gone || ((lit >> t.engine) & 1ull)); }), tails.end());
        if (gone) { held[k] = -1.0f; continue; }
        for (int i = 0; i < 33; ++i)
        {
            const unsigned h = ++count * 7919u + i * 31u;
            if ((on >> i) & 1ull) sparks.push_back({i, k == 1, -0.16f * Hash01(h), h});
            if (!((out >> i) & 1ull)) continue;
            Tail t;
            t.engine = i; t.ship = k == 1; t.seed = h;
            t.t = -0.14f * Hash01(h + 1u);
            t.power = 0.55f + 0.75f * powf(Hash01(h + 2u), 2.0f);
            t.life = (0.8f + 1.6f * Hash01(h + 3u)) * t.power;
            const bool often = Hash01(h + 4u) < (k ? 0.75f : 0.40f);
            t.pop[0] = often ? 0.22f + 0.9f * Hash01(h + 5u) : 99.0f; t.pop[1] = often && Hash01(h + 6u) < 0.4f ? t.pop[0] + 0.18f + 0.5f * Hash01(h + 8u) : 99.0f;
            t.done[0] = t.done[1] = false;
            tails.push_back(t);
        }
        if (s[k].caught) { if (held[k] < 0.0f) held[k] = 0.0f; held[k] += dt; } else held[k] = -1.0f;

        // Soot off the small fire that is left at the arms.
        if (held[k] > 0.0f && Held(s[k]) && held[k] < FireLife(s[k]) && RandF(0, 1) < 5.0f * dt)
            SpawnParticle(P, {s[k].nozzle.x + RandF(-0.8f, 0.8f), s[k].nozzle.y + RandF(0.4f, 1.2f), s[k].nozzle.z + RandF(-0.8f, 0.8f)},
                          {RandF(-0.4f, 0.4f), RandF(0.8f, 1.8f), RandF(-0.4f, 0.4f)}, RandF(1.4f, 2.6f), RandF(0.25f, 0.45f), P_SOOT, 0.45f);
    }
    for (Tail &t : tails)
    {
        t.t += dt;
        const Stage &v = s[t.ship];
        for (int i = 0; i < 2; ++i)
            if (!t.done[i] && t.t >= t.pop[i])
            {
                t.done[i] = true;
                pops[t.ship] = std::max(pops[t.ship], 0.35f + 0.5f * t.power);
                float r;
                const Vector3 at = BellAt(v.nozzle, v.axis, t.engine, !t.ship, v.roll, v.heading, r), away = Drift(v, 5.0f);
                for (int n = 0; n < 5; ++n)
                    SpawnParticle(P, at, {v.going.x + away.x + RandF(-1.6f, 1.6f), v.going.y + away.y + RandF(-1.6f, 1.6f), v.going.z + away.z + RandF(-1.6f, 1.6f)}, RandF(0.12f, 0.38f), 0.055f, P_SPARK);
            }
    }
    for (Belch &b : belches)
    {
        b.t += dt;
        if (b.heard || b.t < 0.0f) continue;
        b.heard = true;
        const Stage &v = s[b.ship];
        pops[b.ship] = std::max(pops[b.ship], std::min(0.55f + 0.16f * b.reach, 1.3f));
        const Vector3 away = Drift(v, 9.0f);
        for (int n = 0; n < 14; ++n)
            SpawnParticle(P, {v.nozzle.x + RandF(-0.4f, 0.4f), v.nozzle.y - 0.2f, v.nozzle.z + RandF(-0.4f, 0.4f)}, {v.going.x + away.x + RandF(-3, 3), v.going.y + away.y + RandF(-3, 3), v.going.z + away.z + RandF(-3, 3)}, RandF(0.25f, 0.7f), 0.07f, P_SPARK);
        for (int n = 0; n < 3; ++n)
            SpawnParticle(P, {v.nozzle.x + RandF(-0.5f, 0.5f), v.nozzle.y - 0.6f, v.nozzle.z + RandF(-0.5f, 0.5f)}, {v.going.x + 0.3f * away.x + RandF(-1, 1), v.going.y + 0.3f * away.y + RandF(-1, 1), v.going.z + 0.3f * away.z + RandF(-1, 1)}, RandF(0.9f, 1.8f), RandF(0.4f, 0.7f), P_SOOT, 0.55f);
    }
    belches.erase(std::remove_if(belches.begin(), belches.end(), [](const Belch &b) { return b.t > b.life; }), belches.end());
    for (Spark &q : sparks) q.t += dt;
    tails.erase(std::remove_if(tails.begin(), tails.end(), [](const Tail &t) { return t.t > std::max(t.life, t.done[0] || t.pop[0] > 9.0f ? 0.0f : t.pop[0] + 0.3f) + 0.3f; }), tails.end());
    sparks.erase(std::remove_if(sparks.begin(), sparks.end(), [](const Spark &q) { return q.t > 0.35f; }), sparks.end());
}

void Draw(const Stage (&s)[2], float time)
{
    for (const Tail &t : tails)
    {
        const Stage &v = s[t.ship];
        if (t.t < 0.0f || !v.there) continue;
        float r;
        const Vector3 at = BellAt(v.nozzle, v.axis, t.engine, !t.ship, v.roll, v.heading, r);
        // The jet lets go...
        const float jet = 1.0f - t.t / 0.24f;
        if (jet > 0.0f) DrawLastJet(at, v.axis, r * 0.9f, 0.15f + 0.65f * jet, {101325.0f * powf(v.air, 1.8f), v.air, 0.0f}, 3.0f + t.engine);
        const float left = 1.0f - t.t / t.life;
        const Vector3 way = Drift(v, 3.4f * t.power);
        if (v.air < 0.12f)
        {
            // ...and with nothing to burn in, what follows spreads out as a pale veil.
            const float a = 1.0f - t.t / 1.1f;
            if (a > 0.0f && t.engine % (t.ship ? 1 : 3) == 0) render::Glow(Vector3Add(at, Vector3Scale(v.axis, 0.4f + 5.0f * t.t)), r * (3.0f + 26.0f * t.t), {172, 190, 255, 255}, 0.16f * a * a * t.power);
            continue;
        }
        if (left > 0.0f)
            // ...and what is still in the pipes burns off slowly, orange and flickering.
            for (int j = 0; j < 5; ++j)
            {
                const unsigned h = t.seed + j * 97u;
                const float u = fmodf(time * (1.7f + 0.6f * Hash01(h)) + Hash01(h + 1u), 1.0f), flick = 0.55f + 0.45f * sinf(time * (23.0f + 9.0f * Hash01(h + 2u)) + 6.0f * Hash01(h + 3u));
                const Vector3 p = Vector3Add(at, Vector3Scale(way, 0.46f * u));
                const float wob = r * 1.1f * u;
                render::Flame({p.x + wob * sinf(time * 9.0f + h), p.y, p.z + wob * cosf(time * 8.0f + h)}, r * (2.0f + 3.6f * u) * (0.6f + 0.4f * t.power),
                              {255, (unsigned char)(196 - 110 * u), (unsigned char)(120 - 90 * u), 255}, 0.75f * std::min(left * 1.8f, 1.0f) * (1.0f - u) * flick, h);
            }
        for (int i = 0; i < 2; ++i)
        {
            const float q = (t.t - t.pop[i]) / 0.17f;
            if (q < 0.0f || q > 1.0f) continue;
            const Vector3 p = Vector3Add(at, Vector3Scale(way, 0.10f + 0.30f * q));
            render::Flame(p, r * (4.0f + 11.0f * q), {255, 190, 110, 255}, 0.95f * (1.0f - q), t.seed + i);
            render::Glow(p, r * 15.0f, {255, 150, 80, 255}, 0.40f * (1.0f - q));
        }
    }
    for (const Belch &b : belches)
    {
        const Stage &v = s[b.ship];
        if (b.t < 0.0f || !v.there) continue;
        const float q = b.t / b.life, reach = b.reach * Smooth01(q * 2.6f), rim = b.ship ? 0.16f : 0.42f;
        const Vector3 out = Vector3Normalize(Drift(v, 11.0f)), root = {v.nozzle.x + rim * b.side, v.nozzle.y, v.nozzle.z + rim * cosf(b.seed * 0.7f)};
        const float a = (1.0f - q) * std::min(q * 9.0f, 1.0f);
        for (int j = 0; j < 9; ++j)
        {
            const float u = (j + 0.5f) / 9.0f, sway = 0.22f * reach * u * u * sinf(time * 21.0f + b.seed + 3.0f * u);
            const Vector3 p = {root.x + out.x * reach * u + sway, root.y + out.y * reach * u, root.z + out.z * reach * u + 0.6f * sway};
            render::Flame(p, (0.34f + 0.20f * b.reach) * (0.55f + 1.5f * u * (1.2f - u)) * (0.8f + 0.5f * q), {255, (unsigned char)(208 - 118 * u), (unsigned char)(136 - 104 * u), 255}, 0.95f * a * (1.0f - 0.55f * u), b.seed + j * 41u);
        }
        render::Glow({root.x + 0.4f * reach * out.x, root.y + 0.4f * reach * out.y, root.z + 0.4f * reach * out.z}, 1.6f * b.reach, {255, 146, 70, 255}, 0.45f * a);
    }
    for (const Spark &q : sparks)       // they light one after the other, each with a flash
    {
        const Stage &v = s[q.ship];
        const float u = q.t / 0.30f;
        if (u < 0.0f || u > 1.0f || !v.there) continue;
        float r;
        const Vector3 at = BellAt(v.nozzle, v.axis, q.engine, !q.ship, v.roll, v.heading, r);
        render::Flame(Vector3Add(at, Vector3Scale(v.axis, r * 3.0f * u)), r * (3.5f + 5.0f * u), {255, 206, 140, 255}, 0.55f * (1.0f - u), q.seed);
    }
    // A small fire at the engine end after the catch: it has done that on most flights.
    for (int k = 0; k < 2; ++k)
    {
        const Stage &v = s[k];
        if (held[k] <= 0.0f || !v.there || v.air < 0.2f || !Held(v)) continue;
        const float left = 1.0f - held[k] / FireLife(v);
        if (left <= 0.0f) continue;
        const int spots = k ? 2 : 3;
        for (int i = 0; i < spots; ++i)
        {
            const float a = 6.2832f * Hash01(v.seed * 17u + i * 5u), rim = k ? 0.75f : 0.98f, big = (0.35f + 0.65f * Hash01(v.seed * 19u + i)) * Smooth01(left * 2.2f - 0.35f * i);
            if (big <= 0.02f) continue;
            const Vector3 root = {v.nozzle.x + rim * cosf(a), v.nozzle.y + 0.12f, v.nozzle.z + rim * sinf(a)};
            for (int j = 0; j < 6; ++j)
            {
                const unsigned h = v.seed + i * 131u + j * 97u + k * 7u;
                const float u = fmodf(time * (1.1f + 0.5f * Hash01(h)) + Hash01(h + 1u), 1.0f), flick = 0.65f + 0.35f * sinf(time * (15.0f + 9.0f * Hash01(h + 2u)) + 6.0f * Hash01(h + 3u));
                render::Flame({root.x + 0.30f * u * sinf(time * 5.0f + h), root.y + 2.7f * big * u, root.z + 0.30f * u * cosf(time * 4.3f + h)}, (1.05f - 0.55f * u) * (0.4f + 0.6f * big),
                              {255, (unsigned char)(176 - 90 * u), (unsigned char)(88 - 60 * u), 255}, 0.60f * (1.0f - u) * flick * (0.4f + 0.6f * big), h);
            }
            render::Glow(root, 4.2f * big, {255, 140, 60, 255}, 0.20f * big * (0.85f + 0.15f * sinf(time * 19.0f + i)));
        }
    }
}
}