// Headless flight test. Runs the real flight code (no window) over a sweep of
// staging times and prints what the default autopilots do with each flight.
//
// Build and run from the project root (MSYS2 UCRT64):
//   g++ -std=c++17 -O2 -Isrc tools/flight_test.cpp src/aero.cpp src/simulation.cpp src/surfaces.cpp src/stack_flight.cpp src/free_flight.cpp src/landing_help.cpp src/booster_flight.cpp src/ship_flight.cpp src/approach.cpp src/anomaly.cpp src/orbit.cpp src/moon.cpp src/mars.cpp src/util.cpp src/nozzle.cpp -o flight_test.exe -lraylib -lopengl32 -lgdi32 -lwinmm
//   ./flight_test.exe [dt] [planet 0-3] [v = per-second booster trace]
#include "config.h"
#include "util.h"
#include "simulation.h"
#include <cstdio>
#include <cstdlib>

int main(int argc, char **argv)
{
    float dt = (argc > 1) ? (float)atof(argv[1]) : 0.008f;
    int planet = (argc > 2) ? atoi(argv[2]) : DEFAULT_PLANET;
    bool verbose = argc > 3;
    int bOK = 0, sOK = 0, n = 0, conflicts = 0;
    for (float sepT = 4.0f; sepT <= 60.0f; sepT += 2.0f)
    {
        Simulation s;
        s.planet = planet;
        s.gravity = PLANETS[planet].g;
        s.launched = true;
        float maxShipY = 0, tB = -1, tS = -1;
        float bTouchV = 0, lean = 0, peak = 0;
        int swings = 0, dir = 0;            // wobble over the arms: lean reversals of more than 2 degrees
        for (int i = 0; i < (int)(1500.0f / dt); ++i)
        {
            if (!s.separated && !s.hotStageActive && s.missionTime >= sepT) Separate(s);
            float pv = s.boosterVelocity;
            UpdateSimulation(s, dt);
            if (s.boosterPhase == LANDING_BURN && s.boosterY < BOOSTER_CATCH_Y + 25.0f)
            {
                const float r = s.boosterRotation;
                lean = std::max(lean, fabsf(r));
                if (dir == 0) { if (fabsf(r) > 0.035f) { dir = r > 0 ? 1 : -1; peak = r; } }
                else if ((r - peak) * dir > 0) peak = r;
                else if ((peak - r) * dir > 0.035f) { dir = -dir; peak = r; ++swings; }
            }
            if (s.separated) maxShipY = std::max(maxShipY, s.shipY);
            bool bDone = s.boosterCaught || s.boosterCrashed;
            bool sDone = s.shipCaught || s.shipCrashed;
            if (bDone && tB < 0) { tB = s.missionTime; bTouchV = pv; }
            if (sDone && tS < 0) tS = s.missionTime;
            if (verbose && s.separated && !bDone && (i % (int)(1.0f / dt) == 0))
                printf("   t=%.1f %s y=%.1f v=%.1f x=%.2f vx=%.2f thr=%.2f fuel=%.0f\n", s.missionTime,
                       PhaseName(s.boosterPhase), s.boosterY, s.boosterVelocity, s.boosterX, s.boosterVX,
                       s.boosterThrottle, s.boosterFuel);
            if (bDone && sDone) break;
        }
        n++;
        if (s.boosterCaught) bOK++;
        if (s.shipCaught) sOK++;
        if (s.shipCaught && s.boosterCaught && tS < tB + 2.0f)   // tower still busy
        {
            conflicts++;
            printf("TOWER CONFLICT: ship at %.1f, booster at %.1f\n", tS, tB);
        }
        printf("sep %4.0f | booster %-7s t=%6.1f score=%5.1f x=%+6.2f vx=%+5.2f v=%+6.2f fuel=%3.0f lean=%.2f swings=%d %s| ship %-7s t=%6.1f score=%5.1f apogee=%7.0f fuel=%3.0f x=%+5.2f\n",
               sepT,
               s.boosterCaught ? "CAUGHT" : (s.boosterCrashed ? "CRASH" : "FLYING"), tB, s.boosterScore,
               s.boosterCaught ? s.boosterCatchOffset : s.boosterX, s.boosterVX, bTouchV, s.boosterFuel, lean, swings,
               s.boosterMissed ? "MISSED " : "",
               s.shipCaught ? "CAUGHT" : (s.shipCrashed ? "CRASH" : "FLYING"), tS, s.shipScore,
               maxShipY, s.shipFuel, s.shipX);
    }
    printf("booster %d/%d  ship %d/%d  tower conflicts %d  (dt=%.4f planet=%s)\n",
           bOK, n, sOK, n, conflicts, dt, PLANETS[planet].name);
    return (bOK == n && sOK == n && conflicts == 0) ? 0 : 1;
}
