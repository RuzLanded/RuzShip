// The right trigger as the throttle lever (TurnLever in src/pad.cpp), and what the triggers do in the landing
// challenges (HandThrust in src/util.cpp). No window needed. Prints ALL GOOD, or what is not.

#include "../src/pad.h"
#include "../src/util.h"
#include <cstdio>

static int bad = 0;
static void Check(bool good, const char *what, float got) { if (!good) ++bad; printf("%s %-66s %.3f\n", good ? "ok  " : "BAD ", what, got); }

int main()
{
    for (const int rate : {30, 60, 144, 360})
    {
        const float dt = 1.0f / rate;
        printf("--- %d pictures a second\n", rate);
        Lever l;
        float thr = 1.0f;
        auto hold = [&](float right, float left, float seconds, bool other = false) { for (int i = 0; i < (int)(seconds * rate + 0.5f); ++i) TurnLever(l, thr, right, left, other, dt); };

        hold(0.0f, 0.0f, 2.0f);
        Check(thr == 1.0f, "nobody touches it: it stays", thr);
        hold(0.5f, 0.0f, 1.0f);
        Check(fabsf(thr - LeverPull(0.5f)) < 0.001f, "half pressed: about half", thr);
        float worst = 0.0f;
        for (float p = 0.05f; p <= 1.0f; p += 0.01f) { hold(p, 0.0f, 0.3f); worst = std::max(worst, fabsf(thr - LeverPull(p))); }
        Check(worst < 0.004f, "every hundredth of the way is met", worst);
        hold(1.0f, 0.0f, 0.5f);
        Check(thr == 1.0f, "pressed all the way: exactly full", thr);
        hold(0.97f, 0.0f, 0.5f);
        Check(thr == 1.0f, "a trigger that ends a little early: still full", thr);
        hold(0.0f, 0.0f, 0.5f);
        Check(thr == 0.0f, "let go: exactly nothing", thr);
        hold(0.04f, 0.0f, 0.5f);
        Check(thr == 0.0f, "a trigger that does not quite come back: nothing", thr);

        // Keep it there.
        hold(0.60f, 0.0f, 1.0f);
        const float kept = thr;
        hold(0.60f, 1.0f, 0.2f); hold(0.30f, 1.0f, 0.1f); hold(0.0f, 1.0f, 0.3f); hold(0.0f, 0.0f, 3.0f);
        Check(fabsf(thr - kept) < 0.001f, "left trigger, then both let go: it stays", thr);
        // Taking it again on the way up: no hole in the thrust.
        float least = 1.0f;
        for (float p = 0.0f; p < 0.8f; p += 5.0f * dt) { TurnLever(l, thr, p, 0.0f, false, dt); least = std::min(least, thr); }
        hold(0.8f, 0.0f, 0.4f);
        Check(least > kept - 0.03f && fabsf(thr - LeverPull(0.8f)) < 0.002f, "taken again in one pull: never below where it was", least);
        // Or below where it is: after a moment it listens.
        hold(0.8f, 1.0f, 0.2f); hold(0.0f, 0.0f, 0.5f); hold(0.3f, 0.0f, 0.2f);
        const float early = thr;
        hold(0.3f, 0.0f, 0.5f);
        Check(early > 0.7f && fabsf(thr - LeverPull(0.3f)) < 0.002f, "taken again lower: after a quarter of a second", thr);

        // The left one alone brings it down.
        hold(0.8f, 0.0f, 0.5f); hold(0.8f, 1.0f, 0.1f); hold(0.0f, 0.0f, 0.2f);
        const float from = thr;
        hold(0.0f, 1.0f, 0.5f);
        Check(fabsf(from - 0.45f - thr) < 0.03f, "left trigger alone: less and less", thr);

        // Keys: they win until the trigger was let go and pressed again.
        hold(0.5f, 0.0f, 1.0f); thr = 1.0f; hold(0.5f, 0.0f, dt, true); hold(0.5f, 0.0f, 1.0f);
        Check(thr == 1.0f, "full thrust with the key while the trigger is half down", thr);
        hold(0.0f, 0.0f, 0.2f); hold(0.5f, 0.0f, 0.6f);
        Check(fabsf(thr - LeverPull(0.5f)) < 0.002f, "pressed anew: the trigger has it again", thr);
    }

    printf("--- landing challenges\n");
    Check(HandThrust(1.0f, 0.4f) == 1.0f && HandThrust(-1.0f, 0.4f) == 0.0f && HandThrust(0.0f, 0.4f) == 0.4f, "keys: full, none, hold, as always", HandThrust(0.0f, 0.4f));
    float last = -1.0f; bool rises = true;
    for (float k = -1.0f; k <= 1.0f; k += 0.01f) { const float t = HandThrust(k, 0.4f); rises = rises && t >= last && t >= 0.0f && t <= 1.0f; last = t; }
    Check(rises, "more trigger is never less thrust", last);
    printf(bad ? "%d NOT GOOD\n" : "ALL GOOD\n", bad);
    return bad != 0;
}
