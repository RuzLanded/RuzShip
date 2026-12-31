#pragma once

// Flight without power round one body, exact however far it goes (universal variables). Flat: everything
// here goes round clockwise in one plane. Used by the missions to the Moon and to Mars.

#include <algorithm>
#include <cmath>

namespace conics
{
const double TAU = 6.28318530717958648, HALF_TURN = 0.5 * TAU;

struct V2 { double x, y; };
inline V2 operator+(V2 a, V2 b) { return {a.x + b.x, a.y + b.y}; }
inline V2 operator-(V2 a, V2 b) { return {a.x - b.x, a.y - b.y}; }
inline V2 operator*(V2 a, double k) { return {a.x * k, a.y * k}; }
inline double Dot(V2 a, V2 b) { return a.x * b.x + a.y * b.y; }
inline double Len(V2 a) { return sqrt(a.x * a.x + a.y * a.y); }
inline double Turn(double a) { return a - TAU * floor(a / TAU + 0.5); }             // -pi .. pi
inline double Round(double a) { return a - TAU * floor(a / TAU); }                  // 0 .. 2 pi

struct Body { V2 r, v; };                   // fixed axes: x to the right, y up through the tower

inline V2 Up(double angle) { return {sin(angle), cos(angle)}; }
inline V2 Along(double angle) { return {cos(angle), -sin(angle)}; }

// ------------------------------------------------------------------ motion without power, exact
inline void Drift(Body &b, double mu, double t)
{
    if (t < 0.0) { b.v = b.v * -1.0; Drift(b, mu, -t); b.v = b.v * -1.0; return; }
    const double r0 = Len(b.r), sm = sqrt(mu), rv = Dot(b.r, b.v) / sm, al = 2.0 / r0 - Dot(b.v, b.v) / mu;
    if (al > 0.0) t = fmod(t, TAU / (sm * al * sqrt(al)));
    if (t == 0.0) return;
    double x = sm * t / r0, C = 0.5, S = 1.0 / 6.0;
    if (al > 1e-12) x = sm * t * al;
    else if (al < -1e-12)
    {
        const double a = 1.0 / al, q = -2.0 * mu * al * t / (rv * sm + sqrt(-mu * a) * (1.0 - r0 * al));
        if (q > 1.0 && q < 1e12) x = sqrt(-a) * log(q);
    }
    auto series = [&](double z)
    {
        if (z > 1e-3) { const double q = sqrt(z); C = (1.0 - cos(q)) / z; S = (q - sin(q)) / (q * z); }
        else if (z < -1e-3) { const double q = sqrt(-z); C = (1.0 - cosh(q)) / z; S = (sinh(q) - q) / (-z * q); }
        else { C = 0.5 - z / 24.0 + z * z / 720.0; S = 1.0 / 6.0 - z / 120.0 + z * z / 5040.0; }
    };
    // F only ever rises with x, so the answer stays caught between lo and hi whatever a step does.
    double lo = 0.0, hi = 1e300;
    for (int i = 0; i < 200; ++i)
    {
        const double z = al * x * x;
        series(z);
        const double k = 1.0 - al * r0, F = rv * x * x * C + k * x * x * x * S + r0 * x - sm * t;
        if (F < 0.0) lo = x; else hi = x;           // too far out F is no number at all: that is the else
        const double F1 = rv * x * (1.0 - z * S) + k * x * x * C + r0, F2 = rv * (1.0 - z * C) + k * x * (1.0 - z * S);
        const double d = sqrt(fabs(16.0 * F1 * F1 - 20.0 * F * F2));
        double next = x - 5.0 * F / (F1 + (F1 < 0.0 ? -d : d));
        if (!(next > lo && next < hi) && fabs(next - x) > 1e-11 * std::max(fabs(x), 1.0)) next = hi < 1e299 ? 0.5 * (lo + hi) : 2.0 * x;
        const double dx = next - x;
        x = next;
        if (fabs(dx) <= 1e-11 * std::max(fabs(x), 1.0)) break;
    }
    const double z = al * x * x;
    series(z);
    const double f = 1.0 - x * x * C / r0, g = t - x * x * x * S / sm;
    const V2 r = b.r * f + b.v * g;
    const double r1 = Len(r), fd = sm / (r1 * r0) * x * (z * S - 1.0), gd = 1.0 - x * x * C / r1;
    b.v = b.r * fd + b.v * gd;
    b.r = r;
}
inline double Energy(const Body &b, double mu) { return 0.5 * Dot(b.v, b.v) - mu / Len(b.r); }
inline double Spin(const Body &b) { return b.v.x * b.r.y - b.v.y * b.r.x; }           // positive = clockwise, the way everything here goes round

// Seconds until it is at this distance, on the way out (+1) or in (-1), or at its lowest point (0). Negative = never.
inline double TimeTo(const Body &b, double mu, double radius, int going)
{
    const double E = Energy(b, mu), h = Spin(b), r = Len(b.r), rv = Dot(b.r, b.v), e = sqrt(std::max(1.0 + 2.0 * E * h * h / (mu * mu), 1e-18)), a = fabs(mu / (2.0 * E)), n = sqrt(mu / (a * a * a));
    if (E < 0.0)
    {
        const double es = rv / sqrt(mu * a), E0 = atan2(es, 1.0 - r / a), c = (1.0 - radius / a) / e;
        if (going && fabs(c) > 1.0) return -1.0;
        const double E1 = going ? going * acos(c) : 0.0;
        double t = (E1 - e * sin(E1) - E0 + es) / n;
        while (t < 0.0) t += TAU / n;
        return t;
    }
    const double es = rv / sqrt(mu * a), H0 = asinh(es / e), c = (1.0 + radius / a) / e;
    if (going && c < 1.0) return -1.0;
    const double H1 = going ? going * acosh(c) : 0.0;
    return (e * sinh(H1) - H1 - es + H0) / n;
}
// Zero when it will pass at this distance, going round clockwise. Rises with the distance.
inline double Aim(const Body &b, double mu, double pass) { return Spin(b) - pass * sqrt(2.0 * std::max(Energy(b, mu) + mu / pass, 0.0)); }

// The course correction that makes a miss zero, as small as possible.
template <class F> V2 Correction(const Body &b, F miss)
{
    V2 dv = {0.0, 0.0};
    auto at = [&](V2 d, bool &hit) { Body q = b; q.v = q.v + d; return miss(q, hit); };
    bool hit;
    double f = at(dv, hit);
    if (!hit) return dv;
    for (int i = 0; i < 25 && fabs(f) > 1.0; ++i)
    {
        const double h = 1e-3;
        bool a, c;
        const V2 g = {(at(dv + V2{h, 0.0}, a) - f) / h, (at(dv + V2{0.0, h}, c) - f) / h};
        const double gg = Dot(g, g);
        if (!a || !c || gg <= 0.0) break;
        V2 step = g * (-f / gg);
        if (Len(step) > 4.0) step = step * (4.0 / Len(step));
        for (int k = 0; k < 8; ++k, step = step * 0.5)
        {
            const double next = at(dv + step, hit);
            if (hit && fabs(next) < fabs(f)) { dv = dv + step; f = next; break; }
        }
    }
    return dv;
}
} // namespace conics
