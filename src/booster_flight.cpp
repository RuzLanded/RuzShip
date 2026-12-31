// Super Heavy flight physics: flip, boostback, glide, landing burn, tower catch.
//
// The booster is a rigid body in the X/Y plane. Rotation 0 = upright, positive =
// nose towards +X. It turns only as fast as the engines, the cold-gas thrusters and
// the grid fins allow; thrust acts along the hull and the air pushes on the hull
// at whatever angle it meets it. Guidance only asks for an attitude and a throttle.

#include "config.h"
#include "util.h"
#include "simulation.h"
#include "aero.h"
#include "anomaly.h"

namespace
{
// Where the base of the booster is flown to: between the arms, or down to the sea.
float TargetY(const Simulation &s) { return s.boosterDivert ? GroundAt(s.boosterTargetX, s.planet) : BOOSTER_CATCH_Y; }

// Failed engines cost thrust; the remaining ones throttle up to make up for most of it.
float LandingThrust(const Simulation &s) { return BoosterPower(s) * std::max(1.0f - 0.5f * DeadEngines(s, 33) / 33.0f, 0.94f); }

// Deceleration of the booster coming down tail first, per unit of speed.
struct Fall
{
    int planet; float mass; float sound = 33.0f, rho = 0.0f, from = -1e9f;
    explicit Fall(const Simulation &s) : planet(s.planet), mass(aero::BOOSTER_MASS * BoosterWeight(s)) {}
    float Drag(float y, float v)
    {
        if (fabsf(y - from) > 4.0f) { const aero::Air a = aero::At(planet, y); sound = a.sound / 10.0f; rho = a.rho / aero::RHO0; from = y; }
        return aero::EndOn(aero::BOOSTER, mass, v / sound, true) * rho * v;
    }
};

// Hull against the airflow coming from below, 0 = straight down the airstream.
float TailAngle(const aero::Load &air) { return air.q > 0.0f ? (air.alpha > 0.0f ? MY_PI - air.alpha : -MY_PI - air.alpha) : 0.0f; }

// Coast from here to the arms (or the sea): how long, and where it would come down.
void PredictImpact(const Simulation &s, float &time, float &x)
{
    float y = s.boosterY, vy = s.boosterVelocity, vx = s.boosterVX;
    x = s.boosterX;
    time = 0.0f;
    const float floor = TargetY(s);
    const float ballistic = (vy + sqrtf(std::max(0.0f, vy * vy + 2.0f * s.gravity * y))) / s.gravity;
    const float h = std::max(ballistic / 500.0f, 0.04f);
    Fall fall(s);
    for (int i = 0; i < 4000 && (y > floor || vy > 0.0f); ++i)
    {
        const float v = sqrtf(vx * vx + vy * vy), k = fall.Drag(y, v);
        vy += (-s.gravity - k * vy) * h / (1.0f + k * h);
        // Swinging upright after the boostback it flies broadside for a moment.
        const float side = (s.boosterPhase == BOOSTBACK) ? 9.0f * k * ClampF(1.0f - time / 2.6f, 0.0f, 1.0f) : 0.0f;
        vx /= 1.0f + (k + side) * h;
        y += vy * h;
        x += vx * h;
        time += h;
    }
}

// Thick air to lean on, and a tower to go to: it comes in on a slant.
bool Slanted(const Simulation &s) { return AirOf(s) > 0.5f && !s.boosterDivert && s.lateralAssist && s.challenge != CHALLENGE_BOOSTER; }

// The path: a straight line, and from the start of the landing burn a curve. Braked straight against
// its motion the booster drops upright by itself, because gravity only pulls down: the more gravity
// there is against the braking, the harder the curve.
struct Path { float from, bend, aim; };     // height above the arms where it bends, how much, and where the straight part points
Path HomePath(const Simulation &s)
{
    const float brake = BOOSTER_BRAKE * (LandingThrust(s) - s.gravity), bend = 1.0f + s.gravity / (2.0f * brake);
    const float from = std::max(s.boosterBurnFrom, 30.0f) + 6.0f;
    return {from, bend, from * (1.0f - 1.0f / bend)};
}

// Falling on without engines: how high is it when only the full landing burn still stops it at the arms?
// High up it is always too fast for that, but there the air still has its say.
float BurnHeight(const Simulation &s)
{
    const float goal = TargetY(s), brake = BOOSTER_BRAKE * (LandingThrust(s) - s.gravity);
    float y = s.boosterY, v = std::min(s.boosterVelocity, 0.0f);
    Fall fall(s);
    bool late = true;
    float from = y - goal;
    for (int i = 0; i < 3000 && y > goal + 20.0f; ++i)
    {
        const float step = y > 600.0f ? 0.10f : 0.04f, k = fall.Drag(y, -v);
        v = (v - s.gravity * step) / (1.0f + k * step);
        y += v * step;
        const bool now = v * v >= 2.0f * brake * (y - goal);
        if (now && !late) from = y - goal;
        if (!now && late) from = 0.0f;          // the air has slowed it down enough
        late = now;
    }
    return from;
}

// Sideways way still to go for each unit it comes down.
float PathSlope(const Path &p, float off, float h)
{
    return ClampF(h > p.from ? off / (h - p.aim) : p.bend * off / std::max(h, 2.0f), -0.45f, 0.45f);
}

// Where it ends up sideways of the arms if it just flies on like this.
float PathMiss(const Simulation &s, float h)
{
    const Path p = HomePath(s);
    return s.boosterX - s.boosterTargetX + s.boosterVX / std::max(-s.boosterVelocity, 1.0f) * (h > p.from ? h - p.aim : h / p.bend);
}

// Sideways push that keeps it on that path, on top of the lift and drag of the hull lined up with the air.
float PathPush(const Simulation &s, const aero::Load &air, float h, float up)
{
    const Path p = HomePath(s);
    const float slope = PathSlope(p, s.boosterX - s.boosterTargetX, h), fall = std::max(-s.boosterVelocity, 0.0f);
    float turn = -slope * (s.gravity - air.ay - up);                                   // keeping the direction while the speed changes
    if (h <= p.from) turn += slope * (p.bend - 1.0f) * fall * fall / std::max(h, 4.0f);    // and bending it upright
    return turn + 2.0f * (-slope * fall - s.boosterVX) + Fall(s).Drag(s.boosterY, hypotf(s.boosterVX, s.boosterVelocity)) * s.boosterVX;
}

// Landing burn: one steady deceleration down to the arms, with the air doing its
// share. Lights as late as it can: as long as coasting on would slow the booster
// enough by itself, the engines stay off.
float LandingThrottle(Simulation &s, float drag)
{
    const float v = s.boosterVelocity, g = s.gravity, thrust = LandingThrust(s), goal = TargetY(s);
    const float aMax = thrust * std::max(cosf(s.boosterRotation), 0.5f);

    // Too far off to go between the arms: stop above them, slide over, then sink.
    // A centre engine has a stand-in, and the height must not move in the middle of the burn.
    const float above = goal + (DeadEngines(s, 33) > DeadEngines(s, 3) ? 19.5f : 18.0f);
    if (s.boosterDivert)
    {
        // Called off too late to coast out to sea: cross the beach under power, well
        // above the surface, as long as there is propellant for it.
        const float off = fabsf(s.boosterX - s.boosterTargetX);
        if (s.boosterHold == 0 && !s.boosterBurning && s.boosterY < 200.0f && off > 14.0f)
        {
            // Any spot clear of the beach will do.
            if (s.boosterX > COAST_X + 40.0f) s.boosterTargetX = s.boosterX + 2.0f * s.boosterVX;
            else if (s.boosterFuel > 12.0f) { s.boosterTargetX = COAST_X + 45.0f; s.boosterHold = 1; }
        }
        if (s.boosterHold == 1 && ((off < 5.0f && fabsf(s.boosterVX) < 2.5f) || s.boosterFuel < 8.0f)) s.boosterHold = 2;
    }
    else if (Slanted(s))
    {
        const float up = s.boosterY - goal, miss = fabsf(PathMiss(s, up));
        if (s.boosterHold == 0 && !s.boosterBurning && up < s.boosterBurnFrom + 45.0f && miss > (up > s.boosterBurnFrom + 15.0f ? 9.0f : 4.5f)) s.boosterHold = 1;
        else if (s.boosterHold == 0 && s.boosterBurning && s.boosterY > above + 6.0f && miss > 2.4f + 0.08f * up)
        {
            const float brake = v * v / (2.0f * (s.boosterY - above)) + g - drag;
            if (brake > 0.80f * aMax && brake < 0.97f * aMax) s.boosterHold = 1;
        }
    }
    else if (s.boosterHold == 0 && !s.boosterBurning && s.boosterY < 200.0f && fabsf(s.boosterX) > 5.0f && fabsf(s.boosterX + s.boosterVX * 3.0f) > 3.0f) s.boosterHold = 1;
    // Last chance to stop above the arms when the burn is not bringing it to the middle.
    else if (s.boosterHold == 0 && s.boosterBurning && s.boosterY > above + 6.0f && s.boosterY < above + 200.0f && fabsf(s.boosterX) > 2.2f && fabsf(s.boosterX + s.boosterVX * 2.0f) > 2.2f)
    {
        const float brake = v * v / (2.0f * (s.boosterY - above)) + g - drag;
        if (brake > 0.80f * aMax && brake < 0.97f * aMax) s.boosterHold = 1;
    }
    if (!s.boosterDivert && s.boosterHold == 1 && s.boosterY < above + 8.0f && fabsf(s.boosterX) < 1.5f && fabsf(s.boosterVX) < 1.0f) s.boosterHold = 2;
    if (s.boosterHold == 2 && s.boosterY - goal > 9.0f)
    {
        const float target = -ClampF((s.boosterY - goal) * 0.4f, 1.0f, 6.0f);
        return ClampF((g - drag + (target - v) * 2.0f) / aMax, 0.0f, 1.0f);
    }
    const float base = (s.boosterHold == 1) ? above : goal;
    const float h = std::max(s.boosterY - base, 0.3f);
    const float limit = BOOSTER_BRAKE * (thrust - g);
    const float need = (v < 0.0f) ? v * v / (2.0f * h) : 0.0f;

    if (!s.boosterBurning && s.handBurn == HAND_WAIT) return 0.0f;
    if (!s.boosterBurning && s.handBurn != HAND_GO)
    {
        if (v > -0.5f || need < limit) { if (h > 8.0f) return 0.0f; }
        else
        {
            float y = s.boosterY, vy = v;
            const float step = std::max(h / (-v) / 300.0f, 0.01f);
            Fall fall(s);
            for (int i = 0; i < 600 && y > base + 12.0f; ++i)
            {
                const float k = fall.Drag(y, fabsf(vy));
                vy += (-g - k * vy) * step / (1.0f + k * step);
                y += vy * step;
                if (vy * vy / (2.0f * std::max(y - base, 1.0f)) < limit * 0.98f) return 0.0f;
            }
        }
        s.boosterBurning = true;
    }
    if (s.handBurn == HAND_GO) s.boosterBurning = true;
    if (v > -0.5f && h > 12.0f) { s.boosterBurning = false; return 0.0f; }

    if (h < 9.0f)
    {
        // Over the arms: brake on right down between them, or wait above until it is centred.
        const bool centred = s.boosterDivert || (fabsf(s.boosterX) < 1.3f && fabsf(s.boosterVX) < 1.2f);
        const bool in = (centred || h < 0.8f) && s.boosterHold != 1;
        const float brake = 0.62f * (thrust - g), left = std::max(h - (in ? 0.4f : 1.5f) + 0.10f * std::min(v, 0.0f), 0.0f), slow = in ? 0.4f : 0.0f;
        const float target = -(slow + sqrtf(2.0f * brake * left)), ahead = v < -slow - 1.0f && left > 0.1f ? brake : 0.0f;
        return ClampF((g + ahead + (target - v) * 4.0f) / aMax, 0.0f, 1.0f);
    }
    return ClampF((need + g - drag) / aMax, 0.05f, 1.0f);
}

void HitTower(Simulation &s)
{
    s.boosterCrashed = s.boosterHitTower = s.boosterExplodeEvent = true;
    s.boosterPhase = DESTROYED;
    s.boosterThrottle = 0.0f;
    s.boosterVelocity = s.boosterVX = 0.0f;
}

// The catch arms are solid. Coming down between them the booster is squeezed to the
// middle; landing on one, or swinging into one hard, destroys it.
void Arms(Simulation &s, float dt)
{
    const float rail = BOOSTER_CATCH_Y + 15.22f;
    s.armContact = false;
    if (s.boosterDivert || s.boosterY > 60.0f || s.boosterVelocity > 5.0f) return;

    // They close once the hull is well down between them.
    const bool between = s.boosterY < BOOSTER_CATCH_Y + 6.0f && fabsf(s.boosterX) < ArmInner(s.armOpen);
    const bool byHand = s.handArms != HAND_AUTO, shut = byHand ? s.handArms == HAND_GO : between;
    const float want = ArmsJammed(s) ? ARM_READY : shut ? 0.0f : ARM_READY, rate = byHand ? 0.90f : between ? 0.45f : 1.0f, before = s.armOpen;
    s.armOpen += ClampF(want - s.armOpen, -rate * dt, rate * dt);

    if (s.boosterY > rail || s.boosterY + BOOSTER_HEIGHT < rail - 2.5f) return;
    const float inner = ArmInner(s.armOpen), side = (s.boosterX < 0.0f) ? -1.0f : 1.0f;
    const float deep = fabsf(s.boosterX) + BOOSTER_RADIUS - inner;
    if (deep <= 0.0f || fabsf(s.boosterX) - BOOSTER_RADIUS > inner + ARM_THICK) return;
    if (deep > 0.6f || fabsf(s.boosterVX) > ARM_HIT_SPEED) { HitTower(s); return; }

    s.armContact = true;
    s.boosterX = side * std::max(inner - BOOSTER_RADIUS, 0.0f);
    const float arm = (ArmInner(before) - inner) / std::max(dt, 0.0001f);      // the bumper moves inwards
    if (s.boosterVX * side > -arm) s.boosterVX = -side * arm;
    s.boosterOmega += (-9.0f * s.boosterRotation - 6.0f * s.boosterOmega) * dt;    // and holds the hull upright
}

// Engines off at the surface: it settles into the water, tips over and either bursts
// or drifts for a while and sinks. On dry ground it falls over like a tree.
void AfterSplash(Simulation &s, float dt)
{
    const bool sea = OverSea(s.planet, s.boosterX);
    const float surface = GroundAt(s.splashX, s.planet), half = BOOSTER_HEIGHT * 0.5f;
    const float arm = sea ? 4.2f : half, flat = sea ? 0.35f : BOOSTER_RADIUS;     // centre above the surface: upright, lying
    s.splashT += dt;
    s.boosterThrottle = s.boosterGimbal = s.boosterRcs = 0.0f;
    s.boosterVX = s.boosterVelocity = 0.0f;
    s.boosterG = 1.0f;

    if (s.boosterPhase == SPLASHDOWN)
    {
        s.boosterRotation += (0.05f * s.boostbackTurnSign - s.boosterRotation) * std::min(1.2f * dt, 1.0f);
        s.boosterOmega = 0.0f;
        if (s.splashT > 2.2f) s.boosterPhase = TIPPING;
    }
    else if (s.boosterPhase == TIPPING)
    {
        const float side = s.boosterRotation < 0.0f ? -1.0f : 1.0f;
        s.boosterOmega += 0.085f * s.gravity * sinf(s.boosterRotation) * dt;
        s.boosterOmega *= expf(-(sea ? 0.25f : 0.05f) * dt);
        s.boosterRotation += s.boosterOmega * dt;
        if (fabsf(s.boosterRotation) >= 1.55f)
        {
            s.boosterRotation = 1.55f * side;
            s.boosterOmega = 0.0f;
            s.boosterPhase = FLOATING;
            s.splashT = 100.0f;
            if (!sea || Hash01(s.anomalySeed + 77u) < 0.6f)        // the tanks burst as it slaps down
            {
                s.boosterCrashed = s.boosterExplodeEvent = true;
                s.boosterPhase = DESTROYED;
            }
        }
    }
    const float afloat = (s.boosterPhase == FLOATING) ? s.splashT - 100.0f : 0.0f;
    const float sunk = (s.splashT < 100.0f) ? Smooth01(s.splashT / 2.4f) : 1.0f;
    const float upright = LerpF(half, arm, sunk) * cosf(s.boosterRotation);
    float centre = surface + upright + flat * fabsf(sinf(s.boosterRotation));
    if (s.boosterPhase == FLOATING)
        centre += 0.16f * sinf(afloat * 1.1f) * Smooth01(afloat) - 3.0f * Smooth01((afloat - 7.0f) / 7.0f);
    s.boosterX = s.splashX + arm * sinf(s.boosterRotation);
    s.boosterY = centre - half;
    if (afloat > 14.0f)             // gone below the surface
    {
        s.boosterCrashed = true;
        s.boosterPhase = DESTROYED;
    }
}

void Enter(Simulation &s, BoosterPhase p)
{
    s.boosterPhase = p;
    s.boosterPhaseT = 0.0f;
}
} // namespace

void CutBoostback(Simulation &s)
{
    if (s.boosterPhase != BOOSTBACK) return;
    Enter(s, ALIGNING);
    if (!s.boosterDivert) s.goTime = s.missionTime;
}

void UpdateBooster(Simulation &s, float dt)
{
    if (!s.separated || s.boosterCaught || s.boosterCrashed)
    {
        s.boosterThrottle = 0.0f;
        return;
    }

    if (s.boosterSplashed)
    {
        AfterSplash(s, dt);
        return;
    }

    // Catch animation: arms close on the grid fins, then set the booster down.
    if (s.boosterCatching)
    {
        s.boosterThrottle = 0.0f;
        s.boosterCatchT += dt;
        s.boosterVelocity = 0.0f;
        s.boosterVX = 0.0f;
        s.boosterRotation = s.boosterCatchRot * (1.0f - Smooth01(s.boosterCatchT / 1.2f));
        s.boosterOmega = 0.0f;

        float ct = s.boosterCatchT;

        if (ct < 1.5f)
        {
            float p = Smooth01(ct / 1.5f);
            s.boosterY = LerpF(s.boosterCatchStartY, BOOSTER_CATCH_Y, p);
            s.boosterX = LerpF(s.boosterCatchStartX, 0.0f, p);
            s.boosterPhase = CATCHING;
        }
        else
        {
            float p = Smooth01((ct - 1.5f) / 4.0f);
            s.boosterY = LerpF(BOOSTER_CATCH_Y, 0.0f, p);
            s.boosterX = 0.0f;
            s.boosterPhase = SETTING_DOWN;

            if (ct >= 5.5f)
            {
                s.boosterY = 0.0f;
                s.boosterCatching = false;
                s.boosterCaught = true;
                s.boosterPhase = CAUGHT;
            }
        }
        return;
    }

    s.separationTime += dt;
    s.boosterPhaseT += dt;
    const float t = s.separationTime;

    // Super Heavy's grid fins stay out for the whole flight back.
    s.gridFinDeploy = std::max(s.gridFinDeploy, Smooth01(t / 0.85f));

    const aero::Load air = aero::Now(s, aero::BOOSTER);
    const float tail = TailAngle(air), press = air.q / 61.25f;      // the same as density times speed squared
    s.boosterAoA = tail;
    s.boosterQ = air.q;

    const bool engineOK = !s.boosterEngineCutoff && s.boosterFuel > 0.0f;
    const float steer = ClampF(s.boosterSteer, -1.0f, 1.0f);
    const bool guided = s.lateralAssist;
    const float usual = BoosterPower(s), back = BOOSTBACK_ACCEL * usual / BOOSTER_THRUST;
    float throttle = 0.0f, aMax = usual, want = 0.0f;   // want = commanded hull angle
    float trim = 0.0f;
    bool returning = true;                                      // before the final descent
    const float goalX = s.boosterTargetX, goalY = TargetY(s);

    // Called off after the boostback: one more short burn moves the impact point
    // out to sea, if there is still time to turn for it.
    if (s.boosterDivert && !s.boosterReaimed && engineOK && !s.boosterManual && (s.boosterPhase == ALIGNING || s.boosterPhase == DESCENDING))
    {
        s.boosterReaimed = true;
        float time, x;
        PredictImpact(s, time, x);
        // Falling through thick air already, it glides a good part of the way; broadside with the engines on it would be blown off.
        const float glides = AirOf(s) > 0.5f && s.boosterVelocity < 0.0f ? ClampF(0.16f * (s.boosterY - 150.0f), 0.0f, 120.0f) : 0.0f;
        if (fabsf(x - goalX) > 35.0f + glides && time > 17.0f)
        {
            s.boostbackTurnSign = (x > goalX) ? -1.0f : 1.0f;
            s.boosterBackEngines = 3;
            Enter(s, FLIPPING);
        }
    }

    switch (s.boosterPhase)
    {
        case ATTACHED:
        case COASTING:
            want = s.boosterRotation;
            if (s.boosterDirectReturn) { if (t > 0.6f) Enter(s, DESCENDING); }
            else if (t > 2.2f || (t > 0.9f && s.stagingGap > STAGING_CLEAR))
            {
                // Which way is home? Chosen once, so the booster never turns back.
                float time, x;
                PredictImpact(s, time, x);
                s.boosterImpactX = x;
                s.boosterImpactT = time;
                s.boostbackTurnSign = (x > goalX) ? -1.0f : 1.0f;
                s.boosterBackEngines = 3;
                // Staged early it is still nearly above the pad: no burn needed.
                if (fabsf(x - goalX) < 15.0f + (AirOf(s) < 0.1f ? 0.02f * time * time : 0.0f)) { s.boosterDirectReturn = true; Enter(s, DESCENDING); }
                else
                {
                    // Not all the way back: the rest it glides. Staged low there is less height to do that in.
                    const float top = s.boosterY + 0.5f * s.boosterVelocity * std::max(s.boosterVelocity, 0.0f) / s.gravity;
                    if (Slanted(s)) s.boosterShort = -s.boostbackTurnSign * std::min(ClampF(PATH_SHORT * (top - 150.0f), 0.0f, SHORT_MAX), 0.5f * fabsf(x - goalX));
                    Enter(s, FLIPPING);
                }
            }
            break;

        case FLIPPING:
        {
            // The three centre engines swing it round.
            float time, x;
            PredictImpact(s, time, x);
            s.boosterImpactX = x;
            want = s.boostbackTurnSign * BOOSTBACK_TILT;
            aMax = back * 3.0f / 13.0f;
            throttle = 0.65f * Smooth01(s.boosterPhaseT / 0.4f) * ClampF(fabsf(x - goalX) / std::max(time, 1.0f) / 4.0f, 0.25f, 1.0f);
            if (fabsf(want - s.boosterRotation) < 0.30f)
            {
                Enter(s, BOOSTBACK);
                s.boostbackEvent = true;
            }
            else if (s.boosterPhaseT > 6.0f || !engineOK) Enter(s, ALIGNING);
            break;
        }

        case BOOSTBACK:
        {
            // Burn until the coast from here ends just short of the tower, or offshore where it can glide in from.
            float time, x;
            PredictImpact(s, time, x);
            s.boosterImpactX = x;
            const float aim = goalX + s.boosterShort - s.boostbackTurnSign * 2.0f;
            const float need = (aim - x) * s.boostbackTurnSign / std::max(time, 1.0f);   // speed still missing
            want = s.boostbackTurnSign * BOOSTBACK_TILT;
            // Centre engines first, the middle ring half a second later, and back
            // to three for a clean cutoff.
            if (s.boosterBackEngines == 3 && s.boosterPhaseT > 0.5f && s.boosterPhaseT < 1.5f && need > 5.0f) s.boosterBackEngines = 13;
            if (s.boosterBackEngines == 13 && need < 3.0f) s.boosterBackEngines = 3;
            aMax = back * (float)(s.boosterBackEngines - DeadEngines(s, s.boosterBackEngines)) / 13.0f;
            throttle = 0.95f * ClampF(need / (s.boosterBackEngines == 3 ? 0.9f : 3.0f), 0.35f, 1.0f);
            // Back in thick air the fins do the rest better than the engines.
            const bool glide = press > 120.0f && s.boosterVelocity < 0.0f && fabsf(x - aim) < 12.0f;
            if (s.handCut == HAND_WAIT && engineOK) break;      // the player says when
            if (need <= 0.02f || time < 6.0f || glide || (s.boosterReaimed && s.boosterVelocity < 0.0f && (press > 120.0f || (AirOf(s) > 0.5f && s.boosterPhaseT > 8.0f))) || s.boosterPhaseT > 26.0f || !engineOK)
            {
                Enter(s, ALIGNING);
                if (!s.boosterDivert) s.goTime = s.missionTime;     // healthy: go for the catch
            }
            break;
        }

        case ALIGNING:
        {
            // Swing upright again, then hold the attitude for the glide.
            const float back = -s.boostbackTurnSign * s.boosterRotation;
            if ((fabsf(back) < 0.22f && fabsf(s.boosterOmega) < 0.35f) || s.boosterPhaseT > 12.0f || (s.boosterVelocity < 0.0f && s.boosterY < 200.0f && fabsf(back) < 0.5f)) Enter(s, DESCENDING);
            break;
        }

        default: returning = false; break;
    }

    if (!returning && engineOK)
    {
        aMax = LandingThrust(s);
        if (s.challengeOn && s.boosterManual)
        {
            const float hold = s.landingBurnFired ? ClampF((s.gravity - air.ay) / std::max(aMax, 0.1f), 0.0f, 1.0f) : 0.0f;
            const float want = HandThrust(s.thrustKey, hold);
            s.boosterThrottleCmd += ClampF(want - s.boosterThrottleCmd, -3.0f * dt, 3.0f * dt);
        }
        throttle = s.boosterManual ? s.boosterThrottleCmd
                                   : LandingThrottle(s, std::max(air.ay, 0.0f));
        // Until the stand-in burns there is less thrust, except when it has to stop above the arms.
        if (s.backupWait > 0.0f && s.boosterHold != 1) throttle = std::min(throttle, 1.0f - 1.0f / std::max(s.boosterLandEngines, 2));
        // Leaning far over, the engines would push it off course.
        if (fabsf(s.boosterRotation) > 0.6f) throttle = 0.0f;
    }
    if (!engineOK) throttle = 0.0f;
    s.boosterThrottle = throttle;

    if (!returning)
    {
        if (throttle > 0.02f)
        {
            if (!s.landingBurnFired)
            {
                s.landingBurnEvent = true;   // fire the sound/effect only once
                s.landingBurnFired = true;
            }
            s.boosterPhase = LANDING_BURN;
        }
        else s.boosterPhase = DESCENDING;
    }

    if (s.boosterPhase == LANDING_BURN)
    {
        // It flies down through its own exhaust and comes back dirty.
        s.boosterWear = std::min(s.boosterWear + 0.16f * throttle * dt, s.boosterFlights + 1.0f);
        // Thirteen to brake, five to slide over to the tower, the centre three to hover.
        static const int COUNTS[3] = {13, 5, 3};
        if (s.backupWait <= 0.0f)
            StepLandingEngines(s.boosterLandEngines, s.boosterBurnV, s.boosterEngineT,
                               -s.boosterVelocity, throttle, COUNTS, 0.62f, 0.15f, dt);
        // One of those three out: the stand-in goes off last, two are enough to set down.
        if (s.boosterLandEngines == 3 && s.boosterEngineT > 0.8f && DeadEngines(s, 3) == 1 && s.boosterY - goalY < 5.0f)
        {
            s.boosterLandEngines = 2;
            s.boosterEngineT = 0.0f;
        }
        s.backupWait = std::max(s.backupWait - dt, 0.0f);
        unsigned long long backups;
        BoosterEnginesLit(s, &backups);
        if (backups && s.backupTime < 0.0f) s.backupTime = s.missionTime;
    }

    // ---- Steering on the way down. Gliding, the hull leans against the airflow and
    // the lift carries it sideways; under power the thrust does, the other way round.
    if (s.boosterPhase == ALIGNING || !returning)
    {
        const float h = std::max(s.boosterY - goalY, 0.1f), off = s.boosterX - goalX;
        const bool powered = throttle > 0.02f;
        const bool slant = Slanted(s);
        float push = 0.0f, most = 4.5f;          // sideways acceleration wanted
        // Hovering above the arms it still has to steer, even when it stands perfectly still.
        if (guided && s.boosterVelocity < (powered ? 1.0f : 0.0f))
        {
            if (powered)                         // arrive centred and at rest
            {
                // Fastest approach that can still be stopped in time.
                // The arms do the last bit of centring, so there is no hurry close in.
                const float d = std::max(fabsf(off) - 0.25f, 0.0f);
                // Hovering in weak gravity there is little thrust to lean on, so it brakes gently.
                const float brake = std::min(0.05f, 0.054f * s.gravity / 4.0f) * s.gravity;
                const float speed = std::min(d * 0.32f, sqrtf(2.0f * brake * d));
                push = 1.1f * ((off > 0.0f ? -speed : speed) - s.boosterVX);
                if (slant && s.boosterHold == 0)
                {
                    const float path = Smooth01((h - 8.0f) / 12.0f);
                    push = LerpF(push, PathPush(s, air, h, throttle * aMax * cosf(s.boosterRotation)), path);
                    most = LerpF(4.5f, 9.0f, path);
                }
            }
            else
            {
                // Steer the predicted impact point onto the tower.
                s.boosterGuideT -= dt;
                if (s.boosterGuideT <= 0.0f)
                {
                    PredictImpact(s, s.boosterImpactT, s.boosterImpactX);
                    s.boosterGuideT = 0.1f;
                    if (slant) s.boosterBurnFrom = BurnHeight(s);
                }
                push = -1.5f * (s.boosterImpactX - goalX - s.boosterShort) / std::max(s.boosterImpactT, 1.0f);
                if (slant)
                {
                    const float path = Smooth01((press - 20.0f) / 80.0f);
                    push = LerpF(push, PathPush(s, air, h, 0.0f), path);
                    most = LerpF(4.5f, 16.0f, path);
                }
            }
        }
        // Challenge: fly-by-wire. With the keys released it stops drifting, the aiming is up to the player.
        if (s.challengeOn && !guided && (powered || h < 150.0f)) push = (fabsf(steer) > 0.01f) ? 1.5f * steer : -1.4f * s.boosterVX;
        push = ClampF(push, -most, most) + 3.0f * steer;
        // No air to lean on: small cold-gas jets trim the drift.
        if (!powered && s.boosterFuel > 0.0f) trim = ClampF(push, -0.15f, 0.15f) * ClampF(1.0f - press / 20.0f, 0.0f, 1.0f);

        // In the challenge fins and jets answer the keys directly, whatever the engines do.
        if (s.challengeOn && !guided && (powered || h < 150.0f)) trim = ClampF(push, -3.0f, 3.0f);

        // Lift is zero with the hull lined up with the airflow, not upright.
        // Drag along the leaning hull pulls the other way and takes part of it back.
        const aero::Load lean = aero::Shape(aero::BOOSTER, MY_PI - 0.16f, air.mach, 0.0f, 0.0f);
        const float lift = -lean.cl / 0.16f * air.q * aero::SECTION / air.mass;
        const float lined = (s.boosterVelocity < -4.0f) ? ClampF(s.boosterRotation - tail, -0.35f, 0.35f) : 0.0f;
        const float gain = throttle * aMax - lift;                       // push per radian of lean
        const float limit = (h < 1.2f) ? 0.08f : (powered ? LerpF(0.09f, slant ? 0.40f : 0.18f, Smooth01((h - 8.0f) / (slant ? 24.0f : 40.0f))) : (slant ? 0.50f : 0.24f));
        // While thrust and lift cancel out, leaning does nothing: stay upright.
        if (fabsf(gain) > 0.4f) want = ClampF((push - lift * lined) / gain, -limit, limit) * ClampF(fabsf(gain) / 4.0f, 0.0f, 1.0f);
        if (slant && s.boosterHold == 0)         // lined up with the airflow instead, and never far from it
        {
            const float tilt = fabsf(gain) > 0.4f ? ClampF((push - lift * lined) / gain, lined - 0.30f, lined + 0.30f) : lined;
            // The engines are about to take over from the lift, and then the same lean pushes the other way: let go in time.
            const float sure = powered && gain < 0.0f ? Smooth01((-gain - 4.0f) / 12.0f) : ClampF(fabsf(gain) / 6.0f, 0.0f, 1.0f);
            want = ClampF(LerpF(lined, tilt, sure), -limit, limit);
        }
        // Lift and thrust pull against each other for a moment then: the engines swing sideways while the fins hold
        // the hull upright. The same helps to come down right in the middle.
        if (slant && powered && s.boosterHold == 0)
            trim += ClampF(push - lift * lined, -2.5f, 2.5f) * Smooth01(1.0f - fabsf(gain) / 10.0f)
                  + ClampF(-2.4f * (s.boosterX - s.boosterTargetX) - 2.2f * s.boosterVX, -3.0f, 3.0f) * Smooth01(1.0f - h / 50.0f);
        // Under power the lean changes smoothly instead of snapping over.
        if (powered) want = s.boosterLean += (want - s.boosterLean) * std::min((slant ? 8.0f : 3.0f) * dt, 1.0f);
        else s.boosterLean = s.boosterRotation;
    }

    // ---- Attitude: what guidance asks for, limited by what the actuators can do.
    {
        const bool jammed = s.anomalyActive && s.anomaly == ANOM_GRID_FINS;
        const float finPower = (jammed ? 0.1f : 1.0f) * std::min(aero::Grip(aero::BOOSTER, air.q), 6.0f) * s.gridFinDeploy;
        const float gimbalPower = 2.4f * std::min(throttle * aMax / 5.0f, 1.0f), gasPower = 0.55f;
        const float power = finPower + gimbalPower + gasPower;
        const float quick = !returning && throttle > 0.02f && s.boosterHold == 0 && Slanted(s) ? 1.6f : 1.0f;
        const float ask = 7.0f * quick * (want - s.boosterRotation) - 4.6f * sqrtf(quick) * s.boosterOmega;
        // Tail first the air acts behind the centre of mass and tries to line the hull up with
        // the direction of travel. The fins hold against that. (Staged very low and fast it could
        // overpower them and send the booster tumbling; the arms of this one are strong enough.)
        const float moment = ClampF(air.spin, -0.6f * power, 0.6f * power), turn = ClampF(ask - moment, -power, power);
        s.boosterOmega += (turn + moment) * dt;
        s.boosterOmega /= 1.0f + air.damp * dt;
        s.boosterOmega = ClampF(s.boosterOmega, -1.0f, 1.0f);
        s.boosterRotation += s.boosterOmega * dt;

        const float share = turn / power;
        const float fin = share * ClampF(press / 12.0f, 0.12f, 1.0f);   // the fins move in space too, a little
        if (!jammed) s.gridFinDeflection += ClampF(fin - s.gridFinDeflection, -2.8f * dt, 2.8f * dt);
        s.boosterGimbal = throttle > 0.02f ? share : 0.0f;
        s.boosterRcs = (finPower < 1.0f && s.boosterFuel > 0.0f && fabsf(share) > 0.25f) ? 3.0f * share : 0.0f;
    }

    // ---- Forces
    // The ship's exhaust on its nose. Low down, where it stays upright, only a little.
    s.stagingBlast = 0.0f;
    if (t < 3.0f && (s.orbit <= ORB_ASCENT || s.orbit == ORB_FREE) && !s.shipCrashed)
    {
        const float dx = s.shipX - s.boosterX, dy = s.shipY - s.boosterY + 0.5f * (SHIP_HEIGHT - BOOSTER_HEIGHT);
        const float along = dx * sinf(s.boosterRotation) + dy * cosf(s.boosterRotation);
        s.stagingGap = std::max(along - STACK_ARM, 0.0f);
        s.stagingBlast = s.shipThrottleActual * expf(-s.stagingGap / STAGING_REACH);
    }
    const float push = throttle * aMax - STAGING_BLAST * s.stagingBlast * (s.boosterDirectReturn ? 0.15f : 1.0f);
    s.boosterOut.push = push;
    const float aside = cosf(s.boosterOut.lean);
    const float accX = push * sinf(s.boosterRotation) * aside + air.ax + trim;
    const float acc = push * cosf(s.boosterRotation) * aside + air.ay - s.gravity;
    s.boosterG = sqrtf(accX * accX + (acc + s.gravity) * (acc + s.gravity)) / 9.81f;

    s.boosterFuel = ClampF(s.boosterFuel - 2.5f * BoosterBurn(s) * throttle * (aMax / usual) * dt, 0.0f, 100.0f);

    s.boosterVX += accX * dt;
    s.boosterX += s.boosterVX * dt;
    const float prevY = s.boosterY;
    s.boosterVelocity += acc * dt;
    s.boosterY += s.boosterVelocity * dt;

    Arms(s, dt);
    if (s.boosterCrashed) return;

    // Catch point: Mechazilla grabs the booster at the grid fins.
    const float trigger = BOOSTER_CATCH_Y + 0.4f;

    const bool open = ArmsJammed(s) || (s.handArms != HAND_AUTO && s.armOpen > 0.45f);           // nothing there to hold it
    if (!s.boosterDivert && (s.boosterMissed || open) && s.boosterY <= trigger) s.boosterMissed = true;      // on down to the mount
    else if (!s.boosterDivert && prevY > trigger && s.boosterY <= trigger && s.boosterVelocity < 0.0f)
    {
        float speed = -s.boosterVelocity;
        bool speedOK = speed <= MAX_BOOSTER_TOUCHDOWN_SPEED;
        const bool held = s.handArms == HAND_GO && s.armOpen < 0.45f;     // closed by hand they push it to the middle: that is no drift
        bool lateralOK = fabsf(s.boosterX) <= LATERAL_TOL && (fabsf(s.boosterVX) <= VX_TOL || held) && fabsf(s.boosterRotation) < 0.2f && fabsf(s.boosterOut.z) <= SIDE_TOL;

        if (speedOK && lateralOK)
        {
            s.boosterCatchSpeed = speed;
            s.boosterCatchOffset = s.boosterX;
            s.boosterScore = ScoreCatch(speed, MAX_BOOSTER_TOUCHDOWN_SPEED,
                                        s.boosterX, s.boosterVX, s.boosterFuel);

            s.boosterCatching = true;
            s.boosterCatchT = 0.0f;
            s.boosterCatchStartY = s.boosterY;
            s.boosterCatchStartX = s.boosterX;
            s.boosterCatchRot = s.boosterRotation;
            s.boosterVelocity = 0.0f;
            s.boosterVX = 0.0f;
            s.boosterThrottle = 0.0f;
            s.boosterPhase = CATCHING;
            return;
        }

        s.boosterMissed = true;
        // Too fast or off centre: the grid fins smash into the arms.
        if (fabsf(s.boosterX) < ArmInner(s.armOpen) + ARM_THICK) { HitTower(s); return; }
    }

    // Ground contact (missed the arms)
    const float floor = GroundAt(s.boosterX, s.planet);
    const bool sea = OverSea(s.planet, s.boosterX);
    if (s.boosterY <= floor + (sea ? 0.0f : 0.4f) && s.boosterVelocity <= 0.0f)
    {
        float speed = -s.boosterVelocity;
        bool latOK = fabsf(s.boosterX) <= LATERAL_TOL * 1.5f && fabsf(s.boosterRotation) < 0.2f;

        s.boosterY = floor;
        s.boosterVelocity = 0.0f;
        s.boosterThrottle = 0.0f;

        if ((sea || s.boosterDivert) && speed <= MAX_BOOSTER_TOUCHDOWN_SPEED && fabsf(s.boosterVX) < 6.0f && fabsf(s.boosterRotation) < 0.35f)
        {
            s.boosterCatchSpeed = speed;
            s.boosterCatchOffset = s.boosterX - s.boosterTargetX;
            s.boosterSplashed = true;
            s.boosterPhase = SPLASHDOWN;
            s.splashT = 0.0f;
            s.splashX = s.boosterX;
        }
        else if (speed <= MAX_BOOSTER_TOUCHDOWN_SPEED && latOK)
        {
            // Soft pad landing without the arms: counts, but scores lower.
            s.boosterCatchSpeed = speed;
            s.boosterCatchOffset = s.boosterX;
            s.boosterScore = 0.6f * ScoreCatch(speed, MAX_BOOSTER_TOUCHDOWN_SPEED,
                                               s.boosterX, s.boosterVX, s.boosterFuel);
            s.boosterCaught = true;
            s.boosterPhase = CAUGHT;
        }
        else
        {
            s.boosterCrashed = true;
            s.boosterPhase = DESTROYED;
            s.boosterExplodeEvent = true;
        }
    }
}
