// The air round a hull, made visible (see airflow.h).

#include "airflow.h"
#include "util.h"
#include "raymath.h"
#include "rlgl.h"

namespace
{
const float NOSE = 4.1f;                        // length of the pointed part of Starship (units)

Vector3 Add(Vector3 a, Vector3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
Vector3 Sub(Vector3 a, Vector3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
Vector3 Mul(Vector3 a, float k) { return {a.x * k, a.y * k, a.z * k}; }
float Dot(Vector3 a, Vector3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
float Len(Vector3 a) { return sqrtf(Dot(a, a)); }

struct Field
{
    airflow::Body b;
    Vector3 u, w, across, lee, out;             // nose, wind, its part across the hull, the direction of that, and sideways
    float wa = 0, wn = 0, len = 0, time = 0;    // the parts of the wind along and across the hull
    struct Source { Vector3 at; float m; } src[22];
    int sources = 0;
    // Spheres that fill the hull: the shock wave is the envelope of theirs.
    struct Ball { float along, gap, curve; Vector3 side; } ball[20];
    int balls = 0;
    float tan2 = 0, cot2 = 0;
    bool fast = false;

    explicit Field(const airflow::Body &body, float t) : b(body), time(t)
    {
        u = {b.nose.x, b.nose.y, 0}; w = {b.wind.x, b.wind.y, 0};
        len = airflow::Length(b.hull);
        wa = Dot(w, u);
        across = Sub(w, Mul(u, wa));
        wn = Len(across);
        lee = wn > 0.01f ? Mul(across, 1.0f / wn) : Vector3{-u.y, u.x, 0};
        out = {0, 0, 1};

        // Where the cross-section grows the air has to make room.
        const bool tail = wa > 0.0f;            // the engines go first
        const float R = airflow::SKIN;
        if (tail) src[sources++] = {Add(b.base, Mul(u, 0.5f * R)), 0.25f * R * R * wa};
        const int N = 18;
        const float from = b.hull == aero::BOOSTER ? 0.0f : len - airflow::PerMetre(b.hull) * 19.0f;
        if (b.hull == aero::BOOSTER && !tail) src[sources++] = {Add(b.base, Mul(u, len - 0.5f * R)), 0.25f * R * R * -wa};
        if (b.hull != aero::BOOSTER)
            for (int i = 0; i < N; ++i)
            {
                const float s0 = from + (len - from) * i / N, s1 = from + (len - from) * (i + 1) / N, r0 = airflow::Radius(b.hull, s0), r1 = airflow::Radius(b.hull, s1);
                src[sources++] = {Add(b.base, Mul(u, 0.5f * (s0 + s1))), 0.25f * (r0 * r0 - r1 * r1) * (tail ? -0.6f * wa : -wa)};
            }

        fast = b.mach > 1.02f;
        if (fast)
        {
            const float m2 = b.mach * b.mach, mn2 = std::max(b.mach * wn, 1.03f) * std::max(b.mach * wn, 1.03f);
            tan2 = 1.0f / (m2 - 1.0f); cot2 = m2 - 1.0f;
            const float mix = wn * wn * Smooth01((b.mach * wn - 1.0f) / 0.6f);       // the part that comes across it is what counts there
            const float gap = LerpF(std::min(0.143f * expf(3.24f / m2), 3.0f), std::min(0.386f * expf(4.67f / mn2), 3.0f), mix);
            const float curve = LerpF(1.143f * std::min(expf(0.54f / powf(b.mach - 1.0f, 1.2f)), 14.0f), 1.386f * std::min(expf(1.8f / powf(sqrtf(mn2) - 1.0f, 0.75f)), 14.0f), mix);
            const int K = 18;
            for (int i = 0; i < K; ++i)
            {
                const float s = len * (0.02f + 0.965f * i / (K - 1)), r = std::max(airflow::Radius(b.hull, s), 0.12f);
                const float inset = ClampF(s, r * 0.9f, len - r * 0.4f);
                const Vector3 c = Add(b.base, Mul(u, inset));
                const float a = Dot(c, w);
                ball[balls++] = {a - r * (1.0f + gap), 0, r * curve, Sub(c, Mul(w, a))};
            }
        }
    }

    // How far along the wind the shock wave stands, on the line through this point.
    float Front(Vector3 p) const
    {
        const Vector3 side = Sub(p, Mul(w, Dot(p, w)));
        float best = 1e9f;
        for (int i = 0; i < balls; ++i)
        {
            const Vector3 d = Sub(side, ball[i].side);
            const float q2 = Dot(d, d), c = ball[i].curve;
            best = std::min(best, ball[i].along + c * cot2 * (sqrtf(1.0f + q2 * tan2 / (c * c)) - 1.0f));
        }
        return best;
    }

    Vector3 Velocity(Vector3 p, bool wake) const
    {
        float k = 1.0f;
        if (fast) { k = Smooth01((Dot(p, w) - Front(p)) / 0.30f); if (k <= 0.0f) return w; }
        const Vector3 rel = Sub(p, b.base);
        const float s = Dot(rel, u);
        const Vector3 d = Sub(rel, Mul(u, s));
        const float rho = std::max(Len(d), 1e-3f), r = std::max(airflow::Radius(b.hull, ClampF(s, 0.0f, len - 0.25f)), 0.15f), over = std::max(std::max(-s, s - len), 0.0f);
        const float f = powf(1.0f + over * over / (r * r), -1.5f);
        const Vector3 e = Mul(d, 1.0f / rho);
        Vector3 dv = {0, 0, 0};
        if (wn > 0.01f)
        {
            const float q = f * std::min(r * r / (rho * rho), 1.0f), we = Dot(across, e);
            dv = Add(dv, Mul(Sub(across, Mul(e, 2.0f * we)), q));
        }
        for (int i = 0; i < sources; ++i)
        {
            const Vector3 g = Sub(p, src[i].at);
            const float l2 = std::max(Dot(g, g), 0.05f);
            dv = Add(dv, Mul(g, src[i].m / (l2 * sqrtf(l2))));
        }
        Vector3 v = Add(w, Mul(dv, k));
        if (!wake) return v;

        // Behind the hull the flow has come off: slow air, two vortices, and a restless tail.
        const float xi = Dot(d, lee) / r, eta = Dot(d, out) / r;
        if (wn > 0.12f && xi > 0.0f && f > 0.03f)
        {
            const float wide = 1.0f + 0.12f * xi, g = expf(-(eta * eta) / (wide * wide)), start = Smooth01((xi - 0.5f) / 0.8f);
            v = Sub(v, Mul(across, 0.86f * f * g * start / (1.0f + 0.09f * xi)));
            for (int side = -1; side <= 1; side += 2)
            {
                const float dx = xi - 1.9f, dz = eta - 0.62f * side, l2 = dx * dx + dz * dz + 0.16f, c = 0.42f * wn * f * expf(-0.35f * std::max(dx, 0.0f)) / l2;
                v = Add(v, Add(Mul(lee, c * dz * side), Mul(out, -c * dx * side)));
            }
            const float shed = wn * f * Smooth01((xi - 1.6f) / 2.0f) * expf(-0.06f * xi) * expf(-(eta * eta) / (4.0f * wide * wide)) * Smooth01((wn - 0.35f) / 0.4f);
            v = Add(v, Mul(out, 0.50f * shed * sinf(1.15f * xi - 5.0f * time + 0.25f * s)));
            v = Add(v, Mul(u, 0.20f * shed * sinf(0.9f * xi - 4.1f * time + 1.3f * s)));
        }
        const float back = wa < 0.0f ? -s : s - len;        // beyond the end that comes last
        if (fabsf(wa) > 0.15f && back > 0.0f)
        {
            const float blunt = wa < 0.0f || b.hull == aero::BOOSTER ? 1.0f : 0.35f, x = back / airflow::SKIN, wide = airflow::SKIN * (1.0f + 0.05f * x), g = blunt * expf(-(rho * rho) / (wide * wide)) * expf(-0.07f * x);
            v = Sub(v, Mul(w, 0.80f * g * fabsf(wa)));
            const float swing = 0.30f * g * Smooth01(x / 3.0f) * fabsf(wa);
            v = Add(v, Add(Mul(lee, swing * sinf(1.0f * x - 5.0f * time)), Mul(out, swing * sinf(0.83f * x - 4.3f * time + 1.7f))));
        }
        return v;
    }

    // Nothing goes through the skin.
    Vector3 Outside(Vector3 p) const
    {
        const Vector3 rel = Sub(p, b.base);
        const float s = Dot(rel, u);
        if (s <= 0.0f || s >= len) return p;
        const Vector3 d = Sub(rel, Mul(u, s));
        const float rho = Len(d), r = 1.03f * airflow::Radius(b.hull, s) + 0.02f;
        if (rho >= r) return p;
        if (wa > 0.3f && s < 0.12f) return Sub(p, Mul(u, s + 0.02f));
        return Add(Add(b.base, Mul(u, s)), rho > 1e-3f ? Mul(d, r / rho) : Mul(out, r));
    }
};

// Slow air is under pressure: warm. Fast air: blue.
Color Tint(float v, float a)
{
    const float slow = ClampF((0.95f - v) / 0.7f, 0.0f, 1.0f), quick = ClampF((v - 1.05f) / 0.6f, 0.0f, 1.0f);
    const float r = 214 + 41 * slow - 134 * quick, g = 228 - 62 * slow - 38 * quick, bl = 240 - 172 * slow + 15 * quick;
    return {(unsigned char)ClampF(r, 0, 255), (unsigned char)ClampF(g, 0, 255), (unsigned char)ClampF(bl, 0, 255), (unsigned char)ClampF(255.0f * a, 0, 255)};
}
void Corner(Vector3 p, Color c) { rlColor4ub(c.r, c.g, c.b, c.a); rlVertex3f(p.x, p.y, p.z); }
}

namespace airflow
{
float Length(aero::Hull h) { return h == aero::STACK ? BOOSTER_HEIGHT + SHIP_HEIGHT : (h == aero::BOOSTER ? BOOSTER_HEIGHT : SHIP_HEIGHT); }
float PerMetre(aero::Hull h) { return Length(h) / aero::BodyOf(h).length; }
float Radius(aero::Hull h, float s)
{
    const float len = Length(h), left = len - s;
    if (h == aero::BOOSTER || left >= NOSE) return SKIN;
    if (left <= 0.0f) return 0.0f;
    // Von Karman's nose: the least drag for its length.
    const float a = acosf(ClampF(1.0f - 2.0f * left / NOSE, -1.0f, 1.0f));
    return SKIN * sqrtf(std::max(a - 0.5f * sinf(2.0f * a), 0.0f) / MY_PI);
}

void Trace(Threads &t, const Body &b, int rows, int deep, float aside, float before, float behind, float time)
{
    const Field f(b, time);
    const Vector3 up = {-f.w.y, f.w.x, 0}, middle = Add(b.base, Mul(f.u, 0.5f * f.len));
    const float half = 0.5f * f.len, wide = fabsf(Dot(f.u, up)) * half + SKIN, along = fabsf(f.wa) * half + SKIN;
    const float total = 2.0f * along + before + behind, step = total / (POINTS - 1) * 0.5f;
    static const float DEPTH[5] = {0.10f, 1.25f, -1.25f, 2.6f, -2.6f};
    t.lines = 0;
    for (int d = 0; d < deep && d < 5; ++d)
        for (int i = 0; i < rows && t.lines < LINES; ++i)
        {
            const float off = (wide + aside) * (2.0f * (i + (d ? 0.0f : 0.5f)) / (rows - (d ? 1 : 0)) - 1.0f);
            Vector3 p = Add(Add(middle, Mul(up, off)), Add(Mul(f.w, -along - before), Vector3{0, 0, DEPTH[d]}));
            const int l = t.lines++;
            float age = 0.0f;
            for (int k = 0; k < POINTS; ++k)
            {
                Vector3 v = f.Velocity(p, true);
                const float speed = std::max(Len(v), 0.05f);
                t.at[l][k] = p; t.speed[l][k] = speed; t.age[l][k] = age;
                for (int j = 0; j < 2; ++j)
                {
                    if (j) v = f.Velocity(p, true);
                    // It always gets somewhere, also out of the dead air behind.
                    const float on = Dot(v, f.w);
                    if (on < 0.12f) v = Add(v, Mul(f.w, 0.12f - on));
                    const float s = std::max(Len(v), 0.12f);
                    p = f.Outside(Add(p, Mul(v, step / s)));
                    age += step / s;
                }
            }
            t.count[l] = POINTS;
        }
}

void DrawThreads(const Threads &t, Vector3 eye, float width, float time, float strength)
{
    if (strength <= 0.01f) return;
    rlDrawRenderBatchActive();
    rlDisableDepthMask();
    rlDisableBackfaceCulling();
    rlBegin(RL_QUADS);
    for (int l = 0; l < t.lines; ++l)
    {
        const float shift = Hash01((unsigned)l * 31u + 7u);
        Vector3 lastSide = {0, 0, 0};
        Color last = {0, 0, 0, 0};
        for (int k = 0; k < t.count[l]; ++k)
        {
            const Vector3 p = t.at[l][k], q = t.at[l][k + 1 < t.count[l] ? k + 1 : k], o = t.at[l][k ? k - 1 : 0];
            const Vector3 way = Sub(q, o), look = Sub(eye, p);
            Vector3 side = Vector3CrossProduct(way, look);
            const float n = Len(side);
            side = n > 1e-6f ? Mul(side, width * 0.5f / n) : lastSide;
            // Puffs that travel with the air.
            float wave = t.age[l][k] * 0.11f - time * 0.9f + shift;
            wave -= floorf(wave);
            const float ends = Smooth01(k / 8.0f) * Smooth01((t.count[l] - 1 - k) / 26.0f) * (p.z > 0.6f ? 0.40f : 1.0f);         // what is in front must not hide the hull
            const Color c = Tint(t.speed[l][k], strength * ends * (0.30f + 0.70f * wave * wave));
            if (k)
            {
                const Vector3 a = t.at[l][k - 1];
                Corner(Sub(a, lastSide), last); Corner(Add(a, lastSide), last); Corner(Add(p, side), c); Corner(Sub(p, side), c);
            }
            lastSide = side; last = c;
        }
    }
    rlEnd();
    rlDrawRenderBatchActive();
    rlEnableBackfaceCulling();
    rlEnableDepthMask();
}

void DrawShock(const Body &b, Vector3 eye, float strength, float aside)
{
    strength *= Smooth01((b.mach - 1.02f) / 0.06f);
    if (strength <= 0.01f) return;
    const Field f(b, 0.0f);
    const Vector3 up = {-f.w.y, f.w.x, 0}, middle = Add(b.base, Mul(f.u, 0.5f * f.len));
    const float wide = fabsf(Dot(f.u, up)) * 0.5f * f.len + SKIN + aside, deep = SKIN + aside, start = Dot(middle, f.w) + 0.5f * fabsf(f.wa) * f.len;
    const int NX = 56, NZ = 22;
    static Vector3 at[NX + 1][NZ + 1];
    static float gone[NX + 1][NZ + 1];
    for (int i = 0; i <= NX; ++i)
        for (int j = 0; j <= NZ; ++j)
        {
            // Denser near the middle, where it bends.
            const float a = 2.0f * i / NX - 1.0f, c = 2.0f * j / NZ - 1.0f;
            Vector3 p = Add(Add(middle, Mul(up, wide * a)), Vector3{0, 0, deep * c * fabsf(c)});
            const float front = f.Front(p);
            at[i][j] = Add(p, Mul(f.w, front - Dot(p, f.w)));
            gone[i][j] = 1.0f - Smooth01((front - start) / (0.5f * f.len + aside));
        }
    auto normal = [&](int i, int j)
    {
        const Vector3 x = Sub(at[std::min(i + 1, NX)][j], at[std::max(i - 1, 0)][j]), z = Sub(at[i][std::min(j + 1, NZ)], at[i][std::max(j - 1, 0)]);
        return Vector3Normalize(Vector3CrossProduct(x, z));
    };
    auto shade = [&](int i, int j)
    {
        const Vector3 look = Vector3Normalize(Sub(eye, at[i][j]));
        const float graze = 1.0f - fabsf(Dot(normal(i, j), look)), rim = std::min(std::min(i, NX - i) / 6.0f, std::min(j, NZ - j) / 4.0f);
        // Head-on it is strongest: there the air is squeezed the most.
        const float hard = 0.45f + 0.55f * fabsf(Dot(normal(i, j), f.w));
        const float a = strength * hard * gone[i][j] * std::min(rim, 1.0f) * (0.035f + 0.75f * powf(graze, 7.0f));
        return Color{188, 220, 255, (unsigned char)ClampF(255.0f * a, 0.0f, 255.0f)};
    };
    rlDrawRenderBatchActive();
    rlDisableDepthMask();
    rlDisableBackfaceCulling();
    rlBegin(RL_QUADS);
    for (int i = 0; i < NX; ++i)
        for (int j = 0; j < NZ; ++j)
        {
            Corner(at[i][j], shade(i, j)); Corner(at[i + 1][j], shade(i + 1, j)); Corner(at[i + 1][j + 1], shade(i + 1, j + 1)); Corner(at[i][j + 1], shade(i, j + 1));
        }
    rlEnd();
    rlDrawRenderBatchActive();
    rlEnableBackfaceCulling();
    rlEnableDepthMask();
}

float Pressure(const Body &b, Vector3 at, Vector3 outward)
{
    static Field *f = nullptr;          // the same flow for the whole hull
    static Body of;
    if (!f || of.hull != b.hull || of.mach != b.mach || of.nose.x != b.nose.x || of.nose.y != b.nose.y || of.wind.x != b.wind.x || of.wind.y != b.wind.y || of.base.x != b.base.x || of.base.y != b.base.y)
    {
        delete f;
        Body slow = b; slow.mach = 0.0f;
        f = new Field(slow, 0.0f); of = b;
    }
    const float facing = -Dot(outward, f->w), m = std::max(b.mach, 0.01f);
    // Below the speed of sound: Bernoulli, and where the flow has come off the pressure stays low.
    const Vector3 v = f->Velocity(Add(at, Mul(outward, 0.02f)), false);
    const float along = Dot(v, outward);
    float low = 1.0f - std::max(Dot(v, v) - along * along, 0.0f);
    low = LerpF(std::max(low, -1.6f), -0.55f * f->wn * f->wn - 0.12f, Smooth01((0.15f - facing) / 0.35f) * Smooth01((f->wn - 0.15f) / 0.3f));
    if (b.mach <= 0.8f) return low;
    // Above: what hits the skin loses its speed towards it.
    const float k = 1.0f / (m * m), top = m < 1.0f ? 1.0f + 0.25f * m * m : 1.84f - 0.76f * k + 0.166f * k * k + 0.035f * k * k * k;
    const float high = facing > 0.0f ? top * facing * facing : -std::min(0.7f * k, 0.5f) * Smooth01(-facing / 0.3f);
    return LerpF(low, high, Smooth01((b.mach - 0.8f) / 0.6f));
}
}
