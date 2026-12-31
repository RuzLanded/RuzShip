// Coming home from orbit, without a window: whenever Starship ends up at the tower, Starbase has to be there too.
// (shipRemote hides the whole base. It used to stay on after a flight by hand that was given to the landing computer.)
//
// Build and run from the project root (MSYS2 UCRT64), all in one line:
//   g++ -std=c++17 -O2 -Isrc tools/home_test.cpp src/simulation.cpp src/surfaces.cpp src/booster_flight.cpp src/ship_flight.cpp src/stack_flight.cpp src/anomaly.cpp
//       src/orbit.cpp src/free_flight.cpp src/landing_help.cpp src/moon.cpp src/mars.cpp src/util.cpp src/aero.cpp src/approach.cpp src/nozzle.cpp -o home_test.exe -lraylib
//   ./home_test.exe
#include "simulation.h"
#include "anomaly.h"
#include "free_flight.h"
#include "orbit.h"
#include "util.h"
#include <cmath>
#include <cstdio>

static int wrong = 0;

static Simulation Start(int planet, int mission)
{
    Simulation s;
    s.planet = planet; s.gravity = PLANETS[planet].g; s.mission = mission; s.anomalyMode = ANOMALIES_OFF;
    ResetSimulation(s);
    s.launched = true;
    return s;
}

// away: it is meant to come down far from the tower. early: T is pressed that long after it began to wait in orbit, with the
// ship in the player's hands. skip: T with the autopilot on, and time runs as fast as it does in the game.
static void Home(const char *what, Simulation s, bool away, float early = -1.0f, bool skip = false)
{
    float scale = 1.0f, fastest = 1.0f, waited = 0.0f;
    bool pressed = false;

    bool hidden = false;                // near the tower, and the base is not drawn
    for (int i = 0; i < 400000 && !(s.shipCaught || s.shipCrashed || (s.shipSplashed && s.shipSplashT > 1.0f)); ++i)
    {
        if (early >= 0.0f && s.orbit == ORB_WAIT) { s.autoEntry = false; if (s.orbitT > early) OrbitAction(s); }
        if (early >= 0.0f && s.orbit == ORB_ENTRY) s.autoEntry = true;
        if (skip && !s.rush && CanSkip(s)) { OrbitAction(s); pressed = true; }
        const float dt = 1.0f / 144.0f;
        scale = s.rush && CanSkip(s) ? SkipScale(s, scale, dt) : 1.0f;
        fastest = std::max(fastest, scale);
        if (pressed && (s.orbit == ORB_WAIT || s.orbit == ORB_DEORBIT || (s.orbit == ORB_ENTRY && s.shipY > EntryTop(s.planet) + 1000.0f))) waited += dt;
        const int steps = skip ? std::max(1, (int)ceilf(dt * scale / 0.01f)) : 1;
        for (int k = 0; k < steps; ++k) UpdateSimulation(s, skip ? dt * scale / steps : 0.01f);
        if (s.orbit == ORB_NONE && s.separated && s.shipRemote && fabsf(s.landingMiss) < 2000.0f) hidden = true;
    }
    if (skip) printf("  waited %.0f s, up to %.0f times as fast\n", waited, fastest);
    const bool ok = skip && (!pressed || fastest < 8.0f || waited > 60.0f) ? false : away ? s.shipRemote && s.shipSplashed : s.shipCaught && !s.shipRemote && !hidden;
    printf("  %-13s %-46s %-9s base %-7s %s\n", PLANETS[s.planet].name, what, s.shipCaught ? "caught" : s.shipSplashed ? "splashed" : "lost", s.shipRemote || hidden ? "hidden" : "there", ok ? "ok" : "WRONG");
    if (!ok) ++wrong;
}

// In a round orbit, flown by hand, this far from the tower; then L after so many seconds.
static Simulation ByHand(int planet, double from, float wait)
{
    Simulation s = Start(planet, MISSION_FREE);
    s.separated = true; s.boosterCaught = true; s.boosterY = 0.0f; s.missionTime = 100.0f;
    BeginFreeShip(s);
    const double R = PlanetRadius(planet), y = OrbitHeight(planet);
    s.orbY = y; s.shipY = (float)y; s.orbVr = 0.0; s.orbVt = sqrt(s.gravity * R * R / (R + y)); s.orbS = from;
    s.shipPitch = s.sasHold = 1.5708f; s.shipThrottle = 0.0f; s.shipFuel = 55.0f;
    for (float t = 0.0f; t < wait; t += 0.01f) UpdateSimulation(s, 0.01f);
    HandToAutopilot(s);
    return s;
}

int main()
{
    for (int planet : {2, 1, 3})
    {
        const double round = Circumference(planet);
        Home("orbit by hand, L right away", ByHand(planet, 0.0, 2.0f), false);
        Home("orbit by hand, L after a while", ByHand(planet, 0.0, 40.0f), false);
        Home("orbit by hand, L on the other side", ByHand(planet, 0.45 * round, 10.0f), false);
        Home("satellites", Start(planet, MISSION_STARLINK), false);
        Home("tanker", Start(planet, MISSION_TANKER), false);
        Home("space station", Start(planet, MISSION_STATION), false);
        Home("satellites, T far too early", Start(planet, MISSION_STARLINK), true, 1.0f);
        Home("satellites, T skips ahead", Start(planet, MISSION_STARLINK), false, -1.0f, true);
        Home("tanker, T skips ahead", Start(planet, MISSION_TANKER), false, -1.0f, true);
        Home("space station, T skips ahead", Start(planet, MISSION_STATION), false, -1.0f, true);
    }
    printf(wrong ? "%d WRONG\n" : "all good\n", wrong);
    return wrong != 0;
}
