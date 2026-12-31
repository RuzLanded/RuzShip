// Particle system: smoke, fire, sparks, plasma, vented propellant, debris, explosions.

#include "config.h"
#include "util.h"
#include "particles.h"
#include "raymath.h"
#include "renderer.h"
#include "geo.h"
#include "aero.h"

void SpawnParticle(std::vector<Particle> &P, Vector3 pos, Vector3 vel,
                   float life, float size, ParticleKind kind, float warm)
{
    if (P.size() >= MAX_PARTICLES) return;
    P.push_back({pos, vel, life, life, size, kind, warm,
                 (unsigned)GetRandomValue(0, 1 << 20)});
}

float AirHold(int planet, float y)
{
    // A trace of air is enough to hold thin gas back. Where even that is gone it flies on, and falls, with the rocket.
    static int known = -1;
    static float hold[65];
    if (known != planet)
    {
        known = planet;
        for (int i = 0; i < 65; ++i) hold[i] = Smooth01((log10f(std::max(aero::At(planet, 200.0f * i).press, 1e-6f)) + 2.5f) / 1.5f);
    }
    if (y < 300.0f) return 1.0f;            // dust and steam near the ground have their own ways
    const float u = std::min(y / 200.0f, 63.99f);
    const int i = (int)u;
    return LerpF(1.0f, LerpF(hold[i], hold[i + 1], u - (float)i), Smooth01((y - 300.0f) / 300.0f));
}

void UpdateParticles(std::vector<Particle> &P, float dt, float g, bool sea, int planet, Vector3 wind)
{
    if (dt <= 0.0f) return;
    const float rush = hypotf(wind.x, wind.z);

    for (size_t i = 0; i < P.size();)
    {
        Particle &p = P[i];
        // Made in this frame, after the rocket has moved: it already is where it belongs. One more step and the fire
        // of a rocket at 1.6 km/s would start metres ahead of it.
        const bool born = p.life >= p.maxLife;
        p.life -= dt;
        const float held = AirHold(planet, p.pos.y) * dt;

        if (p.life <= 0.0f)
        {
            P[i] = P.back();
            P.pop_back();
            continue;
        }
        if (born) { ++i; continue; }
        // A puff of gas in a wind of kilometres a second is torn apart at once.
        if (rush > 40.0f && (p.kind == P_VENT || p.kind == P_SMOKE)) p.life -= dt * 0.05f * rush * std::min(60.0f * held / dt, 1.0f);

        if (p.kind == P_SMOKE)
        {
            float d = expf(-0.8f * held);
            p.vel.x = LerpF(wind.x, p.vel.x, d); p.vel.y *= d; p.vel.z = LerpF(wind.z, p.vel.z, d);
            p.vel.y += 0.8f * held - g * (dt - held);
        }
        else if (p.kind == P_CLOUD)
        {
            // Big billowing clouds: spread out low and slowly rise.
            float dh = expf(-0.45f * dt);
            p.vel.x *= dh;
            p.vel.z *= dh;
            p.vel.y = p.vel.y * expf(-1.2f * dt) + 0.45f * dt;
        }
        else if (p.kind == P_VENT)
        {
            // Vented propellant: hangs in the air and slowly billows out.
            float d = expf(-0.35f * held);
            p.vel.x = LerpF(wind.x, p.vel.x, d); p.vel.y *= d; p.vel.z = LerpF(wind.z, p.vel.z, d);
            p.vel.y -= g * (dt - held);
        }
        else if (p.kind == P_DIVERTER)
        {
            // Exhaust-driven ground wash remains strongly aligned with +X.
            p.vel.x *= expf(-0.12f * dt);
            p.vel.y = p.vel.y * expf(-0.9f * dt) + 0.18f * dt;
            p.vel.z *= expf(-0.75f * dt);
        }
        else if (p.kind == P_SOOT)
        {
            const float d = expf(-0.5f * dt);
            p.vel.x *= d; p.vel.z *= d;
            p.vel.y = p.vel.y * d + 1.6f * dt;
        }
        else if (p.kind == P_SPRAY)
        {
            const float d = expf(-0.7f * dt);
            p.vel.x *= d; p.vel.z *= d;
            p.vel.y = p.vel.y * d - g * dt;
        }
        else if (p.kind == P_FIRE || p.kind == P_PLASMA)
        {
            float d = expf(-0.6f * held);
            p.vel.x *= d; p.vel.y *= d; p.vel.z *= d;
            p.vel.y -= g * (dt - held);
        }
        else if (p.kind == P_SPARK)
        {
            float d = expf(-0.5f * held);
            p.vel.x *= d; p.vel.z *= d;
            p.vel.y = p.vel.y * d - 0.3f * g * dt;
        }
        else
        {
            p.vel.y -= g * dt;
        }

        const float before = p.pos.y;
        p.pos.x += p.vel.x * dt;
        p.pos.y += p.vel.y * dt;
        p.pos.z += p.vel.z * dt;

        // The launch deck, or the ground around it.
        const bool deck = before >= DECK_TOP && fabsf(p.pos.x) < DECK_HALF && fabsf(p.pos.z) < DECK_HALF;
        const float floor = deck ? DECK_TOP : ((sea && p.pos.x > COAST_X + 4.0f) ? SEA_Y : GROUND_Y) + 0.15f;
        if (p.pos.y < floor)
        {
            // Water swallows spray and wreckage.
            if (p.kind == P_SPRAY || (p.kind == P_DEBRIS && floor < GROUND_Y)) p.life = std::min(p.life, 0.12f);
            p.pos.y = floor;

            if (p.kind == P_CLOUD)
            {
                p.vel.y = std::max(p.vel.y, 0.0f) * 0.2f;
            }
            else
            {
                p.vel.y *= -0.3f;
                p.vel.x *= 0.6f;
                p.vel.z *= 0.6f;
            }
        }

        ++i;
    }
}

void DrawDebris(const std::vector<Particle> &P)
{
    geo::Moving moving;
    for (const Particle &p : P)
        if (p.kind == P_DEBRIS) geo::Cube(p.pos, p.size * (0.5f + (p.seed & 7u) * 0.16f), p.size * 0.22f, p.size * (0.4f + ((p.seed >> 3) & 7u) * 0.12f), {64, 66, 70, 255});
}

// Hands every particle to the sprite renderer.
void DrawParticles(const std::vector<Particle> &P, const Mover *movers, int count)
{
    for (const Particle &p : P)
    {
        const float f = p.life / p.maxLife, age = p.maxLife - p.life;
        const float in = ClampF(age * 7.0f, 0.0f, 1.0f);       // no popping

        switch (p.kind)
        {
            case P_SMOKE:
            {
                const float w = ClampF(p.warm * f, 0.0f, 1.0f);
                const Color c = {(unsigned char)(196 + 55 * w), (unsigned char)(194 - 30 * w), (unsigned char)(194 - 100 * w), 255};
                render::Smoke(p.pos, p.size * (1.0f + (1.0f - f) * 3.2f), c, 0.62f * f * in, p.seed);
                break;
            }
            case P_CLOUD:
            {
                const float w = ClampF(p.warm * f, 0.0f, 1.0f);
                const Color c = {(unsigned char)(232 + 20 * w), (unsigned char)(235 - 40 * w), (unsigned char)(238 - 90 * w), 255};
                render::Smoke(p.pos, p.size * (1.0f + (1.0f - f) * 2.6f), c, ClampF(f * 1.7f, 0.0f, 1.0f) * 0.72f * in, p.seed);
                break;
            }
            case P_DIVERTER:
                render::Smoke(p.pos, p.size * (1.2f + (1.0f - f) * 2.4f), {222, 226, 230, 255},
                              ClampF(f * 1.5f, 0.0f, 1.0f) * 0.50f * in, p.seed);
                break;
            case P_VENT:
                render::Smoke(p.pos, p.size * (1.0f + (1.0f - f) * 4.5f), {240, 246, 255, 255},
                              ClampF(f * 1.6f, 0.0f, 1.0f) * 0.34f * in, p.seed);
                break;
            case P_SPRAY:
                render::Smoke(p.pos, p.size * (0.8f + (1.0f - f) * 1.9f), {236, 243, 248, 255}, ClampF(f * 2.0f, 0.0f, 1.0f) * 0.60f * in, p.seed);
                break;
            case P_SOOT:
                render::Smoke(p.pos, p.size * (1.0f + (1.0f - f) * 3.4f), {(unsigned char)(48 + 70 * p.warm * f), 44, 42, 255}, 0.66f * f * in, p.seed);
                break;
            case P_FIRE:
            {
                Vector3 way = p.vel;
                for (int i = 0; i < count; ++i)
                    if (Vector3Distance(p.pos, movers[i].at) < 16.0f) { way = Vector3Subtract(p.vel, movers[i].vel); break; }
                render::Flame(p.pos, p.size * (0.7f + 1.1f * (1.0f - f)),
                              {255, (unsigned char)(60 + 130 * f), (unsigned char)(16 + 70 * f * f), 255}, f * 0.85f, p.seed, way);
                break;
            }
            case P_PLASMA:
                render::Flame(p.pos, p.size * (0.5f + 0.9f * f),
                              {255, (unsigned char)(70 + 80 * f), (unsigned char)(150 + 40 * (1.0f - f)), 255}, f * 0.45f, p.seed);
                break;
            case P_SPARK:
                render::Glow(p.pos, p.size * 1.8f, {255, 190, 100, 255}, f);
                break;
            default: break;
        }
    }
}

void Explode(std::vector<Particle> &P, Vector3 pos, float scale)
{
    for (int i = 0; i < 90; ++i)
    {
        Vector3 d = {RandF(-1, 1), RandF(-0.2f, 1.0f), RandF(-1, 1)};
        float sp = RandF(3, 14) * scale;
        SpawnParticle(P, pos, {d.x * sp, d.y * sp, d.z * sp},
                      RandF(0.5f, 1.4f), RandF(0.5f, 1.4f) * scale, P_FIRE);
    }
    for (int i = 0; i < 70; ++i)
    {
        Vector3 d = {RandF(-1, 1), RandF(0.0f, 1.0f), RandF(-1, 1)};
        float sp = RandF(1, 6) * scale;
        SpawnParticle(P, pos, {d.x * sp, d.y * sp, d.z * sp},
                      RandF(2.0f, 4.5f), RandF(1.0f, 2.2f) * scale, P_SMOKE);
    }
    for (int i = 0; i < 22; ++i)
    {
        Vector3 d = {RandF(-1, 1), RandF(0.3f, 1.2f), RandF(-1, 1)};
        float sp = RandF(5, 18) * scale;
        SpawnParticle(P, pos, {d.x * sp, d.y * sp, d.z * sp},
                      RandF(2.5f, 5.0f), RandF(0.15f, 0.5f), P_DEBRIS);
    }
}

// Ground shockwave: a ring of fast dust plus big billowing clouds.
void Shockwave(std::vector<Particle> &P, Vector3 center, float power)
{
    for (int i = 0; i < 90; ++i)
    {
        float a = RandF(0.0f, 2.0f * MY_PI);
        float sp = RandF(14.0f, 30.0f) * power;
        SpawnParticle(P,
            {center.x + cosf(a) * 3.0f, center.y, center.z + sinf(a) * 3.0f},
            {cosf(a) * sp, RandF(0.2f, 1.5f), sinf(a) * sp},
            RandF(5.0f, 10.0f), RandF(2.6f, 5.0f) * power, P_CLOUD, RandF(0.4f, 1.0f));
    }

    for (int i = 0; i < 70; ++i)
    {
        float a = RandF(0.0f, 2.0f * MY_PI);
        float sp = RandF(25.0f, 45.0f) * power;
        SpawnParticle(P,
            {center.x + cosf(a) * 2.0f, center.y + 0.3f, center.z + sinf(a) * 2.0f},
            {cosf(a) * sp, RandF(0.2f, 2.0f), sinf(a) * sp},
            RandF(2.0f, 4.0f), RandF(0.9f, 1.8f) * power, P_SMOKE);
    }
}


void Splash(std::vector<Particle> &P, Vector3 c, float power, float len)
{
    auto along = [&]() { return c.x + RandF(-0.5f, 0.5f) * len; };
    for (int i = 0; i < (int)(130 * power); ++i)            // crown
    {
        const float a = RandF(0.0f, 2.0f * MY_PI), sp = RandF(4.0f, 13.0f) * power;
        SpawnParticle(P, {along() + 1.2f * cosf(a), c.y + 0.2f, c.z + 1.2f * sinf(a)}, {cosf(a) * sp, RandF(7.0f, 19.0f) * power, sinf(a) * sp},
                      RandF(1.3f, 2.9f), RandF(0.35f, 0.9f), P_SPRAY);
    }
    for (int i = 0; i < (int)(60 * power); ++i)             // column
        SpawnParticle(P, {along(), c.y + 0.2f, c.z + RandF(-0.9f, 0.9f)}, {RandF(-2.0f, 2.0f), RandF(12.0f, 27.0f) * power, RandF(-2.0f, 2.0f)},
                      RandF(1.6f, 3.2f), RandF(0.6f, 1.3f), P_SPRAY);
    for (int i = 0; i < (int)(46 * power); ++i)             // mist that hangs about
    {
        const float a = RandF(0.0f, 2.0f * MY_PI), sp = RandF(2.0f, 9.0f) * power;
        SpawnParticle(P, {along(), c.y + 0.4f, c.z}, {cosf(a) * sp, RandF(0.5f, 3.0f), sinf(a) * sp}, RandF(2.5f, 5.5f), RandF(1.2f, 2.4f), P_CLOUD);
    }
}

// Liftoff wash: leaves through the two ends of the flame trench.
// Unlike Shockwave(), this does not create a radial ring of huge clouds.
void DiverterBlast(std::vector<Particle> &P, Vector3 center, float power)
{
    // Split the launch wash into equal streams through the +X and -X
    // diverters instead of creating a radial cloud around the mount.
    for (int side = -1; side <= 1; side += 2)
    {
        const float dir = (float)side;
        const int count = (int)(64.0f * power);
        for (int i = 0; i < count; ++i)
        {
            float lane = RandF(-1.5f, 1.5f);
            float x = RandF(4.5f, 7.8f);
            float speed = RandF(10.0f, 19.0f) * power;
            SpawnParticle(P,
                {center.x + dir * x, center.y + RandF(-0.05f, 0.35f), center.z + lane},
                {dir * speed, RandF(0.1f, 1.0f), RandF(-0.8f, 0.8f)},
                RandF(2.8f, 4.8f), RandF(0.72f, 1.25f), P_DIVERTER,
                RandF(0.0f, 0.10f));
        }
    }
}
