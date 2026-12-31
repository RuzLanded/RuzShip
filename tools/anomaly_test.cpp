// Headless test of the in-flight failures: every kind, several severities and
// staging times, on one world. Prints how each flight ends.
//
// Build and run from the project root (MSYS2 UCRT64):
//   g++ -std=c++17 -O2 -Isrc tools/anomaly_test.cpp src/aero.cpp src/simulation.cpp src/surfaces.cpp src/stack_flight.cpp src/free_flight.cpp src/landing_help.cpp src/booster_flight.cpp src/ship_flight.cpp src/approach.cpp src/anomaly.cpp src/orbit.cpp src/moon.cpp src/mars.cpp src/util.cpp src/nozzle.cpp -o anomaly_test.exe -lraylib -lopengl32 -lgdi32 -lwinmm
//   ./anomaly_test.exe [planet 0-3] [first kind] [last kind] [v = every flight]
#include "config.h"
#include "util.h"
#include "simulation.h"
#include "anomaly.h"
#include <cstdio>
#include <cstdlib>

int main(int argc, char **argv)
{
    const int planet = (argc > 1) ? atoi(argv[1]) : DEFAULT_PLANET;
    const int first = (argc > 2) ? atoi(argv[2]) : 1, last = (argc > 3) ? atoi(argv[3]) : ANOM_COUNT - 1;
    const bool verbose = argc > 4;
    const float dt = (planet == 0) ? 0.016f : 0.01f;
    int bad = 0, ships = 0, flights = 0;
    for (int a = first; a <= last; ++a)
    {
        // Failures it should still be caught with are flown from many staging times.
        std::vector<float> seps = {99.0f, 14.0f, 17.0f, 20.0f, 24.0f, 27.0f, 32.0f}, sev = {0.02f, 0.3f, 0.55f, 0.8f, 0.98f};
        if (!AnomalyDiverts(a))
        {
            seps.clear();
            for (float t = 6.0f; t < 37.0f; t += 2.0f) seps.push_back(t);
            sev = {0.1f, 0.95f};
        }
        int caught = 0, soft = 0, hard = 0, burst = 0, tower = 0, dry = 0, stuck = 0;
        float worstOff = 0, worstV = 0;
        for (float sep : seps)
            for (float k : sev)
            {
                Simulation s;
                s.planet = planet;
                s.gravity = PLANETS[planet].g;
                s.launched = true;
                s.anomalySeed = (unsigned)(a * 100 + k * 50 + sep);
                SetAnomaly(s, a, k);
                float hitX = 0, hitY = 0;
                bool lost = false;
                for (int i = 0; i < (int)(1500.0f / dt); ++i)
                {
                    if (!s.separated && !s.hotStageActive && s.missionTime >= sep) Separate(s);
                    UpdateSimulation(s, dt);
                    if (s.boosterCrashed && !lost) { lost = true; hitX = s.boosterX; hitY = s.boosterY; }
                    if ((s.boosterCaught || s.boosterCrashed) && (s.shipCaught || s.shipCrashed)) break;
                }
                ++flights;
                ships += s.shipCaught;
                const char *end;
                bool wrong = false;
                if (s.boosterCaught) { ++caught; end = "caught"; wrong = s.boosterDivert; }
                else if (s.boosterSplashed)
                {
                    ++soft; end = "splashdown";
                    worstOff = std::max(worstOff, fabsf(s.boosterCatchOffset)); worstV = std::max(worstV, s.boosterCatchSpeed);
                    wrong = !s.boosterCrashed || s.splashX < Coast(0) + 20.0f;
                }
                else if (s.boosterCrashed)
                {
                    if (hitY > 20.0f) { ++burst; end = "burst in the air"; } else { ++hard; end = "hard"; dry += s.boosterFuel <= 0.0f; }
                    wrong = hitX < Coast(0) + 5.0f || s.boosterHitTower || (hitY <= 20.0f && s.boosterFuel > 0.0f);
                    if (s.boosterHitTower) ++tower;
                }
                else { ++stuck; end = "STILL FLYING"; wrong = true; }
                bad += wrong || !s.shipCaught;
                if (verbose || wrong || !s.shipCaught)
                    printf("%s %-27s sep %4.0f k %.2f | %-16s x=%7.1f y=%6.1f v=%5.2f off=%+6.1f fuel=%3.0f divert=%5.1f direct=%d t=%5.1f ship %s\n", wrong ? "!!" : "  ", AnomalyName(a), s.stagingTime, k, end,
                           lost ? hitX : s.boosterX, hitY, s.boosterCatchSpeed, s.boosterCatchOffset, s.boosterFuel, s.divertTime, s.boosterDirectReturn, s.missionTime, s.shipCaught ? "caught" : "LOST");
            }
        printf("%-8s %-27s caught %2d  splashdown %2d  hard %2d (dry %2d)  burst %2d  tower %d  stuck %d | worst offset %.1f speed %.1f\n",
               PLANETS[planet].name, AnomalyName(a), caught, soft, hard, dry, burst, tower, stuck, worstOff, worstV);
    }
    printf("%s: %d flights, %d ships caught, %d unexpected\n", PLANETS[planet].name, flights, ships, bad);
    return bad != 0;
}