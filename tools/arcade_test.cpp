// Flies the minigame flight without a window. A bot of a given skill plays every game.
//
//   g++ -std=c++17 -O2 -Isrc tools/arcade_test.cpp src/arcade.cpp src/aero.cpp src/simulation.cpp src/surfaces.cpp src/stack_flight.cpp src/free_flight.cpp src/landing_help.cpp src/booster_flight.cpp src/ship_flight.cpp src/approach.cpp src/anomaly.cpp src/orbit.cpp src/moon.cpp src/mars.cpp src/util.cpp src/nozzle.cpp -o arcade_test.exe -lraylib -lopengl32 -lgdi32 -lwinmm
//   ./arcade_test.exe <level 0-2> <skill 0..1> <planet 0-3> <flights> [v = every game] [one game to practise] [idle: this game is not played]
#include "arcade.h"
#include "anomaly.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>

int main(int argc, char **argv)
{
    const int level = argc > 1 ? atoi(argv[1]) : 1, planet = argc > 3 ? atoi(argv[3]) : 2, flights = argc > 4 ? atoi(argv[4]) : 20;
    const float skill = argc > 2 ? (float)atof(argv[2]) : 0.8f;
    const bool v = argc > 5 && argv[5][0] == 'v';
    const int only = argc > 6 ? atoi(argv[6]) : -1, idle = argc > 7 ? atoi(argv[7]) : -1;
    int caughtB = 0, mount = 0, seaB = 0, lostB = 0, caughtS = 0, seaS = 0, lostS = 0, stuck = 0, grades[5] = {};
    float sum[GAMES] = {}, real = 0.0f, slow = 0.0f, heat = 0.0f, idleT = 0.0f, playT = 0.0f;
    int quick = 0, quickHit = 0;
    int n[GAMES] = {}, played = 0;
    long points = 0;
    for (int f = 0; f < flights; ++f)
    {
        Simulation s;
        s.planet = planet; s.mission = MISSION_HOP; s.challenge = CHALLENGE_GAMES;
        ResetSimulation(s);
        s.counting = true; s.countdown = COUNTDOWN;
        PlanAnomaly(s, 1000u + f);
        Arcade a;
        BeginArcade(a, s, level, only, 77u + f * 13u);
        unsigned dice = 5u + f * 977u;
        float t = 0.0f, longest = 0.0f;
        int was = -1;
        double ran = 0;
        for (; t < 900.0f && !(a.finished && a.finishedT > 0.1f); t += 1.0f / 60.0f)
        {
            ArcadeInput in = ArcadeBot(a, s, skill, dice);
            if (idle >= 0 && a.game == idle) in = ArcadeInput{};
            const float before = a.verdictT;
            UpdateArcade(a, s, in, 1.0f / 60.0f);
            if (v && a.game != was && a.game >= 0) printf("  %6.1f s  T%+7.1f  start %-15s ideal %.2f last %.2f  rate %.2f  By %.0f v %.0f  Sy %.0f v %.0f\n", t, s.missionTime, ArcadeName(a.game), a.ideal, a.last, a.rate, s.boosterY, s.boosterVelocity, s.shipY, s.shipVelocity);
            if (v && a.verdictT < before) printf("  %6.1f s  T%+7.1f        %-8s %3.0f  %s  +%d\n", t, s.missionTime, a.verdict.c_str(), a.verdictScore, a.detail.c_str(), a.gained);
            was = a.game;
            heat += a.heat / 60.0f; playT += a.game >= 0 ? 1.0f / 60.0f : 0.0f; idleT += a.game < 0 && !a.quick ? 1.0f / 60.0f : 0.0f;
            const float sim = a.rate / 60.0f;
            const int steps = std::max(1, (int)ceilf(sim / 0.01f));
            for (int i = 0; i < steps; ++i) UpdateSimulation(s, sim / steps);
            ran += sim;
            if (a.game < 0 && a.score[G_CATCH] < 0.0f && a.verdictT < 90.0f) longest = std::max(longest, a.verdictT);
        }
        real += t; slow = std::max(slow, longest); quick += a.quickCount; quickHit += a.quickHits;
        if (!a.finished) { ++stuck; printf("  STUCK flight %d: game %d T%.0f booster %s y%.0f ship y%.0f\n", f, a.game, s.missionTime, PhaseName(s.boosterPhase), s.boosterY, s.shipY); }
        if (s.boosterCaught) { if (s.boosterMissed) ++mount; else ++caughtB; } else if (s.boosterSplashed) ++seaB; else ++lostB;
        if (s.shipCaught) ++caughtS; else if (s.shipSplashed) ++seaS; else ++lostS;
        for (int k = 0; k < GAMES; ++k) if (a.score[k] >= 0.0f) { sum[k] += a.score[k]; ++n[k]; }
        const char *g = ArcadeGrade(a, s);
        ++grades[g[0] == 'S' ? 0 : g[0] - 'A' + 1];
        points += ArcadeTotal(a); ++played;
        if (v) printf("flight %d: %.0f s real, %.0f s flown, booster %s%s, ship %s, fuel %.0f / %.0f, %d points, grade %s\n", f, t, s.missionTime, s.boosterCaught ? (s.boosterMissed ? "ON THE MOUNT" : "CAUGHT") : (s.boosterSplashed ? "AT SEA" : "LOST"), s.boosterHitTower ? " (tower)" : "", s.shipCaught ? "CAUGHT" : (s.shipSplashed ? "AT SEA" : "LOST"), s.boosterFuel, s.shipFuel, ArcadeTotal(a), g);
    }
    printf("%s level %s skill %.2f, %d flights: booster %d caught %d mount %d sea %d lost | ship %d caught %d sea %d lost | S%d A%d B%d C%d D%d | %ld points, %.0f s each, longest wait %.0f s, stuck %d\n",
           PLANETS[planet].name, ArcadeLevelName(level), skill, flights, caughtB, mount, seaB, lostB, caughtS, seaS, lostS, grades[0], grades[1], grades[2], grades[3], grades[4], points / std::max(played, 1), real / flights, slow, stuck);
    printf("  quick calls %.1f of %.1f, heat %.2f, playing %.0f s, nothing to do %.0f s\n  ", (float)quickHit / flights, (float)quick / flights, heat / real, playT / flights, idleT / flights);
    for (int k = 0; k < GAMES; ++k) printf("%s %.0f  ", ArcadeName(k), n[k] ? sum[k] / n[k] : -1.0f);
    printf("\n");
    return stuck ? 1 : 0;
}
