// Wreckage: rigid pieces of the hull after a breakup.

#include "wreck.h"
#include "config.h"
#include "util.h"

void BreakUp(Wreck &w, const std::vector<Fragment> &bits, Vector3 centre, float height, float rotation, float roll, Vector3 vel, float force)
{
    if (w.size() > 160) w.clear();
    const Matrix hull = MatrixMultiply(MatrixRotateY(roll), MatrixRotateZ(-rotation));
    for (const Fragment &f : bits)
    {
        WreckPiece p;
        p.bit = &f;
        const Vector3 off = Vector3Transform({f.at.x, f.at.y - height * 0.5f, f.at.z}, hull);
        p.pos = VAdd(centre, off);
        // Outwards from the axis, harder near the middle where the tanks burst.
        const Vector3 out = Vector3Transform(Vector3Normalize({f.at.x + 0.01f, 0.35f * (f.at.y / height - 0.4f), f.at.z}), hull);
        const float push = force * RandF(4.0f, 15.0f) * (1.25f - 0.6f * fabsf(f.at.y / height - 0.45f));
        p.vel = {vel.x + out.x * push + RandF(-2, 2), vel.y + out.y * push + force * RandF(1.0f, 11.0f), vel.z + out.z * push + RandF(-2, 2)};
        p.axis = Vector3Normalize({RandF(-1, 1), RandF(-1, 1), RandF(-1, 1) + 0.01f});
        p.spin = RandF(1.0f, 6.5f) / std::max(f.reach, 0.5f);
        p.life = RandF(60.0f, 90.0f);
        const bool big = f.round > 0.0f;
        p.burn = RandF(0, 1) < (big ? 0.95f : 0.55f) ? RandF(4.0f, big ? 26.0f : 15.0f) : 0.0f;
        if (big) { p.vel = Vector3Scale(p.vel, 0.62f); p.spin *= 0.8f; }
        p.turn = hull;
        p.down = false;
        w.push_back(p);
    }
}

void UpdateWreck(Wreck &w, std::vector<Particle> &P, float dt, float gravity, float air, int planet)
{
    if (dt <= 0.0f) return;
    for (size_t i = 0; i < w.size();)
    {
        WreckPiece &p = w[i];
        p.life -= dt;
        p.burn -= dt;
        if (p.life <= 0.0f) { w[i] = w.back(); w.pop_back(); continue; }

        if (!p.down)
        {
            // Light sheets are braked hard by the air and flutter.
            const float drag = 0.012f * std::min(air, 1.4f) / std::max(p.bit->reach * 0.6f, 0.4f), v = Vector3Length(p.vel);
            const float k = 1.0f / (1.0f + drag * v * dt);
            p.vel = Vector3Scale(p.vel, k);
            p.vel.y -= gravity * dt;
            p.pos = VAdd(p.pos, Vector3Scale(p.vel, dt));
            p.turn = MatrixMultiply(p.turn, MatrixRotate(p.axis, p.spin * dt));
        }

        const bool sea = OverSea(planet, p.pos.x);
        // Whole sections lie on their side and roll; torn sheets lie flat.
        const Vector3 along = Vector3Normalize({p.turn.m4, p.turn.m5, p.turn.m6});
        const float flat = sqrtf(std::max(1.0f - along.y * along.y, 0.0f));
        const float rest = p.bit->round > 0.0f ? p.bit->half * fabsf(along.y) + p.bit->round * flat : 0.22f * p.bit->reach;
        const float floor = (sea ? SEA_Y : GROUND_Y) + (sea ? 0.0f : rest);
        if (!sea && p.bit->round > 0.0f && p.pos.y < floor + 0.05f && fabsf(along.y) > 0.03f && flat > 0.02f)
        {
            const Vector3 over = Vector3Normalize(Vector3CrossProduct(along, {0.0f, along.y > 0.0f ? -1.0f : 1.0f, 0.0f}));
            p.turn = MatrixMultiply(p.turn, MatrixRotate(over, std::min((0.25f + 1.5f * flat) * sqrtf(gravity / 9.8f) * dt, asinf(ClampF(fabsf(along.y), 0.0f, 1.0f)))));
            p.down = false;
        }
        if (air <= 0.0f) p.burn = std::min(p.burn, 1.2f);       // nothing to burn with
        if (p.pos.y < floor && sea)
        {
            if (!p.down)
            {
                for (int k = 0; k < (int)(5 + 9 * p.bit->reach); ++k)
                    SpawnParticle(P, {p.pos.x + RandF(-0.5f, 0.5f), SEA_Y + 0.2f, p.pos.z + RandF(-0.5f, 0.5f)}, {RandF(-2, 2), RandF(4, 11) * std::min(p.bit->reach, 1.5f), RandF(-2, 2)}, RandF(0.8f, 1.7f), RandF(0.25f, 0.6f), P_SPRAY);
                p.down = true; p.burn = 0.0f;
                p.life = std::min(p.life, 2.0f);
            }
            p.pos.y -= 1.2f * dt;
        }
        else if (p.pos.y < floor)
        {
            p.pos.y = floor;
            const float hit = -p.vel.y;
            if (hit > 5.0f)
                for (int k = 0; k < 5; ++k) SpawnParticle(P, p.pos, {RandF(-3, 3), RandF(0.5f, 3), RandF(-3, 3)}, RandF(0.8f, 1.8f), RandF(0.4f, 0.9f), P_SMOKE, 0.1f);
            p.vel = {p.vel.x * 0.62f, hit > 1.5f ? hit * 0.24f : 0.0f, p.vel.z * 0.62f};
            if (hit > 9.0f && p.bit->round > 0.0f) for (int k = 0; k < 10; ++k) SpawnParticle(P, p.pos, {RandF(-7, 7), RandF(2, 9), RandF(-7, 7)}, RandF(0.4f, 1.2f), RandF(0.08f, 0.16f), P_SPARK);
            p.spin *= p.bit->round > 0.0f ? 0.25f : 0.55f;
            if (hit < 1.5f && fabsf(p.vel.x) + fabsf(p.vel.z) < 0.5f) p.down = true;
        }

        const float fire = std::min(p.burn * 0.5f, 1.0f) * (p.down ? 0.55f : 1.0f) * (p.bit->round > 0.0f ? 1.8f : 1.0f);
        if (p.burn > 0.0f && RandF(0, 1) < 34.0f * fire * dt)
            SpawnParticle(P, VAdd(p.pos, {RandF(-0.6f, 0.6f) * p.bit->round, 0.5f * p.bit->round, RandF(-0.6f, 0.6f) * p.bit->round}), {p.vel.x * 0.35f + RandF(-0.6f, 0.6f), p.vel.y * 0.35f + RandF(0, 1.5f), p.vel.z * 0.35f + RandF(-0.6f, 0.6f)}, RandF(0.25f, 0.6f), RandF(0.3f, 0.7f) * std::min(p.bit->reach, 1.4f), P_FIRE);
        if (p.burn > 0.0f && air > 0.0f && RandF(0, 1) < 9.0f * fire * dt)
            SpawnParticle(P, p.pos, {p.vel.x * 0.15f, 1.0f, p.vel.z * 0.15f}, RandF(1.6f, 3.8f), RandF(0.4f, 0.9f) * (p.bit->round > 0.0f ? 1.6f : 1.0f), P_SOOT, 0.5f);
        ++i;
    }
}

void DrawWreck(const Wreck &w, float originY)
{
    for (const WreckPiece &p : w)
        DrawFragment(*p.bit, MatrixMultiply(p.turn, MatrixTranslate(p.pos.x, p.pos.y - originY, p.pos.z)), ClampF(p.burn * 0.25f, 0.0f, 0.7f));
}
