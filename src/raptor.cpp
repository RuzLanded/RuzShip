// Raptor engines and exhaust plumes (nozzles, layered flames, Mach diamonds, merged cluster plume).

#include "config.h"
#include "util.h"
#include "raptor.h"
#include "nozzle.h"
#include "renderer.h"

void BoosterEngine(int i, float &x, float &z, float &r)
{
    const float TWO_PI = 2.0f * MY_PI;
    r = 0.128f;

    if (i < 3)
    {
        float a = MY_PI * 0.5f + TWO_PI * i / 3.0f;
        x = 0.19f * cosf(a);
        z = 0.19f * sinf(a);
    }
    else if (i < 13)
    {
        float a = TWO_PI * (i - 3) / 10.0f;
        x = 0.54f * cosf(a);
        z = 0.54f * sinf(a);
    }
    else
    {
        float a = TWO_PI * (i - 13) / 20.0f + 0.1f;
        x = 0.895f * cosf(a);
        z = 0.895f * sinf(a);
    }
}

void DrawPart(Vector3 a, Vector3 b, float radiusA, float radiusB, Color color)
{
    DrawCylinderEx(a, b, radiusA, radiusB, 20, color);
}

void DrawEngine(Vector3 p, float radius, bool active, float flameLength, float seed)
{
    (void)flameLength;
    (void)seed;

    DrawPart(p, {p.x, p.y - 0.65f, p.z}, radius * 0.6f, radius, DARK_STEEL);

    // Bright lavender throat when lit, black when cold
    DrawCylinder({p.x, p.y - 0.66f, p.z}, radius * 0.9f, radius * 0.9f,
                 0.05f, 24, active ? Color{225, 200, 255, 255} : BLACK);
}

Vector3 BellAt(Vector3 nozzle, Vector3 axis, int i, bool booster, float roll, float heading, float &r, float out)
{
    const float hc = cosf(heading), hs = sinf(heading), along = axis.x * hc + axis.z * hs;       // in the plane of its flight
    float x, z;
    if (booster) BoosterEngine(i, x, z, r);
    else
    {
        const float a = 2.0f * MY_PI * i / 3.0f + MY_PI / 2.0f + (i < 3 ? 0.0f : MY_PI / 3.0f) - roll, d = i < 3 ? 0.215f : 0.665f;
        x = d * cosf(a); z = d * sinf(a); r = i < 3 ? 0.15f : 0.285f;
    }
    const float ox = -axis.y * x + along * out;
    return {nozzle.x + ox * hc - z * hs, nozzle.y + along * x + axis.y * out, nozzle.z + ox * hs + z * hc};
}

// Bright spot in every lit bell, so the engine count can be read from below.
static void LitBells(Vector3 nozzle, Vector3 axis, float thr, unsigned long long lit, bool booster, float roll = 0.0f, float heading = 0.0f)
{
    for (int i = 0; i < (booster ? BOOSTER_ENGINES : 6); ++i)
    {
        if (!((lit >> i) & 1ull)) continue;
        float r;
        const Vector3 at = BellAt(nozzle, axis, i, booster, roll, heading, r, 0.22f);
        render::Glow(at, r * 2.0f, {255, 214, 190, 255}, 0.45f * (0.4f + 0.6f * thr));
    }
}

namespace
{
// The pressures turned into a shape. bells = radius of one engine, together = of the whole cluster.
struct Cluster { float radius, bells; int engines; bool vacuum; };
nozzle::Jet Fill(render::PlumeLook &k, const Cluster &c, float thr, const Outside &air)
{
    const nozzle::Jet j = nozzle::Behind(nozzle::Raptor(c.vacuum), 0.3f + 0.7f * thr, air.press + air.ram);
    const float n = (float)std::max(c.engines, 1), all = sqrtf(n) * c.bells;       // all of them as one bell
    const float lip = tanf(ClampF(j.turn, -0.30f, 1.10f));
    k.radius = c.radius;
    k.grow = std::max(all * std::min(j.grow, 60.0f), 0.86f * c.radius);
    k.slope = lip;
    k.thin = 1.0f - Smooth01((log10f(std::max(air.press + air.ram, 0.5f)) - 1.3f) / 2.2f);      // below 20 Pa nothing holds it, above 3 kPa the air does
    k.burn = powf(ClampF(air.oxygen, 0.0f, 1.0f), 0.45f);
    k.mix = 0.055f * (1.0f - k.thin);
    k.fan = std::min(j.limit, 2.7f); k.sharp = 2.0f / (nozzle::Raptor(c.vacuum).gamma - 1.0f);
    k.thr = thr;
    return j;
}
render::JetRing Ring(const nozzle::Jet &j, int count, int first, float dist, float phase, float bell)
{
    render::JetRing r;
    r.count = count; r.first = first; r.dist = dist; r.phase = phase; r.bell = bell;
    r.grow = bell * std::min(j.grow, 60.0f); r.slope = tanf(ClampF(j.turn, -0.30f, 1.10f));
    r.cell = bell * j.cell * 0.55f;                 // the first ones are closer together: the core is not all supersonic yet
    r.shocks = 0.35f + 0.65f * j.shocks;
    return r;
}
// How long the flame is: the core the air has not reached yet, and as much again burning out.
float LengthOf(const render::PlumeLook &k, const nozzle::Jet &j, const Cluster &c, float thr, const Outside &air)
{
    const nozzle::Jet sea = nozzle::Behind(nozzle::Raptor(c.vacuum), 1.0f, 101325.0f);
    const float n = (float)std::max(c.engines, 1), all = sqrtf(n) * c.bells;
    const float held = (n > 8.0f ? 0.98f : 1.35f) * all * std::min(j.core, 1.75f * sea.core) * (0.55f + 0.45f * thr);
    float l = LerpF(held, std::max(held, 21.0f * c.radius), k.thin);
    if (air.ram > 100.0f)       // into the wind: only as far as it is stronger. Vehicles are drawn twice the size.
        l = std::min(l, std::max(0.2f * 2.2f * nozzle::Reach(n * j.thrust, air.ram), 5.0f * c.radius));
    return l;
}
}

void DrawBoosterExhaust(Vector3 nozzle, Vector3 axis, float thr, const Outside &air, float engines, unsigned long long lit, float room)
{
    if (thr < 0.02f || !lit) return;
    int inner = 0, middle = 0, outer = 0;
    for (int i = 0; i < BOOSTER_ENGINES; ++i) if ((lit >> i) & 1ull) (i < 3 ? inner : (i < 13 ? middle : outer))++;
    const float bell = 0.128f, share = sqrtf(std::max(engines, 1.0f) / 33.0f);
    render::PlumeLook k;
    const Cluster c = {(outer ? 0.895f : (middle ? 0.54f : (inner > 1 ? 0.19f : 0.02f))) + bell, bell, inner + middle + outer, false};
    const nozzle::Jet j = Fill(k, c, thr, air);
    k.at = nozzle; k.axis = axis; k.lit = lit; k.seed = 3.0f;
    k.sideX = {-axis.y, axis.x, 0.0f}; k.sideZ = {0.0f, 0.0f, 1.0f};
    k.ring[0] = Ring(j, 3, 0, 0.19f, MY_PI * 0.5f, bell);
    k.ring[1] = Ring(j, 10, 3, 0.54f, 0.0f, bell);
    k.ring[2] = Ring(j, 20, 13, 0.895f, 0.1f, bell);
    k.apart = 5.5f;
    const float full = LengthOf(k, j, c, thr, air);
    k.length = std::min(full, std::max(room * 1.15f + 2.0f, 3.0f));
    k.splash = ClampF(1.0f - k.length / full, 0.0f, 1.0f) + 0.5f * Smooth01(air.ram / 60000.0f);
    render::Plume(k);

    const float radius = LerpF(0.16f, 1.12f, share), glow = 1.0f - 0.55f * k.thin;
    const Color warm = LerpColor({200, 196, 255, 255}, {255, 190, 150, 255}, k.burn), wide = LerpColor({120, 126, 255, 255}, {255, 130, 80, 255}, k.burn);
    render::Glow({nozzle.x + axis.x * 0.8f, nozzle.y + axis.y * 0.8f, 0.0f}, radius * 3.0f, warm, 0.20f * thr * glow);
    render::Glow({nozzle.x + axis.x * 3.0f, nozzle.y + axis.y * 3.0f, 0.0f}, radius * 8.0f, wide, 0.06f * thr * glow);
    LitBells(nozzle, axis, thr, lit, true);
}

void DrawLastJet(Vector3 bell, Vector3 axis, float radius, float strength, const Outside &air, float seed)
{
    if (strength <= 0.02f) return;
    render::PlumeLook k;
    const Cluster c = {radius, radius, 1, false};
    const nozzle::Jet j = Fill(k, c, strength, air);
    k.at = bell; k.axis = axis; k.seed = seed;
    k.ring[0] = Ring(j, 1, 0, 0.0f, 0.0f, radius);
    k.apart = 6.0f * radius;
    k.length = radius * LerpF(5.0f, 26.0f, strength);
    render::Plume(k);
}
float LanderThruster(int i) { return (90.0f * (i / 3) + 13.5f * (i % 3 - 1)) * DEG2RAD; }

void DrawLanderExhaust(float x, float baseY, float pitch, float thr, float ground)
{
    if (thr < 0.02f) return;
    const float cp = cosf(pitch), sp = sinf(pitch), mid = SHIP_HEIGHT * 0.5f;
    auto turn = [&](Vector3 q) { return Vector3{q.x * cp + q.y * sp, -q.x * sp + q.y * cp, q.z}; };
    for (int i = 0; i < LANDER_THRUSTERS; ++i)
    {
        const float a = LanderThruster(i), c = cosf(a), s = sinf(a), r = 1.17f;
        const Vector3 p = turn({r * c, LANDER_THRUSTER_Y - 0.13f - mid, r * s}), axis = turn({0.36f * c, -0.933f, 0.36f * s});
        const Vector3 at = {x + p.x, baseY + mid + p.y, p.z};
        const float full = 3.4f * (0.55f + 0.45f * thr), length = std::min(full, std::max((at.y - ground) * 1.15f, 1.0f));
        render::PlumeLook k;
        const nozzle::Jet j = Fill(k, {0.062f, 0.062f, 1, false}, 0.35f + 0.65f * thr, {0.0f, 0.0f, 0.0f});
        k.at = at; k.axis = axis; k.seed = 17.0f + i;
        k.ring[0] = Ring(j, 1, 0, 0.0f, 0.0f, 0.062f);
        k.apart = 0.6f; k.length = length; k.splash = ClampF(1.0f - length / full, 0.0f, 1.0f);
        render::Plume(k);
        render::Glow({at.x + axis.x * 0.10f, at.y + axis.y * 0.10f, at.z + axis.z * 0.10f}, 0.30f, {225, 205, 255, 255}, 0.55f * (0.4f + 0.6f * thr));
    }
}

void DrawShipExhaust(Vector3 nozzle, Vector3 axis, float thr, const Outside &air, float engines, float room, float roll, float heading)
{
    if (thr < 0.02f) return;
    const int n = (int)(engines + 0.5f), sea = std::min(n, 3), vac = std::max(n - 3, 0);
    if (n < 1) return;
    const float hc = cosf(heading), hs = sinf(heading), along = axis.x * hc + axis.z * hs, small = 0.15f, big = 0.285f;
    render::PlumeLook k;
    const Cluster c = {vac ? 0.665f + big : 0.215f + small, vac ? 0.24f : small, n, false};
    const nozzle::Jet j = Fill(k, c, thr, air), wide = nozzle::Behind(nozzle::Raptor(true), 0.3f + 0.7f * thr, air.press + air.ram);
    k.at = nozzle; k.axis = axis; k.lit = (1ull << n) - 1ull; k.seed = 11.0f;
    k.sideX = {-axis.y * hc, along, -axis.y * hs}; k.sideZ = {-hs, 0.0f, hc};
    k.ring[0] = Ring(j, 3, 0, 0.215f, MY_PI * 0.5f - roll, small);
    if (vac) k.ring[1] = Ring(wide, 3, 3, 0.665f, MY_PI * 0.5f + MY_PI / 3.0f - roll, big);
    k.apart = vac ? 3.4f : 2.0f;
    (void)sea;
    const float full = LengthOf(k, j, c, thr, air);
    k.length = std::min(full, std::max(room * 1.15f + 2.0f, 2.5f));
    k.splash = ClampF(1.0f - k.length / full, 0.0f, 1.0f) + 0.5f * Smooth01(air.ram / 60000.0f);
    render::Plume(k);

    const float radius = LerpF(0.08f, 0.72f, sqrtf(engines / 6.0f)), glow = 1.0f - 0.5f * k.thin;
    const Color warm = LerpColor({205, 200, 255, 255}, {255, 200, 170, 255}, k.burn), haze = LerpColor({130, 130, 255, 255}, {240, 140, 110, 255}, k.burn);
    render::Glow({nozzle.x + axis.x * 0.6f, nozzle.y + axis.y * 0.6f, nozzle.z + axis.z * 0.6f}, radius * 2.8f, warm, 0.34f * thr * glow);
    render::Glow({nozzle.x + axis.x * 2.0f, nozzle.y + axis.y * 2.0f, nozzle.z + axis.z * 2.0f}, radius * 7.6f, haze, 0.09f * thr * glow);
    LitBells(nozzle, axis, thr, (1ull << n) - 1ull, false, roll, heading);
}