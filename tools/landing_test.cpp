// Headless test of the landing plans: always at sea, and the forced tower catch, with every failure.
//   g++ -std=c++17 -O2 -Isrc tools/landing_test.cpp src/aero.cpp src/simulation.cpp src/surfaces.cpp src/stack_flight.cpp src/free_flight.cpp src/landing_help.cpp src/booster_flight.cpp src/ship_flight.cpp src/approach.cpp src/anomaly.cpp src/orbit.cpp src/moon.cpp src/mars.cpp src/util.cpp src/nozzle.cpp -o landing_test.exe -lraylib -lopengl32 -lgdi32 -lwinmm
//   ./landing_test.exe [planet 0-3] [plan 1 sea, 2 forced] [mission]
#include "config.h"
#include "util.h"
#include "simulation.h"
#include "anomaly.h"
#include <cstdio>
#include <cstdlib>

int main(int argc, char **argv)
{
    const int planet = argc > 1 ? atoi(argv[1]) : 2, plan = argc > 2 ? atoi(argv[2]) : 1, mission = argc > 3 ? atoi(argv[3]) : 0;
    const float dt = planet == 0 ? 0.016f : 0.01f;
    int stuck = 0, wrong = 0;
    for (int a = 0; a < ANOM_COUNT; ++a)
    {
        int bT = 0, mount = 0, bS = 0, bL = 0, sT = 0, sS = 0, sL = 0;
        for (float k : {0.1f, 0.35f, 0.6f, 0.95f})
        {
            Simulation s;
            s.planet = planet; s.gravity = PLANETS[planet].g; s.launched = true; s.mission = mission; s.landing = plan;
            s.anomalySeed = (unsigned)(a * 100 + k * 50);
            SetAnomaly(s, a, k);
            if (a && a < SHIP_ANOM_COUNT) SetShipAnomaly(s, a, k);
            for (int i = 0; i < (int)(3000.0f / dt) && !((s.boosterCaught || s.boosterCrashed || s.boosterSplashed) && (s.shipCaught || s.shipCrashed || s.shipSplashed)); ++i) UpdateSimulation(s, dt);
            const bool bDone = s.boosterCaught || s.boosterCrashed || s.boosterSplashed, sDone = s.shipCaught || s.shipCrashed || s.shipSplashed;
            stuck += !bDone || !sDone;
            (s.boosterCaught ? (s.boosterMissed ? mount : bT) : s.boosterSplashed ? bS : bL)++;
            (s.shipCaught ? sT : s.shipSplashed ? sS : sL)++;
            if (plan == LANDING_SEA && (s.boosterCaught || s.shipCaught || (a == 0 && (!s.boosterSplashed || !s.shipSplashed)))) ++wrong;
            if (plan == LANDING_TOWER && ((s.boosterSplashed && !s.boosterCrashed) || s.shipSplashed || (a == 0 && !(s.boosterCaught && s.shipCaught)))) ++wrong;
        }
        printf("%-11s plan %d %-27s booster: tower %d mount %d sea %d lost %d | ship: tower %d sea %d lost %d\n", PLANETS[planet].name, plan, a ? AnomalyName(a) : "HEALTHY", bT, mount, bS, bL, sT, sS, sL);
    }
    printf("%s plan %d mission %d: %d stuck, %d wrong\n", PLANETS[planet].name, plan, mission, stuck, wrong);
    return stuck || wrong;
}