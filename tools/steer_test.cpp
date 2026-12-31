// The third axis by hand: is it answered, does it come back to the arms, does the tower stand in the way?
#include "free_flight.h"
#include "landing_help.h"
#include "side_flight.h"
#include "orbit.h"
#include "util.h"
#include <cstdio>
#include <cstdlib>
#include <algorithm>
static float Rnd(unsigned &n) { n = n * 1664525u + 1013904223u; return (n >> 8 & 0xffff) / 65535.0f; }
int main(int c, char **a)
{
    const int planet = c > 1 ? atoi(a[1]) : 2;
    // ---- challenges: the usual bot (assist) with bursts of sideways steering, let go in time
    for (int who = 1; who <= 2; ++who)
    {
        int won = 0; float far = 0, off = 0, most = 0;
        for (int i = 0; i < 12; ++i)
        {
            static Simulation s; s = Simulation{}; unsigned n = 77 + i * 131;
            s.planet = planet; s.gravity = PLANETS[planet].g; s.challenge = who; s.challengeWind = 1.0f; s.challengeFuel = 1.6f; s.anomalyMode = 0; SetCourse(s);
            s.launched = true; float until = 0, dir = 0;
            for (long k = 0; k < 60000; ++k)
            {
                if (s.challengeOn) { s.lateralAssist = true; if (who == 1) s.boosterManual = false; else s.autoEntry = s.shipAutoland = true; }
                const float h = who == 1 ? s.boosterY : s.shipY; Sideways &o = who == 1 ? s.boosterOut : s.shipOut;
                s.sideHands = who == 1; s.sideSteer = 0;
                if (s.challengeOn && h > (who == 1 ? 420.0f : 130.0f)) { if (s.missionTime > until) { until = s.missionTime + 0.4f + 1.2f * Rnd(n); dir = Rnd(n) < 0.4f ? 0.0f : 2.0f * Rnd(n) - 1.0f; } s.sideSteer = dir; far = std::max(far, fabsf(o.z)); most = std::max(most, std::max(fabsf(o.lean), fabsf(o.bank))); }
                UpdateSimulation(s, 0.01f);
                if (who == 1 ? s.boosterCaught || s.boosterCrashed : s.shipCaught || s.shipCrashed) break;
                if (who == 1 ? s.boosterCatching : s.shipCatching) off = std::max(off, fabsf(o.z));
            }
            won += who == 1 ? s.boosterCaught : s.shipCaught;
        }
        printf("%s challenge %s: pushed around, then let go: %d of 12 caught, up to %.0f units out, %.2f off at the catch, leaning up to %.2f\n", PLANETS[planet].name, who == 1 ? "booster" : "ship", won, far, off, most);
    }
    // ---- free flight. kind 0: help on, starts wide, player steers it in; 1: help on, a little beside, hands off; 2: no help, hands off this axis; 3: steered into the tower
    const char *KIND[7] = {"help, steered in from far", "help, hands off", "no help, nobody cares about the axis", "help off, steered into the tower", "help on, pushed at the tower", "no help, from far beside, axis left alone", "light help, steered in from far, hands off the trigger"};
    for (int kind = 0; kind < 7; ++kind)
    {
        int caught = 0, soft = 0, lost = 0; float off = 0, zmax = 0, T = 0;
        for (int i = 0; i < 12; ++i)
        {
            static Simulation s; s = Simulation{}; unsigned n = 5 + i * 977;
            s.planet = planet; s.gravity = PLANETS[planet].g; s.mission = MISSION_FREE; SetCourse(s);
            s.launched = true; s.boosterThrottleCmd = 1.0f; s.stackY = 300; s.stackVelocity = 60; s.boosterFuel = 60;
            Separate(s);
            for (int k = 0; k < 1500 && s.orbit != ORB_FREE; ++k) UpdateSimulation(s, 0.01f);
            s.boosterCaught = true; s.boosterPhase = CAUGHT; s.boosterCatching = false; s.boosterX = 0; s.boosterY = 0; s.boosterRotation = 0; s.boosterOut = Sideways{};
            s.orbitT = 5; s.missionTime = 100; s.shipFuel = 55; s.orbS = s.shipX = (kind == 3 || kind == 4) ? 0.0f : 20.0f * (Rnd(n) - 0.5f); s.orbVt = 0; s.orbY = s.shipY = (kind == 3 || kind == 4) ? 24.0f : 700.0f; s.orbVr = (kind == 3 || kind == 4) ? 0.0f : -50.0f; s.shipPitch = s.sasHold = (kind == 3 || kind == 4) ? 0.0f : 1.4f; s.shipOmega = 0;
            s.shipOut = Sideways{}; s.shipOut.z = getenv("FLAT") ? 0.0f : kind == 0 || kind == 5 || kind == 6 ? (i % 2 ? 1 : -1) * (40.0f + 90.0f * Rnd(n)) : (kind == 3 || kind == 4) ? 6.0f : 24.0f * (Rnd(n) - 0.5f);
            s.help = false; if (kind != 2 && kind != 3 && kind != 5) HelpSwitch(s, true, kind == 6); s.shipThrottle = 0;
            const float t0 = s.missionTime;
            for (long k = 0; k < 40000; ++k)
            {
                Sideways &o = s.shipOut; s.shipSteer = 0; s.sideSteer = 0; s.helpPush = 0;
                if ((kind == 0 || kind == 6) && fabsf(o.z) > 3.0f) s.sideSteer = o.z > 0 ? -1.0f : 1.0f;
                if (kind == 6 && s.helpFlip) s.helpPush = s.shipY > CATCH_HEIGHT + 14.0f && (float)s.orbVr < -9.0f ? 1.0f : 0.0f;
                if (kind == 0 || kind == 1 || kind == 6) { if (fabsf(s.shipX) > 6.0f) s.shipSteer = s.shipX > 0 ? -1.0f : 1.0f; }
                if ((kind == 3 || kind == 4)) { s.sideSteer = s.missionTime - t0 < 12.0f ? -1.0f : 0.0f; s.helpPush = kind == 4 ? 0.0f : 0.5f; if (kind == 3) s.shipThrottle = s.gravity / ShipMaxAccel(s, s.shipFuel); }
                if (kind == 2 || kind == 5)      // a plain pilot in the plane: belly first, flip, brake. Nothing for the side axis
                {
                    const float h = s.shipY - CATCH_HEIGHT, v = -(float)s.orbVr, full = ShipMaxAccel(s, s.shipFuel) * 0.5f, stop = v * v / (2.0f * std::max(0.62f * full - s.gravity, 1.0f)) + 1.6f * v;
                    static bool burn = false; if (k == 0) burn = false; if (stop > h - 6.0f) burn = true;
                    const float want = burn ? ClampF(-0.05f * s.shipX - 0.09f * (float)s.orbVt, -0.2f, 0.2f) : 1.4f; const float d = WrapAngle(want - s.shipPitch - 0.35f * s.shipOmega);
                    s.shipSteer = ClampF(6.0f * d, -1.0f, 1.0f); if (fabsf(s.shipSteer) < 0.02f) s.shipSteer = 0.02f;
                    const float target = -sqrtf(2.0f * 0.5f * std::max(0.62f * full - s.gravity, 1.0f) * std::max(h, 0.0f)) - 1.0f; s.shipThrottle = burn && fabsf(s.shipPitch) < 0.6f ? ClampF((s.gravity + 3.0f * (target - (float)s.orbVr)) / full, 0.0f, 1.0f) : burn ? 0.4f : 0.0f;
                }
                UpdateSimulation(s, 0.01f); zmax = std::max(zmax, fabsf(o.z));
                if (s.shipCatching) off = std::max(off, fabsf(o.z));
                if (std::isnan(o.z)) { printf("NAN\n"); return 1; }
                if (s.shipCaught || s.shipCrashed || s.shipSplashed) break;
            }
            if (c > 2) printf("   %d.%d: %s x %.1f z %.2f vz %.2f lean %.2f y %.1f fuel %.0f after %.0f s\n", kind, i, s.shipCaught ? "caught" : s.shipSplashed ? "down softly" : s.shipCrashed ? "LOST" : "still flying", s.shipX, s.shipOut.z, s.shipOut.vz, s.shipOut.lean, s.shipY, s.shipFuel, s.missionTime - t0);
            caught += s.shipCaught; soft += s.shipSplashed && !s.shipCrashed; lost += s.shipCrashed; T = std::max(T, s.missionTime - t0);
        }
        printf("%s free, %s: caught %d, down softly %d, lost %d of 12; %.2f off at the catch, up to %.0f out, longest %.0f s\n", PLANETS[planet].name, KIND[kind], caught, soft, lost, off, zmax, T);
    }
}