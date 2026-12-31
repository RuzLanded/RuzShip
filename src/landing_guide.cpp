// Marks, orders and the side view for landing Starship by hand (see landing_guide.h).

#include "landing_guide.h"
#include "approach.h"
#include "camera.h"
#include "free_flight.h"
#include "landing_help.h"
#include "orbit.h"
#include "pad.h"
#include "ui.h"
#include "util.h"
#include "raymath.h"
#include <string>

namespace
{
const Color PANEL = {8, 12, 18, 255}, LINE = {120, 214, 255, 255};
const int SIDE_W = 176, SIDE_H = 162, TOP_W = 150;

bool Down(const Simulation &s) { return s.orbVr < -1.0; }
bool Thick(const Simulation &s) { return AirOf(s) > 0.5f; }
// How good the place is where it comes down now.
Color Verdict(const Simulation &s)
{
    const float off = fabsf(s.helpImpact);
    return off < FREE_CATCH ? UI_GOOD : off < HELP_REACH ? UI_WARN : UI_BAD;
}
const char *Far(float units)
{
    const float m = fabsf(units) * 10.0f;
    return m < 1950.0f ? TextFormat("%.0f M", m) : TextFormat("%.1f KM", m / 1000.0f);
}
// The way down from here, for drawing. One call a frame is enough for both.
const std::vector<Vector2> &Way(const Simulation &s)
{
    static std::vector<Vector2> way;
    static float at = -1.0f;
    if (at != s.missionTime) { at = s.missionTime; HelpPath(s, way); }
    return way;
}
} // namespace

namespace guide
{
int SideViewWidth() { return SIDE_W; }

bool Landing(const Simulation &s)
{
    if (!FreeMission(s) || !s.separated || s.orbit != ORB_FREE || s.shipCrashed || s.shipCaught || s.shipCatching || s.shipSplashed || s.orbitT < 1.5f) return false;
    if (s.orbitLow > 0.0f && s.orbitLow > EntryTop(s.planet)) return false;
    return s.help || (s.shipY < (Thick(s) ? EntryEnd(s.planet) + 700.0f : 2500.0f) && s.orbVr < 2.0);
}

void Marks(const Simulation &s, const Camera3D &cam, float originY, float now, int sw, int sh, int bottom)
{
    if (!Landing(s) || s.helpImpact > 1e8f || s.shipY > 6000.0f) return;
    const ShipPlace place = PlaceOf(s).Flat();
    const Vector3 ahead = Vector3Normalize(Vector3Subtract(cam.target, cam.position));
    // Drawn over the picture: light in the world would drown in the sunshine.
    auto seen = [&](float x, float y, float z, Vector2 &at)
    {
        Vector3 p = place.At({x, y, z});
        p.y -= originY;
        if (Vector3DotProduct(Vector3Subtract(p, cam.position), ahead) < 1.0f) return false;
        at = GetWorldToScreenEx(p, cam, sw, sh);
        return at.x > -200.0f && at.x < sw + 200.0f && at.y > -200.0f && at.y < bottom;
    };
    auto ring = [&](float x, float y, float r, Color c, float width)
    {
        Vector2 was{}, at{};
        bool had = false;
        for (int i = 0; i <= 40; ++i)
        {
            const float a = i * 2.0f * MY_PI / 40.0f;
            const bool here = seen(x + r * cosf(a), y, r * sinf(a), at);
            if (here && had) { SoftLine(was, at, width + 2.0f, Fade(BLACK, 0.28f * c.a / 255.0f)); SoftLine(was, at, width, c); }
            was = at; had = here;
        }
    };
    const Color c = Verdict(s);
    const float k = std::max(sh / 720.0f, 1.0f);
    const bool off = fabsf(s.helpImpact) >= FREE_CATCH;

    // The line above the arms, and the arms themselves: get onto it and stay there.
    if (!s.shipRemote)
    {
        const float top = std::min(s.shipY + 14.0f, CATCH_HEIGHT + 500.0f), step = std::max(0.035f * s.shipY, 2.6f), run = fmodf(now * 1.6f * step, step);
        for (float y = CATCH_HEIGHT + 1.5f + step - run; y < top; y += step)
        {
            Vector2 a, b;
            if (seen(0.0f, y, 0.0f, a) && seen(0.0f, y + 0.45f * step, 0.0f, b)) { SoftLine(a, b, 4.0f * k, Fade(BLACK, 0.22f)); SoftLine(a, b, 2.0f * k, Fade(LINE, 0.80f)); }
        }
        ring(0.0f, CATCH_HEIGHT + 0.6f, FREE_CATCH, Fade(LINE, 0.95f), 2.0f * k);
        Vector2 at;
        if (s.shipY > 90.0f && seen(0.0f, CATCH_HEIGHT + 0.6f, 0.0f, at))
            UiText(TextFormat("ARMS  %s", Far(hypotf(s.shipX, s.shipY - CATCH_HEIGHT))), (int)(at.x + 16 * k), (int)(at.y - 8 * k), (int)(14 * k), LINE);
    }
    if (!Down(s)) return;

    // The way down, and where it ends: on the ground, or at the arms.
    const std::vector<Vector2> &way = Way(s);
    for (size_t i = 0; i < way.size(); ++i)
    {
        Vector2 at;
        if (way[i].y < CATCH_HEIGHT && !off) break;
        if (!seen(way[i].x, way[i].y + SHIP_HEIGHT * 0.3f, s.shipOut.z * powf(1.0f - (float)i / way.size(), 1.5f), at)) continue;
        float run = fmodf((float)i / 6.0f - 1.6f * now, 1.0f);
        if (run < 0.0f) run += 1.0f;
        SoftDisc(at, (3.4f + 1.4f * run) * k, Fade(BLACK, 0.25f)); SoftDisc(at, (2.2f + 1.6f * run * run) * k, Fade(c, 0.55f + 0.45f * run));
    }
    if (off || s.shipY > 60.0f)
    {
        const bool arms = fabsf(s.helpImpact) < 14.0f && s.shipY > CATCH_ZONE_BOTTOM;
        const float y = arms ? CATCH_HEIGHT : GroundAt(s.helpImpact, s.planet) + 0.3f, r = ClampF(0.014f * s.shipY + 2.4f, 2.4f, 14.0f);
        ring(s.helpImpact, y, r, c, 2.5f * k); ring(s.helpImpact, y, r * (1.35f + 0.25f * sinf(now * 4.0f)), Fade(c, 0.45f), 1.5f * k);
    }
}

void Order(const Simulation &s, int cx, int cy)
{
    if (!Landing(s)) return;
    const float x = s.shipX, y = s.shipY, vy = (float)s.orbVr, goal = HelpGoal(s), off = fabsf(x);
    const char *side = WayName(-x);
    std::string say;
    Color c = WHITE;
    int arrow = 0;              // -1 left, 1 right, 2 away, -2 closer
    auto tell = [&](const std::string &t, Color col, int a = 0) { say = t; c = col; arrow = a; };
    const int to = WayArrow(-x);
    if (s.shipFuel <= 0.0f) tell("OUT OF PROPELLANT", UI_BAD);
    else if (s.help)
    {
        const bool tower = !s.shipRemote && off < HELP_REACH;
        switch (s.helpStep)
        {
            case HELP_ORBIT: tell(pad::Say("HOLD {<RT>|UP} TO COME DOWN"), UI_WARN); break;
            case HELP_SLOW: tell(pad::Say("MUCH TOO FAST: HOLD {<RT>|UP}"), UI_WARN); break;
            case HELP_BACK: tell(std::string(pad::Say("HOLD {<RT>|UP}: BACK TO THE TOWER, ")) + Far(s.helpImpact), UI_WARN, WayArrow(-s.helpImpact)); break;
            case HELP_UP: tell(vy > 1.0f ? "STILL CLIMBING: WAIT" : "LET IT FALL", UI_INFO); break;
            case HELP_FALL:
                if (s.helpLight && s.helpStop - goal < 26.0f) tell(pad::Say("FLIP NOW: {<B>|H}"), fmodf((float)GetTime(), 0.36f) < 0.24f ? UI_BAD : WHITE);
                else if (s.helpLight && s.helpStop - goal < 90.0f) tell("GET READY TO FLIP", UI_WARN);
                else if (off < 4.0f) tell("OVER THE TOWER: LET IT FALL", UI_GOOD);
                else tell(std::string("STEER ") + side + ", " + Far(x), off < 900.0f ? WHITE : UI_WARN, to);
                break;
            case HELP_DOWN: case HELP_ARMS:
                if (s.boosterCatching && !s.shipRemote && fabsf(s.shipX) < 6.0f && y > CATCH_ZONE_BOTTOM && BrakeShare(s) < 0.56f) tell("BIG RUZ IS IN THE ARMS: WAIT ABOVE", UI_WARN);
                else if (s.helpLight)
                {
                    const float need = BrakeShare(s);
                    const bool arms = y > CATCH_ZONE_BOTTOM && !s.shipRemote;
                    if (need > 0.80f) tell(pad::Say("FULL THRUST: {<RT>|UP}"), fmodf((float)GetTime(), 0.36f) < 0.24f ? UI_BAD : WHITE);
                    else if (need > 0.56f && s.shipThrottleActual < need - 0.10f) tell(pad::Say("BURN: HOLD {<RT>|UP}"), UI_WARN);
                    else if (off > 0.8f * FREE_CATCH && arms && off < 1.5f * HELP_REACH) tell(std::string("LEAN ") + side + ", " + Far(x), UI_WARN, to);
                    else if (vy > -1.0f && y > goal + 6.0f) tell(pad::Say("LET IT SINK: EASE OFF {<RT>|UP}"), UI_INFO);
                    else tell(arms && off < FREE_CATCH ? "OVER THE ARMS: LET IT SINK" : "GENTLY DOWN", UI_GOOD);
                }
                else if (tower && off < FREE_CATCH && y > CATCH_ZONE_BOTTOM) tell("OVER THE ARMS: HANDS OFF", UI_GOOD);
                else if (y < CATCH_ZONE_BOTTOM || s.shipRemote || off > 1.5f * HELP_REACH) tell("SETTING DOWN HERE", UI_INFO);
                else tell(std::string("STEER ") + side + ", " + Far(x), s.shipFuel < 14.0f ? UI_BAD : UI_WARN, to);
                break;
            default: break;
        }
    }
    else
    {
        const bool air = Thick(s), flat = fabsf(s.shipPitch) > 0.9f;
        const float stop = s.helpStop - goal, share = BrakeShare(s);
        const int up = s.shipPitch > 0.0f ? -1 : 1;
        const bool blink = fmodf((float)GetTime(), 0.36f) < 0.24f;
        if (vy > -1.0f && y > goal + 8.0f) tell("CUT THE ENGINES: LET IT FALL", UI_INFO);
        else if (flat && stop < 12.0f) { tell(std::string("FLIP NOW: TILT ") + WayName((float)up), blink ? UI_BAD : WHITE, WayArrow((float)up)); }
        else if (flat && stop < 60.0f) tell("GET READY TO FLIP", UI_WARN);
        else if (air && !flat && stop > 70.0f && y > goal + 70.0f && vy < -1.0f) tell(std::string("BELLY FIRST: TILT ") + WayName(s.shipPitch > -0.2f ? 1.0f : -1.0f), UI_INFO, WayArrow(s.shipPitch > -0.2f ? 1.0f : -1.0f));
        else if (flat) { if (off < 6.0f) tell("OVER THE TOWER: LET IT FALL", UI_GOOD); else tell(std::string("LEAN ") + side + " A LITTLE, " + Far(x), WHITE, to); }
        else if (share > 0.95f) tell("FULL THRUST", blink ? UI_BAD : WHITE);
        else if (share > 0.58f && s.shipThrottleActual < share - 0.08f) tell("BURN NOW", UI_WARN);
        else if (vy > -2.0f && y > goal + 7.0f && off < FREE_CATCH) tell("LET IT DOWN", UI_INFO);
        else if (off > 0.8f * FREE_CATCH && y > CATCH_ZONE_BOTTOM && !s.shipRemote) tell(std::string("TILT ") + side + ", " + Far(x), UI_WARN, to);
        else if (y > CATCH_ZONE_BOTTOM && !s.shipRemote) tell("OVER THE ARMS: SLOWLY DOWN", UI_GOOD);
        else tell("SLOWLY DOWN", UI_INFO);
    }
    if (say.empty()) return;
    const int size = 24, w = UiMeasure(say.c_str(), size), half = w / 2 + (arrow ? 54 : 22);
    cx = std::max(cx, half + 12);
    DrawRectangleGradientH(cx - half - 30, cy - 20, 30, 40, Fade(PANEL, 0.0f), Fade(PANEL, 0.72f));
    DrawRectangle(cx - half, cy - 20, 2 * half, 40, Fade(PANEL, 0.72f));
    DrawRectangleGradientH(cx + half, cy - 20, 30, 40, Fade(PANEL, 0.72f), Fade(PANEL, 0.0f));
    UiTextCentered(say.c_str(), cx, cy - 13, size, c);
    if (abs(arrow) == 2)        // into the picture, or out of it
    {
        const float up = arrow > 0 ? -1.0f : 1.0f, ax = cx + w / 2 + 32.0f, ay = cy + up * 4.0f * sinf((float)GetTime() * 7.0f);
        for (int k = 0; k < 2; ++k)
        {
            const float by = ay + up * (9.0f * k - 5.0f);
            SoftLine({ax - 9.0f, by - up * 5.0f}, {ax, by + up * 4.0f}, 3.0f, Fade(c, k ? 1.0f : 0.55f)); SoftLine({ax + 9.0f, by - up * 5.0f}, {ax, by + up * 4.0f}, 3.0f, Fade(c, k ? 1.0f : 0.55f));
        }
    }
    else if (arrow)
    {
        const float push = 5.0f * (0.5f + 0.5f * sinf((float)GetTime() * 7.0f)), ax = cx + arrow * (w / 2 + 24.0f + push), ay = (float)cy;
        for (int k = 0; k < 2; ++k)
        {
            const float bx = ax + arrow * 11.0f * k;
            SoftLine({bx - arrow * 5.0f, ay - 9.0f}, {bx + arrow * 4.0f, ay}, 3.0f, Fade(c, k ? 1.0f : 0.55f));
            SoftLine({bx - arrow * 5.0f, ay + 9.0f}, {bx + arrow * 4.0f, ay}, 3.0f, Fade(c, k ? 1.0f : 0.55f));
        }
    }
}

int TopViewWidth() { return TOP_W; }
int ViewHeight() { return SIDE_H; }
void TopView(const Simulation &s, bool booster, int right, int top)
{
    if (right - TOP_W < 6 || (!booster && s.shipRemote)) return;
    const int x0 = right - TOP_W;
    const Sideways &o = booster ? s.boosterOut : s.shipOut;
    const float side = booster ? 1.0f : ShipSide(s), px = side * (booster ? s.boosterX : s.shipX), pz = side * o.z, vx = side * (booster ? s.boosterVX : s.orbit == ORB_FREE ? (float)s.orbVt : s.shipVX), vz = side * o.vz;
    DrawRectangle(x0, top, TOP_W, SIDE_H, Fade(PANEL, 0.82f));
    static float reach = 40.0f, last = 0.0f;
    static std::vector<Vector2> way;            // where it came from
    const float want = ClampF(1.35f * std::max(fabsf(px), fabsf(pz)), 11.0f, 4000.0f), dt = s.missionTime - last;
    if (dt < 0.0f || dt > 1.0f) { reach = want; way.clear(); } else reach = LerpF(reach, want, SmoothAlpha(2.5f, dt));
    if (dt != 0.0f && (way.empty() || hypotf(px - way.back().x, pz - way.back().y) > 0.02f * reach)) { way.push_back({px, pz}); if (way.size() > 60) way.erase(way.begin()); }
    last = s.missionTime;
    // As the camera sees it: right is right, up is away.
    const float a = SteerQuarter() * MY_PI * 0.5f, ca = cosf(a), sa = sinf(a), k = (0.5f * TOP_W - 10.0f) / reach, mx = x0 + 0.5f * TOP_W, my = top + 20.0f + 0.5f * (SIDE_H - 20.0f);
    auto at = [&](float x, float z) { return Vector2{mx + k * (x * ca - z * sa), my + k * (x * sa + z * ca)}; };
    BeginScissorMode(x0, top + 20, TOP_W, SIDE_H - 20);
    for (float r = reach > 400.0f ? 500.0f : reach > 80.0f ? 100.0f : reach > 16.0f ? 20.0f : 5.0f, q = r; q < 1.5f * reach; q += r) SoftRing({mx, my}, k * q, 1.0f, Fade(WHITE, 0.10f));
    SoftLine({mx, top + 20.0f}, {mx, (float)top + SIDE_H}, 1.0f, Fade(WHITE, 0.14f)); SoftLine({(float)x0, my}, {(float)x0 + TOP_W, my}, 1.0f, Fade(WHITE, 0.14f));
    // The tower with its two arms, and the spot between them.
    const float thick = std::max(0.5f * k, 2.0f);
    SoftLine(at(-1.2f, -7.0f), at(1.2f, -7.0f), std::max(2.4f * k, 5.0f), Fade(WHITE, 0.60f));
    for (int i = -1; i <= 1; i += 2) SoftLine(at(i * 1.4f, -6.0f), at(i * 1.4f, 2.6f), thick, LINE);
    SoftRing({mx, my}, std::max(SIDE_TOL * k, 4.0f), 1.5f, Fade(LINE, 0.9f));
    for (size_t i = 1; i < way.size(); ++i) SoftLine(at(way[i - 1].x, way[i - 1].y), at(way[i].x, way[i].y), 1.5f, Fade(WHITE, 0.45f * i / way.size()));
    const float v = hypotf(vx, vz), off = hypotf(px, pz);
    const Vector2 me = at(px, pz);
    if (v > 0.15f)              // where it slides to within the next two seconds
    {
        const Vector2 to = at(px + 2.0f * vx, pz + 2.0f * vz);
        SoftLine(me, to, 2.0f, Fade(UI_WARN, 0.9f)); SoftDisc(to, 2.5f, UI_WARN);
    }
    const Color c = off < SIDE_TOL ? UI_GOOD : off < 14.0f ? UI_WARN : WHITE;
    SoftDisc(me, std::max(1.0f * k, 4.5f) + 1.5f, Fade(BLACK, 0.5f)); SoftDisc(me, std::max(1.0f * k, 4.5f), c);
    EndScissorMode();
    UiText("FROM ABOVE", x0 + 8, top + 5, 13, Fade(WHITE, 0.75f));
    UiTextRight(Far(off), right - 7, top + 5, 13, c);
}

void SideView(const Simulation &s, int right, int top)
{
    if (!Landing(s) || right - SIDE_W < 6) return;
    const int x0 = right - SIDE_W;
    DrawRectangle(x0, top, SIDE_W, SIDE_H, Fade(PANEL, 0.82f));
    const float ground = GroundAt(0.0f, s.planet), off = s.helpImpact < 1e8f ? s.helpImpact : s.shipX;
    // The picture zooms in as it comes closer. Height and width have their own scale.
    static float wide = 40.0f, high = 100.0f, last = 0.0f;
    const float wantW = ClampF(1.25f * std::max(fabsf(s.shipX), std::min(fabsf(off), 3.0f * fabsf(s.shipX) + 60.0f)), 14.0f, 6000.0f), wantH = std::max(1.18f * (s.shipY + SHIP_HEIGHT), 46.0f), dt = ClampF(s.missionTime - last, 0.0f, 0.1f);
    const bool jump = s.missionTime < last || s.missionTime > last + 1.0f;
    last = s.missionTime;
    wide = jump ? wantW : LerpF(wide, wantW, SmoothAlpha(3.0f, dt)); high = jump ? wantH : LerpF(high, wantH, SmoothAlpha(3.0f, dt));
    const float mid = x0 + SIDE_W * 0.5f, floor = top + SIDE_H - 16.0f, sx = (SIDE_W * 0.5f - 8.0f) / wide, sy = (SIDE_H - 44.0f) / high;
    auto at = [&](float x, float y) { return Vector2{mid + ClampF(x * sx, -SIDE_W * 0.5f + 5.0f, SIDE_W * 0.5f - 5.0f), std::max(floor - (y - ground) * sy, top + 22.0f)}; };
    BeginScissorMode(x0, top, SIDE_W, SIDE_H);
    DrawRectangle(x0, (int)floor, SIDE_W, 2, Fade(WHITE, 0.35f));
    // The tower and its arms.
    const Vector2 foot = at(0.0f, ground), grab = at(0.0f, CATCH_HEIGHT), peak = at(0.0f, 26.0f);
    const float arm = std::max(FREE_CATCH * sx, 4.0f);
    if (!s.shipRemote)
    {
        for (float y = grab.y - 6.0f; y > top + 22.0f; y -= 7.0f) DrawRectangle((int)mid, (int)y, 1, 3, Fade(LINE, 0.55f));
        SoftLine({foot.x + arm + 4.0f, foot.y}, {foot.x + arm + 4.0f, peak.y - 2.0f}, 3.0f, Fade(WHITE, 0.55f));
        SoftLine({grab.x - arm, grab.y}, {grab.x + arm + 4.0f, grab.y}, 3.0f, LINE);
    }
    const Color c = Verdict(s);
    if (Down(s)) for (const Vector2 &p : Way(s)) { const Vector2 q = at(p.x, p.y); DrawRectangle((int)q.x - 1, (int)q.y - 1, 2, 2, Fade(c, 0.9f)); }
    // If it flipped and burned from now on, it would stop here.
    if (s.helpStop < 1e8f && s.shipThrottleActual < 0.05f && Down(s))
    {
        const float room = s.helpStop - HelpGoal(s), y = at(0.0f, std::max(s.helpStop, ground)).y;
        const Color k = room < 12.0f ? UI_BAD : room < 60.0f ? UI_WARN : UI_GOOD;
        for (int i = 0; i < SIDE_W; i += 8) DrawRectangle(x0 + i, (int)y, 5, 2, Fade(k, 0.8f));
        UiTextRight(room < 12.0f ? "FLIP" : "STOPS HERE", right - 5, (int)y - 15, 12, k);
    }
    ShipIcon(at(s.shipX, s.shipY), s.shipPitch, 0.55f, WHITE);
    EndScissorMode();
    UiText(s.shipRemote ? "OUT OF REACH" : fabsf(s.shipX) < 0.5f ? "OVER THE ARMS" : TextFormat("%s %s", Far(s.shipX), WayName(s.shipX)), x0 + 8, top + 5, 13, fabsf(s.shipX) < FREE_CATCH ? UI_GOOD : WHITE);
    UiTextRight(TextFormat("%s UP", Far(s.shipY - CATCH_HEIGHT)), right - 7, top + 5, 13, Fade(WHITE, 0.75f));
}
} // namespace guide
