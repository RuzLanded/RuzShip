// What the minigames look like. The rules are in arcade.cpp.

#include "arcade.h"
#include "approach.h"
#include "arcade_rules.h"
#include "hud.h"
#include "menu.h"
#include "pad_draw.h"
#include "raptor.h"
#include "ui.h"
#include "util.h"

namespace
{
const Color INK = {8, 12, 18, 255}, DIM = {160, 174, 190, 255}, FAINT = {74, 88, 104, 255}, ACCENT = {130, 200, 255, 255}, GILT = {255, 206, 92, 255},
            GOOD = {110, 224, 146, 255}, SOSO = {255, 186, 84, 255}, BAD = {255, 92, 80, 255}, HULL = {214, 220, 226, 255};

Color ScoreColor(float p) { return p < 0.0f ? FAINT : (p >= 95.0f ? GILT : (p >= 50.0f ? GOOD : (p >= 20.0f ? SOSO : BAD))); }
const char *ScoreWord(float p) { return p >= 95.0f ? "PERFECT" : (p >= 75.0f ? "GREAT" : (p >= 50.0f ? "GOOD" : (p >= 20.0f ? "SHAKY" : "MISSED"))); }
float Forgiving(const Arcade &a) { return a.level == ARCADE_EASY ? 1.6f : (a.level == ARCADE_NORMAL ? 1.0f : 0.7f); }
const char *Go() { return pad::Used() ? pad::Name(pad::A) : "SPACE"; }

struct Box { int x, y, w, h, cx; };

int KeyWidth(const char *key) { return key[0] == 1 ? (int)SignWidth(key[1] - 'A', 38.0f) : std::max(UiMeasure(key, 18) + 24, 34); }
int KeyCap(const char *key, int x, int y, bool lit)         // returns its width
{
    if (key[0] == 1)            // a button of the controller; it jumps when the moment has come
    {
        const float w = (float)KeyWidth(key), beat = lit ? 0.5f + 0.5f * sinf((float)GetTime() * 16.0f) : 0.0f;
        const Vector2 c = {x + w * 0.5f, y + 16.0f};
        if (lit) SoftRing(c, 22.0f + 4.0f * beat, 3.0f, Fade(WHITE, 0.9f - 0.4f * beat));
        DrawSign(key[1] - 'A', c, 34.0f + 5.0f * beat, lit ? 1.0f : 0.72f);
        return (int)w;
    }
    const int w = std::max(UiMeasure(key, 18) + 24, 34);
    DrawRectangleRounded({(float)x, (float)y, (float)w, 32.0f}, 0.28f, 6, lit ? Color{236, 242, 248, 255} : Color{44, 54, 66, 255});
    DrawRectangleRounded({(float)x, (float)y + 29.0f, (float)w, 5.0f}, 0.5f, 4, lit ? Color{150, 164, 180, 255} : Color{26, 34, 44, 255});
    UiText(key, x + (w - UiMeasure(key, 18)) / 2, y + 7, 18, lit ? INK : DIM);
    return w;
}

float g_hitT = 99.0f, g_hitScore = 0.0f, g_since = 99.0f;       // the panel answers every press; and it slides in

Box Panel(int sw, int sh, int w, int h, const char *title, Color c)
{
    const float hit = 1.0f - Smooth01(g_hitT / 0.22f), in = 1.0f - Smooth01(g_since / 0.16f);
    const int jolt = g_hitScore < 20.0f ? (int)(9.0f * hit * sinf(g_hitT * 70.0f)) : 0, lift = g_hitScore >= 20.0f ? (int)(5.0f * hit) : 0;
    const Box b = {(sw - w) / 2 + jolt, sh - HudBar(sw, sh) - PadBarRoom(sh) - 14 - h - lift + (int)(46.0f * in), w, h, sw / 2 + jolt};
    DrawRectangle(b.x, b.y, w, h, Fade(INK, 0.80f));
    if (hit > 0.0f) DrawRectangle(b.x, b.y, w, h, Fade(ScoreColor(g_hitScore), 0.22f * hit));
    DrawRectangle(b.x, b.y, w, 3 + (int)(5.0f * hit), hit > 0.0f ? LerpColor(c, ScoreColor(g_hitScore), hit) : c);
    UiText(title, b.x + 18, b.y + 14, 22, WHITE);
    return b;
}
// The key to press, top right; it lights up when the moment is near.
void Prompt(const Box &b, const char *key, const char *what, bool lit)
{
    const int tw = UiMeasure(what, 16), kw = KeyWidth(key);
    KeyCap(key, b.x + b.w - 18 - tw - 12 - kw, b.y + 9, lit);
    UiText(what, b.x + b.w - 18 - tw, b.y + 17, 16, lit ? WHITE : DIM);
}

void Turned(Vector2 a, Vector2 b, Vector2 c, Vector2 at, float cs, float sn, Color col)
{
    auto t = [&](Vector2 p) { return Vector2{at.x + p.x * cs - p.y * sn, at.y + p.x * sn + p.y * cs}; };
    const Vector2 p = t(a), q = t(b), r = t(c);
    if ((q.x - p.x) * (r.y - p.y) - (q.y - p.y) * (r.x - p.x) > 0.0f) DrawTriangle(p, r, q, col); else DrawTriangle(p, q, r, col);
}
void Slab(float x0, float y0, float x1, float y1, Vector2 at, float cs, float sn, Color c)
{
    Turned({x0, y0}, {x1, y0}, {x1, y1}, at, cs, sn, c);
    Turned({x0, y0}, {x1, y1}, {x0, y1}, at, cs, sn, c);
}

void ArrowSign(Vector2 at, int dir, float k, Color c)
{
    const float a = (dir - 1) * MY_PI * 0.5f, cs = cosf(a), sn = sinf(a);
    Turned({0, -13 * k}, {-12 * k, 1 * k}, {12 * k, 1 * k}, at, cs, sn, c);
    Slab(-5 * k, 0, 5 * k, 13 * k, at, cs, sn, c);
}

// ------------------------------------------------------------------ the games

void Ignition(const Arcade &a, const Simulation &s, int sw, int sh)
{
    const Box b = Panel(sw, sh, 620, 196, "LIGHT ALL 33 ENGINES", GILT);
    const float sweep = ArcadeSweep(a, s), sec = 0.50f / 1.05f * 360.0f;        // degrees the hand moves in a real second
    const Vector2 c = {(float)b.cx, b.y + 112.0f};
    const float off = ArcadeTiming(a, s);
    Prompt(b, Go(), "PRESS IN THE GREEN", a.step < 3 && off > -0.25f && off < 0.2f);
    DrawRing(c, 66, 74, 0, 360, 60, {40, 50, 62, 255});
    if (a.step < 3)
    {
        const float mid = a.zone[a.step] * 360.0f - 90.0f, wide = 0.20f * Forgiving(a) * sec, core = 0.062f * Forgiving(a) * sec;
        DrawRing(c, 66, 74, mid - wide, mid + wide, 30, Fade(GOOD, 0.55f));
        DrawRing(c, 64, 76, mid - core, mid + core, 16, GILT);
        if (sweep >= 0.0f)
        {
            const float h = (sweep * 360.0f - 90.0f) * DEG2RAD;
            DrawLineEx({c.x + 58 * cosf(h), c.y + 58 * sinf(h)}, {c.x + 80 * cosf(h), c.y + 80 * sinf(h)}, 4.0f, WHITE);
        }
    }
    for (int i = 0; i < 33; ++i)
    {
        float x, z, r;
        BoosterEngine(i, x, z, r);
        const int ring = i < 3 ? 0 : (i < 13 ? 1 : 2);
        const bool dead = (s.deadEngines >> i) & 1ull;
        Color col = {52, 62, 74, 255};
        if (ring < a.step) col = dead ? BAD : Color{255, 226, 190, 255};
        else if (ring == a.step) col = LerpColor(col, ACCENT, 0.35f + 0.25f * sinf(a.t * 9.0f));
        DrawCircleV({c.x + x * 58.0f, c.y + z * 58.0f}, r * 46.0f, col);
    }
    const char *names[3] = {"3 IN THE CENTER", "10 IN THE MIDDLE", "20 OUTSIDE"};
    for (int i = 0; i < 3; ++i)
    {
        const int y = b.y + 72 + i * 32;
        UiText(names[i], b.x + 18, y, 16, i == a.step ? WHITE : (i < a.step ? DIM : FAINT));
        if (a.part[i] >= 0.0f) UiTextRight(ScoreWord(a.part[i]), b.x + b.w - 18, y, 16, ScoreColor(a.part[i]));
    }
}

void MaxQ(const Arcade &a, int sw, int sh)
{
    const Box b = Panel(sw, sh, 660, 138, "MAX-Q: HOLD THE THROTTLE IN THE BAND", ACCENT);
    const float x0 = b.x + 24.0f, w = b.w - 48.0f, y = b.y + 68.0f, h = 30.0f, c = ArcadeBand(a, a.t), hw = ArcadeBandHalf(a, a.t);
    const bool in = fabsf(a.mark - c) < hw;
    if (pad::Used()) UiTextRight(pad::Name(pad::LS_X), b.x + b.w - 16, b.y + 11, 26, WHITE);
    else { KeyCap("<", b.x + b.w - 94, b.y + 9, true); KeyCap(">", b.x + b.w - 52, b.y + 9, true); }
    DrawRectangle((int)x0, (int)y, (int)w, (int)h, {30, 40, 52, 255});
    const float l = ClampF(c - hw, 0.0f, 1.0f), r = ClampF(c + hw, 0.0f, 1.0f);
    DrawRectangle((int)(x0 + l * w), (int)y, (int)((r - l) * w), (int)h, Fade(in ? GOOD : SOSO, 0.60f));
    DrawRectangle((int)(x0 + a.mark * w) - 3, (int)y - 8, 6, (int)h + 16, in ? WHITE : BAD);
    UiText("LESS", (int)x0, (int)(y + h) + 12, 14, DIM);
    UiTextRight("MORE", (int)(x0 + w), (int)(y + h) + 12, 14, DIM);
    if (const float gust = ArcadeGust(a, a.t); fabsf(gust) > 0.02f)
    {
        const int dir = gust > 0.0f ? 1 : -1;
        for (int i = 0; i < 3; ++i) Turned({-9, -10}, {-9, 10}, {9, 0}, {b.cx - dir * (210.0f - i * 22.0f - 60.0f * (1.0f - fabsf(gust))), y - 16.0f}, (float)dir, 0.0f, Fade(BAD, fabsf(gust) * (1.0f - 0.2f * i)));
        UiTextCentered("GUST", b.cx, (int)y - 25, 17, Fade(BAD, fabsf(gust)));
    }
    const float left = ClampF(1.0f - a.t / ArcadeMaxQTime(a), 0.0f, 1.0f);
    DrawRectangle(b.cx - 100, (int)(y + h) + 18, 200, 4, {40, 50, 62, 255});
    DrawRectangle(b.cx - 100, (int)(y + h) + 18, (int)(200 * left), 4, ACCENT);
}

void Staging(const Arcade &a, const Simulation &s, int sw, int sh)
{
    const Box b = Panel(sw, sh, 620, 186, "HOT-STAGING: THREE BEATS", SOSO);
    const float now = ArcadeTiming(a, s);
    Prompt(b, Go(), "WHEN THE RINGS MEET", now > -0.25f && now < 0.2f);
    const char *names[3] = {"SHIP ENGINES ON", "BOOSTER OFF", "LET GO"};
    for (int i = 0; i < 3; ++i)
    {
        const Vector2 c = {(float)b.cx + (i - 1) * 190.0f, b.y + 104.0f};
        const bool on = i == a.step, done = a.part[i] >= 0.0f;
        DrawRing(c, 25, 30, 0, 360, 40, done ? ScoreColor(a.part[i]) : (on ? WHITE : FAINT));
        if (done) DrawCircleV(c, 14, Fade(ScoreColor(a.part[i]), 0.8f));
        else if (i <= a.step + 1)
        {
            Arcade q; q.game = a.game; q.level = a.level; q.t = a.t; q.rate = a.rate; q.step = i;
            const float off = i > 0 && a.step == 0 ? -9.0f : ArcadeTiming(q, s);
            if (off > -1.8f)
            {
                const float r = std::max(27.5f - off * 58.0f, 4.0f);
                DrawRing(c, r - 2.0f, r + 2.0f, 0, 360, 48, Fade(fabsf(off) < 0.062f * Forgiving(a) ? GILT : ACCENT, ClampF(1.8f + off, 0.0f, 1.0f)));
            }
        }
        UiTextCentered(names[i], (int)c.x, b.y + 154, 15, on ? WHITE : DIM);
    }
}

void Boostback(const Arcade &a, const Simulation &s, int sw, int sh)
{
    const Box b = Panel(sw, sh, 740, 168, "BOOSTBACK: STOP IT ON THE TOWER", ACCENT);
    const float left = ArcadeImpact(s), off = ArcadeTiming(a, s);
    Prompt(b, Go(), "ENGINES OFF", off > -0.35f && off < 0.3f);
    // Far away is squeezed together, close to the tower it is drawn large.
    const float x0 = b.x + 20.0f, w = b.w - 40.0f, home = x0 + w * 0.24f, y = b.y + 112.0f;
    auto at = [&](float u) { const float k = asinhf(fabsf(u) / 22.0f) / asinhf(5000.0f / 22.0f) * w * 0.74f; return ClampF(home + (u < 0.0f ? -k : k), x0, x0 + w); };
    const bool sea = HasSea(s.planet);
    const float beach = at(COAST_X);
    DrawRectangle((int)x0, (int)y, (int)w, 14, {58, 76, 52, 255});
    if (sea) DrawRectangle((int)beach, (int)y, (int)(x0 + w - beach), 14, {30, 74, 122, 255});
    DrawRectangle((int)at(-10.0f), (int)y - 5, (int)(at(10.0f) - at(-10.0f)), 24, Fade(GOOD, 0.55f));
    DrawRectangle((int)at(-3.0f), (int)y - 5, (int)(at(3.0f) - at(-3.0f)), 24, GILT);
    // The tower.
    DrawRectangle((int)home - 13, (int)y - 46, 7, 46, HULL);
    DrawRectangle((int)home - 13, (int)y - 34, 22, 4, HULL);
    UiTextCentered("TOWER", (int)home, (int)y + 24, 14, DIM);
    if (sea) UiText("SEA", (int)beach + 60, (int)y + 24, 14, DIM);
    for (float km : {10.0f, 100.0f}) UiTextCentered(TextFormat("%.0f KM", km), (int)at(km * 100.0f), (int)y + 24, 14, FAINT);
    const float x = at(left), beat = 0.5f + 0.5f * sinf(a.t * 14.0f);
    const Color c = fabsf(left) < 10.0f ? GILT : (left < 0.0f ? BAD : WHITE);
    DrawRing({x, y + 7}, 12 + 3 * beat, 15 + 3 * beat, 0, 360, 32, c);
    DrawRectangle((int)x - 1, (int)y - 26, 3, 30, c);
    DrawRectangle((int)x - 24, (int)y + 6, 48, 3, c);
    BoosterIcon({x, y - 46}, -1.35f, 0.6f, c);
    UiText(TextFormat("COMES DOWN %.1f KM %s", fabsf(left) / 100.0f, left < 0.0f ? "TOO FAR" : "OUT"), b.x + 18, b.y + 42, 15, DIM);
}

void FaultKeys(const Arcade &a, int sw, int sh)
{
    const Box b = Panel(sw, sh, a.step ? 820 : 660, 172, a.step ? TextFormat("AND NOW %s", ArcadeFault(a)) : ArcadeFault(a), BAD);
    const bool blink = fmodf(a.t, 0.5f) < 0.3f;
    UiTextRight(a.step ? "RED: PRESS THE OPPOSITE" : pad::Say("{<DPAD> OR <LS>|ARROW KEYS}, IN THIS ORDER"), b.x + b.w - 18, b.y + 17, 16, blink ? WHITE : DIM);
    const int step = 72, x0 = b.cx - (a.keyCount - 1) * step / 2;
    for (int i = 0; i < a.keyCount; ++i)
    {
        const bool done = i < a.keyAt, on = i == a.keyAt;
        const float pop = on ? 4.0f * (1.0f - Smooth01(a.hitT / 0.12f)) + 2.0f : (i == a.keyAt - 1 ? 7.0f * (1.0f - Smooth01(a.hitT / 0.15f)) : 0.0f);
        const Rectangle r = {(float)(x0 + i * step - 29) - pop, b.y + 54.0f - pop, 58.0f + 2.0f * pop, 58.0f + 2.0f * pop};
        const bool red = a.red[i];
        DrawRectangleRounded(r, 0.2f, 6, done ? Color{34, 92, 60, 255} : (on ? (red ? BAD : Color{232, 238, 244, 255}) : (red ? Color{96, 34, 34, 255} : Color{38, 48, 60, 255})));
        ArrowSign({r.x + 29 + pop, r.y + 29 + pop}, a.keys[i], 1.15f + 0.03f * pop, done ? GOOD : (on ? (red ? WHITE : INK) : (red ? Color{230, 150, 140, 255} : DIM)));
    }
    const float left = ClampF(1.0f - a.t / a.limit, 0.0f, 1.0f);
    DrawRectangle(b.x + 18, b.y + 138, b.w - 36, 10, {40, 50, 62, 255});
    DrawRectangle(b.x + 18, b.y + 138, (int)((b.w - 36) * left), 10, left > 0.45f ? GOOD : (left > 0.2f ? SOSO : BAD));
}

// Falling towards the one right moment, from left to right.
void Moment(const Arcade &a, const Simulation &s, bool flip, int sw, int sh)
{
    const Box b = Panel(sw, sh, 740, 158, flip ? "THE FLIP: SWING IT UPRIGHT" : "LANDING BURN: LIGHT IT AT THE RIGHT HEIGHT", flip ? Color{225, 165, 255, 255} : SOSO);
    const float now = (float)(s.missionTime - a.from), off = ArcadeTiming(a, s), end = std::max(a.last, a.ideal + 0.6f) + 0.5f, pace = 0.82f;
    Prompt(b, Go(), flip ? "PRESS AND HOLD" : "IGNITION", off > -0.35f && off < 0.35f);
    const float x0 = b.x + 24.0f, w = b.w - 48.0f, y = b.y + 98.0f;
    auto at = [&](float t) { return x0 + w * ClampF(t / end, 0.0f, 1.0f); };
    const float wide = 0.42f * Forgiving(a) * pace, core = 0.105f * Forgiving(a) * pace;
    DrawRectangle((int)x0, (int)y, (int)w, 26, {30, 40, 52, 255});
    DrawRectangle((int)at(a.last), (int)y, (int)(x0 + w - at(a.last)), 26, Fade(BAD, 0.65f));
    DrawRectangle((int)at(a.ideal - wide), (int)y, (int)(at(std::min(a.ideal + wide, a.last)) - at(a.ideal - wide)), 26, Fade(GOOD, 0.55f));
    DrawRectangle((int)at(a.ideal - core), (int)y, (int)(at(a.ideal + core) - at(a.ideal - core)), 26, GILT);
    UiText("TOO EARLY", (int)x0, (int)y + 34, 14, DIM);
    UiTextRight("TOO LATE", (int)(x0 + w), (int)y + 34, 14, BAD);
    const float x = at(now);
    DrawRectangle((int)x - 2, (int)y - 6, 4, 38, WHITE);
    const float height = flip ? s.shipY : s.boosterY;
    if (flip) ShipIcon({x, y - 24}, 1.5f, 0.75f, HULL); else BoosterIcon({x, y - 30}, 0.0f, 0.85f, HULL);
    UiText(TextFormat("%.0f M", height * 10.0f), (int)x + (flip ? 30 : 16), (int)y - 32, 16, WHITE);
}

void Arms(const Arcade &a, const Simulation &s, int sw, int sh)
{
    const Box b = Panel(sw, sh, 560, 206, "CLOSE THE ARMS", GOOD);
    const float off = ArcadeTiming(a, s);
    Prompt(b, Go(), "WHEN THE BRACKETS MEET", off > -0.3f && off < 0.3f);
    const float rail = b.y + 146.0f, open = ArmInner(s.armOpen) * 13.0f;
    // The hull slides down between them; it hangs by the grid fins.
    const float fins = rail - ClampF((s.boosterY - BOOSTER_CATCH_Y) * 5.0f, -8.0f, 78.0f);
    BeginScissorMode(b.x + 4, b.y + 46, b.w - 8, b.h - 50);
    DrawRectangle(b.cx - 14, (int)fins - 6, 28, 160, HULL);
    DrawRectangle(b.cx - 30, (int)fins - 4, 60, 8, {150, 160, 172, 255});
    EndScissorMode();
    DrawRectangle(b.x + 60, (int)rail + 4, (int)(b.cx - open - b.x - 60), 14, {112, 124, 138, 255});
    DrawRectangle((int)(b.cx + open), (int)rail + 4, (int)(b.x + b.w - 60 - b.cx - open), 14, {112, 124, 138, 255});
    const float d = 38.0f + std::max(-off, 0.0f) * 95.0f - std::min(std::max(off, 0.0f), 0.3f) * 60.0f, y = b.y + 96.0f;
    const Color c = fabsf(off) < 0.09f * Forgiving(a) ? GILT : (off > 0.0f ? BAD : ACCENT);
    if (d < 240.0f)
        for (int k = -1; k <= 1; k += 2)
        {
            const float x = b.cx + k * d;
            DrawRectangle((int)x - 2, (int)y - 30, 5, 60, c);
            DrawRectangle((int)(k > 0 ? x - 12 : x), (int)y - 30, 12, 5, c);
            DrawRectangle((int)(k > 0 ? x - 12 : x), (int)y + 25, 12, 5, c);
        }
    for (int k = -1; k <= 1; k += 2) DrawRectangle(b.cx + k * 38 - 1, (int)y - 36, 3, 72, Fade(WHITE, 0.35f));
}

void Entry(const Arcade &a, const Simulation &s, int sw, int sh)
{
    const Box b = Panel(sw, sh, 740, 206, "RE-ENTRY: STAY IN THE CORRIDOR", SOSO);
    if (pad::Used()) UiTextRight(pad::Name(pad::LS_Y), b.x + b.w - 16, b.y + 8, 30, WHITE);
    else { ArrowSign({b.x + b.w - 70.0f, b.y + 25.0f}, 1, 0.8f, WHITE); ArrowSign({b.x + b.w - 36.0f, b.y + 25.0f}, 3, 0.8f, WHITE); }
    const int x0 = b.x + 14, w = b.w - 28, y0 = b.y + 48, h = 142;
    const float here = 0.20f, span = 4.2f;
    auto yOf = [&](float v) { return y0 + h * (1.0f - ClampF(v, 0.0f, 1.0f)); };
    for (int i = 0; i < w; i += 4)
    {
        const float t = std::max(a.t + ((float)i / w - here) * span, 0.0f), c = ArcadeCorridor(a, t), hw = ArcadeCorridorHalf(a, t);
        const float top = yOf(c + hw), low = yOf(c - hw);
        DrawRectangleGradientV(x0 + i, y0, 4, (int)top - y0, {255, 104, 40, 235}, {150, 44, 22, 215});
        DrawRectangle(x0 + i, (int)top, 4, (int)(low - top), {16, 24, 34, 200});
        DrawRectangleGradientV(x0 + i, (int)low, 4, y0 + h - (int)low, {32, 72, 132, 215}, {60, 128, 214, 235});
        DrawRectangle(x0 + i, (int)top - 1, 4, 2, {255, 196, 130, 255});
        DrawRectangle(x0 + i, (int)low - 1, 4, 2, {150, 200, 255, 255});
    }
    UiText("TOO HOT", x0 + 8, y0 + 5, 14, Fade(WHITE, 0.85f));
    UiText("TOO MANY G", x0 + 8, y0 + h - 20, 14, Fade(WHITE, 0.85f));
    const bool in = fabsf(a.mark - ArcadeCorridor(a, a.t)) < ArcadeCorridorHalf(a, a.t);
    const Vector2 at = {x0 + here * w, yOf(a.mark)};
    if (!in) DrawCircleV(at, 20.0f + 3.0f * sinf(a.t * 30.0f), Fade(BAD, 0.45f));
    ShipIcon(at, 1.57f - ClampF(a.markV * 0.7f, -0.5f, 0.5f), 0.85f, in ? WHITE : Color{255, 190, 170, 255});
    if (a.level != ARCADE_EASY)
    {
        const float hurt = ClampF(a.out / ArcadeShield(a), 0.0f, 1.0f);
        UiTextRight("HEAT SHIELD", b.x + b.w - 200, b.y + 17, 14, DIM);
        DrawRectangle(b.x + b.w - 190, b.y + 20, 90, 9, {60, 34, 32, 255});
        DrawRectangle(b.x + b.w - 190, b.y + 20, (int)(90 * (1.0f - hurt)), 9, hurt < 0.5f ? GOOD : (hurt < 0.8f ? SOSO : BAD));
    }
    (void)s;
}

void Relight(const Arcade &a, const Simulation &s, int sw, int sh)
{
    const Box b = Panel(sw, sh, 620, 206, a.step ? "STOP THE SWING: NOW" : "RELIGHT IN THE SWING", a.step ? GILT : Color{225, 165, 255, 255});
    const float off = ArcadeTiming(a, s);
    const bool near = off > -0.3f && off < 0.3f;
    Prompt(b, Go(), a.step ? "WHEN IT IS UPRIGHT" : (a.heldFrom > 0.5f ? "LET GO" : "PRESS"), near);
    if (a.part[0] >= 0.0f) { UiText("ENGINES", b.x + 18, b.y + 60, 15, DIM); UiText(ScoreWord(a.part[0]), b.x + 18, b.y + 80, 18, ScoreColor(a.part[0])); }
    const Vector2 c = {(float)b.cx - 40.0f, b.y + 186.0f};
    const float R = 112.0f;
    auto deg = [](float pitch) { return -90.0f + pitch * RAD2DEG; };            // 0 = straight up
    const float goal = a.step ? 0.0f : FLIP_LIGHT - 0.06f, wide = 0.30f + 0.10f * Forgiving(a), core = 0.07f + 0.04f * Forgiving(a);
    DrawRing(c, R - 10, R, deg(-0.60f), deg(1.60f), 50, {40, 50, 62, 255});
    DrawRing(c, R - 10, R, deg(goal - wide), deg(goal + wide), 24, Fade(GOOD, 0.55f));
    DrawRing(c, R - 14, R + 4, deg(goal - core), deg(goal + core), 12, GILT);
    const float n = deg(ClampF(s.shipPitch, -0.60f, 1.60f)) * DEG2RAD;
    ShipIcon({c.x + 52 * cosf(n), c.y + 52 * sinf(n)}, s.shipPitch, 1.5f, near ? WHITE : HULL);
    DrawLineEx({c.x + (R - 18) * cosf(n), c.y + (R - 18) * sinf(n)}, {c.x + (R + 8) * cosf(n), c.y + (R + 8) * sinf(n)}, 4.0f, WHITE);
}

void Approach(const Arcade &a, const Simulation &s, int sw, int sh)
{
    const bool grab = a.game == G_CATCH;
    const Box b = Panel(sw, sh, 700, 192, grab ? "CATCH IT" : "CENTRE RUZSHIP OVER THE ARMS", GOOD);
    const float off = ArcadeTiming(a, s), px = 62.0f, y = b.y + 112.0f;
    if (grab) Prompt(b, Go(), "WHEN THE RINGS MEET", off > -0.35f && off < 0.35f);
    else if (pad::Used()) UiTextRight(pad::Name(pad::LS_X), b.x + b.w - 16, b.y + 11, 26, WHITE);
    else { KeyCap("<", b.x + b.w - 94, b.y + 9, true); KeyCap(">", b.x + b.w - 52, b.y + 9, true); }
    // Seen from above: the two arms, and the ship drifting between them.
    DrawRectangle(b.x + 20, (int)y - 1, b.w - 40, 2, {40, 50, 62, 255});
    DrawRectangle(b.cx - (int)(1.05f * px), (int)y - 46, (int)(2.1f * px), 92, Fade(GOOD, 0.22f));
    for (int k = -1; k <= 1; k += 2) DrawRectangle(b.cx + (int)(k * 1.40f * px) - 4, (int)y - 52, 8, 104, {112, 124, 138, 255});
    const float x = ClampF((float)b.cx + ShipSide(s) * s.shipX * px, b.x + 34.0f, b.x + b.w - 34.0f);
    const bool in = fabsf(s.shipX) < 1.05f;
    DrawCircleV({x, y}, 25.0f, in ? HULL : Color{240, 170, 150, 255});
    DrawCircleV({x, y}, 18.0f, {150, 160, 172, 255});
    DrawRectangle((int)x - 1, (int)y - 34, 3, 12, in ? GOOD : BAD);
    if (grab)
    {
        const float r = std::max(27.0f + std::max(-off, 0.0f) * 62.0f, 8.0f);
        if (r < 130.0f) DrawRing({x, y}, r - 2.5f, r + 2.5f, 0, 360, 48, fabsf(off) < 0.09f * Forgiving(a) ? GILT : (off > 0.0f ? BAD : ACCENT));
    }
    // Wind.
    const float g = s.gust;
    if (fabsf(g) > 0.15f)
    {
        const int n = std::min(1 + (int)(fabsf(g) / 0.8f), 4), dir = g > 0.0f ? 1 : -1;
        for (int i = 0; i < n; ++i)
        {
            const float gx = b.cx - dir * (300.0f - i * 20.0f), gy = b.y + 66.0f;
            Turned({-7, -8}, {-7, 8}, {8, 0}, {gx, gy}, (float)dir, 0.0f, Fade(ACCENT, 0.9f - 0.15f * i));
        }
        UiTextCentered("GUST", b.cx - dir * 250, b.y + 80, 13, DIM);
    }
}
} // namespace

// Between the games: one arrow at a time, left and right of the rocket in turn.
static void QuickCall(const Arcade &a, int sw, int sh)
{
    const int n = a.quickCount;
    auto place = [&](int k) { return Vector2{sw * 0.5f + (k % 2 ? 1.0f : -1.0f) * (190.0f + 70.0f * Hash01(a.seed + k * 5u)), sh * (0.34f + 0.12f * Hash01(a.seed + k * 5u + 1u))}; };
    if (a.quick)
    {
        const Vector2 c = place(n);
        const float left = ClampF(1.0f - a.quickT / a.quickLimit, 0.0f, 1.0f), in = Smooth01(a.quickT / 0.09f), k = 1.5f - 0.5f * in;
        const Color col = a.quickRed ? BAD : (left > 0.35f ? ACCENT : SOSO);
        DrawCircleV(c, 45.0f * k, Fade(INK, 0.72f * in));
        DrawRing(c, 41.0f * k, 46.0f * k, -90.0f, -90.0f + 360.0f * left, 48, col);
        DrawRing(c, 46.0f + 64.0f * left, 48.5f + 64.0f * left, 0, 360, 48, Fade(col, 0.55f * in));
        ArrowSign(c, a.quick, 1.75f * k, a.quickRed ? BAD : WHITE);
        const char *name = a.quickRed ? "OPPOSITE!" : ArcadeQuickName(a);
        const int w = UiMeasure(name, 16) + 18;
        DrawRectangle((int)c.x - w / 2, (int)c.y + 56, w, 24, Fade(INK, 0.66f * in));
        UiTextCentered(name, (int)c.x, (int)c.y + 60, 16, a.quickRed ? BAD : WHITE);
    }
    else if (a.quickDoneT < 0.55f && a.quickWas)
    {
        const Vector2 c = place(n);
        const float t = a.quickDoneT / 0.55f, out = 1.0f - Smooth01((t - 0.35f) / 0.65f), grow = 1.0f - powf(1.0f - t, 3.0f);
        const Color col = a.quickGood ? GOOD : BAD;
        const float sx = a.quickGood ? 0.0f : 7.0f * sinf(a.quickDoneT * 60.0f) * (1.0f - t);
        if (a.quickGood)
            for (int i = 0; i < 10; ++i)
            {
                const float ang = 6.2832f * (i + Hash01(a.seed + n * 31u + i)) / 10.0f, r0 = 40.0f + 34.0f * grow, r1 = r0 + 20.0f * (1.0f - t);
                DrawLineEx({c.x + r0 * cosf(ang), c.y + r0 * sinf(ang)}, {c.x + r1 * cosf(ang), c.y + r1 * sinf(ang)}, 3.5f, Fade(col, out));
            }
        DrawRing(c, 40.0f + 30.0f * grow, 45.0f + 30.0f * grow, 0, 360, 48, Fade(col, 0.8f * out));
        ArrowSign({c.x + sx, c.y}, a.quickWas, 1.75f + (a.quickGood ? 0.35f * grow : 0.0f), Fade(col, out));
        const char *line = a.quickGood ? TextFormat("+%d", a.quickGain) : "MISSED";
        UiTextCentered(line, (int)c.x, (int)(c.y + 56 - 14.0f * grow), 22, Fade(col, out));
    }
    if (a.quickRun >= 4 && a.verdictT > 1.9f && (a.quick || a.quickDoneT < 0.9f)) UiTextCentered(TextFormat("%d IN A ROW", a.quickRun), sw / 2, (int)(sh * 0.15f), 20, GILT);
}

void DrawArcade(const Arcade &a, const Simulation &s, int sw, int sh)
{
    if (!a.on) return;
    const int cx = sw / 2;
    g_hitT = a.hitT; g_hitScore = a.hitScore; g_since = a.game >= 0 && a.step == 0 ? a.t : 99.0f;

    // The edges of the picture glow with the heat, and flash red when something goes wrong.
    if (a.only < 0 && !a.finished)
    {
        const float fire = ClampF((a.heat - 0.35f) / 0.65f, 0.0f, 1.0f) * (0.80f + 0.20f * sinf(a.verdictT * 9.0f)), wrong = a.hitScore < 20.0f ? 1.0f - Smooth01(a.hitT / 0.45f) : 0.0f;
        const int w = (int)(sw * 0.085f);
        if (fire > 0.02f || wrong > 0.02f)
        {
            const Color c = Fade(wrong > 0.02f ? BAD : Color{255, 132, 40, 255}, std::max(0.30f * fire, 0.55f * wrong)), none = Fade(c, 0.0f);
            DrawRectangleGradientH(0, 0, w, sh, c, none);
            DrawRectangleGradientH(sw - w, 0, w, sh, none, c);
        }
    }

    // How it has gone so far.
    if (a.only < 0)
    {
        const int w = 34, x0 = cx - GAMES * w / 2;
        DrawRectangle(x0 - 10, 6, GAMES * w + 20, 58, Fade(INK, 0.55f));
        // Heat: how fast it all goes. The points go up with the combo.
        const Color hot = a.heat < 0.5f ? LerpColor(ACCENT, GILT, a.heat * 2.0f) : LerpColor(GILT, Color{255, 92, 48, 255}, a.heat * 2.0f - 1.0f);
        DrawRectangle(x0 + 2, 53, GAMES * w - 4, 5, {40, 50, 62, 255});
        DrawRectangle(x0 + 2, 53, (int)((GAMES * w - 4) * a.heat), 5, hot);
        if (a.heat > 0.85f) UiTextCentered("ON FIRE", cx, 70, 20, Fade(hot, 0.7f + 0.3f * sinf(a.verdictT * 11.0f)));
        for (int k = 0; k < GAMES; ++k)
        {
            const bool on = a.game == k;
            const Color c = on ? Fade(WHITE, 0.65f + 0.35f * sinf(a.t * 8.0f)) : (a.score[k] == -2.0f ? Fade(FAINT, 0.35f) : (a.score[k] < 0.0f ? Fade(DIM, 0.40f) : ScoreColor(a.score[k])));
            DrawRectangle(x0 + k * w + 2, 14, w - 4, on ? 8 : 6, c);
        }
        UiTextRight(TextFormat("%d POINTS", a.points), cx - 14, 28, 18, WHITE);
        const float mult = ArcadeMultiplier(a);
        UiText(mult > 1.0f ? TextFormat(mult == 1.5f ? "COMBO %d   x1.5" : "COMBO %d   x%.0f", a.combo, mult) : (a.combo > 1 ? TextFormat("COMBO %d", a.combo) : TextFormat("%s", ArcadeLevelName(a.level))), cx + 14, 28, 18, a.combo > 1 ? GILT : DIM);
    }
    else if (a.game < 0 && !a.practised)
    {
        const char *t = TextFormat("PRACTICE: %s", ArcadeName(a.only));
        const int w = UiMeasure(t, 20) + 36;
        DrawRectangle(cx - w / 2, 16, w, 36, Fade(INK, 0.55f));
        UiTextCentered(t, cx, 24, 20, ACCENT);
    }

    if (a.game < 0 && a.rate > 1.8f && a.verdictT > 1.9f && a.heat <= 0.85f)         // nothing to do: time runs ahead
        for (int i = 0; i < 3; ++i)
        {
            const float x = cx - 26.0f + i * 22.0f;
            DrawTriangle({x, 70}, {x, 90}, {x + 17, 80}, Fade(WHITE, 0.25f + 0.55f * ClampF(sinf((float)GetTime() * 7.0f - i * 1.1f), 0.0f, 1.0f)));
        }

    switch (a.game)
    {
        case G_IGNITION: Ignition(a, s, sw, sh); break;
        case G_MAXQ: MaxQ(a, sw, sh); break;
        case G_STAGING: Staging(a, s, sw, sh); break;
        case G_BOOSTBACK: Boostback(a, s, sw, sh); break;
        case G_FAULT: FaultKeys(a, sw, sh); break;
        case G_BURN: Moment(a, s, false, sw, sh); break;
        case G_ARMS: Arms(a, s, sw, sh); break;
        case G_ENTRY: Entry(a, s, sw, sh); break;
        case G_FLIP: Moment(a, s, true, sw, sh); break;
        case G_LIGHT: Relight(a, s, sw, sh); break;
        case G_GUIDE: case G_CATCH: Approach(a, s, sw, sh); break;
        default: break;
    }

    if (a.only < 0) QuickCall(a, sw, sh);

    // The verdict jumps in and fades, faster the harder it is. A good one bursts.
    const float stay = a.level == ARCADE_HARD ? 0.7f : (a.level == ARCADE_NORMAL ? 1.0f : 1.4f);
    if (a.verdictT < stay + 0.5f)
    {
        const float in = Smooth01(a.verdictT / 0.12f), out = 1.0f - Smooth01((a.verdictT - stay) / 0.5f);
        if (a.verdictScore >= 75.0f && a.verdictT < 0.7f)
        {
            const float t = a.verdictT / 0.7f, go = 1.0f - powf(1.0f - t, 3.0f), fade = 1.0f - Smooth01(t);
            const Vector2 c = {(float)cx, sh * 0.15f + 28.0f};
            const Color col = ScoreColor(a.verdictScore);
            const int rays = a.verdictScore >= 95.0f ? 26 : 14;
            for (int i = 0; i < rays; ++i)
            {
                const unsigned h = a.seed + i * 13u + a.combo * 71u;
                const float ang = 6.2832f * (i + 0.8f * Hash01(h)) / rays, r0 = 60.0f + (120.0f + 200.0f * Hash01(h + 1u)) * go, r1 = r0 + 34.0f * fade;
                DrawLineEx({c.x + 1.7f * r0 * cosf(ang), c.y + 0.55f * r0 * sinf(ang)}, {c.x + 1.7f * r1 * cosf(ang), c.y + 0.55f * r1 * sinf(ang)}, 2.0f + 2.5f * Hash01(h + 2u), Fade(col, fade));
            }
        }
        const int size = (int)(52.0f + 26.0f * (1.0f - in)), y = (int)(sh * 0.15f) - (size - 52) / 2;
        const Color c = Fade(ScoreColor(a.verdictScore), out);
        UiTextCentered(a.verdict.c_str(), cx + 2, y + 3, size, Fade(BLACK, 0.55f * out));
        UiTextCentered(a.verdict.c_str(), cx, y, size, c);
        const char *line = a.gained > 0 && a.only < 0 ? TextFormat("%s     +%d", a.detail.c_str(), a.gained) : a.detail.c_str();
        const int w = UiMeasure(line, 18) + 32, ly = (int)(sh * 0.15f) + 62;
        DrawRectangle(cx - w / 2, ly - 5, w, 30, Fade(INK, 0.60f * out * in));
        UiTextCentered(line, cx, ly, 18, Fade(WHITE, out * in));
    }
    if (a.only >= 0 && a.practised && a.verdictT > stay + 0.5f)
    {
        const char *line = pad::Say("{<X>|R}  AGAIN      {<MENU>|ESC}  MENU");
        sh -= PadBarRoom(sh);
        const int w = UiMeasure(line, 20) + 48;
        DrawRectangle(cx - w / 2, sh - HudBar(sw, sh) - 58, w, 40, Fade(INK, 0.80f));
        UiTextCentered(line, cx, sh - HudBar(sw, sh) - 48, 20, WHITE);
    }
}

void DrawArcadeResult(const Arcade &a, const Simulation &s, int rank, float t, int sw, int sh)
{
    const float in = Smooth01(t / 0.5f);
    if (in <= 0.0f) return;
    const int w = 720, h = 452, x = (sw - w) / 2, y = std::max(20, (sh - HudBar(sw, sh) - h) / 2 + (int)(30.0f * (1.0f - in)));
    DrawRectangle(x, y, w, h, Fade(INK, 0.90f * in));
    DrawRectangle(x, y, w, 3, Fade(ACCENT, in));
    if (in < 0.5f) return;
    const bool both = s.boosterCaught && s.shipCaught;
    UiText(both ? "BOTH CAUGHT" : (s.boosterCaught ? "BIG RUZ CAUGHT" : (s.shipCaught ? "RUZSHIP CAUGHT" : "NO CATCH THIS TIME")), x + 28, y + 22, 26, both ? GILT : (s.boosterCaught || s.shipCaught ? WHITE : BAD));
    UiText(TextFormat("THE WHOLE FLIGHT, %s", ArcadeLevelName(a.level)), x + 28, y + 54, 15, DIM);

    // One line after the other, like a score board filling up.
    int shown = 0;
    for (int k = 0; k < GAMES; ++k)
    {
        const float p = a.score[k];
        const int col = k / 6, row = k % 6, lx = x + 28 + col * 232, ly = y + 90 + row * 28;
        if (t < 0.5f + 0.10f * k) continue;
        ++shown;
        UiText(ArcadeName(k), lx, ly, 16, p < 0.0f ? FAINT : DIM);
        UiTextRight(p < 0.0f ? "-" : TextFormat("%.0f", p), lx + 200, ly, 16, ScoreColor(p));
    }
    const int rx = x + w - 28;
    if (shown == GAMES)
    {
        const char *g = ArcadeGrade(a, s);
        const float pop = 1.0f + 0.5f * (1.0f - Smooth01((t - 1.7f) / 0.2f));
        const Color gc = g[0] == 'S' ? GILT : (g[0] == 'A' || g[0] == 'B' ? GOOD : (g[0] == 'C' ? SOSO : BAD));
        UiTextCentered(g, rx - 76, y + 96 - (int)(60.0f * (pop - 1.0f)), (int)(118.0f * pop), gc);
        UiTextCentered("GRADE", rx - 76, y + 222, 15, DIM);
    }
    DrawRectangle(x + 28, y + 268, w - 56, 1, FAINT);
    UiText(TextFormat("%d POINTS", ArcadeTotal(a)), x + 28, y + 282, 34, WHITE);
    UiText(TextFormat("GAMES %d   BONUS %d   COMBO %d   CALLS %d/%d", a.points, a.bonus, a.bestCombo, a.quickHits, a.quickCount), x + 28, y + 326, 15, DIM);
    if (rank == 1) UiText("NEW HIGH SCORE", x + 28, y + 354, 18, GILT);
    DrawScoreList(CHALLENGE_GAMES, x + w - 268, y + 278, 240, rank);
    UiText(pad::Say("{<X>|R}  FLY AGAIN      {<MENU>|ESC}  MENU"), x + 28, y + h - 36, 17, WHITE);
}
