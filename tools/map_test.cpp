// Checks the orbit map: is Starship really where the map says it will be?
//
// Coasts Starship with the engines off from many states on every world and compares the
// flight with the path that was predicted at the start.
//   map_test.exe <planet 0-3>
// Build: g++ -std=c++17 -O2 -Isrc tools/map_test.cpp src/aero.cpp src/simulation.cpp src/surfaces.cpp src/stack_flight.cpp src/free_flight.cpp src/landing_help.cpp src/booster_flight.cpp src/ship_flight.cpp src/approach.cpp src/anomaly.cpp src/orbit.cpp src/moon.cpp src/mars.cpp src/util.cpp src/nozzle.cpp -o map_test.exe -lraylib -lopengl32 -lgdi32 -lwinmm

#include "simulation.h"
#include "free_flight.h"
#include "orbit.h"
#include <cstdio>
#include <cstdlib>

int main(int argc, char **argv)
{
    const int planet = argc > 1 ? atoi(argv[1]) : 2;
    const double R = PlanetRadius(planet), circular = sqrt(PLANETS[planet].g * R * R / (R + OrbitHeight(planet)));
    int runs = 0, bad = 0, flown = 0;
    double worstWay = 0, worstTop = 0, worstLand = 0;
    for (int k = 0; k < 24; ++k)
    {
        Simulation s;
        s.planet = planet; s.gravity = PLANETS[planet].g;
        s.mission = MISSION_FREE;
        s.launched = s.separated = s.boosterCaught = true;
        s.missionTime = 100.0f;
        BeginFreeShip(s);
        s.shipThrottle = 0.0f;
        // From steep hops to round and stretched orbits, both ways around.
        s.orbY = OrbitHeight(planet) * (0.55 + 0.15 * (k % 4));
        s.orbVt = circular * (0.25 + 0.17 * (k % 6)) * (k % 7 == 3 ? -1.0 : 1.0);
        s.orbVr = circular * 0.10 * ((k / 6) - 1);
        s.orbS = 3000.0 * k;
        s.shipY = (float)s.orbY;
        s.shipPitch = 1.5f; s.sas = SAS_OFF;

        std::vector<PathPoint> path;
        const bool down = PredictPath(s, s.orbY, s.orbS, s.orbVr, s.orbVt, false, path);
        // Above the air the flight has to follow the line to the metre; below that it depends on how it is flown.
        double off = 0, t = 0, top = 0, wantTop = 0;
        size_t at = 1;
        while (at < path.size() && !path[at].air && path[at].t >= 0.0 && path[at].y > (AirOf(s) > 0.0f ? 9500.0 : 80.0) && !s.shipCrashed)
        {
            const double before = t, y0 = s.orbY, s0 = s.orbS;
            UpdateFreeShip(s, 0.01f);
            t += 0.01f;
            top = std::max(top, s.orbY);
            while (at < path.size() && path[at].t >= 0.0 && path[at].t <= t)
            {
                const double u = (path[at].t - before) / (t - before);
                off = std::max(off, hypot(y0 + (s.orbY - y0) * u - path[at].y, (s0 + (s.orbS - s0) * u - path[at].s) * (R + path[at].y) / R));
                ++at;
            }
        }
        // The highest point of the stretch that was flown.
        for (size_t i = 0; i < at && i < path.size(); ++i) wantTop = std::max(wantTop, path[i].y);
        top = std::max(top, path[0].y);
        flown += at > 1;
        double land = 0;
        if (down && AirOf(s) > 0.0f)                       // the same rule as the readout "COMES DOWN"
        {
            const double C = Circumference(planet);
            land = PredictArrival(s) - path.back().s;
            land -= C * floor(land / C + 0.5);
        }
        const bool ok = off < 0.004 * R && fabs(top - wantTop) < 0.004 * R && fabs(land) < 0.012 * R && path.size() > 20;
        worstWay = std::max(worstWay, off); worstTop = std::max(worstTop, fabs(top - wantTop)); worstLand = std::max(worstLand, fabs(land));
        ++runs; bad += !ok;
        if (!ok) printf("  k=%d points=%d %s off=%.1f top=%.1f/%.1f land=%.1f after %.0f s\n", k, (int)path.size(), down ? "down" : "stays up", off, top, wantTop, land, t);
    }
    printf("planet %d: %d paths (%d flown above the air), %d wrong; furthest off the line %.2f km, highest point %.2f km, landing place %.2f km\n", planet, runs, flown, bad, worstWay / 100.0, worstTop / 100.0, worstLand / 100.0);
    return bad ? 1 : 0;
}