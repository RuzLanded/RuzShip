// The navball of a space program's flight, and the crew in their seats (see program_ui.h).

#include "program_ui.h"
#include "anomaly.h"
#include "mars.h"
#include "missions.h"
#include "orbit.h"
#include "ui.h"
#include "util.h"
#include "raymath.h"

namespace progui
{
using namespace program;
namespace
{
const Color INK = {6, 9, 14, 255}, HILITE = {255, 200, 96, 255}, PRO = {214, 236, 70, 255}, TARGET = {255, 96, 220, 255}, PLAN = {90, 170, 255, 255};

// A ball that shows which way is up: the middle is where the nose points.
const char *const BALL_FS = R"(#version 330
in vec4 fragColor;
out vec4 finalColor;
uniform vec2 middle;
uniform float radius;
uniform float lean;         // of the nose, from straight up towards +x
uniform float roll;         // about the nose, so that up stays up
uniform float tip;          // of the nose, out of that plane
void main()
{
    vec2 p = (gl_FragCoord.xy - middle) / radius;
    float d = length(p), px = 1.0 / radius;
    float cover = 1.0 - smoothstep(1.0 - px, 1.0 + px, d);
    if (cover <= 0.0) discard;
    float w = sqrt(max(1.0 - dot(p, p), 0.0));
    vec3 nose = vec3(sin(lean) * cos(tip), cos(lean) * cos(tip), sin(tip)), t0 = vec3(-cos(lean), sin(lean), 0.0), s0 = vec3(-sin(lean) * sin(tip), -cos(lean) * sin(tip), cos(tip));
    vec3 top = cos(roll) * t0 + sin(roll) * s0, side = -sin(roll) * t0 + cos(roll) * s0;
    vec3 D = normalize(p.x * side + p.y * top + w * nose);
    float lat = degrees(asin(clamp(D.y, -1.0, 1.0))), lon = degrees(atan(D.z, D.x));
    float soft = degrees(px) / max(w, 0.25);
    vec3 sky = mix(vec3(0.36, 0.68, 0.94), vec3(0.05, 0.20, 0.52), smoothstep(0.0, 85.0, lat)), ground = mix(vec3(0.60, 0.38, 0.18), vec3(0.26, 0.15, 0.08), smoothstep(0.0, 85.0, -lat));
    vec3 c = mix(ground, sky, smoothstep(-soft, soft, lat));
    float cl = max(cos(radians(lat)), 0.02);
    float big = abs(mod(lat + 15.0, 30.0) - 15.0), small = abs(mod(lat + 5.0, 10.0) - 5.0), mer = abs(mod(lon + 22.5, 45.0) - 22.5) * cl, tick = abs(mod(lon + 5.0, 10.0) - 5.0) * cl;
    float line = (1.0 - smoothstep(0.35, 0.35 + soft * 1.4, big)) * 0.62;
    line = max(line, (1.0 - smoothstep(0.25, 0.25 + soft * 1.4, mer)) * 0.50 * step(abs(lat), 84.0));
    line = max(line, (1.0 - smoothstep(0.2, 0.2 + soft * 1.3, small)) * 0.42 * step(mer, 6.0));                          // the ladder along the meridians
    line = max(line, (1.0 - smoothstep(0.2, 0.2 + soft * 1.3, tick)) * 0.45 * step(abs(lat), 3.0));
    line = max(line, 1.0 - smoothstep(0.9, 0.9 + soft * 1.5, abs(lat)));                                                 // the horizon
    c = mix(c, vec3(0.97), line);
    float light = 0.52 + 0.60 * max(dot(vec3(p, w), normalize(vec3(-0.35, 0.55, 0.75))), 0.0);
    c *= light * mix(0.55, 1.0, smoothstep(0.0, 0.5, w));
    c += vec3(0.30) * pow(max(dot(reflect(vec3(0.0, 0.0, -1.0), vec3(p, w)), normalize(vec3(-0.35, 0.55, 0.75))), 0.0), 26.0);
    finalColor = vec4(c, cover * fragColor.a);
})";
Shader g_ball = {};
int g_at[5];
bool g_tried = false, g_on = true;
float g_in = 0.0f, g_lean = 0.0f, g_felt = 1.0f, g_roll = 0.0f, g_rollTo = 0.0f, g_tip = 0.0f;

void Arc(Vector2 c, float r, float from, float to, float w, Color col)      // degrees, clockwise from the top
{
    const int n = std::max(2, (int)(fabsf(to - from) / 6.0f));
    for (int i = 0; i < n; ++i)
    {
        const float a = LerpF(from, to, (float)i / n) * DEG2RAD, b = LerpF(from, to, (float)(i + 1) / n) * DEG2RAD;
        SoftLine({c.x + r * sinf(a), c.y - r * cosf(a)}, {c.x + r * sinf(b), c.y - r * cosf(b)}, w, col);
    }
}
}

bool BallOn() { return g_on; }
void ShowBall(bool on) { g_on = on; }
void UnloadBall() { if (g_ball.id) UnloadShader(g_ball); g_ball = Shader{}; g_tried = false; }

// An axolotl in a helmet. mood: 0 calm, 1 happy, 2 afraid, 3 pressed into the seat
void Portrait(float x, float y, float r, const Person &p, int who, int mood, float t)
{
    static const Color SUIT[JOBS] = {{255, 150, 70, 255}, {120, 200, 255, 255}, {150, 225, 150, 255}};
    static const Color SKIN[6] = {{255, 190, 200, 255}, {250, 214, 120, 255}, {158, 132, 112, 255}, {176, 196, 226, 255}, {240, 236, 232, 255}, {106, 104, 128, 255}};
    static const Color GILL[6] = {{232, 74, 112, 255}, {240, 130, 60, 255}, {112, 60, 66, 255}, {96, 110, 210, 255}, {236, 110, 140, 255}, {170, 70, 150, 255}};
    const unsigned id = (unsigned)who * 5u + 3u;
    const int kind = who % 6;
    const Color suit = p.lost ? Fade(SUIT[p.job], 0.4f) : SUIT[p.job], skin = SKIN[kind], gill = GILL[kind];
    // The helmet: shell, collar, dark inside.
    SoftBar(x - 0.62f * r, y + 1.10f * r, 1.24f * r, 0.36f * r, suit, suit);
    SoftDisc({x, y}, r, p.lost ? Fade(WHITE, 0.4f) : Color{232, 236, 240, 255});
    SoftRing({x, y}, 0.86f * r, 0.14f * r, suit);
    SoftDisc({x, y}, 0.78f * r, {20, 30, 46, 255});
    if (p.lost) return;
    const float q = 0.70f * r, squash = mood == 3 ? 0.14f : 0.0f, look = mood == 2 ? 0.05f * sinf(t * 17.0f) : 0.06f * sinf(t * 0.7f + (float)(id % 7u));
    const float fx = x + look * q, fy = y + (0.10f + squash + (mood == 1 ? -0.05f * fabsf(sinf(t * 5.0f)) : 0.02f * sinf(t * 1.3f + (float)(id % 5u)))) * q;
    // Three feathery gills on each side.
    for (int s = -1; s <= 1; s += 2)
        for (int k = 0; k < 3; ++k)
        {
            const float a = (-0.62f + 0.52f * k) + 0.10f * sinf(t * 2.1f + k + s) + (mood == 3 ? 0.42f : mood == 2 ? -0.16f : 0.0f), l = (0.94f - 0.06f * k) * q;
            const Vector2 root = {fx + s * 0.50f * q, fy + (-0.18f + 0.16f * k) * q}, tip = {fx + s * l * cosf(a), fy + l * sinf(a)};
            SoftLine(root, tip, 0.10f * q, gill);
            for (int f = 1; f <= 3; ++f) { const float u = 0.35f + 0.2f * f; const Vector2 m = {LerpF(root.x, tip.x, u), LerpF(root.y, tip.y, u)}; SoftLine({m.x, m.y - 0.09f * q}, {m.x + s * 0.05f * q, m.y + 0.09f * q}, 0.05f * q, gill); }
        }
    // The head: wide, wider still under load.
    const float hw = (0.26f + 0.10f * (mood == 3)) * q, hr = (0.44f - 0.06f * (mood == 3)) * q;
    SoftQuad({fx - hw, fy - hr}, {fx + hw, fy - hr}, {fx + hw, fy + hr}, {fx - hw, fy + hr}, skin);
    SoftDisc({fx - hw, fy}, hr, skin); SoftDisc({fx + hw, fy}, hr, skin);
    const bool blink = mood != 2 && fmodf(t + (float)(id % 11u) * 0.4f, 3.7f) < 0.13f;
    for (int s = -1; s <= 1; s += 2)
    {
        const Vector2 e = {fx + s * (hw + 0.10f * q), fy - 0.10f * q};
        const float er = (mood == 2 ? 0.125f : 0.09f) * q;
        if (mood == 3) { SoftLine({e.x - s * 0.02f * q, e.y}, {e.x + s * 0.13f * q, e.y - 0.09f * q}, 0.05f * q, INK); SoftLine({e.x - s * 0.02f * q, e.y}, {e.x + s * 0.13f * q, e.y + 0.09f * q}, 0.05f * q, INK); }
        else if (blink) SoftLine({e.x - er, e.y}, {e.x + er, e.y}, 0.05f * q, INK);
        else { if (mood == 2) SoftDisc(e, er * 1.35f, WHITE); SoftDisc(e, er * (mood == 2 ? 0.7f : 1.0f), INK); SoftDisc({e.x + 0.03f * q, e.y - 0.04f * q}, 0.032f * q, WHITE); }
        SoftDisc({fx + s * (hw + 0.16f * q), fy + 0.14f * q}, 0.075f * q, Fade(gill, 0.40f));
    }
    const float my = fy + 0.13f * q;
    if (mood == 2) SoftDisc({fx, my + 0.08f * q}, 0.10f * q, {110, 40, 56, 255});
    else if (mood == 3) for (int i = 0; i < 4; ++i) SoftLine({fx + (-0.24f + 0.12f * i) * q, my + (i & 1 ? 0.10f : 0.03f) * q}, {fx + (-0.12f + 0.12f * i) * q, my + (i & 1 ? 0.03f : 0.10f) * q}, 0.045f * q, {110, 40, 56, 255});
    else
    {
        const float mw = 0.27f * q, deep = (mood == 1 ? 0.18f : 0.10f) * q;
        for (int i = 0; i < 8; ++i) { const float a = -1.0f + 0.25f * i, b = a + 0.25f; if (mood == 1) SoftQuad({fx + mw * a, my}, {fx + mw * b, my}, {fx + mw * b, my + deep * (1.0f - b * b)}, {fx + mw * a, my + deep * (1.0f - a * a)}, {150, 40, 66, 255}); SoftLine({fx + mw * a, my + deep * (1.0f - a * a)}, {fx + mw * b, my + deep * (1.0f - b * b)}, 0.045f * q, {110, 40, 56, 255}); }
    }
    SoftLine({x - 0.46f * r, y - 0.44f * r}, {x - 0.22f * r, y - 0.62f * r}, 0.07f * r, Fade(WHITE, 0.45f));       // the glass
    SoftDisc({x - 0.56f * r, y - 0.26f * r}, 0.035f * r, Fade(WHITE, 0.45f));
}

void DrawBall(const Simulation &s, bool booster, float dt, int sw, int sh, int bottom, bool hidden, bool dial)
{
    const Flight &f = program::Now();
    const bool flying = s.launched && !StaticFire(s) && !(booster ? s.boosterCrashed : s.shipCrashed);
    g_in = LerpF(g_in, flying && !hidden ? 1.0f : 0.0f, SmoothAlpha(7.0f, dt));
    if (g_in < 0.02f) return;
    const float k = ClampF(std::min(sw / 1280.0f, sh / 720.0f), 0.75f, 2.0f), a = g_in, now = (float)SceneTime();
    auto px = [&](float v) { return (int)roundf(v * k); };
    const bool up = !s.separated && !TestHop(s), space = s.orbit != ORB_NONE && !booster;
    const float lean = up || booster ? s.boosterRotation : s.shipPitch;
    const float vx = up || booster ? s.boosterVX : space ? (float)s.orbVt : s.shipVX, vy = up ? s.stackVelocity : booster ? s.boosterVelocity : s.shipVelocity, v = hypotf(vx, vy);
    g_lean += remainderf(lean - g_lean, 2.0f * MY_PI) * SmoothAlpha(18.0f, dt);
    g_tip = LerpF(g_tip, up || booster ? s.boosterOut.lean : s.shipOut.lean, SmoothAlpha(18.0f, dt));
    {
        const float ahead = sinf(g_lean), over = -cosf(g_lean) * sinf(g_tip);
        if (hypotf(ahead, over) > 0.2f) g_rollTo = atan2f(over, ahead);
        g_roll += remainderf(g_rollTo - g_roll, 2.0f * MY_PI) * SmoothAlpha(5.0f, dt);
    }
    const float g = OnMars(s) ? 0.38f : s.orbit == ORB_SURFACE ? 0.17f : s.launched ? (booster ? s.boosterG : s.shipG) : 1.0f;
    g_felt = LerpF(g_felt, g, SmoothAlpha(8.0f, dt));
    const float R = 56.0f * k, slide = (1.0f - a) * 40.0f * k;
    const Vector2 c = {roundf(sw - 24.0f * k - R - 14.0f * k), roundf(bottom - 20.0f * k - R + slide)};

    if (g_on && !dial)
    {
        if (!g_tried)
        {
            g_tried = true;
            g_ball = LoadShaderFromMemory(nullptr, BALL_FS);
            const char *names[5] = {"middle", "radius", "lean", "roll", "tip"};
            for (int i = 0; i < 5; ++i) g_at[i] = GetShaderLocation(g_ball, names[i]);
        }
        SoftDisc(c, R + 15.0f * k, Fade(INK, 0.62f * a));
        // Thrust on the left, load on the right.
        const float thrust = ClampF(up || booster ? (s.boosterBurning ? s.boosterThrottle : 0.0f) : (s.shipBurning ? s.shipThrottleActual : 0.0f), 0.0f, 1.0f);
        Arc(c, R + 9.0f * k, 232.0f, 308.0f, 5.0f * k, Fade(WHITE, 0.16f * a));
        if (thrust > 0.01f) Arc(c, R + 9.0f * k, 232.0f, 232.0f + 76.0f * thrust, 5.0f * k, Fade(HILITE, a));
        const float load = ClampF(g_felt / 8.0f, 0.0f, 1.0f);
        Arc(c, R + 9.0f * k, 128.0f, 52.0f, 5.0f * k, Fade(WHITE, 0.16f * a));
        if (load > 0.01f) Arc(c, R + 9.0f * k, 128.0f, 128.0f - 76.0f * load, 5.0f * k, Fade(load > 0.56f ? Color{255, 90, 70, 255} : load > 0.38f ? HILITE : Color{120, 220, 150, 255}, a));
        if (IsShaderValid(g_ball))
        {
            const Vector2 middle = {c.x, (float)GetRenderHeight() - c.y};
            SetShaderValue(g_ball, g_at[0], &middle, SHADER_UNIFORM_VEC2);
            SetShaderValue(g_ball, g_at[1], &R, SHADER_UNIFORM_FLOAT);
            SetShaderValue(g_ball, g_at[2], &g_lean, SHADER_UNIFORM_FLOAT);
            SetShaderValue(g_ball, g_at[3], &g_roll, SHADER_UNIFORM_FLOAT);
            SetShaderValue(g_ball, g_at[4], &g_tip, SHADER_UNIFORM_FLOAT);
            BeginShaderMode(g_ball);
            DrawRectangleRec({c.x - R - 2, c.y - R - 2, 2 * R + 4, 2 * R + 4}, Fade(WHITE, a));
            EndShaderMode();
        }
        else SoftDisc(c, R, Fade({40, 90, 150, 255}, a));
        // The same directions as in the shader.
        const float cl = cosf(g_tip), sl = sinf(g_tip);
        const Vector3 nose = {sinf(g_lean) * cl, cosf(g_lean) * cl, sl}, top = {-cosf(g_lean), sinf(g_lean), 0.0f}, side = {-sinf(g_lean) * sl, -cosf(g_lean) * sl, cl};
        auto place = [&](float dx, float dy, float dz, Vector2 &at)
        {
            const Vector3 d = Vector3Normalize({dx, dy, dz});
            const float q = R * Vector3DotProduct(d, top), p = R * Vector3DotProduct(d, side);
            at = {c.x - q * sinf(g_roll) + p * cosf(g_roll), c.y - q * cosf(g_roll) - p * sinf(g_roll)}; return Vector3DotProduct(d, nose) > 0.05f;
        };
        const Sideways &out = up || booster ? s.boosterOut : s.shipOut;
        const float r = 7.0f * k, w = 1.9f * k;
        Vector2 at;
        auto open = [&](Vector2 q, Color col) { SoftRing(q, r, w, Fade(col, a)); SoftDisc(q, 1.5f * k, Fade(col, a)); };
        if (v > 3.0f)
        {
            if (place(vx, vy, out.vz, at)) { open(at, PRO); SoftLine({at.x, at.y - r}, {at.x, at.y - 1.75f * r}, w, Fade(PRO, a)); for (int i = -1; i <= 1; i += 2) SoftLine({at.x + i * r, at.y}, {at.x + i * 1.75f * r, at.y}, w, Fade(PRO, a)); }
            if (place(-vx, -vy, -out.vz, at)) { SoftRing(at, r, w, Fade(PRO, a)); for (int i = 0; i < 3; ++i) { const float b = 1.5708f + 2.0944f * i; SoftLine(at, {at.x + 1.7f * r * cosf(b), at.y + 1.7f * r * sinf(b)}, w, Fade(PRO, a)); } }
        }
        const float hx = booster ? s.boosterX : ShipGround(s, s.shipX), hy = booster ? s.boosterY : s.shipY, hd = hypotf(hx, hy);
        if ((booster || (s.separated && !space) || (TestHop(s) && s.launched)) && !OnMars(s) && hd > 30.0f && place(-hx, -hy, -out.z, at))        // home
            for (int i = 0; i < 4; ++i) { const float b = 0.7854f + 1.5708f * i; SoftLine({at.x + 0.5f * r * cosf(b), at.y + 0.5f * r * sinf(b)}, {at.x + 1.3f * r * cosf(b), at.y + 1.3f * r * sinf(b)}, w, Fade(TARGET, a)); }
        if (space && place(sinf(s.shipPitchTarget), cosf(s.shipPitchTarget), 0.0f, at) && fabsf(remainderf(s.shipPitchTarget - lean, 2.0f * MY_PI)) > 0.04f)       // where the computer wants it
        { SoftLine({at.x - r, at.y - r}, {at.x + r, at.y + r}, w, Fade(PLAN, a)); SoftLine({at.x + r, at.y - r}, {at.x - r, at.y + r}, w, Fade(PLAN, a)); }
        for (int i = -1; i <= 1; i += 2) { SoftLine({c.x + i * 26.0f * k, c.y}, {c.x + i * 11.0f * k, c.y}, 3.0f * k, Fade(HILITE, a)); SoftLine({c.x + i * 11.0f * k, c.y}, {c.x + i * 4.0f * k, c.y + 6.0f * k}, 3.0f * k, Fade(HILITE, a)); }
        SoftRing(c, R + 1.5f * k, 3.0f * k, Fade({86, 94, 104, 255}, a));
        // Speed over it, as numbers.
        const std::string fast = TextFormat("%s  %.0f M/S   %.1f G", space && s.orbit != ORB_SURFACE && !(s.luna && s.shipY < 1500.0f) ? "ORBIT" : "SURFACE", v * 10.0f, g_felt);
        const int size = px(14), tw = UiMeasure(fast.c_str(), size), ty = (int)(c.y - R - 40.0f * k), tx = std::min((int)c.x - tw / 2, sw - px(18) - px(8) - tw);
        DrawRectangle(tx - px(8), ty, tw + px(16), px(20), Fade(INK, 0.72f * a));
        UiText(fast.c_str(), tx, ty + px(3), size, Fade(WHITE, a));
    }

    // The crew. They notice everything.
    const int n = CrewOf(f.design);
    if (!n) return;
    const bool home = s.shipCaught, trouble = s.shipAnomalyActive && s.separated && !home;
    const bool falling = !space && s.separated && s.shipEntry > 0 && !home;
    const int mood = home ? 1 : g_felt > 3.3f && !booster ? 3 : trouble || falling || s.shipHeat > 0.45f ? 2 : space || s.missionTime < 6.0f ? 1 : 0;
    const float shiver = (s.shipBurning || (up && s.boosterBurning) ? 0.9f : 0.0f) + 2.2f * s.shipHeat + (falling ? 0.7f : 0.0f), cw = 62.0f * k, ch = 82.0f * k;
    float x = (g_on && !dial ? c.x - R - 22.0f * k : sw - 18.0f * k) - n * (cw + 6.0f * k);
    for (int i = 0; i < SEATS; ++i)
    {
        const int who = f.design.crew[i];
        if (who < 0 || who >= (int)Get().people.size()) continue;
        const Person &p = Get().people[(size_t)who];
        const float y = bottom - 14.0f * k - ch + slide;
        DrawRectangleGradientV((int)x, (int)y, (int)cw, (int)ch, Fade({24, 38, 58, 255}, 0.88f * a), Fade(INK, 0.88f * a));
        const float jx = shiver * k * 0.7f * sinf(now * 61.0f + 9.0f * i), jy = shiver * k * 0.7f * sinf(now * 73.0f + 5.0f * i) + (space ? 2.4f * k * sinf(now * 1.1f + 2.0f * i) : 0.0f);
        if (a > 0.6f) { BeginScissorMode((int)x, (int)y, (int)cw, (int)ch); Portrait(x + 0.5f * cw + jx, y + 31.0f * k + jy, 23.0f * k, p, who, mood, now + 1.7f * i); EndScissorMode(); }
        const std::string first = p.name.substr(0, p.name.find(' '));
        DrawRectangle((int)x, (int)(y + ch - 18.0f * k), (int)cw, px(18), Fade(INK, 0.80f * a));
        UiTextCentered(first.c_str(), (int)(x + 0.5f * cw), (int)(y + ch - 16.0f * k), px(12), Fade(WHITE, a));
        x += cw + 6.0f * k;
    }
}
}