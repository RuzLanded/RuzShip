// Everything across the plane of the flight (see side_flight.h).

#include "side_flight.h"
#include "aero.h"
#include "anomaly.h"
#include "approach.h"
#include "free_flight.h"
#include "landing_help.h"
#include "missions.h"
#include "orbit.h"
#include "util.h"

namespace
{
const float WIDEST = 0.95f;                 // no further than that out of the plane (rad)
const float LATER = 41.0f;                  // the gusts across are those along the plane, at another time

float Sq(float v) { return v * v; }

// Fastest way back to the middle that can still be stopped, as in SteerHome().
float Homing(float z, float vz, float brake, float most, float firm)
{
    const float d = std::max(fabsf(z) - 0.10f, 0.0f), speed = std::min(std::min(sqrtf(2.0f * brake * d), firm * d), most);
    return (z > 0.0f ? -speed : speed) - vz;
}

// The nose swings to where it is wanted, with the damping of something heavy.
void Swing(Sideways &o, float want, float quick, float dt)
{
    o.turn += ClampF(Sq(quick) * (want - o.lean) - 1.9f * quick * o.turn, -3.0f, 3.0f) * dt;
    o.gimbal = ClampF(4.0f * (want - o.lean), -1.0f, 1.0f);
}

void Move(Sideways &o, float acc, float dt)
{
    o.lean += o.turn * dt;
    if (fabsf(o.lean) > WIDEST) { o.lean = ClampF(o.lean, -WIDEST, WIDEST); o.turn = 0.0f; }
    o.vz += acc * dt;
    o.z += o.vz * dt;
}

// Standing somewhere, or in the arms.
void Settle(Sideways &o, float middle, float dt)
{
    const float a = std::min(4.0f * dt, 1.0f);
    o.vz = 0.0f; o.turn = 0.0f; o.push = 0.0f; o.gimbal = 0.0f;
    o.z += (middle - o.z) * a; o.lean -= o.lean * a; o.bank -= o.bank * a;
    if (fabsf(o.lean) < 1e-4f) o.lean = 0.0f;
    if (fabsf(o.bank) < 1e-4f) o.bank = 0.0f;
    if (middle == 0.0f && fabsf(o.z) < 1e-3f) o.z = 0.0f;
}

// Seconds until something thrown up like that is back at this height.
float Falls(float over, float v, float g) { return (v + sqrtf(std::max(v * v + 2.0f * g * std::max(over, 0.0f), 0.0f))) / g; }

void Stack(Simulation &s, float dt)
{
    Sideways &o = s.boosterOut;
    const bool free = FreeMission(s), clear = s.missionTime > 1.5f && s.stackY > 4.0f;
    const float high = std::max(s.stackY, 0.0f), upright = Sq(cosf(s.boosterRotation));
    const aero::Load air = aero::On(aero::STACK, s.planet, aero::STACK_FULL * StackMass(s), high, o.vz - CrossWind(s, high), s.stackVelocity, o.lean, 0.3f, 0.3f);
    const float power = 0.02f + 0.36f * ClampF(o.push / STACK_LIFT, 0.0f, 1.5f);
    float turn;
    if (free)
    {
        if (s.sideT > 3.0f && s.sas != SAS_OFF && fabsf(o.lean) < 0.06f && fabsf(o.z) < 300.0f)          // nobody steers that way: it stays on the line of the pad by itself
        {
            o.hold = 0.0f;
            turn = ClampF((2.6f * (ClampF(-0.004f * o.z - 0.03f * o.vz, -0.05f, 0.05f) - o.lean) - 3.0f * o.turn - upright * air.spin) / power, -1.0f, 1.0f);
        }
        else if (fabsf(s.sideSteer) > 0.01f) { o.hold = o.lean + o.turn * fabsf(o.turn) / (2.0f * power); turn = ClampF((s.sideSteer * 0.22f - o.turn) * 4.0f / power, -1.0f, 1.0f); }
        else turn = s.sas == SAS_OFF ? 0.0f : TurnShare((s.sas == SAS_UP ? 0.0f : o.hold) - o.lean, o.turn, power, 0.22f);
    }
    else
    {
        // The real ones fly a dogleg as well, to stay clear of the coast: out to one side, and straight on from there.
        const float want = s.dogleg * std::min(1.0f, Sq(9.81f / s.gravity)) * Smooth01((s.missionTime - 9.0f) / 9.0f);
        turn = ClampF((2.6f * (want - o.lean) - 3.0f * o.turn - upright * air.spin) / power, -1.0f, 1.0f);
    }
    if (!clear) { o.turn = o.vz = 0.0f; turn = 0.0f; }
    else
    {
        o.turn += (turn * power + upright * (air.spin - air.damp * o.turn)) * dt;
        Move(o, o.push * sinf(o.lean) + upright * air.ax, dt);
    }
    o.gimbal = o.push > 0.5f ? turn : 0.0f;
    s.shipOut = o;
    s.shipOut.z = o.z + STACK_ARM * sinf(o.lean);
    if (free) s.hullDamage += std::max(fabsf(air.across) - 2.6f, 0.0f) * 0.20f * upright * dt;
    if (free && s.stackY < 35.0f && o.z - BOOSTER_RADIUS < -5.3f && fabsf(s.boosterX) < 3.0f) s.hullDamage = 1.0f;        // into the tower
}

void Booster(Simulation &s, float dt)
{
    Sideways &o = s.boosterOut;
    const BoosterPhase p = s.boosterPhase;
    if (s.boosterCrashed || s.boosterSplashed || p == SPLASHDOWN || p == TIPPING || p == FLOATING || p == DESTROYED) { Settle(o, o.z, dt); return; }
    if (p == CATCHING || p == SETTING_DOWN || p == CAUGHT || s.boosterCaught) { Settle(o, 0.0f, dt); return; }

    const float goalY = s.boosterDivert ? GroundAt(s.boosterTargetX, s.planet) : BOOSTER_CATCH_Y, h = std::max(s.boosterY - goalY, 0.1f), g = s.gravity;
    const float mass = aero::BOOSTER_MASS * BoosterWeight(s), upright = Sq(cosf(s.boosterRotation));
    const float hand = s.sideHands && (s.boosterManual || s.challenge == CHALLENGE_BOOSTER) ? s.sideSteer : 0.0f;
    const float thrust = std::max(o.push, 0.0f);            // the ship blows on it while they part: that is no thrust to steer with
    const bool returning = p == COASTING || p == FLIPPING || p == BOOSTBACK || p == ALIGNING, powered = o.push > 0.4f;
    const aero::Load air = aero::On(aero::BOOSTER, s.planet, mass, s.boosterY, o.vz - CrossWind(s, s.boosterY), s.boosterVelocity, o.lean);
    const float falls = Falls(h, s.boosterVelocity, g);
    float want = 0.0f, ask = 0.0f, trim = 0.0f;         // ask: acceleration wanted
    if (returning && p != ALIGNING)
    {
        if (powered)            // the burn that turns it round also takes out what it does sideways, and brings it back over the arms
        {
            ask = ClampF(1.5f * (-o.z / std::max(falls, 5.0f) - o.vz), -0.62f * o.push, 0.62f * o.push);
            want = asinf(ask / o.push);
        }
        else want = p == COASTING ? o.lean : 0.0f;
    }
    else
    {
        // The same as for the way along (booster_flight.cpp): gliding it leans on the air, under power on the engines.
        const float soon = std::max(0.62f * falls, 2.2f);
        ask = powered ? 1.1f * Homing(o.z, o.vz, std::min(0.05f, 0.054f * g / 4.0f) * g, 30.0f, 0.32f) : ClampF(1.4f * (-o.z / soon - o.vz), -9.0f, 9.0f);
        if (powered && h > 12.0f) ask = LerpF(ask, 1.6f * (-o.z / std::max(0.8f * falls, 1.6f) - o.vz), Smooth01((h - 12.0f) / 20.0f));
        if (fabsf(hand) > 0.01f) ask = 4.0f * hand - 0.35f * o.vz;
        ask = ClampF(ask, powered ? -5.0f : -9.0f, powered ? 5.0f : 9.0f);
        const float tail = air.q > 0.0f ? (air.alpha > 0.0f ? MY_PI - air.alpha : -MY_PI - air.alpha) : 0.0f;
        const float slope = -aero::Shape(aero::BOOSTER, MY_PI - 0.16f, air.mach, 0.0f, 0.0f).cl / 0.16f * air.q * aero::SECTION / air.mass;
        const float lined = s.boosterVelocity < -4.0f ? ClampF(o.lean - tail, -0.35f, 0.35f) : 0.0f, gain = thrust - slope;
        const float limit = h < 1.2f ? 0.05f : powered ? LerpF(0.09f, 0.26f, Smooth01((h - 8.0f) / 40.0f)) : 0.34f;
        if (fabsf(gain) > 0.4f) want = ClampF((ask - slope * lined) / gain, -limit, limit) * ClampF(fabsf(gain) / 4.0f, 0.0f, 1.0f);
        // Swinging engines and fins hold it upright while they push it over the middle, and small jets do where there is no air.
        trim = powered ? ClampF(ask, -3.0f, 3.0f) * Smooth01(1.0f - h / 60.0f) + ClampF(ask, -2.5f, 2.5f) * Smooth01(1.0f - fabsf(gain) / 10.0f) : ClampF(ask, -0.9f, 0.9f) * ClampF(1.0f - air.q / 900.0f, 0.0f, 1.0f);
        if (s.boosterFuel <= 0.0f) trim = 0.0f;
    }
    {
        const float fins = (s.anomalyActive && s.anomaly == ANOM_GRID_FINS ? 0.1f : 1.0f) * std::min(aero::Grip(aero::BOOSTER, air.q), 6.0f) * s.gridFinDeploy;
        const float power = fins + 2.4f * std::min(thrust / 5.0f, 1.0f) + 0.55f, moment = ClampF(upright * air.spin, -0.6f * power, 0.6f * power);
        const float swing = fabsf(want - o.lean) > 0.25f ? power * TurnShare(want - o.lean, o.turn, power, 0.55f) : 8.0f * (want - o.lean) - 5.0f * o.turn;
        const float turn = ClampF(swing - moment, -power, power);
        o.turn = ClampF((o.turn + (turn + moment) * dt) / (1.0f + upright * air.damp * dt), -1.0f, 1.0f);
        o.gimbal = turn / power;
    }
    Move(o, thrust * sinf(o.lean) + upright * air.ax + trim, dt);
}

// Starship flown by the computer, or through it.
void Ship(Simulation &s, float dt)
{
    Sideways &o = s.shipOut;
    if (s.shipCrashed || s.shipSplashed) { Settle(o, o.z, dt); return; }
    if (s.shipCatching || s.shipCaught) { Settle(o, 0.0f, dt); return; }
    if (s.orbit != ORB_NONE)
    {
        // Out in space it steers back into the plane, slowly. Nothing of that shows from anywhere.
        Swing(o, 0.0f, 1.2f, dt);
        o.push = 0.0f;
        o.bank -= o.bank * std::min(1.5f * dt, 1.0f);
        Move(o, ClampF(-0.010f * o.z - 0.20f * o.vz, -6.0f, 6.0f), dt);
        if (fabsf(o.z) < 0.02f && fabsf(o.vz) < 0.02f && fabsf(o.lean) < 1e-3f && fabsf(o.bank) < 1e-3f) o = Sideways{};
        return;
    }
    const float upright = Sq(cosf(s.shipPitch)), h = std::max(s.shipY - ShipGoalY(s), 0.0f), g = s.gravity, hand = !s.sideHands ? s.sideSteer * ShipSide(s) : 0.0f;
    const bool landing = s.shipEntry == 2 || s.shipAutoland, powered = o.push > 0.4f, gliding = s.shipPitch > 1.0f && s.shipVelocity < 0.0f;
    const float falls = Falls(h, s.shipVelocity, g);
    float ask;
    if (landing || h < 60.0f) ask = ClampF(-1.5f * o.z - 2.2f * o.vz, -5.0f, 5.0f);
    else if (s.shipVelocity > 0.0f || h > 1500.0f) ask = ClampF(0.8f * (-o.z / std::max(0.7f * falls, 6.0f) - o.vz), -5.0f, 5.0f);     // there is time: slowly over to the middle
    else ask = ClampF(1.2f * Homing(o.z, o.vz, 1.9f, 60.0f, 0.45f), -5.0f, 5.0f);
    const float wind = CrossPush(s, s.shipY);
    if (fabsf(hand) > 0.01f) ask = 5.0f * hand - 0.25f * o.vz;
    else ask = ClampF(ask - 0.7f * wind, -6.0f, 6.0f);

    // On its belly it banks and the lift pulls it over; on the engines it leans.
    const float lift = gliding ? std::max(aero::Now(s, aero::SHIP).ay, 0.0f) : 0.0f;
    const float bank = gliding && lift > 1.0f ? ClampF(asinf(ClampF(1.3f * ask / std::max(lift, 5.0f), -0.8f, 0.8f)), -0.50f, 0.50f) : 0.0f;
    o.bank += ClampF(bank - o.bank, -1.2f, 1.2f) * std::min(3.0f * dt, 1.0f);
    const float most = landing ? 0.13f * ClampF(h / 5.0f, 0.25f, 1.0f) * Smooth01((s.swingT - 1.2f) / 0.6f) : 0.22f;
    const float want = powered && fabsf(s.shipPitch) < 0.6f ? ClampF(ask / std::max(o.push, 4.0f), -most, most) : gliding ? 0.25f * o.bank : 0.0f;
    Swing(o, want, landing ? 3.4f : 2.0f, dt);
    const aero::Load air = upright > 0.05f && AirOf(s) > 0.0f ? aero::On(aero::SHIP, s.planet, ShipKg(s), s.shipY, o.vz, s.shipVelocity, o.lean) : aero::Load{};
    const float jets = gliding && lift > 2.0f ? 0.35f : powered ? 0.55f : 1.0f;             // small thrusters do the rest, as they do along the way
    Move(o, jets * ask + o.push * sinf(o.lean) * upright + lift * sinf(o.bank) + upright * air.ax + wind, dt);
}

// Speed across the player asks for with the help on, as in WantAlong(): it slows down in time for the arms,
// does not slip out from over them by accident, and never flies into the tower behind them.
float WantAcross(const Simulation &s, float hand, bool low)
{
    const float z = s.shipOut.z, off = fabsf(z), brake = std::min(0.9f + 0.10f * s.gravity, 1.6f);
    float v = hand * (low ? 10.0f : 22.0f);
    if (s.shipRemote) return v;
    if (hand * z < 0.0f) v = (z > 0.0f ? -1.0f : 1.0f) * std::min(fabsf(v), std::min(sqrtf(2.0f * brake * off), (low ? 0.8f : 0.5f) * off));
    else if (low && off < 2.6f && fabsf(s.shipX) < 6.0f) v = ClampF(v, -0.7f, 0.7f);
    if (fabsf(s.shipX) < 9.0f && s.shipY < 37.0f)
    {
        if (z > -5.0f) v = std::max(v, -0.8f * std::max(z + 1.6f, 0.0f));               // in front of it
        else v = std::min(v, 0.6f * std::max(-16.0f - z, -3.0f));                        // behind it: up first
    }
    return v;
}

// Flown by hand: nothing helps but the engines and the air, unless the landing help is on.
void Free(Simulation &s, float dt)
{
    Sideways &o = s.shipOut;
    const aero::Load now = aero::Now(s, aero::SHIP);
    const float upright = Sq(cosf(s.shipPitch)), power = TurnPower(s, o.push, now.q), flat = Smooth01((fabsf(s.shipPitch) - 0.65f) / 0.45f), hand = s.sideSteer;
    const bool space = s.shipRemote && s.shipY > 2000.0f, falling = s.orbVr < 0.0;
    // Whoever flies without the help but leaves this axis alone does not have to care about it.
    const bool helped = s.orbitT > 1.0f && (s.help || (s.sideT > 3.0f && s.sas != SAS_OFF && fabsf(o.lean) < 0.40f && fabsf(o.z) < 300.0f));
    const float lift = falling || flat > 0.5f ? now.ay * flat : 0.0f, h = std::max(s.shipY - CATCH_HEIGHT, 0.0f);
    const bool home = helped && fabsf(hand) < 0.03f && fabsf(o.z) < 900.0f && !s.shipRemote;
    // With the help it stops by itself, and close to the line of the tower it slides back onto it.
    float ask = 0.0f;
    if (helped)
    {
        const bool low = h < 60.0f, near_ = fabsf(o.z) < (low ? 9.0f : 40.0f) || (s.helpStep == HELP_DOWN && fabsf(o.z) < 25.0f) || !s.help;
        ask = fabsf(hand) > 0.03f || (s.help && o.z < -5.0f && fabsf(s.shipX) < 9.0f && s.shipY < 37.0f && h < 60.0f) ? 2.0f * (WantAcross(s, hand, low) - o.vz) : near_ && home ? 1.6f * Homing(o.z, o.vz, low ? 1.6f : 1.9f, 14.0f, low ? 0.9f : 0.5f) : -1.2f * o.vz;
        ask = ClampF(ask, -5.0f, 5.0f) - 0.7f * CrossPush(s, s.shipY);
    }
    // ---- Bank: only on its belly
    {
        const float want = flat < 0.05f ? 0.0f : helped ? ClampF(1.2f * ask / std::max(lift, 5.0f), -0.75f, 0.75f) : 0.85f * hand;
        o.bank += ClampF(flat * want - o.bank, -1.2f, 1.2f) * std::min(3.0f * dt, 1.0f);
    }
    // ---- Lean: the engines, the thrusters and the flaps
    {
        float turn;
        const aero::Load air = now.q > 0.0f && upright > 0.05f ? aero::On(aero::SHIP, s.planet, ShipKg(s), s.shipY, o.vz - CrossWind(s, s.shipY), (float)s.orbVr, o.lean) : aero::Load{};
        const float hold = s.sas == SAS_UP || (flat > 0.5f && fabsf(hand) < 0.01f) ? 0.0f : o.hold;
        if (helped) turn = TurnShare((o.push > 0.5f && flat < 0.5f ? ClampF(atan2f(ask, std::max(o.push, 0.55f * s.gravity)), -0.36f, 0.36f) : 0.3f * o.bank) - o.lean, o.turn, power, HELP_RATE);
        else if (fabsf(hand) > 0.01f && flat < 0.5f) { o.hold = o.lean + o.turn * fabsf(o.turn) / (2.0f * power); turn = ClampF((hand * 0.70f - o.turn) * 4.0f / power, -1.0f, 1.0f); }
        else turn = s.sas == SAS_OFF ? 0.0f : TurnShare(hold - o.lean, o.turn, power, 0.70f);
        if (helped) o.hold = o.lean;
        const float moment = ClampF(upright * air.spin, -6.0f, 6.0f), held = s.sas == SAS_OFF && !helped ? 0.0f : ClampF(-moment, -power * (1.0f - fabsf(turn)), power * (1.0f - fabsf(turn)));
        o.turn = ClampF((o.turn + (turn * power + moment + held) * dt) / (1.0f + upright * std::min(air.damp, 8.0f) * dt), -1.6f, 1.6f);
        o.gimbal = turn;
        Move(o, o.push * sinf(o.lean) + lift * sinf(o.bank) + upright * air.ax + (helped ? 0.35f * ask : 0.0f), dt);
    }
    if (space) { const float k = expf(-0.10f * dt); o.z *= k; o.vz *= k; }         // out of sight: the course is what counts there, and that is straight
    // The tower stands where it stands.
    const float reach = 1.07f + 0.5f * SHIP_HEIGHT * std::max(fabsf(sinf(o.lean)), fabsf(sinf(o.bank)) * 0.2f);
    if (!s.shipRemote && s.realm == 0 && !s.luna && o.z - reach < -5.2f && o.z + reach > -8.8f && fabsf(s.shipX) < 1.7f + 1.07f + 0.5f * SHIP_HEIGHT * fabsf(sinf(s.shipPitch)) && s.shipY < 35.5f)
    {
        s.shipCrashed = s.shipExplodeEvent = true;
        s.shipThrottleActual = s.shipVelocity = 0.0f;
        s.orbit = ORB_NONE;
    }
}
} // namespace

float CrossPush(const Simulation &s, float y) { return s.cross == 0.0f ? 0.0f : s.cross * WindAccel(s.missionTime + LATER, y, WindOf(s)); }
float CrossWind(const Simulation &s, float y) { return s.cross == 0.0f ? 0.0f : 3.0f * CrossPush(s, y) * ClampF(1.0f - y / 3000.0f, 0.0f, 1.0f); }

void SetCourse(Simulation &s)
{
    s.cross = s.dogleg = 0.0f;
    if (StaticFire(s)) return;
    const bool same = !WholeFlight(s);
    unsigned n = 2166136261u;
    for (unsigned v : {(unsigned)s.planet, (unsigned)s.mission, same ? 1u : 0u, same ? 0u : (unsigned)s.boosterSerial, 77u}) n = (n ^ v) * 16777619u;
    n ^= n >> 15; n *= 2246822519u; n ^= n >> 13;
    const float a = (n & 255u) / 255.0f, b = (n >> 8 & 255u) / 255.0f;
    s.cross = (n >> 16 & 1u ? 1.0f : -1.0f) * (same ? 0.60f : 0.55f + 0.45f * a);
    if (!TestHop(s) && !FreeMission(s)) s.dogleg = (n >> 17 & 1u ? 1.0f : -1.0f) * (same ? 0.075f : 0.055f + 0.055f * b);
}

void UpdateSideways(Simulation &s, float dt)
{
    s.sideT = fabsf(s.sideSteer) > 0.01f ? 0.0f : std::min(s.sideT + dt, 99.0f);
    if (s.cross == 0.0f && s.dogleg == 0.0f && s.sideSteer == 0.0f && !s.shipOut.Any() && !s.boosterOut.Any()) return;
    if (StaticFire(s)) return;
    if (!s.separated) { if (!TestHop(s)) Stack(s, dt); return; }
    if (s.luna || s.realm != 0) { s.shipOut = Sideways{}; return; }          // over other worlds the plane is all there is
    if (s.orbit == ORB_FREE && !s.shipCrashed) Free(s, dt); else if (!(TestHop(s) && s.hopStep == 0)) Ship(s, dt);
    Booster(s, dt);
}