// "+26 M  SUPER HEAVY CAUGHT"

#include "upgrades_draw.h"
#include "upgrades.h"
#include "ui.h"
#include "util.h"
#include <algorithm>
#include <vector>

namespace
{
struct Shown { Income in; float t; };
std::vector<Shown> list;
float wait = 0.0f;
const float STAYS = 5.0f;
}

void DrawIncome(float dt, int x, int y)
{
    // One after the other, so that each can be read.
    wait = std::max(wait - dt, 0.0f);
    Income next;
    if (wait <= 0.0f && list.size() < 6 && TakeIncome(next)) { list.push_back({next, 0.0f}); wait = 0.45f; }
    for (Shown &s : list) s.t += dt;
    list.erase(std::remove_if(list.begin(), list.end(), [](const Shown &s) { return s.t > STAYS; }), list.end());
    if (list.empty()) return;

    float last = 99.0f;
    for (size_t i = 0; i < list.size(); ++i)
    {
        const Shown &s = list[i];
        const float in = Smooth01(s.t / 0.25f), a = in * (1.0f - Smooth01((s.t - STAYS + 0.6f) / 0.6f));
        const int at = y + 26 * (int)i, left = x - (int)(24.0f * (1.0f - in));
        const char *sum = TextFormat("+%d M", s.in.millions);
        DrawRectangleGradientH(left - 8, at - 3, 330, 23, Fade({8, 12, 18, 255}, 0.62f * a), Fade({8, 12, 18, 255}, 0.0f));
        UiText(sum, left, at, 17, Fade({110, 224, 146, 255}, a));
        UiText(s.in.what.c_str(), left + 66, at + 1, 15, Fade(WHITE, 0.92f * a));
        last = std::min(last, s.t);
    }
    const float a = Smooth01(last / 0.25f) * (1.0f - Smooth01((last - STAYS + 0.6f) / 0.6f));
    UiText(TextFormat("RUZBASE HAS %d M", Money()), x, y + 26 * (int)list.size() + 1, 14, Fade({255, 200, 96, 255}, a));
}
