// Headless test of the orbital missions, Starship failures and the late deorbit.
//   g++ -std=c++17 -O2 -Isrc tools/orbit_test.cpp src/aero.cpp src/simulation.cpp src/surfaces.cpp src/stack_flight.cpp src/free_flight.cpp src/landing_help.cpp src/booster_flight.cpp src/ship_flight.cpp src/approach.cpp src/anomaly.cpp src/orbit.cpp src/moon.cpp src/mars.cpp src/util.cpp src/nozzle.cpp -o orbit_test.exe -lraylib -lopengl32 -lgdi32 -lwinmm
//   ./orbit_test.exe <planet> <mission 0-2> <ship failure 0-5> <severity> [v] [deorbit after s] [staging time]
#include "orbit.h"
#include "anomaly.h"
#include "util.h"
#include <cstdio>
#include <cstdlib>

int main(int argc, char **argv)
{
    auto arg = [&](int i, float d) { return argc > i ? (float)atof(argv[i]) : d; };
    const int planet = (int)arg(1, 2), mission = (int)arg(2, 1), fail = (int)arg(3, 0);
    const bool v = argc > 5 && argv[5][0] == 'v';
    const float early = arg(6, 0), stage = arg(7, 0), dt = 0.01f;
    Simulation s;
    s.planet = planet; s.gravity = PLANETS[planet].g; s.launched = true;
    s.mission = mission;
    if (fail) SetShipAnomaly(s, fail, arg(4, 0.5f));
    OrbitPhase last = ORB_NONE;
    float peakG = 0, peakHeat = 0, next = 0, seco = 0, reached = -1;
    if (early > 0) s.autoEntry = false;
    for (long i = 0; i < 700000 && !(s.shipCaught || s.shipCrashed); ++i)
    {
        if (stage > 0 && !s.separated && s.missionTime > stage) Separate(s);
        UpdateSimulation(s, dt);
        if (s.orbit != last)
        {
            if (v) printf("t=%7.1f %-15s y=%7.0f s=%8.0f vr=%7.1f vt=%6.1f fuel=%5.1f high=%.0f low=%.0f\n", s.missionTime, OrbitPhaseName(s), s.orbY, s.orbS, s.orbVr, s.orbVt, s.shipFuel, s.orbitHigh, s.orbitLow);
            if (s.orbit == ORB_ARRIVED) { reached = s.missionTime; seco = s.shipFuel; }
            last = s.orbit;
        }
        if (early > 0 && s.orbit == ORB_RENDEZVOUS) s.autoEntry = true;
        if (early > 0 && s.orbit == ORB_WAIT) { s.autoEntry = false; if (s.orbitT > early) OrbitAction(s); }
        if (early > 0 && s.orbit == ORB_ENTRY) s.autoEntry = true;
        if (s.shipEntry == 1) { peakG = std::max(peakG, s.shipG); peakHeat = std::max(peakHeat, s.shipHeat); }
        if (v && s.shipEntry > 0 && s.missionTime > next)
        {
            next = s.missionTime + 10.0f;
            printf("   t=%.0f y=%.0f vy=%.0f vt=%.0f x=%.1f vx=%.1f lift=%.2f miss=%.0f pitch=%.2f heat=%.2f g=%.1f\n", s.missionTime, s.shipY, s.shipVelocity, s.orbVt, s.shipX, s.shipVX, s.entryLift, s.landingMiss, s.shipPitch, s.shipHeat, s.shipG);
        }
    }
    printf("%-11s mission %d fail %d | booster %s | orbit %s t=%.0f fuel %.0f | sats %d refuel %d bumps %d | ship %s t=%.0f x=%.1f v=%.1f score=%.0f fuel=%.0f miss=%.0f peak %.1f g heat %.2f\n",
           PLANETS[planet].name, mission, fail, s.boosterCaught ? "CAUGHT" : "LOST", s.orbitReached ? "yes" : "no", reached, seco, SatellitesOut(s), s.refuelled, s.dockBumps,
           s.shipCaught ? "CAUGHT" : (s.shipSplashed ? "SPLASHED" : (s.shipCrashed ? "LOST" : "FLYING")), s.missionTime,
           s.shipCaught ? s.shipCatchOffset : s.shipX, s.shipCatchSpeed, s.shipScore, s.shipFuel, s.landingMiss, peakG, peakHeat);
    return 0;
}