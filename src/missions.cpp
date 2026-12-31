// The high-altitude test, the static fire and the space telescope (see missions.h).

#include "missions.h"
#include "aero.h"
#include "anomaly.h"
#include "config.h"
#include "util.h"

// ------------------------------------------------------------------ the high-altitude test
void BeginHop(Simulation &s)
{
    // Super Heavy has the day off. For everything that asks, it is home.
    s.separated = s.boosterCaught = true;
    s.boosterPhase = CAUGHT;
    s.boosterY = 0.0f;
    s.boosterMissed = true;             // nobody pays for a catch that never was
    s.shipX = HOP_STAND_X;
    s.shipY = HOP_STAND_TOP;
    s.shipFuel = 62.0f;
    s.shipLandEngines = 3;
    s.shipDivert = true;                // no arms today: down to the ground
    s.shipTargetX = HOP_PAD_X;
    s.hopStep = 0;
}

bool HopRises(const Simulation &s) { return TestHop(s) && s.hopStep < 2 && s.autoEntry; }

void UpdateHop(Simulation &s, float dt)
{
    const float g = s.gravity, full = ShipMaxAccel(s, s.shipFuel) * (s.shipDeadEngines ? 0.80f : 1.0f), room = HOP_TOP - s.shipY;
    // One engine after the other goes off as it gets lighter and the end of the way comes nearer.
    int engines = s.shipY < 0.42f * HOP_TOP ? 3 : (s.shipY < 0.76f * HOP_TOP ? 2 : 1);
    while (engines < 3 && full * engines / 3.0f < 1.10f * g) ++engines;
    if (engines < s.shipLandEngines) { s.shipLandEngines = engines; s.shipEngineT = 0.0f; }
    s.shipEngineT += dt;

    const float most = full * s.shipLandEngines / 3.0f, cruise = 30.0f * sqrtf(g / 9.81f), brake = 0.30f * g;
    const float goal = room < 7.0f ? 0.35f * room : std::min(cruise, sqrtf(2.0f * brake * room));
    const aero::Load air = aero::On(aero::SHIP, s.planet, ShipKg(s), s.shipY, s.shipVX, s.shipVelocity, s.shipPitch);
    const float want = ClampF(1.4f * (goal - s.shipVelocity) - (goal < cruise && room >= 7.0f ? brake : 0.0f), -0.8f * g, 0.42f * g);
    float throttle = ClampF((g + want - air.ay) / most, 0.0f, 1.0f);
    if (s.shipFuel <= 0.0f || s.shipEngineCutoff) throttle = 0.0f;

    // It drifts over until it hangs right above the circle.
    const float over = LerpF(HOP_STAND_X, HOP_PAD_X, Smooth01((s.shipY - 60.0f) / 500.0f)), steer = AssistSteer(s.shipX - over, s.shipVX, s.shipY, s.missionTime, WindOf(s));
    const float lean = s.shipY < HOP_STAND_TOP + 6.0f ? 0.0f : ClampF(0.022f * steer, -0.10f, 0.10f);
    s.shipPitch += (lean - s.shipPitch) * std::min(2.0f * dt, 1.0f);
    s.shipPitchTarget = s.shipPitch;
    s.shipOmega = 0.0f; s.swingT = 99.0f; s.swingGoal = s.shipPitch;
    if (s.shipY > HOP_STAND_TOP + 3.0f) UpdateLateral(s.shipX, s.shipVX, s.shipY, s.missionTime, WindOf(s), steer + 0.08f * s.shipVX, dt);

    s.shipThrottleActual = throttle;
    const float acc = throttle * most * cosf(s.shipPitch) - g + air.ay;
    s.shipG = (acc + g) / 9.81f;
    s.shipFuel = std::max(s.shipFuel - 1.5f * ShipBurn(s) * throttle * s.shipLandEngines / 3.0f * dt, 0.0f);
    s.shipVelocity += acc * dt;
    s.shipY += s.shipVelocity * dt;
    if (s.shipY < HOP_STAND_TOP) { s.shipY = HOP_STAND_TOP; s.shipVelocity = std::max(s.shipVelocity, 0.0f); }
    if (s.shipY > HOP_STAND_TOP + 2.0f && s.hopStep == 0) s.hopStep = 1;

    if (s.hopStep == 1 && room < 7.0f) s.hopT += dt;        // it hangs on its last engine
    if (s.hopT > 5.0f || throttle <= 0.0f)
    {
        s.hopStep = 2;
        s.shipSeco = true;
        s.shipLandEngines = 3; s.shipBurnV = 0.0f;
        s.shipThrottleActual = 0.0f;
    }
}

// ------------------------------------------------------------------ the static fire
float FireGoal(float t)
{
    struct Step { float t, thrust; };
    static const Step PLAN[] = {{0.0f, 0.50f}, {2.6f, 0.50f}, {4.2f, 0.75f}, {6.2f, 0.75f}, {7.4f, 0.42f}, {9.0f, 0.42f}, {11.2f, 0.96f}, {FIRE_TIME, 0.96f}};
    if (t <= PLAN[0].t) return PLAN[0].thrust;
    for (size_t i = 0; i + 1 < sizeof(PLAN) / sizeof(PLAN[0]); ++i)
        if (t < PLAN[i + 1].t) return LerpF(PLAN[i].thrust, PLAN[i + 1].thrust, Smooth01((t - PLAN[i].t) / (PLAN[i + 1].t - PLAN[i].t)));
    return PLAN[sizeof(PLAN) / sizeof(PLAN[0]) - 1].thrust;
}

void UpdateFire(Simulation &s, float dt)
{
    if (!s.counting)
    {
        s.boosterThrottle = std::max(s.boosterThrottle - 3.2f * dt, 0.0f);
        if (s.fireDone) s.fireT += dt;
        return;
    }
    s.countdown -= dt;
    s.fireT = -s.countdown;
    if (s.fireT < -3.0f) { s.boosterThrottle = 0.0f; return; }
    if (s.fireT < 0.0f)         // they light in groups; the rest is up to whoever holds the lever
    {
        s.boosterThrottle = 0.5f * ClampF((s.fireT + 3.0f) / 2.4f, 0.0f, 1.0f);
        s.boosterThrottleCmd = std::max(s.boosterThrottleCmd, 0.5f);
        return;
    }
    // Turbopumps need a moment to follow, and 33 of them are never quite still.
    const float order = ClampF(s.boosterThrottleCmd, 0.0f, 1.0f) + 0.012f * sinf(7.3f * s.fireT) + 0.008f * sinf(17.0f * s.fireT + 1.0f);
    s.boosterThrottle = ClampF(s.boosterThrottle + (order - s.boosterThrottle) * std::min(5.5f * dt, 1.0f), 0.08f, 1.0f);
    s.boosterFuel = std::max(s.boosterFuel - 0.8f * BoosterBurn(s) * s.boosterThrottle * dt, 0.0f);
    const float off = fabsf(s.boosterThrottle - FireGoal(s.fireT));
    if (s.fireT > 0.4f) (off <= FIRE_BAND ? s.fireIn : s.fireOut) += dt;
    // Far off for too long, and the computer has seen enough.
    s.fireBad = off > 0.24f ? s.fireBad + dt : std::max(s.fireBad - 2.0f * dt, 0.0f);
    s.fireStopped = s.fireBad > 1.5f;
    if (s.fireT < FIRE_TIME && !s.fireStopped) return;
    s.fireDone = true;
    s.counting = false;
    s.boosterCutoffEvent = true;
}

int FirePoints(const Simulation &s)
{
    const float all = std::max(s.fireIn + s.fireOut, FIRE_TIME - 0.4f);     // stopped early, what is missing counts as missed
    return (int)(100.0f * ClampF(s.fireIn / all, 0.0f, 1.0f) + 0.5f);
}

void FireThrottle(Simulation &s, float change, float trigger, float dt)
{
    if (trigger > 0.02f) s.fireLever = true;                    // from now on the trigger is the lever
    if (s.fireLever && change == 0.0f)
    {
        const float to = 0.20f + 0.80f * ClampF(trigger, 0.0f, 1.0f);
        s.boosterThrottleCmd += (to - s.boosterThrottleCmd) * std::min(9.0f * dt, 1.0f);
    }
    else if (change != 0.0f) { s.fireLever = false; s.boosterThrottleCmd = ClampF(s.boosterThrottleCmd + 0.42f * change * dt, 0.0f, 1.0f); }
}

// ------------------------------------------------------------------ the space telescope
float ScopeAge(const Simulation &s) { return ScopeMission(s) && s.deployTime >= 0.0f ? s.missionTime - s.deployTime : -1.0f; }
bool ScopeOver(const Simulation &s) { return ScopeAge(s) > SCOPE_TIME; }

void UpdateScopeBay(Simulation &s, float dt)
{
    const bool stuck = s.shipAnomaly == SHIP_ANOM_DOOR && s.shipAnomalyActive;
    if (stuck) { s.doorOpen = std::min(s.doorOpen + 0.2f * dt, 0.10f + 0.02f * sinf(s.orbitT * 9.0f) * ClampF(3.0f - s.orbitT, 0.0f, 1.0f)); return; }
    const float open = ScopeAge(s) > SCOPE_FREE + 5.0f ? 0.0f : 1.0f;
    s.doorOpen += ClampF(open - s.doorOpen, -0.22f * dt, 0.22f * dt);
    if (s.deployTime < 0.0f && s.doorOpen > 0.99f) s.deployTime = s.missionTime + 0.6f;
}
