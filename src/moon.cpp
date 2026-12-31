// The mission to the Moon (see moon.h).

#include "moon.h"
#include "orbit.h"
#include "mars.h"
#include "conics.h"
#include "anomaly.h"
#include "util.h"

using namespace conics;

namespace
{
const double EARTH_RADIUS = 64000.0;                                        // as in orbit.cpp
const double MU_E = (double)PLANETS[2].g * EARTH_RADIUS * EARTH_RADIUS, MU_M = (double)PLANETS[0].g * MOON_RADIUS * MOON_RADIUS;
const double MOON_RATE = sqrt(MU_E / (MOON_AWAY * MOON_AWAY * MOON_AWAY));   // it is on a circle
const double MOON_SPEED = MOON_RATE * MOON_AWAY;
const double SOI = MOON_AWAY * pow(MU_M / MU_E, 0.4);                        // inside this only the Moon counts
const double MOON_START = 1.762;            // where it is at liftoff, chosen so that the way home opens soon after the landing
const double SITE = 1.22;                   // the landing site lies this far round from the middle of the near side

const double FAR_POINT = 1.02 * MOON_AWAY;  // of the way out
const double LOW_PASS = MOON_RADIUS + MOON_ORBIT, HOME_PASS = EARTH_RADIUS + 2580.0;     // aimed for: lowest points at the Moon, at the Earth
const double HOME_SPEED = 90.0;             // leaving the Moon's reach
const double DOWN_HEIGHT = 500.0;           // low point of the orbit, where the landing burn begins
const double BRAKE_TIME = 74.0;
const double GATE_X = 0.0, GATE_Y = 46.0, GATE_VY = -4.6;                    // where the landing burn ends, above the ground
const float VAC_BURN = 1.60f;               // as in orbit.cpp
const double SHORT_BY = -9000.0, LONG_BY = 6000.0;   // a miss of the tower that the entry can still make good
const float CREW_SHIP_FUEL = 60.0f;         // what is left in the ship that waited in lunar orbit
const double LEAD = 16.0;                   // time stops running this long before something happens

Body MoonAt(double t) { const double a = MoonAngle(t); return {Up(a) * MOON_AWAY, Along(a) * MOON_SPEED}; }

double Mu(bool luna) { return luna ? MU_M : MU_E; }
double Radius(bool luna) { return luna ? MOON_RADIUS : EARTH_RADIUS; }

// Coasts from the Earth until the Moon has it, and changes to the Moon's frame. False = it does not get there.
bool ReachMoon(Body &b, double &t)
{
    const double end = t + 90000.0, first = TimeTo(b, MU_E, MOON_AWAY - SOI, 1);
    if (Len(b.r) < MOON_AWAY - SOI) { if (first < 0.0) return false; Drift(b, MU_E, first); t += first; }
    for (int i = 0; i < 300 && t < end; ++i)
    {
        const Body m = MoonAt(t);
        const double gap = Len(b.r - m.r) - SOI;
        if (gap < 0.01) { b = {b.r - m.r, b.v - m.v}; return true; }
        const double step = std::max(gap / (Len(b.v) + MOON_SPEED), 1e-4);
        Drift(b, MU_E, step); t += step;
    }
    return false;
}
// The other way.
bool LeaveMoon(Body &b, double &t)
{
    const double wait = TimeTo(b, MU_M, SOI, 1);
    if (wait < 0.0) return false;
    Drift(b, MU_M, wait); t += wait;
    const Body m = MoonAt(t);
    b = {b.r + m.r, b.v + m.v};
    return true;
}

// ------------------------------------------------------------------ the ship's state
Body Read(const Simulation &s, double t)
{
    const double R = Radius(s.luna), a = (s.luna ? SiteAngle(t) : 0.0) + s.orbS / R;
    return {Up(a) * (R + s.orbY), Up(a) * s.orbVr + Along(a) * s.orbVt};
}
void Store(Simulation &s, const Body &b, double t)
{
    const double R = Radius(s.luna), r = Len(b.r), a = atan2(b.r.x, b.r.y) - (s.luna ? SiteAngle(t) : 0.0), old = s.orbS / R;
    const V2 up = b.r * (1.0 / r), along = {up.y, -up.x};
    s.orbY = r - R;
    s.orbS = (old + Turn(a - old)) * R;
    s.orbVr = Dot(b.v, up);
    s.orbVt = Dot(b.v, along);
}
void ChangeWorld(Simulation &s, bool luna)
{
    s.luna = luna;
    s.planet = luna ? 0 : 2;
    s.gravity = PLANETS[s.planet].g;
    s.orbS = 0.0;
}
// Without power, from clock t for dt seconds, changing over between Earth and Moon on the way.
void Coast(Simulation &s, double t, double dt)
{
    while (dt > 0.0)
    {
        const double step = s.orbY > 100000.0 ? std::min(dt, 60.0) : dt;
        Body b = Read(s, t);
        Drift(b, Mu(s.luna), step);
        t += step; dt -= step;
        const Body m = MoonAt(t);
        if (!s.luna && s.orbY > 2.0e6 && Len(b.r - m.r) < SOI) { ChangeWorld(s, true); b = {b.r - m.r, b.v - m.v}; }
        else if (s.luna && Len(b.r) > SOI) { ChangeWorld(s, false); b = {b.r + m.r, b.v + m.v}; }
        Store(s, b, t);
    }
}

void Enter(Simulation &s, OrbitPhase p) { s.orbit = p; s.orbitT = 0.0f; s.rush = false; }

float Share(int engines) { return engines >= 6 ? 1.0f : (engines >= 3 ? 0.5f : 0.25f); }
float FullThrust(const Simulation &s) { return ShipMaxAccel(s, s.shipFuel) * Share(ActiveShipEngines(s)) * (1.0f - s.shipDeadEngines / 6.0f); }

// ------------------------------------------------------------------ plans
// Speed that takes it from here to the far point of the way out.
double SpeedOut(double r) { return sqrt(2.0 * MU_E * (1.0 / r - 1.0 / (EARTH_RADIUS + 16000.0 + FAR_POINT))); }

Body Kick(Body b, double speed) { b.v = b.v * (speed / Len(b.v)); return b; }

// Finds the moment, from now, at which a burn for the Moon passes it at the right height. -1 = not this time round.
double PlanOutbound(const Simulation &s)
{
    const Body b = Read(s, s.clock);
    auto miss = [&](double wait, bool &hit)
    {
        Body q = b;
        double t = s.clock + wait;
        Drift(q, MU_E, wait);
        q = Kick(q, SpeedOut(Len(q.r)));
        hit = ReachMoon(q, t);
        return hit ? Aim(q, MU_M, LOW_PASS) : 0.0;
    };
    // About right: it arrives on the far side of the Earth when the Moon is there.
    const double r = Len(b.r), rate = sqrt(MU_E / (r * r * r));
    const Body k = Kick(b, SpeedOut(r));
    const double T = TimeTo(k, MU_E, MOON_AWAY, 1);
    const double lead = Round(MoonAngle(s.clock + T) - (ShipAngle(s) + HALF_TURN)), about = lead / (rate - MOON_RATE);
    for (int turn = 0; turn < 3; ++turn)
    {
        const double at = about + turn * TAU / (rate - MOON_RATE);
        double last = 0.0, lastT = -1.0;
        for (int i = -24; i <= 24; ++i)
        {
            const double w = at + i;
            bool hit;
            if (w < 12.0) continue;
            const double m = miss(w, hit);
            if (!hit) { lastT = -1.0; continue; }
            if (lastT >= 0.0 && (m > 0.0) != (last > 0.0))
            {
                double lo = lastT, hi = w;
                const bool up = m > 0.0;
                for (int j = 0; j < 50; ++j) { const double mid = 0.5 * (lo + hi); ((miss(mid, hit) > 0.0) == up ? hi : lo) = mid; }
                return 0.5 * (lo + hi);
            }
            last = m; lastT = w;
        }
    }
    return -1.0;
}

// Where it comes down after falling back from the Moon, as ground distance from the tower.
double HomeMiss(const Simulation &s, Body b)
{
    const double t = TimeTo(b, MU_E, EARTH_RADIUS + 14000.0, -1);
    if (t < 0.0) return 1e9;
    Drift(b, MU_E, t);
    Simulation e = s;
    ChangeWorld(e, false);
    Store(e, b, 0.0);
    return PredictEntry(e);
}

// The next burn for home: the direction decides how low it passes the Earth, the day of the
// month where on the Earth that is.
double PlanHome(const Simulation &s, double &miss)
{
    const Body b = Read(s, s.clock);
    auto leave = [&](double wait, Body &q, bool &ok)
    {
        q = b;
        double t = s.clock + wait;
        Drift(q, MU_M, wait);
        const double r = Len(q.r);
        q = Kick(q, sqrt(HOME_SPEED * HOME_SPEED - 2.0 * MU_M / SOI + 2.0 * MU_M / r));
        ok = LeaveMoon(q, t) && Dot(q.r, q.v) < 0.0;
        return ok ? Aim(q, MU_E, HOME_PASS) : 0.0;
    };
    const double r = Len(b.r), once = TAU / (sqrt(MU_M / (r * r * r)) - MOON_RATE);
    // In this turn round the Moon, and later turns.
    auto solve = [&](double from, Body &q)
    {
        double last = 0.0, lastT = -1.0;
        for (int i = 0; i <= 120; ++i)
        {
            const double w = from + once * i / 120.0;
            bool ok;
            const double m = leave(w, q, ok);
            if (!ok) { lastT = -1.0; continue; }
            if (lastT >= 0.0 && (m > 0.0) != (last > 0.0))
            {
                double lo = lastT, hi = w;
                const bool up = m > 0.0;
                for (int j = 0; j < 50; ++j) { const double mid = 0.5 * (lo + hi); ((leave(mid, q, ok) > 0.0) == up ? hi : lo) = mid; }
                leave(0.5 * (lo + hi), q, ok);
                return 0.5 * (lo + hi);
            }
            last = m; lastT = w;
        }
        return -1.0;
    };
    Body q;
    double wait = solve(30.0, q);
    if (wait < 0.0) return -1.0;
    miss = HomeMiss(s, q);
    if (miss > 1e8) return -1.0;
    // The place moves on as the Moon goes round the Earth: stay in orbit until the tower is in reach.
    for (int i = 0; i < 6 && (miss < SHORT_BY || miss > LONG_BY); ++i)
    {
        const double turns = std::max(ceil(Round((SHORT_BY - miss) / EARTH_RADIUS) / MOON_RATE / once), 1.0);
        const double later = solve(wait + (turns - 0.5) * once, q);
        if (later < 0.0) break;
        wait = later;
        miss = HomeMiss(s, q);
    }
    return wait;
}

// ------------------------------------------------------------------ attitude
void Attitude(Simulation &s, float want, float dt, float rate = 0.35f)
{
    s.shipPitchTarget = want;
    const float d = want - s.shipPitch, k = rate * dt * ClampF(fabsf(d) / 0.2f, 0.1f, 1.0f);
    s.shipPitch += ClampF(d, -k, k);
}
float PitchOf(const Simulation &s, V2 push, double t)      // of the hull, to push that way
{
    const double a = (s.luna ? SiteAngle(t) : 0.0) + s.orbS / Radius(s.luna);
    return (float)atan2(Dot(push, Along(a)), Dot(push, Up(a)));
}

// One step under power near the ground, in the frame of the ground.
void PoweredStep(Simulation &s, double aR, double aT, double h)
{
    const double R = MOON_RADIUS, g = PLANETS[0].g;
    struct Q { double y, x, vr, vt; };
    auto rate = [&](const Q &q) { const double r = R + q.y; return Q{q.vr, q.vt * R / r, q.vt * q.vt / r - g * R * R / (r * r) + aR, -q.vr * q.vt / r + aT}; };
    const Q o = {s.orbY, s.orbS, s.orbVr, s.orbVt}, d = rate(o);
    const Q e = rate({o.y + 0.5 * h * d.y, o.x + 0.5 * h * d.x, o.vr + 0.5 * h * d.vr, o.vt + 0.5 * h * d.vt});
    s.orbY += h * e.y; s.orbS += h * e.x; s.orbVr += h * e.vr; s.orbVt += h * e.vt;
}

double CircularAt(double r) { return sqrt(MU_M / r); }

// After a correction, or after coming into reach of the other world: when is the next thing to do?
void PlanCoast(Simulation &s)
{
    const Body b = Read(s, s.clock);
    if (s.orbit == ORB_OUTBOUND)
    {
        if (!s.luna) s.eventAt = s.trims == 0 ? s.clock + 2400.0 : 1e18;
        else if (s.trims < 2) s.eventAt = s.clock + 240.0;
        else
        {
            const double slow = sqrt(2.0 * (Energy(b, MU_M) + MU_M / LOW_PASS)) - CircularAt(LOW_PASS);
            s.eventAt = s.clock + TimeTo(b, MU_M, 0.0, 0) - 0.5 * slow / (0.75 * ShipMaxAccel(s, s.shipFuel) * Share(3));
        }
    }
    else if (s.orbit == ORB_HOMEBOUND)
    {
        if (s.luna) s.eventAt = 1e18;
        else if (s.trims == 0) s.eventAt = s.clock + 600.0;
        else
        {
            const double t = TimeTo(b, MU_E, EARTH_RADIUS + 16000.0, -1);
            s.eventAt = t < 0.0 ? 1e18 : s.clock + t;
        }
    }
}

// A course correction is due: work it out and turn to it.
void PlanTrim(Simulation &s)
{
    const double t = s.clock;
    const Body b = Read(s, t);
    V2 dv = {0, 0};
    if (s.orbit == ORB_OUTBOUND)
        dv = Correction(b, [&](Body q, bool &hit)
        {
            double at = t;
            hit = s.luna || ReachMoon(q, at);
            return hit ? Aim(q, MU_M, LOW_PASS) : 0.0;
        });
    else dv = Correction(b, [&](Body q, bool &hit) { hit = true; return Aim(q, MU_E, HOME_PASS); });
    ++s.trims;
    if (Len(dv) > 0.01 && s.shipFuel > 0.0f) { s.trimX = dv.x; s.trimY = dv.y; s.trimming = true; }
    else PlanCoast(s);
}
} // namespace

double MoonAngle(double clock) { return MOON_START + MOON_RATE * clock; }
double SiteAngle(double clock) { return MoonAngle(clock) + HALF_TURN + SITE; }       // the Moon always shows us the same side
double ShipAngle(const Simulation &s) { return MarsMission(s) ? MarsShipAngle(s) : (s.luna ? SiteAngle(s.clock) : 0.0) + s.orbS / Radius(s.luna); }

double EarthDistance(const Simulation &s)
{
    const Body b = Read(s, s.clock);
    return s.luna ? Len(b.r + MoonAt(s.clock).r) : Len(b.r);
}
static Heavenly See(const Simulation &s, V2 to, double radius)
{
    const V2 d = to - Read(s, s.clock).r;
    const double a = ShipAngle(s);
    return {atan2(Dot(d, Along(a)), Dot(d, Up(a))), Len(d), radius};
}
Heavenly SeeEarth(const Simulation &s) { return See(s, s.luna ? MoonAt(s.clock).r * -1.0 : V2{0, 0}, EARTH_RADIUS); }
Heavenly SeeMoon(const Simulation &s) { return See(s, s.luna ? V2{0, 0} : MoonAt(s.clock).r, MOON_RADIUS); }

const char *MoonPhaseName(const Simulation &s)
{
    if (s.trimming) return "COURSE CORRECTION";
    switch (s.orbit)
    {
        case ORB_MOON_WAIT: return "IN ORBIT";
        case ORB_MOON_BURN: return "BURN FOR THE MOON";
        case ORB_OUTBOUND: return s.luna ? "FALLING TO THE MOON" : "ON THE WAY";
        case ORB_MOON_BRAKE: return "LUNAR ORBIT BURN";
        case ORB_MOON_ORBIT: return "IN LUNAR ORBIT";
        case ORB_MOON_LOWER: return "DESCENT ORBIT BURN";
        case ORB_MOON_DOWN: return "COASTING DOWN";
        case ORB_DESCENT: return "LANDING BURN";
        case ORB_TOUCHDOWN: return "FINAL DESCENT";
        case ORB_SURFACE: return "ON THE MOON";
        case ORB_MOON_LIFTOFF: return "MOON LIFTOFF";
        case ORB_MOON_UP: return "COASTING UP";
        case ORB_MOON_ROUND: return "INSERTION BURN";
        case ORB_MOON_MEET: return s.orbitT < MEET_DOCK ? "CREW SHIP COMING" : "CHANGING SHIPS";
        case ORB_HOME_WAIT: return "IN LUNAR ORBIT";
        case ORB_HOME_BURN: return "BURN FOR HOME";
        case ORB_HOMEBOUND: return "ON THE WAY HOME";
        default: return "";
    }
}

const char *MoonNextName(const Simulation &s)
{
    switch (s.orbit)
    {
        case ORB_MOON_WAIT: return "BURN FOR THE MOON";
        case ORB_OUTBOUND: return !s.luna ? (s.trims == 0 ? "COURSE CORRECTION" : "GRAVITY OF THE MOON") : (s.trims < 2 ? "COURSE CORRECTION" : "LUNAR ORBIT BURN");
        case ORB_MOON_ORBIT: return "DESCENT BURN";
        case ORB_MOON_DOWN: return "LANDING BURN";
        case ORB_DESCENT: return "OVER THE SITE";
        case ORB_SURFACE: return "LIFTOFF";
        case ORB_MOON_UP: return "ORBIT BURN";
        case ORB_HOME_WAIT: return "BURN FOR HOME";
        case ORB_HOMEBOUND: return s.luna ? "GRAVITY OF THE EARTH" : (s.trims == 0 ? "COURSE CORRECTION" : "ENTRY");
        default: return "";
    }
}

void BeginMoonFlight(Simulation &s)
{
    Enter(s, ORB_MOON_WAIT);
    s.shipEngineCutoff = false;
    s.trims = 0;
    s.eventAt = 0.0;
}

bool CanRush(const Simulation &s)
{
    if (MarsMission(s)) return MarsCanRush(s);
    if (!MoonMission(s) || s.trimming || s.shipCrashed) return false;
    if (!(s.boosterCaught || s.boosterCrashed || s.boosterSplashed)) return false;
    switch (s.orbit)
    {
        case ORB_MOON_WAIT: case ORB_OUTBOUND: case ORB_MOON_ORBIT: case ORB_MOON_DOWN: case ORB_MOON_UP: case ORB_HOME_WAIT: case ORB_HOMEBOUND: return ToNextEvent(s) > LEAD;
        default: return false;
    }
}
double ToNextEvent(const Simulation &s)
{
    if (MarsMission(s)) return MarsNextEvent(s);
    if (s.orbit == ORB_SURFACE) return s.boardClock >= 0.0 ? s.boardClock + BOARDING - s.clock : -1.0;
    if (s.eventAt <= 0.0) return -1.0;
    if (s.eventAt < 1e17) return s.eventAt - s.clock;
    // Nothing planned before it changes over to the other world.
    const Body b = Read(s, s.clock);
    if (s.luna) { const double t = TimeTo(b, MU_M, SOI, 1); return t < 0.0 ? 1e6 : t + LEAD + 1.0; }
    Body q = b;
    double t = s.clock;
    if (s.orbit == ORB_OUTBOUND && ReachMoon(q, t)) return t - s.clock + LEAD + 1.0;
    return 1e6;
}
double Rush(Simulation &s, double want)
{
    if (MarsMission(s)) return MarsRush(s, want);
    if (!CanRush(s)) { s.rush = false; return 0.0; }
    const double left = ToNextEvent(s) - LEAD, dt = std::min(want, left);
    const bool luna = s.luna;
    Coast(s, s.clock, dt);
    s.clock += dt;
    s.missionTime = (float)s.clock;
    s.orbitT += (float)dt;
    s.tankerX += s.tankerVX * (float)dt; s.tankerY += s.tankerVY * (float)dt;
    s.windowTime = std::max(s.windowTime - (float)dt, 0.0f);
    Attitude(s, 1.5708f, (float)std::min(dt, 0.12));
    // One word from the player is enough for a whole crossing: it goes on after a course correction.
    const bool crossing = (s.orbit == ORB_OUTBOUND && !(s.luna && s.trims >= 2)) || (s.orbit == ORB_HOMEBOUND && (s.luna || s.trims == 0));
    if (dt >= left - 0.001 && !crossing) s.rush = false;
    if (s.luna != luna) PlanCoast(s);
    return dt;
}

double RushPace(const Simulation &s, float dt)
{
    if (MarsMission(s)) return MarsPace(s) * dt;
    return (ToNextEvent(s) - LEAD) * (1.0 - exp(-dt / 1.3)) + 45.0 * dt;
}

void MoonAction(Simulation &s)
{
    if (s.orbit == ORB_SURFACE) { s.deorbitNow = true; return; }
    if (CanRush(s)) { s.rush = !s.rush; return; }
    s.deorbitNow = true;                    // the burn that is waiting for a word from the player
}

void UpdateMoonFlight(Simulation &s, float dt)
{
    s.orbitT += dt;
    const double t0 = s.clock - dt;          // the clock has moved already
    const float t = s.orbitT;
    const bool fuel = s.shipFuel > 0.0f && !s.shipEngineCutoff;
    const float full = FullThrust(s);
    float thr = 0.0f;
    bool powered = false;                    // done its own step
    const bool corrected = s.trimming;
    double pushX = 0.0, pushY = 0.0;         // thrust along fixed axes
    auto go = [&]() { const bool g = s.autoEntry || s.deorbitNow; s.deorbitNow = false; return g; };
    auto burnAlong = [&](V2 dir, double left) // straight that way, and exactly as much as is left
    {
        const double k = std::min((double)full * dt, left);
        thr = (float)(k / (full * dt));
        const V2 p = dir * (k / dt / Len(dir));
        pushX = p.x; pushY = p.y;
    };
    s.windowTime = s.eventAt > 0.0 && s.eventAt < 1e17 ? (float)std::max(s.eventAt - s.clock, 0.0) : 0.0f;

    if (s.trimming)
    {
        const V2 d = {s.trimX, s.trimY};
        const double left = Len(d);
        const float want = PitchOf(s, d, t0);
        Attitude(s, want, dt, 0.5f);
        if (!fuel) s.trimming = false;
        else if (fabsf(want - s.shipPitch) < 0.02f)
        {
            const double k = std::min(std::min(0.35, 0.05 + 0.12 * left) * full * dt, left);
            thr = (float)(k / (full * dt));
            const V2 p = d * (k / dt / left);
            pushX = p.x; pushY = p.y;
            s.trimX -= p.x * dt; s.trimY -= p.y * dt;
            if (left - k < 1e-7) { s.trimming = false; s.trimX = s.trimY = 0.0; }
        }
    }
    else switch (s.orbit)
    {
        case ORB_MOON_WAIT:
        {
            if (s.eventAt <= 0.0)
            {
                const double wait = PlanOutbound(s);
                if (wait < 0.0) { s.orbit = ORB_WAIT; s.orbitFailed = true; break; }        // cannot happen from a round orbit
                const double r = EARTH_RADIUS + s.orbY;
                s.eventAt = s.clock + wait - 0.5 * (SpeedOut(r) - sqrt(MU_E / r)) / (0.75 * ShipMaxAccel(s, std::max(s.shipFuel - 12.0f, 0.0f)));
            }
            Attitude(s, 1.5708f, dt);
            s.tankerX += s.tankerVX * dt; s.tankerY += s.tankerVY * dt;
            if (s.clock >= s.eventAt)
            {
                if (go()) { Enter(s, ORB_MOON_BURN); s.eventAt = 0.0; }
                else if (s.clock > s.eventAt + 4.0) s.eventAt = 0.0;                         // missed it: next time round
            }
            else if (s.eventAt - s.clock > LEAD) s.deorbitNow = false;
            break;
        }
        case ORB_MOON_BURN:
        {
            Attitude(s, (float)atan2(s.orbVt, s.orbVr), dt, 0.5f);
            const double r = EARTH_RADIUS + s.orbY, v = sqrt(s.orbVr * s.orbVr + s.orbVt * s.orbVt), left = SpeedOut(r) - v;
            if (left <= 1e-6 || !fuel) { Enter(s, ORB_OUTBOUND); s.trims = 0; PlanCoast(s); break; }
            const Body b = Read(s, t0);
            const double k = std::min(0.75 * full * dt, left);
            thr = (float)(k / (full * dt));
            const V2 p = b.v * (k / dt / Len(b.v));
            pushX = p.x; pushY = p.y;
            break;
        }
        case ORB_OUTBOUND:
        case ORB_HOMEBOUND:
        {
            Attitude(s, 1.5708f, dt, 0.25f);
            const bool out = s.orbit == ORB_OUTBOUND;
            if (out && !s.luna && s.trims > 0 && s.orbVr < 0.0 && s.orbY < 1.5e6)       // it never got there
            {
                Enter(s, ORB_HOMEBOUND);
                s.orbitFailed = true;
                s.trims = 0;
                PlanCoast(s);
                break;
            }
            if (s.clock >= s.eventAt)
            {
                if (out && s.trims < (s.luna ? 2 : 1)) { if (s.luna) s.trims = 1; PlanTrim(s); }
                else if (out && s.luna) { Enter(s, ORB_MOON_BRAKE); s.eventAt = 0.0; }
                else if (!out && s.trims == 0) PlanTrim(s);
                else if (!out && !s.luna) { Enter(s, ORB_ENTRY); s.eventAt = 0.0; s.predictT = 0.0f; }
            }
            // Turn round in time for the burn into orbit.
            if (out && s.luna && s.trims >= 2 && s.eventAt - s.clock < LEAD) Attitude(s, -1.5708f, dt, 0.5f);
            break;
        }
        case ORB_MOON_BRAKE:
        {
            const double r = MOON_RADIUS + s.orbY, fast = s.orbVt - CircularAt(r);
            const double aR = -0.25 * s.orbVr + MU_M / (r * r) - s.orbVt * s.orbVt / r;
            if (fast <= 1e-4 || !fuel) { s.moonOrbited = fuel; s.orbitFailed = !fuel; if (fuel) s.orbVt = CircularAt(r); Enter(s, fuel ? ORB_MOON_ORBIT : ORB_HOMEBOUND); s.eventAt = 0.0; if (!fuel) PlanCoast(s); break; }
            const double aT = -std::min(std::min((double)fast / dt, 0.75 * full), 0.4 + 0.9 * fast);
            Attitude(s, (float)atan2(aT, aR), dt, 0.5f);
            thr = (float)(sqrt(aR * aR + aT * aT) / full);
            const double a = ShipAngle(s);
            const V2 p = Up(a) * aR + Along(a) * aT;
            pushX = p.x; pushY = p.y;
            break;
        }
        case ORB_MOON_ORBIT:
        {
            // Half a turn before the place where the landing burn begins.
            Attitude(s, s.eventAt > 0.0 && s.eventAt - s.clock < LEAD ? -1.5708f : 1.5708f, dt, 0.4f);
            const double low = MOON_RADIUS + DOWN_HEIGHT;
            const double brake = 0.5 * CircularAt(low) * sqrt(2.0 * LOW_PASS / (LOW_PASS + low)) * BRAKE_TIME * MOON_RADIUS / low + 180.0;
            if (s.eventAt <= 0.0 && t > 6.0f)
            {
                const double ground = s.orbVt * MOON_RADIUS / (MOON_RADIUS + s.orbY), once = TAU * MOON_RADIUS;
                double left = -brake - 0.5 * once - s.orbS;
                left -= once * floor(left / once);
                if (left / ground < 22.0) left += once;
                s.eventAt = s.clock + left / ground;
            }
            if (s.eventAt > 0.0 && s.clock >= s.eventAt)
            {
                if (go()) { Enter(s, ORB_MOON_LOWER); s.eventAt = 0.0; }
                else if (s.clock > s.eventAt + 4.0) s.eventAt = 0.0;
            }
            else if (s.eventAt - s.clock > LEAD) s.deorbitNow = false;
            break;
        }
        case ORB_MOON_LOWER:
        {
            Attitude(s, -1.5708f, dt, 0.5f);
            const double r = MOON_RADIUS + s.orbY, low = MOON_RADIUS + DOWN_HEIGHT, left = s.orbVt - sqrt(2.0 * MU_M * low / (r * (r + low)));
            if (left <= 1e-3 || !fuel)
            {
                Enter(s, ORB_MOON_DOWN);
                const double a = 0.5 * (r + low);
                s.eventAt = s.clock + HALF_TURN * sqrt(a * a * a / MU_M);
                break;
            }
            burnAlong(Along(ShipAngle(s)) * -1.0, std::min(left, 0.45 * full * dt));
            break;
        }
        case ORB_MOON_DOWN:
        {
            Attitude(s, s.eventAt - s.clock < 24.0 ? -1.5708f : 1.5708f, dt, 0.4f);
            const double x = MOON_RADIUS * Turn(s.orbS / MOON_RADIUS), v = s.orbVt * MOON_RADIUS / (MOON_RADIUS + s.orbY);
            if (x < 0.0 && x > -0.5 * v * BRAKE_TIME && s.orbY < 3.0 * DOWN_HEIGHT)
            {
                Enter(s, ORB_DESCENT);
                s.orbS = x;
                s.eventAt = s.clock + BRAKE_TIME;
            }
            break;
        }
        case ORB_DESCENT:
        {
            // Least effort to be at the gate at the right speed when the time is up.
            const double left = std::max(s.eventAt - s.clock, 0.4), r = MOON_RADIUS + s.orbY, k = MOON_RADIUS / r, floor0 = GROUND_Y + LEG_HEIGHT;
            const double vx = s.orbVt * k, g = MU_M / (r * r) - s.orbVt * s.orbVt / r;
            const double zx = GATE_X - s.orbS - vx * left, zy = GATE_Y + floor0 - s.orbY - s.orbVr * left + 0.5 * g * left * left;
            double aT = 6.0 * zx / (left * left) + 2.0 * vx / left, aR = 6.0 * zy / (left * left) - 2.0 * (GATE_VY - s.orbVr + g * left) / left;
            const double a = sqrt(aR * aR + aT * aT), top = 0.95 * full;
            if (a > top) { aR *= top / a; aT *= top / a; }
            aR = std::max(aR, 0.05);
            Attitude(s, (float)atan2(aT, aR), dt, 0.6f);
            // The engines push where the hull points; the thrusters make up the rest.
            thr = fuel ? (float)std::min(sqrt(aR * aR + aT * aT) / full, 1.0) : 0.0f;
            if (!fuel) aR = aT = 0.0;
            PoweredStep(s, aR, aT, dt);
            powered = true;
            if (left <= 0.45) { Enter(s, ORB_TOUCHDOWN); s.eventAt = 0.0; }
            break;
        }
        case ORB_TOUCHDOWN:
        {
            const double h = s.orbY - (GROUND_Y + LEG_HEIGHT), g = PLANETS[0].g;
            double aR, aT;
            if (s.autoEntry)
            {
                const double fall = -ClampF(0.11f * (float)h + 0.28f, 0.28f, 5.0f);
                aR = g + 1.6 * (fall - s.orbVr) - (fall > -5.0 && fall < -0.28 ? 0.11 * s.orbVr : 0.0);
                aT = ClampF((float)(-0.10 * s.orbS - 0.75 * s.orbVt), -0.45f, 0.45f);
            }
            else
            {
                aR = s.thrustKey > 0.1f ? g + 1.6 * s.thrustKey : (s.thrustKey < -0.1f ? g * (1.0 + s.thrustKey) : g);
                aT = fabsf(s.shipSteer) > 0.01f ? 0.55 * s.shipSteer : (s.lateralAssist ? ClampF(-0.5f * (float)s.orbVt, -0.35f, 0.35f) : 0.0f);
                if (fabs(s.orbS) > 30.0) aT = ClampF((float)(-0.05 * s.orbS - 0.6 * s.orbVt), -0.6f, 0.6f);      // the level ground ends there
            }
            aR = std::max(aR, 0.0);
            if (!fuel) aR = aT = 0.0;
            Attitude(s, aR > 0.01 ? (float)atan2(aT, std::max(aR, 1.0)) : s.shipPitch, dt, 0.5f);
            thr = (float)std::min(sqrt(aR * aR + aT * aT) / full, 1.0);
            PoweredStep(s, aR, aT, dt);
            powered = true;
            if (s.orbY <= GROUND_Y + LEG_HEIGHT)
            {
                s.moonSpeed = (float)sqrt(s.orbVr * s.orbVr + s.orbVt * s.orbVt);
                s.orbY = GROUND_Y + LEG_HEIGHT;
                const bool soft = s.orbVr > -2.2 && fabs(s.orbVt) < 1.4 && fabsf(s.shipPitch) < 0.30f;
                s.orbVr = s.orbVt = 0.0;
                thr = 0.0f;
                if (soft) { s.moonLanded = true; s.landClock = s.clock; s.boardClock = -1.0; s.moonX = (float)s.orbS; s.shake = std::max(s.shake, 0.12f + 0.2f * s.moonSpeed); s.deorbitNow = false; Enter(s, ORB_SURFACE); }
                else { s.shipY = (float)s.orbY; s.shipCrashed = s.shipExplodeEvent = true; s.shipThrottleActual = 0.0f; return; }
            }
            break;
        }
        case ORB_SURFACE:
        {
            Attitude(s, 0.0f, dt, 0.10f);
            powered = true;
            // First the crew comes back; they need some time outside before that.
            if (s.boardClock < 0.0 && (s.deorbitNow || (s.autoEntry && t > 95.0f - BOARDING))) s.boardClock = std::max(s.clock, s.landClock + 42.0);
            s.deorbitNow = false;
            if (s.boardClock >= 0.0 && s.clock >= s.boardClock + BOARDING) { s.moonLeft = true; Enter(s, ORB_MOON_LIFTOFF); }
            break;
        }
        case ORB_MOON_LIFTOFF:
        {
            const double r = MOON_RADIUS + s.orbY, E = 0.5 * (s.orbVr * s.orbVr + s.orbVt * s.orbVt) - MU_M / r, h = r * s.orbVt;
            const double a = -MU_M / (2.0 * E), top = a * (1.0 + sqrt(std::max(0.0, 1.0 - h * h / (MU_M * a))));
            Attitude(s, 1.42f * Smooth01((t - 2.5f) / 10.0f), dt, 0.30f);
            thr = 0.55f * Smooth01(t / 0.7f);
            const double p = fuel ? thr * full : 0.0;
            PoweredStep(s, p * cosf(s.shipPitch), p * sinf(s.shipPitch), dt);
            if (s.orbY < GROUND_Y + LEG_HEIGHT) { s.orbY = GROUND_Y + LEG_HEIGHT; s.orbVr = std::max(s.orbVr, 0.0); }
            powered = true;
            if (E < 0.0 && top >= LOW_PASS)
            {
                Enter(s, ORB_MOON_UP);
                Body b = Read(s, s.clock);
                s.eventAt = s.clock + TimeTo(b, MU_M, 0.0, 0) - 0.5 * TAU * sqrt(a * a * a / MU_M);      // the high point, or close to it
                if (s.eventAt < s.clock) s.eventAt += TAU * sqrt(a * a * a / MU_M);
                s.eventAt -= 0.5 * (CircularAt(LOW_PASS) - h / LOW_PASS) / (0.45 * full);
            }
            break;
        }
        case ORB_MOON_UP:
            Attitude(s, 1.5708f, dt, 0.25f);
            if (s.clock >= s.eventAt || (t > 5.0f && s.orbVr <= 0.0)) { Enter(s, ORB_MOON_ROUND); s.eventAt = 0.0; }
            break;
        case ORB_MOON_ROUND:
        {
            const double r = MOON_RADIUS + s.orbY, slow = CircularAt(r) - s.orbVt;
            const double aR = -0.35 * s.orbVr + MU_M / (r * r) - s.orbVt * s.orbVt / r;
            if (slow <= 1e-4 || !fuel) { if (fuel) { s.orbVt = CircularAt(r); } Enter(s, ORB_MOON_MEET); s.eventAt = 0.0; break; }
            const double aT = std::min(std::min(slow / dt, 0.45 * full), 0.4 + 0.9 * slow);
            Attitude(s, (float)atan2(aT, aR), dt, 0.5f);
            thr = (float)(sqrt(aR * aR + aT * aT) / full);
            const V2 p = Up(ShipAngle(s)) * aR + Along(ShipAngle(s)) * aT;
            pushX = p.x; pushY = p.y;
            break;
        }
        case ORB_MOON_MEET:
        {
            // It has waited here all the time. It comes from behind and below and docks belly down.
            Attitude(s, 1.5708f, dt);
            const float p = ClampF(1.0f - t / MEET_DOCK, 0.0f, 1.0f);
            s.tankerX = -95.0f * powf(p, 2.4f);
            s.tankerY = -DOCK_GAP - 9.0f * Smooth01(p / 0.35f) - 12.0f * p * p;
            s.tankerVX = s.tankerVY = 0.0f;
            if (t < MEET_END) break;
            s.crewMoved = true;             // from here on everything is about the other ship
            s.tankerX = 0.0f; s.tankerY = DOCK_GAP;
            s.shipFuel = CREW_SHIP_FUEL;
            s.shipScorch = 0.0f;
            s.shipDeadEngines = 0;
            if (s.shipAnomaly == SHIP_ANOM_ENGINE) { s.shipAnomaly = SHIP_ANOM_NONE; s.shipAnomalyActive = false; }
            Enter(s, ORB_HOME_WAIT);
            break;
        }
        case ORB_HOME_WAIT:
        {
            Attitude(s, 1.5708f, dt);
            s.tankerVY = std::min(s.tankerVY + 0.22f * dt, 1.1f);          // the lander is left behind
            s.tankerVX = std::max(s.tankerVX - 0.05f * dt, -0.4f);
            s.tankerX += s.tankerVX * dt; s.tankerY += s.tankerVY * dt;
            if (s.eventAt <= 0.0 && t > 6.0f)
            {
                double miss = 0.0;
                const double wait = PlanHome(s, miss), r = MOON_RADIUS + s.orbY;
                s.landingMiss = (float)miss;
                const double dv = sqrt(HOME_SPEED * HOME_SPEED - 2.0 * MU_M / SOI + 2.0 * MU_M / r) - s.orbVt;
                s.eventAt = wait < 0.0 ? s.clock + 700.0 : s.clock + wait - 0.5 * dv / (0.75 * full);
                if (wait < 0.0) s.orbitT = -680.0f;                                          // look again later
            }
            if (s.eventAt > 0.0 && s.clock >= s.eventAt)
            {
                if (go()) { Enter(s, ORB_HOME_BURN); s.eventAt = 0.0; }
                else if (s.clock > s.eventAt + 4.0) s.eventAt = 0.0;
            }
            else if (s.eventAt - s.clock > LEAD) s.deorbitNow = false;
            break;
        }
        case ORB_HOME_BURN:
        {
            const double r = MOON_RADIUS + s.orbY, v = sqrt(s.orbVr * s.orbVr + s.orbVt * s.orbVt), left = sqrt(HOME_SPEED * HOME_SPEED - 2.0 * MU_M / SOI + 2.0 * MU_M / r) - v;
            Attitude(s, (float)atan2(s.orbVt, s.orbVr), dt, 0.5f);
            if (left <= 1e-6 || !fuel) { Enter(s, ORB_HOMEBOUND); s.trims = 0; PlanCoast(s); break; }
            const Body b = Read(s, t0);
            burnAlong(b.v, std::min(left, 0.75 * full * dt));
            break;
        }
        default: break;
    }

    if (s.trimming && !fuel) thr = 0.0f;
    if (!powered)
    {
        const bool luna = s.luna;
        if (thr > 0.0f)
        {
            // Half a step of coasting, the push, and the other half.
            const V2 push = {pushX * dt, pushY * dt};
            Body b = Read(s, t0);
            Drift(b, Mu(s.luna), 0.5 * dt);
            b.v = b.v + push;
            Drift(b, Mu(s.luna), 0.5 * dt);
            Store(s, b, s.clock);
        }
        else Coast(s, t0, dt);
        if (s.luna != luna) PlanCoast(s);
        else if (corrected && !s.trimming) PlanCoast(s);
    }
    s.shipThrottleActual = thr;
    s.shipFuel = std::max(0.0f, s.shipFuel - VAC_BURN * ShipBurn(s) * thr * Share(ActiveShipEngines(s)) * dt);
    s.shipG = thr * full / 9.81f;
    s.shipHeat *= expf(-0.9f * dt);
    s.shipRoll += ClampF(0.0f - s.shipRoll, -0.35f * dt, 0.35f * dt);

    {
        double high, low;
        OrbitApsides(s, high, low);
        s.orbitHigh = (float)std::min(high, 9e6);
        s.orbitLow = (float)std::max(low, -Radius(s.luna));
    }
    // On screen it stays at one height far out in space, and moves over the ground near it.
    const float before = s.shipX;
    s.shipY = (float)std::min(s.orbY, 16000.0);
    s.shipVelocity = s.orbY < 16000.0 ? (float)s.orbVr : 0.0f;
    if (NearMoonGround(s)) { s.shipVX = (float)s.orbVt; s.shipX = MOON_SITE_X + (float)s.orbS; }
    else s.shipVX = 0.0f;
    s.shipShift = fabsf(s.shipX - before) > 50.0f ? s.shipX - before : 0.0f;

    if (s.orbY <= GROUND_Y && s.orbit != ORB_SURFACE)
    {
        s.shipY = GROUND_Y; s.shipCrashed = s.shipExplodeEvent = true; s.shipThrottleActual = 0.0f;
    }
}

void MoonPath(const Simulation &s, std::vector<MoonPoint> &out)
{
    out.clear();
    Body b = Read(s, s.clock);
    double t = s.clock;
    bool luna = s.luna;
    const double end = t + (luna && Energy(b, MU_M) < 0.0 ? std::min(TAU * sqrt(pow(MU_M / (-2.0 * Energy(b, MU_M)), 3.0) / MU_M), 90000.0) : 95000.0);
    out.push_back({0.0, b.r.x, b.r.y, luna});
    for (int i = 0; i < 700 && t < end; ++i)
    {
        const double r = Len(b.r), mu = Mu(luna), step = std::min(0.045 * sqrt(r * r * r / mu), end - t);
        Drift(b, mu, step); t += step;
        const Body m = MoonAt(t);
        if (!luna && Len(b.r - m.r) < SOI) { luna = true; b = {b.r - m.r, b.v - m.v}; }
        else if (luna && Len(b.r) > SOI) { luna = false; b = {b.r + m.r, b.v + m.v}; }
        out.push_back({t - s.clock, b.r.x, b.r.y, luna});
        if (Len(b.r) < Radius(luna)) break;
    }
}
