// Flight state and the core simulation update (stacked ascent, separation, scoring, wind).

#include "config.h"
#include "util.h"
#include "simulation.h"
#include "mars.h"
#include "anomaly.h"
#include "orbit.h"
#include "missions.h"
#include "side_flight.h"

const char *PhaseName(BoosterPhase p)
{
    switch (p)
    {
        case ATTACHED: return "ATTACHED";
        case COASTING: return "COASTING";
        case FLIPPING: return "FLIP MANEUVER";
        case ALIGNING: return "ENTRY ALIGNMENT";
        case BOOSTBACK: return "BOOSTBACK BURN";
        case DESCENDING: return "DESCENDING";
        case LANDING_BURN: return "LANDING BURN";
        case CATCHING: return "ARMS CLOSING";
        case SETTING_DOWN: return "SETTING DOWN";
        case CAUGHT: return "CAUGHT";
        case DESTROYED: return "DESTROYED";
        case SPLASHDOWN: return "SPLASHDOWN";
        case TIPPING: return "TIPPING OVER";
        case FLOATING: return "AFLOAT";
        default: return "UNKNOWN";
    }
}

int ActiveBoosterEngines(const Simulation &s)
{
    if (!s.separated) return 33;
    if (s.boosterPhase == BOOSTBACK || s.boosterPhase == FLIPPING) return s.boosterBackEngines;
    return s.boosterLandEngines;
}

unsigned long long BoosterEnginesLit(const Simulation &s, unsigned long long *backups)
{
    const int n = ActiveBoosterEngines(s);
    const unsigned long long ok = ~s.deadEngines;
    if (backups) *backups = 0;
    if (n >= 13) return ((1ull << n) - 1ull) & ok;

    // The centre, and for the divert two of the middle ring, opposite each other. The
    // stand-in is the nearest engine of the middle ring that still works.
    static const int WANTED[5] = {0, 1, 2, 3, 8}, NEAREST[5] = {5, 9, 12, 4, 7};
    unsigned long long lit = 0, extra = 0;
    int left = n;
    for (int i = 0; i < std::max(n, 3) && left > 0; ++i)
        if ((ok >> WANTED[i]) & 1ull) { lit |= 1ull << WANTED[i]; --left; }
    for (int i = 0; i < std::max(n, 3) && left > 0; ++i)
    {
        if ((ok >> WANTED[i]) & 1ull) continue;
        for (int j = 0; j < 10; ++j)
        {
            const int e = 3 + (NEAREST[i] - 3 + (j % 2 ? -(j + 1) / 2 : j / 2) + 10) % 10;
            if (!((ok & ~lit & ~extra) >> e & 1ull)) continue;
            extra |= 1ull << e;
            --left;
            break;
        }
    }
    if (s.backupWait > 0.0f) return lit;
    if (backups) *backups = extra;
    return lit | extra;
}

int BoosterEnginesRunning(const Simulation &s)
{
    int n = 0;
    for (unsigned long long m = BoosterEnginesLit(s); m; m &= m - 1) ++n;
    return n;
}

int ActiveShipEngines(const Simulation &s)
{
    if (s.orbit == ORB_DEORBIT) return 3;
    if (TestHop(s)) return s.shipLandEngines;
    if (s.orbit > ORB_FREE)         // to the Moon and back
    {
        if (s.orbit == ORB_MOON_BURN || s.orbit == ORB_MARS_BURN) return 6;
        return (s.orbit == ORB_MOON_BRAKE || s.orbit == ORB_HOME_BURN || s.orbit == ORB_MOON_LIFTOFF || s.orbit == ORB_MOON_ROUND) ? 3 : 1;
    }
    return (s.shipEntry == 2 || s.shipAutoland) ? s.shipLandEngines : 6;   // vacuum engines stay off for landing
}

void StepLandingEngines(int &engines, float &burnV, float &sinceChange, float descent, float throttle,
                        const int counts[3], float first, float second, float dt)
{
    sinceChange += dt;
    if (throttle < 0.02f) return;
    if (burnV <= 0.0f)
    {
        burnV = std::max(descent, 1.0f);
        engines = counts[0];
        sinceChange = 0.0f;
    }
    if (sinceChange < 0.8f) return;      // each step stays visible for a moment
    if (engines == counts[0] && descent < first * burnV) { engines = counts[1]; sinceChange = 0.0f; }
    else if (engines == counts[1] && descent < second * burnV) { engines = counts[2]; sinceChange = 0.0f; }
}

void ResetSimulation(Simulation &s)
{
    const Simulation old = s;
    const int p = LongMission(old) ? 2 : old.planet;      // those start from the Earth, wherever it was
    s = Simulation{};
    s.planet = p;
    s.anomalyMode = old.anomalyMode;
    s.mission = old.mission;
    s.challenge = old.challenge;
    s.boosterPick = old.boosterPick;
    s.shipPick = old.shipPick;
    s.severityPick = old.severityPick;
    s.landing = old.landing;
    s.boosterChance = old.boosterChance;
    s.shipChance = old.shipChance;
    s.boosterSerial = old.boosterSerial;
    s.marsBase = old.marsBase;
    s.vehicle = old.vehicle;
    s.twoTowers = old.twoTowers; s.crewLevel = old.crewLevel; s.tileLevel = old.tileLevel;
    s.boosterFlights = old.boosterFlights;
    s.boosterWear = (float)old.boosterFlights;
    s.gravity = PLANETS[p].g;
    s.cross = old.cross; s.dogleg = old.dogleg;
    if (TestHop(s)) BeginHop(s);
}

// The player takes over for the last part of the way down, short of propellant and in a gale.
static void UpdateChallenge(Simulation &s)
{
    if (WholeFlight(s) || s.challengeOn || !s.separated) return;
    // Without thick air it comes in much faster: early enough to stop, and with propellant to match.
    const bool thin = AirOf(s) < 0.5f;
    auto room = [&](float v, float a) { return 1.50f * v * v / (2.0f * 0.55f * std::max(a - s.gravity, 0.5f)); };
    auto ration = [&](float v, float a) { return thin ? std::max(26.0f, 2.7f * -v / std::max(a - s.gravity, 0.5f)) : 26.0f; };
    if (s.challenge == CHALLENGE_BOOSTER)
    {
        if (s.boosterDivert || s.boosterVelocity >= 0.0f || (s.boosterPhase != DESCENDING && s.boosterPhase != LANDING_BURN)) return;
        if (s.boosterY > (thin ? room(s.boosterVelocity, BoosterPower(s)) + 60.0f : 1000.0f)) return;
        s.boosterManual = true;
        s.boosterThrottleCmd = 0.0f;
        s.boosterFuel = std::min(s.boosterFuel, s.challengeFuel * (1.35f * ration(s.boosterVelocity, BoosterPower(s)) - (thin ? 0.0f : 9.1f)));
        s.boosterLandEngines = 13;
    }
    else
    {
        if (s.shipDivert || s.shipCrashed || s.orbit != ORB_NONE || s.shipVelocity >= 0.0f || s.shipCatching || s.shipCaught) return;
        if (s.shipY > (thin ? room(s.shipVelocity, ShipMaxAccel(s, s.shipFuel)) + 170.0f : (s.gravity > 11.0f ? 320.0f : 260.0f))) return;
        s.shipSeco = false;
        s.shipBurning = false;
        s.autoEntry = false;
        s.shipAutoland = false;
        s.shipThrottle = 0.0f;
        s.shipFuel = std::min(s.shipFuel, s.challengeFuel * ration(s.shipVelocity, ShipMaxAccel(s, s.shipFuel)));
    }
    s.lateralAssist = false;
    s.windScale = s.challengeWind;
    s.challengeOn = true;
}

void Separate(Simulation &s)
{
    if (!s.launched || s.separated || s.paused || s.hotStageActive)
        return;

    // Ship engines light while the stack is still connected. Booster shutdown
    // follows, then the separation push is applied after the short overlap.
    s.hotStageActive = true;
    s.hotStageTimer = 0.0f;
    s.shipIgnitionEvent = true;
}

float ScoreCatch(float speed, float maxSpeed, float offset, float vx, float fuel)
{
    float sp = 40.0f * ClampF(1.0f - speed / maxSpeed, 0.0f, 1.0f);
    float ce = 30.0f * ClampF(1.0f - fabsf(offset) / LATERAL_TOL, 0.0f, 1.0f);
    float vv = 15.0f * ClampF(1.0f - fabsf(vx) / VX_TOL, 0.0f, 1.0f);
    float fu = 15.0f * ClampF(fuel / 100.0f, 0.0f, 1.0f);
    return sp + ce + vv + fu;
}

const char *GradeFor(float score)
{
    if (score >= 90.0f) return "S";
    if (score >= 80.0f) return "A";
    if (score >= 65.0f) return "B";
    if (score >= 50.0f) return "C";
    return "D";
}

// Sideways wind push (stronger higher up).
float WindAccel(float t, float y, float strength)
{
    float w = 0.9f * sinf(0.23f * t + 0.7f) + 0.6f * sinf(0.61f * t + 2.1f);
    return strength * w * 0.6f * (0.3f + 0.7f * ClampF(y / 150.0f, 0.0f, 1.0f));
}

void UpdateLateral(float &x, float &vx, float y, float t, float wind, float steerAcc, float dt)
{
    float acc = WindAccel(t, y, wind) - 0.08f * vx + steerAcc;
    vx += acc * dt;
    x += vx * dt;
}

// Auto-hold: cancels most of the wind and pulls back to the tower centerline.
float AssistSteer(float x, float vx, float y, float t, float wind)
{
    float cmd = -0.7f * WindAccel(t, y, wind) - 0.30f * x - 1.2f * vx;
    return ClampF(cmd, -5.0f, 5.0f);
}

// With a tower of its own Starship ends up over at pad 1. High up, where nobody can tell, its way
// home slides over there; how it is flown does not change.
static void SlideOver(Simulation &s, float dt)
{
    if (!s.twoTowers || !s.separated || s.shipCrashed || s.shipSplashed || s.shipRemote || OnMars(s)) return;
    if (s.shipCatching || s.shipCaught) { s.padShift = std::max(s.padShift, s.shipCaught ? 1.0f : Smooth01(s.shipCatchT / 1.2f)); return; }
    const bool thin = AirOf(s) < 0.5f, home = (s.orbit == ORB_NONE || s.orbit == ORB_FREE) && !s.shipDivert && (s.shipVelocity < 0.0f || s.padShift > 0.0f);
    const float low = thin ? 300.0f : 230.0f, high = thin ? 2500.0f : 780.0f;
    const float want = home ? 1.0f - Smooth01((s.shipY - low) / (high - low)) : 0.0f, most = 0.24f * dt;
    s.padShift += ClampF(want - s.padShift, -most, most);
}

void UpdateSimulation(Simulation &s, float dt)
{
    s.shipScorch = std::max(s.shipScorch, Smooth01((s.shipHeat - 0.15f) / 0.6f));      // only for the picture
    if (s.paused)
        return;

    if (!s.launched)
    {
        if (StaticFire(s)) UpdateFire(s, dt);
        else if (s.counting)
        {
            s.countdown -= dt;

            // Engine ignition at T-3 with a smooth ramp-up.
            s.boosterThrottle = (s.countdown < 3.0f)
                ? ClampF((3.0f - s.countdown) / 3.0f, 0.0f, 1.0f) * 0.9f
                : 0.0f;
            if (TestHop(s))         // Starship alone, on its three small engines
            {
                s.boosterThrottle = 0.0f;
                s.shipThrottleActual = 0.55f * ClampF((1.6f - s.countdown) / 1.6f, 0.0f, 1.0f);
            }

            if (s.countdown <= 0.0f)
            {
                s.counting = false;
                s.launched = true;
            }
        }
        else
        {
            s.boosterThrottle = 0.0f;
        }
        MoveSurfaces(s, dt);
        return;
    }

    if (LongMission(s)) { s.clock += dt; s.missionTime = (float)(s.clock - s.skipped); }      // days long: too much for a float
    else s.missionTime += dt;
    UpdateAnomaly(s, dt);
    UpdateShipAnomaly(s, dt);
    UpdateChallenge(s);
    s.windNow = WindAccel(s.missionTime, 150.0f, WindOf(s));

    if (!s.separated) UpdateStack(s, dt);
    else
    {
        UpdateShip(s, dt);
        if (!s.luna && s.realm == 0) UpdateBooster(s, dt);
        SlideOver(s, dt);
    }
    UpdateSideways(s, dt);
    MoveSurfaces(s, dt);
}
