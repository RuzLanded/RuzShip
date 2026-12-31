// Starship and Super Heavy flying as one: liftoff, gravity turn, hot-staging.
//
// A rigid body in the X/Y plane. Thrust stays the same while the tanks empty, so it pulls
// harder and harder; the hull only turns as fast as the gimballed engines can swing it,
// against wind, uneven thrust and the air (see aero.h), which acts ahead of the centre of mass
// and wants to turn it over. The guidance flies a pitch program and eases off the engines
// where the air pushes hardest. In free flight the player does all that.

#include "config.h"
#include "util.h"
#include "simulation.h"
#include "aero.h"
#include "nozzle.h"
#include "anomaly.h"
#include "orbit.h"
#include "free_flight.h"

float StackMass(const Simulation &s)      // 1 = full tanks
{
    if (!s.vehicle.own) return 1.0f - STACK_BURN * (100.0f - s.boosterFuel);
    // 46 parts propellant below, 10 hull below, 44 Starship.
    return STACK_BURN * s.boosterFuel * s.vehicle.tankB + 0.10f * s.vehicle.dryB + 0.44f * ShipWeight(s, 100.0f);
}

static void CommitSeparation(Simulation &s)
{
    s.separated = true;
    s.hotStageActive = false;
    // The push acts along the hull; both keep the speed the stack had. The ship
    // position was carried along during the ascent.
    const float side = cosf(s.boosterOut.lean), sn = sinf(s.boosterRotation) * side, cs = cosf(s.boosterRotation) * side;
    s.shipOut.vz += 1.65f * sinf(s.boosterOut.lean); s.boosterOut.vz -= 0.95f * sinf(s.boosterOut.lean);
    s.shipY = StackedShipY(s);
    s.shipVelocity = s.stackVelocity + 1.65f * cs;
    s.shipVX = s.boosterVX + 1.65f * sn;
    s.boosterY = s.stackY;
    s.boosterVelocity = s.stackVelocity - 0.95f * cs;
    s.boosterVX -= 0.95f * sn;
    s.boosterOmega = 0.0f;
    s.boosterGimbal = 0.0f;
    s.stagingGap = 0.0f;
    s.separationTime = 0.0f;
    s.boosterPhase = COASTING;
    s.shipThrottle = 1.0f;
    s.shipThrottleActual = 0.0f;

    s.separationEvent = true;
    s.stagingTime = s.missionTime;

    // The flip, boostback and realignment take fifteen to twenty seconds. Staged so
    // low that there is no time for that, the booster stays upright and goes
    // straight to its landing burn (it is still right above the pad).
    const float v = s.boosterVelocity;
    const float fall = (v + sqrtf(std::max(0.0f, v * v + 2.0f * s.gravity * s.boosterY))) / s.gravity;
    s.boosterDirectReturn = fall < BOOSTER_MIN_RETURN_TIME;
    BeginOrbitFlight(s);
    if (!FreeMission(s)) return;

    BeginFreeShip(s);
    s.boosterManual = false;            // it finds its own way home
    // Too far out, or with too little left: it puts itself down softly in the sea instead.
    const float reach = s.boosterX + s.boosterVX * fall, turn = fabsf(s.boosterVX) + fabsf(reach) / std::max(fall, 1.0f);
    const float can = std::max(s.boosterFuel - 24.0f, 0.0f) / (2.5f * BoosterBurn(s)) * BoosterPower(s);
    if (turn > can || turn > 0.9f * BOOSTBACK_ACCEL * BoosterPower(s) / BOOSTER_THRUST * 24.0f || fabsf(s.boosterRotation) > 1.2f)
    {
        s.boosterDivert = s.boosterReaimed = true;
        s.divertTime = s.missionTime;
        s.boosterTargetX = std::max(reach, DIVERT_X);
        s.boosterDirectReturn = true;
    }
}

// Both are lost at once.
static void LoseStack(Simulation &s, float shipY)
{
    s.separated = true;
    s.hotStageActive = false;
    s.shipY = shipY;
    s.boosterY = s.stackY;
    s.shipVelocity = s.boosterVelocity = s.stackVelocity;
    s.shipVX = s.boosterVX;
    s.shipThrottleActual = s.boosterThrottle = 0.0f;
    s.shipCrashed = s.boosterCrashed = true;
    s.boosterPhase = DESTROYED;
    s.shipExplodeEvent = s.boosterExplodeEvent = true;
}

void UpdateStack(Simulation &s, float dt)
{
    const bool free = FreeMission(s), ok = !s.boosterEngineCutoff && s.boosterFuel > 0.0f;
    const float high = std::max(s.stackY, 0.0f);
    const aero::Load air = aero::Now(s, aero::STACK);

    float boosterThrottle = 0.0f;
    if (ok)
    {
        // Full thrust, less where the air presses hardest.
        const float squeeze = 0.22f * Smooth01((air.q - 45000.0f) / 45000.0f);
        boosterThrottle = (s.boosterManual || free) ? s.boosterThrottleCmd : ClampF(0.9f + 0.1f * s.missionTime, 0.9f, 1.0f) - squeeze;
        if (s.handThrottle >= 0.0f) boosterThrottle = s.handThrottle;
    }

    // Booster autopilot: hot-stage on its own once the tanks are down to
    // what the boostback and landing burn need. Staging any later leaves
    // Super Heavy without the fuel to come back. T still stages earlier,
    // and manual booster control (B) leaves the call to the player.
    if (!s.hotStageActive && s.handStage != HAND_WAIT && ((ShortHop(s) && s.stackVelocity > 36.0f * s.gravity) || (!free && !s.boosterManual && s.boosterFuel <= StagingFuel(s)) || (free && s.boosterFuel <= 4.0f)))
    {
        Separate(s);
        s.autoStaged = s.hotStageActive;
    }

    float shipThrottle = 0.0f;
    if (s.hotStageActive)
    {
        const float before = s.hotStageTimer;
        s.hotStageTimer += dt;
        // Ignition overlap: ship lights at T+0.15 s, booster shuts down
        // at T+1.0 s, and separation occurs at T+1.65 s.
        if (s.hotStageTimer >= 0.15f && s.hotStageTimer < 1.65f &&
            s.shipFuel > 0.0f && !s.shipEngineCutoff)
            shipThrottle = 0.82f;

        if (s.hotStageTimer >= 1.0f)
        {
            boosterThrottle = 0.0f;
            // Exactly once, on the step that crosses the cutoff time: the main
            // loop clears the flag every frame, so setting it on every step
            // restarted the sound over and over.
            if (before < 1.0f) s.boosterCutoffEvent = true;
        }

        if (s.hotStageTimer >= 1.65f) CommitSeparation(s);
    }

    s.boosterThrottle = boosterThrottle;
    s.shipThrottleActual = shipThrottle;

    // The same thrust moves less and less mass.
    const float mass = StackMass(s);
    // The bells push harder the less air there is in front of them.
    const float effectiveThrust = boosterThrottle * STACK_LIFT * s.vehicle.thrustB / mass * (1.0f - DeadEngines(s, 33) / 33.0f) * nozzle::Gain(aero::At(s.planet, high).press) + shipThrottle * ShipMaxAccel(s, 100.0f);
    const float side = cosf(s.boosterOut.lean), sn = sinf(s.boosterRotation) * side, cs = cosf(s.boosterRotation) * side;
    s.boosterOut.push = effectiveThrust;

    // ---- Attitude
    if (!s.separated)
    {
        const float power = 0.02f + 0.36f * std::min(effectiveThrust / STACK_LIFT, 1.5f);
        float turn;
        const bool clear = s.missionTime > 1.5f && s.stackY > 4.0f;          // off the mount first
        if (free) turn = clear ? SteerCommand(s, s.boosterRotation, s.boosterOmega, PathAngle(s), power, 0.22f) : 0.0f;
        else
        {
            // Gravity turn: lean over slowly after clearing the tower, so the stack
            // picks up speed downrange and the booster really has to fly back.
            const float want = ASCENT_TILT * Smooth01((s.missionTime - 7.0f) / 26.0f);
            turn = ClampF((2.6f * (want - s.boosterRotation) - 3.0f * s.boosterOmega - air.spin) / power, -1.0f, 1.0f);
        }
        // Dead engines on one side push it over, and so does the air.
        float uneven = 0.0f;
        for (int e = 13; e < 33; ++e) if ((s.deadEngines >> e) & 1ull) uneven += cosf(2.0f * MY_PI * (e - 13) / 20.0f);
        const float moment = 0.006f * uneven * effectiveThrust / STACK_LIFT * mass + air.spin - air.damp * s.boosterOmega;
        s.boosterOmega += (turn * power + moment) * dt;
        if (!clear) s.boosterOmega = 0.0f;
        s.boosterRotation += (s.boosterOmega - s.boosterVX / ((float)PlanetRadius(s.planet) + high)) * dt;
        s.boosterGimbal = boosterThrottle > 0.02f ? turn : 0.0f;
        s.shipAoA = air.alpha;
        if (free) s.boosterRotation = WrapAngle(s.boosterRotation);
    }

    // ---- Forces, on a round planet
    const float r = (float)PlanetRadius(s.planet) + high, fall = s.gravity * ((float)PlanetRadius(s.planet) / r) * ((float)PlanetRadius(s.planet) / r);
    const float acc = effectiveThrust * cs - fall + s.boosterVX * s.boosterVX / r + air.ay;
    const float accX = effectiveThrust * sn - s.boosterVX * s.stackVelocity / r + air.ax;
    s.shipG = s.boosterG = sqrtf(powf(effectiveThrust + air.along, 2.0f) + air.across * air.across) / 9.81f;

    if (s.stackVelocity > 0.0f && air.q > s.maxQ) { s.maxQ = air.q; s.maxQTime = s.missionTime; }

    s.boosterFuel = ClampF(s.boosterFuel - 0.8f * BoosterBurn(s) * boosterThrottle * dt, 0.0f, 100.0f);
    if (shipThrottle > 0.0f) s.shipFuel = ClampF(s.shipFuel - 0.55f * ShipBurn(s) * shipThrottle * dt, 0.0f, 100.0f);

    s.stackVelocity += acc * dt;
    s.stackY += s.stackVelocity * dt;
    s.boosterVX += accX * dt;
    s.boosterX += s.boosterVX * dt;
    if (s.separated)     // split this very step: the stages carry on by themselves
    {
        s.shipPitch = s.boosterRotation;
        s.shipX = s.boosterX + STACK_ARM * sn;
        return;
    }
    s.shipPitch = s.boosterRotation;
    s.shipX = s.boosterX + STACK_ARM * sinf(s.boosterRotation) * side;

    if (free)
    {
        // Apogee and perigee for the instruments, as if the engines stopped now.
        s.orbY = s.stackY; s.orbS = s.boosterX; s.orbVr = s.stackVelocity; s.orbVt = s.boosterVX;
        double top, low;
        OrbitApsides(s, top, low);
        s.orbitHigh = (float)std::min(top, 1e6); s.orbitLow = (float)std::max(low, -PlanetRadius(s.planet));
        // Thirty metres... a hull this long snaps when it is pushed sideways too hard.
        s.hullDamage = std::max(s.hullDamage - 0.15f * dt, 0.0f) + std::max(fabsf(air.across) - 2.6f, 0.0f) * 0.20f * dt;
        if (s.hullDamage >= 1.0f) { LoseStack(s, StackedShipY(s)); return; }
    }

    // The engine end is the lowest point as long as it is anywhere near upright.
    const float centre = s.stackY + 0.5f * BOOSTER_HEIGHT, reach = 0.5f * BOOSTER_HEIGHT * fabsf(cosf(s.boosterRotation)) + BOOSTER_RADIUS * fabsf(sinf(s.boosterRotation));
    const float floor = GroundAt(s.boosterX, s.planet);
    const bool leaning = fabsf(s.boosterRotation) > 0.35f;
    if (leaning ? centre - reach <= floor || StackedShipY(s) <= floor : s.stackY <= floor)
    {
        // A stack that falls back onto the pad is lost; only a gentle
        // settle (engines throttled down right after ignition) survives.
        const bool hardImpact = s.stackVelocity < -MAX_BOOSTER_TOUCHDOWN_SPEED || floor < 0.0f || leaning;

        s.stackY = std::max(s.stackY, floor);
        if (s.stackVelocity < 0.0f) s.stackVelocity = 0.0f;
        s.boosterVX = 0.0f;
        if (hardImpact)
        {
            LoseStack(s, floor);
            s.shipVelocity = s.boosterVelocity = 0.0f;
        }
    }
}
