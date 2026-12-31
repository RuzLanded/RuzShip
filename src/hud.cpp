// Notes, orbit numbers, flight instruments, engineering panel, help menu. The bar at the bottom is in telemetry.cpp.

#include "config.h"
#include "util.h"
#include "simulation.h"
#include "anomaly.h"
#include "approach.h"
#include "camera.h"
#include "orbit.h"
#include "moon.h"
#include "mars.h"
#include "mars_base.h"
#include "free_flight.h"
#include "landing_guide.h"
#include "landing_help.h"
#include "orbit_map.h"
#include "pad_draw.h"
#include "menu.h"
#include "ui.h"
#include "telemetry.h"
#include "hud.h"
#include "missions.h"

using pad::Say;
using pad::DirectLever;

namespace
{
const Color PANEL = {8, 12, 18, 255};
const Color DIM = {150, 164, 180, 255};
const Color FAINT = {70, 82, 96, 255};
const Color OKAY = UI_GOOD, WARN = UI_WARN, BAD = UI_BAD, INFO = UI_INFO;
const Color HILITE_INK = {255, 200, 96, 255};

std::string Far(double units) { const double km = units / 100.0; return km < 999500.0 ? TextFormat("%.0f KM", km) : TextFormat("%.1f M KM", km / 1e6); }
std::string Clock(double t) { if (t >= 172800.0) return TextFormat("%.0f DAYS", t / 86400.0); const long n = (long)std::max(t, 0.0); return n >= 3600 ? TextFormat("%ld:%02ld:%02ld", n / 3600, n / 60 % 60, n % 60) : TextFormat("%ld:%02ld", n / 60, n % 60); }

// ---------- the small orbit map and the numbers that go with it ----------
void OrbitPanel(const Simulation &s, const HudInfo &info, int right, int y, int sh)
{
    const int W = info.map ? 236 : (int)ClampF(sh * 0.27f, 220.0f, 330.0f), M = info.map ? 0 : W * 4 / 5, x = right - W;
    const bool round = s.orbit != ORB_NONE || (FreeMission(s) && !s.shipCrashed);
    const orbitmap::Facts &f = orbitmap::Now();
    auto clock = [](float t) { const int n = (int)std::max(t, 0.0f); return n >= 3600 ? TextFormat("%d:%02d:%02d", n / 3600, n / 60 % 60, n % 60) : TextFormat("%d:%02d", n / 60, n % 60); };

    // Collected first, because the panel is as tall as they need.
    struct Line { const char *k; std::string v; Color c; };
    std::vector<Line> lines;
    auto row = [&](const char *k, const std::string &v, Color c) { lines.push_back({k, v, c}); };
    const bool moon = MoonFlight(s), wide = orbitmap::Wide();
    if (MarsFlight(s) && !s.shipCrashed)
    {
        const double next = ToNextEvent(s);
        if (next > 0.0 && next < 9e5 * 86.4) row(MarsNextName(s), Clock(next), next < 30.0 ? OKAY : WHITE);
        if (wide)
        {
            row("FROM THE EARTH", Far(SeeWorld(s, WORLD_EARTH).away - 64000.0), WHITE);
            row("FROM MARS", Far(SeeWorld(s, WORLD_MARS).away - MARS_RADIUS), WHITE);
            if (s.leftEarth >= 0.0 && s.marsDue > s.clock) row("LANDING IN", Clock(s.marsDue - s.clock), WHITE);
        }
        else if (s.realm == REALM_EARTH)
        {
            row("HIGHEST (AP)", s.orbitHigh < 9e5f ? TextFormat("%.0f KM", s.orbitHigh / 100.0f) : "LEAVING", s.orbitHigh < 9e5f ? WHITE : OKAY);
            row("LOWEST (PE)", TextFormat("%.0f KM", s.orbitLow / 100.0f), WHITE);
        }
        else row("ABOVE THE GROUND", Far(s.orbY), WHITE);
    }
    else if (moon && !s.shipCrashed)
    {
        const double next = ToNextEvent(s);
        if (next > 0.0 && next < 9e5) row(MoonNextName(s), Clock(next), next < 30.0 ? OKAY : WHITE);
        if (wide)
        {
            row("FROM THE EARTH", TextFormat("%.0f KM", (EarthDistance(s) - 64000.0) / 100.0), WHITE);
            row("FROM THE MOON", TextFormat("%.0f KM", (SeeMoon(s).away - MOON_RADIUS) / 100.0), WHITE);
        }
        else if (s.orbit == ORB_DESCENT || s.orbit == ORB_TOUCHDOWN)
        {
            const float down = (float)-s.orbVr * 10.0f, off = fabsf((float)s.orbS) * 10.0f;
            row("HEIGHT", HeightShown(s, false) < 9950.0f ? TextFormat("%.0f M", HeightShown(s, false)) : TextFormat("%.1f KM", HeightShown(s, false) / 1000.0f), WHITE);
            row("SINKING", TextFormat("%.1f M/S", down), s.orbit == ORB_TOUCHDOWN && down > 22.0f && HeightShown(s, false) < 200.0f ? BAD : WHITE);
            row("SIDEWAYS", TextFormat("%+.1f M/S", s.orbVt * 10.0), s.orbit == ORB_TOUCHDOWN && fabs(s.orbVt) > 1.4 ? WARN : WHITE);
            row("TO THE SITE", off < 9950.0f ? TextFormat("%.0f M", off) : TextFormat("%.0f KM", off / 1000.0f), WHITE);
        }
        else
        {
            row("HIGHEST (AP)", s.orbitHigh < 9e5f ? TextFormat("%.0f KM", s.orbitHigh / 100.0f) : "LEAVING", s.orbitHigh < 9e5f ? WHITE : WARN);
            row("LOWEST (PE)", s.orbitLow > 0.0f ? TextFormat("%.1f KM", s.orbitLow / 100.0f) : "NOT IN ORBIT", s.orbitLow > 0.0f ? WHITE : WARN);
            if (info.map && f.period > 0.0f) row("ONCE AROUND", clock(f.period), WHITE);
        }
    }
    else if (round)
    {
        const bool down = MarsScene(s);         // there is no orbit to look after, it goes straight in
        const bool stays = s.orbitHigh < 9e5f || (MoonMission(s) && s.orbitHigh < 8e6f);      // back from the Moon it still reaches up there
        if (down) row("ABOVE THE GROUND", TextFormat("%.1f KM", s.shipY / 100.0f), WHITE);
        else row("HIGHEST (AP)", stays ? TextFormat("%.0f KM", s.orbitHigh / 100.0f) : "LEAVING", stays ? WHITE : WARN);
        if (info.map && f.toHigh >= 0.0f) row("   THERE IN", clock(f.toHigh), WHITE);
        if (!down) row("LOWEST (PE)", s.orbitLow > 0.0f ? TextFormat("%.0f KM", s.orbitLow / 100.0f) : "NOT IN ORBIT", s.orbitLow > 0.0f ? WHITE : WARN);
        if (info.map && f.toLow >= 0.0f) row("   THERE IN", clock(f.toLow), WHITE);
        if (info.map && f.period > 0.0f) row("ONCE AROUND", clock(f.period), WHITE);
        if (s.orbit == ORB_WAIT)
        {
            row("DEORBIT WINDOW", s.windowTime < 5.0f ? "NOW" : clock(s.windowTime), s.windowTime < 5.0f ? OKAY : WHITE);
            row("LANDS NOW", TextFormat("%+.0f KM OFF", s.landingMiss / 100.0f), fabsf(s.landingMiss) < 4000.0f ? OKAY : DIM);
        }
        else if (s.orbit == ORB_ENTRY)
        {
            row(down ? "TO THE BASE" : "TO THE TOWER", TextFormat("%.0f KM", fabs(DownrangeOf(s)) / 100.0), WHITE);
            const float miss = orbitmap::Now().miss;            // the same prediction as the marker on the map
            row("PREDICTED MISS", fabsf(miss) < 450.0f ? "ON TARGET" : TextFormat("%+.0f KM", miss / 100.0f), fabsf(miss) < 450.0f ? OKAY : (fabsf(miss) < 3000.0f ? WARN : BAD));
        }
        else
        {
            const double R = PlanetRadius(s);
            row("SPEED TO ORBIT", s.orbitReached ? "DONE" : TextFormat("%.0f KM/H", std::max(0.0, sqrt(s.gravity * R * R / (R + OrbitHeight(s))) - s.orbVt) * 36.0), s.orbitReached ? OKAY : WHITE);
        }
    }
    else if (f.toHigh >= 0.0f)
    {
        row("HIGHEST (AP)", f.high < 995.0f ? TextFormat("%.1f KM", f.high / 100.0f) : TextFormat("%.0f KM", f.high / 100.0f), WHITE);
        row("   THERE IN", clock(f.toHigh), WHITE);
    }

    const int H = 30 + M + (M && !lines.empty() ? 8 : 0) + 19 * (int)lines.size() + (lines.empty() ? 0 : 6);
    if (info.map) orbitmap::KeepClear({(float)x, (float)y, (float)W, (float)H});
    DrawRectangle(x, y, W, H, Fade(PANEL, 0.80f));
    UiText(MarsScene(s) || (wide && MarsFlight(s)) ? (s.realm == REALM_MARS ? "DOWN TO MARS" : "TO MARS") : wide ? (s.orbit == ORB_HOMEBOUND || s.orbit == ORB_HOME_BURN ? "ON THE WAY HOME" : "TO THE MOON") : NearMoonGround(s) ? "OVER THE MOON" : TextFormat("%s%s", s.planet == 2 ? "EARTH" : PLANETS[s.planet].name, round ? " ORBIT" : ""), x + 12, y + 9, 13, DIM);
    UiTextRight(TextFormat(pad::Say("{<RIGHT> |M: }%s"), info.map ? "CLOSE MAP" : "BIG MAP"), x + W - 12, y + 9, 13, INFO);
    if (M) orbitmap::DrawSmall(s, {(float)x + 1, (float)y + 30, (float)W - 2, (float)M});
    int ry = y + 30 + M + (M ? 8 : 0);
    for (const Line &l : lines) { UiText(l.k, x + 12, ry, 13, DIM); UiTextRight(l.v.c_str(), x + W - 12, ry, 13, l.c); ry += 19; }
}
// The throttle: what is asked for (mark) and what the engines do (bar).
void ThrottleBar(int bx, int by, int bh, float ask, float thr, int lever)
{
    const Color mark = lever == 1 ? INFO : WHITE;
    DrawRectangle(bx - 5, by - 22, 26, bh + 30, Fade(PANEL, 0.86f));
    DrawRectangle(bx, by, 14, bh, {40, 48, 58, 255});
    for (int i = 1; i < 4; ++i) DrawRectangle(bx, by + bh * i / 4, 14, 1, Fade(WHITE, 0.25f));
    DrawRectangle(bx, by + (int)(bh * (1.0f - thr)), 14, (int)(bh * thr), WARN);
    DrawRectangle(bx - 4, by + (int)(bh * (1.0f - ask)) - 1, 22, 3, mark);
    UiTextCentered(TextFormat("%.0f", ask * 100.0f), bx + 7, by - 18, 13, mark);
    if (lever == 2) UiTextCentered("HOLD", bx + 7, by + bh + 10, 12, WHITE);
}

// ---------- flying by hand: attitude ball, throttle, path ----------
// order = where the line with the orders goes, when that is not above the ball.
void FlightInstruments(const Simulation &s, int cx, int bottom, int lever, const Vector2 *order = nullptr)
{
    const float rot = s.separated ? s.shipPitch : s.boosterRotation, path = PathAngle(s), R = 74.0f;
    const float vx = s.separated ? (s.orbit != ORB_NONE ? (float)s.orbVt : s.shipVX) : s.boosterVX, vy = s.separated ? s.shipVelocity : s.stackVelocity, v = hypotf(vx, vy);
    const Vector2 c = {(float)cx, (float)bottom - R - 14.0f};
    const bool landing = guide::Landing(s);
    if (landing && cx > 262) { guide::Order(s, order ? (int)order->x : cx, order ? (int)order->y : bottom - 198); guide::SideView(s, (int)(c.x - R) - 51, bottom - 166); guide::TopView(s, false, (int)(c.x - R) - 51 - guide::SideViewWidth() - 6, bottom - 166); }
    // The ball: sky and ground turn behind a fixed ship, up is where the nose points.
    DrawCircleV(c, R + 8.0f, Fade(PANEL, 0.86f));
    const float turn = rot * RAD2DEG;
    DrawCircleSector(c, R, 180.0f - turn, 360.0f - turn, 48, {52, 112, 172, 255});
    DrawCircleSector(c, R, -turn, 180.0f - turn, 48, {124, 84, 48, 255});
    auto on = [&](float a, float r) { a -= rot; return Vector2{c.x + r * sinf(a), c.y - r * cosf(a)}; };      // a = angle from the vertical
    DrawLineEx(on(-MY_PI * 0.5f, R), on(MY_PI * 0.5f, R), 2.0f, Fade(WHITE, 0.9f));
    for (int d = 0; d < 360; d += 15)
    {
        const float a = d * DEG2RAD;
        DrawLineEx(on(a, R - (d % 45 ? 5.0f : 11.0f)), on(a, R), d % 45 ? 1.0f : 2.0f, Fade(WHITE, 0.75f));
    }
    {
        const Vector2 up = on(0.0f, R - 24.0f);
        UiTextCentered("UP", (int)up.x, (int)up.y - 7, 13, WHITE);
    }
    if (v > 2.0f)
    {
        // Prograde: a ring with three ticks. Retrograde: a ring with a cross.
        const Vector2 p = on(path, R - 17.0f), q = on(path + MY_PI, R - 17.0f);
        const Color g = {190, 240, 90, 255};
        DrawRing(p, 6.0f, 8.0f, 0.0f, 360.0f, 20, g);
        DrawCircleV(p, 2.0f, g);
        for (int k = 0; k < 3; ++k) { const float a = (k * 90.0f - 180.0f) * DEG2RAD; DrawLineEx({p.x + 8 * cosf(a), p.y + 8 * sinf(a)}, {p.x + 13 * cosf(a), p.y + 13 * sinf(a)}, 2.0f, g); }
        DrawRing(q, 6.0f, 8.0f, 0.0f, 360.0f, 20, Fade(g, 0.75f));
        DrawLineEx({q.x - 5, q.y - 5}, {q.x + 5, q.y + 5}, 2.0f, Fade(g, 0.75f)); DrawLineEx({q.x - 5, q.y + 5}, {q.x + 5, q.y - 5}, 2.0f, Fade(g, 0.75f));
    }
    // The ship itself, always nose up.
    DrawLineEx({c.x - 20, c.y}, {c.x - 7, c.y}, 3.0f, HILITE_INK); DrawLineEx({c.x + 7, c.y}, {c.x + 20, c.y}, 3.0f, HILITE_INK);
    DrawTriangle({c.x, c.y - 9}, {c.x - 6, c.y + 4}, {c.x + 6, c.y + 4}, HILITE_INK);
    DrawTriangle({c.x, c.y - R - 1}, {c.x - 6, c.y - R - 11}, {c.x + 6, c.y - R - 11}, HILITE_INK);
    DrawRing(c, R, R + 3.0f, 0.0f, 360.0f, 64, {30, 38, 48, 255});

    // How far it leans out of the plane of this ball, on its belly how far it banks: an arrow that way, as the picture shows it.
    const Sideways &out = s.separated ? s.shipOut : s.boosterOut;
    {
        const float flat = s.separated ? Smooth01((fabsf(WrapAngle(s.shipPitch)) - 0.65f) / 0.45f) : 0.0f, over = LerpF(out.lean, out.bank, flat), deg = fabsf(over) * RAD2DEG;
        if (deg > 1.5f)
        {
            const int w = WayArrow(0.0f, over);
            const Vector2 d = w == 2 ? Vector2{0, -1} : w == -2 ? Vector2{0, 1} : Vector2{w > 0 ? 1.0f : -1.0f, 0}, n = {-d.y, d.x};
            const float from = 13.0f, l = from + 30.0f * std::min(deg / 35.0f, 1.0f);
            const Color k = !s.separated && deg > 14.0f && s.stackY < 900.0f ? BAD : WHITE;
            DrawLineEx({c.x + d.x * from, c.y + d.y * from}, {c.x + d.x * l, c.y + d.y * l}, 4.0f, k);
            const Vector2 tip = {c.x + d.x * (l + 9.0f), c.y + d.y * (l + 9.0f)}, a = {c.x + d.x * l + n.x * 8.0f, c.y + d.y * l + n.y * 8.0f}, b = {c.x + d.x * l - n.x * 8.0f, c.y + d.y * l - n.y * 8.0f};
            DrawTriangle(tip, a, b, k); DrawTriangle(tip, b, a, k);
            UiTextCentered(TextFormat("%.0f %s", deg, WayName(0.0f, over)), (int)c.x, (int)(c.y + (w == -2 ? -30.0f : 16.0f)), 12, k);
        }
    }

    // Throttle on the left.
    const float ask = s.separated ? s.shipThrottle : s.boosterThrottleCmd, thr = s.separated ? s.shipThrottleActual : s.boosterThrottle;
    const int bx = (int)(c.x - R) - 34, by = (int)(c.y - 56), bh = 112;
    ThrottleBar(bx, by, bh, ask, thr, s.separated && s.help ? 0 : lever);
    // Landing without help: with the throttle at this mark it stops right where it should.
    if (landing && (!s.help || s.helpLight) && s.orbVr < -2.0 && fabsf(s.shipPitch) < 0.9f)
    {
        const float need = BrakeShare(s), my = by + bh * (1.0f - ClampF(need, 0.0f, 1.0f));
        const Color k = need > 0.95f ? BAD : need > 0.58f ? WARN : OKAY;
        DrawTriangle({bx - 13.0f, my - 6.0f}, {bx - 13.0f, my + 6.0f}, {bx - 4.0f, my}, k);
        DrawRectangle(bx - 4, (int)my - 1, 22, 3, k);
    }

    // Numbers on the right.
    const int tx = (int)(c.x + R) + 18; int ty = (int)(c.y - 72);
    DrawRectangle(tx - 6, ty - 6, 232, 162, Fade(PANEL, 0.80f));
    auto row = [&](const char *k, const char *t, Color col) { UiText(k, tx, ty, 13, DIM); UiTextRight(t, tx + 220, ty, 13, col); ty += 19; };
    auto km = [&](float h) { const float m = h * 10.0f; return fabsf(m) < 9950.0f ? TextFormat("%.0f M", m) : TextFormat("%.1f KM", m / 1000.0f); };
    const bool round = OrbitHeight(s) > 0.0f;
    row("STABILITY", s.separated && s.help ? (s.helpLight ? "LIGHT HELP" : "LANDING HELP") : SasName(s.sas), s.sas == SAS_OFF && !s.help ? WARN : OKAY);
    row("UP / DOWN", TextFormat("%+.0f M/S", vy * 10.0f), vy < -MAX_SHIP_CATCH_SPEED && s.shipY < 300.0f && s.separated ? BAD : WHITE);
    row("ALONG THE GROUND", TextFormat("%+.0f M/S", vx * 10.0f), WHITE);
    row("TO THE SIDE", fabsf(out.vz) < 0.05f ? "0 M/S" : TextFormat("%.0f M/S %s", fabsf(out.vz) * 10.0f, WayName(0.0f, out.vz)), WHITE);
    if (round) row("HIGHEST POINT", s.orbitHigh < 9e5f ? km(s.orbitHigh) : "LEAVING", WHITE);
    if (round) row("LOWEST POINT", s.orbitLow > 0.0f ? km(s.orbitLow) : "IN THE GROUND", s.orbitLow > EntryTop(s.planet) ? OKAY : DIM);
    float aoa = fabsf(s.shipAoA) * RAD2DEG;
    if (out.Any() && v > 1.0f)          // the nose and the way it goes, both with what they have across
    {
        const float in = (sinf(rot) * vx + cosf(rot) * vy) / v, all = (cosf(out.lean) * in * v + sinf(out.lean) * out.vz) / sqrtf(v * v + out.vz * out.vz);
        aoa = std::max(aoa + (acosf(ClampF(all, -1.0f, 1.0f)) - acosf(ClampF(in, -1.0f, 1.0f))) * RAD2DEG, 0.0f);
    }
    row("ANGLE TO THE AIR", AirOf(s) > 0.0f && v > 5.0f ? TextFormat("%.0f DEG", aoa) : "--", !s.separated && aoa > 12.0f && s.stackY < 900.0f ? BAD : WHITE);
    if (s.separated && s.helpImpact < 1e8f) row("COMES DOWN", fabsf(s.helpImpact) < FREE_CATCH ? "AT THE ARMS" : TextFormat("%s %s", km(fabsf(s.helpImpact)), s.helpImpact > 0.0f ? "PAST THEM" : "SHORT"), fabsf(s.helpImpact) < FREE_CATCH ? OKAY : fabsf(s.helpImpact) < HELP_REACH ? WARN : WHITE);
    else row("HULL", TextFormat("%.0f%%", 100.0f * (1.0f - s.hullDamage)), s.hullDamage > 0.3f ? BAD : OKAY);
    if (s.hullDamage > 0.12f)
        UiTextCentered(s.separated ? (s.shipHeat > 0.3f ? "BURNING THROUGH: TURN THE BELLY INTO THE AIR" : "TOO MUCH LOAD ON THE HULL") : "TOO MUCH SIDE LOAD: NOSE INTO THE WIND", std::max(cx, 262), (int)(c.y - R) - (landing ? 86 : 48), 20, BAD);
}

// ---------- engineering panel ----------
struct Track { float t, ship, booster; };

void Details(const Simulation &s, int sw)
{
    static std::vector<Track> track;
    if (!track.empty() && s.missionTime < track.back().t) track.clear();
    if (s.launched && !s.paused && (track.empty() || s.missionTime - track.back().t > 0.5f) && track.size() < 4000)
        track.push_back({s.missionTime, s.separated ? s.shipY : s.stackY + BOOSTER_HEIGHT, s.separated ? s.boosterY : s.stackY});

    const int W = 330, x = sw - W - 16;
    int y = 48;
    DrawRectangle(x, y, W, 380, Fade(PANEL, 0.80f));
    UiText("ALTITUDE (KM)", x + 12, y + 10, 12, DIM);

    const int gx = x + 44, gy = y + 32, gw = W - 60, gh = 96;
    float top = 100.0f;
    for (const Track &p : track) top = std::max(top, std::max(p.ship, p.booster));
    top *= 1.08f;
    const float span = std::max(20.0f, track.empty() ? 0.0f : track.back().t);
    for (int i = 0; i <= 2; ++i)
    {
        const int ly = gy + gh - gh * i / 2;
        DrawRectangle(gx, ly, gw, 1, Fade(FAINT, 0.6f));
        UiTextRight(TextFormat(top > 1000.0f ? "%.0f" : "%.1f", top * i / 200.0f), gx - 6, ly - 6, 12, DIM);
    }
    auto at = [&](float t, float a) { return Vector2{gx + gw * t / span, gy + gh * (1.0f - a / top)}; };
    for (size_t i = 1; i < track.size(); ++i)
    {
        DrawLineEx(at(track[i - 1].t, track[i - 1].booster), at(track[i].t, track[i].booster), 2.0f, {110, 180, 235, 255});
        DrawLineEx(at(track[i - 1].t, track[i - 1].ship), at(track[i].t, track[i].ship), 2.0f, OKAY);
    }
    UiText("RUZSHIP", gx + 4, gy + gh + 6, 12, OKAY);
    UiText("BIG RUZ", gx + 78, gy + gh + 6, 12, {110, 180, 235, 255});

    int ry = gy + gh + 30;
    auto row = [&](const char *k, const char *v, Color c)
    {
        UiText(k, x + 12, ry, 13, DIM);
        UiTextRight(v, x + W - 12, ry, 13, c);
        ry += 18;
    };
    const float g = s.gravity;
    row("G-FORCE  SHIP / BOOSTER", TextFormat("%.1f / %.1f G", s.launched ? s.shipG : g / 9.81f, s.launched ? s.boosterG : g / 9.81f), WHITE);
    row("PEAK DYNAMIC PRESSURE", s.maxQ > 0.0f ? TextFormat("%.0f KPA AT T+%.0f", s.maxQ / 1000.0f, s.maxQTime) : "--", WHITE);
    row("OFFSET  SHIP / BOOSTER", TextFormat("%+.1f / %+.1f M", ShipSide(s) * s.shipX * 10.0f, s.boosterX * 10.0f), WHITE);

    row("BOOSTER ANGLE OF ATTACK", s.separated && s.boosterQ > 300.0f ? TextFormat("%+.1f DEG", s.boosterAoA * RAD2DEG) : "--", WHITE);
    row("BOOSTER IMPACT POINT", s.separated && !s.boosterCaught && !s.boosterCrashed && s.boosterPhase != LANDING_BURN && s.boosterImpactT > 0.0f
        ? TextFormat("%+.0f M", s.boosterImpactX * 10.0f) : "--", WHITE);

    const float aS = 0.85f * ShipMaxAccel(s, s.shipFuel) - g, aB = 0.85f * BoosterPower(s) - g;
    row("SHIP BURN ALTITUDE", s.separated && s.shipVelocity < 0.0f && aS > 0.5f && !s.shipCaught && !s.shipCrashed
        ? TextFormat("%.0f M", (s.shipVelocity * s.shipVelocity / (2.0f * aS) + CATCH_HEIGHT) * 10.0f) : "--", WHITE);
    row("BOOSTER BURN ALTITUDE", s.separated && s.boosterVelocity < 0.0f && aB > 0.5f && !s.boosterCaught && !s.boosterCrashed
        ? TextFormat("%.0f M", (s.boosterVelocity * s.boosterVelocity / (2.0f * aB) + BOOSTER_CATCH_Y) * 10.0f) : "--", WHITE);
    row("HEAT SHIELD", TextFormat("%.0f%%", s.shipHeat * 100.0f), s.shipHeat > 0.6f ? WARN : WHITE);
    row("WIND", TextFormat("%+.2f", s.windNow), WHITE);
    row("RE-ENTRY / AUTOLAND", TextFormat("%s / %s", s.autoEntry ? "AUTO" : "MANUAL", s.shipAutoland ? "ON" : "OFF"), s.autoEntry ? OKAY : WARN);
    row("BOOSTER / ASSIST", TextFormat("%s / %s", s.boosterManual ? "MANUAL" : "AUTO", s.lateralAssist ? "ON" : "OFF"), s.boosterManual ? WARN : OKAY);
}

// ---------- help menu ----------
struct Key { const char *key, *what; };   // what == nullptr: section heading

void Column(int x, int y, const Key *keys, int n)
{
    for (int i = 0; i < n; ++i)
    {
        if (!keys[i].what)
        {
            y += (i ? 8 : 0);
            UiText(keys[i].key, x, y, 13, INFO);
            y += 20;
            continue;
        }
        UiText(keys[i].key, x, y, 14, WARN);
        UiText(keys[i].what, x + 150, y, 14, WHITE);
        y += 18;
    }
}

void Help(int sw, int sh)
{
    if (pad::Used()) { DrawPadPage(sw, sh); return; }
    static const Key A[] = {
        {"FLIGHT", nullptr}, {"SPACE", "Start the countdown"}, {"T", "Hot-stage / next step / skip ahead"}, {"P", "Pause"},
        {"R", "Again from the start"}, {", / .", "Time scale (4096x to the Moon)"}, {"ESC", "Main menu"},
        {"FREE FLIGHT", nullptr}, {"LEFT / RIGHT, W / S", "Tilt: sideways, away / closer"}, {"UP / DOWN, Z / X", "Throttle, full / cut"}, {"H", "Stability: hold, prograde, ..."}, {"SPACE", "Stage, then landing help on / off"}, {"L", "Landing computer: flies it all"},
        {"RUZSHIP", nullptr}, {"UP / DOWN", "Throttle"}, {"LEFT / RIGHT, W / S", "Steer: sideways, away / closer"}, {"L / X", "Autoland / engines on, off"},
        {"V / N", "Autopilot / flip (manual)"},
        {"MINIGAMES", nullptr}, {"SPACE / ARROWS", "All you need"},
        {"BIG RUZ", nullptr}, {"B", "Autopilot / manual"}, {"I / K, [ / ]", "Throttle, steer (manual)"}, {"Z / H", "Engines / lateral assist"},
    };
    static const Key B[] = {
        {"CAMERA", nullptr}, {"0", "Free camera"}, {"F10 / F12", "Photo mode / take a picture"}, {"1 / 2 / 6 / 7", "Orbit, pad, director, tower"}, {"3 / 4 / 5", "Big Ruz, RuzShip, engines"},
        {"8 / 9", "RuzShip: flap / engine bay"}, {"TAB / F", "Switch target / auto frame"},
        {"A / D, Q / E, MOUSE", "Orbit (right button)"}, {"C", "Cockpit: right mouse looks around"}, {"WHEEL / HOME", "Zoom / reset"}, {"M", "Orbit map (in flight)"},
        {"WORLD", nullptr}, {"G", "Moon, Mars, Earth, Super-Earth"}, {"ALT + M  /  J", "Time of day / weather"}, {"F4", "Failures: off, random, always"}, {"F9", "Landing: tower, sea, force it"},
        {"DISPLAY AND SOUND", nullptr}, {"F1", "This menu"}, {"F3", "Aerodynamics, engineering, off"}, {"F2 / F11", "Graphics / fullscreen"},
        {"- / =  AND  U", "Volume / mute"}, {"F5 / F6", "Music / mission control voice"}, {"F7 / F8", "Stream view / highlights"}, {"Y / O", "Replay / export CSV"},
    };
    const int W = 780, H = 566, x = (sw - W) / 2, y = std::max(16, (sh - HudBar(sw, sh) - H) / 2);
    DrawRectangle(x, y, W, H, Fade(PANEL, 0.92f));
    UiText("CONTROLS", x + 22, y + 14, 20, WHITE);
    UiTextRight("F1 TO CLOSE", x + W - 22, y + 19, 13, DIM);
    Column(x + 22, y + 48, A, (int)(sizeof(A) / sizeof(A[0])));
    Column(x + 402, y + 48, B, (int)(sizeof(B) / sizeof(B[0])));
}
} // namespace

void DrawHelp(int sw, int sh) { Help(sw, sh); }

static int g_notesEnd = 40;
int HudNotesEnd() { return g_notesEnd; }

void DrawHUD(const Simulation &s, const HudInfo &info, int sw, int sh)
{
    if (info.noSignal)
    {
        UiTextCentered("SIGNAL LOST", sw / 2, sh / 2 - 50, 30, Fade(WHITE, 0.85f));
        UiTextCentered("PLASMA AROUND THE ANTENNAS", sw / 2, sh / 2 - 12, 14, Fade(WHITE, 0.55f));
    }
    const bool ready = !s.launched && !s.counting;
    if (info.stream && !ready && !info.showHelp && s.challenge == CHALLENGE_NONE)
    {
        if (!info.cockpit) DrawTelemetry(s, true, sw, sh);
        SoftDisc({28, 24}, 5, Fade(BAD, 0.55f + 0.45f * sinf((float)GetTime() * 3.0f)));
        UiText("LIVE", 40, 16, 15, WHITE);
        UiText(info.cameraName, 88, 17, 13, Fade(WHITE, 0.7f));
        if (info.timeScale != 1.0f) UiTextRight(TextFormat(info.timeScale < 100.0f ? "%.2gX" : "%.0fX", info.timeScale), sw - 18, 16, 14, Fade(WHITE, 0.7f));
        if (info.showDetails) Details(s, sw);
        return;
    }
    if (!info.cockpit || info.map) DrawTelemetry(s, false, sw, sh);
    const int y = sh - HudBar(sw, sh), cx = sw / 2;

    // ---------- top line: view, speed of time ----------
    std::string top = std::string(info.cameraName) + "   " + info.targetName;
    UiText(top.c_str(), 18, 16, 14, Fade(WHITE, 0.85f));
    std::string right;
    if (info.timeScale != 1.0f) right += TextFormat(info.timeScale < 100.0f ? "TIME %.2gX    " : "TIME %.0fX    ", info.timeScale);
    if (info.quality != 1) right += info.quality ? "ULTRA GRAPHICS    " : "FAST GRAPHICS    ";
    if (info.muted) right += "MUTED    ";
    right += s.realm == REALM_SUN ? "BETWEEN EARTH AND MARS    " : orbitmap::Wide() && MoonFlight(s) ? "BETWEEN EARTH AND MOON    " : TextFormat("%s %.2f G    ", PLANETS[s.planet].name, s.gravity / 9.81f);
    if (info.race) right += "RACE    ";
    else if (info.daily) right += "TODAY'S FLIGHT    ";
    else if (!info.career) right += TextFormat("FAILURES %s    ", AnomalyModeName(s.anomalyMode));
    right += TextFormat("%d FPS", GetFPS());
    UiTextRight(right.c_str(), sw - 18, 16, 14, Fade(WHITE, 0.70f));

    // ---------- things that need attention ----------
    int ny = 40;
    g_notesEnd = ny;
    const int size = (int)ClampF(sh / 60.0f, 15.0f, 26.0f), tall = size + 3;       // readable in a big window too
    auto note = [&](const char *t, Color c)
    {
        const int w = UiMeasure(t, size);
        DrawRectangle(21, ny, w + 10, tall, Fade(BLACK, 0.42f));
        DrawRectangleGradientH(31 + w, ny, 40, tall, Fade(BLACK, 0.42f), Fade(BLACK, 0.0f));
        DrawRectangle(18, ny, 3, tall, c);
        UiText(t, 28, ny + 1, size, c);
        if (info.map) orbitmap::KeepClear({18, (float)ny, w + 50.0f, tall + 4.0f});
        ny += tall + 6;
        g_notesEnd = ny;
    };
    if (!WholeFlight(s) && s.launched)
    {
        const bool booster = s.challenge == CHALLENGE_BOOSTER, over = booster ? (s.boosterCaught || s.boosterCrashed || s.boosterCatching) : (s.shipCaught || s.shipCrashed || s.shipCatching);
        if (!s.challengeOn) note(booster ? "CHALLENGE: YOU GET BIG RUZ ON THE WAY DOWN" : AirOf(s) > 0.0f ? "CHALLENGE: YOU GET RUZSHIP IN THE BELLY-FLOP" : "CHALLENGE: YOU GET RUZSHIP ON THE WAY DOWN", INFO);
        else if (!over)
        {
            note("YOU HAVE CONTROL", OKAY);
            note(Say(DirectLever() ? "{<RT> THRUST     <LT> LESS     LET GO: HOLD SPEED     <LS> STEER|UP: FULL THRUST     DOWN: CUT     RELEASE: HOLD SPEED     LEFT / RIGHT, W / S: STEER}" : "{<RT> FULL THRUST     <LT> CUT     LET GO: HOLD SPEED     <LS> STEER|UP: FULL THRUST     DOWN: CUT     RELEASE: HOLD SPEED     LEFT / RIGHT, W / S: STEER}"), WHITE);
            const float y0 = booster ? s.boosterY - BOOSTER_CATCH_Y : s.shipY - CATCH_HEIGHT, v = booster ? s.boosterVelocity : s.shipVelocity, off = booster ? s.boosterX : ShipSide(s) * s.shipX;
            const bool flip = y0 < 85.0f || v * v / (2.0f * std::max(y0, 1.0f)) > 0.30f * (ShipMaxAccel(s, s.shipFuel) - s.gravity);
            if (!booster && s.shipPitch > 0.35f && s.shipPitchTarget > 0.1f)
                note(Say(flip ? "{<B>|N}: FLIP NOW" : "{<B>|N}: FLIP UPRIGHT (SOON)"), flip ? BAD : WARN);
            else
            {
                // Light the engines when stopping needs most of what they have.
                const float a = (booster ? BoosterPower(s) : ShipMaxAccel(s, s.shipFuel)) - s.gravity, room = std::max(y0 + 0.3f * v, 0.7f),      // the time it takes to react and for the engines to spool up
                            need = v < 0.0f ? v * v / (2.0f * room) : 0.0f;
                if (need > 0.38f * a) note(need > 0.75f * a ? "FULL THRUST" : "BURN NOW", need > 0.75f * a ? BAD : WARN);
                else if (v > -3.0f && y0 > 12.0f) note("TOO SLOW: LET IT FALL", DIM);
            }
            const float beside = (booster ? s.boosterOut.z : ShipSide(s) * s.shipOut.z);
            note(TextFormat("%.0f M TO THE ARMS     %s %.0f M%s     %.0f M/S DOWN", y0 * 10.0f, WayName(off), fabsf(off) * 10.0f, fabsf(beside) > 0.4f ? TextFormat("     %s %.0f M", WayName(0.0f, beside), fabsf(beside) * 10.0f) : "", -v * 10.0f), fabsf(off) > 1.2f || fabsf(beside) > 1.3f ? WARN : DIM);
            if (!info.map && !info.showHelp) guide::TopView(s, booster, 18 + guide::TopViewWidth(), y - PadBarRoom(sh) - guide::ViewHeight() - 14);
        }
    }
    const bool byHand = FreeMission(s) && s.launched && (!s.separated || s.orbit == ORB_FREE) && !s.shipCrashed;
    if (byHand)
    {
        if (!s.separated)
        {
            if (info.pad && PadBarRoom(sh)) note("YOU FLY THIS ONE", WHITE);
            else note(Say(DirectLever() ? "YOU FLY: {<LS> TILT     <RT> THROTTLE     <LT> HOLD IT THERE     <B> STABILITY     <A> STAGE|LEFT / RIGHT, W / S TILT     UP / DOWN THROTTLE     H STABILITY     SPACE STAGES}" : "YOU FLY: {<LS> TILT     <LT><RT> THROTTLE     <B> STABILITY     <A> STAGE|LEFT / RIGHT, W / S TILT     UP / DOWN THROTTLE     H STABILITY     SPACE STAGES}"), WHITE);
            if (s.missionTime < 14.0f) note("STRAIGHT UP FIRST, THEN LEAN OVER A LITTLE AND LET IT FALL INTO ITS TURN", INFO);
            else if (s.boosterFuel <= StagingFuel(s)) note(s.boosterFuel < 25.0f ? "BIG RUZ IS NEARLY EMPTY: STAGE" : "STAGE NOW IF BIG RUZ SHOULD FLY HOME", WARN);
        }
        else
        {
            const float orbit = 0.62f * OrbitHeight(s);
            const bool up = s.orbitLow > orbit;
            if (s.help || guide::Landing(s)) {}
            else if (!s.orbitReached && s.orbitHigh < OrbitHeight(s) * 0.9f && s.orbVr > 0.0) note(TextFormat("FOR AN ORBIT: LEAN OVER UNTIL THE HIGHEST POINT IS AT %.0f KM", OrbitHeight(s) / 100.0f), INFO);
            else if (!s.orbitReached && !up && s.shipY > EntryTop(s.planet) * 1.3f) note("NOW THRUST PROGRADE AT THE TOP UNTIL THE LOWEST POINT IS UP THERE TOO", INFO);
            else if (s.orbitHigh >= 9e5f) note("YOU ARE LEAVING FOR GOOD: RETROGRADE AND FULL THRUST TO STAY", WARN);
            else if (up) note("YOU ARE IN ORBIT. TO COME BACK: RETROGRADE, AND A SHORT BURN", OKAY);
            else if (!s.help && s.orbVr < 0.0 && s.shipY < EntryTop(s.planet) + 2500.0f && s.shipY > 400.0f && AirOf(s) > 0.0f && s.shipPitch < 0.9f) note("COMING IN: TILT TO THE RIGHT, BELLY FIRST", WARN);
            if (s.help && s.helpLight) { if (!info.pad || !PadBarRoom(sh)) note(Say("{<LS> LEAN     <RT> THRUST, HALF HOVERS     <LT> ENGINES DOWN     <B> FLIP     <A> HELP OFF|LEFT / RIGHT, W / S LEAN     UP THRUST     DOWN ENGINES DOWN     H FLIP     SPACE HELP OFF}"), DIM); }
            else if (s.help) { if (!info.pad || !PadBarRoom(sh)) note(Say("{<LS> WHERE TO     <RT> MORE THRUST     <LT> FASTER DOWN     <A> HELP OFF|LEFT / RIGHT, W / S WHERE TO     UP MORE THRUST     DOWN FASTER DOWN     SPACE HELP OFF}"), DIM); }
            else if (!info.pad || !PadBarRoom(sh)) note(Say(DirectLever() ? "{<A>|SPACE}: LANDING HELP     {<LS> TILT     <RT> THROTTLE     <LT> HOLD IT     <B> STABILITY     <L3> LANDING COMPUTER|LEFT / RIGHT, W / S TILT     UP / DOWN THROTTLE     Z FULL     X CUT     H STABILITY     L LANDING COMPUTER}" : "{<A>|SPACE}: LANDING HELP     {<LS> TILT     <LT><RT> THROTTLE     <B> STABILITY     <L3> LANDING COMPUTER|LEFT / RIGHT, W / S TILT     UP / DOWN THROTTLE     Z FULL     X CUT     H STABILITY     L LANDING COMPUTER}"), DIM);
            if (s.shipFuel <= 0.0f) note("RUZSHIP IS OUT OF PROPELLANT", BAD);
            if (s.shipY > EntryTop(s.planet) + 500.0f && s.shipThrottleActual < 0.02f && (s.boosterCaught || s.boosterCrashed || s.boosterSplashed) && info.timeScale < 4.0f) note(Say("{<RB>|PERIOD KEY}: FAST FORWARD"), DIM);
        }
    }
    if (s.orbit != ORB_NONE && s.orbit != ORB_FREE)
    {
        if (!s.autoEntry && s.orbit != ORB_RENDEZVOUS && !s.shipCrashed) note(Say("RUZSHIP IS IN YOUR HANDS   ({<X>|V}: AUTOPILOT)"), WARN);
        if (s.orbit == ORB_ARRIVED) note(Say(s.mission == MISSION_STARLINK ? "{<A>|T}: OPEN THE PAYLOAD DOOR" : ScopeMission(s) ? "{<A>|T}: LET THE TELESCOPE GO" : StationMission(s) ? "{<A>|T}: FLY TO THE STATION" : "{<A>|T}: START THE RENDEZVOUS"), DIM);
        if (s.orbit == ORB_DEPLOY && ScopeMission(s) && !(s.shipAnomaly == SHIP_ANOM_DOOR && s.shipAnomalyActive))
        {
            const float t = ScopeAge(s);
            note(t < 0.0f ? "THE BIG DOOR OPENS" : t < SCOPE_FREE ? "THE TELESCOPE LEAVES ITS CRADLE" : t < 13.0f ? "SOLAR PANEL OUT: IT HAS POWER" : t < 18.0f ? "THE SUNSHIELD COMES DOWN ON BOTH SIDES" : t < 24.5f ? "FIVE FILMS AS THIN AS A HAIR, AS LARGE AS A TENNIS COURT" :
                 t < 28.0f ? "PULLED TIGHT: 85 DEGREES ON ONE SIDE, -233 ON THE OTHER" : t < 30.5f ? "THE SMALL MIRROR SWINGS OUT" : t < SCOPE_OPEN ? "THE WINGS OF THE GOLDEN MIRROR" : "IT OPENS ITS EYE", OKAY);
        }
        else if (s.orbit == ORB_DEPLOY) note(s.shipAnomaly == SHIP_ANOM_DOOR && s.shipAnomalyActive ? "THE DOOR DOES NOT MOVE" : TextFormat("SATELLITES OUT: %d OF %d", SatellitesOut(s), SATELLITES), s.shipAnomalyActive && s.shipAnomaly == SHIP_ANOM_DOOR ? BAD : OKAY);
        if (s.orbit == ORB_RENDEZVOUS)
        {
            note(TextFormat("%s %.0f M AWAY     CLOSING AT %.1f M/S", StationMission(s) ? "STATION" : "TANKER", hypotf(s.tankerX, s.tankerY - 2.75f) * 10.0f, hypotf(s.tankerVX, s.tankerVY) * 10.0f), WHITE);
            note(Say(s.autoEntry ? "{<X>|V}: DOCK BY HAND" : "{<LS>|ARROW KEYS}: THRUSTERS     TOUCH BELOW 13 M/S     {<X>|V}: AUTOPILOT"), s.autoEntry ? DIM : WARN);
        }
        if (s.orbit == ORB_DOCKED && !s.refuelled) note("DOCKED: TAKING ON PROPELLANT", OKAY);
        if (s.orbit == ORB_STATION && !s.beenAboard) note(Say(s.autoEntry ? TextFormat("{<A>|T}: GO ABOARD     UNDOCKING IN %.0f", ceilf(std::max(STATION_STAY - s.orbitT, 0.0f))) : "{<A>|T}: GO ABOARD"), OKAY);
        if (InLander(s) && !s.shipCrashed && (s.orbit == ORB_HOMEBOUND || s.orbit == ORB_ENTRY)) note("THE LANDER HAS NO HEAT SHIELD: IT WILL BURN UP", BAD);
        if (s.orbit == ORB_MOON_MEET && s.orbitT > MEET_DOCK) note("THE CREW MOVES OVER TO THE SHIP WITH THE HEAT SHIELD", OKAY);
        if (*CruiseLog(s)) note(TextFormat("DAY %d   %s", CruiseDay(s), CruiseLog(s)), OKAY);
        if ((MoonFlight(s) || MarsFlight(s)) && !s.shipCrashed)
        {
            const std::string t = info.pad ? pad::Name(pad::A) : "T", what = NextName(s);
            const double next = ToNextEvent(s);
            if (CanRush(s)) note(s.rush ? TextFormat("SKIPPING AHEAD TO: %s   (%s: STOP)", what.c_str(), t.c_str()) : TextFormat("%s: SKIP AHEAD TO: %s", t.c_str(), what.c_str()), s.rush ? OKAY : INFO);
            else if (s.orbit == ORB_MOON_WAIT || s.orbit == ORB_MOON_ORBIT || s.orbit == ORB_HOME_WAIT || s.orbit == ORB_MARS_WAIT)
            {
                if (s.eventAt > 0.0 && next > -4.5)
                {
                    if (s.autoEntry || s.deorbitNow) note(TextFormat("%s IN %.0f", what.c_str(), std::max(ceil(next), 0.0)), WHITE);
                    else note(TextFormat("%s: GO FOR THE %s", t.c_str(), what.c_str()), next < 3.0 ? OKAY : WARN);
                }
            }
            else if (s.orbit == ORB_TOUCHDOWN)
                note(Say(s.autoEntry ? "{<X>|V}: LAND BY HAND" : "{<RT>|UP}: MORE THRUST     {<LT>|DOWN}: LET IT FALL     {<LSX>|LEFT / RIGHT}: STEER     TOUCH BELOW 22 M/S"), s.autoEntry ? DIM : WARN);
            else if (s.orbit == ORB_SURFACE)
            {
                if (s.boardClock >= 0.0) note(next > 0.0 && s.clock < s.boardClock ? "THE CREW IS CALLED BACK SOON" : "THE CREW COMES BACK TO THE SHIP", WHITE);
                else note(TextFormat(s.autoEntry ? "%s: CALL THE CREW BACK AND LEAVE NOW" : "STAY AS LONG AS YOU LIKE     %s: LEAVE", t.c_str()), DIM);
            }
        }
        if (s.orbit == ORB_WAIT)
        {
            const int left = (int)ceilf(std::max(s.windowTime, 0.0f));
            const std::string in = TextFormat("%d:%02d", left / 60, left % 60);
            if (s.autoEntry && s.rush) note(Say("SKIPPING AHEAD TO THE DEORBIT BURN   ({<A>|T}: STOP)"), OKAY);
            else if (s.autoEntry && CanSkip(s)) note(TextFormat(Say("{<A>|T}: SKIP AHEAD TO THE DEORBIT BURN   (IN %s)"), in.c_str()), INFO);
            else if (s.autoEntry) note(TextFormat("DEORBIT BURN IN %d", left), WHITE);
            else if (s.windowTime < 6.0f) note(Say("{<A>|T}: DEORBIT BURN NOW"), OKAY);
            else note(TextFormat(Say("{<A>|T}: DEORBIT BURN   (WINDOW IN %s, TOO EARLY MISSES THE TOWER)"), in.c_str()), WARN);
        }
        if (s.orbit == ORB_ENTRY && CanSkip(s)) note(Say(s.rush ? "SKIPPING AHEAD TO THE RE-ENTRY   ({<A>|T}: STOP)" : "{<A>|T}: SKIP AHEAD TO THE RE-ENTRY"), s.rush ? OKAY : INFO);
        if ((s.orbit == ORB_WAIT || s.orbit == ORB_COAST_UP || (s.orbit == ORB_ENTRY && s.shipY > EntryTop(s.planet) + 1000.0f && !MarsScene(s))) && !CanSkip(s) && info.timeScale < 4.0f) note(Say("{<RB>|PERIOD KEY}: FAST FORWARD"), DIM);
    }
    if (StaticFire(s) && s.counting && s.fireT < 0.0f) note("THE CLAMPS HOLD: IT STAYS ON THE PAD", DIM);
    if (s.launched && !s.separated && !FreeMission(s))
    {
        if (s.hotStageActive) note("HOT-STAGING", WARN);
        else if (s.challenge == CHALLENGE_GAMES) {}         // the minigames ask for it
        else if (s.boosterManual)
            note(Say(s.boosterFuel <= StagingFuel(s) ? "STAGE NOW ({<A>|T}): BOOSTER RETURN FUEL IS LOW" : "{<A>|T}: HOT-STAGE"), s.boosterFuel <= StagingFuel(s) ? WARN : DIM);
        else note(TextFormat(Say("{<A>|T}: HOT-STAGE   (AUTOMATIC AT %.0f%% PROPELLANT)"), StagingFuel(s)), DIM);
    }
    if (s.shipAnomalyActive && !s.shipCaught && !s.shipSplashed && !(s.shipCrashed && s.missionTime > s.shipAnomalyTime + 25.0f))
    {
        note(ShipAnomalyName(s.shipAnomaly), ShipAnomalyDiverts(s.shipAnomaly) ? BAD : WARN);
        if (CatchForced(s) && ShipAnomalyDiverts(s.shipAnomaly) && !s.shipCrashed) note("ABORT OVERRIDDEN: GOING FOR THE CATCH", WARN);
        if (s.shipDivert && !s.shipCrashed && !MarsScene(s) && !TestHop(s)) note(HasSea(s.planet) ? "RUZSHIP DIVERTS OFFSHORE" : "RUZSHIP DIVERTS TO THE OPEN FIELD", WARN);
    }
    else if (s.shipRemote && !s.shipCrashed && !s.shipSplashed && !FreeMission(s)) note(TextFormat("%s OUT OF REACH BY %.0f KM", MarsScene(s) ? "THE BASE IS" : "TOWER", fabsf(s.landingMiss) / 100.0f), BAD);
    if (OnMars(s) && SinceMars(s) > 9.0f && SinceMars(s) < MARS_LATER - 1.0f) note(TextFormat("%s: ON TO WHAT GETS BUILT", info.pad ? pad::Name(pad::A) : "T"), DIM);
    if (s.separated && !s.shipCaught && !s.shipCrashed && !s.shipSplashed && s.orbit == ORB_NONE && !s.challengeOn)
    {
        if (HopRises(s)) note(Say("{<X>|V}: FLY IT YOURSELF     WITH FULL THRUST IT CLIMBS ON"), DIM);
        if (!s.autoEntry && !s.shipCatching) note(Say("MANUAL RE-ENTRY   ({<X>|V}: AUTOPILOT, {<B>|N}: FLIP)"), WARN);
        if (0.85f * ShipMaxAccel(s, s.shipFuel) - s.gravity <= 0.5f) note("SHIP THRUST TOO LOW FOR THIS GRAVITY", BAD);
        if ((!s.autoEntry || !s.shipSeco) && s.shipVelocity < -MAX_SHIP_CATCH_SPEED && s.shipY < 300.0f && !s.shipAutoland)
            note(MarsScene(s) || TestHop(s) ? "DESCENT TOO FAST: BURN" : "DESCENT TOO FAST: BURN BEFORE THE CATCH", BAD);
        if (s.shipFuel <= 0.0f) note("RUZSHIP IS OUT OF PROPELLANT", BAD);
        if (s.shipMissed && !s.shipCatching) note("RUZSHIP MISSED THE ARMS", BAD);
    }
    if (s.anomalyActive && !s.boosterCaught && !(s.boosterCrashed && s.missionTime > s.anomalyTime + 25.0f))
    {
        note(AnomalyName(s.anomaly), AnomalyDiverts(s.anomaly) ? BAD : WARN);
        if (s.boosterDivert && !s.boosterCrashed && !s.boosterSplashed)
            note(HasSea(s.planet) ? "CATCH ABORTED: DIVERTING OFFSHORE" : "CATCH ABORTED: DIVERTING TO THE OPEN FIELD", WARN);
        else if (!AnomalyDiverts(s.anomaly) && !s.boosterCrashed) note("STILL GOOD FOR A CATCH", OKAY);
        else if (CatchForced(s) && !s.boosterCrashed) note(ArmsJammed(s) ? "ARMS JAMMED: LANDING ON THE MOUNT" : "ABORT OVERRIDDEN: GOING FOR THE CATCH", WARN);
        else if (s.boosterDirectReturn && !s.boosterCrashed) note("TOO LOW TO DIVERT: TRYING THE CATCH", WARN);
    }
    if (s.separated && !s.boosterCaught && !s.boosterCrashed)
    {
        if (s.boosterManual && !s.challengeOn) note(TextFormat("MANUAL BOOSTER   (TOUCH DOWN BELOW %.0f KM/H)", MAX_BOOSTER_TOUCHDOWN_SPEED * 36.0f), WARN);
        if (s.boosterMissed) note(s.challenge == CHALLENGE_GAMES ? "THE ARMS WERE OPEN: DOWN TO THE MOUNT" : "BIG RUZ MISSED THE ARMS", BAD);
    }
    if (!s.lateralAssist && !s.challengeOn) note("LATERAL ASSIST OFF", WARN);

    if (!info.showHelp && !(info.cockpit && !info.map) && orbitmap::Worthwhile(s)) OrbitPanel(s, info, sw - 16 - (info.showDetails || info.showAero ? 346 : 0), 48, sh);
    if (info.map && !info.showHelp && !PadBarRoom(sh))
        UiText(Say("{<RIGHT> BACK     <RS> TURN     <LT><RT> ZOOM     <R3> RESET|M BACK     DRAG TURN     WHEEL ZOOM     C RESET     POINT AT THE PATH TO READ IT}"),
               18, y - 26, 13, Fade(WHITE, 0.70f));
    if (byHand && !info.showHelp)
    {
        if (info.map) orbitmap::KeepClear({18, y - 210.0f, 450, 180});      // in the corner, so that the planet has the middle
        if (info.cockpit && !info.map)          // in front of the right window, clear of the screens and of the way ahead
        {
            const Vector2 order = {sw * 0.5f, sw < 1700 ? sh * 0.70f - 198.0f : sh * 0.64f};         // in a small window above all of it
            FlightInstruments(s, sw - 336, (int)(sh * 0.70f), info.lever, &order);
        }
        else FlightInstruments(s, info.map ? 134 : cx, info.map ? y - 32 - PadBarRoom(sh) : y - 6 - PadBarRoom(sh), info.lever);
    }
    else if (info.hands && !info.showHelp && !info.map && !info.cockpit)
        ThrottleBar(cx - 232, y - 160 - PadBarRoom(sh), 112, info.hands == 1 ? s.boosterThrottleCmd : s.shipThrottle, info.hands == 1 ? s.boosterThrottle : s.shipThrottleActual, info.lever);
    if (info.showDetails) Details(s, sw);
    if (info.showHelp) Help(sw, sh);
    else if (!s.launched && !s.counting)
    {
        const int y1 = info.cockpit ? y - 64 : y;        // clear of the screens in there
        DrawRectangleGradientH(cx - 420, y1 - 132, 210, 98, Fade(BLACK, 0.0f), Fade(BLACK, 0.52f));
        DrawRectangle(cx - 210, y1 - 132, 420, 98, Fade(BLACK, 0.52f));
        DrawRectangleGradientH(cx + 210, y1 - 132, 210, 98, Fade(BLACK, 0.52f), Fade(BLACK, 0.0f));
        UiTextCentered(info.race ? "A RACE WITH A FRIEND" : info.daily ? "TODAY'S FLIGHT" : FlightName(s.mission, s.challenge), cx, y1 - 122, 15, INFO);
        if (StaticFire(s) && s.fireDone && s.boosterThrottle > 0.0f) {}
        else UiTextCentered(Say(StaticFire(s) ? (s.fireDone ? "PRESS {<A>|SPACE} TO FIRE AGAIN" : "PRESS {<A>|SPACE} TO LIGHT ALL 33") : "PRESS {<A>|SPACE} TO LAUNCH"), cx, y1 - 98, 26, Fade(WHITE, 0.78f + 0.22f * sinf((float)GetTime() * 3.0f)));
        if (s.challenge == CHALLENGE_GAMES) UiTextCentered(Say("{<A>  <LS>  AND  <DPAD>  ARE ALL YOU NEED|SPACE AND THE ARROW KEYS ARE ALL YOU NEED     ESC MENU}"), cx, y1 - 60, info.pad ? 16 : 14, Fade(WHITE, 0.75f));
        else UiTextCentered(info.pad ? Say("<VIEW>  WEATHER, TIME OF DAY, COCKPIT, PHOTOS AND EVERYTHING ELSE")
                         : (info.career ? "ESC MENU     F1 CONTROLS     C COCKPIT     0 FREE CAMERA     F10 PHOTO MODE" : "ESC MENU     F1 CONTROLS     C COCKPIT     0 FREE CAMERA     G WORLD     M TIME OF DAY     J WEATHER"), cx, y1 - 60, info.pad ? 16 : 14, Fade(WHITE, 0.75f));
    }
}
