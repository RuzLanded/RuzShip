// The wind tunnel (see tunnel.h).

#include "tunnel.h"
#include "aero_view.h"
#include "airflow.h"
#include "free_flight.h"
#include "orbit.h"
#include "pad.h"
#include "ui.h"
#include "util.h"
#include "raymath.h"
#include "rlgl.h"

namespace
{
const Color INK = {8, 12, 18, 255}, DIM = {160, 174, 190, 255}, FAINT = {96, 110, 126, 255}, ACCENT = {130, 200, 255, 255}, HILITE = {255, 200, 96, 255};

enum Row { T_TRY, T_HULL, T_AIR, T_SPEED, T_HEIGHT, T_ANGLE, T_FORE, T_AFT, T_LOOK, T_FREE, T_BACK, ROWS };
const char *NAMES[ROWS] = {"TRY THIS", "MODEL", "AIR OF", "SPEED", "HEIGHT", "ANGLE", "FRONT FLAPS", "REAR FLAPS", "COLOURS", "LET GO", "BACK"};
const char *HULLS[3] = {"WHOLE STACK", "BIG RUZ", "RUZSHIP"};
const char *LOOKS[3] = {"PRESSURE", "HEAT", "BARE STEEL"};
enum { PRESSURE, HEAT, BARE };

struct Example { const char *name, *what; aero::Hull hull; float mach, height, angle, fore, aft; int look; };
const Example EXAMPLES[] = {
    {"BELLY FLOP", "The last minute of every landing: flat on the air like a skydiver, at the speed where drag carries the weight.", aero::SHIP, 0.28f, 60, 78, 0.8f, 0.8f, PRESSURE},
    {"SOUND BARRIER", "Around Mach 1 the air can no longer get out of the way in time. Shock waves form, and drag peaks.", aero::STACK, 1.06f, 330, 0, 0.3f, 0.3f, PRESSURE},
    {"MAX-Q", "The moment of the highest pressure on the way up. A few degrees off, and the side load gets dangerous.", aero::STACK, 1.6f, 520, 4, 0.3f, 0.3f, PRESSURE},
    {"RE-ENTRY", "More than twenty times the speed of sound. The shock wave stands off the heat shield and keeps most of the heat in the air.", aero::SHIP, 22.0f, 2700, 65, 0.8f, 0.8f, HEAT},
    {"BOOSTER COMING HOME", "Engines first at five times the speed of sound: a blunt end is a good brake.", aero::BOOSTER, 5.0f, 820, 176, 0.8f, 0.8f, PRESSURE},
    {"BOOSTER GLIDE", "Leaning a little, seventy metres of tube are a wing. That is how it glides sideways to the tower.", aero::BOOSTER, 0.85f, 160, 166, 0.8f, 0.8f, PRESSURE},
    {"NOSE DIVE", "The slim way through the air: a tenth of the drag of a belly flop. Good for going up, bad for coming home.", aero::SHIP, 2.5f, 420, 3, 0.4f, 0.4f, PRESSURE},
};
const int EXAMPLE_COUNT = sizeof(EXAMPLES) / sizeof(EXAMPLES[0]);

struct Lab
{
    bool open = false;
    int planet = 2, sel = T_TRY, example = 0, look = PRESSURE, held = -1;       // held: the slider the mouse has
    aero::Hull hull = aero::SHIP;
    float mach = 0.28f, height = 60.0f, fore = 0.8f, aft = 0.8f;
    float turn = 0.0f, omega = 0.0f;                    // attitude as in flight (rad); the nose points at 90 degrees minus the angle to the air
    bool loose = false, grabbed = false;
    float yaw = 0.42f, pitch = 0.20f, zoom = 1.0f, time = 0.0f, shown = 0.0f, size = 1.0f;
    RenderTexture2D pic = {};
    airflow::Threads smoke;
} lab;

float Angle() { return WrapAngle(0.5f * MY_PI - lab.turn); }
void SetAngle(float a) { lab.turn = WrapAngle(0.5f * MY_PI - a); lab.omega = 0.0f; }
float MassOf(aero::Hull h) { return h == aero::STACK ? 0.7f * aero::STACK_FULL : (h == aero::BOOSTER ? aero::BOOSTER_MASS : aero::ShipMass(15.0f)); }
float Speed() { return lab.mach * aero::At(lab.planet, lab.height).sound / 10.0f; }        // units/s
aero::Load Here(float turn) { return aero::On(lab.hull, lab.planet, MassOf(lab.hull), lab.height, Speed(), 0.0f, turn, lab.fore, lab.aft); }

float Fraction(int row)
{
    switch (row)
    {
        case T_SPEED: return logf(lab.mach / 0.1f) / logf(250.0f);
        case T_HEIGHT: return sqrtf(lab.height / EntryTop(lab.planet));
        case T_ANGLE: return 0.5f + 0.5f * Angle() / MY_PI;
        case T_FORE: return lab.fore;
        case T_AFT: return lab.aft;
        default: return -1.0f;
    }
}
void SetFraction(int row, float f)
{
    f = ClampF(f, 0.0f, 1.0f);
    switch (row)
    {
        case T_SPEED: lab.mach = 0.1f * powf(250.0f, f); break;
        case T_HEIGHT: lab.height = f * f * EntryTop(lab.planet); break;
        case T_ANGLE: SetAngle((2.0f * f - 1.0f) * MY_PI * 0.9999f); break;
        case T_FORE: lab.fore = f; break;
        case T_AFT: lab.aft = f; break;
        default: break;
    }
}
void Step(int row, int by)
{
    auto cycle = [&](int v, int n) { return (v + by + n) % n; };
    switch (row)
    {
        case T_TRY: tunnel::Try(cycle(lab.example, EXAMPLE_COUNT)); break;
        case T_HULL: lab.hull = (aero::Hull)cycle(lab.hull, 3); break;
        case T_AIR: lab.planet = 1 + cycle(lab.planet - 1, 3); lab.height = std::min(lab.height, EntryTop(lab.planet)); break;
        case T_LOOK: lab.look = cycle(lab.look, 3); break;
        case T_FREE: lab.loose = !lab.loose; lab.omega = 0.0f; break;
        default: break;
    }
}
const char *ValueOf(int row)
{
    switch (row)
    {
        case T_TRY: return EXAMPLES[lab.example].name;
        case T_HULL: return HULLS[lab.hull];
        case T_AIR: return PLANETS[lab.planet].name;
        case T_SPEED: return lab.mach < 10.0f ? TextFormat("MACH %.2f", lab.mach) : TextFormat("MACH %.1f", lab.mach);
        case T_HEIGHT: return TextFormat("%.1f KM", lab.height / 100.0f);
        case T_ANGLE: return TextFormat("%.0f DEG", Angle() * RAD2DEG);
        case T_FORE: return TextFormat("%.0f%%", 100.0f * lab.fore);
        case T_AFT: return TextFormat("%.0f%%", 100.0f * lab.aft);
        case T_LOOK: return LOOKS[lab.look];
        case T_FREE: return lab.loose ? "TURNS FREELY" : "HELD";
        default: return "";
    }
}
Rectangle Box(int row, int sh)
{
    const float h = std::min(46.0f, (sh - 250.0f) / ROWS);
    return {28.0f, 104.0f + row * h, 312.0f, h - 5.0f};
}

// ---- Colours
struct Stop { float at; float r, g, b; };
template <int N> Color Ramp(const Stop (&s)[N], float v)
{
    int i = 1;
    while (i < N - 1 && v > s[i].at) ++i;
    const float k = ClampF((v - s[i - 1].at) / (s[i].at - s[i - 1].at), 0.0f, 1.0f);
    return {(unsigned char)LerpF(s[i - 1].r, s[i].r, k), (unsigned char)LerpF(s[i - 1].g, s[i].g, k), (unsigned char)LerpF(s[i - 1].b, s[i].b, k), 255};
}
const Stop PUSHED[] = {{-1.5f, 34, 52, 168}, {-0.6f, 46, 128, 222}, {0.0f, 158, 184, 192}, {0.5f, 242, 206, 92}, {1.0f, 240, 122, 50}, {1.8f, 206, 30, 48}};
const Stop GLOWING[] = {{100, 92, 100, 112}, {450, 92, 66, 62}, {750, 158, 40, 26}, {1050, 250, 108, 28}, {1450, 255, 206, 104}, {2000, 255, 250, 236}};

// ---- The model
struct Mock
{
    airflow::Body body;
    Vector3 u, n, z = {0, 0, 1}, eye, sun;
    float flux = 0.0f;
    Color Skin(Vector3 at, Vector3 out) const
    {
        Color c = {150, 158, 168, 255};
        float lit = 1.0f;
        if (lab.look == PRESSURE) c = Ramp(PUSHED, airflow::Pressure(body, at, out));
        else if (lab.look == HEAT)
        {
            const float facing = -(out.x * body.wind.x + out.y * body.wind.y);
            const float t = aero::WallTemp(lab.planet, lab.height, flux * (facing > 0.0f ? 0.04f + 0.96f * powf(facing, 1.3f) : 0.04f)) - 273.15f;
            c = Ramp(GLOWING, t); lit = 1.0f - 0.8f * Smooth01((t - 500.0f) / 700.0f);
        }
        const Vector3 look = Vector3Normalize(Vector3Subtract(eye, at)), half = Vector3Normalize(Vector3Add(look, sun));
        const float day = 0.42f + 0.58f * std::max(Vector3DotProduct(out, sun), 0.0f), shine = 70.0f * powf(std::max(Vector3DotProduct(out, half), 0.0f), 24.0f);
        const float k = LerpF(1.0f, day, lit);
        return {(unsigned char)std::min(c.r * k + shine, 255.0f), (unsigned char)std::min(c.g * k + shine, 255.0f), (unsigned char)std::min(c.b * k + shine, 255.0f), 255};
    }
    Vector3 At(float s, float side, float deep) const { return {body.base.x + u.x * s + n.x * side + z.x * deep, body.base.y + u.y * s + n.y * side + z.y * deep, u.z * s + n.z * side + z.z * deep}; }
    void Put(Vector3 p, Color c) const { rlColor4ub(c.r, c.g, c.b, c.a); rlVertex3f(p.x, p.y, p.z); }

    void Hull() const
    {
        const float len = airflow::Length(body.hull);
        const int N = 64, M = 48;
        static Vector3 at[N + 1][M + 1];
        static Color col[N + 1][M + 1];
        for (int i = 0; i <= N; ++i)
        {
            // Closer together towards the tip.
            const float f = (float)i / N, s = body.hull == aero::BOOSTER ? len * f : len * (1.0f - powf(1.0f - f, 1.7f)), r = airflow::Radius(body.hull, s), slope = (airflow::Radius(body.hull, s + 0.02f) - airflow::Radius(body.hull, std::max(s - 0.02f, 0.0f))) / 0.04f;
            for (int j = 0; j <= M; ++j)
            {
                const float a = 2.0f * MY_PI * j / M, c = cosf(a), k = sinf(a);
                at[i][j] = At(s, r * c, r * k);
                const Vector3 out = Vector3Normalize({n.x * c - u.x * slope, n.y * c - u.y * slope, k});
                col[i][j] = Skin(at[i][j], out);
                // Seams: where the ship sits on the booster, and a ring here and there.
                if (body.hull == aero::STACK && fabsf(s - BOOSTER_HEIGHT) < 0.32f) col[i][j] = Color{(unsigned char)(col[i][j].r / 3), (unsigned char)(col[i][j].g / 3), (unsigned char)(col[i][j].b / 3), 255};
            }
        }
        rlDisableBackfaceCulling();
        rlBegin(RL_QUADS);
        for (int i = 0; i < N; ++i)
            for (int j = 0; j < M; ++j) { Put(at[i][j], col[i][j]); Put(at[i + 1][j], col[i + 1][j]); Put(at[i + 1][j + 1], col[i + 1][j + 1]); Put(at[i][j + 1], col[i][j + 1]); }
        rlEnd();
        // The ends: engines at one, and a lid on the booster.
        rlBegin(RL_TRIANGLES);
        for (int end = 0; end < (body.hull == aero::BOOSTER ? 2 : 1); ++end)
            for (int ring = 0; ring < 5; ++ring)
                for (int j = 0; j < M; ++j)
                {
                    const float s = end ? len : 0.0f, r0 = airflow::SKIN * ring / 5.0f, r1 = airflow::SKIN * (ring + 1) / 5.0f, a0 = 2.0f * MY_PI * j / M, a1 = 2.0f * MY_PI * (j + 1) / M;
                    const Vector3 out = end ? u : Vector3Scale(u, -1.0f), p[4] = {At(s, r0 * cosf(a0), r0 * sinf(a0)), At(s, r1 * cosf(a0), r1 * sinf(a0)), At(s, r1 * cosf(a1), r1 * sinf(a1)), At(s, r0 * cosf(a1), r0 * sinf(a1))};
                    const Color c = Skin(p[1], out);
                    for (int k : {0, 1, 2, 0, 2, 3}) Put(p[k], c);
                }
        rlEnd();
        if (body.hull != aero::BOOSTER) Flaps(body.hull == aero::STACK ? BOOSTER_HEIGHT : 0.0f);
        if (body.hull != aero::SHIP) Fins();
        // Bells
        const int bells = body.hull == aero::SHIP ? 6 : 13;
        for (int i = 0; i < bells; ++i)
        {
            const int inner = body.hull == aero::SHIP ? 3 : 3;
            const float a = 2.0f * MY_PI * (i < inner ? i / (float)inner : (i - inner) / (float)(bells - inner)), r = i < inner ? 0.30f : 0.74f;
            DrawCylinderEx(At(0.0f, r * cosf(a), r * sinf(a)), At(-0.42f, r * cosf(a), r * sinf(a)), 0.09f, 0.17f, 12, {58, 62, 70, 255});
        }
        rlDrawRenderBatchActive();
        rlEnableBackfaceCulling();
    }
    // A thin plate between four points, both sides.
    void Plate(Vector3 a, Vector3 b, Vector3 c, Vector3 d) const
    {
        Vector3 out = Vector3Normalize(Vector3CrossProduct(Vector3Subtract(b, a), Vector3Subtract(d, a)));
        for (int side = 0; side < 2; ++side, out = Vector3Scale(out, -1.0f))
        {
            const Vector3 lift = Vector3Scale(out, 0.045f);
            const int N = 5;
            auto at = [&](float f, float g) { return Vector3Add(Vector3Lerp(Vector3Lerp(a, b, f), Vector3Lerp(d, c, f), g), lift); };
            rlBegin(RL_QUADS);
            for (int i = 0; i < N; ++i)
                for (int j = 0; j < N; ++j)
                {
                    const Vector3 p[4] = {at((float)i / N, (float)j / N), at((i + 1.0f) / N, (float)j / N), at((i + 1.0f) / N, (j + 1.0f) / N), at((float)i / N, (j + 1.0f) / N)};
                    for (const Vector3 &q : p) Put(q, Flat(q, out));
                }
            rlEnd();
        }
    }
    // A plate feels the whole wind that hits it, not the flow round the hull.
    Color Flat(Vector3 at, Vector3 out) const
    {
        airflow::Body b = body;
        if (lab.look != PRESSURE) return Skin(at, out);
        const float facing = -(out.x * b.wind.x + out.y * b.wind.y), top = lab.mach > 1.0f ? 1.8f : 1.05f;
        Color c = Ramp(PUSHED, facing > 0.0f ? top * facing * (lab.mach > 1.0f ? facing : 1.0f) : (lab.mach > 1.5f ? -0.1f : -0.7f * -facing));
        const float day = 0.42f + 0.58f * std::max(Vector3DotProduct(out, sun), 0.0f);
        return {(unsigned char)(c.r * day), (unsigned char)(c.g * day), (unsigned char)(c.b * day), 255};
    }
    void Flaps(float up) const
    {
        for (int side = -1; side <= 1; side += 2)
            for (int rear = 0; rear < 2; ++rear)
            {
                const float ext = rear ? lab.aft : lab.fore, fold = (1.0f - ext) * 1.35f, reach = rear ? 1.55f : 1.05f;
                const float s0 = rear ? 0.15f : 8.1f, s1 = rear ? 3.1f : 10.2f, t0 = rear ? 0.25f : 8.3f, t1 = rear ? 1.9f : 9.45f;
                auto root = [&](float s) { return At(s + up, 0.0f, side * 0.96f * airflow::Radius(aero::SHIP, s)); };
                auto tip = [&](float s, float at) { const float r = 0.96f * airflow::Radius(aero::SHIP, at); return At(s + up, -reach * sinf(fold), side * (r + reach * cosf(fold))); };
                Plate(root(s0), root(s1), tip(t1, s1), tip(t0, s0));
            }
    }
    void Fins() const
    {
        const float s = 64.0f * airflow::PerMetre(aero::BOOSTER);
        for (float a : {0.5f * MY_PI, MY_PI, 1.5f * MY_PI})
        {
            const float c = cosf(a), k = sinf(a), r0 = airflow::SKIN, r1 = r0 + 1.45f;
            const Color bar = {112, 120, 130, 255};
            auto at = [&](float out, float wide, float high) { return At(s + high, c * out - k * wide, k * out + c * wide); };
            for (int i = 0; i <= 5; ++i)
            {
                const float w = LerpF(-0.55f, 0.55f, i / 5.0f), r = LerpF(r0 + 0.25f, r1, i / 5.0f);
                rlBegin(RL_QUADS);
                for (const Vector3 &p : {at(r0 + 0.25f, w, -0.12f), at(r1, w, -0.12f), at(r1, w, 0.12f), at(r0 + 0.25f, w, 0.12f)}) Put(p, bar);
                for (const Vector3 &p : {at(r, -0.55f, -0.12f), at(r, 0.55f, -0.12f), at(r, 0.55f, 0.12f), at(r, -0.55f, 0.12f)}) Put(p, bar);
                rlEnd();
            }
            DrawCylinderEx(at(r0 - 0.1f, 0, 0), at(r0 + 0.3f, 0, 0), 0.10f, 0.10f, 8, bar);
        }
    }
};

// Where it comes to rest when nobody holds it: the nearest angle from which the air turns it back.
float Settles()
{
    const float now = Angle();
    float best = 99.0f, far = 99.0f;
    const int N = 360;
    float last = Here(0.5f * MY_PI + MY_PI).spin;
    for (int i = 1; i <= N; ++i)
    {
        const float a = -MY_PI + 2.0f * MY_PI * i / N, spin = Here(0.5f * MY_PI - a).spin;      // spin > 0 makes the angle smaller
        if (last < 0.0f && spin >= 0.0f)
        {
            const float d = fabsf(WrapAngle(a - now));
            if (d < far) { far = d; best = a; }
        }
        last = spin;
    }
    return best;
}
}

namespace tunnel
{
bool IsOpen() { return lab.open; }
void Close() { lab.open = false; }
void Try(int i)
{
    lab.example = ((i % EXAMPLE_COUNT) + EXAMPLE_COUNT) % EXAMPLE_COUNT;
    const Example &e = EXAMPLES[lab.example];
    lab.hull = e.hull; lab.mach = e.mach; lab.height = e.height; lab.fore = e.fore; lab.aft = e.aft; lab.look = e.look; lab.loose = false;
    SetAngle(e.angle * DEG2RAD);
}
void Open(int planet)
{
    lab.open = true; lab.shown = 0.0f; lab.sel = T_TRY; lab.held = -1; lab.grabbed = false;
    lab.planet = planet > 0 ? planet : 2;
    Try(0);
}
float Roar() { return lab.open ? ClampF(0.25f + 0.25f * log10f(std::max(Here(lab.turn).q, 1.0f) / 1000.0f), 0.05f, 1.0f) : 0.0f; }
void Unload() { if (lab.pic.id) UnloadRenderTexture(lab.pic); lab.pic = {}; }

void Update(float dt, bool keys)
{
    if (!lab.open) return;
    lab.time += dt; lab.shown += dt;
    if (keys)
    {
        const int sh = GetScreenHeight(), sw = GetScreenWidth();
        if (IsKeyPressed(KEY_DOWN) || pad::Step(pad::DOWN)) lab.sel = (lab.sel + 1) % ROWS;
        if (IsKeyPressed(KEY_UP) || pad::Step(pad::UP)) lab.sel = (lab.sel + ROWS - 1) % ROWS;
        const int by = (int)(IsKeyPressed(KEY_RIGHT) || pad::Step(pad::RIGHT)) - (int)(IsKeyPressed(KEY_LEFT) || pad::Step(pad::LEFT));
        const float hold = (float)(IsKeyDown(KEY_RIGHT) || pad::Down(pad::RIGHT)) - (float)(IsKeyDown(KEY_LEFT) || pad::Down(pad::LEFT)) + (fabsf(pad::LeftStick().x) > fabsf(pad::LeftStick().y) ? pad::LeftStick().x : 0.0f);
        const float now = Fraction(lab.sel);
        if (now >= 0.0f) { if (hold != 0.0f) SetFraction(lab.sel, now + hold * (IsKeyDown(KEY_LEFT_SHIFT) ? 0.06f : 0.24f) * dt); }
        else if (by) Step(lab.sel, by);
        const bool go = ((IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE)) && !IsKeyDown(KEY_LEFT_ALT) && !IsKeyDown(KEY_RIGHT_ALT)) || pad::Pressed(pad::A);
        if (go) { if (lab.sel == T_BACK) lab.open = false; else if (now < 0.0f) Step(lab.sel, 1); }
        if (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_BACKSPACE) || pad::Pressed(pad::B) || pad::Pressed(pad::START)) lab.open = false;

        const Vector2 m = GetMousePosition(), d = GetMouseDelta();
        for (int i = 0; i < ROWS; ++i)
        {
            const Rectangle r = Box(i, sh);
            if (lab.held < 0 && !lab.grabbed && CheckCollisionPointRec(m, r))
            {
                if (d.x != 0.0f || d.y != 0.0f || IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) lab.sel = i;
                if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
                {
                    if (i == T_BACK) lab.open = false;
                    else if (Fraction(i) >= 0.0f) lab.held = i;
                    else Step(i, i == T_FREE || m.x > r.x + r.width * 0.5f ? 1 : -1);
                }
            }
        }
        if (!IsMouseButtonDown(MOUSE_BUTTON_LEFT)) { lab.held = -1; lab.grabbed = false; }
        if (lab.held >= 0) { const Rectangle r = Box(lab.held, sh); SetFraction(lab.held, (m.x - r.x - 12.0f) / (r.width - 24.0f)); }
        // The middle of the screen: take the rocket and turn it, or walk round it.
        const bool inside = m.x > 360.0f && m.x < sw - 380.0f && m.y > 60.0f && m.y < sh - 110.0f;
        if (inside && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) { lab.grabbed = true; }
        if (lab.grabbed)
        {
            const Vector2 from = {m.x - d.x - sw * 0.5f, m.y - d.y - sh * 0.43f}, to = {m.x - sw * 0.5f, m.y - sh * 0.43f};
            if (Vector2Length(from) > 12.0f && Vector2Length(to) > 12.0f) { const float a = Angle() - WrapAngle(atan2f(to.y, to.x) - atan2f(from.y, from.x)); const bool was = lab.loose; SetAngle(a); lab.loose = was; }
        }
        if (IsMouseButtonDown(MOUSE_BUTTON_RIGHT)) { lab.yaw = ClampF(lab.yaw - d.x * 0.005f, -1.45f, 1.45f); lab.pitch = ClampF(lab.pitch + d.y * 0.005f, -1.1f, 1.2f); }
        lab.yaw = ClampF(lab.yaw - pad::RightStick().x * 1.6f * dt, -1.45f, 1.45f); lab.pitch = ClampF(lab.pitch + pad::RightStick().y * 1.2f * dt, -1.1f, 1.2f);
        lab.zoom = ClampF(lab.zoom * powf(0.9f, GetMouseWheelMove() + (pad::RightTrigger() - pad::LeftTrigger()) * 9.0f * dt), 0.35f, 1.8f);
    }
    if (lab.loose && !lab.grabbed)
        for (int i = 0; i < 8; ++i)
        {
            const aero::Load l = Here(lab.turn);
            const float h = dt / 8.0f;
            lab.omega = (lab.omega + ClampF(l.spin, -40.0f, 40.0f) * h) / (1.0f + std::max(l.damp, 0.05f) * h);
            lab.turn = WrapAngle(lab.turn + lab.omega * h);
        }
    lab.size += (airflow::Length(lab.hull) - lab.size) * (lab.shown < 0.1f ? 1.0f : 1.0f - expf(-5.0f * dt));
}

void Draw(int sw, int sh)
{
    if (!lab.open) return;
    const int w = std::min(2 * sw, 4096), h = (int)((float)w * sh / sw);
    if (!lab.pic.id || lab.pic.texture.width != w || lab.pic.texture.height != h)
    {
        Unload();
        lab.pic = LoadRenderTexture(w, h);
        SetTextureFilter(lab.pic.texture, TEXTURE_FILTER_BILINEAR);
    }
    const float angle = Angle(), len = airflow::Length(lab.hull);
    const aero::Load load = Here(lab.turn);

    Camera3D cam = {};
    // The whole length has to fit between the menu and the numbers, also in a small window.
    const float space = std::max(1.0f - 723.0f / sw, 0.30f) * sw / sh;
    const float dist = std::max(9.0f + 1.75f * lab.size, lab.size * (0.35f + 0.65f * fabsf(cosf(angle))) * 2.05f / space) * lab.zoom;
    cam.position = {dist * cosf(lab.pitch) * sinf(lab.yaw), dist * sinf(lab.pitch), dist * cosf(lab.pitch) * cosf(lab.yaw)};
    const float sink = 0.045f * dist;          // room for the text below
    cam.position.y -= sink; cam.target = {0, -sink, 0}; cam.up = {0, 1, 0}; cam.fovy = 36.0f; cam.projection = CAMERA_PERSPECTIVE;

    // It flies to the right, so the air comes from there. Belly first the nose points up.
    Mock model;
    model.u = {cosf(angle), sinf(angle), 0.0f}; model.n = {sinf(angle), -cosf(angle), 0.0f};
    model.body.hull = lab.hull; model.body.nose = {model.u.x, model.u.y}; model.body.wind = {-1.0f, 0.0f}; model.body.mach = lab.mach;
    model.body.base = Vector3Scale(model.u, -0.5f * len);
    model.eye = cam.position; model.sun = Vector3Normalize({0.35f, 0.8f, 0.55f});
    model.flux = aero::HeatFlux(lab.planet, lab.height, Speed());
    airflow::Trace(lab.smoke, model.body, (int)ClampF(9.0f + 14.0f * fabsf(sinf(angle)) * lab.size / 12.0f, 11.0f, 21.0f), 4, 3.4f, 6.0f, 9.0f + 0.35f * len, lab.time);

    BeginTextureMode(lab.pic);
    ClearBackground(INK);
    DrawRectangleGradientV(0, 0, w, h, {16, 24, 34, 255}, {7, 10, 15, 255});
    BeginMode3D(cam);
    {
        // The back wall and the floor of the test section.
        const float back = -7.0f, high = 0.5f * len + 7.0f, wide = 60.0f;
        rlDisableDepthMask();
        for (int i = -15; i <= 15; ++i) DrawLine3D({i * 4.0f, -high, back}, {i * 4.0f, high, back}, Fade({90, 120, 150, 255}, 0.16f));
        for (float y = -high; y <= high + 0.01f; y += high / 4.0f) DrawLine3D({-wide, y, back}, {wide, y, back}, Fade({90, 120, 150, 255}, 0.16f));
        rlDrawRenderBatchActive();
        rlEnableDepthMask();
        if (!lab.loose)          // the arm that holds it
        {
            DrawCylinderEx({0, 0, -0.6f}, {0, 0, back}, 0.20f, 0.30f, 16, {70, 80, 92, 255});
            DrawCylinderEx({0, 0, back}, {0, 0, back + 0.2f}, 1.1f, 1.1f, 24, {48, 56, 66, 255});
        }
        model.Hull();
        BeginBlendMode(BLEND_ALPHA);
        const float strength = Smooth01((load.q + 200.0f) / 1200.0f);
        airflow::DrawShock(model.body, cam.position, 1.0f, 6.0f);
        airflow::DrawThreads(lab.smoke, cam.position, 0.0019f * dist, lab.time * 1.3f, 0.35f + 0.55f * strength);
        EndBlendMode();
    }
    EndMode3D();
    EndTextureMode();
    rlDrawRenderBatchActive();
    rlDisableColorBlend();
    DrawTexturePro(lab.pic.texture, {0, 0, (float)w, -(float)h}, {0, 0, (float)sw, (float)sh}, {0, 0}, 0.0f, WHITE);
    rlDrawRenderBatchActive();
    rlEnableColorBlend();

    // ---- Forces
    const float mass = MassOf(lab.hull), weight = mass * PLANETS[lab.planet].g, per = airflow::PerMetre(lab.hull), unit = 0.20f * dist * tanf(18.0f * DEG2RAD);
    auto place = [&](float metres) { return Vector3Add(model.body.base, Vector3Scale(model.u, metres * per)); };
    const Vector3 cg = place(aero::BodyOf(lab.hull).cg), cp = place(ClampF(load.cop, 0.0f, aero::BodyOf(lab.hull).length));
    auto arrow = [&](Vector2 dir, float f, Color c, const char *what)
    {
        const float l = unit * ClampF(sqrtf(fabsf(f) / weight), 0.0f, 3.2f);
        if (fabsf(f) < 0.004f * weight) return;
        aeroview::Arrow(GetWorldToScreen(cp, cam), GetWorldToScreen({cp.x + dir.x * l, cp.y + dir.y * l, 0.0f}, cam), 6.0f, c, TextFormat("%s %s", what, aeroview::Force(f)));
    };
    arrow({-1.0f, 0.0f}, load.drag * mass, aeroview::DRAG, "DRAG");
    arrow({0.0f, load.lift < 0.0f ? -1.0f : 1.0f}, load.lift * mass, aeroview::LIFT, "LIFT");
    aeroview::Marker(GetWorldToScreen(cg, cam), false, "MASS");
    if (Vector3Distance(cg, cp) > 0.03f * dist) aeroview::Marker(GetWorldToScreen(cp, cam), true, "PRESSURE"); else aeroview::Marker(GetWorldToScreen(cp, cam), true, nullptr);

    // ---- The desk on the left
    DrawRectangleGradientH(0, 0, 420, sh, Fade(INK, 0.92f), Fade(INK, 0.0f));
    UiText("WIND TUNNEL", 28, 26, 34, WHITE);
    UiText("THE SAME EQUATIONS AS IN FLIGHT", 30, 66, 13, ACCENT);
    for (int i = 0; i < ROWS; ++i)
    {
        const Rectangle r = Box(i, sh);
        const bool on = i == lab.sel, off = (i == T_FORE || i == T_AFT) && lab.hull == aero::BOOSTER;
        const float f = Fraction(i);
        if (on) { DrawRectangleRec(r, Fade(ACCENT, 0.18f)); DrawRectangle((int)r.x, (int)r.y, 4, (int)r.height, ACCENT); }
        const int ty = (int)(r.y + (f >= 0.0f ? 5.0f : r.height * 0.5f - 8.0f));
        UiText(NAMES[i], (int)r.x + 12, ty, 15, off ? FAINT : (on ? WHITE : DIM));
        if (!off) UiTextRight(ValueOf(i), (int)(r.x + r.width) - (f < 0.0f && i != T_BACK ? 26 : 12), ty, 15, on ? HILITE : WHITE);
        if (f < 0.0f && i != T_BACK && on) UiTextRight(">", (int)(r.x + r.width) - 8, ty, 15, HILITE);
        if (f >= 0.0f)
        {
            const float y = r.y + r.height - 9.0f, x0 = r.x + 12.0f, x1 = r.x + r.width - 12.0f;
            DrawRectangle((int)x0, (int)y - 1, (int)(x1 - x0), 3, Fade(FAINT, 0.55f));
            if (!off) { DrawRectangle((int)x0, (int)y - 1, (int)((x1 - x0) * f), 3, on ? HILITE : ACCENT); SoftDisc({x0 + (x1 - x0) * f, y + 0.5f}, on ? 6.5f : 5.0f, on ? HILITE : ACCENT); }
        }
    }

    // ---- The readings on the right
    const int W = 340, x = sw - W - 24;
    DrawRectangle(x - 14, 26, W + 28, std::min(sh - 52, 640), Fade(INK, 0.86f));
    int y = 42;
    const aero::Air air = aero::At(lab.planet, lab.height);
    const float v = Speed() * 10.0f;
    BoldText(TextFormat("%.0f", v * 3.6f), (float)x, y + 10.0f, 22, WHITE); UiText("KM/H", x, y + 28, 12, DIM);
    BoldText(TextFormat(load.q < 99500.0f ? "%.1f" : "%.0f", load.q / 1000.0f), x + 190.0f, y + 10.0f, 22, WHITE); UiText("PRESSURE (KPA)", x + 190, y + 28, 12, DIM);
    y += 56;
    auto row = [&](const char *k, const char *t, Color c) { UiText(k, x, y, 14, DIM); UiTextRight(t, x + W, y, 14, c); y += 20; };
    row("DRAG", TextFormat("%s   CD %.2f", aeroview::Force(load.drag * mass), load.cd), aeroview::DRAG);
    row("LIFT", TextFormat("%s   CL %.2f", aeroview::Force(load.lift * mass), fabsf(load.cl)), aeroview::LIFT);
    row("LIFT TO DRAG", TextFormat("%.2f", load.cd > 0.0f ? fabsf(load.cl) / load.cd : 0.0f), WHITE);
    row("ITS WEIGHT HERE", aeroview::Force(weight), aeroview::WEIGHT);
    const float steady = aeroview::Steady(lab.hull, lab.planet, PLANETS[lab.planet].g, mass, lab.height, load.alpha, lab.fore, lab.aft);
    row("STEADY FALL LIKE THIS", steady < 9e3f ? TextFormat("%.0f KM/H", steady * 3.6f) : "--", WHITE);
    const float rest = Settles();
    row("LET GO, IT TURNS TO", rest < 9.0f ? TextFormat("%.0f DEG", rest * RAD2DEG) : "--", rest < 9.0f && fabsf(WrapAngle(rest - angle)) < 0.06f ? UI_GOOD : WHITE);
    row("AIR", TextFormat(air.rho > 1e-3f ? "%.3f KG/M3   %.0f C" : "%.1e KG/M3   %.0f C", air.rho, air.temp - 273.15f), WHITE);
    const float hot = aero::WallTemp(lab.planet, lab.height, model.flux) - 273.15f;
    row("HOTTEST SKIN", TextFormat("%.0f C", hot), hot > 700.0f ? UI_BAD : (hot > 250.0f ? UI_WARN : WHITE));
    const float room = std::min(sh - 26, 640) - (float)y - 18.0f, ch = ClampF((room - 88.0f) * 0.5f, 50.0f, 124.0f);
    aeroview::AngleChart({(float)x, y + 30.0f, (float)W, ch}, lab.hull, lab.mach, lab.fore, lab.aft, load.alpha);
    aeroview::MachChart({(float)x, y + 78.0f + ch, (float)W, ch}, lab.hull, load.alpha, lab.fore, lab.aft, lab.mach);

    // ---- What the colours mean, and what this is
    const int cx = sw / 2;
    const Example &e = EXAMPLES[lab.example];
    const int tw = std::min(620, sw - 800);
    if (tw > 260) DrawRectangle(cx - tw / 2 - 16, sh - 126, tw + 32, 88, Fade(INK, 0.70f));
    if (lab.look != BARE)
    {
        const int lw = 300, lx = cx - lw / 2, ly = sh - 116;
        for (int i = 0; i < lw; ++i)
        {
            const float f = (float)i / (lw - 1);
            DrawRectangle(lx + i, ly, 1, 10, lab.look == PRESSURE ? Ramp(PUSHED, LerpF(-1.5f, 1.8f, f)) : Ramp(GLOWING, LerpF(0.0f, 2000.0f, f)));
        }
        UiTextRight(lab.look == PRESSURE ? "SUCTION" : "COLD", lx - 10, ly - 2, 13, DIM);
        UiText(lab.look == PRESSURE ? "PRESSURE" : "2000 C", lx + lw + 10, ly - 2, 13, DIM);
    }
    if (tw > 260) UiParagraph(lab.loose ? "Nobody holds it: the air turns it until the centre of pressure trails behind the centre of mass. Move the flaps and see it tip." : e.what, cx - tw / 2, sh - 90, tw, 16, {214, 222, 232, 255});
    if (pad::Used()) DrawRectangleGradientV(0, sh - 70, GetScreenWidth(), 70, Fade(BLACK, 0.0f), Fade(BLACK, 0.7f));        // the rocket can be right behind it
    UiText(pad::Say("{<DPADY>  CHOOSE     <DPADX>  CHANGE     <A>  GO     <RS>  LOOK AROUND     <LT><RT>  ZOOM     <B>  BACK|ARROWS OR MOUSE  CHANGE     DRAG THE ROCKET  TURN IT     RIGHT MOUSE  LOOK AROUND     WHEEL  ZOOM     ESC  BACK}"), 30, sh - (pad::Used() ? 36 : 30), pad::Used() ? 17 : 13, pad::Used() ? DIM : FAINT);
}
}
