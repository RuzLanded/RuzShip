// Can the challenges and the docking be won with the arrow keys and the hints on the screen?
// A bot plays with a human reaction time: it only holds or releases keys.
//   g++ -std=c++17 -O2 -Isrc tools/challenge_test.cpp src/aero.cpp src/simulation.cpp src/surfaces.cpp src/stack_flight.cpp src/free_flight.cpp src/landing_help.cpp src/booster_flight.cpp src/ship_flight.cpp src/approach.cpp src/anomaly.cpp src/orbit.cpp src/moon.cpp src/mars.cpp src/util.cpp src/nozzle.cpp -o challenge_test.exe -lraylib -lopengl32 -lgdi32 -lwinmm
//   ./challenge_test.exe <planet> <1 booster, 2 ship, 3 docking> [reaction time] [v]
#include "orbit.h"
#include "anomaly.h"
#include "config.h"
#include "util.h"
#include <cstdio>
#include <cstdlib>

int main(int argc, char **argv)
{
    const int planet = argc > 1 ? atoi(argv[1]) : 2, what = argc > 2 ? atoi(argv[2]) : 1;
    const float react = argc > 3 ? (float)atof(argv[3]) : 0.25f, dt = 0.01f;
    const bool v = argc > 4;
    int won = 0, flights = 0;
    float worst = 1e9f, best = 0;
    const char *why = "";
    for (int run = 0; run < 12; ++run)
    {
        Simulation s;
        s.planet = planet; s.gravity = PLANETS[planet].g;
        if (what == 3) s.mission = MISSION_TANKER; else s.challenge = what;
        ResetSimulation(s);
        PlanAnomaly(s, 1000u + 77u * run);
        s.launched = true;
        int up = 0, side = 0;
        float next = 0, show = 0;
        bool done = false;
        for (long i = 0; i < 400000 && !done; ++i)
        {
            const bool dock = what == 3 && s.orbit == ORB_RENDEZVOUS;
            if (dock) s.autoEntry = false;
            const bool booster = what == 1;
            if ((s.challengeOn || dock) && s.missionTime >= next)       // look, then press
            {
                next = s.missionTime + react;
                if (dock)
                {
                    auto key = [](float d, float vel) { const float want = ClampF(-0.12f * d, -9.0f, 9.0f) - (fabsf(d) > 1.5f ? (d > 0 ? 0.35f : -0.35f) : 0.0f), e = want - vel; return e > 0.25f ? 1 : (e < -0.25f ? -1 : 0); };
                    // The tanker's place relative to us: our thrust moves it the other way.
                    side = -key(s.tankerX, s.tankerVX); up = -key(s.tankerY - 2.75f, s.tankerVY);
                }
                else
                {
                    const float h = booster ? s.boosterY - BOOSTER_CATCH_Y : s.shipY - CATCH_HEIGHT, vy = booster ? s.boosterVelocity : s.shipVelocity;
                    const float x = booster ? s.boosterX : s.shipX, vx = booster ? s.boosterVX : s.shipVX;
                    const float a = (booster ? BOOSTER_THRUST : ShipMaxAccel(s.shipFuel)) - s.gravity;
                    const float want = -std::max(0.8f, sqrtf(2.0f * 0.38f * a * std::max(h + 0.3f * vy, 0.0f)));
                    up = vy < want - 0.2f ? 1 : (vy > want + 2.0f ? -1 : 0);
                    const float e = x + 1.0f * vx;
                    side = e > 0.35f ? -1 : (e < -0.35f ? 1 : 0);
                    if (!booster && (h < 85.0f || vy * vy / (2.0f * std::max(h, 1.0f)) > 0.32f * a) && s.shipPitchTarget > 0.1f) s.shipPitchTarget = 0.0f;
                }
            }
            s.shipSteer = s.boosterSteer = s.shipLift = 0.0f;
            if (dock) { s.shipSteer = (float)side; s.shipLift = (float)up; }
            else if (s.challengeOn && booster) { s.boosterSteer = (float)side; s.thrustKey = (float)up; }
            else if (s.challengeOn) { s.shipSteer = (float)side; s.thrustKey = (float)up; }
            UpdateSimulation(s, dt);
            if (v && run == 0 && (s.challengeOn || dock) && s.missionTime > show)
            {
                show = s.missionTime + 1.0f;
                if (dock) printf("  t=%.0f tanker %.1f %.1f v %.2f %.2f keys %d %d\n", s.missionTime, s.tankerX, s.tankerY, s.tankerVX, s.tankerVY, side, up);
                else printf("  t=%.0f y=%.1f v=%.1f x=%.2f vx=%.2f thr=%.2f fuel=%.1f pitch=%.2f keys %d %d\n", s.missionTime, booster ? s.boosterY : s.shipY, booster ? s.boosterVelocity : s.shipVelocity, booster ? s.boosterX : s.shipX, booster ? s.boosterVX : s.shipVX, booster ? s.boosterThrottle : s.shipThrottleActual, booster ? s.boosterFuel : s.shipFuel, s.shipPitch, side, up);
            }
            if (what == 1) done = s.boosterCaught || s.boosterCrashed || s.boosterSplashed;
            else if (what == 2) done = s.shipCaught || s.shipCrashed;
            else done = s.orbit == ORB_DOCKED || s.missionTime > 900.0f || s.shipCrashed;
        }
        ++flights;
        const bool ok = what == 1 ? (s.boosterCaught && s.challengeOn) : (what == 2 ? (s.shipCaught && s.challengeOn) : s.orbit == ORB_DOCKED);
        const float score = what == 1 ? s.boosterScore : (what == 2 ? s.shipScore : 100.0f - s.dockBumps);
        if (ok) { ++won; worst = std::min(worst, score); best = std::max(best, score); }
        else why = !s.challengeOn && what != 3 ? "never handed over" : (what == 1 ? (s.boosterFuel <= 0 ? "out of fuel" : "crashed") : (s.shipFuel <= 0 ? "out of fuel" : "crashed or timeout"));
    }
    printf("%-11s %s reaction %.2f: won %d/%d score %.0f..%.0f %s\n", PLANETS[planet].name, what == 1 ? "booster" : (what == 2 ? "ship   " : "docking"), react, won, flights, won ? worst : 0, best, why);
    return 0;
}