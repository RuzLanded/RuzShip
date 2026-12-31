// Checks the money, what it builds, the boosters in the hangar and the second tower. No window.
// It writes starbase.txt and fleet.txt where it runs: start it in an empty folder.
//
// Build from the project root (MSYS2 UCRT64), then run it somewhere else:
//   g++ -std=c++17 -O2 -Isrc tools/base_test.cpp src/upgrades.cpp src/fleet.cpp src/aero.cpp src/simulation.cpp src/surfaces.cpp src/stack_flight.cpp src/free_flight.cpp src/landing_help.cpp src/booster_flight.cpp src/ship_flight.cpp src/approach.cpp src/anomaly.cpp src/orbit.cpp src/moon.cpp src/mars.cpp src/util.cpp src/nozzle.cpp -o base_test.exe -lraylib -lopengl32 -lgdi32 -lwinmm
#include "anomaly.h"
#include "approach.h"
#include "config.h"
#include "fleet.h"
#include "upgrades.h"
#include <cstdio>
#include <cstring>
#include <fstream>

static int bad = 0;
static void Check(const char *what, bool ok) { printf("%-66s %s\n", what, ok ? "ok" : "WRONG"); if (!ok) ++bad; }

struct Flown { Simulation s; float tB = -1, tS = -1, jump = 0, shiftLow = 0; bool overlap = false; };
static Flown Fly(int planet, bool two, bool pay)
{
    Flown f;
    Simulation &s = f.s;
    s.planet = planet; s.gravity = PLANETS[planet].g; s.twoTowers = two; s.launched = true;
    NewFlightPay();
    ShipPlace was; bool had = false;
    for (int i = 0; i < 200000; ++i)
    {
        if (!s.separated && !s.hotStageActive && s.missionTime >= 30.5f) Separate(s);
        UpdateSimulation(s, 0.01f);
        if (pay) WatchPay(s);
        if (s.boosterCaught && f.tB < 0) f.tB = s.missionTime;
        if (s.shipCaught && f.tS < 0) f.tS = s.missionTime;
        if (s.separated)
        {
            const ShipPlace p = PlaceOf(s);
            // How much faster it seems to go over the ground because of the way over to the other pad.
            if (had) f.jump = std::max(f.jump, hypotf(p.x - was.x, p.z - was.z) - (float)hypot(s.shipVX, 0.0) * 0.01f);
            was = p; had = true;
            if (s.shipVelocity < 0 && s.shipY < 200.0f && f.shiftLow == 0.0f) f.shiftLow = s.padShift;
        }
        if (s.shipCaught && s.missionTime > f.tS + 4.0f && s.boosterCaught) break;
    }
    return f;
}

int main()
{
    remove("starbase.txt"); remove("fleet.txt");

    // ---------- money ----------
    LoadBase(true, 75);
    Check("somebody who has flown before starts with some money", Money() == 75);
    Check("too expensive: nothing is bought", !Buy(UP_TOWER) && Money() == 75 && LevelOf(UP_TOWER) == 0);
    Check("the first stand can be bought", Buy(UP_STANDS) && Money() == 75 - UpgradeOf(UP_STANDS).price[0] && LevelOf(UP_STANDS) == 1);
    LoadBase(true, 999);
    Check("it is still there after a restart, and no second welcome", Money() == 75 - UpgradeOf(UP_STANDS).price[0] && LevelOf(UP_STANDS) == 1);
    Earn(5000, "TEST");
    int total = 0;
    for (int i = 0; i < UPGRADES; ++i) while (PriceOf(i)) { total += PriceOf(i); if (!Buy(i)) break; }
    Check("everything can be built, then nothing is left to buy", AllBuilt() && !Buy(UP_TOWER));
    printf("  everything costs %d M\n", total + UpgradeOf(UP_STANDS).price[0]);
    { std::ofstream out("starbase.txt"); out << "120 9 2"; }
    LoadBase(true, 0);
    Check("a short or damaged file: levels within bounds", Money() == 120 && LevelOf(UP_TOWER) == 1 && LevelOf(UP_HANGAR) == 2 && LevelOf(UP_STANDS) == 0);
    { std::ofstream out("starbase.txt"); out << "what"; }
    LoadBase(true, 33);
    Check("no numbers in it: starts again", Money() == 33 && LevelOf(UP_TOWER) == 0);
    LoadBase(false, 50);
    Check("test pictures do not touch the file", Money() == 0);
    Income in; while (TakeIncome(in)) {}

    // ---------- risks ----------
    bool less = true;
    for (int c = 1; c <= 3; ++c) for (int n = 0; n <= 20; ++n) less = less && BoosterRisk(n, c) < BoosterRisk(n, c - 1) && BoosterRisk(n, c) > 0.05f;
    Check("a turnaround crew always lowers the risk, never to nothing", less);
    Check("so does the heat shield shop", ShipRisk(1) < ShipRisk(0) && ShipRisk(2) < ShipRisk(1) && ShipRisk(2) > 0.05f);
    Check("without them everything is as it was", BoosterRisk(0) == 0.30f && fabsf(BoosterRisk(4) - 0.54f) < 1e-5f && ShipRisk() == 0.35f);

    // ---------- hangar ----------
    FleetRoom(0);
    const int first = CurrentBooster().serial;
    BoosterReturned(CurrentBooster(), true);
    SwapBooster();
    Check("without a hangar: a new one, the old one is gone", CurrentBooster().serial == first + 1 && RestingBoosters().empty());
    SwapBooster();
    Check("and back", CurrentBooster().serial == first && CurrentBooster().flights == 1);
    FleetRoom(2);
    SwapBooster();
    Check("with one: the old one waits", CurrentBooster().serial == first + 1 && RestingBoosters().size() == 1 && RestingBoosters()[0].serial == first);
    BoosterReturned(CurrentBooster(), true);
    SwapBooster(); Check("the next is the one in the hangar", CurrentBooster().serial == first && RestingBoosters()[0].serial == first + 1);
    SwapBooster(); Check("then a new one, two wait", CurrentBooster().serial == first + 2 && RestingBoosters().size() == 2);
    BoosterReturned(CurrentBooster(), false);
    Check("lost: the one that has flown least steps in", CurrentBooster().flights == 1 && RestingBoosters().size() == 1 && CurrentBooster().serial != first + 2);
    SwapBooster(-1); Check("backwards: a new one, with a new number", CurrentBooster().serial == first + 3);
    {
        std::ifstream f("fleet.txt"); int n = 0, v; while (f >> v) ++n;
        Check("the file has the old four numbers first, then a pair for each that waits", n == 6);
    }

    // ---------- the second tower ----------
    for (int planet = 0; planet < PLANET_COUNT; ++planet)
    {
        const Flown one = Fly(planet, false, false), two = Fly(planet, true, false);
        const ShipPlace a = PlaceOf(one.s), b = PlaceOf(two.s);
        char line[128];
        snprintf(line, sizeof line, "%s: both caught, to the second as with one tower", PLANETS[planet].name);
        Check(line, one.s.shipCaught && two.s.shipCaught && two.s.boosterCaught && one.tB == two.tB && one.tS == two.tS && one.s.shipScore == two.s.shipScore);
        snprintf(line, sizeof line, "%s: Starship hangs at pad 1, Super Heavy at pad 2", PLANETS[planet].name);
        Check(line, fabsf(b.x - site::PAD1_X) < 0.6f && fabsf(b.z - site::PAD1_Z) < 0.6f && fabsf(a.x) < 0.6f && fabsf(two.s.boosterX) < 0.6f);
        snprintf(line, sizeof line, "%s: it is over there in good time (%.2f), and slides gently", PLANETS[planet].name, two.shiftLow);
        Check(line, two.shiftLow > 0.90f && two.jump < one.jump + 0.32f);
        printf("  booster %.1f s, ship %.1f s, sideways at most %.1f units/s more\n", two.tB, two.tS, 100.0f * (two.jump - one.jump));
    }

    // ---------- what a flight pays ----------
    LoadBase(true, 0);
    const int before = Money();
    Fly(2, false, true);
    const int plain = Money() - before;
    PretendLevels("13323");
    const int start = Money();
    Flown f = Fly(2, true, true);
    const int rich = Money() - start;
    for (int i = 0; i < 100; ++i) WatchPay(f.s);
    Check("paid once, however long one looks at it", Money() - start == rich);
    printf("  a flight with both caught pays %d M, with everything built %d M\n", plain, rich);
    Check("a flight pays, and more once things are built", plain > 30 && rich > plain + 15);
    while (TakeIncome(in)) printf("    +%d M  %s\n", in.millions, in.what.c_str());

    remove("starbase.txt"); remove("fleet.txt");
    printf(bad ? "\n%d WRONG\n" : "\nall good\n", bad);
    return bad != 0;
}
