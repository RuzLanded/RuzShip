// The banked turn over the sea: the shape of the way, worked out once.

#include "approach.h"
#include "util.h"
#include <vector>

namespace
{
const float STRAIGHT = 68.0f;       // the last bit, level with the arms
const float TURN = 240.0f;          // the big turn to the right, tighter towards its end
const float VEER = 125.0f;          // before it, out to the left
const float STEP = 1.0f;

struct Track { std::vector<ShipPlace> at; float length = 0.0f, sea = 0.0f; };

// Backwards from the tower; veer = how far it swings to the left first (rad). Returns where that ends north or south.
float Lay(float veer, std::vector<ShipPlace> &out)
{
    auto turn = [](float t) { return t <= 0.0f || t >= 1.0f ? 0.0f : Smooth01(t / 0.22f) * Smooth01((1.0f - t) / 0.40f) * (1.35f - 0.75f * t); };
    auto swing = [](float t) { return t <= 0.0f || t >= 1.0f ? 0.0f : sinf(MY_PI * t) * sinf(MY_PI * t); };
    float a = 0.0f, b = 0.0f;
    const int n = (int)((STRAIGHT + TURN + VEER) / STEP) + 1;
    for (int i = 0; i < n; ++i) { const float u = i * STEP; a += turn((u - STRAIGHT) / TURN) * STEP; b += swing((u - STRAIGHT - TURN) / VEER) * STEP; }
    ShipPlace p;
    p.heading = MY_PI;
    out.clear();
    for (int i = 0; i < n; ++i)
    {
        const float u = i * STEP;
        p.bend = turn((u - STRAIGHT) / TURN) * (MY_PI + veer) / a - swing((u - STRAIGHT - TURN) / VEER) * veer / b;
        p.c = cosf(p.heading); p.s = sinf(p.heading); p.from = -u;
        out.push_back(p);
        const float mid = p.heading - 0.5f * p.bend * STEP;
        p.x -= cosf(mid) * STEP; p.z -= sinf(mid) * STEP;
        p.heading -= p.bend * STEP;
    }
    return p.z;
}

const Track &TheTrack()
{
    static const Track track = []()
    {
        Track t;
        float lo = 0.0f, hi = 1.4f;             // it has to join the line on which it came in
        for (int i = 0; i < 40; ++i) { const float mid = 0.5f * (lo + hi); (Lay(mid, t.at) < 0.0f ? lo : hi) = mid; }
        ShipPlace &end = t.at.back();
        end.heading = end.z = end.bend = end.s = 0.0f; end.c = 1.0f;
        t.length = -end.from + end.x;
        // Offshore, on the first half of the turn: to the north of where a booster would lie.
        for (const ShipPlace &p : t.at) if (p.heading < 0.9f && p.x > 100.0f) { t.sea = p.from; break; }
        return t;
    }();
    return track;
}
}

static ShipPlace Along(float way)
{
    const std::vector<ShipPlace> &t = TheTrack().at;
    ShipPlace p;
    if (way >= 0.0f)                            // straight on past the tower
    {
        p = t.front(); p.x -= way; p.from = way;
        return p;
    }
    const float f = -way / STEP;
    const int i = (int)f;
    if (i + 1 >= (int)t.size()) { p = t.back(); p.x += way - p.from; p.from = way; return p; }
    const ShipPlace &a = t[i], &b = t[i + 1];
    const float u = f - i;
    p.x = LerpF(a.x, b.x, u); p.z = LerpF(a.z, b.z, u); p.bend = LerpF(a.bend, b.bend, u); p.heading = LerpF(a.heading, b.heading, u);
    p.c = cosf(p.heading); p.s = sinf(p.heading); p.from = way;
    return p;
}

ShipPlace TrackAt(float way, float size)
{
    ShipPlace p = Along(way / size);
    p.x *= size; p.z *= size; p.bend /= size; p.from = way;
    return p;
}
float SwoopLength(float size) { return size * TheTrack().length; }
float SwoopSea(float size) { return size * TheTrack().sea; }
float SwoopX(const Simulation &s, float way) { return TrackAt(way, s.swoopSize).x; }

float ChaseYaw(const Simulation &s)
{
    if (!s.swoop || s.shipCaught || s.shipCrashed || s.shipSplashed || s.shipDivert) return 0.0f;
    const float in = Smooth01((s.shipX + SwoopLength(s.swoopSize) + 90.0f) / 110.0f), out = Smooth01((195.0f - s.shipY) / 125.0f);
    return LerpF(-in * (1.15f + PlaceOf(s).heading), -2.0f * MY_PI, out);
}

float ChaseHigh(const Simulation &s)
{
    if (!s.swoop || s.shipCaught || s.shipCrashed || s.shipSplashed || s.shipDivert) return 0.0f;
    return Smooth01((PlaceOf(s).heading - 1.7f) / 1.3f) * Smooth01((s.shipY - 75.0f) / 110.0f);
}

float RollOf(const Simulation &s)
{
    const float r = s.shipRoll < 0.0f ? -Smooth01(-s.shipRoll) : Smooth01(s.shipRoll);
    return -MY_PI * 0.5f * r + s.shipBank + s.shipOut.bank;
}