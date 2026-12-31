// The minigame flight: when each game starts, how it is judged and what follows from it.
// Drawn in arcade_draw.cpp.

#include "arcade.h"
#include "arcade_rules.h"
#include "anomaly.h"
#include "approach.h"
#include "util.h"

namespace
{
float Roll(const Arcade &a, unsigned n) { return Hash01(a.seed * 31u + n * 7u + 3u); }
float Wide(const Arcade &a) { return a.level == ARCADE_EASY ? 1.6f : (a.level == ARCADE_NORMAL ? 1.0f : 0.7f); }
float Worth(const Arcade &a) { return a.level == ARCADE_EASY ? 0.7f : (a.level == ARCADE_NORMAL ? 1.0f : 1.5f); }
float By(const Arcade &a, float easy, float normal, float hard) { return a.level == ARCADE_EASY ? easy : (a.level == ARCADE_NORMAL ? normal : hard); }
int Opposite(int arrow) { return 1 + (arrow + 1) % 4; }
int Asked(const Arcade &a) { return a.red[a.keyAt] ? Opposite(a.keys[a.keyAt]) : a.keys[a.keyAt]; }

// Every press that counts is felt.
void Hit(Arcade &a, float score, float power)
{
    a.hitT = 0.0f; a.hitScore = score;
    a.impact = std::max(a.impact, power * (score >= 20.0f ? 0.35f + 0.0065f * score : 0.55f));
}
void Warm(Arcade &a, float by) { a.heat = ClampF(a.heat + by, 0.0f, 1.0f); }
float Flown(const Arcade &a, const Simulation &s) { return (float)(s.missionTime - a.from); }

// Points for being this many real seconds off.
float OnTime(const Arcade &a, float off, float kind = 1.0f) { return ClampF(100.0f - (fabsf(off) / (Wide(a) * kind) - 0.05f) * 400.0f, 0.0f, 100.0f); }
float TooLate(const Arcade &a, float kind = 1.0f) { return 0.30f * Wide(a) * kind; }

bool BoosterDown(const Simulation &s) { return s.boosterCaught || s.boosterCrashed || s.boosterSplashed; }
bool ShipDown(const Simulation &s) { return s.shipCaught || s.shipCrashed || s.shipSplashed; }
bool BoosterDealtWith(const Simulation &s) { return BoosterDown(s) || (s.boosterCatching && s.boosterCatchT > 2.4f); }

void Judge(Arcade &a, float score, const char *detail)
{
    const int k = a.game;
    a.score[k] = score;
    a.verdict = score >= 95.0f ? "PERFECT" : score >= 75.0f ? "GREAT" : score >= 50.0f ? "GOOD" : score >= 20.0f ? "SHAKY" : "MISSED";
    a.sound = score >= 95.0f ? SOUND_PERFECT : score >= 75.0f ? SOUND_GOOD : score >= 20.0f ? SOUND_OKAY : SOUND_MISS;
    a.detail = detail;
    if (score >= 50.0f) a.combo++;
    else if (score < 20.0f) a.combo = 0;
    a.bestCombo = std::max(a.bestCombo, a.combo);
    a.gained = (int)(score * 10.0f * Worth(a) * ArcadeMultiplier(a) + 0.5f);
    a.pitch = score >= 50.0f ? std::min(a.combo - 1, 9) : 0;
    Warm(a, score >= 95.0f ? 0.24f : (score >= 75.0f ? 0.17f : (score >= 50.0f ? 0.08f : (score >= 20.0f ? -0.10f : -0.50f))));
    Hit(a, score, 1.0f);
    a.points += a.gained;
    a.verdictScore = score;
    a.verdictT = 0.0f;
    a.game = -1;
    if (a.only == k) a.practised = true;
}

// ---- Looking ahead: the flight code itself is asked, on a copy of the flight.
template <class Test> float FlyUntil(Simulation &c, float dt, float most, Test test)
{
    float t = 0.0f;
    while (t < most && !test(c)) { UpdateSimulation(c, dt); t += dt; }
    return t;
}

// Seconds until the autopilot would light the landing burn, and how much later still works.
bool FindBurn(const Simulation &s, float most, float &ideal, float &last)
{
    Simulation c = s;
    c.handBurn = HAND_AUTO;
    ideal = FlyUntil(c, 0.02f, most, [](const Simulation &q) { return q.boosterBurning || BoosterDown(q); });
    if (ideal >= most || !c.boosterBurning) return false;
    float good = 0.0f, bad = 4.0f;
    for (int i = 0; i < 6; ++i)
    {
        const float d = 0.5f * (good + bad);
        Simulation q = s;
        q.handBurn = HAND_WAIT;
        FlyUntil(q, 0.02f, ideal + d, [](const Simulation &z) { return BoosterDown(z); });
        q.handBurn = HAND_GO;
        FlyUntil(q, 0.02f, 40.0f, [](const Simulation &z) { return BoosterDown(z) || z.boosterCatching; });
        ((q.boosterCatching || q.boosterCaught || q.boosterSplashed) ? good : bad) = d;
    }
    last = ideal + std::max(good, 0.15f);
    return true;
}

bool FindFlip(const Simulation &s, float most, float &ideal, float &last)
{
    Simulation c = s;
    c.handFlip = HAND_AUTO;
    ideal = FlyUntil(c, 0.03f, most, [](const Simulation &q) { return q.shipEntry == 2 || ShipDown(q); });
    if (ideal >= most || c.shipEntry != 2) return false;
    float good = 0.0f, bad = 5.0f;
    for (int i = 0; i < 6; ++i)
    {
        const float d = 0.5f * (good + bad);
        Simulation q = s;
        q.handFlip = HAND_WAIT;
        FlyUntil(q, 0.03f, ideal + d, [](const Simulation &z) { return ShipDown(z); });
        q.handFlip = HAND_GO;
        FlyUntil(q, 0.02f, 40.0f, [](const Simulation &z) { return ShipDown(z) || z.shipCatching; });
        ((q.shipCatching || q.shipCaught || q.shipSplashed) ? good : bad) = d;
    }
    last = ideal + std::max(good, 0.2f);
    return true;
}

// Coasting: seconds until it is down at this height again.
float FallTime(float y, float v, float g, float to)
{
    if (v < 0.0f && y <= to) return 0.0f;
    return (v + sqrtf(std::max(v * v + 2.0f * g * (y - to), 0.0f))) / g;
}

const float ENTRY_FROM = 3400.0f;         // the air begins to glow

float Lull(const Arcade &a, const Simulation &s, int k);

// ---- When does the next one start?
bool Out(const Simulation &s, int k)       // will not happen on this flight
{
    switch (k)
    {
        case G_IGNITION: return s.launched;
        case G_MAXQ: return AirOf(s) < 0.3f || s.missionTime > 14.0f || s.separated;
        case G_STAGING: return s.separated || s.hotStageActive;
        case G_BOOSTBACK: return s.boosterCrashed || s.boosterDirectReturn || s.boosterDivert || (s.separated && s.boosterPhase >= DESCENDING);
        case G_FAULT: return s.boosterCrashed || s.boosterDivert || s.boosterDirectReturn || s.boosterPhase >= LANDING_BURN;
        case G_BURN: return s.boosterCrashed || s.boosterPhase >= LANDING_BURN;
        case G_ARMS: return BoosterDown(s) || s.boosterCatching || s.boosterDivert;
        case G_ENTRY: return ShipDown(s) || AirOf(s) < 0.5f || s.shipEntry == 2 || (s.shipVelocity < 0.0f && s.shipY < 1900.0f);
        case G_FLIP: return ShipDown(s) || AirOf(s) <= 0.0f || s.shipEntry == 2;
        case G_LIGHT: return ShipDown(s) || AirOf(s) <= 0.0f || (s.shipEntry == 2 && s.handLight != HAND_WAIT);
        case G_GUIDE: return ShipDown(s) || s.shipDivert || s.shipCatching;
        case G_CATCH: return ShipDown(s) || s.shipDivert || s.shipCatching;
        default: return true;
    }
}

bool Due(Arcade &a, const Simulation &s, int k)
{
    switch (k)
    {
        case G_IGNITION: return s.counting && s.countdown <= 3.25f;
        case G_MAXQ: return s.launched && s.missionTime > 2.2f;
        case G_STAGING: return s.launched && s.boosterFuel <= StagingFuel(s) + 0.60f;
        case G_BOOSTBACK: return s.boosterPhase == BOOSTBACK;
        case G_FAULT:
            if (s.boosterPhase != DESCENDING) return false;
            if (a.faultAt < 0.0f)       // some time on the way down, but early enough to get ready for the landing burn after it
            {
                const float room = Lull(a, s, G_BURN) - By(a, 6.0f, 6.0f, 9.5f);
                a.faultAt = s.missionTime + std::min(1.2f + 3.5f * Roll(a, 40), std::max(room, 0.2f));
            }
            return s.missionTime >= a.faultAt;
        case G_BURN:
        {
            const float ahead = AirOf(s) > 0.5f ? 9.0f : 40.0f;
            if (s.boosterPhase != DESCENDING || s.boosterVelocity >= 0.0f || a.probe > 0.0f) return false;
            if (s.boosterImpactT > ahead) return false;
            a.probe = 0.12f;
            return FindBurn(s, By(a, 4.4f, 3.6f, 2.9f), a.ideal, a.last);
        }
        case G_ARMS:
        {
            if (s.boosterPhase != LANDING_BURN || s.boosterY > 36.0f || a.probe > 0.0f) return false;
            a.probe = 0.10f;
            Simulation c = s;
            c.handArms = HAND_WAIT;
            const float t = FlyUntil(c, 0.01f, 4.6f, [](const Simulation &q) { return q.boosterMissed || BoosterDown(q); });
            if (!c.boosterMissed) return false;
            a.ideal = t - 1.15f; a.last = t - 0.42f;
            return true;
        }
        case G_ENTRY: return s.shipEntry == 1 && s.shipVelocity < 0.0f && s.shipY < ENTRY_FROM && BoosterDealtWith(s);
        case G_FLIP:
        {
            if (s.shipEntry != 1 || s.shipVelocity >= 0.0f || a.probe > 0.0f || s.shipY > 900.0f) return false;
            a.probe = 0.20f;
            if (PredictFlipStopAltitude(s) > ShipGoalY(s) + FLIP_MARGIN + 7.0f * -s.shipVelocity) return false;
            return FindFlip(s, By(a, 4.4f, 3.6f, 2.8f), a.ideal, a.last);
        }
        case G_LIGHT: return s.shipEntry == 2 && s.handLight == HAND_WAIT;
        case G_GUIDE: return s.shipEntry == 2 && fabsf(s.shipPitch) < 0.60f && s.shipThrottleActual > 0.05f && s.shipY < 90.0f;
        case G_CATCH: return false;         // follows the one before
        default: return false;
    }
}

// Seconds of flight that nothing will happen in.
float Lull(const Arcade &a, const Simulation &s, int k)
{
    const float g = s.gravity;
    switch (k)
    {
        case G_IGNITION: return s.counting ? s.countdown - 3.25f : 0.0f;
        case G_MAXQ: return s.launched ? 2.2f - s.missionTime : 0.0f;
        case G_STAGING: return s.launched ? (s.boosterFuel - StagingFuel(g) - 0.60f) / 0.8f : 0.0f;
        case G_FAULT: return s.boosterPhase == DESCENDING ? a.faultAt - s.missionTime : (s.boosterPhase == ALIGNING ? 3.0f : 0.0f);
        case G_BURN: return s.boosterPhase == DESCENDING ? (s.boosterVelocity < 0.0f ? s.boosterImpactT : FallTime(s.boosterY, s.boosterVelocity, g, 0.0f)) - (AirOf(s) > 0.5f ? By(a, 8.0f, 7.2f, 6.6f) : 22.0f) : 0.0f;
        case G_ENTRY: return std::max(FallTime(s.shipY, s.shipVelocity, g, ENTRY_FROM), BoosterDealtWith(s) ? 0.0f : 1.0f);
        case G_FLIP: if (s.shipEntry == 1 && s.shipVelocity < -4.0f && s.shipY < 1000.0f) return (s.shipY - 100.0f) / -s.shipVelocity;       // the air holds it at this speed
            [[fallthrough]];
        case G_GUIDE: return s.shipEntry == 2 ? 0.0f : FallTime(s.shipY, s.shipVelocity, g, 0.0f) - 9.0f;
        default: return 0.0f;
    }
}

// ---- What breaks when the arrows are not found in time.
struct Fault { const char *what, *result; int anomaly; };
const Fault FAULTS[] = {
    {"A GRID FIN IS STUCK", "THE FIN STAYS STUCK - OUT TO SEA", ANOM_GRID_FINS},
    {"THE NAVIGATION DRIFTS OFF", "IT DOES NOT KNOW WHERE IT IS - OUT TO SEA", ANOM_GUIDANCE},
    {"AN ENGINE DOES NOT ANSWER", "IT WILL QUIT - A BACKUP HAS TO STEP IN", ANOM_LANDING_ENGINE},
    {"A VALVE IS LEAKING", "PROPELLANT LEAK - OUT TO SEA", ANOM_FUEL_LEAK},
};
const int FAULT_COUNT = 4;

// The arrows of a failure. The second one on hard has some that ask for the opposite.
void Keys(Arcade &a)
{
    a.keyCount = a.level == ARCADE_EASY ? 4 : (a.level == ARCADE_NORMAL ? 5 : 6);
    a.limit = a.level == ARCADE_EASY ? 6.0f : (a.level == ARCADE_NORMAL ? 4.3f : (a.step ? 3.7f : 3.4f));
    a.keyAt = a.wrong = 0;
    for (int i = 0; i < a.keyCount; ++i)
    {
        a.keys[i] = 1 + std::min((int)(Roll(a, 50 + i + 20 * a.step) * 4.0f), 3);
        a.red[i] = a.step > 0 && Roll(a, 130 + i) < 0.45f;
    }
    if (a.step > 0) a.red[2] = true;
}

void Start(Arcade &a, Simulation &s, int k)
{
    a.quick = 0;
    a.game = k;
    a.t = 0.0f; a.step = 0; a.sum = a.all = a.out = 0.0f;
    a.from = s.missionTime;
    a.mark = 0.5f; a.markV = 0.0f;
    a.sound = SOUND_START;
    for (float &p : a.part) p = -1.0f;
    switch (k)
    {
        case G_IGNITION: for (int i = 0; i < 3; ++i) a.zone[i] = 0.58f + 0.26f * Roll(a, 10 + i); break;
        case G_STAGING: s.handStage = HAND_WAIT; break;
        case G_BOOSTBACK: s.handCut = HAND_WAIT; a.impactWas = 1e9f; a.impactSpeed = 0.0f; break;
        case G_FAULT:
            a.fault = std::min((int)(Roll(a, 41) * FAULT_COUNT), FAULT_COUNT - 1);
            Keys(a);
            break;
        case G_BURN: s.handBurn = HAND_WAIT; break;
        case G_ARMS: s.handArms = HAND_WAIT; break;
        case G_FLIP: s.handFlip = HAND_WAIT; break;
        case G_LIGHT:
        {
            Simulation c = s;
            c.handLight = HAND_AUTO;
            a.ideal = FlyUntil(c, 0.01f, 5.0f, [](const Simulation &q) { return q.shipThrottleActual > 0.05f || ShipDown(q); }) + 0.05f;
            a.heldFrom = 0.0f;
            c = s;
            a.last = FlyUntil(c, 0.01f, 4.0f, [](const Simulation &q) { return q.shipPitch <= 0.0f || ShipDown(q); });      // it swings through upright then
            break;
        }
        case G_GUIDE:
            s.handSteer = a.level == ARCADE_EASY ? 0.55f : (a.level == ARCADE_NORMAL ? 0.80f : 0.95f);
            s.handCatch = HAND_WAIT;
            break;
        default: break;
    }
}

float StagingClock(const Simulation &s) { return s.separated ? 1.65f + s.separationTime : (s.hotStageActive ? s.hotStageTimer : -1.0f); }

// ---- One frame of each.
void PlayIgnition(Arcade &a, Simulation &s, const ArcadeInput &in)
{
    if (a.step < 3)
    {
        const float off = ArcadeTiming(a, s);
        if ((in.press && off > -0.60f) || off > TooLate(a))
        {
            const float p = in.press ? OnTime(a, off) : 0.0f;
            const int first[3] = {0, 3, 13}, end[3] = {2, 12, 32}, lost = p < 20.0f ? (a.step == 2 ? 2 : 1) : (p < 50.0f && a.step == 2 ? 1 : 0);
            if (lost) KillEngines(s, first[a.step], end[a.step], lost);
            a.part[a.step++] = p;
            a.sound = p >= 95.0f ? SOUND_PERFECT : (p >= 50.0f ? SOUND_GOOD : (p >= 20.0f ? SOUND_OKAY : SOUND_WRONG));
            a.pitch = 2 * a.step;
            Hit(a, p, 0.30f + 0.22f * a.step);
            if (p >= 20.0f) s.shake = std::max(s.shake, 0.25f + 0.2f * a.step);
        }
    }
    if (a.step == 3)
    {
        const int dead = DeadEngines(s, 33);
        Judge(a, (a.part[0] + a.part[1] + a.part[2]) / 3.0f, dead ? TextFormat("%d OF 33 ENGINES RUNNING", 33 - dead) : "ALL 33 ENGINES RUNNING");
    }
}

float ArcadeGustEvery(const Arcade &a) { return By(a, 0.0f, 1.6f, 1.05f); }

void PlayMaxQ(Arcade &a, Simulation &s, const ArcadeInput &in, float dt)
{
    const float wobble = (a.level == ARCADE_EASY ? 0.35f : (a.level == ARCADE_NORMAL ? 0.6f : 0.8f)) * (sinf(2.1f * a.t + 6.0f * Roll(a, 20)) + 0.6f * sinf(4.7f * a.t));
    a.markV += (By(a, 3.0f, 3.3f, 3.9f) * ClampF(in.x + in.y, -1.0f, 1.0f) + wobble - 3.6f * a.markV) * dt;
    const float every = ArcadeGustEvery(a);
    if (every > 0.0f && a.t > 1.0f && floorf(a.t / every) != floorf((a.t - dt) / every) && a.t < ArcadeMaxQTime(a) - 0.4f)
    {
        a.markV += By(a, 0.0f, 0.42f, 0.50f) * (ArcadeGust(a, a.t) > 0.0f ? 1.0f : -1.0f);
        s.shake = std::max(s.shake, 0.55f);
        a.impact = std::max(a.impact, 0.45f);
    }
    a.mark = ClampF(a.mark + a.markV * dt, 0.0f, 1.0f);
    const float off = fabsf(a.mark - ArcadeBand(a, a.t)) - ArcadeBandHalf(a, a.t);
    if (a.t > 0.8f)
    {
        a.all += dt;
        a.sum += dt * ClampF(1.0f - off / 0.05f, 0.0f, 1.0f);
        if (off > 0.0f) { s.boosterFuel -= 0.45f * dt; s.shake = std::max(s.shake, 0.18f + ClampF(off * 2.0f, 0.0f, 0.4f)); }
    }
    s.handThrottle = 0.66f + 0.34f * a.mark;
    if (a.t < ArcadeMaxQTime(a)) return;
    s.handThrottle = -1.0f;
    const float p = ClampF((a.sum / a.all - 0.15f) / 0.75f, 0.0f, 1.0f) * 100.0f;
    if (p < 20.0f) KillEngines(s, 13, 32, 2);
    Judge(a, p, p < 20.0f ? "SHAKEN TOO HARD - TWO ENGINES OUT" : TextFormat("%.0f%% OF THE TIME IN THE BAND", 100.0f * a.sum / a.all));
}

void PlayStaging(Arcade &a, Simulation &s, const ArcadeInput &in)
{
    const float off = ArcadeTiming(a, s);
    if ((in.press && off > -0.60f) || off > TooLate(a))
    {
        const float p = in.press ? OnTime(a, off) : 0.0f;
        a.part[a.step] = p;
        a.sound = p >= 95.0f ? SOUND_PERFECT : (p >= 50.0f ? SOUND_GOOD : (p >= 20.0f ? SOUND_OKAY : SOUND_WRONG));
        a.pitch = 2 * a.step;
        Hit(a, p, 0.45f + 0.25f * a.step);
        if (a.step == 0) { s.handStage = HAND_AUTO; Separate(s); s.shipFuel -= 0.03f * (100.0f - p); }
        if (a.step == 1) s.boosterFuel -= 0.03f * (100.0f - p);
        if (a.step == 2 && p < 50.0f) { s.boosterOmega += 0.006f * (50.0f - p); s.shake = std::max(s.shake, 0.8f); }
        ++a.step;
    }
    if (a.step == 3)
    {
        const float p = (a.part[0] + a.part[1] + a.part[2]) / 3.0f;
        Judge(a, p, p >= 75.0f ? "A CLEAN SEPARATION" : TextFormat("%.1f%% PROPELLANT LOST", 0.03f * (200.0f - a.part[0] - a.part[1])));
    }
}

void PlayBoostback(Arcade &a, Simulation &s, const ArcadeInput &in, float dt)
{
    const float left = ArcadeImpact(s);           // how far the point is still beyond the tower
    if (a.impactWas < 1e8f && dt > 0.0f) a.impactSpeed = LerpF(a.impactSpeed, std::max((a.impactWas - left) / dt, 0.0f), a.impactSpeed <= 0.0f ? 1.0f : 0.25f);
    a.impactWas = left;
    const bool over = left < -60.0f * std::min(Wide(a), 1.0f) || s.boosterPhase != BOOSTBACK;
    if (!over && !(in.press && a.t > 0.4f)) return;
    const float off = -left / std::max(a.impactSpeed, 1.0f), p = in.press ? std::max(OnTime(a, off, 1.2f), ClampF(100.0f - (fabsf(left) - 3.0f) * 3.0f, 0.0f, 74.0f)) : 0.0f;
    s.handCut = HAND_AUTO;
    CutBoostback(s);
    const bool lost = fabsf(left) > 70.0f;
    if (lost) Divert(s);
    Judge(a, lost ? 0.0f : p, lost ? "FAR OFF THE TOWER - IT LANDS AT SEA" : TextFormat("COMES DOWN %.0f M FROM THE TOWER", fabsf(left) * 10.0f));
}

void PlayFault(Arcade &a, Simulation &s, const ArcadeInput &in)
{
    if (in.arrow && a.t > 0.15f)
    {
        if (in.arrow == Asked(a)) { a.pitch = a.keyAt++; a.sound = SOUND_KEY; Hit(a, 80.0f, 0.22f); }
        else { ++a.wrong; a.limit -= 0.4f; a.sound = SOUND_WRONG; a.pitch = 0; Hit(a, 0.0f, 0.6f); }
    }
    if (a.keyAt >= a.keyCount)
    {
        const float p = ClampF(100.0f - 14.0f * a.wrong - 90.0f * std::max(a.t / a.limit - 0.55f, 0.0f), 20.0f, 100.0f);
        if (a.level == ARCADE_HARD && a.step == 0)
        {
            a.part[0] = p; a.step = 1; a.t = 0.0f;      // and straight on to the next one
            a.fault = (a.fault + 1) % FAULT_COUNT;
            Keys(a);
            a.sound = SOUND_GOOD; a.pitch = 2;
            Hit(a, p, 0.7f);
            return;
        }
        Judge(a, a.step ? 0.5f * (a.part[0] + p) : p, a.step ? "BOTH FIXED" : "FIXED");
        return;
    }
    if (a.t < a.limit) return;
    const bool mild = a.level == ARCADE_EASY;
    SetAnomaly(s, mild ? (int)ANOM_LANDING_ENGINE : FAULTS[a.fault].anomaly, 0.95f);
    Judge(a, 0.0f, mild ? "AN ENGINE WILL QUIT - A BACKUP HAS TO STEP IN" : FAULTS[a.fault].result);
}

// Burn and flip: once, at the right moment.
void PlayMoment(Arcade &a, Simulation &s, const ArcadeInput &in, bool flip)
{
    const float now = Flown(a, s), off = ArcadeTiming(a, s), room = a.last - a.ideal;
    const float end = a.ideal + (a.level == ARCADE_HARD ? room + 0.45f : 0.80f * room);         // hard: nobody helps, and it is too late then
    if (!(in.press && a.t > 0.4f) && now < end) return;
    const float p = in.press ? OnTime(a, off, 1.7f) : 0.0f;
    (flip ? s.handFlip : s.handBurn) = HAND_GO;
    if (flip && a.score[G_LIGHT] == -1.0f) s.handLight = HAND_WAIT;          // practising only the flip: they light by themselves
    const char *what = !in.press ? (a.level == ARCADE_HARD ? "TOO LATE" : "THE COMPUTER HAD TO DO IT")
                     : TextFormat(off < 0.0f ? "%.2f S EARLY" : "%.2f S LATE", fabsf(now - a.ideal));
    if (in.press && fabsf(now - a.ideal) < 0.05f) what = "RIGHT ON TIME";
    Judge(a, p, what);
}

void PlayArms(Arcade &a, Simulation &s, const ArcadeInput &in)
{
    const float now = Flown(a, s), off = ArcadeTiming(a, s);
    const bool late = now > a.last;
    if (!(in.press && a.t > 0.4f) && !late) return;
    if (late && !in.press && a.level != ARCADE_EASY)
    {
        Judge(a, 0.0f, "THE ARMS CLOSE ON NOTHING - DOWN TO THE MOUNT");       // they stay open and it falls through
        return;
    }
    const float p = in.press ? OnTime(a, off, 1.4f) : 0.0f;
    s.handArms = HAND_GO;
    Judge(a, p, !in.press ? "THE COMPUTER HAD TO DO IT" : (off < 0.0f ? (p < 75.0f ? "A LITTLE EARLY" : "GOT IT") : (p < 75.0f ? "A LITTLE LATE" : "GOT IT")));
}

void PlayEntry(Arcade &a, Simulation &s, const ArcadeInput &in, float dt)
{
    const float run = std::min(a.t / 16.0f, 1.0f);
    const float lift = (0.25f + 0.75f * run) * (a.level == ARCADE_EASY ? 0.35f : (a.level == ARCADE_NORMAL ? 0.65f : 1.0f));        // the hotter, the more it wants up
    a.markV += (3.0f * in.y + lift - 3.4f * a.markV) * dt;
    a.mark = ClampF(a.mark + a.markV * dt, 0.0f, 1.0f);
    if ((a.mark <= 0.0f && a.markV < 0.0f) || (a.mark >= 1.0f && a.markV > 0.0f)) a.markV = 0.0f;
    const float c = ArcadeCorridor(a, a.t), half = ArcadeCorridorHalf(a, a.t), off = a.mark - c;
    float hot = 0.0f;
    if (a.t > 1.2f)
    {
        a.all += dt;
        const float over = fabsf(off) - half;
        a.sum += dt * ClampF(1.0f - over / 0.05f, 0.0f, 1.0f);
        if (over <= 0.0f) a.out = std::max(a.out - 0.35f * dt, 0.0f);          // back in the corridor it cools down
        if (over > 0.0f) { a.out += dt; s.shake = std::max(s.shake, 0.16f + ClampF(over * 1.6f, 0.0f, 0.4f)); if (off > 0.0f) hot = ClampF(over * 7.0f, 0.25f, 1.0f); }
    }
    s.entryHeat += (hot - s.entryHeat) * std::min(4.0f * dt, 1.0f);
    s.entryTrim += (0.34f * (a.mark - 0.5f) - s.entryTrim) * std::min(5.0f * dt, 1.0f);

    const float share = a.all > 0.0f ? a.sum / a.all : 1.0f, burnt = ArcadeShield(a);
    const bool broken = a.level != ARCADE_EASY && a.out > burnt && s.shipY < 2600.0f && s.shipY > 900.0f;
    if (!broken && s.shipY > 900.0f && s.shipEntry == 1 && !s.shipCrashed) return;
    s.entryHeat = s.entryTrim = 0.0f;
    if (broken)
    {
        SetShipAnomaly(s, SHIP_ANOM_TILES, a.level == ARCADE_HARD && s.shipY > 1700.0f ? 0.85f : 0.55f);
        Judge(a, 0.0f, s.shipAnomalySeverity > 0.7f ? "THE HEAT SHIELD BURNS THROUGH" : "HEAT SHIELD DAMAGED - IT LANDS AT SEA");
        return;
    }
    Judge(a, ClampF((share - 0.15f) / 0.75f, 0.0f, 1.0f) * 100.0f, TextFormat("%.0f%% OF THE WAY IN THE CORRIDOR", 100.0f * share));
}

// Held down since the flip: letting go lights them. Tapped: a second press does. And one more
// as it swings through upright, or it goes far past.
void PlayLight(Arcade &a, Simulation &s, const ArcadeInput &in)
{
    if (a.step == 1)
    {
        const float off = ArcadeTiming(a, s);
        if (!in.press && off < TooLate(a, 1.3f)) return;
        const float p = in.press ? OnTime(a, off, 1.3f) : 0.0f, both = 0.5f * (a.part[0] + p);
        s.swingDamp = p >= 50.0f ? LerpF(0.46f, 0.86f, (p - 50.0f) / 50.0f) : LerpF(0.27f, 0.42f, p / 50.0f);
        if (p < 20.0f) s.shake = std::max(s.shake, 0.9f);
        Judge(a, both, a.part[0] < 20.0f ? "ONE ENGINE DOES NOT LIGHT" : (p >= 75.0f ? "ENGINES LIT, SWING STOPPED" : (p >= 20.0f ? "ENGINES LIT, STILL SWINGING" : "IT SWINGS FAR PAST UPRIGHT")));
        return;
    }
    if (in.held && a.heldFrom >= 0.0f && a.t < 0.15f) a.heldFrom = 1.0f;
    if (!in.held && a.heldFrom > 0.5f && a.t < 0.40f) a.heldFrom = -1.0f;        // that was only a tap
    const bool holding = a.heldFrom > 0.5f, go = holding ? !in.held : (in.press && a.t > 0.15f);
    const float off = ArcadeTiming(a, s);
    if (!go && off < TooLate(a, 1.3f)) return;
    const float p = go ? OnTime(a, off, 1.3f) : 0.0f;
    s.handLight = HAND_AUTO;
    if (p < 20.0f) s.shipDeadEngines = 1;
    a.part[0] = p; a.step = 1;
    a.sound = p >= 95.0f ? SOUND_PERFECT : (p >= 50.0f ? SOUND_GOOD : (p >= 20.0f ? SOUND_OKAY : SOUND_WRONG));
    a.pitch = 0;
    Hit(a, p, 1.0f);
}

void PlayGuide(Arcade &a, Simulation &s, const ArcadeInput &in, float dt)
{
    const float f = Flown(a, s), blow = a.level == ARCADE_EASY ? 0.9f : (a.level == ARCADE_NORMAL ? 1.6f : 2.2f), phase = 6.28f * Roll(a, 70);
    s.shipSteer = in.x;
    s.gust = blow * Smooth01(f / 1.0f) * (sinf(1.25f * f + phase) + 0.55f * sinf(2.9f * f + 2.0f * phase));
    if (a.game == G_GUIDE)
    {
        if (f > 0.7f) { a.all += dt; a.sum += dt * ClampF(1.30f - fabsf(s.shipX) / 1.8f, 0.0f, 1.0f); }        // it comes out of the flip off to one side
        if (s.shipY > SHIP_GRAB_Y + 2.6f) return;
        const float share = a.sum / std::max(a.all, 0.01f);
        Judge(a, ClampF((share - 0.10f) / 0.80f, 0.0f, 1.0f) * 100.0f, TextFormat("%.0f%% CENTRED", 100.0f * share));
        // Straight on to the arms.
        a.game = G_CATCH; a.t = 0.0f; a.from = s.missionTime;
        Simulation c = s;
        c.handCatch = HAND_AUTO; c.handSteer = 0.0f; c.gust = 0.0f; c.shipX = c.shipVX = 0.0f;
        a.ideal = FlyUntil(c, 0.01f, 4.0f, [](const Simulation &q) { return q.shipCatching || ShipDown(q); });
        return;
    }
    const float off = ArcadeTiming(a, s);
    if (!(in.press && off > -0.8f) && off < 0.7f) return;
    const bool between = fabsf(s.shipX) < 1.25f && fabsf(s.shipVX) < 2.0f;
    const float p = in.press ? std::min(OnTime(a, off, 1.4f), between ? 100.0f : 30.0f) : 0.0f;
    if (between) s.handCatch = HAND_AUTO;
    else if (a.level != ARCADE_HARD) s.handSteer = 0.02f;       // the computer brings it to the middle first; on hard it stays up to the keys
    Judge(a, p, in.press && !between ? "NOT BETWEEN THE ARMS YET" : !in.press ? "THE COMPUTER HAD TO DO IT" : (p >= 75.0f ? "GOT IT" : (off < 0.0f ? "A LITTLE EARLY" : "A LITTLE LATE")));
}

// Real seconds until something starts, if time runs as Pace lets it.
float Spare(const Arcade &a, float lull)
{
    const float slow = By(a, 1.4f, 1.1f, 0.85f), cap = By(a, 7.0f, 8.0f, 10.0f), most = slow * cap;
    if (lull <= 0.0f) return 0.0f;
    return (lull > most ? (lull - most) / cap : 0.0f) + (lull > slow ? slow * (1.0f + logf(std::min(lull, most) / slow)) : lull);
}

// Quick calls: nothing else is going on, so an arrow comes up.
void PlayQuick(Arcade &a, const Simulation &s, const ArcadeInput &in, float dt, int next)
{
    a.quickDoneT += dt;
    const bool room = a.game < 0 && a.only < 0 && !a.finished && s.launched && next >= 0;
    if (!room) { a.quick = 0; return; }
    if (a.quick)
    {
        a.quickT += dt;
        const int want = a.quickRed ? Opposite(a.quick) : a.quick;
        const bool good = in.arrow == want;
        if (!in.arrow && a.quickT < a.quickLimit) return;
        a.quickWas = a.quick; a.quickGood = good; a.quickDoneT = 0.0f; a.quick = 0;
        a.quickWait = good ? By(a, 0.9f, 0.40f, 0.14f) : By(a, 1.4f, 0.9f, 0.55f);
        if (good)
        {
            ++a.quickHits; ++a.quickRun;
            a.quickBest = std::max(a.quickBest, a.quickRun);
            a.quickGain = (int)(40.0f * Worth(a) * ArcadeMultiplier(a) * (1.0f + 0.1f * std::min(a.quickRun - 1, 10)) + 0.5f);
            a.points += a.quickGain;
            a.sound = SOUND_KEY; a.pitch = std::min(a.quickRun - 1, 12);
            Warm(a, 0.045f);
            Hit(a, 80.0f, 0.20f);
        }
        else
        {
            a.quickRun = 0; a.quickGain = 0;
            a.sound = SOUND_WRONG; a.pitch = 0;
            Warm(a, -By(a, 0.05f, 0.12f, 0.20f));
            Hit(a, 0.0f, 0.45f);
        }
        return;
    }
    a.quickWait -= dt;
    if (a.quickWait > 0.0f || a.verdictT < By(a, 1.2f, 0.8f, 0.45f)) return;
    const float limit = std::max(By(a, 1.8f, 1.15f, 0.85f) * (1.0f - 0.025f * std::min(a.quickRun, 12)), 0.58f);
    if (Spare(a, Lull(a, s, next)) < limit + 0.25f) return;
    const unsigned n = 200u + 3u * (unsigned)a.quickCount++;
    a.quick = 1 + std::min((int)(Roll(a, n) * 4.0f), 3);
    a.quickRed = a.level == ARCADE_HARD && a.quickRun >= 3 && Roll(a, n + 1) < 0.28f;
    a.quickLimit = limit * (a.quickRed ? 1.25f : 1.0f);
    a.quickT = 0.0f;
}

int NextGame(const Arcade &a) { for (int k = 0; k < GAMES; ++k) if (a.score[k] == -1.0f) return k; return -1; }

// How fast time should go: a glance ahead in every lull, slow motion where the hand has to be quick.
void Pace(Arcade &a, const Simulation &s, float dt)
{
    float want = 1.0f;
    const float tempo = ArcadeTempo(a);
    switch (a.game)
    {
        case G_IGNITION: want = 0.50f; break;
        case G_STAGING: want = 0.42f; break;
        case G_BOOSTBACK: want = a.impactSpeed > 0.0f ? ClampF(ArcadeImpact(s) / (a.impactSpeed / std::max(a.rate, 0.1f)) / 1.6f, 0.60f, 1.7f) * tempo : 1.2f * tempo; break;
        case G_FAULT: want = 0.60f; break;
        case G_BURN: want = 0.80f; break;
        case G_ARMS: want = 0.62f; break;
        case G_ENTRY: want = By(a, 0.62f, 0.66f, 0.72f); break;
        case G_FLIP: want = 0.85f; break;
        case G_LIGHT: want = 0.48f; break;
        case G_GUIDE: want = 0.60f; break;
        case G_CATCH: want = 0.40f; break;
        default:
        {
            const int k = NextGame(a);
            if (k < 0) break;
            const float lull = Lull(a, s, k), first = std::max(tempo, 1.0f);
            want = ClampF(lull / By(a, 1.4f, 1.1f, 0.85f), 1.0f, lull > 90.0f ? lull / 5.0f : By(a, 7.0f, 8.0f, 10.0f));
            if (k == G_ARMS || k == G_BOOSTBACK) want = std::max(want, first);
            if (a.verdictT < By(a, 0.9f, 0.7f, 0.4f)) want = std::min(want, first + 2.0f * a.verdictT);      // time to read how it went
        }
    }
    if (a.game >= 0 && a.game != G_BOOSTBACK) want *= tempo;
    if (s.counting && a.game < 0) want = std::min(want, 3.0f);
    a.rate += (want - a.rate) * std::min(dt * (want < a.rate ? 12.0f : 4.0f), 1.0f);
}
} // namespace

// ---- Shared with the drawing (arcade_rules.h)
float ArcadeTempo(const Arcade &a) { return By(a, 0.95f, 1.12f, 1.38f) * (1.0f + a.heat * By(a, 0.08f, 0.18f, 0.25f)); }
float ArcadeMaxQTime(const Arcade &a) { return By(a, 8.0f, 6.8f, 6.0f); }
float ArcadeGust(const Arcade &a, float t)
{
    const float every = ArcadeGustEvery(a);
    if (every <= 0.0f || t < every) return 0.0f;
    const int n = (int)(t / every);
    return (Roll(a, 90 + n) < 0.5f ? -1.0f : 1.0f) * ClampF(1.0f - (t - n * every) / 0.5f, 0.0f, 1.0f);
}
const char *ArcadeQuickName(const Arcade &a)
{
    static const char *NAMES[] = {"TRIM", "VENT", "GIMBAL", "TANK PRESSURE", "FLAPS", "TELEMETRY", "COOLING", "THRUSTERS", "GRID FINS", "VALVES"};
    return NAMES[(a.quickCount * 7 + a.seed) % 10];
}
float ArcadeBand(const Arcade &a, float t)
{
    const float p = 6.28f * Roll(a, 21), hard = a.level == ARCADE_EASY ? 0.75f : (a.level == ARCADE_NORMAL ? 1.0f : 1.35f);
    return 0.5f + Smooth01(t / 1.5f) * (0.22f * sinf(0.95f * hard * t + p) + 0.11f * sinf(2.1f * hard * t + 1.7f * p));
}
float ArcadeBandHalf(const Arcade &a, float) { return a.level == ARCADE_EASY ? 0.15f : (a.level == ARCADE_NORMAL ? 0.125f : 0.105f); }
float ArcadeCorridor(const Arcade &a, float t)
{
    const float p = 6.28f * Roll(a, 30), q = 6.28f * Roll(a, 31), hard = a.level == ARCADE_EASY ? 0.95f : (a.level == ARCADE_NORMAL ? 1.1f : 1.35f);
    return 0.5f + Smooth01((t - 0.6f) / 2.5f) * (0.22f * sinf(0.62f * hard * t + p) + 0.13f * sinf(1.37f * hard * t + q));
}
float ArcadeCorridorHalf(const Arcade &a, float t)
{
    const float w = a.level == ARCADE_EASY ? 1.35f : (a.level == ARCADE_NORMAL ? 1.0f : 0.80f);
    return w * LerpF(0.18f, 0.135f, ClampF(t / 14.0f, 0.0f, 1.0f));
}
float ArcadeImpact(const Simulation &s) { return -(s.boosterImpactX - s.boosterTargetX - s.boosterShort) * s.boostbackTurnSign; }
float ArcadeShield(const Arcade &a) { return a.level == ARCADE_HARD ? 5.5f : 8.0f; }
const char *ArcadeFault(const Arcade &a) { return FAULTS[a.fault].what; }
float ArcadeSweep(const Arcade &a, const Simulation &s) { return (3.25f - s.countdown) / 1.05f - (float)a.step; }

// Real seconds since the right moment of what is asked for now; negative = still to come.
float ArcadeTiming(const Arcade &a, const Simulation &s)
{
    const float rate = std::max(a.rate, 0.1f);
    switch (a.game)
    {
        case G_IGNITION: return a.step < 3 ? (ArcadeSweep(a, s) - a.zone[a.step]) * 1.05f / rate : 0.0f;
        case G_STAGING:
        {
            if (a.step == 0) return a.t - By(a, 1.9f, 1.55f, 1.25f);
            const float c = StagingClock(s);
            return ((c < 0.0f ? 0.0f : c) - (a.step == 1 ? 1.0f : 1.65f)) / rate;
        }
        case G_BOOSTBACK: return a.impactSpeed > 0.0f ? -ArcadeImpact(s) / a.impactSpeed : -9.0f;
        case G_LIGHT: return (Flown(a, s) - (a.step ? a.last : a.ideal)) / rate;
        case G_BURN: case G_FLIP: case G_ARMS: case G_CATCH: return (Flown(a, s) - a.ideal) / rate;
        default: return -9.0f;
    }
}

const char *ArcadeName(int k)
{
    static const char *NAMES[GAMES] = {"IGNITION", "MAX-Q", "HOT-STAGING", "BOOSTBACK", "FAILURE", "LANDING BURN", "BOOSTER CATCH", "RE-ENTRY", "THE FLIP", "RELIGHT", "FINAL APPROACH", "RUZSHIP CATCH"};
    return k >= 0 && k < GAMES ? NAMES[k] : "THE WHOLE FLIGHT";
}
const char *ArcadeLevelName(int level)
{
    static const char *NAMES[ARCADE_LEVELS] = {"EASY", "NORMAL", "HARD"};
    return NAMES[level];
}

bool ArcadePossible(int k, int planet)
{
    const bool air = PLANETS[planet].air >= 0.5f;
    return air || !(k == G_MAXQ || k == G_ENTRY || k == G_FLIP || k == G_LIGHT);
}

void BeginArcade(Arcade &a, Simulation &s, int level, int only, unsigned seed)
{
    s.anomalySeed = seed;               // which engine it is that goes out: the same one on the same flight
    a = Arcade{};
    a.on = true;
    a.level = level;
    a.only = only;
    a.seed = seed;
    for (int k = 0; k < GAMES; ++k) a.score[k] = (only < 0 || k == only) ? -1.0f : -2.0f;
    s.flipRoom = By(a, 1.9f, 1.4f, 1.0f);           // upright a little higher up: there is something to do
    // These two belong to the one before them.
    if (only == G_LIGHT) a.score[G_FLIP] = -1.0f;
    if (only == G_CATCH) a.score[G_GUIDE] = -1.0f;
}

bool ArcadeAlmost(Arcade &a, const Simulation &s)
{
    const int k = NextGame(a);
    a.probe -= 0.01f;
    if (k < 0 || Out(s, k)) return true;
    // A moment earlier than usual, so the picture has settled before it starts.
    switch (k)
    {
        case G_IGNITION: return s.counting && s.countdown < 5.0f;
        case G_MAXQ: return s.launched;
        case G_STAGING: return s.launched && s.boosterFuel <= StagingFuel(s) + 2.0f;
        case G_BOOSTBACK: return s.boosterPhase == FLIPPING;
        case G_ENTRY: return s.shipVelocity < 0.0f && s.shipEntry == 1 && s.shipY < ENTRY_FROM + 300.0f && BoosterDealtWith(s);
        case G_BURN: return s.boosterPhase == DESCENDING && Lull(a, s, k) < 1.0f && s.boosterVelocity < 0.0f;
        case G_ARMS: return s.boosterPhase == LANDING_BURN && s.boosterY < 52.0f;
        case G_FLIP: return s.shipEntry == 1 && s.shipVelocity < 0.0f && s.shipY < 330.0f + (AirOf(s) < 0.5f ? 900.0f : 0.0f);
        case G_GUIDE: return s.shipEntry == 2;
        default: return Due(a, s, k);
    }
}

void UpdateArcade(Arcade &a, Simulation &s, const ArcadeInput &in, float dt)
{
    a.sound = SOUND_NONE;
    a.impact = 0.0f;
    a.verdictT += dt; a.hitT += dt;
    a.probe -= dt;
    if (!a.on || dt <= 0.0f) return;
    Warm(a, -dt * By(a, 0.006f, 0.010f, 0.014f));

    if (s.handBurn == HAND_GO && s.boosterBurning) s.handBurn = HAND_AUTO;          // lit: from here on the autopilot flies it
    if (s.handArms == HAND_WAIT && s.boosterMissed) s.handArms = HAND_AUTO;
    if (s.handFlip == HAND_GO && s.shipEntry == 2) s.handFlip = HAND_AUTO;
    if (a.score[G_CATCH] >= 0.0f && s.handCatch == HAND_WAIT && fabsf(s.shipX) < 1.25f && fabsf(s.shipVX) < 2.0f) s.handCatch = HAND_AUTO;
    if (s.shipCatching || ShipDown(s)) { s.handSteer = s.gust = 0.0f; s.handCatch = HAND_AUTO; }
    else if (a.game != G_GUIDE && a.game != G_CATCH && s.handSteer > 0.0f) PlayGuide(a, s, ArcadeInput{false, false, in.x, 0.0f, 0}, 0.0f);     // still in the wind until the arms hold it

    // Lost in the middle of one.
    if (a.game >= 0 && ((a.game <= G_ARMS && a.game > G_STAGING && s.boosterCrashed) || (a.game >= G_ENTRY && s.shipCrashed) || (a.game > G_IGNITION && !s.launched)))
        Judge(a, 0.0f, "LOST");

    for (int k = 0; a.game < 0 && k < GAMES; ++k)
    {
        if (a.score[k] != -1.0f) continue;
        if (Out(s, k)) { a.score[k] = -2.0f; if (k == a.only) a.practised = true; continue; }
        if (Due(a, s, k)) Start(a, s, k);
        break;                      // one after the other
    }

    if (a.game >= 0)
    {
        a.t += dt;
        switch (a.game)
        {
            case G_IGNITION: PlayIgnition(a, s, in); break;
            case G_MAXQ: PlayMaxQ(a, s, in, dt); break;
            case G_STAGING: PlayStaging(a, s, in); break;
            case G_BOOSTBACK: PlayBoostback(a, s, in, dt); break;
            case G_FAULT: PlayFault(a, s, in); break;
            case G_BURN: PlayMoment(a, s, in, false); break;
            case G_ARMS: PlayArms(a, s, in); break;
            case G_ENTRY: PlayEntry(a, s, in, dt); break;
            case G_FLIP: PlayMoment(a, s, in, true); break;
            case G_LIGHT: PlayLight(a, s, in); break;
            default: PlayGuide(a, s, in, dt); break;
        }
    }
    PlayQuick(a, s, in, dt, NextGame(a));
    Pace(a, s, dt);

    if (a.finished) a.finishedT += dt;
    else if (BoosterDown(s) && ShipDown(s))
    {
        a.finished = true;
        for (float &k : a.score) if (k == -1.0f) k = -2.0f;
        const int b = s.boosterCaught ? (s.boosterMissed ? 700 : 1500) : (s.boosterSplashed ? 300 : 0), h = s.shipCaught ? 1500 : (s.shipSplashed ? 300 : 0);
        a.bonus = a.only >= 0 ? 0 : (int)((b + h) * Worth(a));
        if (s.shipCaught && s.boosterCaught) a.sound = SOUND_FANFARE;
    }
}

int ArcadeTotal(const Arcade &a) { return a.points + a.bonus; }
float ArcadeMultiplier(const Arcade &a) { return a.combo >= 8 ? 3.0f : (a.combo >= 5 ? 2.0f : (a.combo >= 3 ? 1.5f : 1.0f)); }

float ArcadeAverage(const Arcade &a)
{
    float sum = 0.0f;
    int n = 0;
    for (float k : a.score) if (k >= 0.0f) { sum += k; ++n; }
    return n ? sum / n : 0.0f;
}

const char *ArcadeGrade(const Arcade &a, const Simulation &s)
{
    static const char *G[] = {"S", "A", "B", "C", "D"};
    const float m = ArcadeAverage(a);
    int g = m >= 90.0f ? 0 : (m >= 78.0f ? 1 : (m >= 62.0f ? 2 : (m >= 45.0f ? 3 : 4)));
    if (!(s.boosterCaught && !s.boosterMissed && s.shipCaught)) g = std::max(g, 2);
    if (s.boosterCrashed && !s.boosterSplashed) g = std::max(g, 3);
    if (s.shipCrashed && !s.shipSplashed) g = std::max(g, 3);
    return G[g];
}

// Plays like somebody with this much skill: 1 = never off, 0 = hopeless.
ArcadeInput ArcadeBot(const Arcade &a, const Simulation &s, float skill, unsigned &dice)
{
    ArcadeInput in;
    auto roll = [&]() { dice = dice * 1664525u + 1013904223u; return (float)(dice >> 8) / 16777216.0f; };
    static float aim = 0.0f, hand = 0.0f, wait = 0.0f, seen[64] = {};
    static int was = -1, now60 = 0;
    const int now = a.game * 8 + a.step;
    if (now != was) { was = now; aim = (roll() + roll() - 1.0f) * 0.55f * (1.0f - skill); wait = 0.0f; hand = 0.0f; }
    const float off = ArcadeTiming(a, s), slack = 0.5f * (1.0f - skill);
    // It sees what was there 0.15 to 0.55 s ago, like anybody would.
    auto towards = [&](float d, float lead)
    {
        const int late = 9 + (int)(24.0f * (1.0f - skill));
        now60 = (now60 + 1) % 64;
        seen[now60] = d - lead;
        if (a.t < 0.6f) return 0.0f;
        const float e = seen[(now60 + 64 - late) % 64];
        if (roll() < 0.15f + 0.5f * skill) hand = fabsf(e) < 0.03f + 0.06f * slack ? 0.0f : (e > 0.0f ? 1.0f : -1.0f);
        return hand;
    };
    if (a.quick && a.quickT > 0.30f + 0.5f * (1.0f - skill) + 0.2f * (a.quickRed ? 1.0f : 0.0f))
        in.arrow = roll() < 0.35f * (1.0f - skill) ? 1 + (int)(roll() * 3.99f) : (a.quickRed ? Opposite(a.quick) : a.quick);
    switch (a.game)
    {
        case G_IGNITION: case G_STAGING: case G_BOOSTBACK: case G_BURN: case G_ARMS: case G_FLIP: in.press = in.held = off >= aim - 0.008f; break;
        case G_LIGHT: if (a.step) in.press = off >= aim - 0.008f; else in.held = off < aim; break;
        case G_MAXQ: in.x = towards(ArcadeBand(a, a.t + 0.1f) - a.mark, 0.16f * a.markV); break;
        case G_ENTRY: in.y = towards(ArcadeCorridor(a, a.t + 0.15f) - a.mark, 0.20f * a.markV); break;
        case G_FAULT: wait += 1.0f; if (wait > (a.level == ARCADE_HARD ? 15.0f : 18.0f) + 40.0f * (1.0f - skill)) { wait = 0.0f; in.arrow = roll() < 0.35f * (1.0f - skill) ? 1 + (int)(roll() * 3.99f) : Asked(a); } break;
        case G_CATCH: in.press = off >= aim - 0.008f; [[fallthrough]];
        default: if (s.handSteer > 0.0f) in.x = ClampF(ShipSide(s) * towards(-s.shipX * 0.3f, 0.18f * s.shipVX) , -1.0f, 1.0f); break;
    }
    return in;
}
