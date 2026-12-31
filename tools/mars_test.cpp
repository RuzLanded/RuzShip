// Flies the whole mission to Mars without a window.
// g++ -std=c++17 -O2 -Isrc tools/mars_test.cpp src/aero.cpp src/simulation.cpp src/surfaces.cpp src/stack_flight.cpp src/free_flight.cpp src/landing_help.cpp src/booster_flight.cpp
//     src/ship_flight.cpp src/approach.cpp src/anomaly.cpp src/orbit.cpp src/moon.cpp src/mars.cpp src/util.cpp src/nozzle.cpp -o mars_test -lraylib -lopengl32 -lgdi32 -lwinmm
// mars_test [flights] [failure mode] [v = tell the whole story, r = as fast as the game does after T, m = by hand] [first seed]

#include "simulation.h"
#include "orbit.h"
#include "mars.h"
#include "anomaly.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <chrono>

int main(int argc, char **argv)
{
    const int flights = argc > 1 ? atoi(argv[1]) : 1, mode = argc > 2 ? atoi(argv[2]) : 0;
    const bool tell = argc > 3 && strchr(argv[3], 'v'), pace = argc > 3 && strchr(argv[3], 'r'), byHand = argc > 3 && strchr(argv[3], 'm');
    const unsigned seed = argc > 4 ? (unsigned)atoi(argv[4]) : 1000u;
    int landed = 0, base = 0, lost = 0, late = 0, jumps = 0;
    for (int n = 0; n < flights; ++n)
    {
        Simulation s;
        s.mission = MISSION_MARS;
        ResetSimulation(s);
        s.anomalyMode = mode;
        PlanAnomaly(s, seed + n * 77u);
        s.counting = true; s.countdown = 1.0f;
        OrbitPhase was = ORB_NONE;
        int wasRealm = 0, wasEntry = 0;
        bool wasTrim = false;
        float hot = 0, load = 0, slowest = 0, vIn = 0, handover = 0;
        double tPhase = 0, lowest = 1e18, shown = 0, entryT = 0, landT = 0, trimSum = 0;
        const char *log = "";
        for (long steps = 0; steps < 3000000; ++steps)
        {
            const auto a = std::chrono::steady_clock::now();
            const int r0 = s.realm;
            const Heavenly m0 = SeeWorld(s, WORLD_MARS);
            const double c0 = s.clock;
            if (byHand) s.autoEntry = !MarsFlight(s) ;
            if (byHand && s.orbit == ORB_MARS_WAIT && MarsNextEvent(s) < 0.02 && s.eventAt > 0.0) { if (steps % 3 == 0) OrbitAction(s); }
            UpdateSimulation(s, 0.01f);
            shown += 0.01;
            if (CanRush(s)) { if (pace) { if (!s.rush) OrbitAction(s); Rush(s, RushPace(s, 0.01f)); } else Rush(s, 50.0 + 0.02 * ToNextEvent(s)); }
            const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - a).count();
            if (ms > slowest) slowest = (float)ms;
            if (MarsFlight(s) && s.earthPhase != 0.0 && was >= ORB_MARS_WAIT)       // nothing may jump
            {
                const double j = fabs(SeeWorld(s, WORLD_MARS).away - m0.away) / std::max(s.clock - c0, 1e-9);
                if (j > 6500.0) { ++jumps; if (tell) printf("   JUMP %.0f in %.2f s (%d %d)\n", SeeWorld(s, WORLD_MARS).away - m0.away, s.clock - c0, r0, s.realm); }
            }
            if (s.realm == REALM_MARS && s.orbit != ORB_NONE) lowest = std::min(lowest, s.orbY);
            if (s.realm == REALM_MARS) { hot = std::max(hot, s.shipHeat); load = std::max(load, s.shipG); }
            if (tell && *CruiseLog(s) && CruiseLog(s) != log) { log = CruiseLog(s); printf("      day %d: %s\n", CruiseDay(s), log); }
            if (s.trimming && !wasTrim) trimSum += sqrt(s.trimX * s.trimX + s.trimY * s.trimY);
            if (s.orbit == ORB_ENTRY && was != ORB_ENTRY) { vIn = OrbitSpeed(s); entryT = shown; }
            if (s.orbit == ORB_NONE && was == ORB_ENTRY) handover = s.landingMiss;
            if (tell && s.orbit == ORB_ENTRY && (int)(shown * 100) % 400 == 0) printf("         y %7.0f  up %6.1f  along %6.1f  g %.2f  heat %.2f  lift %5.2f  miss %8.0f\n", s.orbY, s.orbVr, s.orbVt, s.shipG, s.shipHeat, s.entryLift, s.landingMiss);
            if (tell && (s.orbit != was || s.realm != wasRealm || s.trimming != wasTrim || s.shipEntry != wasEntry))
            {
                printf("%12.1f s day %3d shown %6.1f %-20s realm %d  y %12.0f  up %7.1f  along %7.1f  fuel %5.1f  next in %10.1f  PE %8.0f  Mars %.3e  x %.1f vx %.1f\n", s.clock, CruiseDay(s), shown, s.orbit == ORB_NONE ? PhaseName(s.boosterPhase) : OrbitPhaseName(s), s.realm,
                       s.orbY, s.orbVr, s.orbVt, s.shipFuel, ToNextEvent(s), s.orbitLow, SeeWorld(s, WORLD_MARS).away, s.shipX, s.shipVX);
                if (s.trimming) printf("              correction %.3f u/s\n", sqrt(s.trimX * s.trimX + s.trimY * s.trimY));
                tPhase = s.clock;
            }
            was = s.orbit; wasRealm = s.realm; wasTrim = s.trimming; wasEntry = s.shipEntry;
            if (s.shipCaught || s.shipCrashed || (s.shipSplashed && s.shipSplashT > 3.0f)) { landT = shown; break; }
        }
        landed += s.marsLanded; base += s.marsLanded && !s.shipRemote; lost += s.shipCrashed; late += !s.shipCrashed && !s.marsLanded;
        printf("flight %2d: %s, day %d, %.0f s played, in at %.0f u/s, peak %.1f g, heat %.2f, entry to ground %.0f s, handover miss %.0f, touchdown %.2f u/s at x %.2f, %.0f%% left, corrections %.2f u/s, slowest step %.1f ms   [%s / %s]\n", n, s.marsLanded ? (s.shipRemote ? "FAR OFF" : "AT THE BASE") : (s.shipCrashed ? "LOST" : "NOT DONE"),
               CruiseDay(s), shown, vIn, load, hot, landT - entryT, handover, s.moonSpeed, s.shipX, s.shipFuel, trimSum, slowest, AnomalyName(s.anomaly), ShipAnomalyName(s.shipAnomaly));
        (void)tPhase; (void)lowest;
    }
    printf("%d flights: %d landed on Mars, %d of them at the base, %d lost, %d not done, %d jumps\n", flights, landed, base, lost, late, jumps);
    return 0;
}