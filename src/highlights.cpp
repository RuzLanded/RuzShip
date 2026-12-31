// Highlight reel: choice of moments, camera work, titles and the mission card.

#include "config.h"
#include "util.h"
#include "ui.h"
#include "pad.h"
#include "highlights.h"
#include "raymath.h"
#include "orbit.h"
#include "approach.h"
#include "moon.h"
#include "moon_base.h"
#include "mars.h"
#include "mars_base.h"
#include "missions.h"
#include <algorithm>

std::vector<ReelShot> FindHighlights(const std::vector<Simulation> &f, float dt)
{
    std::vector<ReelShot> out;
    if (f.size() < 60) return out;
    const float last = (float)(f.size() - 1);

    // before / after: seconds of flight around the moment.
    auto add = [&](size_t i, float before, float after, float speed, ReelCam cam, const char *title)
    {
        size_t a = (size_t)ClampF((float)i - before / dt, 0.0f, last), b = (size_t)ClampF((float)i + after / dt, 0.0f, last);
        // Where time ran ahead there are only a few pictures: do not jump over that.
        auto gap = [&](size_t k) { return FlightClock(f[k + 1]) - FlightClock(f[k]) > 8.0 * dt; };
        for (size_t k = i; k-- > a; ) if (gap(k)) { a = k + 1; break; }
        for (size_t k = i; k < b; ++k) if (gap(k)) { b = k; break; }
        if (b > a + 10) out.push_back({a, b, speed, cam, title});
    };
    // First frame where something is true.
    auto first = [&](auto test) { for (size_t i = 0; i < f.size(); ++i) if (test(f[i])) return i; return f.size(); };
    const size_t none = f.size();

    add(0, 0.0f, 4.2f, 0.7f, REEL_LIFTOFF, "LIFTOFF");
    size_t i = first([](const Simulation &s) { return s.separated && !TestHop(s); });
    if (i != none) add(i, 0.7f, 1.6f, 0.4f, REEL_STAGING, "HOT-STAGING");

    if ((i = first([](const Simulation &s) { return s.boosterCatching; })) != none) add(i, 3.4f, 1.0f, 0.6f, REEL_BOOSTER_CATCH, "BIG RUZ CAUGHT");
    else if ((i = first([](const Simulation &s) { return s.boosterSplashed; })) != none) add(i, 3.0f, 2.5f, 0.8f, REEL_BOOSTER_AWAY, "BIG RUZ SPLASHDOWN");
    else if ((i = first([](const Simulation &s) { return s.boosterCrashed; })) != none) add(i, 1.6f, 1.8f, 0.45f, REEL_BOOSTER_AWAY, "BIG RUZ LOST");

    if ((i = first([](const Simulation &s) { return s.orbit == ORB_DEPLOY && SatellitesOut(s) > 0; })) != none) add(i, 1.0f, 9.0f, 2.0f, REEL_ORBIT, "BINTANGNET DEPLOY");
    if ((i = first([](const Simulation &s) { return ScopeAge(s) > 30.0f; })) != none) add(i, 20.0f, 6.0f, 3.0f, REEL_ORBIT, "THE TELESCOPE UNFOLDS");
    if ((i = first([](const Simulation &s) { return s.orbit == ORB_DOCKED; })) != none) add(i, 6.0f, 4.0f, 2.0f, REEL_ORBIT, "DOCKING WITH THE TANKER");
    if ((i = first([](const Simulation &s) { return s.orbit == ORB_STATION; })) != none) add(i, 6.0f, 4.0f, 2.0f, REEL_ORBIT, "THE SPACE STATION");

    if ((i = first([](const Simulation &s) { return s.orbit == ORB_MOON_BURN && s.orbitT > 12.0f; })) != none) add(i, 1.0f, 5.0f, 1.0f, REEL_ORBIT, "BURN FOR THE MOON");
    if ((i = first([](const Simulation &s) { return s.orbit == ORB_MOON_BRAKE && s.orbitT > 2.0f; })) != none) add(i, 1.0f, 5.0f, 1.0f, REEL_ORBIT, "INTO LUNAR ORBIT");
    if ((i = first([](const Simulation &s) { return s.orbit == ORB_SURFACE; })) != none)
    {
        add(i, 9.0f, 2.5f, 1.5f, REEL_MOON, "MOON LANDING");
        if ((i = first([](const Simulation &s) { return s.orbit == ORB_SURFACE && s.orbitT > 34.0f; })) != none) add(i, 0.0f, 14.0f, 2.0f, REEL_MOONWALK, "ON THE MOON");
    }
    if ((i = first([](const Simulation &s) { return s.orbit == ORB_MOON_LIFTOFF; })) != none) add(i, 1.5f, 5.0f, 1.0f, REEL_MOON, "LIFTOFF FROM THE MOON");
    if ((i = first([](const Simulation &s) { return s.orbit == ORB_MOON_MEET && s.orbitT >= MEET_DOCK; })) != none) add(i, 5.0f, 4.0f, 1.8f, REEL_ORBIT, "THE CREW CHANGES SHIPS");

    if ((i = first([](const Simulation &s) { return s.orbit == ORB_MARS_BURN && s.orbitT > 5.0f; })) != none) add(i, 1.0f, 5.0f, 1.0f, REEL_ORBIT, "BURN FOR MARS");
    if ((i = first([](const Simulation &s) { return s.realm == REALM_SUN && MarsMission(s) && s.trimming && s.trims > 0; })) != none) add(i, 1.0f, 4.0f, 1.0f, REEL_ORBIT, "HALF WAY");

    size_t hot = 0;
    for (size_t k = 0; k < f.size(); ++k) if (!f[k].shipCrashed && f[k].separated && f[k].shipHeat > f[hot].shipHeat) hot = k;
    if (f[hot].shipHeat > 0.3f) add(hot, 1.5f, 4.0f, 1.0f, REEL_ENTRY, MarsScene(f[hot]) ? "INTO THE AIR OF MARS" : "RE-ENTRY");

    if ((i = first([](const Simulation &s) { return s.shipCatching; })) != none)
    {
        const size_t flip = first([](const Simulation &s) { return s.shipEntry == 2 && s.shipPitch > 0.8f; });
        size_t turn = none;                 // the end of the turn over the sea, where it is lowest
        for (size_t k = 0; k < f.size(); ++k) if (f[k].swoop && fabsf(f[k].shipBank) > 0.36f) turn = k;
        if (turn != none) add(turn, 5.0f, 1.5f, 1.3f, REEL_TURN, "THE TURN OVER THE GULF");
        if (flip != none) add(flip, 0.4f, 3.4f, 0.7f, REEL_FLIP, "THE FLIP");
        add(i, 3.4f, 1.2f, 0.6f, REEL_SHIP_CATCH, "RUZSHIP CAUGHT");
    }
    else if ((i = first([](const Simulation &s) { return OnMars(s); })) != none)
    {
        const size_t flip = first([](const Simulation &s) { return MarsScene(s) && s.shipEntry == 2 && s.shipPitch > 0.8f; });
        if (flip != none) add(flip, 0.4f, 3.4f, 0.7f, REEL_FLIP, "THE FLIP");
        add(i, 5.0f, 2.5f, 0.9f, REEL_MARS, "MARS LANDING");
        const size_t out = first([](const Simulation &s) { return SinceMars(s) > 24.0f; }), grown = first([](const Simulation &s) { return SinceMars(s) > MARS_LATER + 0.7f; });
        if (out != none) add(out, 0.0f, 12.0f, 1.7f, REEL_BASE, "ON MARS");
        if (grown != none) add(grown, 0.0f, 8.0f, 1.3f, REEL_BASE, MarsPiece(f[grown].marsBase + 1));
    }
    else if ((i = first([](const Simulation &s) { return s.shipSplashed; })) != none) add(i, 3.0f, 2.5f, 0.8f, REEL_SHIP_AWAY, TestHop(f[i]) ? "RUZSHIP LANDED" : "RUZSHIP SPLASHDOWN");
    else if ((i = first([](const Simulation &s) { return s.shipCrashed; })) != none) add(i, 1.6f, 1.8f, 0.45f, REEL_SHIP_AWAY, "RUZSHIP LOST");

    std::stable_sort(out.begin(), out.end(), [](const ReelShot &a, const ReelShot &b) { return a.from < b.from; });
    return out;
}

FlightStats StatsOf(const std::vector<Simulation> &frames)
{
    FlightStats st;
    for (const Simulation &s : frames)
    {
        const bool up = s.separated, orbit = s.orbit != ORB_NONE;
        const float v = orbit ? (float)sqrt(s.orbVr * s.orbVr + s.orbVt * s.orbVt) : fabsf(up ? s.shipVelocity : s.stackVelocity);
        st.topSpeed = std::max(st.topSpeed, v * 36.0f);
        if (MarsMission(s) && s.leftEarth >= 0.0) st.highest = std::max(st.highest, (float)((SeeWorld(s, WORLD_EARTH).away - 64000.0) / 100.0));
        else if (MoonFlight(s)) st.highest = std::max(st.highest, (float)(EarthDistance(s) - 64000.0) / 100.0f);
        else st.highest = std::max(st.highest, (orbit ? std::max((float)s.orbY, s.shipY) : (up ? s.shipY : s.stackY)) / 100.0f);
        if (!s.shipCaught && !s.shipCatching && !s.shipCrashed) { st.peakG = std::max(st.peakG, s.shipG); st.time = s.missionTime; }
    }
    return st;
}

void ReelCamera(Camera3D &c, const Reel &reel, const Simulation &s)
{
    const float t = reel.t, by = s.separated ? s.boosterY : s.stackY, sy = s.separated ? s.shipY : StackedShipY(s);
    const Vector3 booster = {s.boosterX, by + BOOSTER_HEIGHT * 0.5f, s.boosterOut.z}, ship = {PlaceOf(s).x, sy + SHIP_HEIGHT * 0.5f, PlaceOf(s).z};
    auto round = [](Vector3 at, float yaw, float up, float dist)
    { return Vector3{at.x + dist * cosf(up) * sinf(yaw), at.y + dist * sinf(up), at.z + dist * cosf(up) * cosf(yaw)}; };
    c.up = {0, 1, 0};
    c.projection = CAMERA_PERSPECTIVE;
    switch (reel.shots[reel.at].cam)
    {
        case REEL_LIFTOFF:              // low at the edge of the apron, looking up
            c.position = {-25.0f - 0.5f * t, 0.6f, 27.0f};
            c.target = {0.0f, 9.0f + by * 0.85f, 0.0f};
            c.fovy = 56.0f;
            break;
        case REEL_STAGING:
        {
            const Vector3 mid = Vector3Scale(VAdd(booster, ship), 0.5f);
            c.position = round(mid, 0.55f - 0.07f * t, -0.12f, 40.0f + 0.95f * std::max(fabsf(ship.y - booster.y) - 14.0f, 0.0f));
            c.target = mid;
            c.fovy = 50.0f;
            break;
        }
        case REEL_BOOSTER_CATCH:        // level with the arms
            c.position = {-17.0f + 0.6f * t, 25.0f, 21.0f};
            c.target = {booster.x * 0.7f, ClampF(booster.y + 3.0f, 10.0f, 90.0f), 0.0f};
            c.fovy = 60.0f;
            break;
        case REEL_SHIP_CATCH:           // from the other side, a little above
            c.position = VAdd({16.0f - 0.5f * t, 33.0f, 22.0f}, ShipTower(s));
            c.target = {ShipTower(s).x + (ship.x - ShipTower(s).x) * 0.7f, ClampF(ship.y, 20.0f, 110.0f), ShipTower(s).z};
            c.fovy = 60.0f;
            break;
        case REEL_ORBIT:
            c.position = round(ship, 0.7f - 0.06f * t, 0.22f, 27.0f);
            c.target = ship;
            c.fovy = 50.0f;
            break;
        case REEL_ENTRY:                // from below, at the glowing side
            c.position = round(ship, -0.55f + 0.09f * t, -0.20f, 22.0f - 0.5f * t);
            c.target = ship;
            c.fovy = 48.0f;
            break;
        case REEL_FLIP:
            c.position = round(ship, 0.45f - 0.05f * t, -0.38f, 27.0f);
            c.target = ship;
            c.fovy = 50.0f;
            break;
        case REEL_TURN:                 // from outside of the turn, with the place it is going to behind it
        {
            const Vector3 out = Vector3Normalize({ship.x, ship.y * 0.55f + 20.0f, ship.z});
            c.position = VAdd(ship, Vector3Scale(out, 27.0f - 0.6f * t));
            c.target = VAdd(ship, Vector3Scale(out, -14.0f));
            c.fovy = 50.0f;
            break;
        }
        case REEL_MOON:                 // from the ground
            c.position = {MOON_SITE_X + s.moonX - 19.0f + 0.4f * t, GROUND_Y + 1.7f, 23.0f};
            c.target = {ship.x, std::max(ship.y - 1.0f, GROUND_Y + 5.0f), 0.0f};
            c.fovy = ClampF(2.0f * atanf(15.0f / Vector3Distance(c.position, c.target)) * RAD2DEG, 8.0f, 52.0f);
            return;
        case REEL_MOONWALK:
            if (!MoonwalkCamera(c, s)) { c.position = round(ship, -0.5f, 0.12f, 30.0f); c.target = ship; c.fovy = 50.0f; }
            return;
        case REEL_MARS:                 // the same, next to the base
            c.position = {ship.x - 17.0f + 0.4f * t, GROUND_Y + 1.5f, 22.0f};
            c.target = {ship.x, std::max(ship.y - 1.0f, GROUND_Y + 5.0f), 0.0f};
            c.fovy = ClampF(2.0f * atanf(14.0f / Vector3Distance(c.position, c.target)) * RAD2DEG, 8.0f, 54.0f);
            return;
        case REEL_BASE:
            if (!MarsCamera(c, s)) { c.position = round(ship, -0.5f, 0.12f, 30.0f); c.target = ship; c.fovy = 50.0f; }
            return;
        case REEL_BOOSTER_AWAY:
        case REEL_SHIP_AWAY:
        {
            const Vector3 at = reel.shots[reel.at].cam == REEL_SHIP_AWAY ? ship : booster;
            c.position = round(at, -0.6f + 0.05f * t, 0.10f, 52.0f);
            c.target = at;
            c.fovy = 50.0f;
            break;
        }
    }
    c.position.y = std::max(c.position.y, 0.6f);
}

void CheerCamera(Camera3D &c, float k)
{
    k = Smooth01(k);
    c.position = VLerp(c.position, {-34.0f, 3.0f, 58.0f}, k);
    c.target = VLerp(c.target, {-14.0f, 35.0f, -10.0f}, k);
    c.fovy = LerpF(c.fovy, 62.0f, k);
}

float ReelSeconds(const Reel &r, float frameTime)
{
    float t = 0.0f;
    for (const ReelShot &s : r.shots) t += (s.to - s.from) * frameTime / s.speed;
    return t;
}

void DrawReel(const Reel &r, int sw, int sh)
{
    // Black for a moment at every cut.
    const float dark = std::max(1.0f - r.t / 0.30f, 1.0f - r.left / 0.25f);
    if (dark > 0.0f) DrawRectangle(0, 0, sw, sh, Fade(BLACK, ClampF(dark, 0.0f, 1.0f)));

    const int bar = sh / 9;
    DrawRectangle(0, 0, sw, bar, BLACK);
    DrawRectangle(0, sh - bar, sw, bar, BLACK);

    const ReelShot &s = r.shots[r.at];
    const int x = sw / 16, y = sh - bar + bar / 2;
    DrawRectangle(x, y - 22, 4, 44, {90, 200, 255, 255});
    UiText(s.title, x + 18, y - 22, 28, WHITE);
    UiText(s.speed < 0.95f ? "SLOW MOTION" : "HIGHLIGHTS", x + 18, y + 9, 14, {150, 165, 180, 255});
    if (r.film) UiTextRight(r.line.c_str(), sw - x, y - 7, 16, {150, 165, 180, 255});
    else UiTextRight(pad::Say("{<X>|S}: SAVE AS VIDEO      {<A>|SPACE}: SKIP"), sw - x, y - 7, 16, {150, 165, 180, 255});
    if (r.film && r.at == 0)
    {
        const float a = Smooth01(std::min((r.t - 0.4f) / 0.6f, (4.2f - r.t) / 0.7f)), k = sh / 720.0f;
        BoldText(r.title.c_str(), sw * 0.5f, sh * 0.27f, 34.0f * k, Fade(WHITE, a), ALIGN_CENTER);
        UiTextCentered(r.line.c_str(), sw / 2, (int)(sh * 0.27f + 34.0f * k), (int)(18 * k), Fade({130, 200, 255, 255}, a));
    }
    for (size_t i = 0; i < r.shots.size(); ++i)
        DrawRectangle(sw / 2 - (int)r.shots.size() * 11 + (int)i * 22, y - 2, 16, 4, i == r.at ? WHITE : (i < r.at ? Color{110, 125, 140, 255} : Color{48, 56, 66, 255}));
}

void DrawMissionCard(const Simulation &s, const FlightStats &st, float t, float left, int sw, int sh)
{
    const float a = Smooth01(ClampF(std::min(t / 0.6f, left), 0.0f, 1.0f));
    if (a <= 0.0f) return;
    const int w = 560, h = 252, x = sw / 28, y = std::max(60, sh / 7) - (int)(16.0f * (1.0f - a));
    DrawRectangle(x, y, w, h, Fade({6, 10, 16, 255}, 0.80f * a));
    DrawRectangle(x, y, w, 3, Fade({90, 200, 255, 255}, a));
    const bool mars = OnMars(s);
    UiTextCentered(mars ? TextFormat("SHIP %d IS ON MARS", s.marsBase + 1) : "MISSION COMPLETE", x + w / 2, y + 20, 32, Fade(WHITE, a));
    UiTextCentered(mars ? TextFormat("BUILT WITH WHAT IT BROUGHT: %s", MarsPiece(s.marsBase + 1)) : s.moonLanded ? "TO THE MOON AND BACK, BOTH VEHICLES CAUGHT" : "BOTH VEHICLES CAUGHT", x + w / 2, y + 60, 14, Fade({110, 235, 150, 255}, a));

    auto vehicle = [&](int cx, const char *name, float score)
    {
        UiTextCentered(name, cx, y + 92, 14, Fade({150, 165, 180, 255}, a));
        UiTextCentered(GradeFor(score), cx, y + 110, 44, Fade(WHITE, a));
        UiTextCentered(TextFormat("%.0f / 100", score), cx, y + 158, 15, Fade({150, 165, 180, 255}, a));
    };
    vehicle(x + w / 4, TextFormat("BIG RUZ B%d, FLIGHT %d", s.boosterSerial, s.boosterFlights + 1), s.boosterScore);
    vehicle(x + w * 3 / 4, "RUZSHIP", s.shipScore);

    auto fact = [&](int i, const char *name, const char *value)
    {
        const int cx = x + w * (2 * i + 1) / 8;
        UiTextCentered(value, cx, y + 194, 20, Fade(WHITE, a));
        UiTextCentered(name, cx, y + 220, 14, Fade({120, 135, 150, 255}, a));
    };
    if (mars)
    {
        fact(0, "ON THE WAY", TextFormat("%d DAYS", CruiseDay(s)));
        fact(1, "TOP SPEED", TextFormat("%.0f KM/H", st.topSpeed));
        fact(2, "FROM THE EARTH", TextFormat("%.0f MILLION KM", st.highest / 1e6f));
        fact(3, "PEOPLE ON MARS", TextFormat("%d", MarsPeople(s.marsBase + 1)));
        return;
    }
    fact(0, "FLIGHT TIME", st.time < 3600.0f ? TextFormat("%d:%02d", (int)st.time / 60, (int)st.time % 60) : TextFormat("%d H %02d MIN", (int)st.time / 3600, (int)st.time / 60 % 60));
    fact(1, "TOP SPEED", TextFormat("%.0f KM/H", st.topSpeed));
    fact(2, "HIGHEST", TextFormat("%.0f KM", st.highest));
    fact(3, "PEAK LOAD", TextFormat("%.1f G", st.peakG));
}