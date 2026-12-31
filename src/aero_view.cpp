// Aerodynamics in flight, for the eye (see aero_view.h).

#include "aero_view.h"
#include "airflow.h"
#include "approach.h"
#include "mars.h"
#include "moon.h"
#include "nozzle.h"
#include "orbit.h"
#include "ui.h"
#include "util.h"
#include "raymath.h"
#include "rlgl.h"

namespace
{
const Color INK = {8, 12, 18, 255}, DIM = {160, 174, 190, 255}, FAINT = {96, 110, 126, 255};

// The hull that is looked at, and what the air does to it.
struct Seen
{
    aero::Hull hull = aero::STACK;
    aero::Load load;
    Vector2 nose = {0, 1}, side = {1, 0};       // side: the one with the heat shield
    Vector3 base = {0, 0, 0};                   // the middle of the engine end, in the world
    float y = 0, vx = 0, vy = 0, push = 0;      // push: of the engines (N)
    bool there = false;
};
Seen Look(const Simulation &s, bool ship)
{
    Seen o;
    if (!s.launched || AirOf(s) <= 0.0f) return o;
    float rot, cx, cy, half;
    if (s.separated && ship)
    {
        if (s.shipCrashed || s.shipCaught || s.shipSplashed) return o;
        o.hull = aero::SHIP; rot = s.shipPitch; cx = s.shipX; half = 0.5f * SHIP_HEIGHT; cy = s.shipY + half; o.y = s.shipY;
        const bool far = s.orbit != ORB_NONE;
        o.vx = far ? (float)s.orbVt : s.shipVX; o.vy = far ? (float)s.orbVr : s.shipVelocity;
    }
    else
    {
        if (s.boosterCrashed || s.boosterCaught || s.boosterSplashed) return o;
        o.hull = s.separated ? aero::BOOSTER : aero::STACK; rot = s.boosterRotation; cx = s.boosterX; half = 0.5f * BOOSTER_HEIGHT; cy = (s.separated ? s.boosterY : s.stackY) + half; o.y = cy - half;
        o.vx = s.boosterVX; o.vy = s.separated ? s.boosterVelocity : s.stackVelocity;
    }
    o.load = aero::Now(s, o.hull);
    o.nose = {sinf(rot), cosf(rot)}; o.side = {cosf(rot), -sinf(rot)};
    o.base = {cx - half * o.nose.x, cy - half * o.nose.y, 0.0f};
    if (o.hull == aero::SHIP) o.push = s.shipThrottleActual * ShipMaxAccel(s, s.shipFuel) * o.load.mass;
    else if (o.hull == aero::BOOSTER) o.push = s.boosterThrottle * BoosterPower(s) * o.load.mass;
    else o.push = s.boosterThrottle * STACK_LIFT * s.vehicle.thrustB * aero::STACK_FULL;
    o.there = true;
    return o;
}
Vector2 Path(const Seen &o)         // through the air, length 1
{
    const float c = cosf(o.load.alpha), k = sinf(o.load.alpha);
    return {c * o.nose.x + k * o.side.x, c * o.nose.y + k * o.side.y};
}

const char *Story(const Simulation &s, const Seen &o)
{
    const aero::Load &l = o.load;
    const float a = fabsf(l.alpha) * RAD2DEG, weight = l.mass * s.gravity;
    if (l.q < 60.0f) return aero::Rho(s.planet, o.y) < 1e-3f ? "Almost no air up here: nothing slows it down." : "Too slow for the air to matter.";
    if (o.hull == aero::STACK)
    {
        if (l.mach > 0.85f && l.mach < 1.2f) return "Breaking the sound barrier: shock waves form, and drag peaks.";
        if (l.q > 45000.0f) return "Max-Q: speed and thick air at their worst together. The engines hold back.";
        return l.mach < 0.85f ? "Drag grows with the square of the speed." : "The air thins out faster than the speed grows: the load drops.";
    }
    if (o.hull == aero::BOOSTER)
    {
        if (l.drag * l.mass > 2.2f * weight) return "Engines first into the thick air: it brakes harder than most engines could.";
        if (a < 176.0f && l.mach < 1.3f) return "It leans into the wind, and the hull works like a wing: it glides to the tower.";
        return "The grid fins hold it tail first.";
    }
    if (l.mach > 5.0f) return "A shock wave stands ahead of the heat shield. The air behind it is what gets hot, not the tiles.";
    if (l.drag * l.mass > 1.35f * weight) return "Belly first: the biggest area it has. The air takes the speed out.";
    if (fabsf(l.drag * l.mass - weight) < 0.35f * weight && a > 45.0f) return "Drag carries its weight: it falls at a steady speed, like a skydiver. The four flaps keep it level.";
    return a > 45.0f ? "On its belly, held level by the four flaps." : "Slim side into the air: little drag.";
}

struct Axis { float lo, hi; };
void Frame(Rectangle r, const char *title)
{
    UiText(title, (int)r.x, (int)r.y - 20, 13, DIM);
    DrawRectangleRec(r, Fade(INK, 0.55f));
    for (int i = 1; i < 4; ++i) DrawRectangle((int)r.x, (int)(r.y + r.height * i / 4.0f), (int)r.width, 1, Fade(FAINT, 0.28f));
}
}

namespace aeroview
{
void Arrow(Vector2 a, Vector2 b, float width, Color c, const char *label, bool leftward)
{
    const Vector2 d = Vector2Subtract(b, a);
    const float n = Vector2Length(d);
    if (n < 6.0f) return;
    const Vector2 u = Vector2Scale(d, 1.0f / n), s = {-u.y, u.x};
    const float head = std::min(width * 3.6f, 0.6f * n);
    const Vector2 neck = Vector2Subtract(b, Vector2Scale(u, head));
    auto stroke = [&](float extra, Color col)
    {
        SoftLine(a, neck, width + extra, col);
        SoftTriangle(Vector2Add(b, Vector2Scale(u, extra * 0.8f)), Vector2Add(Vector2Subtract(neck, Vector2Scale(u, extra * 0.4f)), Vector2Scale(s, head * 0.52f + extra * 0.7f)), Vector2Subtract(Vector2Subtract(neck, Vector2Scale(u, extra * 0.4f)), Vector2Scale(s, head * 0.52f + extra * 0.7f)), col);
    };
    stroke(3.0f, Fade(INK, 0.55f));
    stroke(0.0f, c);
    if (!label) return;
    const int size = 15, w = UiMeasure(label, size);
    // Next to an upright arrow, so that it does not cover the hull.
    const float beside = Smooth01((fabsf(u.y) - 0.80f) / 0.15f) * (12.0f + 0.5f * w), x = b.x + u.x * (14.0f + 0.5f * w) - 0.5f * w + (leftward ? -beside : beside), y = b.y + u.y * LerpF(16.0f, -4.0f, beside > 0.0f ? 1.0f : 0.0f) - 8.0f;
    DrawRectangleRounded({x - 6.0f, y - 3.0f, w + 12.0f, 21.0f}, 0.4f, 4, Fade(INK, 0.62f));
    UiText(label, (int)x, (int)y, size, c);
}

void Marker(Vector2 p, bool pressure, const char *label)
{
    const Color c = pressure ? LIFT : Color{255, 214, 92, 255};
    SoftDisc(p, 9.0f, Fade(INK, 0.75f));
    SoftRing(p, 7.0f, 2.2f, c);
    if (pressure) SoftDisc(p, 3.0f, c);
    else { DrawCircleSector(p, 6.0f, 0.0f, 90.0f, 8, c); DrawCircleSector(p, 6.0f, 180.0f, 270.0f, 8, c); }
    if (label) { DrawRectangleRounded({p.x + 13.0f, p.y - 10.0f, UiMeasure(label, 13) + 10.0f, 19.0f}, 0.4f, 4, Fade(INK, 0.6f)); UiText(label, (int)p.x + 18, (int)p.y - 7, 13, c); }
}

const char *Force(float n) { n = fabsf(n); return n >= 9.95e5f ? TextFormat("%.1f MN", n * 1e-6f) : TextFormat("%.0f KN", n * 1e-3f); }

float Steady(aero::Hull h, int planet, float g, float mass, float y, float alpha, float fore, float aft)
{
    const aero::Air air = aero::At(planet, y);
    if (air.rho < 1e-7f) return 1e5f;
    float v = 0.5f * air.sound;
    for (int i = 0; i < 14; ++i) v += 0.6f * (sqrtf(2.0f * mass * g / (air.rho * aero::SECTION * std::max(aero::Shape(h, alpha, v / air.sound, fore, aft).cd, 0.02f))) - v);
    return v;
}

void AngleChart(Rectangle r, aero::Hull h, float mach, float fore, float aft, float alpha)
{
    Frame(r, "DRAG AND LIFT BY ANGLE");
    const int N = 72;
    float cd[N + 1], cl[N + 1], top = 2.0f, low = 0.0f;
    for (int i = 0; i <= N; ++i)
    {
        const aero::Load l = aero::Shape(h, MY_PI * i / N, mach, fore, aft);
        cd[i] = l.cd; cl[i] = l.cl; top = std::max(top, l.cd); low = std::min(low, l.cl);
    }
    top *= 1.08f; low *= 1.1f;
    auto at = [&](float i, float v) { return Vector2{r.x + r.width * i / N, r.y + r.height * (1.0f - (v - low) / (top - low))}; };
    DrawRectangle((int)r.x, (int)at(0, 0).y, (int)r.width, 1, Fade(DIM, 0.6f));
    for (int i = 0; i < N; ++i) { SoftLine(at(i, cl[i]), at(i + 1, cl[i + 1]), 2.0f, LIFT); SoftLine(at(i, cd[i]), at(i + 1, cd[i + 1]), 2.4f, DRAG); }
    const float now = N * fabsf(alpha) / MY_PI;
    const aero::Load l = aero::Shape(h, fabsf(alpha), mach, fore, aft);
    DrawRectangle((int)at(now, 0).x, (int)r.y, 1, (int)r.height, Fade(WHITE, 0.5f));
    SoftDisc(at(now, l.cl), 4.0f, LIFT); SoftDisc(at(now, l.cd), 4.5f, DRAG);
    UiText("0", (int)r.x, (int)(r.y + r.height) + 4, 12, FAINT);
    UiTextCentered("90 DEG", (int)(r.x + r.width * 0.5f), (int)(r.y + r.height) + 4, 12, FAINT);
    UiTextRight("180", (int)(r.x + r.width), (int)(r.y + r.height) + 4, 12, FAINT);
}

void MachChart(Rectangle r, aero::Hull h, float alpha, float fore, float aft, float mach)
{
    Frame(r, "DRAG BY MACH NUMBER");
    const int N = 80;
    const float lo = logf(0.1f), hi = logf(25.0f);
    float cd[N + 1], top = 0.0f;
    for (int i = 0; i <= N; ++i) { cd[i] = aero::Shape(h, alpha, expf(LerpF(lo, hi, (float)i / N)), fore, aft).cd; top = std::max(top, cd[i]); }
    top *= 1.12f;
    auto at = [&](float i, float v) { return Vector2{r.x + r.width * i / N, r.y + r.height * (1.0f - v / top)}; };
    const float one = at(N * (0.0f - lo) / (hi - lo), 0).x;
    DrawRectangle((int)one, (int)r.y, 1, (int)r.height, Fade(DIM, 0.45f));
    for (int i = 0; i < N; ++i) SoftLine(at(i, cd[i]), at(i + 1, cd[i + 1]), 2.4f, DRAG);
    const float now = N * (logf(ClampF(mach, 0.1f, 25.0f)) - lo) / (hi - lo);
    DrawRectangle((int)at(now, 0).x, (int)r.y, 1, (int)r.height, Fade(WHITE, 0.5f));
    SoftDisc(at(now, aero::Shape(h, alpha, mach, fore, aft).cd), 4.5f, DRAG);
    UiText("0.1", (int)r.x, (int)(r.y + r.height) + 4, 12, FAINT);
    UiTextCentered("MACH 1", (int)one, (int)(r.y + r.height) + 4, 12, FAINT);
    UiTextRight("25", (int)(r.x + r.width), (int)(r.y + r.height) + 4, 12, FAINT);
}

void Smoke(const Simulation &s, bool ship, float originY, Vector3 eye, float time)
{
    const Seen o = Look(s, ship);
    const float strength = Smooth01((o.load.q - 40.0f) / 1800.0f);
    if (!o.there || strength < 0.02f) return;
    const Vector2 way = Path(o);
    airflow::Body b;
    b.hull = o.hull; b.nose = o.nose; b.wind = {-way.x, -way.y}; b.mach = o.load.mach;
    b.base = {o.base.x, o.base.y - originY, 0.0f};
    static airflow::Threads t;
    airflow::Trace(t, b, 15, 3, 3.6f, 5.0f, 16.0f, time);
    const ShipPlace place = (o.hull == aero::SHIP && s.separated ? PlaceOf(s) : BoosterPlace(s)).Lower(originY);       // it is worked out in the plane of the flight
    eye = place.Into(eye);
    const float dist = Vector3Distance(eye, b.base);
    rlPushMatrix();
    rlTranslatef(place.x, place.py, place.z); rlRotatef(-place.heading * RAD2DEG, 0.0f, 1.0f, 0.0f); rlRotatef(place.lean * RAD2DEG, place.kx, place.ky, 0.0f); rlTranslatef(-place.from, -place.py, 0.0f);
    BeginBlendMode(BLEND_ALPHA);
    airflow::DrawThreads(t, eye, std::max(0.045f, 0.0016f * dist), time, 0.75f * strength);
    airflow::DrawShock(b, eye, 2.2f * strength, 5.5f);
    EndBlendMode();
    rlPopMatrix();
}

void Arrows(const Simulation &s, bool ship, float originY, const Camera3D &camera)
{
    const Seen o = Look(s, ship);
    if (!o.there) return;
    const float per = airflow::PerMetre(o.hull);
    const ShipPlace place = (o.hull == aero::SHIP && s.separated ? PlaceOf(s) : BoosterPlace(s)).Lower(originY);
    const Vector3 ahead = place.Back(Vector3Normalize(Vector3Subtract(camera.target, camera.position)));
    auto GetWorldToScreen = [&](Vector3 p, const Camera3D &c) { return ::GetWorldToScreen(place.At(p), c); };
    auto world = [&](float up) { return Vector3{o.base.x + o.nose.x * up * per, o.base.y + o.nose.y * up * per - originY, 0.0f}; };
    const Vector3 cg = world(aero::BodyOf(o.hull).cg), cp = world(ClampF(o.load.cop, 0.0f, aero::BodyOf(o.hull).length)), tail = world(0.0f);
    const Vector3 to = Vector3Subtract(cg, place.Into(camera.position));
    const float deep = Vector3DotProduct(to, ahead);
    if (deep < 3.0f) return;            // the camera sits on it
    const float weight = o.load.mass * s.gravity, unit = 0.24f * deep * tanf(camera.fovy * 0.5f * DEG2RAD);
    // The root of the force, so that small and big ones fit into one picture.
    auto length = [&](float f) { return unit * ClampF(sqrtf(f / weight), 0.0f, 2.6f); };
    auto draw = [&](Vector3 at, Vector2 dir, float f, Color c, const char *what, bool leftward = false)
    {
        if (f < 0.012f * weight) return;
        const float l = length(f);
        Arrow(GetWorldToScreen(at, camera), GetWorldToScreen({at.x + dir.x * l, at.y + dir.y * l, 0.0f}, camera), 4.5f, c, TextFormat("%s %s", what, Force(f)), leftward);
    };
    const Vector2 way = Path(o);
    const float drag = o.load.drag * o.load.mass, lift = o.load.lift * o.load.mass;
    draw(cg, {0, -1}, weight, WEIGHT, "WEIGHT");
    if (o.push > 0.0f) draw({tail.x - 1.9f * o.side.x, tail.y - 1.9f * o.side.y, 0.0f}, o.nose, o.push, PUSH, "THRUST", true);      // next to the hull
    draw(cp, {-way.x, -way.y}, drag, DRAG, "DRAG");
    draw(cp, {-way.y * (lift < 0 ? -1.0f : 1.0f), way.x * (lift < 0 ? -1.0f : 1.0f)}, fabsf(lift), LIFT, "LIFT");
    // Where it is going.
    if (o.load.q > 40.0f || o.vx * o.vx + o.vy * o.vy > 25.0f)
    {
        const float v = std::max(sqrtf(o.vx * o.vx + o.vy * o.vy), 0.1f);
        const Vector2 a = GetWorldToScreen(cg, camera), b = GetWorldToScreen({cg.x + o.vx / v * unit * 1.5f, cg.y + o.vy / v * unit * 1.5f, 0.0f}, camera);
        for (int i = 2; i < 12; ++i) SoftDisc(Vector2Lerp(a, b, i / 11.0f), 2.0f, Fade(PATH, 0.85f));
        SoftRing(b, 7.0f, 2.0f, PATH);
    }
    Marker(GetWorldToScreen(cg, camera), false, nullptr);
    if (o.load.q > 200.0f) Marker(GetWorldToScreen(cp, camera), true, nullptr);
}

void Panel(const Simulation &s, bool ship, int sw)
{
    const Seen o = Look(s, ship);
    const int W = 330, x = sw - W - 16, y = 48, H = o.there ? 524 : 92;
    DrawRectangle(x, y, W, H, Fade({12, 18, 26, 255}, 0.80f));
    UiText("AERODYNAMICS", x + 12, y + 10, 16, WHITE);
    if (!o.there)
    {
        UiParagraph(AirOf(s) <= 0.0f ? "There is no air on this world." : (!s.launched ? "Launch, and see what the air does." : "Nothing is flying here any more."), x + 12, y + 38, W - 24, 14, DIM);
        return;
    }
    const aero::Load &l = o.load;
    const aero::Air air = aero::At(s.planet, o.y);
    UiTextRight(o.hull == aero::STACK ? "WHOLE STACK" : (o.hull == aero::SHIP ? "RUZSHIP" : "BIG RUZ"), x + W - 12, y + 13, 13, UI_INFO);
    const float speed = 10.0f * sqrtf(o.vx * o.vx + o.vy * o.vy), weight = l.mass * s.gravity, a = l.alpha * RAD2DEG;
    const bool felt = l.q > 20.0f;
    BoldText(felt ? TextFormat("%.2f", l.mach) : "--", x + 12, y + 56, 21, WHITE);
    UiText("MACH", x + 12, y + 74, 12, DIM);
    BoldText(TextFormat("%.1f", l.q / 1000.0f), x + W * 0.5f - 18, y + 56, 21, l.q > 45000.0f ? UI_WARN : WHITE);
    UiText("PRESSURE (KPA)", x + W / 2 - 18, y + 74, 12, DIM);
    int ry = y + 100;
    auto row = [&](const char *k, const char *v, Color c) { UiText(k, x + 12, ry, 13, DIM); UiTextRight(v, x + W - 12, ry, 13, c); ry += 18; };
    row("DRAG", TextFormat("%s   CD %.2f", Force(l.drag * l.mass), l.cd), DRAG);
    row("LIFT", TextFormat("%s   CL %.2f", Force(l.lift * l.mass), fabsf(l.cl)), LIFT);
    row("WEIGHT", Force(weight), WEIGHT);
    row("ANGLE TO THE AIR", felt ? TextFormat("%.0f DEG", fabsf(a)) : "--", WHITE);
    row("LOAD FROM THE AIR", TextFormat("%.1f G", sqrtf(l.ax * l.ax + l.ay * l.ay) / 9.81f), WHITE);
    row("AIR DENSITY", air.rho > 1e-3f ? TextFormat("%.3f KG/M3", air.rho) : TextFormat("%.1e KG/M3", air.rho), WHITE);
    row("AIR TEMPERATURE", TextFormat("%.0f C", air.temp - 273.15f), WHITE);
    const float hot = aero::WallTemp(s.planet, o.y, aero::HeatFlux(s.planet, o.y, speed / 10.0f)) - 273.15f;
    row("HOTTEST SKIN", TextFormat("%.0f C", hot), hot > 700.0f ? UI_BAD : (hot > 250.0f ? UI_WARN : WHITE));
    const float steady = Steady(o.hull, s.planet, s.gravity, l.mass, o.y, l.alpha, 0.8f, 0.8f);
    row("STEADY FALL LIKE THIS", steady < 9e3f ? TextFormat("%.0f KM/H", steady * 3.6f) : "--", o.vy < 0.0f && speed < 1.15f * steady && speed > 0.8f * steady ? UI_GOOD : WHITE);
    AngleChart({x + 12.0f, (float)ry + 28.0f, W - 24.0f, 96.0f}, o.hull, l.mach, 0.8f, 0.8f, l.alpha);
    UiParagraph(Story(s, o), x + 12, ry + 152, W - 24, 14, {214, 222, 232, 255});
}

// Thrust per engine, the shape of the jet at this height, and why it looks that way.
void JetPanel(const Simulation &s, bool ship, int x, int y)
{
    if (!s.launched || (ship ? s.shipCrashed || HighThrusters(s) : s.boosterCrashed)) return;
    ship = ship && s.separated;
    const float height = ship ? s.shipY : (s.separated ? s.boosterY : s.stackY), throttle = ship ? s.shipThrottleActual : s.boosterThrottle;
    const bool on = throttle > 0.03f, none = s.luna || AirOf(s) <= 0.0f, big = ship && ActiveShipEngines(s) > 3;
    const float air = none ? 0.0f : aero::At(s.planet, std::max(height, 0.0f)).press;
    const nozzle::Engine &e = nozzle::Raptor(big);
    const nozzle::Jet j = nozzle::Behind(e, on ? throttle : 1.0f, air);
    const int W = 292, H = 372;
    DrawRectangle(x, y, W, H, Fade({12, 18, 26, 255}, 0.80f));
    UiText("ENGINE JET", x + 12, y + 10, 16, WHITE);
    UiTextRight(on ? e.name : TextFormat("%s, OFF", e.name), x + W - 12, y + 13, 13, on ? UI_INFO : FAINT);

    // The bell from the side with the edge of the gas, all to scale.
    const Rectangle box = {x + 12.0f, y + 36.0f, W - 24.0f, 108.0f};
    DrawRectangleRec(box, Fade(INK, 0.75f));
    const float cy = box.y + 0.5f * box.height, r = 15.0f, left = box.x + 44.0f, right = box.x + box.width;
    BeginScissorMode((int)box.x, (int)box.y, (int)box.width, (int)box.height);
    const float lip = tanf(ClampF(j.turn, -0.5f, 1.35f)), g = std::min(j.grow, 200.0f) - 1.0f;
    auto edge = [&](float px) { const float z = (px - left) / r; return r * (1.0f + g * (1.0f - expf(-z * fabsf(lip) / std::max(fabsf(g), 1e-3f)))); };
    const float burn = none || s.planet == 1 ? 0.0f : powf(std::min(aero::At(s.planet, std::max(height, 0.0f)).rho / aero::RHO0, 1.0f), 0.45f), power = on ? 1.0f : 0.30f;
    const Color hot = LerpColor({150, 160, 255, 255}, {255, 190, 130, 255}, burn);
    for (float px = left; px < right; px += 1.0f)
    {
        const float h = edge(px), dim = powf(r / h, 0.8f) * (1.0f - 0.55f * (px - left) / (right - left));
        DrawRectangleGradientV((int)px, (int)(cy - h), 1, (int)h, Fade(hot, 0.03f), Fade(hot, 0.85f * dim * power));
        DrawRectangleGradientV((int)px, (int)cy, 1, (int)h, Fade(hot, 0.85f * dim * power), Fade(hot, 0.03f));
    }
    const float cell = j.cell * r * 0.55f;
    if (j.shocks > 0.05f)
        for (float from = left; from < right && cell > 4.0f; from += cell)
            for (int k = -1; k <= 1; k += 2)
            {
                const float mid = from + 0.5f * cell, to = from + cell;
                const Color c = Fade(WHITE, 0.55f * j.shocks * power * (1.0f - 0.7f * (from - left) / (right - left)));
                SoftLine({from, cy + k * edge(from)}, {mid, cy}, 1.4f, c); SoftLine({mid, cy}, {to, cy + k * edge(std::min(to, right))}, 1.4f, c);
            }
    for (float px = left; px < right - 3.0f; px += 3.0f)
        for (int k = -1; k <= 1; k += 2) SoftLine({px, cy + k * edge(px)}, {px + 3.0f, cy + k * edge(px + 3.0f)}, 1.6f, Fade(hot, 0.95f * power));
    // Bell: narrow at the throat, almost straight at the end.
    auto wall = [&](float u) { return r * (0.20f + 0.80f * powf(u, 0.55f)); };
    for (int i = 0; i < 12; ++i)
        for (int k = -1; k <= 1; k += 2)
            SoftLine({left - 34.0f + 34.0f * i / 12.0f, cy + k * wall(i / 12.0f)}, {left - 34.0f + 34.0f * (i + 1) / 12.0f, cy + k * wall((i + 1) / 12.0f)}, 3.0f, WEIGHT);
    EndScissorMode();

    int ry = y + 154;
    auto row = [&](const char *k, const char *v, Color c) { UiText(k, x + 12, ry, 13, DIM); UiTextRight(v, x + W - 12, ry, 13, c); ry += 18; };
    auto bar = [](float pa) { return pa < 1.0f ? "0 BAR" : (pa < 200.0f ? TextFormat("%.1e BAR", pa / 1e5f) : TextFormat("%.3f BAR", pa / 1e5f)); };
    const float deg = j.turn * RAD2DEG;
    row("GAS AT THE EXIT", TextFormat("MACH %.1f   %.2f BAR", j.exitMach, j.exitPress / 1e5f), PUSH);
    row("AIR OUTSIDE", bar(air), LIFT);
    row("EDGE OF THE JET", TextFormat("%+.0f DEG", deg), deg < 0.0f ? UI_WARN : WHITE);
    row("SHOCK DIAMONDS", j.cell * e.exit * 0.5f < 150.0f ? TextFormat("EVERY %.0f M", 0.55f * j.cell * e.exit * 0.5f) : "NONE", WHITE);
    row("THRUST OF ONE ENGINE", TextFormat("%.0f T", j.thrust / 9806.65f), WHITE);
    row("SPECIFIC IMPULSE", TextFormat("%.0f S", j.isp), WHITE);
    DrawRectangle(x + 12, ry + 3, W - 24, 1, Fade(DIM, 0.35f));
    const bool shock = j.ratio < 1.0f, space = air < 20.0f;
    UiText(shock ? "p2/p1 = 1 + 2k/(k+1) (M1^2 sin^2 b - 1)" : "turn = v(M jet) - v(M exit)", x + 12, ry + 10, 13, PUSH);
    UiText("F = m v + (p exit - p air) A", x + 12, ry + 28, 13, PUSH);
    UiParagraph(space ? "No air holds the gas together: it fans out into a huge pale cloud, and pushes hardest." :
                (fabsf(j.ratio - 1.0f) < 0.12f ? "Both pressures match: the jet leaves the bell dead straight. That is the height it was built for." :
                 (shock ? "The air pushes harder than the gas and pinches the jet. Where the shock waves cross, it glows: diamonds." :
                          "The gas pushes harder than the air now: the jet opens up, more and more the higher it gets.")),
                x + 12, ry + 50, W - 24, 14, {214, 222, 232, 255});
}
}