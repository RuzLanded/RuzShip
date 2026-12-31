// Starship flown by hand (see free_flight.h).

#include "free_flight.h"
#include "landing_help.h"
#include "aero.h"
#include "orbit.h"
#include "anomaly.h"
#include "util.h"

namespace
{
const float FAR_AWAY = 2600.0f;         // from here on the pad is out of the picture
const float OPEN_SEA = 1500.0f;         // place on screen for flying low anywhere else

void Lose(Simulation &s)
{
    s.shipCrashed = s.shipExplodeEvent = true;
    s.shipThrottleActual = 0.0f;
    s.orbit = ORB_NONE;
}

// The place on screen: the real one near the pad; high up it stands still while the planet
// turns below; low down anywhere else it is a stretch of open sea.
void Place(Simulation &s, float dt)
{
    const double d = DownrangeOf(s);
    const float before = s.shipX;
    const bool wasRemote = s.shipRemote;
    if (fabs(d) < FAR_AWAY) { s.shipRemote = false; s.shipX = (float)d; s.shipVX = (float)s.orbVt; }
    else if (s.orbY > 2000.0) { s.shipRemote = true; s.shipVX = 0.0f; }
    else
    {
        if (!s.shipRemote || s.shipVX == 0.0f || s.shipX < 700.0f || s.shipX > 3400.0f) s.shipX = OPEN_SEA;
        s.shipRemote = true;
        s.shipVX = (float)s.orbVt;
        s.shipX += s.shipVX * dt;
    }
    s.shipShift = wasRemote != s.shipRemote || fabsf(s.shipX - before) > 100.0f ? s.shipX - before : 0.0f;
    if (s.shipRemote) s.landingMiss = (float)d;
}

// Between the arms, or on the ground.
void Touchdown(Simulation &s, float previousY)
{
    const float vy = (float)s.orbVr, vx = (float)s.orbVt;
    const bool home = !s.shipRemote;
    // By hand the arms reach a little further than they do for the computer: open they stand five units apart.
    if (home && vy < 0.0f && !s.boosterCatching && previousY >= CATCH_ZONE_BOTTOM && s.shipY <= CATCH_ZONE_TOP && (s.shipY <= SHIP_GRAB_Y || vy >= -SHIP_GRAB_SPEED) &&
        fabsf(vy) <= MAX_SHIP_CATCH_SPEED && fabsf(s.shipX) <= FREE_CATCH && fabsf(vx) <= VX_TOL + 0.5f && fabsf(s.shipPitch) < 0.30f && fabsf(s.shipOut.z) <= SIDE_TOL && fabsf(s.shipOut.vz) <= VX_TOL + 0.5f && fabsf(s.shipOut.lean) < 0.30f)
    {
        s.shipCatchSpeed = fabsf(vy);
        s.shipCatchOffset = s.shipX;
        s.shipScore = ScoreCatch(s.shipCatchSpeed, MAX_SHIP_CATCH_SPEED, s.shipX, vx, s.shipFuel);
        s.shipCatching = true;
        s.shipCatchT = 0.0f;
        s.shipCatchStartY = s.shipY; s.shipCatchStartX = s.shipX;
        s.shipVelocity = s.shipVX = s.shipThrottleActual = s.shipPitch = s.shipOmega = 0.0f;
        s.orbit = ORB_NONE;
        return;
    }
    // Lowest point of the hull, whatever its attitude.
    const float half = SHIP_HEIGHT * 0.5f, reach = half * fabsf(cosf(s.shipPitch)) + 1.07f * fabsf(sinf(s.shipPitch));
    const bool mount = home && s.boosterCaught && fabsf(s.shipX) < 2.2f && fabsf(s.shipOut.z) < 2.2f;
    const float floor = mount ? BOOSTER_HEIGHT : GroundAt(s.shipX, s.planet);
    if (s.shipY + half > floor + reach) return;
    s.shipY = floor + reach - half;
    if (!mount && vy > -6.0f && fabsf(vx) < 4.0f && fabsf(s.shipOut.vz) < 4.0f && fabsf(s.shipPitch) < 0.30f && fabsf(s.shipOut.lean) < 0.30f)
    {
        s.shipCatchSpeed = -vy;
        s.shipSplashed = true;
        s.shipSplashT = 0.0f;
        s.shipSplashX = s.shipX;
        s.shipThrottleActual = s.shipOmega = 0.0f;
        s.orbit = ORB_NONE;
        return;
    }
    s.shipVelocity = 0.0f;
    Lose(s);
}
} // namespace

const char *SasName(int mode)
{
    static const char *NAMES[SAS_MODES] = {"HOLD", "PROGRADE", "RETROGRADE", "UPRIGHT", "OFF"};
    return NAMES[mode];
}

float WrapAngle(float a) { return a - 2.0f * MY_PI * floorf(a / (2.0f * MY_PI) + 0.5f); }

float PathAngle(const Simulation &s)
{
    const float vx = !s.separated ? s.boosterVX : (s.orbit != ORB_NONE ? (float)s.orbVt : s.shipVX), vy = !s.separated ? s.stackVelocity : s.shipVelocity;
    return (vx * vx + vy * vy < 1.0f) ? 0.0f : atan2f(vx, vy);
}

float SteerCommand(Simulation &s, float rotation, float omega, float path, float power, float rate)
{
    power = std::max(power, 0.01f);
    if (fabsf(s.shipSteer) > 0.01f)
    {
        // Let go and it stops as soon as it can, and stays there.
        s.sasHold = rotation + omega * fabsf(omega) / (2.0f * power);
        return ClampF((s.shipSteer * rate - omega) * 4.0f / power, -1.0f, 1.0f);
    }
    if (s.sas == SAS_OFF) return 0.0f;
    const float goal = s.sas == SAS_PROGRADE ? path : (s.sas == SAS_RETROGRADE ? path + MY_PI : (s.sas == SAS_UP ? 0.0f : s.sasHold));
    if (s.sas != SAS_HOLD) s.sasHold = rotation;
    return TurnShare(WrapAngle(goal - rotation), omega, power, rate);
}

void BeginFreeShip(Simulation &s)
{
    s.orbit = ORB_FREE;
    s.orbitT = 0.0f;
    s.orbY = s.shipY; s.orbS = s.shipX; s.orbVr = s.shipVelocity; s.orbVt = s.shipVX;
    s.shipOmega = 0.0f;
    s.sasHold = s.shipPitch;
    s.autoEntry = false;
    s.shipAutoland = false;
    s.shipSeco = false;
    s.shipThrottle = 1.0f;
    s.shipLandEngines = 3;
    HelpBegin(s);
}

void UpdateFreeShip(Simulation &s, float dt)
{
    s.orbitT += dt;
    const bool flying = s.orbitT > 1.0f;                // clear of the booster first
    const double R = PlanetRadius(s.planet), r = R + s.orbY;
    const bool fuel = s.shipFuel > 0.0f && !s.shipEngineCutoff;
    if (flying) HelpLook(s, dt);
    const bool helped = s.help && flying;
    HelpOrder order;
    if (helped) { order = HelpFly(s, dt); s.shipThrottle = order.throttle; }
    const float thr = fuel ? s.shipThrottle : 0.0f, aMax = ShipMaxAccel(s, s.shipFuel) * (1.0f - s.shipDeadEngines / 6.0f);

    const aero::Load air = aero::Now(s, aero::SHIP);
    const float loads = hypotf(air.along, air.across), shield = air.q > 0.0f ? sinf(air.alpha) : 0.0f;      // shield 1 = straight onto the tiles
    s.shipAoA = air.alpha;

    // ---- Attitude: engines, thrusters and flaps turn it, the air pushes back.
    {
        const float power = TurnPower(s, thr * aMax, air.q);
        const float turn = helped ? TurnShare(WrapAngle(order.pitch - s.shipPitch), s.shipOmega, power, HELP_RATE) : flying ? SteerCommand(s, s.shipPitch, s.shipOmega, PathAngle(s), power, 0.70f) : 0.0f;
        if (helped) s.sasHold = s.shipPitch;
        // Nose first the air acts ahead of the centre of mass and wants to swing it round; belly first
        // it is steady. The computer of the flaps holds against that as long as they are strong enough.
        const float moment = ClampF(air.spin, -6.0f, 6.0f), held = s.sas == SAS_OFF && !helped ? 0.0f : ClampF(-moment, -power * (1.0f - fabsf(turn)), power * (1.0f - fabsf(turn)));
        s.shipOmega += (turn * power + moment + held) * dt;
        s.shipOmega /= 1.0f + std::min(air.damp, 8.0f) * dt;
        s.shipOmega = ClampF(s.shipOmega, -1.6f, 1.6f);
        const float round = (float)(s.orbVt / r) * dt;               // the horizon turns as it flies along
        s.shipPitch = WrapAngle(s.shipPitch + s.shipOmega * dt - round);
        s.sasHold = WrapAngle(s.sasHold - round);
        s.shipPitchTarget = s.shipPitch + 0.12f * turn;              // thruster puffs
        s.shipGimbal = thr > 0.02f ? turn : 0.0f;
    }

    // ---- Forces
    s.shipOut.push = thr * aMax;
    const float push = thr * aMax * cosf(s.shipOut.lean);         // the rest goes out of the plane
    {
        const double ar = s.orbVt * s.orbVt / r - s.gravity * R * R / (r * r) + push * cosf(s.shipPitch) + air.ay;
        const double at = -s.orbVr * s.orbVt / r + push * sinf(s.shipPitch) + air.ax;
        s.orbVr += ar * dt; s.orbVt += at * dt;
        s.orbY += s.orbVr * dt; s.orbS += s.orbVt * R / r * dt;
        const float gx = push * sinf(s.shipPitch) + air.ax, gy = push * cosf(s.shipPitch) + air.ay;
        s.shipG = sqrtf(gx * gx + gy * gy) / 9.81f;
    }
    s.shipThrottleActual = thr;
    s.shipFuel = std::max(0.0f, s.shipFuel - ShipBurn(s) * LerpF(1.6f, 2.0f, ClampF(air.q > 0.0f ? expf(-s.shipY / 700.0f) : 0.0f, 0.0f, 1.0f)) * thr * dt);

    // ---- Heat: the tiles take a normal entry. Anything else facing the air burns through.
    {
        const float v = (float)sqrt(s.orbVr * s.orbVr + s.orbVt * s.orbVt), broad = sinf(air.alpha) * sinf(air.alpha), glow = air.q > 0.0f ? aero::Glow(s.planet, s.shipY, v) : 0.0f;
        const float want = ClampF(glow * sqrtf(0.25f + 0.75f * broad), 0.0f, 1.0f);      // a slim nose catches less of it than the whole side
        s.shipHeat += (want - s.shipHeat) * ClampF((want > s.shipHeat ? 2.0f : 0.9f) * dt, 0.0f, 1.0f);
        const float bare = 1.0f - Smooth01((shield - 0.25f) / 0.35f);
        s.hullDamage += (std::max(s.shipHeat - 0.45f, 0.0f) * 0.42f * bare * s.vehicle.heat + std::max(glow - 2.6f, 0.0f) * 0.16f * s.vehicle.heat + std::max(loads - 130.0f, 0.0f) * 0.02f) * dt;
    }

    // ---- What the rest of the game sees
    const float previousY = s.shipY;
    s.shipY = (float)s.orbY;
    s.shipVelocity = (float)s.orbVr;
    Place(s, dt);
    {
        const float want = s.shipY > 900.0f || fabsf(s.shipPitch) > 0.5f ? 0.0f : 1.0f;    // belly towards the planet
        s.shipRoll += ClampF(want - s.shipRoll, -0.35f * dt, 0.35f * dt);
    }
    {
        double high, low;
        OrbitApsides(s, high, low);
        s.orbitHigh = (float)std::min(high, 1e6);
        s.orbitLow = (float)std::max(low, -R);
        if (!s.orbitReached && low > 0.62 * OrbitHeight(s.planet)) s.orbitReached = true;
        s.predictT -= dt;
        if (s.predictT <= 0.0f)
        {
            s.predictT = 0.5f;
            s.freeImpact = low < 3000.0 ? (float)PredictArrival(s) : 1e9f;
        }
    }
    s.shipEntry = s.shipHeat > 0.03f && s.orbVr < 0.0 ? 1 : 0;
    if (helped && (s.helpStep == HELP_DOWN || s.helpStep == HELP_ARMS))         // three engines, then two, then one
    {
        static const int COUNTS[3] = {3, 2, 1};
        s.shipEntry = 2;
        StepLandingEngines(s.shipLandEngines, s.shipBurnV, s.shipEngineT, (float)-s.orbVr, thr, COUNTS, 0.75f, 0.35f, dt);
    }
    else if (helped) { s.shipLandEngines = 3; s.shipBurnV = 0.0f; s.shipEngineT = 99.0f; }

    if (s.hullDamage >= 1.0f) { Lose(s); return; }
    if (s.shipY < 60.0f) Touchdown(s, previousY);
}

const char *HandToAutopilot(Simulation &s)
{
    if (!s.separated || s.orbit != ORB_FREE || s.shipCrashed) return "THE LANDING COMPUTER FLIES RUZSHIP ONLY";
    const double d = DownrangeOf(s);
    const bool air = AirOf(s) > 0.0f, near = fabs(d) < 450.0 && fabs(s.orbVt) < 90.0;        // it went more or less straight up
    double high, low;
    OrbitApsides(s, high, low);
    s.shipOmega = 0.0f;
    if (near && (high < 60000.0 || !air))
    {
        s.orbit = ORB_NONE;
        s.shipRemote = false;
        s.shipEntry = 0;
        s.shipSeco = true;
    }
    else if (!air) return "TOO FAR FROM THE TOWER: WITHOUT AIR YOU HAVE TO FLY IT BACK";
    else if (low > EntryTop(s.planet) + 1000.0) { s.orbit = ORB_WAIT; s.predictT = 0.0f; s.orbitReached = true; }
    else if (s.orbY > EntryEnd(s.planet) + 250.0f) { s.orbit = ORB_ENTRY; s.predictT = 0.0f; }
    else return "TOO LOW AND TOO FAR AWAY FOR THE LANDING COMPUTER";
    s.orbitT = 0.0f;
    s.autoEntry = true;
    s.shipEngineCutoff = false;
    s.deorbitNow = false;
    return s.orbit == ORB_WAIT ? "LANDING COMPUTER ON: IT WAITS FOR THE RIGHT MOMENT TO COME DOWN" : "LANDING COMPUTER ON";
}
