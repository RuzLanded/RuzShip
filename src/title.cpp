// The film behind the main menu and the moving drawings next to it.

#include "title.h"
#include "career.h"
#include "pad.h"
#include "pad_draw.h"
#include "progress.h"
#include "raymath.h"
#include "ui.h"
#include "util.h"
#include <algorithm>

namespace
{
const Color ACCENT = {130, 200, 255, 255}, HILITE = {255, 200, 96, 255}, HULL = {222, 228, 234, 255}, LINE = {96, 116, 138, 255}, FIRE = {255, 170, 90, 255}, GOOD = {110, 224, 146, 255};

// The rocket stands at 0, 0. It stays in the right half of the picture, the menu is on the left.
struct Shot { Vector3 from, to, look, lookTo; float fov; };
const Shot SHOTS[] = {
    {{-10.0f, 1.0f, 16.5f}, {-11.5f, 8.5f, 18.0f}, {-6.4f, 6.0f, 0.0f}, {-7.2f, 12.0f, 0.0f}, 50.0f},       // up along the hull
    {{-14.0f, 8.0f, 60.0f}, {-27.0f, 11.0f, 58.0f}, {-21.0f, 8.5f, 0.0f}, {-25.0f, 8.5f, 0.0f}, 50.0f},     // the whole place
    {{10.0f, 14.5f, 13.0f}, {14.5f, 17.0f, 15.5f}, {-8.6f, 12.0f, 0.8f}, {-9.0f, 12.0f, 1.4f}, 50.0f},      // where the two stages meet
    {{60.0f, 4.0f, 30.0f}, {52.0f, 9.0f, 37.0f}, {-18.0f, 8.5f, 16.0f}, {-18.0f, 8.5f, 16.0f}, 50.0f},      // from the beach
    {{-34.0f, 21.0f, 30.0f}, {-25.0f, 26.0f, 35.0f}, {-11.5f, 7.0f, -5.0f}, {-13.0f, 7.0f, -3.0f}, 50.0f},  // a drone over the tank farm
    {{17.5f, 2.2f, 23.5f}, {12.0f, 3.6f, 26.0f}, {-9.8f, 7.6f, 2.9f}, {-10.4f, 8.6f, 1.6f}, 50.0f},         // from the road
};
const float SHOT_TIME = 12.0f, DIP = 0.7f;

// ---------- drawings ----------
struct Pen
{
    Vector2 c; float w, h, k, a, t;
    Vector2 P(float x, float y) const { return {c.x + x * w * 0.5f, c.y - y * h * 0.5f}; }      // -1..1, y up
    Vector2 R(float ang, float r) const { return {c.x + r * h * 0.5f * cosf(ang), c.y - r * h * 0.5f * sinf(ang)}; }     // round, in half heights
    Color F(Color col, float f = 1.0f) const { return Fade(col, a * ClampF(f, 0.0f, 1.0f)); }
    float Grow(float from, float len) const { return Smooth01((t - from) / len); }
    template <class Fn> void Path(Fn at, float upTo, float width, Color col, int n = 48) const
    {
        Vector2 last = at(0.0f);
        for (int i = 1; i <= n; ++i)
        {
            const float u = std::min((float)i / n, upTo);
            const Vector2 p = at(u);
            SoftLine(last, p, width * k, col);
            last = p;
            if (u >= upTo) break;
        }
    }
    void Dot(Vector2 p, float r, Color col, float glow = 3.6f) const
    {
        DrawCircleGradient(p, r * glow * k, Fade(col, 0.34f * a), Fade(col, 0.0f));
        SoftDisc(p, r * k, F(col));
    }
    void Ball(Vector2 p, float r, Color day, Color night, float sun) const          // sun = the direction the light comes from
    {
        SoftDisc(p, r, F(night));
        const float cs = cosf(sun), sn = -sinf(sun);
        const int n = 26;
        Vector2 limb[27], shade[27];
        for (int i = 0; i <= n; ++i)
        {
            const float q = MY_PI * ((float)i / n - 0.5f), x = r * cosf(q), y = r * sinf(q);
            limb[i] = {p.x + x * cs - y * sn, p.y + x * sn + y * cs};
            shade[i] = {p.x - 0.30f * x * cs - y * sn, p.y - 0.30f * x * sn + y * cs};
        }
        for (int i = 0; i < n; ++i)
        {
            DrawTriangle(limb[i], shade[i], limb[i + 1], F(day)); DrawTriangle(limb[i + 1], shade[i], shade[i + 1], F(day));
            DrawTriangle(limb[i + 1], shade[i], limb[i], F(day)); DrawTriangle(shade[i + 1], shade[i], limb[i + 1], F(day));
        }
        SoftRing(p, r, 1.4f * k, F(LerpColor(day, WHITE, 0.25f), 0.8f));
    }
    void Air(Vector2 p, float r) const { for (int i = 1; i <= 4; ++i) SoftRing(p, r + i * 1.6f * k, 1.8f * k, F(ACCENT, 0.34f - 0.075f * i)); }
};
const Color EARTH = {70, 134, 196, 255}, EARTH_NIGHT = {16, 34, 58, 255}, MOONLIT = {196, 198, 200, 255}, MOON_NIGHT = {40, 43, 50, 255}, MARS_DAY = {214, 118, 74, 255}, MARS_NIGHT = {62, 30, 24, 255}, SUN = {255, 214, 130, 255};

Vector2 Bezier(Vector2 a, Vector2 b, Vector2 c, Vector2 d, float u)
{
    const float v = 1.0f - u, p = v * v * v, q = 3 * v * v * u, r = 3 * v * u * u, s = u * u * u;
    return {p * a.x + q * b.x + r * c.x + s * d.x, p * a.y + q * b.y + r * c.y + s * d.y};
}
template <class Fn> float Heading(Fn at, float u)         // of an icon that points along its path, 0 = up
{
    const Vector2 p = at(std::max(u - 0.02f, 0.0f)), q = at(std::min(u + 0.02f, 1.0f));
    return atan2f(q.x - p.x, -(q.y - p.y));
}
void Tower(const Pen &d, float x, float foot, float top)
{
    const Color c = d.F(LINE);
    const float s = 0.022f;
    SoftLine(d.P(x - s, foot), d.P(x - s, top), 1.6f * d.k, c); SoftLine(d.P(x + s, foot), d.P(x + s, top), 1.6f * d.k, c);
    for (int i = 0; i < 9; ++i) { const float y = LerpF(foot, top, i / 9.0f), z = LerpF(foot, top, (i + 1) / 9.0f); SoftLine(d.P(x + (i & 1 ? s : -s), y), d.P(x + (i & 1 ? -s : s), z), 1.0f * d.k, c); }
}
void Flame(const Pen &d, Vector2 at, float len, float wide)
{
    const float l = len * d.k * (0.86f + 0.14f * sinf(d.t * 41.0f)), w = wide * d.k;
    SoftTriangle({at.x - w, at.y}, {at.x + w, at.y}, {at.x, at.y + l}, d.F(FIRE, 0.9f));
    DrawCircleGradient({at.x, at.y + 0.2f * l}, l * 0.9f, d.F(FIRE, 0.30f), d.F(FIRE, 0.0f));
}
void Key(const Pen &d, Vector2 c, float w, float h, const char *name, bool lit)
{
    DrawRectangleRounded({c.x - w * 0.5f * d.k, c.y - h * 0.5f * d.k, w * d.k, h * d.k}, 0.26f, 6, d.F(lit ? HILITE : Color{52, 64, 78, 255}));
    BoldText(name, c.x, c.y, 8.0f * d.k, d.F(lit ? Color{20, 24, 30, 255} : HULL), ALIGN_CENTER);
}

void Hop(const Pen &d)
{
    const float ground = -0.70f, pad = -0.52f;
    SoftLine(d.P(-1, ground), d.P(1, ground), 1.4f * d.k, d.F(LINE));
    Tower(d, pad - 0.10f, ground, 0.02f);
    const float q = fmodf(d.t, 9.0f) / 9.0f;
    const Vector2 S = d.P(0.12f, 0.30f), home = d.P(pad, -0.36f);
    auto up = [&](float u) { return Bezier(d.P(pad, -0.42f), d.P(pad, 0.02f), d.P(-0.22f, 0.22f), S, u); };
    auto back = [&](float u) { return Bezier(S, d.P(0.46f, 0.62f), d.P(pad + 0.10f, 0.95f), home, u); };
    auto ship = [&](float u) { return Bezier(S, d.P(1.05f, 1.02f), d.P(1.25f, -0.62f), d.P(pad, -0.06f), u); };
    const float g = d.t / 9.0f < 1.0f ? 0.0f : 1.0f, a = q / 0.26f, b = (q - 0.26f) / 0.34f, s = (q - 0.26f) / 0.62f;
    d.Path(up, std::max(g, a), 1.8f, d.F(ACCENT, 0.75f));
    if (g > 0 || b > 0) d.Path(back, std::max(g, b), 1.8f, d.F(HILITE, 0.70f));
    if (g > 0 || s > 0) d.Path(ship, std::max(g, s), 1.8f, d.F(ACCENT, 0.75f));
    if (a < 1.0f)
    {
        const Vector2 p = up(a);
        BoosterIcon(p, Heading(up, a), 0.40f * d.k, d.F(HULL));
        ShipIcon({p.x + 17.0f * d.k * sinf(Heading(up, a)), p.y - 17.0f * d.k * cosf(Heading(up, a))}, Heading(up, a), 0.40f * d.k, d.F(HULL));
    }
    else
    {
        BoosterIcon(back(std::min(b, 1.0f)), b < 0.35f ? LerpF(0.9f, 0.0f, Smooth01(b / 0.35f)) : 0.0f, 0.40f * d.k, d.F(HULL));
        const float e = std::min(s, 1.0f), tilt = s < 0.35f ? Heading(ship, e) : LerpF(-1.45f, 0.0f, Smooth01((s - 0.80f) / 0.16f));
        ShipIcon(ship(e), tilt, 0.42f * d.k, d.F(HULL));
    }
}

// Flights round the Earth: its edge along the bottom, the orbit above.
struct Limb { Vector2 c; float r, orbit; Vector2 At(float ang) const { return {c.x + orbit * sinf(ang), c.y - orbit * cosf(ang)}; } };
Limb Edge(const Pen &d)
{
    const Limb l = {d.P(0.0f, -3.1f), d.h * 1.22f, d.h * 1.62f};
    SoftDisc(l.c, l.r, d.F(Color{26, 62, 104, 255}));
    d.Air(l.c, l.r);
    d.Path([&](float u) { return l.At(LerpF(-0.75f, 0.75f, u)); }, d.Grow(0.0f, 0.9f), 1.3f, d.F(LINE));
    return l;
}
void Starlink(const Pen &d)
{
    const Limb l = Edge(d);
    const float q = fmodf(d.t * 0.085f + 0.25f, 1.0f), at = LerpF(-0.70f, 0.70f, q);
    for (int i = 1; i <= 12; ++i)
    {
        const float a = at - 0.050f * i - 0.02f;
        const float out = ClampF((q - 0.028f * i) * 14.0f, 0.0f, 1.0f);
        if (out <= 0.0f) continue;
        const Vector2 p = l.At(a);
        SoftLine({p.x - 5 * d.k, p.y - 2.0f * d.k * sinf(d.t + i)}, {p.x + 5 * d.k, p.y + 2.0f * d.k * sinf(d.t + i)}, 1.8f * d.k, d.F(ACCENT, out));
        d.Dot(p, 1.6f, WHITE, 3.0f);
    }
    ShipIcon(l.At(at), at + MY_PI * 0.5f, 0.80f * d.k, d.F(HULL));
}
void Tanker(const Pen &d)
{
    const Limb l = Edge(d);
    const float q = fmodf(d.t, 9.0f), gap = 0.30f * (1.0f - Smooth01(q / 4.2f)) + 0.128f * (d.k > 0 ? 1.0f : 0.0f), a = 0.02f * sinf(d.t * 0.5f);
    const bool docked = q > 4.2f;
    const Vector2 p = l.At(a - gap * 0.5f), t = l.At(a + gap * 0.5f + 0.02f);
    ShipIcon(p, a - MY_PI * 0.5f, 0.95f * d.k, d.F(HULL)); ShipIcon(t, a + MY_PI * 0.5f, 1.10f * d.k, d.F(Color{176, 190, 204, 255}));
    const Vector2 mid = l.At(a);
    if (docked) for (int i = 0; i < 5; ++i) { const float u = fmodf(d.t * 0.8f + i * 0.2f, 1.0f); d.Dot({LerpF(t.x, p.x, u), LerpF(t.y, p.y, u)}, 1.7f, ACCENT); }
    else SoftRing(mid, (9.0f + 2.0f * sinf(d.t * 5.0f)) * d.k, 1.2f * d.k, d.F(HILITE, 0.8f));
}
void Moon(const Pen &d)
{
    const Vector2 e = d.P(-0.62f, -0.24f), m = d.P(0.62f, 0.26f);
    const float re = 0.17f * d.h, rm = 0.085f * d.h, ro = 0.15f * d.h;
    auto out = [&](float u) { return Bezier({e.x - 0.02f * d.w, e.y + re * 1.35f}, d.P(-0.10f, -1.25f), d.P(0.46f, -0.45f), {m.x + ro, m.y}, u); };
    auto home = [&](float u) { return Bezier({m.x - ro, m.y}, d.P(0.36f, 1.15f), d.P(-0.40f, 1.05f), {e.x + re * 1.35f, e.y}, u); };
    const float q = fmodf(d.t, 11.0f) / 11.0f, first = d.t > 11.0f ? 1.0f : 0.0f;
    d.Path(out, std::max(first, q / 0.40f), 1.7f, d.F(ACCENT, 0.7f));
    if (first > 0 || q > 0.60f) d.Path(home, std::max(first, (q - 0.60f) / 0.38f), 1.7f, d.F(HILITE, 0.65f));
    SoftRing(m, ro, 1.2f * d.k, d.F(LINE));
    d.Air(e, re); d.Ball(e, re, EARTH, EARTH_NIGHT, 2.5f); d.Ball(m, rm, MOONLIT, MOON_NIGHT, 2.5f);
    if (q < 0.40f) d.Dot(out(q / 0.40f), 3.0f, WHITE);
    else if (q < 0.60f) { const float a = (q - 0.40f) / 0.20f * 3.0f * MY_PI; d.Dot({m.x + ro * cosf(a), m.y - ro * sinf(a)}, 3.0f, WHITE); }
    else d.Dot(home(std::min((q - 0.60f) / 0.38f, 1.0f)), 3.0f, WHITE);
}
void Mars(const Pen &d)
{
    // The real thing: half an ellipse that touches both paths, and Mars has to be there when you arrive.
    const float r1 = 0.50f, r2 = 0.84f, half = 0.5f * (r1 + r2), e = (r2 - r1) / (r2 + r1), slow = powf(r1 / r2, 1.5f), trip = MY_PI * powf(half / r1, 1.5f), a0 = -2.5f;
    const float now = fmodf(d.t, 10.0f), go = ClampF((now - 1.2f) / 6.2f, 0.0f, 1.0f), clock = (now - 1.2f) / 6.2f * trip;
    SoftRing(d.c, r1 * d.h * 0.5f, 1.2f * d.k, d.F(LINE)); SoftRing(d.c, r2 * d.h * 0.5f, 1.2f * d.k, d.F(LINE));
    DrawCircleGradient(d.c, 0.24f * d.h, d.F(SUN, 0.55f), d.F(SUN, 0.0f)); SoftDisc(d.c, 0.045f * d.h, d.F(SUN));
    auto way = [&](float u) { const float f = MY_PI * u; return d.R(a0 + f, half * (1.0f - e * e) / (1.0f + e * cosf(f))); };
    float E = go * MY_PI;
    for (int i = 0; i < 6; ++i) E -= (E - e * sinf(E) - go * MY_PI) / (1.0f - e * cosf(E));
    const float f = 2.0f * atan2f(sqrtf(1 + e) * sinf(E * 0.5f), sqrtf(1 - e) * cosf(E * 0.5f)) / MY_PI;
    d.Path(way, 1.0f, 1.0f, d.F(HILITE, 0.22f));
    d.Path(way, f, 2.0f, d.F(HILITE, 0.9f));
    const float ea = a0 + clock, ma = a0 + MY_PI - slow * trip + slow * clock;
    const Vector2 pe = d.R(ea, r1), pm = d.R(ma, r2);
    d.Ball(pe, 0.045f * d.h, EARTH, EARTH_NIGHT, ea + MY_PI); d.Ball(pm, 0.036f * d.h, MARS_DAY, MARS_NIGHT, ma + MY_PI);
    d.Dot(way(f), 2.6f, WHITE);
}
void Free(const Pen &d)
{
    const Vector2 c = d.P(-0.10f, 0.0f);
    const float re = 0.20f * d.h, rp = 0.27f * d.h, ra = 0.44f * d.h, now = fmodf(d.t, 11.0f), a = 0.5f * (rp + ra), e = (ra - rp) / (ra + rp);
    auto ell = [&](float u) { const float f = 2.0f * MY_PI * u + 0.5f, r = a * (1 - e * e) / (1 + e * cosf(f - 0.5f)); return Vector2{c.x + r * cosf(f), c.y - r * sinf(f)}; };
    const float round = Smooth01((now - 5.0f) / 1.2f) * (1.0f - Smooth01((now - 10.4f) / 0.6f));
    d.Path(ell, d.Grow(0.0f, 1.0f), 1.6f, d.F(ACCENT, 0.75f - 0.45f * round), 60);
    if (round > 0.0f) SoftRing(c, ra, 1.8f * d.k, d.F(HILITE, 0.8f * round));
    d.Air(c, re); d.Ball(c, re, EARTH, EARTH_NIGHT, 2.4f);
    const Vector2 ap = ell(0.5f), pe = ell(0.0f);
    SoftDisc(ap, 2.4f * d.k, d.F(HULL)); SoftDisc(pe, 2.4f * d.k, d.F(HULL));
    BoldText("AP", ap.x - 10 * d.k, ap.y + 8 * d.k, 6.5f * d.k, d.F(HULL), ALIGN_RIGHT); BoldText("PE", pe.x + 9 * d.k, pe.y - 5 * d.k, 6.5f * d.k, d.F(HULL));
    if (now < 5.0f)
    {
        float E = now / 5.0f * MY_PI; const float M = E;        // slower the higher it is
        for (int i = 0; i < 6; ++i) E -= (E - e * sinf(E) - M) / (1.0f - e * cosf(E));
        d.Dot(ell(2.0f * atan2f(sqrtf(1 + e) * sinf(E * 0.5f), sqrtf(1 - e) * cosf(E * 0.5f)) / (2.0f * MY_PI)), 3.0f, WHITE);
    }
    else
    {
        const float f = 0.5f + MY_PI + std::max(now - 6.0f, 0.0f) * 0.42f;
        const Vector2 p = {c.x + ra * cosf(f), c.y - ra * sinf(f)};
        if (now < 6.2f) DrawCircleGradient(p, 16.0f * d.k, d.F(FIRE, 0.8f), d.F(FIRE, 0.0f));
        d.Dot(p, 3.0f, WHITE);
    }
}
void Games(const Pen &d)
{
    const float x = -0.72f, w = 1.44f, y = 0.30f, m = 0.5f + 0.5f * sinf(d.t * 2.1f), lo = 0.42f, hi = 0.60f;
    const bool in = m > lo && m < hi;
    const float h = 15.0f * d.k;
    const Vector2 l = d.P(x, y), r = d.P(x + w, y);
    SoftBar(l.x, l.y, r.x - l.x, h, d.F(Color{44, 56, 70, 255}), d.F(Color{44, 56, 70, 255}));
    SoftBar(LerpF(l.x, r.x, lo), l.y, (r.x - l.x) * (hi - lo), h, d.F(GOOD, in ? 1.0f : 0.6f), d.F(GOOD, in ? 1.0f : 0.6f));
    SoftBar(LerpF(l.x, r.x, m) - 2.5f * d.k, l.y, 5.0f * d.k, h * 2.0f, d.F(WHITE), d.F(WHITE));
    const int step = (int)(d.t * 2.6f), now = step % 5;
    static const int TURN[8] = {0, 1, 0, 3, 2, 1, 3, 0};
    for (int i = 0; i < 4; ++i)
    {
        const Vector2 c = d.P(-0.54f + 0.36f * i, -0.42f);
        const float q = TURN[(i + step / 5) & 7] * MY_PI * 0.5f, s = (i == now ? 14.0f : 11.0f) * d.k;
        auto p = [&](float a) { return Vector2{c.x + s * sinf(q + a), c.y - s * cosf(q + a)}; };
        SoftTriangle(p(0), p(2.3f), p(-2.3f), d.F(i < now ? GOOD : (i == now ? HILITE : LINE)));
    }
}
// The mirror puts itself together, and the light of a star meets in the middle.
void Scope(const Pen &d)
{
    const Color gold = {255, 196, 84, 255};
    const float s = 0.098f * d.h, col = 1.5f * s, row = 1.732f * s;
    const Vector2 c = d.P(-0.12f, 0.16f);
    int n = 0;
    for (int ring = 0; ring < 3; ++ring)
        for (int q = -2; q <= 2; ++q)
        {
            const int rows = 5 - abs(q);
            for (int i = 0; i < rows; ++i)
            {
                const float x = q * col, y = (i - 0.5f * (rows - 1)) * row, far = sqrtf(x * x + y * y) / row;
                if ((int)(far + 0.35f) != ring || ring == 0) continue;
                const float in = d.Grow(0.10f + 0.07f * n++, 0.5f), glint = 0.80f + 0.20f * sinf(d.t * 1.3f - 0.02f * (x + y) / d.k);
                const Vector2 p = {c.x + x * (2.0f - in), c.y + y * (2.0f - in)};
                DrawPoly(p, 6, s * 0.93f, 0.0f, d.F(gold, 0.62f * in * glint));
                DrawPolyLinesEx(p, 6, s * 0.95f, 0.0f, 1.3f * d.k, d.F(HILITE, in));
            }
        }
    const float sh = d.Grow(1.5f, 0.9f), y0 = c.y + 0.46f * d.h;
    for (int i = 0; i < 4; ++i) SoftLine({c.x - (0.52f - 0.02f * i) * d.h * sh, y0 + 3.4f * i * d.k}, {c.x + (0.52f - 0.02f * i) * d.h * sh, y0 + 3.4f * i * d.k}, 1.7f * d.k, d.F(Color{214, 190, 208, 255}, 0.9f - 0.15f * i));
    const Vector2 star = d.P(0.80f, 0.62f);
    d.Dot(star, 2.4f, WHITE, 6.0f);
    for (int i = 0; i < 8; ++i) { const float a = i < 6 ? MY_PI / 6.0f + MY_PI / 3.0f * i : MY_PI * (i - 6), l = (i < 6 ? 17.0f : 8.0f) * d.k * (0.85f + 0.15f * sinf(d.t * 2.0f)); SoftLine(star, {star.x + l * cosf(a), star.y + l * sinf(a)}, 1.2f * d.k, d.F(WHITE, 0.8f)); }
    for (int i = 0; i < 3; ++i) { const float u = fmodf(0.45f * d.t + i / 3.0f, 1.0f); d.Dot({LerpF(star.x, c.x, u), LerpF(star.y, c.y, u)}, 1.4f, ACCENT, 3.0f); }
}
// Up, over, down on its belly, and upright again.
void Test(const Pen &d)
{
    const float ground = -0.74f, q = fmodf(d.t, 10.0f);
    SoftLine(d.P(-1, ground), d.P(1, ground), 1.4f * d.k, d.F(LINE));
    const Vector2 a = d.P(-0.30f, ground), b = d.P(0.26f, ground);
    SoftLine({b.x - 26 * d.k, b.y + 3 * d.k}, {b.x + 26 * d.k, b.y + 3 * d.k}, 3.0f * d.k, d.F(HILITE, 0.8f));
    auto up = [&](float u) { return Bezier({a.x, a.y - 14 * d.k}, d.P(-0.30f, 0.10f), d.P(-0.26f, 0.70f), d.P(-0.02f, 0.72f), u); };
    auto down = [&](float u) { return Bezier(d.P(-0.02f, 0.72f), d.P(0.24f, 0.70f), d.P(0.26f, 0.10f), {b.x, b.y - 14 * d.k}, u); };
    const float g = d.t < 10.0f ? 0.0f : 1.0f, u = Smooth01(q / 4.2f), w = ClampF((q - 4.6f) / 3.8f, 0.0f, 1.0f);
    d.Path(up, std::max(g, u), 1.7f, d.F(ACCENT, 0.70f));
    if (g > 0 || w > 0) d.Path(down, std::max(g, w), 1.7f, d.F(HILITE, 0.70f));
    const Vector2 p = q < 4.6f ? up(u) : down(w);
    const float lie = q < 4.6f ? 0.5f * Smooth01((q - 3.6f) / 1.0f) : LerpF(LerpF(0.5f, 1.52f, Smooth01(w / 0.14f)), 0.0f, Smooth01((w - 0.80f) / 0.13f));
    if (q < 4.3f || (w > 0.82f && w < 1.0f)) Flame(d, {p.x - 13.0f * d.k * sinf(lie), p.y + 13.0f * d.k * cosf(lie)}, q < 1.6f ? 17.0f : 11.0f, 3.2f);
    ShipIcon(p, lie, 0.62f * d.k, d.F(HULL));
    BoldText("10 KM", d.P(0.40f, 0.72f).x, d.P(0, 0.72f).y, 7.5f * d.k, d.F(HULL));
}
// The lever follows the plan.
void Fire(const Pen &d)
{
    auto goal = [](float t) { t = fmodf(t + 60.0f, 12.0f); return t < 2.5f ? 0.0f : t < 4.0f ? Smooth01((t - 2.5f) / 1.5f) * 0.5f : t < 6.0f ? 0.5f : t < 7.2f ? 0.5f - 0.65f * Smooth01((t - 6.0f) / 1.2f) : t < 8.8f ? -0.15f : t < 11.0f ? -0.15f + 0.95f * Smooth01((t - 8.8f) / 2.2f) : 0.8f - 0.8f * Smooth01(t - 11.0f); };
    const float lo = -0.52f, x0 = -0.30f, now = 0.05f;
    auto P = [&](float x, float v) { return d.P(x, lo + 1.0f * v); };
    for (int i = 0; i < 52; ++i)
    {
        const float x = LerpF(x0, 0.96f, i / 52.0f), y = LerpF(x0, 0.96f, (i + 1) / 52.0f), dim = x < now ? 0.4f : 1.0f;
        SoftLine(P(x, 0.2f + goal(d.t + 4.0f * (x - now))), P(y, 0.2f + goal(d.t + 4.0f * (y - now))), 9.0f * d.k, d.F(GOOD, 0.30f * dim));
        SoftLine(P(x, 0.2f + goal(d.t + 4.0f * (x - now))), P(y, 0.2f + goal(d.t + 4.0f * (y - now))), 1.8f * d.k, d.F(GOOD, 0.9f * dim));
    }
    const float v = 0.2f + goal(d.t - 0.10f) + 0.02f * sinf(d.t * 5.0f);
    SoftLine(P(now, -0.15f), P(now, 1.2f), 1.0f * d.k, d.F(LINE));
    d.Dot(P(now, v), 4.4f, WHITE);
    const Vector2 r = d.P(-0.68f, 0.14f);
    Tower(d, -0.86f, -0.62f, 0.80f);
    SoftLine(d.P(-1, -0.62f), d.P(-0.42f, -0.62f), 1.4f * d.k, d.F(LINE));
    BoosterIcon(r, 0.0f, 1.0f * d.k, d.F(HULL));
    for (int i = -1; i <= 1; ++i) Flame(d, {r.x + 5.0f * i * d.k, r.y + 23.0f * d.k}, 10.0f + 26.0f * v, 3.4f);
}
void Level(const Pen &d)
{
    const int level = GameLevel();
    for (int i = 0; i < 3; ++i)
    {
        const float beat = i <= level ? 0.75f + 0.25f * sinf(d.t * (3.0f + 2.5f * level) - i * 0.9f) : 0.0f;
        const Color c = i <= level ? d.F(level == 2 ? Color{255, 96, 84, 255} : (level == 1 ? HILITE : GOOD), beat) : d.F(Color{52, 64, 78, 255});
        const float x = -0.36f + 0.30f * i;
        const Vector2 a = d.P(x, 0.42f), b = d.P(x + 0.22f, 0.0f), e = d.P(x, -0.42f);
        SoftLine(a, b, 9.0f * d.k, c); SoftLine(b, e, 9.0f * d.k, c);
    }
}
void Arms(const Pen &d, float x, float y, float shut)
{
    const float o = LerpF(0.17f, 0.055f, shut);
    SoftLine(d.P(x - 0.30f, y), d.P(x - o, y), 3.4f * d.k, d.F(LINE)); SoftLine(d.P(x + o, y), d.P(x + 0.30f, y), 3.4f * d.k, d.F(LINE));
    SoftDisc(d.P(x - o, y), 2.6f * d.k, d.F(HILITE)); SoftDisc(d.P(x + o, y), 2.6f * d.k, d.F(HILITE));
}
void Booster(const Pen &d)
{
    SoftLine(d.P(-1, -0.86f), d.P(1, -0.86f), 1.4f * d.k, d.F(LINE));
    Tower(d, 0.36f, -0.86f, 0.70f);
    const float q = fmodf(d.t, 6.0f), u = Smooth01(q / 4.4f), sway = (1.0f - u) * (0.34f * sinf(q * 2.1f) - 0.18f), y = LerpF(1.30f, 0.0f, u);
    const Vector2 p = d.P(sway, y);
    Arms(d, 0.0f, 0.30f, Smooth01((q - 3.6f) / 0.7f));
    if (q < 4.4f) Flame(d, {p.x, p.y + 25.0f * d.k}, 26.0f, 5.0f);
    BoosterIcon(p, (1.0f - u) * 0.30f * cosf(q * 2.1f), 0.95f * d.k, d.F(HULL));
}
void Ship(const Pen &d)
{
    SoftLine(d.P(-1, -0.86f), d.P(1, -0.86f), 1.4f * d.k, d.F(LINE));
    Tower(d, 0.62f, -0.86f, 0.55f);
    const float q = fmodf(d.t, 6.5f), u = ClampF(q / 5.0f, 0.0f, 1.0f), flip = Smooth01((u - 0.52f) / 0.20f);
    auto way = [&](float v) { return Bezier(d.P(-0.85f, 0.95f), d.P(-0.45f, 0.45f), d.P(0.16f, 0.35f), d.P(0.26f, -0.05f), v); };
    d.Path(way, 1.0f, 1.2f, d.F(ACCENT, 0.35f));
    Arms(d, 0.26f, 0.12f, Smooth01((q - 4.5f) / 0.6f));
    const Vector2 p = way(1.0f - powf(1.0f - u, 1.5f));
    const float a = LerpF(1.35f, 0.0f, flip) - 0.25f * sinf(MY_PI * flip);
    if (u > 0.54f && u < 1.0f) Flame(d, {p.x - 17.0f * d.k * sinf(a), p.y + 18.0f * d.k * cosf(a)}, 22.0f, 4.0f);
    ShipIcon(p, a, 0.90f * d.k, d.F(HULL));
}
// Two of them come down side by side, one see-through; now this one is ahead, now the other.
void Race(const Pen &d)
{
    SoftLine(d.P(-1, -0.86f), d.P(1, -0.86f), 1.4f * d.k, d.F(LINE));
    const float q = fmodf(d.t, 6.4f), lead = 0.16f * sinf(1.9f * q);
    for (int i = 0; i < 2; ++i)
    {
        const float u = Smooth01(q / (i ? 5.0f : 4.7f)), y = LerpF(1.25f, -0.30f, u) + (i ? lead : -lead) * (1.0f - u), x = i ? 0.38f : -0.38f, sway = (1.0f - u) * 0.10f * sinf(q * 2.3f + 2.0f * i);
        const Color c = i ? Color{96, 214, 255, 120} : HULL;
        const Vector2 p = d.P(x + sway, y);
        if (u < 0.995f) Flame(d, {p.x, p.y + 23.0f * d.k}, 24.0f, 4.6f);
        ShipIcon(p, (1.0f - u) * 0.22f * cosf(q * 2.3f + 2.0f * i), 0.95f * d.k, d.F(c, i ? 0.55f : 1.0f));
        SoftLine(d.P(x - 0.20f, -0.80f), d.P(x + 0.20f, -0.80f), 3.0f * d.k, d.F(i ? Color{96, 214, 255, 255} : ACCENT, 0.4f + 0.6f * u));
    }
}
void Tunnel(const Pen &d)
{
    const float tilt = 1.02f + 0.22f * sinf(d.t * 0.7f);
    const Vector2 c = d.P(0.05f, 0.0f);
    for (int i = -4; i <= 4; ++i)
    {
        const float y0 = i * 0.21f + 0.03f;
        auto line = [&](float u) { const float x = LerpF(-1.0f, 1.0f, u), near = expf(-7.0f * (x + 0.02f) * (x + 0.02f)) + 0.45f * ClampF((x + 0.1f) * 2.0f, 0.0f, 1.0f) * (1.0f - 0.5f * x); return d.P(x, y0 + (y0 >= 0.0f ? 0.42f : -0.42f) * near * expf(-2.0f * fabsf(y0))); };
        const float run = fmodf(d.t * 0.55f + 0.37f * (i + 4), 1.0f);
        d.Path(line, 1.0f, 1.0f, d.F(LINE, 0.55f), 30);
        for (int j = 0; j < 8; ++j) { const float u = run - 0.018f * j; if (u > 0.018f) SoftLine(line(u), line(u - 0.018f), 1.9f * d.k, d.F(ACCENT, 0.9f - 0.11f * j)); }
    }
    for (int j = 0; j < 3; ++j)
        d.Path([&](float u) { const float q = LerpF(-1.0f, 1.0f, u); return Vector2{c.x + (-34.0f - 3.0f * j + 30.0f * q * q) * d.k, c.y + 74.0f * q * d.k}; }, 1.0f, 2.2f, d.F(FIRE, 0.75f - 0.22f * j), 24);
    ShipIcon(c, -tilt, 1.35f * d.k, d.F(HULL));
}
void Setup(const Pen &d)
{
    d.Ball(d.P(-0.52f, 0.10f), 0.20f * d.h, EARTH, EARTH_NIGHT, d.t * 0.35f + 1.0f);
    for (int i = 0; i < 4; ++i)
    {
        const float y = 0.48f - 0.32f * i, v = 0.5f + 0.42f * sinf(d.t * (0.5f + 0.13f * i) + 1.9f * i);
        const Vector2 a = d.P(-0.02f, y), b = d.P(0.80f, y);
        SoftBar(a.x, a.y, b.x - a.x, 4.0f * d.k, d.F(Color{52, 64, 78, 255}), d.F(Color{52, 64, 78, 255}));
        SoftBar(a.x, a.y, (b.x - a.x) * v, 4.0f * d.k, d.F(ACCENT, 0.5f), d.F(ACCENT));
        SoftDisc({LerpF(a.x, b.x, v), a.y}, 6.0f * d.k, d.F(WHITE));
    }
}
void Hangar(const Pen &d)
{
    SoftLine(d.P(-0.62f, -0.78f), d.P(0.62f, -0.78f), 1.4f * d.k, d.F(LINE));
    static const Color COATS[] = {{222, 228, 234, 255}, {214, 70, 60, 255}, {74, 130, 214, 255}, {240, 150, 56, 255}, {224, 186, 90, 255}, {238, 150, 176, 255}};
    const float q = d.t * 0.5f;
    const Color c = LerpColor(COATS[(int)q % 6], COATS[((int)q + 1) % 6], Smooth01((fmodf(q, 1.0f) - 0.6f) / 0.4f));
    BoosterIcon(d.P(-0.24f, -0.12f), 0.0f, 2.05f * d.k, d.F(c));
    ShipIcon(d.P(0.26f, -0.23f), 0.0f, 2.35f * d.k, d.F(c));
}
// Halls and towers that rise one after the other.
void Growing(const Pen &d)
{
    const float g = -0.74f;
    SoftLine(d.P(-1, g), d.P(1, g), 1.4f * d.k, d.F(LINE));
    const float q = fmodf(d.t, 9.0f);
    auto up = [&](float from) { return Smooth01((q - from) / 0.8f) * (1.0f - Smooth01((q - 8.4f) / 0.5f)); };
    struct Hall { float x, w, h, from; };
    static const Hall HALLS[] = {{-0.74f, 0.22f, 0.34f, 0.2f}, {-0.48f, 0.16f, 0.62f, 0.8f}, {0.80f, 0.20f, 0.26f, 1.4f}};
    for (const Hall &h : HALLS)
    {
        const float k = up(h.from);
        const Vector2 a = d.P(h.x - 0.5f * h.w, g + h.h * k), b = d.P(h.x + 0.5f * h.w, g);
        DrawRectangleV(a, {b.x - a.x, b.y - a.y}, d.F(Color{52, 68, 88, 255}));
        SoftLine(a, {b.x, a.y}, 1.6f * d.k, d.F(ACCENT, 0.8f));
    }
    const float t1 = up(2.0f), t2 = up(3.2f);
    if (t1 > 0.02f) Tower(d, -0.16f, g, LerpF(g, 0.60f, t1));
    if (t2 > 0.02f) Tower(d, 0.52f, g, LerpF(g, 0.60f, t2));
    if (t1 > 0.9f) { Arms(d, -0.02f, 0.28f, 1.0f); BoosterIcon(d.P(-0.02f, -0.02f), 0.0f, 0.95f * d.k, d.F(HULL)); }
    if (t2 > 0.9f) { Arms(d, 0.34f, 0.28f, 1.0f); ShipIcon(d.P(0.34f, 0.12f), 0.0f, 0.95f * d.k, d.F(HULL)); }
}
// A ship comes up to the station from below.
void Station(const Pen &d)
{
    const Limb l = Edge(d);
    const float q = fmodf(d.t, 10.0f), gap = 0.52f * (1.0f - Smooth01(q / 5.0f));
    const Vector2 s = l.At(0.0f);
    const float u = d.k;
    const Color body = d.F(Color{206, 214, 222, 255}), wing = d.F(Color{62, 96, 158, 255});
    SoftLine({s.x - 74 * u, s.y - 30 * u}, {s.x + 74 * u, s.y - 30 * u}, 2.0f * u, d.F(LINE));
    for (int i = -1; i <= 1; i += 2)
        for (int j = 0; j < 2; ++j)
        {
            const float x = s.x + i * (46.0f + 20.0f * j) * u;
            DrawRectangleV({x - 7 * u, s.y - 58 * u}, {14 * u, 25 * u}, wing); DrawRectangleV({x - 7 * u, s.y - 27 * u}, {14 * u, 25 * u}, wing);
        }
    SoftBar(s.x - 26 * u, s.y - 30 * u, 52 * u, 13 * u, body, body);
    SoftBar(s.x - 6 * u, s.y - 14 * u, 12 * u, 9 * u, body, body);
    SoftLine({s.x, s.y - 26 * u}, {s.x, s.y - 8 * u}, 9.0f * u, body);
    const Vector2 p = {s.x, s.y + 16 * u + gap * d.h * 0.5f};
    ShipIcon(p, 0.0f, 0.95f * u, d.F(HULL));
    if (q > 5.0f) for (int i = 0; i < 3; ++i) d.Dot({s.x + 9.0f * u * (i - 1), s.y - 30 * u}, 1.8f, Smooth01((q - 5.2f - 0.4f * i) / 0.3f) > 0.5f ? HILITE : LINE);
}
void Controls(const Pen &d)
{
    const int now = (int)(d.t * 1.6f) % 5;
    if (pad::Used())
    {
        const pad::Button B[4] = {pad::Y, pad::B, pad::A, pad::X};
        for (int i = 0; i < 4; ++i)
        {
            const float a = MY_PI * (0.5f - 0.5f * i);
            DrawSign(pad::Name(B[i])[1] - 'A', d.R(a, 0.52f), (i == now ? 42.0f : 34.0f) * d.k, d.a * (i == now ? 1.0f : 0.6f));
        }
        return;
    }
    Key(d, d.P(0.0f, 0.46f), 30, 30, "W", now == 0);
    Key(d, {d.c.x - 35 * d.k, d.P(0, 0.08f).y}, 30, 30, "A", now == 1); Key(d, d.P(0.0f, 0.08f), 30, 30, "S", now == 2); Key(d, {d.c.x + 35 * d.k, d.P(0, 0.08f).y}, 30, 30, "D", now == 3);
    Key(d, d.P(0.0f, -0.40f), 128, 28, "SPACE", now == 4);
}
void Career(const Pen &d)
{
    auto way = [&](float u) { return Bezier(d.P(-0.70f, -0.42f), d.P(-0.10f, -1.15f), d.P(-0.05f, 1.15f), d.P(0.68f, 0.40f), u); };
    d.Path(way, d.Grow(0.0f, 1.2f), 1.4f, d.F(LINE));
    int next = 0;
    while (next < CAREER_FLIGHTS && CareerStars(next)) ++next;
    const Vector2 e = way(0.0f), m = way(1.0f);
    d.Air(e, 0.11f * d.h); d.Ball(e, 0.11f * d.h, EARTH, EARTH_NIGHT, 2.4f); d.Ball(m, 0.10f * d.h, MARS_DAY, MARS_NIGHT, 2.4f);
    for (int i = 0; i < CAREER_FLIGHTS; ++i)
    {
        const float u = 0.13f + 0.74f * i / (CAREER_FLIGHTS - 1), show = d.Grow(0.08f * i, 0.3f);
        const Vector2 p = way(u);
        if (show <= 0.0f) continue;
        if (i < next) d.Dot(p, 3.6f, HILITE, 3.0f);
        else if (i == next) { d.Dot(p, 3.6f, WHITE, 3.0f); SoftRing(p, (6.0f + 7.0f * fmodf(d.t * 0.8f, 1.0f)) * d.k, 1.6f * d.k, d.F(WHITE, 1.0f - fmodf(d.t * 0.8f, 1.0f))); }
        else SoftRing(p, 3.4f * d.k, 1.5f * d.k, d.F(LINE, show));
    }
}
void Missions(const Pen &d)
{
    const Vector2 e = d.P(-0.55f, -0.20f), m = d.P(0.18f, 0.42f), r = d.P(0.74f, -0.34f);
    const float re = 0.17f * d.h, g = d.Grow(0.0f, 1.0f);
    SoftRing(e, re * 1.42f, 1.2f * d.k, d.F(LINE));
    auto a = [&](float u) { return Bezier(d.P(-0.52f, 0.34f), d.P(-0.35f, 0.80f), d.P(-0.05f, 0.85f), {m.x - 0.075f * d.h, m.y - 0.04f * d.h}, u); };
    auto b = [&](float u) { return Bezier(d.P(-0.42f, -0.72f), d.P(0.0f, -1.10f), d.P(0.45f, -0.95f), {r.x - 0.05f * d.h, r.y + 0.10f * d.h}, u); };
    d.Path(a, g, 1.3f, d.F(ACCENT, 0.55f)); d.Path(b, g, 1.3f, d.F(HILITE, 0.55f));
    d.Air(e, re); d.Ball(e, re, EARTH, EARTH_NIGHT, 2.5f); d.Ball(m, 0.06f * d.h, MOONLIT, MOON_NIGHT, 2.5f); d.Ball(r, 0.10f * d.h, MARS_DAY, MARS_NIGHT, 2.5f);
    const float q = d.t * 1.1f;
    d.Dot({e.x + re * 1.42f * cosf(q), e.y - re * 1.42f * sinf(q)}, 2.6f, WHITE); d.Dot({e.x + re * 1.42f * cosf(q + MY_PI), e.y - re * 1.42f * sinf(q + MY_PI)}, 2.6f, ACCENT);
    if (g >= 1.0f) { d.Dot(a(Smooth01(fmodf(d.t * 0.20f, 1.0f))), 2.6f, WHITE); d.Dot(b(Smooth01(fmodf(d.t * 0.13f + 0.4f, 1.0f))), 2.6f, WHITE); }
}
void Resume(const Pen &d)
{
    const float r = 0.27f * d.h;
    SoftRing(d.c, r + 2.0f * d.k * sinf(d.t * 3.0f), 2.4f * d.k, d.F(ACCENT, 0.8f));
    SoftTriangle({d.c.x - 0.30f * r, d.c.y - 0.46f * r}, {d.c.x - 0.30f * r, d.c.y + 0.46f * r}, {d.c.x + 0.50f * r, d.c.y}, d.F(WHITE));
}
}

namespace title
{
float Film(Camera3D &camera, float t)
{
    const int n = sizeof(SHOTS) / sizeof(SHOTS[0]);
    const float q = fmodf(std::max(t, 0.0f), SHOT_TIME), u = q / SHOT_TIME;
    const Shot &s = SHOTS[(int)(std::max(t, 0.0f) / SHOT_TIME) % n];
    const float ease = LerpF(u, Smooth01(u), 0.35f);
    camera.position = VLerp(s.from, s.to, ease);
    camera.target = VLerp(s.look, s.lookTo, ease);
    camera.position.x += 0.05f * sinf(t * 0.61f); camera.position.y += 0.04f * sinf(t * 0.83f + 1.0f);       // somebody holds it
    camera.up = {0, 1, 0};
    camera.fovy = s.fov;
    return 1.0f - Smooth01(q / DIP) * Smooth01((SHOT_TIME - q) / DIP);
}

void Draw(Sketch what, Rectangle b, float t, float k, float alpha)
{
    if (what == NONE || alpha <= 0.0f) return;
    BeginScissorMode((int)b.x, (int)b.y, (int)b.width, (int)b.height);
    const Pen d = {{b.x + b.width * 0.5f, b.y + b.height * 0.5f}, b.width, b.height, k, alpha, std::max(t, 0.0f)};
    switch (what)
    {
        case RESUME: Resume(d); break;
        case CAREER: Career(d); break;
        case MISSIONS: Missions(d); break;
        case HOP: Hop(d); break;
        case STARLINK: Starlink(d); break;
        case TANKER: Tanker(d); break;
        case MOON: Moon(d); break;
        case MARS: Mars(d); break;
        case FREE: Free(d); break;
        case GAMES: Games(d); break;
        case LEVEL: Level(d); break;
        case BOOSTER: Booster(d); break;
        case SHIP: Ship(d); break;
        case TUNNEL: Tunnel(d); break;
        case SETUP: Setup(d); break;
        case HANGAR: Hangar(d); break;
        case CONTROLS: Controls(d); break;
        case BASE: Growing(d); break;
        case STATION: Station(d); break;
        case SCOPE: Scope(d); break;
        case TEST: Test(d); break;
        case FIRE: Fire(d); break;
        case RACE: Race(d); break;
        default: break;
    }
    EndScissorMode();
}
}