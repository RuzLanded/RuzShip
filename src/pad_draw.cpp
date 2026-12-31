// Controllers on the screen (see pad_draw.h).

#include "pad_draw.h"
#include "ui.h"
#include "util.h"

namespace
{
const Color INK = {10, 14, 20, 255}, PLATE = {218, 225, 233, 255}, DARK = {44, 53, 66, 255}, RIM = {168, 181, 196, 255}, ARM = {126, 140, 158, 255}, DIM = {160, 174, 190, 255}, ACCENT = {130, 200, 255, 255};
const Color FACE[4] = {{104, 204, 96, 255}, {240, 92, 82, 255}, {84, 158, 246, 255}, {250, 202, 70, 255}};        // A B X Y
const Color SHAPE[4] = {{140, 176, 246, 255}, {246, 104, 96, 255}, {238, 146, 206, 255}, {98, 214, 172, 255}};    // cross circle square triangle

// Round ends, both edges smooth.
void Pill(Vector2 c, float w, float h, Color col)
{
    const float r = h * 0.5f, x = std::max(w * 0.5f - r, 0.0f);
    if (x > 0.2f) SoftBar(c.x - x - r, c.y, 2.0f * (x + r), h, col, col);
    else SoftDisc(c, r, col);
}
void Box(Vector2 c, float w, float h, Color col) { SoftQuad({c.x - w * 0.5f, c.y - h * 0.5f}, {c.x + w * 0.5f, c.y - h * 0.5f}, {c.x + w * 0.5f, c.y + h * 0.5f}, {c.x - w * 0.5f, c.y + h * 0.5f}, col); }

void Cross(Vector2 c, float h, const bool lit[4], float alpha)       // up down left right
{
    const Color on = Fade(WHITE, alpha), off = Fade(ARM, alpha);
    const float t = h * 0.34f, l = h * 0.33f, d = h * 0.335f, o = 2.4f;
    Box(c, t + o, h + o, Fade(INK, 0.75f * alpha));         // a dark edge, for bright pictures behind it
    Box(c, h + o, t + o, Fade(INK, 0.75f * alpha));
    Box(c, t, t, off);
    Box({c.x, c.y - d}, t, l, lit[0] ? on : off);
    Box({c.x, c.y + d}, t, l, lit[1] ? on : off);
    Box({c.x - d, c.y}, l, t, lit[2] ? on : off);
    Box({c.x + d, c.y}, l, t, lit[3] ? on : off);
}
void Tip(Vector2 c, float dx, float dy, float r, Color col) { SoftTriangle({c.x + dx * r, c.y + dy * r}, {c.x - dy * r, c.y + dx * r}, {c.x + dy * r, c.y - dx * r}, col); }
} // namespace

float SignWidth(int b, float h)
{
    if (b == pad::LB || b == pad::RB || b == pad::LT || b == pad::RT) return 1.42f * h;
    if (b == pad::LS_X) return 1.72f * h;
    if (pad::Sony() && (b == pad::BACK || b == pad::START)) return BoldWidth(b == pad::BACK ? "SHARE" : "OPTIONS", h * 0.36f) + 0.62f * h;
    return h;
}

void DrawSign(int b, Vector2 c, float h, float alpha)
{
    using namespace pad;
    const bool sony = Sony();
    const float r = h * 0.5f;
    auto letter = [&](const char *t, float cap, Color col) { BoldText(t, c.x, c.y, h * cap, Fade(col, alpha), ALIGN_CENTER); };
    if (b <= Y && !sony)
    {
        static const char *L[4] = {"A", "B", "X", "Y"};
        SoftDisc(c, r, Fade(FACE[b], alpha));
        letter(L[b], 0.54f, INK);
        return;
    }
    if (b <= Y)
    {
        const Color col = Fade(SHAPE[b], alpha);
        const float w = std::max(h * 0.10f, 1.6f), k = h * 0.21f;
        SoftDisc(c, r, Fade(DARK, alpha));
        SoftRing(c, r - 0.6f, std::max(h * 0.045f, 1.0f), Fade(RIM, 0.55f * alpha));
        if (b == A) { SoftLine({c.x - k, c.y - k}, {c.x + k, c.y + k}, w, col); SoftLine({c.x - k, c.y + k}, {c.x + k, c.y - k}, w, col); }
        else if (b == B) SoftRing(c, h * 0.25f, w, col);
        else
        {
            const Vector2 q[4] = {{c.x - k, c.y - k}, {c.x + k, c.y - k}, {c.x + k, c.y + k}, {c.x - k, c.y + k}}, t[3] = {{c.x, c.y - h * 0.27f}, {c.x + h * 0.25f, c.y + h * 0.16f}, {c.x - h * 0.25f, c.y + h * 0.16f}};
            const Vector2 *p = b == X ? q : t;
            const int n = b == X ? 4 : 3;
            for (int i = 0; i < n; ++i) { SoftLine(p[i], p[(i + 1) % n], w, col); SoftDisc(p[i], w * 0.5f, col); }
        }
        return;
    }
    switch (b)
    {
        case LB: case RB: case LT: case RT:
        {
            static const char *XBOX[4] = {"LB", "RB", "LT", "RT"}, *SONY[4] = {"L1", "R1", "L2", "R2"};
            const int i = b == LB ? 0 : (b == RB ? 1 : (b == LT ? 2 : 3));
            const float w = 1.42f * h;
            const bool left = b == LB || b == LT;
            // The shoulder is flat, the trigger is taller and falls off to the outside.
            if (i < 2) Pill(c, w, h * 0.80f, Fade(PLATE, alpha));
            else
            {
                const float x0 = c.x - w * 0.46f, x1 = c.x + w * 0.46f, y0 = c.y - r, y1 = c.y + r * 0.86f, cut = w * 0.24f;
                SoftQuad({x0 + (left ? cut : 0), y0}, {x1 - (left ? 0 : cut), y0}, {x1, y1}, {x0, y1}, Fade(PLATE, alpha));
            }
            BoldText((sony ? SONY : XBOX)[i], c.x + (i < 2 ? 0.0f : (left ? 0.05f : -0.05f) * h), c.y + (i < 2 ? 0.0f : 0.03f * h), h * 0.44f, Fade(INK, alpha), ALIGN_CENTER);
            return;
        }
        case BACK: case START:
            if (sony) { Pill(c, SignWidth(b, h), h * 0.72f, Fade(PLATE, alpha)); letter(b == BACK ? "SHARE" : "OPTIONS", 0.36f, INK); return; }
            SoftDisc(c, r, Fade(PLATE, alpha));
            if (b == START) for (int i = -1; i <= 1; ++i) SoftLine({c.x - h * 0.24f, c.y + i * h * 0.17f}, {c.x + h * 0.24f, c.y + i * h * 0.17f}, std::max(h * 0.085f, 1.3f), Fade(INK, alpha));
            else
            {
                const float s = h * 0.15f, w = std::max(h * 0.075f, 1.2f);
                for (int i = 0; i < 2; ++i)
                {
                    const Vector2 m = {c.x + (i ? 1 : -1) * h * 0.075f, c.y + (i ? 1 : -1) * h * 0.075f};
                    if (i) Box(m, 2.0f * s, 2.0f * s, Fade(PLATE, alpha));
                    const Vector2 q[4] = {{m.x - s, m.y - s}, {m.x + s, m.y - s}, {m.x + s, m.y + s}, {m.x - s, m.y + s}};
                    for (int k = 0; k < 4; ++k) SoftLine(q[k], q[(k + 1) % 4], w, Fade(INK, alpha));
                }
            }
            return;
        case L3: case R3:           // pressed in
            SoftDisc(c, r, Fade(PLATE, alpha));
            letter(b == L3 ? "L3" : "R3", 0.42f, INK);
            return;
        case LS: case RS: case LS_X: case LS_Y:
        {
            const float k = b == LS_Y ? 0.62f : 0.88f;
            SoftDisc(c, r * k, Fade(DARK, alpha));
            SoftRing(c, r * k - 0.8f, std::max(h * 0.08f, 1.3f), Fade(WHITE, alpha));
            BoldText(b == RS ? "R" : "L", c.x, c.y, h * (b == LS_Y ? 0.30f : 0.42f), Fade(WHITE, alpha), ALIGN_CENTER);
            if (b == LS_X) for (int i = -1; i <= 1; i += 2) Tip({c.x + i * h * 0.62f, c.y}, (float)i, 0.0f, h * 0.17f, Fade(WHITE, alpha));
            if (b == LS_Y) for (int i = -1; i <= 1; i += 2) Tip({c.x, c.y + i * h * 0.41f}, 0.0f, (float)i, h * 0.12f, Fade(WHITE, alpha));
            return;
        }
        default:
        {
            const bool all = b == DPAD, lit[4] = {all || b == UP || b == DPAD_Y, all || b == DOWN || b == DPAD_Y, all || b == LEFT || b == DPAD_X, all || b == RIGHT || b == DPAD_X};
            Cross(c, h * 1.08f, lit, alpha);
        }
    }
}

// ------------------------------------------------------------------ the bar

namespace
{
bool g_bar = false;
float BarText(int sh) { return ClampF(sh / 60.0f, 14.0f, 26.0f); }
}

int PadBarHeight(int sh) { return (int)(BarText(sh) * 2.15f); }
void PadBarShown(bool on) { g_bar = on; }
int PadBarRoom(int sh) { return g_bar ? PadBarHeight(sh) : 0; }

void DrawPadBar(std::vector<PadHint> hints, int sw, int bottom)
{
    const int sh = GetScreenHeight(), size = (int)BarText(sh), h = PadBarHeight(sh), gap = (int)(size * 1.55f), inner = (int)(size * 0.55f);
    auto wide = [&](const PadHint &p) { return UiMeasure(p.signs.c_str(), size) + inner + UiMeasure(p.what.c_str(), size); };
    auto all = [&]() { int w = -gap; for (const PadHint &p : hints) w += wide(p) + gap; return w; };
    while (hints.size() > 1 && all() > sw - 36)
        hints.erase(std::min_element(hints.begin(), hints.end(), [](const PadHint &a, const PadHint &b) { return a.weight < b.weight; }));
    const int y = bottom - h, ty = y + (h - size) / 2;
    const bool alone = bottom >= sh;           // no readouts under it: in the cockpit it lies on the console
    DrawRectangleGradientV(0, y, sw, h, Fade(BLACK, alone ? 0.72f : 0.34f), Fade(BLACK, alone ? 0.86f : 0.56f));
    int x = (sw - all()) / 2;
    for (const PadHint &p : hints)
    {
        const int w = wide(p);
        if (p.hot)
        {
            const float beat = 0.5f + 0.5f * sinf((float)GetTime() * 5.0f);
            Pill({x + w * 0.5f, y + h * 0.5f}, w + size * 1.1f, h - 5.0f, Fade(WHITE, 0.14f + 0.16f * beat));
        }
        UiText(p.signs.c_str(), x, ty, size, WHITE);
        UiText(p.what.c_str(), x + UiMeasure(p.signs.c_str(), size) + inner, ty, size, p.hot ? WHITE : Color{206, 216, 227, 255});
        x += w + gap;
    }
}

// ------------------------------------------------------------------ the whole controller

namespace
{
using namespace pad;
struct Tab { const char *name; const char *what[BUTTONS + 2]; };       // the last two: the sticks
//           A  B  X  Y  LB  RB  BACK  START  L3  R3  UP  DOWN  LEFT  RIGHT  LT  RT  LS  RS
const Tab TABS[PAD_TABS] = {
    {"FLIGHT", {"LAUNCH, STAGE, NEXT STEP, SKIP AHEAD", nullptr, "LOOK AT THE OTHER ROCKET / FLY AGAIN", "NEXT CAMERA", "SLOWER TIME", "FASTER TIME", "QUICK MENU: EVERYTHING ELSE", "MAIN MENU",
                nullptr, "CAMERA BACK TO NORMAL", "FREE CAMERA", "AIR AND FORCES", "CAMERA BEFORE", "BIG MAP", "FURTHER AWAY", "CLOSER", nullptr, "LOOK AROUND"}},
    {"FLYING BY HAND", {"STAGE, THEN LANDING HELP", "STABILITY / FLIP", "AUTOPILOT ON, OFF / TRY AGAIN", "NEXT CAMERA", "SLOWER TIME", "FASTER TIME", "QUICK MENU: EVERYTHING ELSE", "MAIN MENU",
                        "LANDING COMPUTER (FREE FLIGHT)", "CAMERA BACK TO NORMAL", "FREE CAMERA", "AIR AND FORCES", "CAMERA BEFORE", "BIG MAP", "LESS THRUST", "MORE THRUST", "TILT AND STEER", "LOOK AROUND"}},
    {"MINIGAMES", {"PRESS AT THE RIGHT MOMENT", nullptr, "AGAIN, WHEN IT IS OVER", "NEXT CAMERA", nullptr, nullptr, "QUICK MENU: EVERYTHING ELSE", "MAIN MENU",
                   nullptr, "CAMERA BACK TO NORMAL", "ARROW UP", "ARROW DOWN", "ARROW LEFT", "ARROW RIGHT", nullptr, nullptr, "HOLD THE LINE / ARROWS", "LOOK AROUND"}},
    {"FREE CAMERA AND PHOTOS", {nullptr, "LEAVE", "PHOTO MODE: TIME ON, OFF", "TAKE A PICTURE", "SLOW", "FAST", "PHOTO MODE ON, OFF", nullptr,
                                "RIDE ALONG", "HIDE THE PANEL", "PANEL: LINE UP", "PANEL: LINE DOWN", "PANEL: LESS", "PANEL: MORE", "DOWN", "UP", "FLY", "LOOK AROUND"}},
};
int g_tab = 0;

struct Spot { Vector2 at; float h; };        // on the drawing, from its middle
Spot SpotOf(int b)
{
    const bool s = Sony();
    const Vector2 face = {113, -36}, cross = s ? Vector2{-113, -36} : Vector2{-60, 34}, left = s ? Vector2{-60, 34} : Vector2{-113, -36}, right = {60, 34};
    switch (b)
    {
        case A: return {{face.x, face.y + 25}, 25};
        case B: return {{face.x + 26, face.y}, 25};
        case X: return {{face.x - 26, face.y}, 25};
        case Y: return {{face.x, face.y - 25}, 25};
        case LB: return {{-122, -102}, 24};
        case RB: return {{122, -102}, 24};
        case LT: return {{-124, -134}, 30};
        case RT: return {{124, -134}, 30};
        case BACK: return {{s ? -66.0f : -27.0f, s ? -70.0f : -38.0f}, s ? 13.0f : 19.0f};
        case START: return {{s ? 66.0f : 27.0f, s ? -70.0f : -38.0f}, s ? 13.0f : 19.0f};
        case LS: case L3: return {left, 52};
        case RS: case R3: return {right, 52};
        default: return {cross, 56};
    }
}

void Drawing(Vector2 c, float k)
{
    auto at = [&](float x, float y) { return Vector2{c.x + x * k, c.y + y * k}; };
    // Outline first, then the body a little smaller on top of it.
    for (int pass = 0; pass < 2; ++pass)
    {
        const float o = pass ? 0.0f : 3.0f;
        const Color body = pass ? Color{33, 41, 52, 255} : Color{92, 108, 126, 255};
        for (int side = -1; side <= 1; side += 2)
        {
            const Vector2 top = at(side * 120.0f, -22.0f), end = at(side * 164.0f, 112.0f);
            SoftLine(top, end, 2.0f * (46.0f + o) * k, body);
            SoftDisc(top, (68.0f + o) * k, body);
            SoftDisc(end, (46.0f + o) * k, body);
        }
        SoftBar(c.x - (150.0f + o) * k, c.y - 26.0f * k, (300.0f + 2.0f * o) * k, (128.0f + 2.0f * o) * k, body, body);
        SoftBar(c.x - (104.0f + o) * k, c.y + 28.0f * k, (208.0f + 2.0f * o) * k, (100.0f + 2.0f * o) * k, body, body);
    }
    if (Sony()) DrawRectangleRounded({c.x - 48 * k, c.y - 78 * k, 96 * k, 52 * k}, 0.2f, 8, {50, 61, 76, 255});
    else { SoftDisc(at(0, -66), 12 * k, {60, 73, 90, 255}); SoftRing(at(0, -66), 12 * k, 1.5f * k, {120, 138, 158, 255}); }
}
} // namespace

void OpenPadPage(int tab) { g_tab = tab; }
void TurnPadPage()
{
    if (pad::Pressed(RB)) g_tab = (g_tab + 1) % PAD_TABS;
    if (pad::Pressed(LB)) g_tab = (g_tab + PAD_TABS - 1) % PAD_TABS;
}

void DrawPadPage(int sw, int sh)
{
    const float k = ClampF(std::min((sw - 24) / 1180.0f, (sh - 24) / 600.0f), 0.5f, 1.7f), W = 1180 * k, H = 580 * k, x = (sw - W) * 0.5f, y = (sh - H) * 0.5f;
    DrawRectangle(0, 0, sw, sh, Fade(BLACK, 0.45f));
    DrawRectangle((int)x, (int)y, (int)W, (int)H, Fade(INK, 0.95f));
    DrawRectangle((int)x, (int)y, (int)W, 3, ACCENT);
    const int big = (int)(17 * k), text = (int)(16 * k), small = (int)(15 * k);

    // Which page.
    {
        const int gap = (int)(30 * k);
        int w = -gap;
        for (const Tab &t : TABS) w += UiMeasure(t.name, big) + gap;
        const int side = (int)(56 * k), ty = (int)(y + 24 * k);
        int tx = (int)(x + (W - w) * 0.5f);
        DrawSign(LB, {tx - side * 0.75f, ty + big * 0.5f}, 25 * k);
        for (int i = 0; i < PAD_TABS; ++i)
        {
            const int tw = UiMeasure(TABS[i].name, big);
            UiText(TABS[i].name, tx, ty, big, i == g_tab ? WHITE : DIM);
            if (i == g_tab) DrawRectangle(tx, ty + (int)(26 * k), tw, 3, ACCENT);
            tx += tw + gap;
        }
        DrawSign(RB, {tx - gap + side * 0.75f, ty + big * 0.5f}, 25 * k);
    }

    const Vector2 c = {x + W * 0.5f, y + 300 * k};
    const Tab &t = TABS[g_tab];
    auto held = [](int b)
    {
        if (b == LS) return fabsf(LeftStick().x) + fabsf(LeftStick().y) > 0.2f;
        if (b == RS) return fabsf(RightStick().x) + fabsf(RightStick().y) > 0.2f;
        return pad::Down((Button)b);
    };

    // The names on both sides, each group with a line to its place on the controller.
    struct Row { int b; float y; };
    static const Row LEFT_SIDE[] = {{LT, -166}, {LB, -122}, {LS, -62}, {L3, -24}, {UP, 38}, {DOWN, 74}, {pad::LEFT, 110}, {pad::RIGHT, 146}}, RIGHT_SIDE[] = {{RT, -166}, {RB, -122}, {Y, -76}, {X, -40}, {B, -4}, {A, 32}, {RS, 92}, {R3, 130}};
    static const float LINK[2][4][3] = {{{LT, -166, -166}, {LB, -122, -122}, {LS, -62, -24}, {UP, 38, 146}}, {{RT, -166, -166}, {RB, -122, -122}, {Y, -76, 32}, {RS, 92, 130}}};       // button, first row, last row
    for (int side = 0; side < 2; ++side)
        for (const float *l : LINK[side])
        {
            const float s = side ? 1.0f : -1.0f, x0 = c.x + s * 262 * k, x1 = c.x + s * 244 * k, a = c.y + l[1] * k, b = c.y + l[2] * k, m = (a + b) * 0.5f;
            const Spot at = l[0] == Y ? Spot{{113, -36}, 80} : SpotOf((int)l[0]);
            const Color line = Fade(ACCENT, 0.42f);
            if (b > a) SoftLine({x0, a - 13 * k}, {x0, b + 13 * k}, 1.5f, line);
            SoftLine({x0, m}, {x1, m}, 1.5f, line);
            SoftLine({x1, m}, {c.x + (at.at.x + s * at.h * 0.62f) * k, c.y + at.at.y * k}, 1.5f, line);
        }

    for (int b : {LT, RT, LB, RB}) DrawSign(b, {c.x + SpotOf(b).at.x * k, c.y + SpotOf(b).at.y * k}, SpotOf(b).h * k * (b == LB || b == RB ? 1.5f : 1.35f));
    Drawing(c, k);
    for (int b : {(int)A, (int)B, (int)X, (int)Y, (int)BACK, (int)START, (int)LS, (int)RS, (int)DPAD})
    {
        const Spot s = SpotOf(b);
        const Vector2 at = {c.x + s.at.x * k, c.y + s.at.y * k};
        if (b == DPAD) for (int d : {(int)UP, (int)DOWN, (int)pad::LEFT, (int)pad::RIGHT}) if (held(d)) b = d;
        if (b < DPAD ? held(b) || (b == LS && held(L3)) || (b == RS && held(R3)) : false) SoftDisc(at, s.h * 0.72f * k, Fade(ACCENT, 0.75f));
        DrawSign(b, at, s.h * k);
    }

    for (int side = 0; side < 2; ++side)
        for (int i = 0; i < 8; ++i)
        {
            const Row &r = side ? RIGHT_SIDE[i] : LEFT_SIDE[i];
            const char *what = &t == &TABS[1] && pad::DirectLever() && (r.b == LT || r.b == RT) ? (r.b == RT ? "THROTTLE: AS FAR AS YOU PRESS" : "KEEP THE THROTTLE THERE") : t.what[r.b];
            const float s = side ? 1.0f : -1.0f, cy = c.y + r.y * k, sx = c.x + s * 290 * k;
            const bool on = held(r.b);
            const int tx = (int)(c.x + s * 318 * k), ty = (int)(cy - text * 0.5f);
            const char *shown = what ? what : "-";
            if (on) Pill({c.x + s * (290 + 135) * k, cy}, 316 * k, 32 * k, Fade(ACCENT, 0.35f));
            DrawSign(r.b, {sx, cy}, 25 * k, what ? 1.0f : 0.35f);
            // Long ones get smaller instead of running out of the panel.
            int size = text;
            while (size > 9 && UiMeasure(shown, size) > (W * 0.5f - 318 * k) - 14 * k) --size;
            if (side) UiText(shown, tx, ty + (text - size) / 2, size, what ? WHITE : Fade(DIM, 0.4f));
            else UiTextRight(shown, tx, ty + (text - size) / 2, size, what ? WHITE : Fade(DIM, 0.4f));
        }

    // The two in the middle, below.
    for (int i = 0; i < 2; ++i)
    {
        const int b = i ? START : BACK;
        const char *what = t.what[b] ? t.what[b] : "-", *line = TextFormat("%s   %s", Name((Button)b), what);
        const int cy = (int)(c.y + (176 + i * 30) * k);
        if (held(b)) Pill({c.x, cy + small * 0.5f}, UiMeasure(line, small) + 24 * k, 28 * k, Fade(ACCENT, 0.35f));
        UiTextCentered(line, (int)c.x, cy, small, WHITE);
    }
    UiText(Say("PRESS A BUTTON TO FIND IT"), (int)(x + 24 * k), (int)(y + H - 32 * k), small, DIM);
    UiTextRight(Say("<B>  CLOSE"), (int)(x + W - 24 * k), (int)(y + H - 32 * k), small, WHITE);
}
