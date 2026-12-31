// A race on the screen: before the countdown and after the landing.

#include "race.h"
#include "pad.h"
#include "ui.h"
#include "util.h"

namespace
{
const Color INK = {8, 12, 18, 255}, DIM = {160, 174, 190, 255}, FAINT = {96, 110, 126, 255}, ACCENT = {130, 200, 255, 255}, HILITE = {255, 200, 96, 255}, HOLO = {96, 214, 255, 255};

const char *Verdict(int mine, int theirs, const std::string &name)
{
    return mine > theirs ? TextFormat("YOU BEAT %s", name.c_str()) : mine == theirs ? "A DEAD HEAT" : TextFormat("%s WINS THIS ONE", name.c_str());
}
} // namespace

namespace race
{
const char *Task(const DailyFlight &d) { return d.challenge == CHALLENGE_BOOSTER ? "BIG RUZ" : d.challenge == CHALLENGE_SHIP ? "RUZSHIP" : "MINIGAMES"; }

void DrawBrief(int sw, int sh, float alpha)
{
    if (!Now() || alpha <= 0.01f) return;
    (void)sw;
    const RaceFlight &r = Flying();
    const int w = 430, h = 212, x = 28, y = std::max(70, sh / 2 - h / 2 - 40), best = BestAgainst(r);
    DrawRectangle(x, y, w, h, Fade(INK, 0.80f * alpha));
    DrawRectangle(x, y, w, 3, Fade(HOLO, alpha));
    UiText(TextFormat("RACE AGAINST %s", r.name.c_str()), x + 20, y + 16, 14, Fade(HOLO, alpha));
    UiText(DailyTask(r.flight), x + 20, y + 36, 25, Fade(WHITE, alpha));
    UiText(DailyConditions(r.flight), x + 20, y + 76, 16, Fade(ACCENT, alpha));
    UiText(DailyTrouble(r.flight), x + 20, y + 100, 16, Fade(UI_WARN, alpha));
    UiParagraph(TextFormat("The same world, the same weather, the same trouble. The see-through one is %s.", r.name.c_str()), x + 20, y + 132, w - 40, 15, Fade(DIM, alpha));
    UiText(best < 0 ? TextFormat("%d POINTS TO BEAT", r.run.points) : TextFormat("%d POINTS TO BEAT     YOUR BEST %d", r.run.points, best), x + 20, y + h - 30, 14, Fade(HILITE, alpha));
}

void DrawResult(float t, int sw, int sh)
{
    const float in = Smooth01((t - 2.5f) / 0.6f);
    if (in <= 0.0f) return;
    const RaceFlight &r = Flying();
    const int mine = Points(), theirs = r.run.points, w = 480, h = 262, x = (sw - w) / 2, y = std::max(40, (sh - 138 - h) / 2);
    const Color c = mine > theirs ? HILITE : mine == theirs ? WHITE : HOLO;
    DrawRectangle(x, y, w, h, Fade(INK, 0.90f * in));
    DrawRectangle(x, y, w, 3, Fade(c, in));
    if (in < 0.6f) return;
    UiTextCentered(TextFormat("%s     %s", Task(r.flight), PLANETS[r.flight.planet].name), x + w / 2, y + 16, 14, DIM);
    UiTextCentered(mine <= 0 ? "NO CATCH THIS TIME" : Verdict(mine, theirs, r.name), x + w / 2, y + 38, 28, mine <= 0 ? UI_BAD : c);
    // Two bars that grow side by side; the longer one takes longer.
    const int most = std::max(std::max(mine, theirs), 1), bx = x + 30, bw = w - 60;
    for (int i = 0; i < 2; ++i)
    {
        const int p = i ? theirs : mine, by = y + 88 + 48 * i;
        const float share = std::min((float)p / most, 0.8f * Smooth01((t - 3.0f) / 1.4f) + 0.2f * Smooth01((t - 4.0f) / 0.8f));
        const Color bar = i ? HOLO : HILITE;
        UiText(i ? r.name.c_str() : "YOU", bx, by, 15, bar);
        UiTextRight(TextFormat("%d", (int)(share * most + 0.5f)), bx + bw, by - 3, 20, WHITE);
        DrawRectangle(bx, by + 20, bw, 9, Fade(FAINT, 0.35f));
        DrawRectangle(bx, by + 20, (int)(bw * share), 9, bar);
    }
    const int best = BestAgainst(r), apart = mine > theirs ? mine - theirs : theirs - mine;
    UiTextCentered(mine > 0 && apart ? TextFormat("%d POINTS %s     YOUR BEST %d", apart, mine > theirs ? "AHEAD" : "SHORT", best) : best > 0 ? TextFormat("YOUR BEST %d", best) : "NOT CAUGHT YET", x + w / 2, y + 190, 15, DIM);
    UiTextCentered(pad::Say("{<X>|R}  RACE AGAIN      {<MENU>|ESC}  MENU"), x + w / 2, y + h - 34, pad::Used() ? 17 : 15, DIM);
}

void DrawBand(float t, int sw, int y)
{
    const float in = Smooth01((t - 0.4f) / 0.5f);
    if (in <= 0.0f) return;
    const RaceFlight &r = Flying();
    const int w = 720, h = 34, x = (sw - w) / 2, mine = Points(), theirs = r.run.points;
    const Color c = mine > theirs ? HILITE : HOLO;
    DrawRectangle(x, y, w, h, Fade(INK, 0.90f * in));
    DrawRectangle(x, y, 4, h, Fade(c, in));
    UiText(Verdict(mine, theirs, r.name), x + 28, y + 9, 16, Fade(c, in));
    UiTextRight(TextFormat("YOU %d     %s %d", mine, r.name.c_str(), theirs), x + w - 28, y + 9, 16, Fade(WHITE, in));
}

void DrawOffer(float t, int sw, int y)
{
    const float in = Smooth01((t - 0.9f) / 0.5f);
    if (in <= 0.0f || !CanSend()) return;
    const std::string line = !Said().empty() ? Said() : pad::Say(Now() ? "{<A>|ENTER}  SEND YOUR RUN BACK" : "{<A>|ENTER}  SEND IT TO A FRIEND: BEAT THAT");
    const int size = 16, w = UiMeasure(line.c_str(), size) + 48;
    DrawRectangle((sw - w) / 2, y, w, 34, Fade(INK, 0.88f * in));
    DrawRectangle((sw - w) / 2, y + 32, w, 2, Fade(HOLO, 0.8f * in));
    UiTextCentered(line.c_str(), sw / 2, y + 8, size, Fade(Said().empty() ? WHITE : HILITE, in));
}
}