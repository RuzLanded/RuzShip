// Flies the whole mission to the Moon and back without a window.
// g++ -std=c++17 -O2 -Isrc tools/moon_test.cpp src/aero.cpp src/simulation.cpp src/surfaces.cpp src/stack_flight.cpp src/free_flight.cpp src/landing_help.cpp src/booster_flight.cpp
//     src/ship_flight.cpp src/approach.cpp src/anomaly.cpp src/orbit.cpp src/moon.cpp src/mars.cpp src/util.cpp src/nozzle.cpp -o moon_test -lraylib -lopengl32 -lgdi32 -lwinmm
// moon_test [flights] [failure mode] [v = tell the whole story, m = by hand, q = neither] [seconds on the Moon] [leave this many turns round the Moon late]

#include "simulation.h"
#include "orbit.h"
#include "moon.h"
#include "anomaly.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <chrono>

int main(int argc, char **argv)
{
    const int flights = argc > 1 ? atoi(argv[1]) : 1, mode = argc > 2 ? atoi(argv[2]) : 0;
    const bool tell = argc > 3 && strchr(argv[3], 'v');
    const bool byHand = argc > 3 && strchr(argv[3], 'm');
    const double stay = argc > 4 ? atof(argv[4]) : 0.0;
    const int turns = argc > 5 ? atoi(argv[5]) : 0;
    int landed = 0, home = 0, caught = 0, wet = 0, lost = 0, late = 0, jumps = 0;
    for (int n = 0; n < flights; ++n)
    {
        Simulation s;
        s.mission = MISSION_MOON;
        ResetSimulation(s);
        s.anomalyMode = mode;
        PlanAnomaly(s, 1000u + n * 77u);
        s.counting = true; s.countdown = 1.0f;
        OrbitPhase was = ORB_NONE;
        bool wasLuna = false, wasTrim = false;
        float hot = 0, load = 0, slowest = 0, lowest = 1e9f;
        double tPhase = 0, worst = 0, first = 0;
        bool shifted = false;
        long steps = 0;
        for (; steps < 4000000; ++steps)
        {
            const auto a = std::chrono::steady_clock::now();
            const double y0 = EarthDistance(s), c0 = s.clock;
            const bool l0 = s.luna;
            UpdateSimulation(s, 0.01f);
            if (s.orbit == ORB_SURFACE && stay > 0.0)
            {
                s.autoEntry = s.orbitT > stay;
                if (s.orbitT > 90.0f && s.orbitT < stay) { s.clock += 60.0; s.missionTime = (float)s.clock; s.orbitT += 60.0f; }
            }
            if (byHand)         // a player who gives every order and lands it with the arrow keys
            {
                s.autoEntry = s.orbit == ORB_NONE || s.orbit == ORB_RENDEZVOUS || s.orbit == ORB_DOCKED || s.orbit == ORB_ENTRY;
                if (s.orbit > ORB_FREE && ToNextEvent(s) < 0.02 && s.eventAt > 0.0 && steps % 7 == 0) OrbitAction(s);
                if (s.orbit == ORB_SURFACE && s.orbitT > 60.0f) OrbitAction(s);
                s.thrustKey = s.shipSteer = 0.0f;
                if (s.orbit == ORB_TOUCHDOWN)
                {
                    const float h = s.shipY - GROUND_Y - LEG_HEIGHT, v = s.shipVelocity, goal = -0.5f - 0.09f * h;
                    s.thrustKey = v < goal - 0.25f ? 1.0f : (v > goal + 0.4f ? -1.0f : 0.0f);
                }
            }
            if (CanRush(s)) Rush(s, 50.0 + 0.02 * ToNextEvent(s));
            if (s.orbit == ORB_HOME_WAIT && s.eventAt > 0.0 && !shifted)
            {
                shifted = true;
                first = s.landingMiss;
                s.eventAt += turns * 829.6;
                if (tell || turns) printf("              window home in %.2f h, predicted miss %.0f\n", (s.eventAt - s.clock) / 3600.0, s.landingMiss);
            }
            const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - a).count();
            if (ms > slowest) slowest = (float)ms;
            if (s.orbit != ORB_NONE && y0 > 70000.0)      // nothing may jump
            {
                const double j = fabs(EarthDistance(s) - y0) / std::max(s.clock - c0, 1e-9);
                if (j > 1300.0 && s.clock - c0 > 0.005) { ++jumps; if (tell) printf("   JUMP %.0f in %.2f s (%d %d)\n", EarthDistance(s) - y0, s.clock - c0, l0, s.luna); }
                worst = std::max(worst, j);
            }
            if (s.separated && s.orbit == ORB_ENTRY) { hot = std::max(hot, s.shipHeat); load = std::max(load, s.shipG); }
            if (s.luna) lowest = std::min(lowest, (float)s.orbY);
            if (tell && (s.orbit != was || s.luna != wasLuna || s.trimming != wasTrim))
            {
                printf("%10.1f s  (%7.1f) %-20s %s  y %9.0f  s %9.0f  up %7.1f  along %7.1f  fuel %5.1f  next in %9.1f  AP %8.0f PE %8.0f\n", s.clock, s.clock - tPhase, s.orbit == ORB_NONE ? "-" : OrbitPhaseName(s), s.luna ? "MOON " : "earth",
                       s.orbY, DownrangeOf(s), s.orbVr, s.orbVt, s.shipFuel, ToNextEvent(s), s.orbitHigh, s.orbitLow);
                if (s.trimming) printf("              correction %.3f u/s\n", sqrt(s.trimX * s.trimX + s.trimY * s.trimY));
                if (s.orbit == ORB_SURFACE) printf("              touchdown at %.2f u/s, %.2f off\n", s.moonSpeed, s.orbS);
                tPhase = s.clock;
            }
            if (s.orbit == ORB_ENTRY && was == ORB_HOMEBOUND) first = PredictEntry(s);
            was = s.orbit; wasLuna = s.luna; wasTrim = s.trimming;
            if (s.shipCaught || s.shipCrashed || (s.shipSplashed && s.shipSplashT > 1.0f)) break;
        }
        landed += s.moonLanded; home += s.moonLeft && s.orbitDone;
        caught += s.shipCaught; wet += s.shipSplashed && !s.shipCrashed; lost += s.shipCrashed && !s.shipSplashed; late += !s.shipCaught && !s.shipCrashed && !s.shipSplashed;
        printf("flight %2d: %s%s, %5.1f h, touchdown %.2f u/s, %.1f%% left, at entry %6.0f, at handover %6.0f, peak %.1f g, heat %.2f, lowest over the Moon %.0f, slowest step %.1f ms   [%s / %s]\n", n, s.moonLanded ? "LANDED, " : "", s.shipCaught ? "CAUGHT" : (s.shipSplashed ? "SPLASHED" : (s.shipCrashed ? "LOST" : "NOT DONE")),
               s.clock / 3600.0, s.moonSpeed, s.shipFuel, first, s.landingMiss, load, hot, lowest, slowest, AnomalyName(s.anomaly), ShipAnomalyName(s.shipAnomaly));
    }
    printf("%d flights: %d landed on the Moon, %d came home, %d caught, %d down at sea, %d lost, %d not done, %d jumps\n", flights, landed, home, caught, wet, lost, late, jumps);
    return 0;
}
