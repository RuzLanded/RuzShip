// Today's flight on the screen: before the countdown and after the landing.

#include "daily.h"
#include "pad.h"
#include "ui.h"
#include "util.h"

namespace
{
const Color INK = {8, 12, 18, 255}, DIM = {160, 174, 190, 255}, FAINT = {96, 110, 126, 255}, ACCENT = {130, 200, 255, 255}, HILITE = {255, 200, 96, 255};
const char *Days(int n) { return n == 1 ? "1 DAY" : TextFormat("%d DAYS", n); }

// The last seven days, today on the right.
void Week(int x, int y, int w, float t)
{
    const int today = DailyFlying().day, step = w / 7, tall = 62;
    int most = 1;
    for (int i = 0; i < 7; ++i) most = std::max(most, DailyPoints(today - 6 + i));
    for (int i = 0; i < 7; ++i)
    {
        const int day = today - 6 + i, points = DailyPoints(day), cx = x + step * i + step / 2;
        const Color c = i == 6 ? HILITE : ACCENT;
        const int h = points > 0 ? std::max((int)(tall * points / most * Smooth01((t - 0.3f - 0.06f * i) / 0.5f)), 3) : 2;
        DrawRectangle(cx - 13, y + 18 + tall - h, 26, h, Fade(points > 0 ? c : FAINT, points >= 0 ? 0.9f : 0.35f));
        if (points >= 0) UiTextCentered(TextFormat("%d", points), cx, y + tall - h, 13, i == 6 ? HILITE : WHITE);
        UiTextCentered(DailyDate(day), cx, y + tall + 24, 12, i == 6 ? HILITE : FAINT);
    }
}
} // namespace

const char *DailyConditions(const DailyFlight &d)
{
    static const char *TIME[4] = {"DAWN", "NOON", "SUNSET", "NIGHT"}, *SKY[4] = {"CLEAR", "CLOUDY", "RAIN", "STORM"};
    return TextFormat("%s     %s     %s", PLANETS[d.planet].name, TIME[d.time], d.planet == 1 && d.weather == 1 ? "HAZY" : SKY[d.weather]);          // no clouds on Mars, only dust
}
const char *DailyNext()
{
    const int s = DailySecondsLeft();
    return s >= 3600 ? TextFormat("NEXT ONE IN %d H %d MIN", s / 3600, s / 60 % 60) : TextFormat("NEXT ONE IN %d MIN", std::max(s / 60, 1));
}

void DrawDailyBrief(int sw, int sh, float alpha)
{
    if (!DailyNow() || alpha <= 0.01f) return;
    (void)sw;
    const DailyFlight &d = DailyFlying();
    const int w = 430, h = 212, x = 28, y = std::max(70, sh / 2 - h / 2 - 40);
    DrawRectangle(x, y, w, h, Fade(INK, 0.80f * alpha));
    DrawRectangle(x, y, w, 3, Fade(HILITE, alpha));
    UiText(TextFormat("TODAY'S FLIGHT   %s", DailyDate(d.day)), x + 20, y + 16, 14, Fade(HILITE, alpha));
    UiText(DailyTask(d), x + 20, y + 36, 25, Fade(WHITE, alpha));
    UiText(DailyConditions(d), x + 20, y + 76, 16, Fade(ACCENT, alpha));
    UiText(DailyTrouble(d), x + 20, y + 100, 16, Fade(UI_WARN, alpha));
    UiParagraph(DailyCounts() ? "One try, and it counts from liftoff. Everybody flies the same one today." : "You have had your try today. This one is for practice.", x + 20, y + 132, w - 40, 15, Fade(DIM, alpha));
    UiText(TextFormat("STREAK %s     BEST %d", Days(DailyStreak()), DailyBest()), x + 20, y + h - 30, 14, Fade(DIM, alpha));
}

void DrawDailyResult(int points, float t, int sw, int sh)
{
    const float in = Smooth01((t - 2.5f) / 0.6f);
    if (in <= 0.0f) return;
    const int w = 480, h = 300, x = (sw - w) / 2, y = std::max(40, (sh - 138 - h) / 2);
    const bool real = DailyCounts(), best = real && points > 0 && points >= DailyBest();
    DrawRectangle(x, y, w, h, Fade(INK, 0.90f * in));
    DrawRectangle(x, y, w, 3, Fade(points > 0 ? HILITE : UI_BAD, in));
    if (in < 0.6f) return;
    UiTextCentered(TextFormat(real ? "TODAY'S FLIGHT   %s" : "PRACTICE   %s", DailyDate(DailyFlying().day)), x + w / 2, y + 16, 14, real ? HILITE : DIM);
    UiTextCentered(points <= 0 ? "NO CATCH THIS TIME" : TextFormat("%d POINTS", points), x + w / 2, y + 36, 30, points > 0 ? WHITE : UI_BAD);
    UiTextCentered(best ? "YOUR BEST DAY SO FAR" : (real ? "THAT WAS THE ONE THAT COUNTS" : TextFormat("YOUR TRY TODAY: %d POINTS", std::max(DailyPoints(DailyFlying().day), 0))), x + w / 2, y + 74, 15, best ? HILITE : DIM);
    Week(x + 30, y + 102, w - 60, t - 2.5f);
    UiTextCentered(TextFormat("STREAK %s     BEST %d     %s", Days(DailyStreak()), DailyBest(), DailyNext()), x + w / 2, y + 226, 14, ACCENT);
    UiTextCentered(pad::Say("{<X>|R}  PRACTISE IT      {<MENU>|ESC}  MENU"), x + w / 2, y + h - 32, pad::Used() ? 17 : 15, DIM);
}

void DrawDailyBand(int points, float t, int sw, int y)
{
    const float in = Smooth01((t - 0.4f) / 0.5f);
    if (in <= 0.0f) return;
    const int w = 720, h = 34, x = (sw - w) / 2;
    const bool real = DailyCounts(), best = real && points > 0 && points >= DailyBest();
    DrawRectangle(x, y, w, h, Fade(INK, 0.90f * in));
    DrawRectangle(x, y, 4, h, Fade(HILITE, in));
    UiText(TextFormat(real ? "TODAY'S FLIGHT   %s" : "PRACTICE   %s", DailyDate(DailyFlying().day)), x + 28, y + 9, 16, Fade(real ? HILITE : DIM, in));
    UiTextRight(TextFormat("%s     STREAK %s", best ? "YOUR BEST DAY SO FAR" : TextFormat("BEST %d", DailyBest()), Days(DailyStreak())), x + w - 28, y + 9, 16, Fade(WHITE, in));
}
