// Flies the three special missions without a window: the hop on every world, the static fire with good and
// bad hands on the lever, the telescope from the pad and back. Usage: mission_test [h|f|s] [planet]

#include "../src/simulation.h"
#include "../src/missions.h"
#include "../src/anomaly.h"
#include "../src/orbit.h"
#include "../src/util.h"
#include <cstdio>
#include <cstdlib>
#include <algorithm>

static int bad = 0;
static void Check(bool ok, const char *what) { if (!ok) { ++bad; printf("  FAILED: %s\n", what); } }

static void Start(Simulation &s, int mission, int planet, int failures, unsigned seed)
{
    s = Simulation{};
    s.mission = mission; s.planet = planet; s.anomalyMode = failures; s.gravity = PLANETS[planet].g;
    ResetSimulation(s);
    s.counting = true; s.countdown = COUNTDOWN;
    PlanAnomaly(s, seed);
}

static void Hops(int planet, int failures)
{
    int soft = 0, near = 0, lost = 0; const int N = 40;
    float worst = 0, far = 0, top = 0, low = 1e9f, longest = 0, fuel = 100;
    for (int i = 0; i < N; ++i)
    {
        Simulation s;
        Start(s, MISSION_TEST_HOP, planet, failures, 1000u + 77u * i);
        s.windScale = 0.4f + 1.6f * Hash01(i * 3u + 1u);
        float high = 0;
        for (int k = 0; k < 60000 && !s.shipSplashed && !s.shipCrashed && !s.shipCaught; ++k) { UpdateSimulation(s, 0.01f); high = std::max(high, s.shipY); if (!s.launched) Check(s.shipY == HOP_STAND_TOP, "it waits on its stand"); }
        const float off = fabsf(s.shipX - HOP_PAD_X);
        if (s.shipCrashed) { ++lost; if (failures == ANOMALIES_OFF) printf("  lost: seed %d x %.1f vy %.1f vx %.1f pitch %.2f fuel %.0f\n", i, s.shipX, s.shipVelocity, s.shipVX, s.shipPitch, s.shipFuel); }
        else if (s.shipSplashed) { ++soft; near += off < HOP_PAD_R - 1.0f; }
        else printf("  never came down: seed %d y %.0f v %.1f step %d fuel %.0f\n", i, s.shipY, s.shipVelocity, s.hopStep, s.shipFuel);
        if (s.shipSplashed && !s.shipCrashed) { worst = std::max(worst, s.shipCatchSpeed); far = std::max(far, off); fuel = std::min(fuel, s.shipFuel); }
        top = std::max(top, high); low = std::min(low, high); longest = std::max(longest, s.missionTime);
    }
    printf("HOP world %d failures %d: %d of %d down softly, %d on the circle, %d lost | top %.0f..%.0f | touch <= %.2f, off <= %.1f, fuel left >= %.0f, %.0f s\n", planet, failures, soft, N, near, lost, low, top, worst, far, fuel, longest);
    if (failures == ANOMALIES_OFF) { Check(soft == N, "every hop without failures lands"); Check(near == N, "and on the circle"); Check(low > 985.0f && top < 1015.0f, "ten kilometres high"); }
}

static void ByHand(int planet)      // taken over on the way up, and nobody touches anything
{
    Simulation s;
    Start(s, MISSION_TEST_HOP, planet, ANOMALIES_OFF, 5);
    for (int k = 0; k < 300000 && !s.shipSplashed && !s.shipCrashed; ++k) { UpdateSimulation(s, 0.01f); if (s.launched && s.missionTime > 9.0f && s.autoEntry) s.autoEntry = false; }
    printf("HANDS world %d: %s after %.0f s\n", planet, s.shipCrashed ? "crashed" : s.shipSplashed ? "down" : "never came down", s.missionTime);
    Check(s.shipCrashed || s.shipSplashed, "a ship nobody flies comes down");
    Start(s, MISSION_TEST_HOP, planet, ANOMALIES_OFF, 5);       // and given back to the computer
    for (int k = 0; k < 60000 && !s.shipSplashed && !s.shipCrashed; ++k) { UpdateSimulation(s, 0.01f); if (s.launched) s.autoEntry = !(s.missionTime > 9.0f && s.missionTime < 11.0f); }
    printf("HANDED BACK world %d: %s x %.1f speed %.1f\n", planet, s.shipCrashed ? "crashed" : s.shipSplashed ? "down" : "never came down", s.shipX, s.shipCatchSpeed);
    Check(s.shipSplashed && !s.shipCrashed, "the computer lands it when it gets it back");
}

static int Fire(const char *who, int kind)
{
    Simulation s;
    Start(s, MISSION_FIRE, 2, ANOMALIES_ALWAYS, 9);
    float quick = 0;
    for (int k = 0; k < 6000 && !s.fireDone; ++k)
    {
        const float dt = 0.01f, off = FireGoal(std::max(s.fireT, 0.0f)) - s.boosterThrottle;
        if (s.counting && s.countdown < 0.6f)
        {
            if (kind == 0) s.boosterThrottleCmd = FireGoal(s.fireT + 0.18f);
            if (kind == 1) { quick += dt; static float key = 0; if (quick > 0.18f) { quick = 0; key = off > 0.03f ? 1.0f : off < -0.03f ? -1.0f : 0.0f; } FireThrottle(s, key, 0.0f, dt); }      // keys, with the reactions of a person
            if (kind == 2) { static float hold = 0.4f, wait = 0; wait += dt; if (wait > 0.22f) { wait = 0; hold = ClampF(hold + 0.9f * off, 0.0f, 1.0f); } FireThrottle(s, 0.0f, hold, dt); }        // trigger
            if (kind == 4) FireThrottle(s, 1.0f, 0.0f, dt);
            if (kind == 5) FireThrottle(s, -1.0f, 0.0f, dt);
        }
        UpdateSimulation(s, dt);
        Check(!s.launched && s.stackY == 0.0f, "the clamps hold");
    }
    const float ran = s.fireT;
    for (int k = 0; k < 200; ++k) UpdateSimulation(s, 0.01f);
    printf("FIRE %-22s %3d points, %s after %.1f s\n", who, FirePoints(s), s.fireStopped ? "stopped" : "complete", ran);
    Check(s.fireDone && s.boosterThrottle == 0.0f, "it ends");
    return s.fireStopped ? -1 : FirePoints(s);
}

static void Scope(int planet, bool stuck)
{
    Simulation s;
    Start(s, MISSION_SCOPE, planet, ANOMALIES_OFF, 3);
    if (stuck) SetShipAnomaly(s, SHIP_ANOM_DOOR, 0.5f);
    float door = 0, released = -1; bool deploy = false, open = false;
    for (long k = 0; k < 400000 && !s.shipCaught && !s.shipCrashed && !s.shipSplashed; ++k)
    {
        UpdateSimulation(s, 0.01f);
        door = std::max(door, s.doorOpen); deploy |= s.orbit == ORB_DEPLOY;
        if (released < 0 && ScopeAge(s) >= 0.0f) { released = s.missionTime; open = s.doorOpen > 0.95f; }
        if (s.orbit == ORB_ENTRY) Check(s.doorOpen < 0.01f, "the door is shut on the way in");
    }
    printf("SCOPE world %d%s: deploy %d, door %.2f, let go at %.0f, home at %.0f: %s\n", planet, stuck ? " (door stuck)" : "", deploy, door, released, s.missionTime, s.shipCaught ? "caught" : s.shipCrashed ? "CRASHED" : "splashed");
    Check(deploy, "reaches the place"); Check(stuck ? released < 0 : released > 0 && open, "the telescope leaves through an open door"); Check(s.shipCaught, "comes home to the arms");
    Check(SatellitesOut(s) == 0, "no satellites on this one");
}

int main(int n, char **a)
{
    const char what = n > 1 ? a[1][0] : 'a'; const int only = n > 2 ? atoi(a[2]) : -1;
    if (what == 'a' || what == 'h') for (int p = 0; p < PLANET_COUNT; ++p) if (only < 0 || only == p) { Hops(p, ANOMALIES_OFF); Hops(p, ANOMALIES_ALWAYS); ByHand(p); }
    if (what == 'a' || what == 'f')
    {
        Check(Fire("perfect", 0) >= 95, "a perfect hand gets full marks"); const int keys = Fire("keys", 1), trig = Fire("trigger", 2);
        Check(keys >= 60 && trig >= 60, "a normal player gets good marks");
        Check(Fire("nobody", 3) < 50, "doing nothing does not pass"); Check(Fire("everything", 4) == -1, "full thrust is stopped"); Check(Fire("off", 5) == -1, "too little is stopped");
    }
    if (what == 'a' || what == 's') { for (int p = 1; p < PLANET_COUNT; ++p) if (only < 0 || only == p) Scope(p, false); if (only < 0 || only == 2) Scope(2, true); }
    printf(bad ? "%d CHECKS FAILED\n" : "ALL GOOD\n", bad);
    return bad > 0;
}