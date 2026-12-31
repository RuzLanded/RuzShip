// The space station mission without a window: flies there, docks by itself and by hand, undocks and comes home; and
// inside: nobody and nothing ever leaves the rooms, and all four jobs can be done.
//
// Build and run from the project root (MSYS2 UCRT64), all in one line:
//   g++ -std=c++17 -O2 -Isrc tools/station_test.cpp src/station.cpp src/simulation.cpp src/surfaces.cpp src/booster_flight.cpp src/ship_flight.cpp src/stack_flight.cpp src/anomaly.cpp
//       src/orbit.cpp src/free_flight.cpp src/landing_help.cpp src/moon.cpp src/mars.cpp src/util.cpp src/aero.cpp src/approach.cpp src/nozzle.cpp -o station_test.exe -lraylib
//   ./station_test.exe [frames a second]
#include "simulation.h"
#include "anomaly.h"
#include "orbit.h"
#include "station.h"
#include "util.h"
#include "raymath.h"
#include <cstdio>
#include <cstdlib>

static int wrong = 0;
static void Check(bool ok, const char *what) { printf("  %-62s %s\n", what, ok ? "ok" : "WRONG"); if (!ok) ++wrong; }

// 0 = nobody goes aboard, 1 = somebody does for a minute, 2 = docked by hand
static void Fly(int planet, int how, float dt)
{
    Simulation s;
    s.planet = planet; s.gravity = PLANETS[planet].g;
    s.mission = MISSION_STATION;
    s.anomalyMode = ANOMALIES_OFF;
    ResetSimulation(s);
    s.launched = true;
    float docked = -1.0f, left = -1.0f, bumps = 0.0f, inside = 0.0f;
    bool wheel = false, sat = false;
    for (int i = 0; i < (int)(3000.0f / dt) && !s.shipCaught && !s.shipCrashed && !s.shipSplashed; ++i)
    {
        if (s.orbit == ORB_RENDEZVOUS && how == 2)
        {
            s.autoEntry = false;
            // Like somebody at the stick: first across, then down.
            const float ex = s.tankerX, ey = s.tankerY - DOCK_ROOM;
            const bool lined = fabsf(ex) < 0.35f;
            const float wx = ClampF(-0.25f * ex, -6.0f, 6.0f), wy = ClampF(-0.25f * (ey - (lined ? 0.0f : 6.0f)), -0.9f, 3.0f);
            s.shipSteer = ClampF(-(wx - s.tankerVX), -1.0f, 1.0f); s.shipLift = ClampF(-(wy - s.tankerVY), -1.0f, 1.0f);
        }
        else if (how == 2 && s.orbit == ORB_STATION) { s.autoEntry = true; s.shipSteer = s.shipLift = 0.0f; }
        // The wheel of the station and the hull of the ship may never be in the same place.
        if ((s.orbit == ORB_RENDEZVOUS || s.orbit == ORB_STATION || s.orbit == ORB_UNDOCK) && fabsf(s.tankerX + 11.0f) < 6.6f && s.tankerY - 5.6f < 1.2f && s.tankerY + 7.9f > -1.2f) wheel = true;
        if (s.orbit == ORB_STATION && docked < 0.0f) { docked = s.missionTime; bumps = (float)s.dockBumps; }
        if (s.orbit == ORB_STATION && how == 1)
        {
            if (!s.aboard && !s.beenAboard && s.orbitT > 3.0f) OrbitAction(s);
            if (s.aboard) { inside += dt; if (inside > 60.0f) s.aboard = false; }
            else if (s.beenAboard) OrbitAction(s);
        }
        if (s.orbit == ORB_UNDOCK && left < 0.0f) left = s.missionTime;
        if (s.orbit == ORB_WAIT) sat = true;
        UpdateSimulation(s, dt);
    }
    printf("%-12s %-14s docked T+%.0f at %.1f m/s (%.0f bumps), left T+%.0f, home T+%.0f score %.0f\n", PLANETS[planet].name, how == 0 ? "nobody aboard" : how == 1 ? "a visit" : "by hand", docked, s.dockSpeed * 10.0f, bumps, left, s.missionTime, s.shipScore);
    Check(docked > 0.0f, "docks");
    Check(!wheel, "stays clear of the wheel");
    Check(left > docked, "undocks");
    Check(how != 1 || (left - docked > 60.0f && s.beenAboard), "waits for whoever is aboard");
    Check(sat && s.shipCaught, "comes home and is caught");
}

static bool Safe(const station::Visit &v)
{
    using namespace station;
    if (!Fits(v.me.at, v.me.r) || !Fits(v.pip.at, v.pip.r * 0.9f)) return false;
    for (int i = 0; i < THINGS; ++i) if (!(i == BOX && v.boxIn) && !Fits(v.thing[i].at, std::min(v.thing[i].r, 0.10f) * 0.9f)) return false;
    return true;
}

static void Aboard(float dt)
{
    using namespace station;
    Visit v;
    Enter(v);
    bool safe = Safe(v);
    auto run = [&](Vector3 to, float close, float limit, bool use, bool hold)       // looks there and flies there, like somebody with a mouse
    {
        for (float t = 0.0f; t < limit; t += dt)
        {
            const Vector3 way = Vector3Subtract(to, v.me.at);
            const float far = Vector3Length(way), yaw = atan2f(way.x, -way.z), pitch = asinf(ClampF(way.y / std::max(far, 0.01f), -1.0f, 1.0f));
            Hands h;
            const float dy = atan2f(sinf(yaw - v.yaw), cosf(yaw - v.yaw));
            const bool steep = hypotf(way.x, way.z) < 0.15f;
            h.look = {steep ? 0.0f : ClampF(dy, -4.0f * dt, 4.0f * dt), ClampF(pitch - v.pitch, -3.0f * dt, 3.0f * dt)};
            const float want = far > close ? std::min(1.4f * far, 1.8f) : 0.0f, now = Vector3DotProduct(v.me.v, Vector3Scale(way, 1.0f / std::max(far, 0.01f)));
            h.push.z = (fabsf(dy) < 0.5f || steep) ? ClampF(2.0f * (want - now), -1.0f, 1.0f) : 0.0f;
            const bool sees = steep || (fabsf(dy) < 0.12f && fabsf(pitch - v.pitch) < 0.12f);
            if (far <= close && sees && (use || hold)) { h.use = use; h.holds = hold; }
            Step(v, h, dt);
            safe = safe && Safe(v);
            if (far <= close && !hold && (!use || sees)) return true;
            if (hold && v.water >= 1.0f) return true;
        }
        return false;
    };
    auto spend = [&](float seconds) { for (float t = 0.0f; t < seconds; t += dt) { Step(v, {}, dt); safe = safe && Safe(v); } };
    printf("aboard, %.0f frames a second\n", 1.0f / dt);
    Check(run({0, 0, 0}, 0.4f, 15.0f, false, false), "up through the hatch into the node");
    bool got = false;
    for (int i = 0; i < 8 && !got; ++i) { run(v.thing[BOX].at, 1.2f, 6.0f, true, false); got = v.held == BOX; if (!got && v.held >= 0) { Hands h; h.use = true; Step(v, h, dt); } }
    Check(got, "takes the case");
    run({0, 0, -1.2f}, 0.35f, 15.0f, false, false); run({0, 0, -4.0f}, 0.5f, 15.0f, false, false); run({0, 0, -8.4f}, 0.5f, 20.0f, false, false); run({-0.55f, 0.05f, -9.2f}, 0.30f, 15.0f, false, false);
    spend(1.0f);
    Check(v.done[JOB_BOX], "the case is in its place");
    run({0.1f, 0, -6.6f}, 0.3f, 15.0f, false, false); run({1.9f, 0, -6.6f}, 0.25f, 15.0f, false, false); spend(3.5f);
    Check(v.done[JOB_VIEW], "has looked out of the cupola");
    run({0.1f, 0, -6.6f}, 0.3f, 15.0f, false, false); run({0, 0, -8.8f}, 0.5f, 15.0f, false, false); run({0, 0, -12.4f}, 0.5f, 15.0f, false, false);
    Check(run(PUMP, 1.25f, 30.0f, false, true) && v.done[JOB_GARDEN], "the garden has water");
    run({0, 0, -12.0f}, 0.5f, 15.0f, false, false); run({0, 0, -5.0f}, 0.6f, 20.0f, false, false); run({0, 0, 0}, 0.6f, 20.0f, false, false); run({0, 0, 3.4f}, 0.5f, 20.0f, false, false);
    for (int i = 0; i < 8 && v.held != TOY; ++i) { if (v.held >= 0) { Hands h; h.use = true; Step(v, h, dt); } run(v.thing[TOY].at, 1.0f, 8.0f, true, false); }
    Check(v.done[JOB_TOY], "the axolotl is found");
    { Hands h; h.use = true; Step(v, h, dt); }
    run({0, 0, 2.0f}, 0.4f, 20.0f, false, false); run({0, 0.1f, 0}, 0.25f, 20.0f, false, false);
    for (int i = 0; i < 6 && !v.leave; ++i) run({0, -2.6f, 0}, 0.75f, 20.0f, true, false);
    Check(v.leave, "back out through the hatch");
    Check(safe, "nothing ever got into a wall");
    printf("  %.0f seconds for all of it\n", v.t);

    // And people who do not know what they are doing.
    int lost = 0;
    for (int n = 0; n < 60; ++n)
    {
        Visit w;
        Enter(w);
        Hands h;
        unsigned seed = 1000u * n + 7u;
        for (int i = 0; i < (int)(90.0f / dt); ++i)
        {
            if (i % std::max((int)(0.7f / dt), 1) == 0)
            {
                auto roll = [&]() { return 2.0f * Hash01(seed++) - 1.0f; };
                h.push = {1.4f * roll(), 1.4f * roll(), 1.4f * roll()}; h.look = {3.0f * dt * roll(), 2.0f * dt * roll()};
                h.use = Hash01(seed++) < 0.4f; h.holds = Hash01(seed++) < 0.5f;
            }
            else h.use = false;
            Step(w, h, dt);
            w.leave = false;
            if (!Safe(w)) { ++lost; break; }
        }
    }
    Check(lost == 0, "60 wild visits: nothing ever got into a wall");
}

int main(int argc, char **argv)
{
    const float dt = 1.0f / (argc > 1 ? (float)atof(argv[1]) : 60.0f);
    Aboard(dt);
    for (int planet : {2, 1, 3}) Fly(planet, 0, dt);
    Fly(2, 1, dt); Fly(2, 2, dt);
    printf(wrong ? "%d WRONG\n" : "all good\n", wrong);
    return wrong != 0;
}
