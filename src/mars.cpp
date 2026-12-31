// The mission to Mars (see mars.h).

#include "mars.h"
#include "orbit.h"
#include "conics.h"
#include "util.h"

using namespace conics;

namespace
{
const double EARTH_R = 64000.0;                                             // as in orbit.cpp
const double MU_E = (double)PLANETS[2].g * EARTH_R * EARTH_R, MU_A = (double)PLANETS[1].g * MARS_RADIUS * MARS_RADIUS, MU_S = 1.32712e17;
const double EARTH_RATE = sqrt(MU_S / (EARTH_ORBIT * EARTH_ORBIT * EARTH_ORBIT)), MARS_RATE = sqrt(MU_S / (MARS_ORBIT * MARS_ORBIT * MARS_ORBIT));      // on circles
const double EARTH_SOI = EARTH_ORBIT * pow(MU_E / MU_S, 0.4), MARS_SOI = MARS_ORBIT * pow(MU_A / MU_S, 0.4);
const double SUN_MEASURE = 1.0e10;          // heights out there are counted from this distance

const double AWAY_SPEED = 320.0;            // what is left of the speed far away from the Earth
const double FIRST_WAIT = 105.0;            // from the end of the refuelling to the middle of the burn
const double ENTRY_PASS = MARS_RADIUS + 1880.0;     // lowest point it aims for
const double GATE = 14000.0;                // height at which the entry begins
const float VAC_BURN = 1.60f;               // as in orbit.cpp
const double LEAD = 16.0;                   // time stops running this long before something happens
const double SHORT_LEAD = 4.0;              // and this long before a mere course correction
const double DAY = 86400.0;
const float BOIL_OFF = 30.0f;               // propellant lost on the way

double Mu(int realm) { return realm == REALM_SUN ? MU_S : (realm == REALM_MARS ? MU_A : MU_E); }
double Measure(int realm) { return realm == REALM_SUN ? SUN_MEASURE : (realm == REALM_MARS ? MARS_RADIUS : EARTH_R); }
double Turned(const Simulation &s) { return s.realm == REALM_MARS ? s.marsTurn : 0.0; }      // of the ground below

Body Circle(double angle, double r, double rate) { return {Up(angle) * r, Along(angle) * (r * rate)}; }
Body EarthAt(const Simulation &s, double t) { return Circle(s.earthPhase + EARTH_RATE * t, EARTH_ORBIT, EARTH_RATE); }
Body MarsAt(const Simulation &s, double t) { return Circle(s.marsPhase + MARS_RATE * t, MARS_ORBIT, MARS_RATE); }

Body Read(const Simulation &s)
{
    const double R = Measure(s.realm), a = Turned(s) + s.orbS / R;
    return {Up(a) * (R + s.orbY), Up(a) * s.orbVr + Along(a) * s.orbVt};
}
void Store(Simulation &s, const Body &b)
{
    const double R = Measure(s.realm), r = Len(b.r), a = atan2(b.r.x, b.r.y) - Turned(s), old = s.orbS / R;
    const V2 up = b.r * (1.0 / r), along = {up.y, -up.x};
    s.orbY = r - R;
    s.orbS = (old + Turn(a - old)) * R;
    s.orbVr = Dot(b.v, up);
    s.orbVt = Dot(b.v, along);
}
void ChangeRealm(Simulation &s, int realm)
{
    s.realm = realm;
    s.planet = realm == REALM_EARTH ? 2 : 1;
    s.gravity = PLANETS[s.planet].g;
    s.orbS = 0.0;
}

// Flies round the Sun until Mars has it, and changes to Mars. False = it does not get there.
bool ReachMars(const Simulation &s, Body &b, double &t)
{
    const double first = TimeTo(b, MU_S, MARS_ORBIT - MARS_SOI, 1);
    if (Len(b.r) < MARS_ORBIT - MARS_SOI) { if (first < 0.0) return false; Drift(b, MU_S, first); t += first; }
    const double end = t + 30.0 * DAY;
    for (int i = 0; i < 400 && t < end; ++i)
    {
        const Body m = MarsAt(s, t);
        const V2 d = b.r - m.r, v = b.v - m.v;
        const double gap = Len(d) - MARS_SOI;
        if (gap < 0.01) { b = {d, v}; return true; }
        if (Dot(d, v) > 0.0) return false;          // it is moving away again
        const double step = std::max(gap / (1.1 * Len(v) + 5.0), 1e-3);
        Drift(b, MU_S, step); t += step;
    }
    return false;
}

// Without power, from clock t for dt seconds, changing over from the Earth to the Sun to Mars on the way.
void Coast(Simulation &s, double t, double dt)
{
    while (dt > 0.0)
    {
        Body b = Read(s);
        double step = dt;
        if (s.realm == REALM_EARTH && s.orbY > 200000.0) step = std::min(dt, std::max(0.8 * (EARTH_SOI - Len(b.r)) / (Len(b.v) + 5.0), 20.0));
        else if (s.realm == REALM_SUN)
        {
            const Body m = MarsAt(s, t);
            step = std::min(dt, std::max(0.8 * (Len(b.r - m.r) - MARS_SOI) / (Len(b.v - m.v) + 5.0), 20.0));
        }
        Drift(b, Mu(s.realm), step);
        t += step; dt -= step;
        if (s.realm == REALM_EARTH && Len(b.r) > EARTH_SOI)
        {
            const Body e = EarthAt(s, t);
            ChangeRealm(s, REALM_SUN);
            b = {b.r + e.r, b.v + e.v};
        }
        else if (s.realm == REALM_SUN)
        {
            const Body m = MarsAt(s, t);
            if (Len(b.r - m.r) < MARS_SOI) { ChangeRealm(s, REALM_MARS); b = {b.r - m.r, b.v - m.v}; }
        }
        Store(s, b);
    }
}

void Enter(Simulation &s, OrbitPhase p) { s.orbit = p; s.orbitT = 0.0f; s.rush = false; }

float Share(int engines) { return engines >= 6 ? 1.0f : (engines >= 3 ? 0.5f : 0.25f); }
float FullThrust(const Simulation &s) { return ShipMaxAccel(s, s.shipFuel) * Share(ActiveShipEngines(s)) * (1.0f - s.shipDeadEngines / 6.0f); }

// ------------------------------------------------------------------ plans
double SpeedOut(double r) { return sqrt(AWAY_SPEED * AWAY_SPEED + 2.0 * MU_E / r); }
Body Kick(Body b, double speed) { b.v = b.v * (speed / Len(b.v)); return b; }
// How far round it still flies after the burn, until it is on its final heading.
double Bend(double r) { return acos(-1.0 / (1.0 + r * AWAY_SPEED * AWAY_SPEED / MU_E)); }

// The launch window: the Earth has to move the way the ship leaves it, and Mars has to be there when
// it arrives. Ships only go when that is so, and that is how the two are placed.
void PlanWindow(Simulation &s)
{
    const double leave = s.clock + FIRST_WAIT;
    Body b = Read(s);
    Drift(b, MU_E, FIRST_WAIT);
    const double r = Len(b.r), at = atan2(b.r.x, b.r.y);
    s.earthPhase = Round(at + Bend(r) - 0.25 * TAU - EARTH_RATE * leave);
    b = Kick(b, SpeedOut(r));
    double t = leave;
    const double out = TimeTo(b, MU_E, EARTH_SOI, 1);
    Drift(b, MU_E, out); t += out;
    const Body e = EarthAt(s, t);
    b = {b.r + e.r, b.v + e.v};
    const double way = TimeTo(b, MU_S, MARS_ORBIT, 1);
    Drift(b, MU_S, way); t += way;
    s.marsDue = t;
    s.marsPhase = Round(atan2(b.r.x, b.r.y) - MARS_RATE * t);
}
// Seconds until the middle of the burn has to be, this time round or the next.
double ToWindow(const Simulation &s)
{
    const Body b = Read(s);
    const double r = Len(b.r), rate = sqrt(MU_E / (r * r * r)), goal = s.earthPhase + EARTH_RATE * s.clock + 0.25 * TAU - Bend(r);
    double wait = Round(goal - atan2(b.r.x, b.r.y)) / (rate - EARTH_RATE);
    if (wait < 24.0) wait += TAU / (rate - EARTH_RATE);
    return wait;
}

// The correction that brings it to the middle of Mars at the right day, from however far off.
V2 Shoot(const Simulation &s, const Body &b)
{
    const double T = s.marsDue - s.clock;
    V2 dv = {0, 0};
    if (T < 5.0 * DAY) return dv;
    const V2 goal = MarsAt(s, s.marsDue).r;
    auto miss = [&](V2 d) { Body q = b; q.v = q.v + d; Drift(q, MU_S, T); return q.r - goal; };
    for (int i = 0; i < 12; ++i)
    {
        const V2 f = miss(dv);
        if (Len(f) < 100.0) break;
        const double h = 1e-2;
        const V2 a = (miss(dv + V2{h, 0.0}) - f) * (1.0 / h), c = (miss(dv + V2{0.0, h}) - f) * (1.0 / h);
        const double det = a.x * c.y - c.x * a.y;
        if (fabs(det) < 1e-9) break;
        V2 step = {-(c.y * f.x - c.x * f.y) / det, -(a.x * f.y - a.y * f.x) / det};
        if (Len(step) > 40.0) step = step * (40.0 / Len(step));
        dv = dv + step;
    }
    return dv;
}

// Puts the base below the way in: the ground distance is counted from where it will come down.
void PlaceBase(Simulation &s)
{
    Body b = Read(s);
    const double t = TimeTo(b, MU_A, MARS_RADIUS + GATE, -1);
    if (t < 0.0) return;
    Drift(b, MU_A, t);
    Simulation e = s;
    Store(e, b);
    const double miss = PredictEntry(e);
    s.marsTurn += miss / MARS_RADIUS;
    s.orbS -= miss;
}

double Lead(const Simulation &s) { return s.orbit == ORB_MARS_CRUISE && !(s.realm == REALM_MARS && s.trims >= 3) ? SHORT_LEAD : LEAD; }

// After a correction, or after coming into reach of another world: when is the next thing to do?
void PlanCoast(Simulation &s)
{
    Body b = Read(s);
    if (s.realm == REALM_EARTH) s.eventAt = s.clock + TimeTo(b, MU_E, EARTH_SOI, 1) + LEAD + 1.0;
    else if (s.realm == REALM_SUN)
    {
        if (s.trims == 0) s.eventAt = s.clock + 0.25 * DAY;
        else if (s.trims == 1) s.eventAt = s.clock + 0.5 * (s.marsDue - s.clock);
        else
        {
            double t = s.clock;
            if (ReachMars(s, b, t)) s.eventAt = t + LEAD + 1.0;
            else { s.trims = 0; s.eventAt = s.clock + DAY; }        // that would miss it: try again
        }
    }
    else
    {
        if (s.trims < 3) s.eventAt = s.clock + 600.0;
        else
        {
            PlaceBase(s);
            const double t = TimeTo(b, MU_A, MARS_RADIUS + GATE, -1);
            s.eventAt = t < 0.0 ? 1e18 : s.clock + t;
        }
    }
}

// A course correction is due: work it out and turn to it.
void PlanTrim(Simulation &s)
{
    const Body b = Read(s);
    V2 dv = {0, 0};
    if (s.realm == REALM_SUN)
    {
        Body q = b;
        double at = s.clock;
        if (s.trims == 0 || !ReachMars(s, q, at)) dv = Shoot(s, b);
        else dv = Correction(b, [&](Body p, bool &hit) { double t = s.clock; hit = ReachMars(s, p, t); return hit ? Aim(p, MU_A, ENTRY_PASS) : 0.0; });
        ++s.trims;
    }
    else
    {
        dv = Correction(b, [&](Body p, bool &hit) { hit = true; return Aim(p, MU_A, ENTRY_PASS); });
        s.trims = 3;
    }
    if (Len(dv) > 1e-4 && s.shipFuel > 0.0f) { s.trimX = dv.x; s.trimY = dv.y; s.trimming = true; }
    else PlanCoast(s);
}

// ------------------------------------------------------------------ attitude
void Attitude(Simulation &s, float want, float dt, float rate = 0.35f)
{
    s.shipPitchTarget = want;
    const float d = want - s.shipPitch, k = rate * dt * ClampF(fabsf(d) / 0.2f, 0.1f, 1.0f);
    s.shipPitch += ClampF(d, -k, k);
}
float PitchOf(const Simulation &s, V2 push)
{
    const double a = MarsShipAngle(s);
    return (float)atan2(Dot(push, Along(a)), Dot(push, Up(a)));
}

struct LogLine { float day; const char *text; };
const LogLine LOG[] = {
    {1.0f, "THE EARTH IS AS SMALL AS A COIN NOW"},
    {5.0f, "SOLAR WINGS AT FULL POWER"},
    {12.0f, "THE EARTH IS A BLUE STAR"},
    {24.0f, "MOVIE NIGHT. SOMEBODY PICKED A SPACE MOVIE AGAIN"},
    {38.0f, "THE FIRST LETTUCE IS READY"},
    {52.0f, "SOLAR STORM: EVERYBODY INTO THE SHELTER"},
    {60.0f, "ALL CLEAR. ALL HEALTHY"},
    {74.0f, "MESSAGES FROM HOME NOW TAKE FIVE MINUTES"},
    {90.0f, "ZERO-G FOOTBALL: GALLEY 3, ENGINE ROOM 2"},
    {104.0f, "HALFWAY PARTY"},
    {122.0f, "THE COFFEE IS RUNNING LOW. MORALE TOO"},
    {138.0f, "MARS IS NOT A STAR ANY MORE: IT HAS A COLOUR"},
    {154.0f, "THE BASE SAYS THE PAD IS SWEPT AND READY"},
    {170.0f, "HEAT SHIELD INSPECTED: EVERY TILE IN PLACE"},
    {184.0f, "SUITS CHECKED, LANDING PRACTISED FORTY TIMES"},
    {194.0f, "YOU CAN SEE THE ICE AT THE POLE"},
};
} // namespace

double MarsShipAngle(const Simulation &s) { return Turned(s) + s.orbS / Measure(s.realm); }

SunPoint WorldPlace(const Simulation &s, World w, double later)
{
    if (w == WORLD_SUN) return {later, 0.0, 0.0};
    const V2 r = (w == WORLD_EARTH ? EarthAt(s, s.clock + later) : MarsAt(s, s.clock + later)).r;
    return {later, r.x, r.y};
}
Heavenly SeeWorld(const Simulation &s, World w)
{
    V2 at = Read(s).r;
    if (s.realm == REALM_EARTH) at = at + EarthAt(s, s.clock).r;
    else if (s.realm == REALM_MARS) at = at + MarsAt(s, s.clock).r;
    const SunPoint p = WorldPlace(s, w, 0.0);
    V2 d = V2{p.x, p.y} - at;
    // Close to a world the way there comes without the detour round the Sun: that keeps it exact.
    if ((s.realm == REALM_EARTH && w == WORLD_EARTH) || (s.realm == REALM_MARS && w == WORLD_MARS)) d = Read(s).r * -1.0;
    const double a = MarsShipAngle(s), radius = w == WORLD_EARTH ? EARTH_R : (w == WORLD_MARS ? MARS_RADIUS : 6.96e7);
    return {atan2(Dot(d, Along(a)), Dot(d, Up(a))), Len(d), radius};
}

void MarsPath(const Simulation &s, std::vector<SunPoint> &out)
{
    out.clear();
    Body b = Read(s);
    double t = 0.0;
    if (s.realm == REALM_EARTH)         // what it will be like out there
    {
        const double wait = TimeTo(b, MU_E, EARTH_SOI, 1);
        if (Energy(b, MU_E) <= 0.0 || wait < 0.0) return;
        Drift(b, MU_E, wait);
        t = wait;
    }
    const Body c = s.realm == REALM_MARS ? MarsAt(s, s.clock) : (s.realm == REALM_EARTH ? EarthAt(s, s.clock + t) : Body{{0, 0}, {0, 0}});
    b = {b.r + c.r, b.v + c.v};
    out.push_back({0.0, b.r.x, b.r.y});
    const double left = s.marsDue - s.clock - t;
    if (s.realm == REALM_MARS || left <= 0.0) return;
    const int N = 150;
    for (int i = 1; i <= N; ++i) { Drift(b, MU_S, left / N); out.push_back({t + left * i / N, b.r.x, b.r.y}); }
}

void MarsTrail(const Simulation &s, std::vector<SunPoint> &out)
{
    out.clear();
    if (s.realm != REALM_SUN || s.leftEarth < 0.0) return;
    Body b = Read(s);
    const double gone = s.clock - s.leftEarth;
    const int N = 90;
    for (int i = 0; i <= N; ++i) { out.push_back({-gone * i / N, b.r.x, b.r.y}); Drift(b, MU_S, -gone / N); }
}

int CruiseDay(const Simulation &s) { return s.leftEarth >= 0.0 ? 1 + (int)((s.clock - s.leftEarth) / DAY) : 0; }
const char *CruiseLog(const Simulation &s)
{
    if (s.orbit != ORB_MARS_CRUISE || s.leftEarth < 0.0) return "";
    const float day = (float)((s.clock - s.leftEarth) / DAY);
    const char *text = "";
    for (const LogLine &l : LOG) if (day >= l.day && day < l.day + 13.0f) text = l.text;
    return text;
}

float LegsOutMars(const Simulation &s)
{
    if (!MarsMission(s) || s.realm != REALM_MARS || s.shipCrashed) return 0.0f;
    if (s.marsLanded) return 1.0f;
    return s.orbit == ORB_NONE && s.shipEntry == 2 ? Smooth01((s.swingT - 1.1f) / 1.8f) * (s.shipPitch < 0.9f ? 1.0f : 0.0f) : 0.0f;
}

const char *MarsPhaseName(const Simulation &s)
{
    if (s.trimming) return "COURSE CORRECTION";
    switch (s.orbit)
    {
        case ORB_MARS_WAIT: return "IN ORBIT";
        case ORB_MARS_BURN: return "BURN FOR MARS";
        case ORB_MARS_CRUISE: return s.realm == REALM_EARTH ? "LEAVING THE EARTH" : (s.realm == REALM_SUN ? "ON THE WAY TO MARS" : "FALLING TO MARS");
        default: return "";
    }
}
const char *MarsNextName(const Simulation &s)
{
    if (s.orbit == ORB_MARS_WAIT) return "BURN FOR MARS";
    if (s.orbit != ORB_MARS_CRUISE) return "";
    if (s.realm == REALM_EARTH) return "OPEN SPACE";
    if (s.realm == REALM_SUN) return s.trims < 2 ? "COURSE CORRECTION" : "GRAVITY OF MARS";
    return s.trims < 3 ? "COURSE CORRECTION" : "ENTRY";
}

void BeginMarsFlight(Simulation &s)
{
    Enter(s, ORB_MARS_WAIT);
    s.shipEngineCutoff = false;
    s.trims = 0;
    s.eventAt = 0.0;
    PlanWindow(s);
}

bool MarsCanRush(const Simulation &s)
{
    if (s.trimming || s.shipCrashed || !(s.boosterCaught || s.boosterCrashed || s.boosterSplashed)) return false;
    return (s.orbit == ORB_MARS_WAIT || s.orbit == ORB_MARS_CRUISE) && MarsNextEvent(s) > Lead(s);
}
double MarsNextEvent(const Simulation &s)
{
    if (s.eventAt <= 0.0 || !MarsFlight(s)) return -1.0;
    return s.eventAt < 1e17 ? s.eventAt - s.clock : 1e6;
}
double MarsPace(const Simulation &s)
{
    const double left = MarsNextEvent(s) - Lead(s);
    return std::min(left / 1.3 + 45.0, s.realm == REALM_SUN ? 6.2 * DAY : 1e12);      // the days go by one after the other
}
double MarsRush(Simulation &s, double want)
{
    if (!MarsCanRush(s)) { s.rush = false; return 0.0; }
    const double left = MarsNextEvent(s) - Lead(s), dt = std::min(want, left);
    const int realm = s.realm;
    Coast(s, s.clock, dt);
    s.clock += dt;
    s.skipped += dt;                        // the mission time of everything else does not jump by months
    s.orbitT += (float)dt;
    s.tankerX += s.tankerVX * (float)dt; s.tankerY += s.tankerVY * (float)dt;
    s.windowTime = (float)std::max(s.eventAt - s.clock, 0.0);
    if (realm == REALM_SUN) s.shipFuel = std::max(s.shipFuel - BOIL_OFF * (float)(dt / (200.0 * DAY)), std::min(s.shipFuel, 30.0f));
    Attitude(s, 1.5708f, (float)std::min(dt, 0.12));
    // One word from the player is enough for the whole crossing.
    const bool crossing = s.orbit == ORB_MARS_CRUISE && !(s.realm == REALM_MARS && s.trims >= 3);
    if (dt >= left - 0.001 && !crossing) s.rush = false;
    if (s.realm != realm) PlanCoast(s);
    return dt;
}

void MarsAction(Simulation &s)
{
    if (MarsCanRush(s)) { s.rush = !s.rush; return; }
    s.deorbitNow = true;
}

void UpdateMarsFlight(Simulation &s, float dt)
{
    s.orbitT += dt;
    const double t0 = s.clock - dt;          // the clock has moved already
    const bool fuel = s.shipFuel > 0.0f && !s.shipEngineCutoff, corrected = s.trimming;
    const float full = FullThrust(s);
    const int realm = s.realm;
    float thr = 0.0f;
    V2 push = {0, 0};
    s.windowTime = s.eventAt > 0.0 && s.eventAt < 1e17 ? (float)std::max(s.eventAt - s.clock, 0.0) : 0.0f;

    if (s.trimming)
    {
        const V2 d = {s.trimX, s.trimY};
        const double left = Len(d);
        const float want = PitchOf(s, d);
        Attitude(s, want, dt, 0.5f);
        if (!fuel) s.trimming = false;
        else if (fabsf(want - s.shipPitch) < 0.02f)
        {
            const double k = std::min(std::min(0.55, 0.05 + 0.12 * left) * full * dt, left);
            thr = (float)(k / (full * dt));
            push = d * (k / dt / left);
            s.trimX -= push.x * dt; s.trimY -= push.y * dt;
            if (left - k < 1e-7) { s.trimming = false; s.trimX = s.trimY = 0.0; }
        }
    }
    else switch (s.orbit)
    {
        case ORB_MARS_WAIT:
        {
            if (s.eventAt <= 0.0)
            {
                const double r = EARTH_R + s.orbY;
                s.eventAt = s.clock + ToWindow(s) - 0.5 * (SpeedOut(r) - sqrt(MU_E / r)) / (0.75 * ShipMaxAccel(s, std::max(s.shipFuel - 15.0f, 0.0f)));
            }
            Attitude(s, 1.5708f, dt);
            s.tankerX += s.tankerVX * dt; s.tankerY += s.tankerVY * dt;
            if (s.clock >= s.eventAt)
            {
                const bool go = s.autoEntry || s.deorbitNow;
                s.deorbitNow = false;
                if (go) { Enter(s, ORB_MARS_BURN); s.eventAt = 0.0; }
                else if (s.clock > s.eventAt + 4.0) s.eventAt = 0.0;        // missed it: next time round
            }
            else if (s.eventAt - s.clock > LEAD) s.deorbitNow = false;
            break;
        }
        case ORB_MARS_BURN:
        {
            Attitude(s, (float)atan2(s.orbVt, s.orbVr), dt, 0.5f);
            const double v = OrbitSpeed(s), left = SpeedOut(EARTH_R + s.orbY) - v;
            if (left <= 1e-6 || !fuel)
            {
                if (left > 200.0) { s.orbitFailed = true; Enter(s, ORB_ENTRY); break; }      // it never left: it cannot be helped
                Enter(s, ORB_MARS_CRUISE);
                s.trims = 0;
                s.leftEarth = s.clock;
                PlanCoast(s);
                break;
            }
            const double k = std::min(0.75 * full * dt, left);
            thr = (float)(k / (full * dt));
            const Body b = Read(s);
            push = b.v * (k / dt / Len(b.v));
            break;
        }
        case ORB_MARS_CRUISE:
            Attitude(s, 1.5708f, dt, 0.25f);
            if (s.clock >= s.eventAt)
            {
                if (s.realm != REALM_MARS || s.trims < 3) { if (s.realm != REALM_EARTH) PlanTrim(s); }
                else { Enter(s, ORB_ENTRY); s.eventAt = 0.0; s.predictT = 0.0f; }
            }
            break;
        default: break;
    }

    if (thr > 0.0f)
    {
        // Half a step of coasting, the push, and the other half.
        Body b = Read(s);
        Drift(b, Mu(s.realm), 0.5 * dt);
        b.v = b.v + push * dt;
        Drift(b, Mu(s.realm), 0.5 * dt);
        Store(s, b);
    }
    else Coast(s, t0, dt);
    if (s.orbit == ORB_MARS_CRUISE && (s.realm != realm || (corrected && !s.trimming))) PlanCoast(s);

    s.shipThrottleActual = thr;
    s.shipFuel = std::max(0.0f, s.shipFuel - VAC_BURN * ShipBurn(s) * thr * Share(ActiveShipEngines(s)) * dt);
    s.shipG = thr * full / 9.81f;
    s.shipHeat *= expf(-0.9f * dt);
    s.shipRoll += ClampF(0.0f - s.shipRoll, -0.35f * dt, 0.35f * dt);
    if (s.realm == REALM_SUN) s.orbitHigh = s.orbitLow = 0.0f;
    else
    {
        double high, low;
        OrbitApsides(s, high, low);
        s.orbitHigh = (float)std::min(high, 9e8);
        s.orbitLow = (float)std::max(low, -Measure(s.realm));
    }
    s.shipShift = 0.0f;
    s.shipY = (float)std::min(s.orbY, 16000.0);
    s.shipVelocity = s.orbY < 16000.0 ? (float)s.orbVr : 0.0f;
    s.shipVX = 0.0f;
    if (s.orbY <= 0.0 && s.realm != REALM_SUN) { s.shipY = 0.0f; s.shipCrashed = s.shipExplodeEvent = true; s.shipThrottleActual = 0.0f; }
}