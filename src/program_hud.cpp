// What a flight of a space program shows in the air: messages, the signed contracts, and the experiments that can
// be run where it is right now (see program_ui.h).

#include "program_ui.h"
#include "arcade.h"
#include "audio.h"
#include "hud.h"
#include "pad.h"
#include "ui.h"
#include "util.h"
#include <deque>

namespace progui
{
using namespace program;
namespace
{
const Color INK = {6, 9, 14, 255}, DIM = {160, 174, 190, 255}, HILITE = {255, 200, 96, 255}, ACCENT = {130, 200, 255, 255}, GOOD = {120, 220, 150, 255};
struct Card { News n; float t = 0.0f, stay = 5.0f, y = -1.0f; };
std::deque<Card> g_cards;
float g_panel = 0.0f;           // how far the list of contracts has come in
float g_ran = 9.0f;             // seconds since something was measured
}

void ClearMessages() { g_cards.clear(); g_panel = 0.0f; g_ran = 9.0f; }
void Say(const News &n)
{
    Card c;
    c.n = n;
    c.stay = 4.0f + 0.035f * (float)n.line.size();
    g_cards.push_back(c);
    if (g_cards.size() > 4) g_cards.pop_front();
    if (n.kind == 2) g_ran = 0.0f;
    PlayChime(n.kind == 0 ? SOUND_FANFARE : n.kind == 1 ? 12 : 10);
}

static void Cards(float dt, int sw, int sh)
{
    const float k = ClampF(std::min(sw / 1280.0f, sh / 720.0f), 0.75f, 2.0f);
    auto px = [&](float v) { return (int)roundf(v * k); };
    // On the left, under what the flight itself has to say: the map is on the right.
    const int x0 = px(18), w = std::max(px(300), std::min(px(390), sw / 2 - 292 - x0));      // and the big news is in the middle, 560 wide
    float y = std::max((float)HudNotesEnd() + 12.0f * k, 84.0f * k);
    for (size_t i = 0; i < g_cards.size();)
    {
        Card &c = g_cards[i];
        c.t += dt;
        if (c.t > c.stay + 0.35f) { g_cards.erase(g_cards.begin() + (long)i); continue; }
        // As tall as its text: measured in lines of about the width of the card.
        const int size = px(15), lines = std::max(1, (int)ceilf((float)UiMeasure(c.n.line.c_str(), size) / (float)(w - px(60)) + 0.12f));
        const float tall = (float)(px(45) + lines * (int)(size * 1.32f));
        const float in = 1.0f - powf(1.0f - ClampF(c.t / 0.26f, 0.0f, 1.0f), 3.0f), out = ClampF((c.stay + 0.35f - c.t) / 0.35f, 0.0f, 1.0f), a = std::min(in, out);
        c.y = c.y < 0.0f ? y : LerpF(c.y, y, SmoothAlpha(14.0f, dt));
        const int x = x0 - (int)((1.0f - in) * 90.0f * k);
        const Color col = c.n.kind == 0 ? HILITE : c.n.kind == 1 ? GOOD : ACCENT;
        const float hit = 1.0f - Smooth01(c.t / 0.35f);         // it flashes as it lands
        DrawRectangle(x, (int)c.y, w, (int)tall, Fade(LerpColor(INK, col, 0.35f * hit), 0.84f * a));
        DrawRectangle(x, (int)c.y, px(4.0f + 5.0f * hit), (int)tall, Fade(col, a));
        const float cx = x + 25.0f * k, cy = c.y + 21.0f * k, r = (9.0f + 5.0f * hit) * k;
        if (c.n.kind == 0) for (int q = 0; q < 5; ++q) { const float b = -MY_PI * 0.5f + q * MY_PI * 0.4f; SoftTriangle({cx + r * 1.2f * cosf(b), cy + r * 1.2f * sinf(b)}, {cx + 0.5f * r * cosf(b - 0.63f), cy + 0.5f * r * sinf(b - 0.63f)}, {cx + 0.5f * r * cosf(b + 0.63f), cy + 0.5f * r * sinf(b + 0.63f)}, Fade(col, a)); }
        if (c.n.kind == 0) SoftDisc({cx, cy}, 0.52f * r, Fade(col, a));
        if (c.n.kind == 1) { SoftLine({cx - 0.7f * r, cy}, {cx - 0.1f * r, cy + 0.6f * r}, 2.6f * k, Fade(col, a)); SoftLine({cx - 0.1f * r, cy + 0.6f * r}, {cx + 0.8f * r, cy - 0.6f * r}, 2.6f * k, Fade(col, a)); }
        if (c.n.kind == 2) { SoftQuad({cx - 0.25f * r, cy - 0.3f * r}, {cx + 0.25f * r, cy - 0.3f * r}, {cx + 0.8f * r, cy + 0.9f * r}, {cx - 0.8f * r, cy + 0.9f * r}, Fade(col, a)); SoftLine({cx, cy - r}, {cx, cy}, 0.5f * r, Fade(col, a)); }
        const float cap = 11.0f * k, wide = BoldWidth(c.n.head.c_str(), cap), most = w - 58.0f * k;
        BoldText(c.n.head.c_str(), x + 44.0f * k, cy, wide > most ? cap * most / wide : cap, Fade(WHITE, a));
        UiParagraph(c.n.line.c_str(), x + px(44), (int)c.y + px(35), w - px(56), size, Fade({206, 218, 230, 255}, a));
        y += tall + 8.0f * k;
        ++i;
    }
}

void DrawFlight(const Simulation &s, float dt, int sw, int sh, int bottom, bool plain)
{
    if (!program::Now().on) return;
    Cards(dt, sw, sh);
    const Flight &f = program::Now();
    g_ran += dt;
    const bool list = !plain && !Over(s);
    g_panel = LerpF(g_panel, list ? 1.0f : 0.0f, SmoothAlpha(7.0f, dt));
    if (g_panel < 0.02f) return;
    const float k = ClampF(std::min(sw / 1280.0f, sh / 720.0f), 0.75f, 2.0f), a = g_panel;
    auto px = [&](float v) { return (int)roundf(v * k); };
    const int x = px(18) - (int)((1.0f - a) * 60.0f * k), size = px(15), step = px(21);
    int y = bottom - px(12);
    // From the bottom up: the contracts, and what can be measured above them.
    const auto &active = Get().active;
    for (size_t i = std::min(active.size(), (size_t)6); i-- > 0;)
    {
        const bool done = f.told >> i & 1u;
        y -= step;
        const std::string name = ContractName(active[i]);
        const int w = UiMeasure(name.c_str(), size) + px(36);
        DrawRectangle(x - px(6), y - px(2), w, step - px(1), Fade(INK, 0.52f * a));
        const float cx = x + 7.0f * k, cy = y + 8.0f * k;
        if (done) { SoftLine({cx - 5 * k, cy}, {cx - 1 * k, cy + 4 * k}, 2.4f * k, Fade(GOOD, a)); SoftLine({cx - 1 * k, cy + 4 * k}, {cx + 6 * k, cy - 5 * k}, 2.4f * k, Fade(GOOD, a)); }
        else SoftRing({cx, cy}, 4.5f * k, 1.5f * k, Fade(DIM, a));
        UiText(name.c_str(), x + px(20), y, size, Fade(done ? GOOD : WHITE, a));
    }
    float worth = 0.0f;
    const int n = s.paused ? 0 : NewHere(s, &worth);
    if (n > 0 && !(Knows(T_LAB) && s.launched))
    {
        y -= px(38);
        const float beat = 0.5f + 0.5f * sinf((float)GetTime() * 5.0f);
        const std::string text = pad::Say("{<L3>|E}  ") + std::string(TextFormat(n == 1 ? "RUN THE EXPERIMENT" : "RUN %d EXPERIMENTS", n)) + (Free() ? "" : TextFormat("   +%.1f", worth));
        const int w = UiMeasure(text.c_str(), px(17)) + px(28);
        DrawRectangle(x - px(6), y, w, px(30), Fade(LerpColor(INK, {30, 76, 112, 255}, 0.35f + 0.4f * beat), 0.86f * a));
        DrawRectangle(x - px(6), y, px(4), px(30), Fade(ACCENT, a));
        UiText(text.c_str(), x + px(8), y + px(6), px(17), Fade(WHITE, a));
        UiText(PlaceOf(Where(s)).name, x - px(6), y - px(19), px(13), Fade(ACCENT, 0.9f * a));
    }
}

void DrawBooksHint(const Simulation &s, int sw, int y)
{
    const std::string text = pad::Say(Over(s) ? "FLIGHT OVER     {<A>|ENTER}  SEE WHAT IT BROUGHT" : "");
    if (text.empty()) return;
    const int w = UiMeasure(text.c_str(), 22);
    DrawRectangle(sw / 2 - w / 2 - 24, y, w + 48, 46, Fade(INK, 0.80f));
    DrawRectangle(sw / 2 - w / 2 - 24, y, w + 48, 3, Fade(HILITE, 0.6f + 0.4f * sinf((float)GetTime() * 4.0f)));
    UiTextCentered(text.c_str(), sw / 2, y + 13, 22, WHITE);
}
}
