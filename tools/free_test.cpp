// Free flight without a window: a bot that only presses keys flies to orbit and lets the
// landing computer bring Starship home, then hundreds of flights with random keys look for
// anything that breaks.
//   g++ -std=c++17 -O2 -Isrc tools/free_test.cpp src/aero.cpp src/simulation.cpp src/surfaces.cpp src/stack_flight.cpp src/free_flight.cpp src/landing_help.cpp src/booster_flight.cpp src/ship_flight.cpp src/approach.cpp src/anomaly.cpp src/orbit.cpp src/moon.cpp src/mars.cpp src/util.cpp src/nozzle.cpp -o free_test.exe -lraylib -lopengl32 -lgdi32 -lwinmm
//   ./free_test.exe <planet 0-3> [random flights] [v]
#include "free_flight.h"
#include "orbit.h"
#include "anomaly.h"
#include "util.h"
#include <cstdio>
#include <cstdlib>

namespace
{
Simulation Pad(int planet)
{
    Simulation s;
    s.planet = planet; s.gravity = PLANETS[planet].g;
    s.mission = MISSION_FREE;
    s.launched = true;
    s.boosterThrottleCmd = 1.0f;
    return s;
}
bool Over(const Simulation &s) { return s.shipCaught || s.shipCrashed || s.shipSplashed; }
const char *End(const Simulation &s) { return s.shipCaught ? "CAUGHT" : (s.shipSplashed ? "DOWN SOFTLY" : (s.shipCrashed ? "LOST" : "STILL FLYING")); }
// Presses LEFT or RIGHT until the hull would stop at the wanted angle.
void Turn(Simulation &s, float want)
{
    const float rot = s.separated ? s.shipPitch : s.boosterRotation, om = s.separated ? s.shipOmega : s.boosterOmega, d = WrapAngle(want - rot - om * 0.6f);
    s.shipSteer = d > 0.03f ? 1.0f : (d < -0.03f ? -1.0f : 0.0f);
}
// Leans over with height, and never far out of the direction of flight while there is air.
void Climb(Simulation &s)
{
    const float y = s.separated ? s.shipY : s.stackY, v = s.separated ? s.shipVelocity : s.stackVelocity;
    float want = 1.15f * Smooth01((y - 150.0f) / 6500.0f);
    if (y < 7000.0f && AirOf(s) > 0.0f) want = v < 25.0f ? 0.0f : ClampF(want, PathAngle(s) - 0.10f, PathAngle(s) + 0.10f);
    Turn(s, want);
}
bool Sane(const Simulation &s)
{
    for (double v : {(double)s.shipX, (double)s.shipY, (double)s.shipVelocity, (double)s.shipVX, (double)s.shipPitch, (double)s.boosterX, (double)s.boosterY, (double)s.boosterVelocity, s.orbY, s.orbS, s.orbVr, s.orbVt, (double)s.stackY, (double)s.orbitHigh, (double)s.orbitLow, (double)s.hullDamage})
        if (!std::isfinite(v)) return false;
    return s.shipY > -80.0f && s.boosterY > -80.0f;
}
} // namespace

int main(int argc, char **argv)
{
    const int planet = argc > 1 ? atoi(argv[1]) : 2, flights = argc > 2 ? atoi(argv[2]) : 200;
    const bool verbose = argc > 3;
    const float dt = 0.01f;

    // ---- to orbit and back
    {
        Simulation s = Pad(planet);
        const float high = OrbitHeight(planet);
        int step = 0;
        float reached = -1.0f, told = 0.0f, worst = 0.0f;
        const char *said = "";
        float orbHigh = 0.0f, orbLow = 0.0f;
        for (int i = 0; i < 400000 && !Over(s); ++i)
        {
            const float t = s.missionTime;
            s.shipSteer = 0.0f;
            if (!s.separated)
            {
                Climb(s);
                if (s.boosterFuel <= StagingFuel(s.gravity) && !s.hotStageActive) Separate(s);
            }
            else if (s.orbit == ORB_FREE)
            {
                if (step == 0) { s.shipThrottle = 1.0f; Climb(s); if (s.orbitHigh > high) { step = 1; s.shipThrottle = 0.0f; } }
                else if (step == 1) { s.sas = SAS_PROGRADE; if (s.orbVr < 25.0) step = 2; }
                else if (step == 2) { s.shipThrottle = 1.0f; Turn(s, 1.571f - ClampF(0.012f * (float)(-s.orbVr), -0.6f, 0.6f)); if (s.orbitLow > 0.80f * high) { step = 3; s.shipThrottle = 0.0f; reached = t; orbHigh = s.orbitHigh; orbLow = s.orbitLow; } }
                else if (step == 3 && t > reached + 30.0f) { said = HandToAutopilot(s); step = 4; }
            }
            worst = std::max(worst, s.hullDamage);
            UpdateSimulation(s, dt);
            s.shipExplodeEvent = s.boosterExplodeEvent = false;
            if (!Sane(s)) { printf("NOT A NUMBER at t=%.1f\n", t); return 1; }
            if (verbose && t >= told) { told = t + (t > 28.0f && t < 60.0f ? 1.0f : 10.0f); printf("aoa=%.2f heat=%.2f g=%.1f t=%.0f step=%d sep=%d y=%.0f vr=%.0f vt=%.0f pitch=%.2f high=%.0f low=%.0f fuel=%.0f/%.0f thr=%.2f dmg=%.2f orbit=%d\n", s.shipAoA, s.shipHeat, s.shipG, t, step, s.separated, s.separated ? s.shipY : s.stackY, s.orbVr, s.orbVt, s.separated ? s.shipPitch : s.boosterRotation, s.orbitHigh, s.orbitLow, s.boosterFuel, s.shipFuel, s.shipThrottleActual, s.hullDamage, s.orbit); }
        }
        printf("planet %d: orbit %s at %.0f s (%.0f x %.0f), hull damage %.2f, propellant left %.0f, computer said \"%s\", starship %s at %.0f s, super heavy %s\n", planet, reached > 0 ? "reached" : "NOT REACHED", reached,
               orbHigh, orbLow, worst, s.shipFuel, said, End(s), s.missionTime, s.boosterCaught ? "CAUGHT" : (s.boosterCrashed ? "LOST" : (s.boosterSplashed ? "SPLASHED" : "?")));
    }

    // ---- down from orbit in one attitude: only the belly may come through the air
    if (PLANETS[planet].air > 0.0f)
        for (int way = 0; way < 4; ++way)
        {
            static const char *WAY[4] = {"belly first", "nose first", "tail first", "back first"};
            Simulation s = Pad(planet);
            s.separated = true; s.boosterCaught = true;
            BeginFreeShip(s);
            const double h = 0.8 * OrbitHeight(planet), R = PlanetRadius(planet);
            s.orbY = h; s.shipY = (float)h; s.orbVr = 0.0; s.orbVt = 0.93 * sqrt(s.gravity * R * R / (R + h)); s.orbS = 40000.0; s.shipRemote = true;
            s.shipThrottle = 0.0f; s.shipFuel = 60.0f; s.orbitT = 5.0f; s.shipPitch = 1.57f;
            float hot = 0.0f, load = 0.0f;
            for (int i = 0; i < 200000 && !Over(s) && s.shipY > 1200.0f; ++i)
            {
                static const float ANGLE[4] = {-1.35f, 0.0f, 3.1416f, 1.35f};
                Turn(s, PathAngle(s) + ANGLE[way]);
                UpdateSimulation(s, dt);
                hot = std::max(hot, s.shipHeat); load = std::max(load, s.shipG);
            }
            printf("planet %d: %-11s from orbit: %s at %.0f m/s and height %.0f, heat %.2f, %.1f g, hull damage %.2f\n", planet, WAY[way], s.shipCrashed ? "BURNED UP" : "came through", sqrt(s.orbVr * s.orbVr + s.orbVt * s.orbVt), s.shipY, hot, load, s.hullDamage);
        }

    // ---- straight up a little, stage, and at once the landing computer
    {
        int caught = 0, n = 0, booster = 0;
        for (float sep = 8.0f; sep <= 40.0f; sep += 4.0f)
        {
            Simulation s = Pad(planet);
            bool asked = false;
            for (int i = 0; i < 200000 && !(Over(s) && (s.boosterCaught || s.boosterCrashed || s.boosterSplashed)); ++i)
            {
                if (!s.separated && !s.hotStageActive && s.missionTime > sep) Separate(s);
                if (s.orbit == ORB_FREE && !asked && s.orbitT > 3.0f) { s.shipThrottle = 0.0f; HandToAutopilot(s); asked = s.orbit != ORB_FREE; }
                UpdateSimulation(s, dt);
                s.shipExplodeEvent = s.boosterExplodeEvent = false;
            }
            ++n; caught += s.shipCaught; booster += s.boosterCaught;
            if (verbose || !s.shipCaught || !s.boosterCaught) printf("  staged at %.0f s: ship %s, booster %s\n", sep, End(s), s.boosterCaught ? "CAUGHT" : "LOST");
        }
        printf("planet %d: straight up and handed over: %d of %d ships and %d of %d boosters caught\n", planet, caught, n, booster, n);
    }

    // ---- random keys
    {
        int ends[4] = {}, bad = 0, jumps = 0;
        for (int f = 0; f < flights; ++f)
        {
            Simulation s = Pad(planet);
            SetRandomSeed((unsigned)(f * 7919 + planet));
            float next = 0.0f, steer = 0.0f, up = 0.0f;
            bool ok = true;
            int i = 0;
            for (; i < 90000 && !Over(s) && ok; ++i)
            {
                if (s.missionTime >= next)
                {
                    next = s.missionTime + RandF(0.3f, 6.0f);
                    steer = (float)GetRandomValue(-1, 1) * (GetRandomValue(0, 2) ? 1.0f : 0.0f); up = (float)GetRandomValue(-1, 2);
                    if (GetRandomValue(0, 5) == 0) { s.sas = GetRandomValue(0, SAS_MODES - 1); s.sasHold = s.separated ? s.shipPitch : s.boosterRotation; }
                    if (!s.separated && !s.hotStageActive && GetRandomValue(0, 12) == 0) Separate(s);
                    if (s.orbit == ORB_FREE && GetRandomValue(0, 60) == 0) HandToAutopilot(s);
                }
                s.shipSteer = steer;
                float &ask = s.separated ? s.shipThrottle : s.boosterThrottleCmd;
                if (!s.separated || s.orbit == ORB_FREE) ask = ClampF(ask + 0.8f * up * dt, 0.0f, 1.0f);
                const float x = s.shipX, y = s.shipY;
                const bool sep = s.separated;
                UpdateSimulation(s, dt);
                s.shipExplodeEvent = s.boosterExplodeEvent = false;
                if (!Sane(s)) { ok = false; printf("  flight %d: not sane at %.1f s (y %.1f)\n", f, s.missionTime, s.shipY); }
                const float v = sqrtf(s.shipVelocity * s.shipVelocity + s.shipVX * s.shipVX);
                if (sep && !Over(s) && !s.shipCatching && s.shipShift == 0.0f && (fabsf(s.shipY - y) > (v + 40.0f) * dt * 1.6f || (fabsf(s.shipX - x) > (v + 40.0f) * dt * 1.6f && fabsf(s.shipX - x) < 100.0f)))
                    if (++jumps < 4) printf("  flight %d: jump at %.1f s from %.1f,%.1f to %.1f,%.1f orbit %d\n", f, s.missionTime, x, y, s.shipX, s.shipY, s.orbit);
            }
            bad += !ok;
            ++ends[s.shipCaught ? 0 : (s.shipSplashed ? 1 : (s.shipCrashed ? 2 : 3))];
        }
        printf("planet %d: %d flights with random keys: %d caught, %d down softly, %d lost, %d still up after 15 minutes; %d broken, %d jumps\n", planet, flights, ends[0], ends[1], ends[2], ends[3], bad, jumps);
    }
    return 0;
}