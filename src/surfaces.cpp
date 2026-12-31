// The surfaces that steer in the air: three grid fins on Super Heavy, four flaps on Starship.
//
// The flight code decides how hard the vehicle has to turn. Here every fin and flap gets its own order
// out of that, and an actuator that needs time to follow it. The autopilots fly the same without them; only
// Starship flown by hand feels in the air how far its flaps are out (aero::Now).

#include "config.h"
#include "util.h"
#include "simulation.h"
#include "aero.h"
#include "anomaly.h"

namespace
{
// Gusts and buffeting: smooth, never repeating, the same again in a replay. About -1..1.
float Rough(float t, unsigned seed)
{
    const float f = floorf(t), u = Smooth01(t - f);
    const unsigned k = (unsigned)(int)f;
    return 2.0f * LerpF(Hash01(k * 7919u + seed * 104729u), Hash01((k + 1u) * 7919u + seed * 104729u), u) - 1.0f;
}
float Gusts(float t, unsigned seed) { return 0.62f * Rough(t * 1.7f, seed) + 0.38f * Rough(t * 4.6f, seed + 31u); }

// A motor on a hinge: it speeds up, runs at its limit and stops without overshooting.
void Drive(float &at, float &speed, float goal, float stiff, float fastest, float dt)
{
    speed += (stiff * stiff * (goal - at) - 2.0f * stiff * speed) * dt;
    speed = ClampF(speed, -fastest, fastest);
    at += speed * dt;
}

// One surface after the other goes both ways: the check before the launch and after staging.
float Check(float t, float each, float size)
{
    if (t <= 0.0f || t >= each) return 0.0f;
    return size * sinf(2.0f * MY_PI * t / each);
}

void GridFins(Simulation &s, float dt)
{
    if (s.boosterCrashed) return;
    float goal[3] = {0.0f, 0.0f, 0.0f};
    if (!s.launched)
    {
        if (s.counting) for (int i = 0; i < 3; ++i) goal[i] = Check(COUNTDOWN - s.countdown - 0.6f - 0.45f * i, 1.7f, 0.42f);
    }
    else if (s.separated && !s.boosterCaught && !s.boosterCatching && !s.boosterSplashed)
    {
        const float q = aero::Now(s, aero::BOOSTER).q, work = Smooth01(q / 2500.0f), since = s.missionTime - s.stagingTime, t = s.missionTime;
        const bool falling = s.boosterVelocity < 0.0f;
        // The middle fin is the only one that tips it towards the tower or away from it. It sits to one side of
        // the hull, so it also rolls it: the outer two turn half as far the other way to stop that.
        const float tip = 0.70f * s.gridFinDeflection + work * 0.20f * Gusts(t, 1u);
        const float roll = -0.5f * tip + work * 0.24f * Gusts(t, 2u), yaw = work * 0.28f * Gusts(t, 3u);
        // Close to the speed of sound the air tears at them.
        const float shiver = falling ? 0.030f * work * Rough(t * 17.0f, 4u) : 0.0f;
        goal[0] = roll + yaw + shiver;
        goal[1] = tip - shiver;
        goal[2] = roll - yaw + shiver;
        for (int i = 0; i < 3; ++i) goal[i] = s.gridFinDeploy * ClampF(goal[i] + (1.0f - work) * Check(since - 1.3f - 0.30f * i, 1.5f, 0.38f), -0.72f, 0.72f);
        if (s.anomalyActive && s.anomaly == ANOM_GRID_FINS)      // stuck where they are, they only shake
            for (int i = 0; i < 3; ++i) goal[i] = s.gridFin[i] + 0.4f * shiver;
    }
    for (int i = 0; i < 3; ++i) Drive(s.gridFin[i], s.gridFinSpeed[i], goal[i], 21.0f, 3.4f, dt);
}

void Flaps(Simulation &s, float dt)
{
    if (s.shipCrashed) return;
    float goal[4], fastest = 1.5f;
    for (float &g : goal) g = FLAP_STOWED;
    const float t = s.missionTime;
    if (!s.launched)
    {
        if (s.counting) for (int i = 0; i < 4; ++i) goal[i] += 0.5f * fabsf(Check(COUNTDOWN - s.countdown - 0.8f - 0.40f * i, 3.4f, 1.0f));
    }
    else if (!s.separated)
    {
        const float q = aero::Now(s, aero::STACK).q;
        for (int i = 0; i < 4; ++i) goal[i] += 0.022f * Smooth01(q / 15000.0f) * Rough(t * 9.0f, 20u + i);
    }
    else if (!s.shipCaught && !s.shipCatching && !s.shipSplashed && !s.luna)
    {
        const float q = aero::Now(s, aero::SHIP).q, work = Smooth01(q / 500.0f), lying = Smooth01((fabsf(s.shipPitch) - 0.55f) / 0.5f);
        const float way = s.shipPitch < 0.0f ? -1.0f : 1.0f, off = way * (s.shipPitchTarget - s.shipPitch), turn = way * s.shipOmega;
        const bool swinging = off < -0.5f && lying > 0.0f, home = s.shipEntry == 2;
        if (swinging || (home && lying > 0.02f))
        {
            // The flip: nose flaps out to catch the air, tail flaps in to let go of it.
            goal[0] = goal[1] = LerpF(FLAP_TUCKED, 1.36f, lying);
            goal[2] = goal[3] = LerpF(FLAP_TUCKED, 0.04f, lying);
            fastest = 3.2f;
        }
        else if (home)
        {
            // Upright above the arms they are only in the way of the wind.
            for (int i = 0; i < 4; ++i) goal[i] = FLAP_TUCKED + 0.05f * work * Gusts(t, 10u + i);
            fastest = 2.2f;
        }
        else if (lying > 0.0f)
        {
            // Like a skydiver with arms and legs. More area at the tail pushes the nose down, more on one side rolls it.
            const float nose = ClampF(1.5f * off - 0.9f * turn + 0.5f * (fabsf(s.shipPitch) - BELLY_PITCH), -0.45f, 0.45f) + 0.15f * Gusts(t, 5u);
            const float roll = 0.19f * Gusts(t, 6u) + ClampF(0.35f * s.shipRollSpeed, -0.3f, 0.3f), yaw = 0.09f * Gusts(t, 7u);
            const float shake = 0.022f * Smooth01(q / 9000.0f);
            for (int i = 0; i < 4; ++i)
            {
                const float side = (i & 1) ? -1.0f : 1.0f, tail = i < 2 ? 1.0f : -1.0f;
                const float order = FLAP_BELLY - tail * nose + side * (roll + tail * yaw) + shake * Rough(t * 15.0f, 24u + i);
                goal[i] = LerpF(FLAP_STOWED, ClampF(order, 0.02f, 1.36f), work * lying);
            }
        }
    }
    for (int i = 0; i < 4; ++i) Drive(s.flap[i], s.flapSpeed[i], goal[i], 13.0f, fastest, dt);
}
}

void MoveSurfaces(Simulation &s, float dt)
{
    if (dt <= 0.0f) return;
    s.shipRollSpeed = ClampF((s.shipRoll - s.shipRollWas) / dt, -1.0f, 1.0f);
    s.shipRollWas = s.shipRoll;
    const int steps = std::min((int)ceilf(dt / 0.02f), 5);
    const float h = std::min(dt / steps, 0.02f);
    for (int i = 0; i < steps; ++i) { GridFins(s, h); Flaps(s, h); }
}
