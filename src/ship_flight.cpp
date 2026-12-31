// Starship flight physics: belly-flop, flip, autoland, tower catch.

#include "config.h"
#include "util.h"
#include "simulation.h"
#include "aero.h"
#include "orbit.h"
#include "free_flight.h"
#include "moon.h"
#include "mars.h"
#include "approach.h"
#include "missions.h"

// What the air does to the ship at the given attitude. The gusts are added in UpdateLateral.
static aero::Load ShipAir(const Simulation &s, float y, float vx, float vy, float pitch)
{
    return aero::On(aero::SHIP, s.planet, ShipKg(s), y, vx, vy, pitch);
}

// A dead engine leaves the other two to share the work, throttled up.
static float LandingAccel(const Simulation &s)
{
    return ShipMaxAccel(s, s.shipFuel) * (s.shipDeadEngines ? 0.80f : 1.0f);
}

// Slide towards the place it is going to. Close in this is the usual assist; far off it
// picks the fastest approach that can still be stopped.
static float SteerHome(const Simulation &s)
{
    const bool landing = s.shipAutoland && s.shipEntry == 2, low = s.shipEntry == 1 && s.shipY < 700.0f;
    const float off = s.shipX - s.shipTargetX + (low ? FLIP_DRIFT : 0.0f);
    if (fabsf(off) < 12.0f && (landing || low))        // there is not much time left: firmly to the middle
        return ClampF(-0.7f * WindAccel(s.missionTime, s.shipY, WindOf(s)) - (landing ? 1.5f : 0.6f) * off - (landing ? 2.2f : 1.6f) * s.shipVX, -5.0f, 5.0f);
    if (fabsf(off) < 12.0f) return AssistSteer(off, s.shipVX, s.shipY, s.missionTime, WindOf(s));
    const float speed = std::min(sqrtf(2.0f * 1.9f * (fabsf(off) - 8.0f)) + 1.0f, 60.0f);
    return ClampF(1.2f * ((off > 0.0f ? -speed : speed) - s.shipVX), -5.0f, 5.0f);
}

// Thick air to glide in, and the computer flying: it does not come straight down.
static bool Glides(const Simulation &s) { return AirOf(s) > 0.5f && s.autoEntry && s.shipEntry <= 1 && s.challenge != CHALLENGE_SHIP && !MarsScene(s); }

// The way in: a straight sloping line that bends upright just above the place where it flips.
// Falling flat it slides forwards almost for free; nose up a little it brakes that again.
static float GlideHome(const Simulation &s, float drag)
{
    const float off = s.shipX - s.shipTargetX + FLIP_DRIFT, fall = std::max(-s.shipVelocity, 0.0f);
    if (s.shipVelocity >= 0.0f || s.shipY > GLIDE_TOP)      // still up there: over to where that line begins
    {
        const float far = off + (s.shipDivert || s.orbitDone ? GLIDE_FAR : SWOOP_FAR + (s.swoop ? SwoopLength(s.swoopSize) : 0.0f)), speed = std::min(sqrtf(2.0f * 1.9f * std::max(fabsf(far) - 8.0f, 0.0f)) + 1.0f, 60.0f);
        if (fabsf(far) < 12.0f) return AssistSteer(far, s.shipVX, s.shipY, s.missionTime, WindOf(s));
        return ClampF(1.2f * ((far > 0.0f ? -speed : speed) - s.shipVX), -5.0f, 5.0f);
    }
    const float bend = 1.6f, from = 170.0f, h = std::max(s.shipY - 45.0f, 6.0f);
    if (s.swoop && s.shipY > SWOOP_LOW)
    {
        // Round the turn over the sea: nose down and fast at first, slower all the way to the arms.
        const float speed = aero::Terminal(aero::SHIP, s.planet, s.gravity, ShipKg(s), s.shipY), steep = -SWOOP_BEND * off / h;
        const float along = ClampF(steep * speed, -SWOOP_SPEED, SWOOP_SPEED), calm = 1.0f - Smooth01((fall - 1.6f * speed) / speed);
        const float slowing = fabsf(along) < SWOOP_SPEED ? -steep * (SWOOP_BEND - 1.0f) * speed * speed / h : 0.0f;
        return ClampF(calm * (slowing + 0.7f * (along - s.shipVX)) - 0.5f * WindAccel(s.missionTime, s.shipY, WindOf(s)), -6.0f, 6.0f);
    }
    const float slope = ClampF(h > from ? off / (h - from * (1.0f - 1.0f / bend)) : bend * off / h, -0.42f, 0.42f);
    float turn = -slope * (s.gravity - drag);                           // keeping the direction while the speed changes
    if (h <= from) turn += slope * (bend - 1.0f) * fall * fall / h;
    const float push = turn + 0.9f * (-slope * fall - s.shipVX) - 0.7f * WindAccel(s.missionTime, s.shipY, WindOf(s));
    return LerpF(SteerHome(s), ClampF(push / 1.35f, -5.0f, 5.0f), Smooth01((s.shipY - 85.0f) / 60.0f));
}

// Coming in from the land with room to spare: past the tower and round over the sea.
static void MaySwoop(Simulation &s)
{
    if (!Glides(s) || s.swoop || s.shipDivert || s.shipRemote || !s.lateralAssist || s.shipEntry != 1 || s.shipVelocity > -4.0f || s.shipY > 3000.0f || s.shipX > -50.0f || s.shipX < -420.0f) return;
    // Falling fast through thin air it has nothing to glide on yet: that begins lower down.
    const float room = (0.70f * (std::min(s.shipY, s.shipVelocity < -100.0f ? 850.0f : 1300.0f) - 45.0f) + s.shipX) / SwoopLength(1.0f);
    if (room < 0.95f) return;
    s.swoop = true;
    s.swoopSize = std::min(room, 1.6f);
    s.shipX -= SwoopLength(s.swoopSize);
}
// It leans over until the lift on its belly pulls it round.
static void Lean(Simulation &s, float lift, float dt)
{
    float want = 0.0f;
    if (s.swoop && s.shipPitch > 0.6f)
    {
        const float soon = TrackAt(s.shipX + 0.45f * s.shipVX, s.swoopSize).bend;            // it takes a moment to roll
        want = ClampF(atanf(s.shipVX * s.shipVX * soon / std::max(lift, 5.0f)), -1.05f, 1.05f) * Smooth01((s.shipPitch - 0.6f) / 0.5f);
    }
    s.shipBank += ClampF(want - s.shipBank, -1.0f, 1.0f) * std::min(3.0f * dt, 1.0f);
}

// Down offshore: it stands for a moment, falls over, and bursts or sinks.
static void AfterShipSplash(Simulation &s, float dt)
{
    const bool sea = OverSea(s.planet, ShipGround(s, s.shipSplashX));
    const float surface = TestHop(s) ? ShipFloor(s, s.shipSplashX) : GroundAt(ShipGround(s, s.shipSplashX), s.planet), half = SHIP_HEIGHT * 0.5f, arm = sea ? 3.0f : half, flat = sea ? 0.35f : 1.06f;
    s.shipSplashT += dt;
    s.shipThrottleActual = s.shipVelocity = s.shipVX = 0.0f;
    s.shipHeat *= expf(-0.9f * dt);
    s.shipG = 1.0f;
    if (MarsMission(s) && s.realm == REALM_MARS)        // on its legs
    {
        s.shipPitch = s.shipPitchTarget = s.shipPitch * expf(-3.0f * dt);
        s.shipY = ShipFloor(s, s.shipX) - 0.07f * expf(-2.2f * s.shipSplashT) * sinf(7.0f * s.shipSplashT);       // they give a little
        return;
    }
    if ((FreeMission(s) || TestHop(s)) && !sea)             // set down by hand on level ground, it stays standing
    {
        s.shipPitch = s.shipPitchTarget = s.shipPitch * expf(-2.0f * dt);
        s.shipY = surface;
        return;
    }
    const float fall = std::max(s.shipSplashT - 2.0f, 0.0f), swing = 0.045f * expf(sqrtf(0.12f * s.gravity) * fall);
    const bool before = s.shipPitch < 1.55f;
    s.shipPitch = s.shipPitchTarget = std::min(fall > 0.0f ? swing : s.shipPitch + (0.045f - s.shipPitch) * std::min(2.0f * dt, 1.0f), 1.55f);
    const bool lying = s.shipPitch >= 1.55f;
    if (lying && before)
    {
        s.shipSplashT = 100.0f;
        if (!sea || Hash01(s.anomalySeed + 91u) < 0.6f) { s.shipCrashed = s.shipExplodeEvent = true; }
    }
    const float afloat = lying ? s.shipSplashT - 100.0f : 0.0f, sunk = lying ? 1.0f : Smooth01(s.shipSplashT / 2.2f);
    float centre = surface + LerpF(half, arm, sunk) * cosf(s.shipPitch) + flat * sinf(s.shipPitch);
    if (lying && !s.shipCrashed) centre += 0.16f * sinf(afloat * 1.1f) * Smooth01(afloat) - 3.0f * Smooth01((afloat - 7.0f) / 7.0f);
    s.shipX = s.shipSplashX + arm * sinf(s.shipPitch);
    s.shipY = centre - half;
    if (afloat > 14.0f) s.shipCrashed = true;
}

// Fifty metres of steel turn with momentum. Thrown upright, or over onto the belly, the hull
// swings past the mark and comes back; once that has died away it is held tightly.
static void SwingHull(float &pitch, float &omega, float target, float since, float damp, float dt)
{
    const bool flip = target < 0.7f;
    const float calm = Smooth01((since - (flip ? 1.35f : 2.6f)) / 0.7f);
    const float stiff = LerpF(flip ? 2.8f : 1.7f, 4.4f, calm), brake = LerpF(flip ? damp : 0.60f, 0.95f, calm);
    omega = ClampF(omega + (stiff * stiff * (target - pitch) - 2.0f * brake * stiff * omega) * dt, -2.8f, 2.8f);
    pitch += omega * dt;
}

// Down to the arms: engines just holding the speed until it takes SLAM_POWER to stop in time,
// then that much until it stands still between them.
static float SlamThrottle(float y, float v, float full, float lean, float g, float targetY, bool &slam)
{
    const float h = std::max(y - targetY, 0.3f), fall = std::max(-v, 0.0f), aMax = full * lean, need = (fall * fall / (2.0f * h) + g) / aMax;
    if (!slam && need * lean >= SLAM_POWER) slam = true;
    if (!slam) return ClampF(0.97f * g / aMax, 0.0f, 1.0f);
    if (h < 1.2f && fall < 3.0f) return ClampF((g + 3.0f * (-ClampF(h * 2.6f, 0.9f, 3.2f) - v)) / aMax, 0.0f, 1.0f);
    return ClampF(need, 0.0f, 1.0f);
}

static float FlipMargin(const Simulation &s) { return LerpF(FLIP_MARGIN_SLOW, FLIP_MARGIN, Smooth01((-s.shipVelocity - 22.0f) / 40.0f)); }

// Where would the ship come to a stop if it started the flip right now?
// Runs the same pitch / drag / thrust model as UpdateShip forward in time:
// swing upright, light the engines on the way, hold the speed for a moment, brake.
// Returns the altitude where the descent is arrested (or far below everything if
// it comes down first). Because drag is included, this stays valid for a re-entry
// from any altitude and speed.
float PredictFlipStopAltitude(const Simulation &s)
{
    const float h = 0.02f;
    const float aFull = LandingAccel(s), fast = Smooth01((-s.shipVelocity - 22.0f) / 40.0f), aBurn = aFull * LerpF(SLAM_POWER, 0.85f, fast), hold = FLIP_HOLD + s.flipRoom;

    const float ground = std::min(ShipGoalY(s), 0.0f);
    float y = s.shipY;
    float v = s.shipVelocity, vx = s.shipVX;
    float pitch = s.shipPitch, omega = s.shipOmega, since = s.shipEntry == 2 ? s.swingT : 0.0f;

    for (int i = 0; i < 1500 && v < -0.5f; ++i)
    {
        SwingHull(pitch, omega, 0.0f, since, FLIP_DAMP, h);
        since += h;

        float thrust = (pitch < FLIP_LIGHT) ? (since < hold ? std::min(0.97f * s.gravity, aFull * cosf(pitch)) : aBurn * cosf(pitch)) : 0.0f;
        const aero::Load air = ShipAir(s, y, vx, v, pitch);
        float acc = thrust - s.gravity + air.ay;
        vx += (air.ax - 1.2f * vx * (pitch < FLIP_LIGHT ? 1.0f : 0.0f)) * h;        // the engines stop it sideways

        v += acc * h;
        y += v * h;
        if (y <= ground) return -1000.0f;
    }
    return y;
}

void UpdateShip(Simulation &s, float dt)
{
    if (s.shipCrashed || s.shipCaught)
    {
        s.shipThrottleActual = 0.0f;
        s.shipHeat *= expf(-0.9f * dt);
        return;
    }

    if (s.orbit == ORB_FREE) { UpdateFreeShip(s, dt); return; }
    if (MoonFlight(s)) { UpdateMoonFlight(s, dt); return; }
    if (MarsFlight(s)) { UpdateMarsFlight(s, dt); return; }
    if (s.orbit != ORB_NONE) { UpdateOrbit(s, dt); return; }
    if (s.shipSplashed) { AfterShipSplash(s, dt); return; }
    if (HopRises(s)) { UpdateHop(s, dt); return; }
    if (TestHop(s) && s.hopStep < 2) { s.hopStep = 2; s.shipThrottle = s.shipThrottleActual * s.shipLandEngines / 3.0f; s.shipLandEngines = 3; }      // taken over by hand on the way up

    // Catch animation: arms close, ship settles into the chopsticks.
    if (s.shipCatching)
    {
        s.shipThrottleActual = 0.0f;
        s.shipHeat *= expf(-0.9f * dt);
        s.shipCatchT += dt;

        float p = Smooth01(s.shipCatchT / 1.2f);
        s.shipY = LerpF(s.shipCatchStartY, CATCH_HEIGHT, p);
        s.shipX = LerpF(s.shipCatchStartX, 0.0f, p);
        s.shipVelocity = 0.0f;
        s.shipVX = 0.0f;

        if (s.shipCatchT >= 1.2f)
        {
            s.shipCatching = false;
            s.shipCaught = true;
            s.shipY = CATCH_HEIGHT;
            s.shipX = 0.0f;
        }
        return;
    }

    // ---- Re-entry: belly-flop, then a controlled flip to landing attitude ----
    // Automatic flight plan: shut the engines down (SECO) once the coast will
    // carry the ship to the target apogee, or when only the landing reserve is
    // left, and keep them off until the landing burn. Latched, so drag eating
    // into the apogee does not relight them. Manual re-entry (V) lifts it.
    const float goalY = ShipGoalY(s);
    if (!s.autoEntry || s.shipAutoland)
    {
        s.shipSeco = false;
    }
    else if (!s.shipSeco)
    {
        const float v = s.shipVelocity;
        const float apogee = s.shipY + ((v > 0.0f) ? v * v / (2.0f * s.gravity) : 0.0f);

        // Both vehicles use the same tower, so the booster has to be down
        // first. In low gravity it stays up for minutes: coast even longer.
        auto coastTime = [&](float y, float vy)
        {
            return (vy + sqrtf(std::max(0.0f, vy * vy + 2.0f * s.gravity * y))) / s.gravity;
        };
        const float floats = AirOf(s) > 0.5f ? 40.0f : 0.0f;        // it falls slowly on its belly, much longer than the booster
        const bool boosterFirst = s.boosterCaught || s.boosterCrashed ||
            floats + coastTime(s.shipY, v) > coastTime(s.boosterY, s.boosterVelocity + (s.boosterPhase < DESCENDING ? 26.0f : 0.0f)) + BOOSTER_CLEAR_TIME + 40.0f / s.gravity;   // the boostback lifts it a little

        if (s.shipFuel <= SHIP_LANDING_RESERVE ||
            (v > 0.0f && apogee >= (ShortHop(s) ? 0.0f : AirOf(s) > 0.5f ? SHIP_AIR_APOGEE * 9.81f / s.gravity : SHIP_TARGET_APOGEE) && boosterFirst))
            s.shipSeco = true;
    }

    if (s.autoEntry)
    {
        if (s.shipEntry == 0)
        {
            if (s.shipVelocity < -6.0f && s.shipY > BELLY_MIN_ALT)
            {
                s.shipEntry = 1;                    // go flat and air-brake
            }
            else if (s.shipVelocity < -1.0f && s.shipY <= BELLY_MIN_ALT)
            {
                s.shipEntry = 2;                    // too low for a belly-flop
                s.shipAutoland = true;
            }
        }
        else if (s.shipEntry == 1)
        {
            // Stay flat for as long as possible: the belly is by far the best
            // brake. Flip at the last moment that still leaves room for the
            // landing burn. Coming in fast through thin air the engines alone
            // could never stop the ship, so the prediction says nothing yet:
            // the air does the braking lower down. Only trust it once the
            // fall has settled near terminal velocity (or the ground is close).
            const float vBelly = aero::Terminal(aero::SHIP, s.planet, s.gravity, ShipKg(s), s.shipY);
            // Mars and the Moon have too little air to wait for: burn on time.
            const bool thickAir = AirOf(s) > 0.5f;
            bool settled = !thickAir || (s.shipY < ENTRY_END_ALT + 30.0f && (-s.shipVelocity) <= vBelly * 1.2f + 2.0f);

            const float stopAlt = s.handFlip == HAND_AUTO ? PredictFlipStopAltitude(s) : 0.0f;
            const float flipBy = goalY + FlipMargin(s);

            if (s.handFlip == HAND_GO || (s.handFlip == HAND_AUTO && stopAlt <= flipBy && (settled || s.shipY <= BELLY_MIN_ALT)))
            {
                s.shipEntry = 2;                    // flip now, then land
                s.shipAutoland = true;
            }
        }

        s.shipPitchTarget = (s.shipEntry == 1 && AirOf(s) > 0.0f) ? BELLY_PITCH : 0.0f;
    }

    // Sideways acceleration wanted. Falling flat the ship tilts its belly to slide
    // on the lift; under landing power it leans on the engines.
    MaySwoop(s);
    const float dragNow = ShipAir(s, s.shipY, s.shipVX, s.shipVelocity, s.shipPitch).ay, steer = s.shipSteer * ShipSide(s);
    Lean(s, dragNow, dt);
    float sideways = (fabsf(steer) > 0.01f) ? 5.0f * steer
                         : (s.lateralAssist || s.challenge == CHALLENGE_BOOSTER ? (Glides(s) ? GlideHome(s, dragNow) : SteerHome(s)) : (s.challengeOn && !s.autoEntry ? -0.9f * s.shipVX : 0.0f));
    if (s.handSteer > 0.0f)     // it only damps the drift and helps a little; the rest is up to the keys
        sideways = ClampF(4.4f * steer + (1.0f - s.handSteer) * SteerHome(s) - 1.1f * s.handSteer * s.shipVX, -6.0f, 6.0f);
    const bool gliding = s.shipPitch > 1.0f && s.shipVelocity < 0.0f;
    const bool burning = s.shipAutoland && s.shipThrottleActual > 0.05f, leaning = burning && fabsf(s.shipPitch) < 0.35f;
    if (s.autoEntry && s.shipEntry == 1 && gliding)
        s.shipPitchTarget = BELLY_PITCH + ClampF(sideways / std::max(dragNow, 3.0f) + 0.07f, s.swoop ? -0.26f : -0.16f, s.swoop ? 0.42f : 0.22f) + s.entryTrim;
    else if (s.autoEntry && s.shipEntry == 2 && leaning)
        s.shipPitchTarget = ClampF(sideways / (s.shipThrottleActual * LandingAccel(s)), -0.12f, 0.12f)
                            * ClampF((s.shipY - goalY) / 5.0f, 0.25f, 1.0f) * Smooth01((s.swingT - 1.2f) / 0.6f);      // first it swings
    // Pulling away from the booster it flies along its own nose, then steers upright.
    const bool leaving = !s.shipAutoland && s.shipEntry == 0 && s.missionTime - s.stagingTime < 5.0f && fabsf(s.shipPitch) < 0.6f;
    if (leaving && s.missionTime - s.stagingTime < SHIP_HOLD_TIME) s.shipPitchTarget = s.shipPitch;
    {
        s.swingT += dt;
        if (fabsf(s.shipPitchTarget - s.swingGoal) > 0.6f) { s.swingT = 0.0f; s.swingDamp = FLIP_DAMP; }
        s.swingGoal = s.shipPitchTarget;
        SwingHull(s.shipPitch, s.shipOmega, s.shipPitchTarget, s.swingT, s.swingDamp, dt);
    }

    // Roll: the heat shield faces away from the tower for launch and catch, and
    // turns into the airflow for the belly-flop.
    {
        const float want = (s.shipPitchTarget > 0.1f || s.shipPitch > 0.5f) || (MarsMission(s) && s.planet == 1) || (AirOf(s) <= 0.0f && s.shipY > 300.0f) ? 0.0f : ShipSide(s);      // black tiles against a black sky would be all there is to see      // on Mars the bare side stays in front: the lift is there
        s.shipRoll += ClampF(want - s.shipRoll, -0.85f * dt, 0.85f * dt);
    }

    float aMax = LandingAccel(s);
    bool engineOK = (s.shipFuel > 0.0f && !s.shipEngineCutoff);
    float cosP = std::max(0.0f, cosf(s.shipPitch));

    float throttle = 0.0f;

    // The landing engines light while it swings; otherwise they only fire (nearly) upright.
    if (engineOK && s.shipPitch < (s.shipAutoland ? FLIP_LIGHT : 0.35f))
    {
        // Light up right after the flip for a long, gentle burn.
        if (s.shipAutoland && s.shipVelocity < -3.0f && s.shipY - goalY < SHIP_BURN_ALT)
            s.shipBurning = true;
        if (s.shipAutoland)
        {
            throttle = SlamThrottle(s.shipY, s.shipVelocity, aMax, std::max(cosP, 0.5f), s.gravity, goalY + 0.55f, s.shipSlam);
            // Next to the arms instead of between them: hang there until it is centred.
            if (s.autoEntry && !s.shipDivert && !s.challengeOn && fabsf(s.shipX) > 1.05f && s.shipVelocity > -4.0f &&
                s.shipY < CATCH_HEIGHT + 3.0f && s.shipY > CATCH_ZONE_BOTTOM + 0.6f)
                throttle = ClampF((s.gravity - 1.6f * s.shipVelocity) / std::max(aMax * cosP, 0.1f), 0.0f, 1.0f);
        }
        else
        {
            if (s.challengeOn)
            {
                // The keys give full thrust or none, the triggers anything in between; let go and it holds the speed.
                const float hold = s.shipBurning ? ClampF((s.gravity - dragNow) / std::max(aMax * cosP, 0.1f), 0.0f, 1.0f) : 0.0f;
                const float want = HandThrust(s.thrustKey, hold);
                s.shipThrottle += ClampF(want - s.shipThrottle, -3.0f * dt, 3.0f * dt);
                if (s.thrustKey > 0.1f) s.shipBurning = true;
            }
            throttle = s.shipThrottle;
        }

        // Hanging at the arms until they are closed.
        if (s.handCatch == HAND_WAIT && s.shipAutoland && !s.shipDivert && s.shipY < SHIP_GRAB_Y + 0.5f && s.shipVelocity > -4.0f)
            throttle = ClampF((s.gravity + 1.2f * (SHIP_GRAB_Y - 0.1f - s.shipY) - 2.2f * s.shipVelocity) / std::max(aMax * cosP, 0.1f), 0.0f, 1.0f);
        if (s.shipSeco || s.handLight == HAND_WAIT)
            throttle = 0.0f;
    }

    s.shipThrottleActual = throttle;
    if (s.shipAutoland)
    {
        static const int COUNTS[3] = {3, 2, 1};
        StepLandingEngines(s.shipLandEngines, s.shipBurnV, s.shipEngineT,
                           -s.shipVelocity, throttle, COUNTS, 0.75f, 0.35f, dt);
    }

    const aero::Load air = ShipAir(s, s.shipY, s.shipVX, s.shipVelocity, s.shipPitch - s.entryTrim);
    const float drag = air.ay * cosf(s.shipBank);       // leaning over, part of it holds it up no longer
    s.shipAoA = air.alpha;

    // Aerodynamic heating.
    {
        const float glow = AirOf(s) > 0.0f ? aero::Glow(s.planet, s.shipY, hypotf(s.shipVX, s.shipVelocity)) : 0.0f;
        // On the way up it goes nose first and is soon out of the air: that does not glow.
        const bool climbs = !s.shipSeco && s.shipEntry <= 0.0f && s.shipVelocity > 0.0f && s.shipThrottleActual > 0.05f;
        const float target = climbs ? 0.0f : ClampF(glow * (1.0f + s.entryHeat), 0.0f, 1.0f + 0.3f * s.entryHeat);
        float rate = (target > s.shipHeat) ? 2.0f : 0.9f;
        s.shipHeat += (target - s.shipHeat) * ClampF(rate * dt, 0.0f, 1.0f);
    }

    s.shipOut.push = throttle * aMax;
    const float aside = cosf(s.shipOut.lean);        // leaning out of the plane, that share is left in it
    float acc = throttle * aMax * cosP * aside - s.gravity + drag;
    s.shipG = (acc + s.gravity) / 9.81f;

    s.shipFuel -= 2.0f * ShipBurn(s) * throttle * dt;
    s.shipFuel = ClampF(s.shipFuel, 0.0f, 100.0f);

    // Sideways motion: player steering overrides the lateral assist.
    // Lift and thrust do the work when there is any; thrusters cover the rest.
    float steerAcc = sideways + air.ax;
    if (gliding && drag > 2.0f)
        steerAcc = 0.35f * sideways + air.ax;
    else if (burning && throttle > 0.05f)
        steerAcc = 0.55f * sideways + throttle * aMax * sinf(s.shipPitch) * aside * (leaning ? 1.0f : FLIP_THROW) + air.ax;
    else if (leaving && throttle > 0.05f)
    {
        // Nothing holds it back sideways yet; the steering home fades in afterwards.
        const float home = Smooth01(s.missionTime - s.stagingTime - SHIP_HOLD_TIME);
        steerAcc = throttle * aMax * sinf(s.shipPitch) * aside + 0.35f * sideways * home + air.ax;
    }
    UpdateLateral(s.shipX, s.shipVX, s.shipY, s.missionTime, WindOf(s), steerAcc + s.gust * ShipSide(s) + 0.08f * s.shipVX, dt);

    const float previousY = s.shipY;
    s.shipVelocity += acc * dt;
    s.shipY += s.shipVelocity * dt;

    const bool descending = (s.shipVelocity < 0.0f);
    const bool crossedCaptureBand =
        descending && !s.shipDivert &&
        previousY >= CATCH_ZONE_BOTTOM &&
        s.shipY <= CATCH_ZONE_TOP &&
        // Let the landing burn finish: grab at the bottom of the approach, or
        // earlier if the ship is already hanging there slowly.
        (s.shipY <= SHIP_GRAB_Y || s.shipVelocity >= -SHIP_GRAB_SPEED) && s.handCatch != HAND_WAIT;

    if (crossedCaptureBand)
    {
        bool speedOK = fabsf(s.shipVelocity) <= MAX_SHIP_CATCH_SPEED;
        bool lateralOK = fabsf(s.shipX) <= LATERAL_TOL && fabsf(s.shipVX) <= VX_TOL && fabsf(s.shipOut.z) <= SIDE_TOL;
        bool upright = s.shipPitch < 0.25f;

        if (speedOK && lateralOK && upright)
        {
            s.shipCatchSpeed = fabsf(s.shipVelocity);
            s.shipCatchOffset = s.shipX;
            s.shipScore = ScoreCatch(s.shipCatchSpeed, MAX_SHIP_CATCH_SPEED,
                                     s.shipX, s.shipVX, s.shipFuel);

            s.shipCatching = true;
            s.shipCatchT = 0.0f;
            s.shipCatchStartY = s.shipY;
            s.shipCatchStartX = s.shipX;
            s.shipVelocity = 0.0f;
            s.shipVX = 0.0f;
            s.shipEngineCutoff = true;
            s.shipPitch = 0.0f;
            s.shipThrottleActual = 0.0f;
            return;
        }

        if (speedOK && !lateralOK)
            s.shipMissed = true;
    }

    if (s.shipDivert && s.shipY <= ShipFloor(s, s.shipX))
    {
        const float speed = -s.shipVelocity;
        s.shipY = ShipFloor(s, s.shipX);
        s.shipThrottleActual = 0.0f;
        if (speed <= 6.0f && fabsf(s.shipVX) < 7.0f && fabsf(s.shipPitch) < 0.35f)
        {
            s.shipCatchSpeed = speed;
            s.shipSplashed = true;
            s.shipSplashT = 0.0f;
            s.shipSplashX = s.shipX;
            if (TestHop(s)) { s.shipScore = ScoreCatch(speed, 6.0f, 0.23f * (s.shipX - HOP_PAD_X), s.shipVX, 100.0f); s.shake = std::max(s.shake, 0.12f + 0.12f * speed); }
            if (MarsMission(s)) { s.marsLanded = true; s.landClock = s.clock; s.moonX = s.shipX; s.moonSpeed = speed; s.shipScore = ScoreCatch(speed, 6.0f, 0.5f * s.shipX, s.shipVX, 100.0f); s.shake = std::max(s.shake, 0.10f + 0.12f * speed); }
        }
        else s.shipCrashed = s.shipExplodeEvent = true;
        s.shipVelocity = 0.0f;
    }
    else if (!s.shipDivert && s.shipY <= 0.0f)
    {
        s.shipY = 0.0f;
        s.shipVelocity = 0.0f;
        s.shipCrashed = true;
        s.shipThrottleActual = 0.0f;
        s.shipExplodeEvent = true;
    }
}
