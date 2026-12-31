// The telemetry bar (see telemetry.h).

#include "config.h"
#include "util.h"
#include "simulation.h"
#include "aero.h"
#include "orbit.h"
#include "moon.h"
#include "mars.h"
#include "mars_base.h"
#include "free_flight.h"
#include "anomaly.h"
#include "raptor.h"
#include "ui.h"
#include "telemetry.h"
#include "missions.h"

namespace
{
const Color OKAY = UI_GOOD, WARN = UI_WARN, BAD = UI_BAD, INFO = UI_INFO, LILAC = UI_TURN;
const Color GREY = {168, 176, 184, 255}, TRACK = {52, 54, 56, 255};

// Everything is measured on a 1920 x 1080 picture, like the broadcast.
const float REF_W = 1920.0f, REF_H = 1080.0f, BAR = 192.0f;
float Scale(int sw, int sh) { return ClampF(std::min(sw / REF_W, sh / REF_H), 0.45f, 3.0f); }

// What moves gently instead of jumping. Index 0 Super Heavy, 1 Starship.
float g_lit[2][33];         // 0 dark .. 1 burning
float g_shown[2] = {1.0f, 0.3f};
float g_over[2];            // seconds since its flight ended

void Ease(float &x, float to, float rate) { x += (to - x) * SmoothAlpha(rate, GetFrameTime()); }

// ---------- what the vehicle is doing, in a word ----------
void Status(const Simulation &s, bool booster, const char *&text, Color &c)
{
    if (booster)
    {
        text = (s.boosterPhase == SPLASHDOWN && !OverSea(s.planet, s.splashX)) ? "TOUCHDOWN" : PhaseName(s.boosterPhase);
        if (s.boosterCrashed && s.boosterSplashed) { text = OverSea(s.planet, s.splashX) ? "SPLASHDOWN" : "DOWN"; c = INFO; return; }
        c = s.boosterCrashed ? BAD : (s.boosterCaught ? OKAY : (s.boosterPhase == LANDING_BURN || s.boosterPhase == BOOSTBACK ? WARN : INFO));
        if (StaticFire(s) && (s.counting || s.fireDone)) { const bool on = s.boosterThrottle > 0.05f; text = on ? "HELD DOWN" : s.fireDone ? "ENGINES OFF" : "ON THE PAD"; c = on ? WARN : s.fireDone ? OKAY : GREY; return; }
        if (TestHop(s)) { text = "DAY OFF"; c = GREY; return; }
        if (!s.separated && !s.boosterCrashed) { text = s.launched ? "ASCENT" : "ON THE PAD"; c = s.launched ? OKAY : GREY; }
        return;
    }
    text = s.launched ? "ATTACHED" : TestHop(s) ? "ON ITS STAND" : "ON THE PAD"; c = GREY;
    if (HopRises(s) && s.launched && s.shipFuel > 0.0f) { text = s.hopT > 0.0f ? "HOVERING" : "ASCENT"; c = OKAY; return; }
    if (TestHop(s) && !s.launched) return;
    if (OnMars(s)) { text = "ON MARS"; c = OKAY; return; }
    if (s.shipSplashed) { text = OverSea(s.planet, s.shipSplashX) ? "SPLASHDOWN" : "TOUCHDOWN"; c = INFO; return; }
    if (s.orbit != ORB_NONE && !((MoonFlight(s) || MarsFlight(s)) && s.shipCrashed))
    {
        text = OrbitPhaseName(s);
        const bool burn = s.shipThrottleActual > 0.02f;
        c = burn || s.orbit == ORB_ENTRY ? WARN : (s.orbit == ORB_DEPLOY || s.orbit == ORB_DOCKED || s.orbit == ORB_STATION || s.orbit == ORB_SURFACE ? OKAY : INFO);
        return;
    }
    if (s.shipCaught) { text = "CAUGHT"; c = OKAY; }
    else if (s.shipCatching) { text = "ARMS CLOSING"; c = WARN; }
    else if (s.shipCrashed) { text = "DESTROYED"; c = BAD; }
    else if (!s.separated) { if (s.hotStageActive) { text = "ENGINE START"; c = WARN; } }
    else if (s.shipFuel <= 0 || s.shipEngineCutoff) { text = "ENGINES OUT"; c = BAD; }
    else if (TestHop(s) && s.shipEntry < 2 && s.shipPitch < 1.2f && s.shipY > 0.6f * HOP_TOP) { text = "TURNING OVER"; c = WARN; }
    else if (s.swoop && s.shipPitch > 1.0f && fabsf(s.shipBank) > 0.17f) { text = "BANKING"; c = WARN; }
    else if (s.shipPitch > 1.2f) { text = "BELLY FLOP"; c = WARN; }
    else if (s.shipPitch > 0.05f && s.shipVelocity < 0.0f && s.shipThrottleActual < 0.05f) { text = "FLIP MANEUVER"; c = LILAC; }
    else if (s.shipSeco) { text = "COASTING"; c = INFO; }
    else if (s.shipAutoland && s.shipThrottleActual > 0.05f) { text = "LANDING BURN"; c = WARN; }
    else { text = s.shipAutoland ? "AUTOLAND" : "POWERED FLIGHT"; c = OKAY; }
}

// ---------- engines, seen from below ----------
void Engines(const Simulation &s, bool booster, Vector2 at, float k, float seen, bool plain)
{
    const bool lost = booster ? s.boosterCrashed : s.shipCrashed, high = !booster && HighThrusters(s);
    const float thr = lost ? 0.0f : (booster ? s.boosterThrottle : s.shipThrottleActual);
    const int total = booster ? BOOSTER_ENGINES : 6, shipLit = thr > 0.02f && !high && !booster ? ActiveShipEngines(s) : 0;
    unsigned long long backups = 0, lit = booster ? BoosterEnginesLit(s, &backups) : (1ull << shipLit) - 1ull;
    if (thr <= 0.02f) lit = backups = 0;
    // A failed Starship engine: one of the small ones when they are what it lands on.
    const unsigned long long dead = booster ? s.deadEngines : (s.shipDeadEngines ? (s.shipEntry == 2 || s.shipAnomaly == SHIP_ANOM_RELIGHT ? 4ull : 32ull) : 0ull);
    const float size = high ? 0.72f : 1.0f;                 // room for the landing thrusters around them
    for (int i = 0; i < total; ++i)
    {
        float a, d, r;
        if (booster)
        {
            a = i < 3 ? 90.0f + 120.0f * i : (i < 13 ? 18.0f + 36.0f * (i - 3) : 9.0f + 18.0f * (i - 13));
            d = i < 3 ? 12.8f : (i < 13 ? 36.0f : 62.0f);
            r = 8.4f;
        }
        else
        {
            const bool centre = i < 3;                      // 3 for the landing, 3 big ones for space
            a = centre ? 90.0f + 120.0f * i : 270.0f + 120.0f * (i - 3);
            d = centre ? 17.2f : 58.3f;
            r = centre ? 14.4f : 28.0f;
        }
        const Vector2 p = {at.x + d * size * k * cosf(a * DEG2RAD), at.y - d * size * k * sinf(a * DEG2RAD)};
        r *= size * k;
        const bool gone = (dead >> i) & 1ull;
        // They never light or die all at once.
        Ease(g_lit[!booster][i], ((lit >> i) & 1ull) && !gone ? 1.0f : 0.0f, 9.0f + 16.0f * Hash01((unsigned)i * 13u + 7u));
        const float on = g_lit[!booster][i];
        if (on < 0.97f || thr < 0.97f) SoftRing(p, r - 0.5f * k, 1.25f * k, Fade(gone && !plain ? BAD : WHITE, seen * (gone && !plain ? 0.9f : 0.62f + 0.38f * on)));
        if (gone && !plain) SoftDisc(p, r * 0.55f, Fade(BAD, 0.75f * seen));
        // A stand-in for a failed engine shows in amber.
        const bool standIn = ((backups >> i) & 1ull) && !plain;
        if (on > 0.02f) SoftDisc(p, r, Fade(standIn ? WARN : WHITE, seen * on * (plain ? 1.0f : 0.55f + 0.45f * thr)));
    }
    if (high)
        for (int i = 0; i < LANDER_THRUSTERS; ++i)
        {
            const Vector2 p = {at.x + 76.0f * k * cosf(LanderThruster(i)), at.y + 76.0f * k * sinf(LanderThruster(i))};
            SoftRing(p, 5.0f * k, 1.25f * k, Fade(WHITE, 0.6f * seen));
            if (thr > 0.02f) SoftDisc(p, 5.5f * k, Fade(WHITE, seen * (0.45f + 0.55f * thr)));
        }
}

// ---------- line drawings: +y is towards the nose, 0 = the middle ----------
struct Pen
{
    Vector2 at; float s, sn, cs, width; Color c;
    Vector2 On(float x, float y) const { return {at.x + (x * cs + y * sn) * s, at.y + (x * sn - y * cs) * s}; }
    void Path(std::initializer_list<Vector2> p) const
    {
        const Vector2 *last = nullptr;
        for (const Vector2 &q : p) { if (last) SoftLine(On(last->x, last->y), On(q.x, q.y), width, c); last = &q; }
    }
    void Both(std::initializer_list<Vector2> p) const       // and the same on the other side
    {
        Path(p);
        const Vector2 *last = nullptr;
        for (const Vector2 &q : p) { if (last) SoftLine(On(-last->x, last->y), On(-q.x, q.y), width, c); last = &q; }
    }
    Pen Part(float y, float scale) const { Pen q = *this; q.at = On(0.0f, y); q.s = s * scale; return q; }
};
Pen Holding(Vector2 at, float angle, float s, float width, Color c) { return {at, s, sinf(angle), cosf(angle), width, c}; }

const float BOOSTER_LEN = 124.0f, SHIP_LEN = 130.0f;

void SuperHeavy(const Pen &p, bool ring, const float *fin)
{
    p.Both({{8.2f, -56}, {8.2f, 53}});
    p.Path({{-8.2f, -56}, {8.2f, -56}});
    // Engine bells under the skirt.
    p.Both({{8.2f, -56}, {8.2f, -62}});
    p.Path({{-8.2f, -62}, {8.2f, -62}});
    for (float x = -5.4f; x < 6.0f; x += 3.6f) p.Path({{x, -57}, {x, -61}});
    // The long covers low on the hull.
    p.Both({{8.2f, -8}, {13.0f, -16}, {13.0f, -47}, {8.2f, -54}});
    // Grid fins, and the ring for hot-staging.
    for (int k = 0; k < 2; ++k)          // edge on they are thin, turned they show their grid
    {
        const float side = k ? -1.0f : 1.0f, h = 1.0f + 5.5f * fabsf(sinf(fin[k ? 2 : 0]));
        p.Path({{side * 8.2f, 46 + h}, {side * 16.5f, 46 + h}, {side * 16.5f, 46 - h}, {side * 8.2f, 46 - h}});
    }
    const Vector2 a = p.On(-8.2f, 53), b = p.On(8.2f, 53), c = p.On(8.2f, 62), d = p.On(-8.2f, 62);
    if (ring) SoftQuad(a, b, c, d, p.c);
    else p.Path({{-8.2f, 53}, {8.2f, 53}});
}

void Starship(const Pen &p, const float *flap, bool lander)
{
    p.Both({{12, -65}, {12, 20}, {11.4f, 32}, {9.6f, 44}, {6.6f, 55}, {3.4f, 62}, {0, 65}});
    p.Path({{-12, -65}, {12, -65}});
    p.Path({{-12, 16}, {12, 16}});
    p.Path({{-6.6f, 55}, {6.6f, 55}});
    if (lander)
    {
        p.Path({{-12, 8}, {12, 8}});                                        // solar cells around the hull
        p.Both({{12, -50}, {19, -66}, {15.5f, -66}, {12, -58}});            // legs
        return;
    }
    p.Path({{-12, -47}, {12, -47}});
    for (int k = 0; k < 2; ++k)          // as wide as they really stand out
    {
        const float side = k ? -1.0f : 1.0f, aft = 12.0f + 12.0f * cosf(flap[k]), fore = 8.5f * cosf(flap[2 + k]);
        p.Path({{side * 12, -30}, {side * aft, -47}, {side * aft, -63}, {side * 12, -65}});
        p.Path({{side * 11.9f, 24}, {side * (11.9f + fore), 28}, {side * (10.6f + fore), 37}, {side * 8.3f, 48}});
    }
}

// ---------- the line of events under the clock ----------
struct Milestone { const char *name; bool done, failed; };

void Timeline(const Simulation &s, float cx, float y, float w, float k)
{
    const bool lostB = s.boosterCrashed && !s.boosterSplashed, lostS = s.shipCrashed && !s.shipSplashed;
    const bool work = s.orbit > ORB_ARRIVED || s.orbitDone;
    const bool busy = s.orbit == ORB_ARRIVED || s.orbit == ORB_DEPLOY || s.orbit == ORB_RENDEZVOUS || s.orbit == ORB_DOCKED || s.orbit == ORB_STATION;
    const Milestone orbital[] = {
        {"LIFTOFF", s.launched, false},
        {"STAGING", s.separated && s.stagingTime >= 0.0f, lostB && lostS && s.stagingTime < 0.0f},
        {s.boosterDivert || s.boosterSplashed ? "BOOSTER SPLASHDOWN" : "BOOSTER CATCH", s.boosterCaught || s.boosterSplashed, lostB},
        {"ORBIT", s.orbitReached, s.orbitFailed},
        {s.mission == MISSION_TANKER ? "REFUELLING" : StationMission(s) ? "SPACE STATION" : ScopeMission(s) ? "TELESCOPE" : "SATELLITES", work && !busy && s.orbitReached, s.shipAnomaly == SHIP_ANOM_DOOR && s.shipAnomalyActive},
        {"DEORBIT BURN", s.orbit == ORB_ENTRY || s.orbitDone, false},
        {"ENTRY", s.orbitDone || (s.orbit == ORB_ENTRY && s.shipHeat > 0.05f), false},
        {s.shipDivert ? "SHIP SPLASHDOWN" : "SHIP CATCH", s.shipCaught || s.shipSplashed, lostS},
    };
    const bool home = s.orbit == ORB_HOMEBOUND || s.orbit == ORB_ENTRY || s.orbitDone;
    const Milestone moon[] = {
        {"LIFTOFF", s.launched, false},
        {s.boosterDivert || s.boosterSplashed ? "BOOSTER SPLASHDOWN" : "BOOSTER CATCH", s.boosterCaught || s.boosterSplashed, lostB},
        {"ORBIT", s.orbitReached, s.orbitFailed && !s.orbitReached},
        {"REFUELLING", s.refuelled, !s.refuelled && lostS},
        {"BURN FOR THE MOON", s.orbit >= ORB_OUTBOUND || s.moonOrbited, !(s.orbit >= ORB_OUTBOUND || s.moonOrbited) && lostS},
        {"LUNAR ORBIT", s.moonOrbited, !s.moonOrbited && (home || lostS)},
        {"MOON LANDING", s.moonLanded, !s.moonLanded && (home || lostS)},
        {"CREW CHANGES SHIPS", s.crewMoved, !s.crewMoved && (home || lostS)},
        {"BURN FOR HOME", home && s.moonLeft, !(home && s.moonLeft) && lostS},
        {s.shipDivert ? "SHIP SPLASHDOWN" : "SHIP CATCH", s.shipCaught || s.shipSplashed, lostS},
    };
    const bool away = s.leftEarth >= 0.0;
    const Milestone mars[] = {
        {"LIFTOFF", s.launched, false},
        {s.boosterDivert || s.boosterSplashed ? "BOOSTER SPLASHDOWN" : "BOOSTER CATCH", s.boosterCaught || s.boosterSplashed, lostB},
        {"ORBIT", s.orbitReached, s.orbitFailed && !s.orbitReached},
        {"REFUELLING", s.refuelled, !s.refuelled && lostS},
        {"BURN FOR MARS", away, !away && lostS},
        {"HALF WAY", away && s.clock > 0.5 * (s.leftEarth + s.marsDue), lostS && !(away && s.clock > 0.5 * (s.leftEarth + s.marsDue))},
        {"ARRIVAL", s.realm == REALM_MARS, s.realm != REALM_MARS && lostS},
        {"ENTRY", s.realm == REALM_MARS && (s.shipHeat > 0.05f || s.orbit == ORB_NONE), false},
        {"MARS LANDING", s.marsLanded, lostS},
        {"A BIGGER BASE", s.marsLanded && SinceMars(s) >= MARS_LATER, lostS},
    };
    const Milestone byHand[] = {
        {"LIFTOFF", s.launched, false},
        {"STAGING", s.separated && s.stagingTime >= 0.0f, lostB && lostS && s.stagingTime < 0.0f},
        {s.boosterDivert || s.boosterSplashed ? "BOOSTER SPLASHDOWN" : "BOOSTER CATCH", s.boosterCaught || s.boosterSplashed, lostB},
        {"SPACE", s.separated && (s.shipY > 10000.0f / aero::AIR_SQUEEZE || s.orbitReached), false},
        {"ORBIT", s.orbitReached, false},
        {"HOME", s.shipCaught || s.shipSplashed, lostS},
    };
    const Milestone hop[] = {
        {"LIFTOFF", s.launched, false},
        {"MAX-Q", s.launched && (s.separated || (s.maxQ > 500.0f && s.missionTime > s.maxQTime + 1.0f)), false},
        {"STAGING", s.separated && s.stagingTime >= 0.0f, lostB && lostS && s.stagingTime < 0.0f},
        {"SECO", s.shipSeco || s.shipEntry > 0 || s.shipCaught, false},
        {s.boosterDivert || s.boosterSplashed ? (HasSea(s.planet) ? "BOOSTER SPLASHDOWN" : "BOOSTER LANDING") : "BOOSTER CATCH", s.boosterCaught || s.boosterSplashed, lostB},
        {"ENTRY", s.shipEntry > 0, false},
        {"LANDING", s.shipEntry == 2 || s.shipCaught, false},
        {s.shipDivert ? (HasSea(s.planet) ? "SHIP SPLASHDOWN" : "SHIP LANDING") : "SHIP CATCH", s.shipCaught || s.shipSplashed, lostS},
    };
    const Milestone test[] = {
        {"LIFTOFF", s.launched, false},
        {"TWO ENGINES", s.hopStep == 2 || s.shipLandEngines < 3, false},
        {"TEN KILOMETRES", s.hopStep == 2, false},
        {"BELLY FLOP", s.hopStep == 2 && s.shipEntry > 0, false},
        {"THE FLIP", s.shipEntry == 2 || s.shipSplashed, false},
        {"LANDING", s.shipSplashed, lostS},
    };
    const float ft = s.counting || s.fireDone ? s.fireT : -99.0f, burnt = s.fireIn + s.fireOut;
    const Milestone fire[] = {
        {"IGNITION", ft > -3.0f, false},
        {"HALF THRUST", ft > 2.6f, false},
        {"THREE QUARTERS", ft > 6.2f && !(s.fireStopped && burnt < 5.8f), s.fireStopped && burnt < 5.8f},
        {"THROTTLE DOWN", ft > 9.0f && !(s.fireStopped && burnt < 8.6f), s.fireStopped && burnt < 8.6f},
        {"FULL THRUST", s.fireDone && !s.fireStopped, s.fireStopped},
    };
    const bool nearby = TestFlight(s);
    const bool hand = FreeMission(s) || nearby, inOrbit = hand || (s.mission != MISSION_HOP && OrbitAvailable(s.planet));
    const Milestone *ev = StaticFire(s) ? fire : nearby ? test : hand ? byHand : (MoonMission(s) ? moon : (MarsMission(s) ? mars : (inOrbit ? orbital : hop)));
    const int n = StaticFire(s) ? 5 : hand ? 6 : (LongMission(s) ? 10 : 8);
    // An unpowered world has no Max-Q.
    int next = 0;
    while (next < n && (ev[next].done || ev[next].failed || (!inOrbit && !LongMission(s) && next == 1 && AirOf(s) <= 0.0f))) ++next;

    const float x0 = cx - w * 0.5f, gap = w / (n - 1), r = 5.0f * k;
    for (int i = 0; i + 1 < n; ++i)
        SoftLine({x0 + gap * i + r * 1.7f, y}, {x0 + gap * (i + 1) - r * 1.7f, y}, 1.6f * k, Fade(WHITE, i + 1 <= next && ev[i].done ? 0.75f : 0.22f));
    for (int i = 0; i < n; ++i)
    {
        const Vector2 p = {x0 + gap * i, y};
        if (ev[i].done || ev[i].failed) SoftDisc(p, r, ev[i].failed ? BAD : WHITE);
        else SoftRing(p, r - 0.5f * k, 1.4f * k, Fade(WHITE, i == next ? 0.60f + 0.40f * sinf((float)GetTime() * 3.5f) : 0.35f));
    }
    const char *text = next < n ? TextFormat("NEXT: %s", ev[next].name) : (lostB || lostS || s.fireStopped ? "MISSION ENDED" : nearby ? "TEST COMPLETE" : "MISSION COMPLETE");
    BoldText(text, cx, y + 26.0f * k, 12.5f * k, next < n ? Fade(WHITE, 0.72f) : (lostB || lostS || s.fireStopped ? BAD : OKAY), ALIGN_CENTER);
}

// Who is at the controls.
bool ByHand(const Simulation &s, bool booster)
{
    if (!s.launched || (booster ? s.boosterCaught || s.boosterCrashed || s.boosterSplashed : s.shipCaught || s.shipCrashed || s.shipSplashed)) return false;
    if (booster) return s.separated ? s.boosterManual || (s.challengeOn && s.challenge == CHALLENGE_BOOSTER) : FreeMission(s) || s.boosterManual;
    return s.separated && ((FreeMission(s) && s.orbit == ORB_FREE) || !s.autoEntry || (s.challengeOn && s.challenge == CHALLENGE_SHIP));
}

// One side of the bar. x0 = where the column of names starts, engines = middle of the engines.
void Side(const Simulation &s, bool booster, float x0, float engines, float drawing, float top, float k, bool plain)
{
    const bool over = booster ? s.boosterCaught || s.boosterCrashed || s.boosterSplashed : false;
    float &since = g_over[!booster], &shown = g_shown[!booster];
    since = over && s.separated ? since + GetFrameTime() : 0.0f;
    // Starship wakes up when its engines do; Super Heavy steps back once it is home.
    Ease(shown, !booster && !s.separated && !s.hotStageActive ? 0.32f : (since > 7.0f ? 0.38f : 1.0f), 4.0f);
    const float seen = shown;
    auto pos = [&](float x, float y) { return Vector2{x0 + x * k, top + y * k}; };
    auto word = [&](const char *t, float x, float y, float cap, Color c, TextAlign align) { const Vector2 p = pos(x, y); BoldText(t, p.x, p.y, cap * k, Fade(c, c.a / 255.0f * seen), align); };

    const float vy = s.separated ? (booster ? s.boosterVelocity : s.shipVelocity) : s.stackVelocity, vx = (booster || !s.separated) ? s.boosterVX : s.shipVX;
    const float speed = (!booster && s.orbit != ORB_NONE) ? OrbitSpeed(s) : hypotf(vy, vx), m = HeightShown(s, booster);
    const float fuel = ClampF((booster ? s.boosterFuel : s.shipFuel) / 100.0f, 0.0f, 1.0f), thr = booster ? s.boosterThrottle : s.shipThrottleActual;
    const bool lost = booster ? s.boosterCrashed : s.shipCrashed, mine = !plain && ByHand(s, booster);

    Engines(s, booster, {engines, top + (booster ? 95.0f : 82.0f + (HighThrusters(s) ? 12.0f : 0.0f)) * k}, k, seen, plain);

    // ---------- numbers ----------
    const float rowSpeed = plain ? 38.0f : 54.0f, rowHeight = plain ? 73.0f : 86.0f;
    word("SPEED", 0, rowSpeed, 18.4f, WHITE, ALIGN_LEFT);
    auto number = [&](const char *t, float x, float y, float cap, Color c) { const Vector2 p = pos(x, y); BoldNumber(t, p.x, p.y, cap * k, Fade(c, c.a / 255.0f * seen), ALIGN_RIGHT); };
    number(TextFormat("%.0f", fabsf(speed) * 36.0f), 214, rowSpeed, 18.4f, WHITE);
    word("KM/H", 230, rowSpeed, 15.0f, WHITE, ALIGN_LEFT);
    const bool between = !booster && s.realm == REALM_SUN && MarsMission(s);        // no ground anywhere: how far is it still?
    word(between ? "TO MARS" : "ALTITUDE", 0, rowHeight, 18.4f, WHITE, ALIGN_LEFT);
    // A broadcast says 0 KM all the way through a landing. That is no help when flying it.
    const bool metres = !plain && m < 9950.0f;
    const double left = between ? std::max(SeeWorld(s, WORLD_MARS).away - MARS_RADIUS, 0.0) / 100.0 : 0.0;
    if (between)
    {
        number(left < 999500.0 ? TextFormat("%.0f", left) : TextFormat("%.1f", left / 1e6), 214, rowHeight, 18.4f, WHITE);
        word(left < 999500.0 ? "KM" : "M KM", 230, rowHeight, 15.0f, WHITE, ALIGN_LEFT);
    }
    else number(metres ? TextFormat("%.0f", m) : TextFormat(!plain && m < 99500.0f ? "%.1f" : "%.0f", m / 1000.0f), 214, rowHeight, 18.4f, WHITE);
    if (!between) word(metres ? "M" : "KM", 230, rowHeight, 15.0f, WHITE, ALIGN_LEFT);

    // ---------- tanks and throttle ----------
    const float barX = 50.0f, barW = plain ? 240.0f : 188.0f;
    auto bar = [&](const char *name, float y, float f, Color dim, Color lit)
    {
        word(name, 0, y, 14.0f, WHITE, ALIGN_LEFT);
        const Vector2 p = pos(barX, y);
        SoftBar(p.x, p.y, barW * k, 11.6f * k, Fade(TRACK, 0.95f * seen), Fade(TRACK, 0.95f * seen));
        if (f > 0.004f) SoftBar(p.x, p.y, std::max(barW * f, 6.0f) * k, 11.6f * k, Fade(dim, seen), Fade(LerpColor(dim, lit, 0.35f + 0.65f * f), seen));
        if (!plain) number(TextFormat("%.0f%%", f * 100.0f), 290, y, 12.5f, Fade(WHITE, 0.85f));
    };
    auto mark = [&](float y, float f, Color c)
    {
        const Vector2 p = pos(barX + barW * ClampF(f, 0.0f, 1.0f), y);
        SoftLine({p.x, p.y - 9.5f * k}, {p.x, p.y + 9.5f * k}, 2.4f * k, Fade(c, seen));
    };
    const bool low = !plain && fuel < 0.12f;
    const Color dim = low ? Color{120, 40, 34, 255} : Color{92, 95, 98, 255}, lit = low ? BAD : WHITE;
    // The engines burn a little more oxygen than methane by volume of their tanks.
    const float methane = std::min(fuel + 0.05f * fuel * (1.0f - fuel), 1.0f), lox = 119.0f, ch4 = plain ? (booster ? 154.0f : 149.0f) : 144.0f;
    bar("LOX", lox, fuel, dim, lit);
    bar("CH4", ch4, methane, dim, lit);
    if (!plain)
    {
        bar("THR", 169.0f, ClampF(thr, 0.0f, 1.0f), {130, 84, 30, 255}, {255, 206, 120, 255});
        // Stage before the tanks fall below this, or there is not enough left to fly home.
        if (booster && !s.separated && WholeFlight(s)) mark(lox, StagingFuel(s) / 100.0f, WARN);
        if (mine) mark(169.0f, booster ? s.boosterThrottleCmd : s.shipThrottle, WHITE);

        const char *status; Color sc;
        Status(s, booster, status, sc);
        const float room = 290.0f - BoldWidth(status, 13.0f * k) / k - 14.0f;
        const char *longName = booster ? TextFormat("BIG RUZ B%d-%d", s.boosterSerial, s.boosterFlights + 1) : (InLander(s) ? "RUZSHIP HLS" : "RUZSHIP");
        const char *name = BoldWidth(longName, 13.0f * k) / k < room ? longName : (booster ? TextFormat("B%d-%d", s.boosterSerial, s.boosterFlights + 1) : (InLander(s) ? "HLS" : "SHIP"));
        word(name, 0, 20, 13.0f, GREY, ALIGN_LEFT);
        word(status, 290, 20, 13.0f, sc, ALIGN_RIGHT);
    }

    // ---------- the vehicle over the horizon ----------
    const Vector2 mid = {drawing, top + 91.0f * k};
    SoftLine({mid.x - 81.0f * k, mid.y}, {mid.x + 81.0f * k, mid.y}, 1.0f * k, Fade(WHITE, 0.30f * seen));
    const float angle = booster ? s.boosterRotation : s.shipPitch;
    if (!lost)
    {
        const Color ink = Fade(WHITE, seen);
        if (booster && !s.separated)
        {
            // Still one rocket: Starship sits on top of Super Heavy.
            const Pen p = Holding(mid, angle, k, 1.15f * k, ink);
            const float b = 73.0f / BOOSTER_LEN, u = 52.0f / SHIP_LEN;
            SuperHeavy(p.Part(-26.0f, b), true, s.gridFin);
            Starship(p.Part(36.5f, u), s.flap, InLander(s));
        }
        else if (booster) SuperHeavy(Holding(mid, angle, k, 1.7f * k, ink), true, s.gridFin);
        else Starship(Holding(mid, s.separated ? angle : s.boosterRotation, k, 1.35f * k, ink), s.flap, InLander(s));
    }
    else if (!plain) BoldText("NO SIGNAL", mid.x, mid.y - 14.0f * k, 12.0f * k, Fade(BAD, 0.8f * seen), ALIGN_CENTER);

    if (!plain && !lost && s.launched)
    {
        // Which way it is really going.
        const bool stands = booster ? s.boosterCaught || s.boosterSplashed || s.boosterCatching : s.shipCaught || s.shipSplashed || s.shipCatching || s.orbit == ORB_SURFACE;
        if (speed > 1.5f && !stands && (booster || s.separated))
        {
            const float path = booster ? atan2f(vx, vy) : PathAngle(s);
            const Pen p = Holding(mid, path, k, 1.0f, WHITE);
            SoftTriangle(p.On(0, 87), p.On(-5, 78), p.On(5, 78), Fade(mine ? WARN : WHITE, 0.85f * seen));
        }
        if (mine) BoldText("YOU FLY", mid.x + 80.0f * k, top + 20.0f * k, 12.0f * k, WARN, ALIGN_RIGHT);
    }
    if (mine)
    {
        const float a = booster ? 0.0f : drawing - 100.0f * k, b = booster ? drawing + 100.0f * k : engines + 110.0f * k;
        DrawRectangle((int)a, (int)top, (int)(b - a), std::max((int)(3.0f * k), 2), WARN);
    }
}
} // namespace

int HudBar(int sw, int sh) { return (int)roundf(BAR * Scale(sw, sh)); }

// Height of the highest thing on screen, in metres. Far out the ship is drawn lower than it is.
float HeightShown(const Simulation &s, bool booster)
{
    if (!booster && MarsFlight(s) && s.realm != REALM_SUN) return (float)std::max(s.orbY, 0.0) * 10.0f;
    if (!booster && OnMars(s)) return std::max(s.shipY - ShipFloor(s, s.shipX), 0.0f) * 10.0f;
    if (!booster && MoonFlight(s)) return (float)std::max(s.orbY - (s.luna ? GROUND_Y + LEG_HEIGHT : 0.0), 0.0) * 10.0f;
    return std::max(booster ? (s.separated ? s.boosterY : s.stackY) : (s.separated ? s.shipY : StackedShipY(s)), 0.0f) * 10.0f;
}

void DrawTelemetry(const Simulation &s, bool plain, int sw, int sh)
{
    const float k = Scale(sw, sh), top = (float)(sh - HudBar(sw, sh)), cx = sw * 0.5f;
    DrawRectangle(0, (int)top, sw, sh - (int)top, Fade({4, 6, 8, 255}, plain ? 0.62f : 0.70f));

    // The sides hold on to the edges of the window, the drawings to the clock.
    Side(s, true, 225.0f * k, 109.0f * k, cx - 319.0f * k, top, k, plain);
    Side(s, false, sw - 515.0f * k, sw - 105.0f * k, cx + 299.0f * k, top, k, plain);

    const bool burning = StaticFire(s) && (s.fireDone || (s.counting && s.countdown <= 0.0f));
    const bool ticking = (s.counting || !s.launched) && !burning;
    const long t = burning ? (long)std::min(s.fireT, FIRE_TIME) : s.counting ? (long)ceilf(s.countdown) : (s.launched ? (long)std::max(MarsMission(s) ? s.clock : (double)s.missionTime, 0.0) : (long)COUNTDOWN);
    const char *clock = t >= 86400 ? TextFormat("DAY %ld  %02ld:%02ld", t / 86400 + 1, t / 3600 % 24, t / 60 % 60) : TextFormat("T%c%02ld:%02ld:%02ld", ticking ? '-' : '+', t / 3600, t / 60 % 60, t % 60);
    BoldNumber(clock, cx, top + (plain ? 80.0f : 56.0f) * k, 29.5f * k, WHITE, ALIGN_CENTER);
    BoldText(MarsMission(s) ? "MARS MISSION" : (MoonMission(s) ? "MOON MISSION" : TestHop(s) ? "HIGH-ALTITUDE TEST" : StaticFire(s) ? "STATIC FIRE TEST" : "RUZSHIP FLIGHT TEST"), cx, top + (plain ? 118.0f : 92.0f) * k, 14.2f * k, WHITE, ALIGN_CENTER);
    if (!plain) Timeline(s, cx, top + 130.0f * k, 330.0f * k, k);
}

void DrawCockpitScreens(const Simulation &s, int w, int h)
{
    const Color LINE = {40, 66, 88, 255}, INK = {150, 190, 220, 255};
    const float W = (float)w, k = h / 288.0f;
    const bool alone = s.separated;
    const float pitch = alone ? s.shipPitch : s.boosterRotation, vx = alone ? (s.orbit != ORB_NONE ? (float)s.orbVt : s.shipVX) : s.boosterVX, vy = alone ? (s.orbit != ORB_NONE ? (float)s.orbVr : s.shipVelocity) : s.stackVelocity;
    const float speed = alone && s.orbit != ORB_NONE ? OrbitSpeed(s) : hypotf(vx, vy);
    for (int i = 0; i < 3; ++i) DrawRectangleLinesEx({W * i + 5 * k, 5 * k, W - 10 * k, h - 10 * k}, 1.5f * k, LINE);

    // Left: which way is up, how fast, how high.
    {
        const Vector2 c = {132 * k, 144 * k};
        const float R = 104 * k, turn = pitch * RAD2DEG;
        DrawCircleSector(c, R, 180.0f - turn, 360.0f - turn, 48, {44, 104, 168, 255});
        DrawCircleSector(c, R, -turn, 180.0f - turn, 48, s.planet == 1 && MarsScene(s) ? Color{148, 78, 44, 255} : (s.luna ? Color{104, 104, 108, 255} : Color{110, 78, 46, 255}));
        auto on = [&](float a, float r) { a -= pitch; return Vector2{c.x + r * sinf(a), c.y - r * cosf(a)}; };
        SoftLine(on(-MY_PI * 0.5f, R), on(MY_PI * 0.5f, R), 2.5f * k, WHITE);
        for (int d = 0; d < 360; d += 30) SoftLine(on(d * DEG2RAD, R - (d % 90 ? 8 : 15) * k), on(d * DEG2RAD, R), 2.0f * k, Fade(WHITE, 0.8f));
        SoftRing(c, R + 2 * k, 3.0f * k, INK);
        if (speed > 1.5f)
        {
            const Vector2 p = on(atan2f(vx, vy), R - 30 * k);
            const Color g = {190, 240, 90, 255};
            SoftRing(p, 8 * k, 2.4f * k, g);
            SoftLine({p.x, p.y - 8 * k}, {p.x, p.y - 15 * k}, 2.4f * k, g); SoftLine({p.x - 8 * k, p.y}, {p.x - 15 * k, p.y}, 2.4f * k, g); SoftLine({p.x + 8 * k, p.y}, {p.x + 15 * k, p.y}, 2.4f * k, g);
        }
        SoftLine({c.x - 34 * k, c.y}, {c.x - 12 * k, c.y}, 4 * k, WARN); SoftLine({c.x + 12 * k, c.y}, {c.x + 34 * k, c.y}, 4 * k, WARN);
        SoftTriangle({c.x, c.y - 13 * k}, {c.x - 8 * k, c.y + 6 * k}, {c.x + 8 * k, c.y + 6 * k}, WARN);

        const float rx = W - 26 * k, x = 262 * k;
        auto field = [&](const char *name, const std::string &v, const char *unit, float y, Color col)
        {
            BoldText(name, x, y * k, 13 * k, INK);
            BoldNumber(v.c_str(), rx, (y + 29) * k, 25 * k, col, ALIGN_RIGHT);
            BoldText(unit, rx, y * k, 13 * k, INK, ALIGN_RIGHT);
        };
        field("SPEED", TextFormat("%.0f", speed * 36.0f), "KM/H", 38, WHITE);
        const bool between = s.realm == REALM_SUN && MarsMission(s);
        const float m = between ? 0.0f : HeightShown(s, false);
        const double left = between ? std::max(SeeWorld(s, WORLD_MARS).away - MARS_RADIUS, 0.0) / 100.0 : 0.0;
        if (between) field("TO MARS", left < 999500.0 ? TextFormat("%.0f", left) : TextFormat("%.1f", left / 1e6), left < 999500.0 ? "KM" : "MILLION KM", 116, WHITE);
        else field("ALTITUDE", m < 9950.0f ? TextFormat("%.0f", m) : TextFormat(m < 99500.0f ? "%.1f" : "%.0f", m / 1000.0f), m < 9950.0f ? "M" : "KM", 116, WHITE);
        const float g = !s.launched || s.shipCaught || s.shipSplashed || s.orbit == ORB_SURFACE ? s.gravity / 9.81f : (alone ? s.shipG : s.boosterG);
        field("LOAD", TextFormat("%.1f", g), "G", 194, g > 3.5f ? WARN : WHITE);
    }

    // Middle: the clock, what is going on, and what comes next.
    {
        const float cx = W * 1.5f;
        const bool ticking = s.counting || !s.launched;
        const long t = s.counting ? (long)ceilf(s.countdown) : (s.launched ? (long)std::max(MarsMission(s) ? s.clock : (double)s.missionTime, 0.0) : (long)COUNTDOWN);
        BoldText(MarsMission(s) ? "MARS MISSION" : (MoonMission(s) ? "MOON MISSION" : "RUZSHIP FLIGHT TEST"), cx, 38 * k, 12 * k, INK, ALIGN_CENTER);
        BoldNumber(t >= 86400 ? TextFormat("DAY %ld  %02ld:%02ld", t / 86400 + 1, t / 3600 % 24, t / 60 % 60) : TextFormat("T%c%02ld:%02ld:%02ld", ticking ? '-' : '+', t / 3600, t / 60 % 60, t % 60), cx, 84 * k, 38 * k, WHITE, ALIGN_CENTER);
        const char *status; Color c;
        Status(s, false, status, c);
        if (!alone && s.launched && !s.hotStageActive) { status = s.boosterThrottle > 0.05f ? "BIG RUZ IS BURNING" : "ASCENT"; c = WARN; }
        BoldText(status, cx, 144 * k, 20 * k, c, ALIGN_CENTER);
        Timeline(s, cx, 200 * k, 390 * k, 1.35f * k);
    }

    // Right: engines and tanks of whatever is pushing.
    {
        const float x0 = W * 2.0f;
        const bool booster = !alone && !s.hotStageActive;
        BoldText(booster ? "BIG RUZ" : "RUZSHIP", x0 + 132 * k, 30 * k, 12 * k, INK, ALIGN_CENTER);
        Engines(s, booster, {x0 + 132 * k, 158 * k}, 1.32f * k, 1.0f, false);
        const float fuel = ClampF((booster ? s.boosterFuel : s.shipFuel) / 100.0f, 0.0f, 1.0f), thr = ClampF(booster ? s.boosterThrottle : s.shipThrottleActual, 0.0f, 1.0f), ch4 = std::min(fuel + 0.05f * fuel * (1.0f - fuel), 1.0f);
        auto bar = [&](const char *name, float f, float y, Color c)
        {
            const float x = x0 + 268 * k, bw = W - 294 * k;
            BoldText(name, x, y * k, 13 * k, INK);
            BoldNumber(TextFormat("%.0f%%", f * 100.0f), x + bw, y * k, 15 * k, WHITE, ALIGN_RIGHT);
            SoftBar(x, (y + 26) * k, bw, 13 * k, {34, 44, 54, 255}, {34, 44, 54, 255});
            if (f > 0.01f) SoftBar(x, (y + 26) * k, std::max(bw * f, 13 * k), 13 * k, c, c);
        };
        const Color tank = fuel < 0.12f ? BAD : Color{196, 216, 232, 255};
        bar("LOX", fuel, 54, tank); bar("CH4", ch4, 126, tank); bar("THRUST", thr, 198, {255, 190, 96, 255});
    }
}