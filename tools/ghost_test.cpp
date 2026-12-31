// Is a run recorded, kept, read back and found again at the right moment? Run it in an empty folder:
// it writes to "ghosts" there. See the README for how to build it.
#include "ghost.h"
#include "orbit.h"
#include "anomaly.h"
#include "util.h"
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>

static int bad = 0;
static void Check(const char *what, bool ok) { printf("  %-62s %s\n", what, ok ? "ok" : "WRONG"); bad += !ok; }

// One landing by a bot that begins to brake sooner or later. Returns the points; worst = largest gap to the ghost of the same run.
static int Fly(int challenge, int planet, float brake, float *worst, Simulation &s, bool finish)
{
    const bool booster = challenge == CHALLENGE_BOOSTER;
    const int which = booster ? GHOST_BOOSTER : GHOST_SHIP;
    s = Simulation{};
    s.planet = planet; s.gravity = PLANETS[planet].g; s.challenge = challenge;
    ResetSimulation(s);
    PlanAnomaly(s, 77u);
    ghost::Begin(ghost::KeyOf(challenge, planet, 1, 0));
    s.launched = true;
    float next = 0.0f;
    int up = 0, side = 0;
    if (worst) *worst = 0.0f;
    for (long i = 0; i < 200000; ++i)
    {
        if (s.challengeOn && s.missionTime >= next)
        {
            next = s.missionTime + 0.1f;
            const float h = booster ? s.boosterY - BOOSTER_CATCH_Y : s.shipY - CATCH_HEIGHT, vy = booster ? s.boosterVelocity : s.shipVelocity;
            const float x = booster ? s.boosterX : s.shipX, vx = booster ? s.boosterVX : s.shipVX, a = (booster ? BOOSTER_THRUST : ShipMaxAccel(s.shipFuel)) - s.gravity;
            const float want = -std::max(0.8f, sqrtf(2.0f * brake * a * std::max(h + 0.3f * vy, 0.0f)));
            up = vy < want - 0.2f ? 1 : (vy > want + 2.0f ? -1 : 0);
            const float e = x + vx;
            side = e > 0.35f ? -1 : (e < -0.35f ? 1 : 0);
            if (!booster && (h < 85.0f || vy * vy / (2.0f * std::max(h, 1.0f)) > 0.32f * a) && s.shipPitchTarget > 0.1f) s.shipPitchTarget = 0.0f;
        }
        s.shipSteer = s.boosterSteer = 0.0f;
        if (s.challengeOn) { (booster ? s.boosterSteer : s.shipSteer) = (float)side; s.thrustKey = (float)up; }
        UpdateSimulation(s, 0.01f);
        ghost::Feed(s);
        GhostFrame g;
        float left;
        if (worst && ghost::At(s, which, g, left) && left <= 0.0f)
        {
            const GhostFrame me = ghost::Now(s, which);
            *worst = std::max(*worst, fabsf(g.y - me.y) + fabsf(g.x - me.x) + fabsf(g.z - me.z));
        }
        if (booster ? (s.boosterCaught || s.boosterCrashed) : (s.shipCaught || s.shipCrashed)) break;
    }
    const int points = (booster ? s.boosterCaught : s.shipCaught) ? (int)(10.0f * (booster ? s.boosterScore : s.shipScore) + 0.5f) : 0;
    if (finish) ghost::Finish(points);
    return points;
}

int main()
{
    ghost::Keep(true);
    for (int challenge = CHALLENGE_BOOSTER; challenge <= CHALLENGE_SHIP; ++challenge)
        for (int planet : {2, 1})
        {
            printf("%s, %s\n", challenge == CHALLENGE_BOOSTER ? "SUPER HEAVY" : "STARSHIP", PLANETS[planet].name);
            Simulation s;
            float gap = 0.0f;
            const int first = Fly(challenge, planet, 0.30f, nullptr, s, true);
            Check(TextFormat("lands (%d points)", first), first > 0);
            Check("is kept as the best one", ghost::Best() == first);
            const int again = Fly(challenge, planet, 0.30f, &gap, s, false);
            Check(TextFormat("the same flight again stays on its ghost (%.2f units)", gap), again == first && gap < 1.5f);
            const int other = Fly(challenge, planet, 0.42f, &gap, s, false);
            Check(TextFormat("another flight (%d points) leaves it (%.1f units)", other, gap), gap > 1.0f);
            Check("a worse run does not replace it", !ghost::Finish(first - 1) && ghost::Best() == first);
            Check("a better one does", ghost::Finish(first + 5) && ghost::Best() == first + 5);
            const std::string file = "ghosts/" + ghost::KeyOf(challenge, planet, 1, 0) + ".ghost";
            GhostRun r;
            Check(TextFormat("can be read (%d KB)", (int)(std::filesystem::file_size(file) / 1024)), ghost::Read(r, file) && r.points == first + 5);
        }

    printf("DAMAGED FILES\n");
    const std::string file = "ghosts/booster_world2.ghost";
    GhostRun r;
    std::filesystem::resize_file(file, std::filesystem::file_size(file) / 2);
    Check("half a file is refused", !ghost::Read(r, file) && r.points == 0);
    { std::ofstream out(file, std::ios::binary | std::ios::trunc); out << "this is not a run at all, just some text in the wrong place"; }
    Check("something else is refused", !ghost::Read(r, file));
    Check("a missing one is refused", !ghost::Read(r, "ghosts/nobody.ghost"));
    Simulation s;
    Check("and the game flies without it", Fly(CHALLENGE_BOOSTER, 2, 0.30f, nullptr, s, true) > 0);
    { std::ofstream(("ghosts/today_5.ghost")) << "old"; }
    ghost::Begin(ghost::KeyOf(CHALLENGE_BOOSTER, 2, 1, 9));
    Check("the one of another day is thrown away", !std::filesystem::exists("ghosts/today_5.ghost"));
    printf(bad ? "\n%d WRONG\n" : "\nall good\n", bad);
    return bad ? 1 : 0;
}
