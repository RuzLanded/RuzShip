// Random in-flight failures and the decision to divert offshore.

#include "anomaly.h"
#include "aero.h"
#include "approach.h"
#include "util.h"

namespace
{
// What a normal return leaves in the tanks, and how long it takes: a leak is
// scaled to that, so it matters as much on the Moon as on Earth.
const float RESERVE[PLANET_COUNT] = {14.0f, 18.0f, 49.0f, 26.0f};
const float RETURN_TIME[PLANET_COUNT] = {565.0f, 230.0f, 80.0f, 65.0f};

void Kill(Simulation &s, int first, int last, int count)
{
    for (int i = 0; i < 60 && count > 0; ++i)
    {
        const int e = first + (int)(Hash01(s.anomalySeed * 131u + 17u + (unsigned)i) * (last - first + 0.999f));
        if (s.deadEngines & (1ull << e)) continue;
        s.deadEngines |= 1ull << e;
        --count;
    }
}
} // namespace

void KillEngines(Simulation &s, int first, int last, int count) { Kill(s, first, last, count); }

const char *AnomalyModeName(int mode)
{
    const char *names[ANOMALY_MODES] = {"OFF", "RANDOM", "EVERY FLIGHT"};
    return names[mode];
}

const char *AnomalyName(int a)
{
    switch (a)
    {
        case ANOM_ASCENT_ENGINE: return "ENGINE OUT ON ASCENT";
        case ANOM_FUEL_LEAK: return "PROPELLANT LEAK";
        case ANOM_BOOSTBACK_RELIGHT: return "ENGINES FAILED TO RELIGHT";
        case ANOM_LANDING_RELIGHT: return "LANDING ENGINES NOT READY";
        case ANOM_LANDING_ENGINE: return "CENTER LANDING ENGINE OUT";
        case ANOM_GRID_FINS: return "GRID FINS JAMMED";
        case ANOM_ENGINE_FIRE: return "FIRE IN THE ENGINE BAY";
        case ANOM_GUIDANCE: return "NAVIGATION FAULT";
        case ANOM_TOWER: return "TOWER NOT READY FOR CATCH";
        default: return "";
    }
}

bool AnomalyDiverts(int a) { return a != ANOM_NONE && a != ANOM_ASCENT_ENGINE && a != ANOM_LANDING_ENGINE; }

const char *LandingName(int plan)
{
    const char *names[LANDING_PLANS] = {"TOWER, SEA IF IT BREAKS", "ALWAYS AT SEA", "FORCE THE TOWER CATCH"};
    return names[plan];
}
bool CatchForced(const Simulation &s) { return s.landing == LANDING_TOWER && s.challenge == CHALLENGE_NONE; }
bool SeaPlanned(const Simulation &s) { return s.landing == LANDING_SEA && s.challenge == CHALLENGE_NONE; }
bool ArmsJammed(const Simulation &s) { return CatchForced(s) && s.anomaly == ANOM_TOWER && s.anomalyActive && s.anomalySeverity > 0.5f; }

int DeadEngines(const Simulation &s, int among)
{
    int n = 0;
    for (int i = 0; i < among; ++i) n += (s.deadEngines >> i) & 1ull;
    return n;
}

void SetAnomaly(Simulation &s, int a, float severity)
{
    s.anomaly = a;
    s.anomalySeverity = severity;
    s.anomalyActive = false;
}

void SetShipAnomaly(Simulation &s, int a, float severity)
{
    s.shipAnomaly = a;
    s.shipAnomalySeverity = severity;
    s.shipAnomalyActive = false;
}

// A new booster mostly behaves; every flight wears it out a little more.
float BoosterRisk(int flights, int crew) { return std::min(0.30f - 0.04f * crew + (0.06f - 0.015f * crew) * flights, 0.90f - 0.10f * crew); }
float ShipRisk(int tiles) { return 0.35f - 0.10f * tiles; }

void PlanAnomaly(Simulation &s, unsigned seed)
{
    s.anomalySeed = seed;
    SetAnomaly(s, ANOM_NONE, 0.0f);
    SetShipAnomaly(s, SHIP_ANOM_NONE, 0.0f);
    auto roll = [&](unsigned n) { return Hash01(seed * 7u + n); };
    auto severity = [&](unsigned n) { return s.severityPick >= 0.0f ? s.severityPick : roll(n); };

    if (s.challenge == CHALLENGE_GAMES) return;     // there it depends on how it is played
    if (s.challenge != CHALLENGE_NONE)      // only what can still be landed at the tower
    {
        if (s.challenge == CHALLENGE_BOOSTER) SetAnomaly(s, roll(1) < 0.5f ? ANOM_ASCENT_ENGINE : ANOM_LANDING_ENGINE, roll(2));
        else if (roll(1) < 0.6f) SetShipAnomaly(s, SHIP_ANOM_ENGINE, roll(2));
        return;
    }

    // A failure picked by hand always comes, unless a chance was set for it as well.
    const float riskB = s.boosterChance >= 0.0f ? s.boosterChance : BoosterRisk(s.boosterFlights, s.crewLevel), riskS = s.shipChance >= 0.0f ? s.shipChance : ShipRisk(s.tileLevel);
    const bool hitB = roll(1) < riskB, hitS = roll(4) < riskS;
    if (s.boosterPick > 0) { if (s.boosterChance < 0.0f || hitB) SetAnomaly(s, s.boosterPick, severity(3)); }
    else if (s.boosterPick < 0 && (s.anomalyMode == ANOMALIES_ALWAYS || (s.anomalyMode == ANOMALIES_RANDOM && hitB)))
        SetAnomaly(s, 1 + std::min((int)(roll(2) * (ANOM_COUNT - 1)), ANOM_COUNT - 2), severity(3));

    if (s.mission == MISSION_FREE) return;      // Starship is trouble enough to fly by hand
    if (TestHop(s))         // no heat, no satellites: what can go wrong is an engine
    {
        SetAnomaly(s, ANOM_NONE, 0.0f);
        if (s.anomalyMode == ANOMALIES_ALWAYS || (s.anomalyMode == ANOMALIES_RANDOM && hitS)) SetShipAnomaly(s, SHIP_ANOM_RELIGHT, severity(6));
        return;
    }
    if (s.shipPick > 0) { if (s.shipChance < 0.0f || hitS) SetShipAnomaly(s, s.shipPick, severity(6)); }
    else if (s.shipPick < 0 && (s.anomalyMode == ANOMALIES_ALWAYS || (s.anomalyMode == ANOMALIES_RANDOM && hitS)))
    {
        // The door only matters with satellites on board.
        const int kinds = (s.mission == MISSION_STARLINK || ScopeMission(s)) ? SHIP_ANOM_COUNT - 1 : SHIP_ANOM_COUNT - 2;
        SetShipAnomaly(s, 1 + std::min((int)(roll(5) * kinds), kinds - 1), severity(6));
    }
}

const char *ShipAnomalyName(int a)
{
    switch (a)
    {
        case SHIP_ANOM_TILES: return "HEAT SHIELD DAMAGE";
        case SHIP_ANOM_FLAP: return "FLAP BURNING THROUGH";
        case SHIP_ANOM_RELIGHT: return "LANDING ENGINE NOT RESPONDING";
        case SHIP_ANOM_ENGINE: return "SHIP ENGINE OUT";
        case SHIP_ANOM_DOOR: return "PAYLOAD DOOR JAMMED";
        default: return "";
    }
}

bool ShipAnomalyDiverts(int a) { return a == SHIP_ANOM_TILES || a == SHIP_ANOM_FLAP || a == SHIP_ANOM_RELIGHT; }

void DivertShip(Simulation &s)
{
    if (CatchForced(s)) return;
    if (s.shipDivert || s.shipCatching || s.shipCaught || s.shipCrashed || s.shipY < 800.0f || s.orbit != ORB_NONE) return;
    if (s.swoop && s.shipX > SwoopSea(s.swoopSize) - 60.0f) return;        // already on its way back from there
    s.shipDivert = true;
    s.shipDivertTime = s.missionTime;
    if (s.swoop) { s.shipTargetX = SwoopSea(s.swoopSize); return; }
    s.shipTargetX = DIVERT_X + 60.0f;       // clear of where a booster comes down
    if (!HasSea(s.planet)) s.shipTargetX = DIVERT_X;
}

void UpdateShipAnomaly(Simulation &s, float)
{
    if (SeaPlanned(s) && !MarsMission(s) && s.separated && s.shipVelocity < -20.0f && s.shipEntry >= 1 && s.shipY < 6500.0f) DivertShip(s);
    if (s.shipAnomaly == SHIP_ANOM_NONE || !s.separated || s.shipCaught || s.shipCrashed || s.shipSplashed) return;
    const float k = s.shipAnomalySeverity;
    if (!s.shipAnomalyActive)
    {
        // Without air to brake in the landing burn starts far higher up.
        const bool down = s.shipVelocity < -20.0f && s.shipEntry >= 1, thin = AirOf(s) < 0.5f && s.mission == MISSION_HOP;
        bool now = false;
        switch (s.shipAnomaly)
        {
            case SHIP_ANOM_TILES:   now = down && (thin ? s.shipY < 6500.0f : s.shipHeat > 0.05f); break;
            case SHIP_ANOM_FLAP:    now = down && (thin ? s.shipY < 6500.0f : s.shipHeat > 0.14f); break;
            case SHIP_ANOM_RELIGHT: now = down && s.shipY < (thin ? 6500.0f : 2200.0f) && s.orbit == ORB_NONE; break;
            case SHIP_ANOM_ENGINE:  now = !s.shipSeco && s.missionTime > s.stagingTime + 3.0f + 6.0f * k; break;
            case SHIP_ANOM_DOOR:    now = s.orbit == ORB_DEPLOY && s.orbitT > 0.6f; break;
            default: break;
        }
        if (!now) return;
        s.shipAnomalyActive = true;
        s.shipAnomalyTime = s.missionTime;
        if (s.shipAnomaly == SHIP_ANOM_RELIGHT || s.shipAnomaly == SHIP_ANOM_ENGINE) s.shipDeadEngines = 1;
    }
    if (s.shipAnomaly == SHIP_ANOM_ENGINE && s.shipEntry == 2) s.shipDeadEngines = 0;     // it was one of the big ones
    if (ShipAnomalyDiverts(s.shipAnomaly)) DivertShip(s);

    // Burnt through at the hottest moment, the ship comes apart.
    if ((s.shipAnomaly == SHIP_ANOM_TILES || s.shipAnomaly == SHIP_ANOM_FLAP) && k > (s.shipAnomaly == SHIP_ANOM_TILES ? 0.7f : 0.88f) &&
        AirOf(s) > 0.0f && s.missionTime > s.shipAnomalyTime + 4.0f && s.shipY < aero::HeightOf(s.planet, 0.0002f + 0.0003f * k))
    {
        s.shipCrashed = s.shipExplodeEvent = true;
        s.shipThrottleActual = 0.0f;
        s.orbit = ORB_NONE;
    }
}
// Give up the catch and aim for the sea. Too low to turn round, the booster is
// right above the pad and has nowhere else to go.
void Divert(Simulation &s)
{
    if (CatchForced(s)) return;
    if (s.boosterDivert || s.boosterDirectReturn || s.boosterCatching || s.boosterCaught || s.boosterCrashed) return;
    if (s.separated && s.boosterPhase == LANDING_BURN) return;
    s.boosterDivert = true;
    s.divertTime = s.missionTime;
    s.boosterTargetX = DIVERT_X;
    s.boosterShort = 0.0f;
    if (s.anomaly == ANOM_GUIDANCE && s.anomalyActive) s.boosterTargetX += (s.anomalySeverity - 0.5f) * 50.0f;
}

void UpdateAnomaly(Simulation &s, float dt)
{
    if (SeaPlanned(s) && s.separated) Divert(s);
    if (s.anomaly == ANOM_NONE || s.boosterCaught || s.boosterCrashed || s.boosterSplashed) return;
    const float k = s.anomalySeverity, t = s.separationTime;

    if (!s.anomalyActive)
    {
        const bool away = s.separated && !s.boosterDirectReturn;
        const bool gliding = away && (s.boosterPhase == ALIGNING || s.boosterPhase == DESCENDING);
        bool now = false;
        switch (s.anomaly)
        {
            case ANOM_ASCENT_ENGINE:     now = !s.separated && s.missionTime > 9.0f + 12.0f * k; break;
            case ANOM_FUEL_LEAK:         now = s.missionTime > 12.0f + 30.0f * Hash01(s.anomalySeed + 5u); break;
            case ANOM_BOOSTBACK_RELIGHT: now = away && s.boosterPhase == BOOSTBACK && s.boosterBackEngines == 13; break;
            case ANOM_LANDING_RELIGHT:   now = gliding; break;
            // Dead from the start like on Flight 16, or it quits once few engines are left.
            case ANOM_LANDING_ENGINE:    now = s.separated && s.boosterPhase == LANDING_BURN && (k < 0.5f || (s.boosterLandEngines <= 5 && s.boosterEngineT > 0.4f)); break;
            case ANOM_GRID_FINS:         now = away && t > 6.0f + 6.0f * k; break;
            case ANOM_ENGINE_FIRE:       now = away && t > 3.0f + 8.0f * k; break;
            case ANOM_GUIDANCE:          now = away && t > 4.0f + 8.0f * k; break;
            case ANOM_TOWER:             now = away && t > 5.0f + 9.0f * k; break;
            default: break;
        }
        if (!now) return;
        s.anomalyActive = true;
        s.anomalyTime = s.missionTime;
        switch (s.anomaly)
        {
            case ANOM_ASCENT_ENGINE:     Kill(s, 13, 32, 1 + (int)(2.99f * k)); break;
            case ANOM_BOOSTBACK_RELIGHT: Kill(s, 3, 12, 4 + (int)(2.99f * k)); break;
            case ANOM_LANDING_RELIGHT:   Kill(s, 0, 2, 1); Kill(s, 3, 12, 2); break;
            case ANOM_LANDING_ENGINE:
                Kill(s, 0, 2, 1);
                if (k < 0.5f) break;
                s.backupWait = 0.5f;
                // The thrust is off the middle for a moment and swings the hull.
                for (int e = 0; e < 3; ++e) if ((s.deadEngines >> e) & 1ull) s.boosterOmega += 0.07f * cosf(MY_PI * (0.5f + 2.0f * e / 3.0f));
                break;
            case ANOM_ENGINE_FIRE:       Kill(s, 3, 12, 2); break;
            // Sent to the tower anyway, it flies to where it believes the tower is.
            case ANOM_GUIDANCE:          if (CatchForced(s)) s.boosterTargetX = (s.anomalySeed & 1u ? 5.0f : -5.0f) * k; break;
            default: break;
        }
    }

    // Before staging the decision waits until the booster is on its own.
    if (AnomalyDiverts(s.anomaly) && s.separated) Divert(s);

    if (s.anomaly == ANOM_FUEL_LEAK)
        s.boosterFuel = std::max(0.0f, s.boosterFuel - (0.45f + 0.95f * k) * RESERVE[s.planet] / RETURN_TIME[s.planet] * dt);

    // A bad fire reaches the tanks on the way down, once the wreck will fall offshore.
    if (s.anomaly == ANOM_ENGINE_FIRE && k > 0.6f && s.separated && (s.boosterDivert || CatchForced(s)) && s.boosterVelocity < -10.0f &&
        s.boosterY < 120.0f + 500.0f * (k - 0.6f) && (s.boosterX > COAST_X + 25.0f || CatchForced(s)))
    {
        s.boosterCrashed = s.boosterExplodeEvent = true;
        s.boosterPhase = DESTROYED;
        s.boosterThrottle = 0.0f;
    }
}