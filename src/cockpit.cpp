// The cabin (see cockpit.h).
//
// It has a space of its own, in metres: the head is at (0, 0, 0), -z is ahead, +y is towards the
// nose. The world outside has been drawn already; this goes over it with a fresh depth buffer.

#include "cockpit.h"
#include "cabin_shapes.h"
#include "config.h"
#include "approach.h"
#include "moon.h"
#include "mars.h"
#include "orbit.h"
#include "renderer.h"
#include "telemetry.h"
#include "util.h"
#include "raymath.h"
#include "rlgl.h"
#include <cstring>
#include <vector>

namespace
{
// ------------------------------------------------------------------ light
const char *CABIN_VS = R"(#version 330
in vec3 vertexPosition; in vec3 vertexNormal; in vec2 vertexTexCoord; in vec4 vertexColor;
uniform mat4 mvp, matModel;
out vec3 at, nrm; out vec2 uv; out vec4 col;
void main()
{
    at = (matModel * vec4(vertexPosition, 1.0)).xyz;
    nrm = mat3(matModel) * vertexNormal;
    uv = vertexTexCoord; col = vertexColor;
    gl_Position = mvp * vec4(vertexPosition, 1.0);
}
)";
const char *CABIN_FS = R"(#version 330
in vec3 at, nrm; in vec2 uv; in vec4 col;
out vec4 finalColor;
uniform sampler2D texture0;
uniform vec3 sunDir, sunCol, skyCol, groundCol, up, glow;
uniform float lamps, screens, live, time;
uniform vec4 flow;      // where the hot gas goes past the windows (x, y), how much of it

// The panes: middle, normal, direction across. The last two are in the ceiling behind the seats.
const vec3 C[5] = vec3[5](vec3(0.0, 0.12, -1.25), vec3(1.141, 0.12, -0.896), vec3(-1.141, 0.12, -0.896), vec3(0.50, 0.66, 0.12), vec3(-0.50, 0.66, 0.12));
const vec3 N[5] = vec3[5](vec3(0.0, 0.0, 1.0), vec3(-0.643, 0.0, 0.766), vec3(0.643, 0.0, 0.766), vec3(0.0, -1.0, 0.0), vec3(0.0, -1.0, 0.0));
const vec3 U[5] = vec3[5](vec3(1.0, 0.0, 0.0), vec3(0.766, 0.0, 0.643), vec3(0.766, 0.0, -0.643), vec3(1.0, 0.0, 0.0), vec3(1.0, 0.0, 0.0));
const vec2 H[5] = vec2[5](vec2(0.60, 0.42), vec2(0.44, 0.42), vec2(0.44, 0.42), vec2(0.26, 0.30), vec2(0.26, 0.30));

float pane(int i, vec3 p, vec3 d, float soft)
{
    float k = dot(d, N[i]);
    if (k > -1e-3) return 0.0;
    float t = dot(C[i] - p, N[i]) / k;
    if (t < 0.0) return 0.0;
    vec3 q = p + d * t - C[i];
    vec2 a = vec2(dot(q, U[i]), dot(q, cross(N[i], U[i]))), e = abs(a) - H[i] + 0.16;
    float s = length(max(e, 0.0)) + min(max(e.x, e.y), 0.0) - 0.16;
    return smoothstep(soft, -soft, s);
}
float outside(vec3 p, vec3 d, float soft)
{
    float s = 0.0;
    for (int i = 0; i < 5; i++) s += pane(i, p, d, soft);
    return min(s, 1.0);
}
vec3 light(vec3 d) { return mix(groundCol, skyCol, smoothstep(-0.35, 0.45, dot(d, up))) + glow * (0.75 + 0.25 * d.x); }

float hash(vec3 p) { p = fract(p * 0.3183099 + 0.1); p *= 17.0; return fract(p.x * p.y * p.z * (p.x + p.y + p.z)); }
float noise(vec3 x)
{
    vec3 i = floor(x), f = fract(x); f = f * f * (3.0 - 2.0 * f);
    return mix(mix(mix(hash(i), hash(i + vec3(1,0,0)), f.x), mix(hash(i + vec3(0,1,0)), hash(i + vec3(1,1,0)), f.x), f.y),
               mix(mix(hash(i + vec3(0,0,1)), hash(i + vec3(1,0,1)), f.x), mix(hash(i + vec3(0,1,1)), hash(i + vec3(1,1,1)), f.x), f.y), f.z);
}

void main()
{
    vec3 view = normalize(-at), n = normalize(nrm);
    if (dot(n, view) < 0.0) n = -n;
    vec3 r = reflect(-view, n);
    float rim = pow(1.0 - max(dot(n, view), 0.0), 5.0);

    if (live > 1.5)         // the fire outside
    {
        vec2 p = uv * vec2(4.0, 2.6), d = flow.xy;
        float a = dot(p, d), b = dot(p, vec2(-d.y, d.x));
        float n = noise(vec3(a * 0.9 - time * 13.0, b * 5.0, time * 1.7)) * 0.6 + noise(vec3(a * 2.3 - time * 24.0, b * 13.0, time * 2.9)) * 0.4;
        float s = pow(n, 2.6) * 2.4, side = smoothstep(2.4, -2.2, a);
        vec3 c = mix(vec3(1.0, 0.20, 0.10), vec3(1.0, 0.62, 0.34), s) * (s * (0.30 + 0.75 * side) + 0.10 * side * side);
        finalColor = vec4(c * flow.z, 1.0);
        return;
    }
    if (live > 0.5)         // a screen
    {
        vec3 c = pow(texture(texture0, uv).rgb, vec3(2.2)) * 1.9;
        c += light(r) * outside(at, r, 0.05) * (0.015 + 0.25 * rim);
        finalColor = vec4(c + vec3(0.0015, 0.0022, 0.003), 1.0);
        return;
    }

    // uv.x: 0 paint, 1 cloth, 2 metal, 3 glossy, 4 shines by itself, 5 rubber
    int kind = int(uv.x + 0.5);
    vec3 albedo = pow(col.rgb, vec3(2.2));
    if (kind == 4) { finalColor = vec4(albedo * uv.y, 1.0); return; }
    if (kind == 1) albedo *= 0.80 + 0.40 * noise(at * 260.0);
    if (kind == 5) albedo *= 0.85 + 0.30 * noise(at * 140.0);
    if (kind == 0) albedo *= 0.94 + 0.12 * noise(at * 31.0);

    // Daylight from every pane, as from a lamp of that size.
    vec3 sum = vec3(0.0);
    for (int i = 0; i < 5; i++)
    {
        vec3 to = C[i] - at;
        float d2 = dot(to, to), wrap = kind == 1 ? 0.35 : 0.08;
        to /= sqrt(d2);
        sum += light(-N[i]) * max((dot(n, to) + wrap) / (1.0 + wrap), 0.0) * max(dot(-to, N[i]), 0.0) * 4.0 * H[i].x * H[i].y / (3.14159 * d2 + 1.0) * (i < 3 ? 1.0 : 0.6);
    }
    float corner = 0.55 + 0.45 * smoothstep(-0.75, -0.25, at.y);
    sum += (skyCol + groundCol + glow) * 0.085 * corner;                                     // what comes off the walls
    sum += lamps * vec3(1.0, 0.86, 0.70) * (0.35 + 0.65 * max(dot(n, normalize(vec3(0.0, 0.75, 0.25) - at)), 0.0)) * corner;
    vec3 desk = vec3(0.0, -0.43, -1.02) - at;
    sum += screens * vec3(0.42, 0.70, 1.0) * max(dot(n, normalize(desk)), 0.0) / (1.0 + 14.0 * dot(desk, desk));

    // The sun itself, where it falls through a pane.
    float sun = dot(n, sunDir) > 0.0 ? outside(at + n * 0.004, sunDir, 0.012) : 0.0;
    sum += 0.55 * sunCol * sun * max(dot(n, sunDir), 0.0);
    vec3 c = albedo * sum;

    float gloss = kind == 3 ? 0.9 : (kind == 2 ? 0.45 : (kind == 0 ? 0.10 : 0.0));
    if (gloss > 0.0)
    {
        float f = gloss * mix(kind == 2 ? 0.45 : 0.06, 1.0, rim);
        c += light(r) * outside(at, r, kind == 3 ? 0.03 : 0.14) * f * (kind == 2 ? albedo * 1.6 : vec3(1.0));
        c += sunCol * sun * pow(max(dot(r, sunDir), 0.0), kind == 3 ? 220.0 : 40.0) * gloss;
        c += screens * vec3(0.42, 0.70, 1.0) * f * 0.5 * smoothstep(0.86, 1.0, dot(r, normalize(desk)));
    }
    if (kind == 1) c += albedo * (skyCol + groundCol) * 0.10 * pow(1.0 - max(dot(n, view), 0.0), 2.0);      // fluff against the light
    finalColor = vec4(c, 1.0);
}
)";

using namespace cabin;


const Vector3 DESK = {0.0f, -0.43f, -1.05f}, DESK_N = {0.0f, 0.380f, 0.925f}, DESK_UP = {0.0f, 0.925f, -0.380f};
const float SCREEN_X[3] = {-0.545f, 0.0f, 0.545f}, SCREEN_W = 0.235f, SCREEN_H = 0.132f;
const Vector3 HOOK = {0.60f, 0.575f, -1.02f};
const float STRING = 0.20f;

Mesh Cabin()
{
    Shape s;
    const float c40 = 0.766f, s40 = 0.643f;
    Pane(s, Frame({0, 0.12f, -1.25f}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}), 0.60f, 0.42f, -0.72f, -0.62f, 0.72f, 0.54f);
    Pane(s, Frame({1.141f, 0.12f, -0.896f}, {c40, 0, s40}, {0, 1, 0}, {-s40, 0, c40}), 0.44f, 0.42f, -0.55f, -0.62f, 0.55f, 0.54f);
    Pane(s, Frame({-1.141f, 0.12f, -0.896f}, {c40, 0, -s40}, {0, 1, 0}, {s40, 0, c40}), 0.44f, 0.42f, -0.55f, -0.62f, 0.55f, 0.54f);
    // Padded posts between the panes.
    for (float x : {-0.72f, 0.72f})
    {
        s.xf = MatrixMultiply(MatrixRotateY(x > 0 ? -0.35f : 0.35f), MatrixTranslate(x, 0.08f, -1.225f));
        for (int i = 0; i < 4; ++i) s.Box({0, -0.36f + 0.24f * i, 0}, {0.030f, 0.112f, 0.022f}, 0.012f, {176, 180, 184, 255}, CLOTH);
        s.xf = MatrixIdentity();
    }
    // Side walls, ceiling and what is under the desk.
    const Vector2 plan[8] = {{-0.72f, -1.25f}, {0.72f, -1.25f}, {1.563f, -0.543f}, {1.72f, 0.0f}, {1.72f, 0.9f}, {-1.72f, 0.9f}, {-1.72f, 0.0f}, {-1.563f, -0.543f}};
    for (int i = 2; i < 7; ++i) { const Vector2 a = plan[i], b = plan[i + 1]; s.Quad({a.x, -0.9f, a.y}, {b.x, -0.9f, b.y}, {b.x, 0.66f, b.y}, {a.x, 0.66f, a.y}, WHITE_C, PAINT); }
    for (int i = 1; i < 7; ++i)
    {
        s.Tri({plan[0].x, 0.66f, plan[0].y}, {plan[i].x, 0.66f, plan[i].y}, {plan[i + 1].x, 0.66f, plan[i + 1].y}, WHITE_C, PAINT);
        s.Tri({plan[0].x, -0.9f, plan[0].y}, {plan[i + 1].x, -0.9f, plan[i + 1].y}, {plan[i].x, -0.9f, plan[i].y}, DARK, RUBBER);
    }
    // Handrails over the side windows.
    for (float k : {-1.0f, 1.0f})
    {
        const Vector3 a = {k * 0.86f, 0.615f, -1.06f}, b = {k * 1.40f, 0.615f, -0.61f};
        s.Tube(a, b, 0.012f, 0.012f, ORANGE_C, PAINT, 10);
        s.Tube(a, {a.x + k * 0.03f, 0.615f, a.z - 0.06f}, 0.010f, 0.010f, GREY, METAL, 8); s.Tube(b, {b.x + k * 0.04f, 0.615f, b.z - 0.05f}, 0.010f, 0.010f, GREY, METAL, 8);
    }

    // Overhead: switches under little guards, and lamps next to them.
    s.xf = MatrixMultiply(MatrixRotateX(0.80f), MatrixTranslate(0.0f, 0.625f, -1.15f));
    s.Box({0, 0, 0}, {0.50f, 0.060f, 0.030f}, 0.010f, DARK, PAINT);
    for (int i = 0; i < 17; ++i)
    {
        const float x = -0.44f + 0.055f * i;
        if (i == 8) continue;
        s.Box({x, 0.010f, 0.031f}, {0.018f, 0.030f, 0.003f}, 0.002f, BLACK_C, PAINT);
        s.Tube({x, 0.010f, 0.033f}, {x, 0.010f + (Hash01(i * 7u + 1u) < 0.7f ? 0.016f : -0.016f), 0.056f}, 0.0042f, 0.0058f, {190, 194, 200, 255}, METAL, 8);
        const Color led = Hash01(i * 3u + 5u) < 0.75f ? Color{90, 255, 140, 255} : (Hash01(i * 3u + 6u) < 0.5f ? Color{255, 190, 70, 255} : Color{120, 190, 255, 255});
        s.Box({x, -0.034f, 0.031f}, {0.008f, 0.004f, 0.002f}, 0.001f, led, SHINES, 1.7f);
    }
    s.xf = MatrixIdentity();

    // The desk: a hood of black cloth, the panel with the screens, buttons between them.
    s.Box({0, -0.292f, -1.185f}, {0.93f, 0.017f, 0.085f}, 0.014f, BLACK_C, CLOTH);
    s.xf = Frame(DESK, {1, 0, 0}, DESK_UP, DESK_N);
    s.Box({0, 0.0f, -0.040f}, {0.93f, 0.185f, 0.032f}, 0.014f, DARK, PAINT);
    for (float x : SCREEN_X)
    {
        s.Box({x, 0.0f, -0.004f}, {SCREEN_W + 0.016f, SCREEN_H + 0.016f, 0.008f}, 0.006f, BLACK_C, GLOSS);
        for (int i = 0; i < 7; ++i) s.Box({x - 0.18f + 0.06f * i, -SCREEN_H - 0.030f, -0.004f}, {0.020f, 0.0075f, 0.006f}, 0.003f, {74, 78, 84, 255}, PAINT);
    }
    for (float x : {-0.2725f, 0.2725f, -0.845f, 0.845f}) for (int i = 0; i < 5; ++i)
    {
        const float y = 0.105f - 0.052f * i;
        s.Tube({x, y, -0.008f}, {x, y, 0.004f}, 0.0150f, 0.0140f, GREY, METAL, 14);
        const unsigned id = (unsigned)(x * 100.0f + 300.0f) + i;
        const Color key = i == 0 && x > 0.8f ? Color{255, 60, 46, 255} : (Hash01(id * 3u) < 0.55f ? Color{120, 200, 255, 255} : (Hash01(id * 5u) < 0.5f ? Color{96, 240, 150, 255} : Color{255, 196, 90, 255}));
        s.Tube({x, y, 0.004f}, {x, y, 0.0075f}, 0.0105f, 0.0098f, key, SHINES, 14, 0.75f);
    }
    s.xf = MatrixIdentity();
    // Consoles along the sides, with keys on them.
    for (float k : {-1.0f, 1.0f})
    {
        s.xf = Frame({k * 1.16f, -0.50f, -0.70f}, {c40, 0.0f, k * s40}, Vector3Normalize({k * 0.25f, 0.9f, -0.30f}), Vector3Normalize(Vector3CrossProduct({c40, 0.0f, k * s40}, Vector3Normalize({k * 0.25f, 0.9f, -0.30f}))));
        s.Box({0, 0, -0.03f}, {0.34f, 0.16f, 0.04f}, 0.014f, DARK, PAINT);
        for (int i = 0; i < 8; ++i) for (int j = 0; j < 4; ++j)
        {
            const unsigned id = (unsigned)(i * 11 + j * 5 + (k > 0 ? 100 : 0));
            const bool on = Hash01(id) < 0.22f;
            s.Box({-0.25f + 0.071f * i, 0.10f - 0.062f * j, 0.012f}, {0.026f, 0.021f, 0.006f}, 0.003f, on ? Color{110, 190, 245, 255} : Color{82, 86, 92, 255}, on ? SHINES : PAINT, 0.45f);
        }
        s.xf = MatrixIdentity();
    }
    // The hook the toy hangs on.
    s.Tube({HOOK.x, 0.66f, HOOK.z}, {HOOK.x, HOOK.y + 0.006f, HOOK.z}, 0.004f, 0.004f, GREY, METAL, 8);
    s.Ball(HOOK, {0.008f, 0.008f, 0.008f}, GREY, METAL, 6, 8);
    return s.Load();
}

// Seen from behind, the middle of the helmet at (0, 0, 0).
Mesh Astronaut(Color mark)
{
    Shape s;
    s.Ball({0, 0, 0}, {0.150f, 0.166f, 0.158f}, {232, 233, 235, 255}, GLOSS, 22, 32);
    s.Ball({0, 0.004f, -0.030f}, {0.146f, 0.128f, 0.150f}, {18, 20, 26, 255}, GLOSS, 20, 28);
    for (float k : {-1.0f, 1.0f})
    {
        s.Tube({k * 0.138f, -0.012f, 0.0f}, {k * 0.162f, -0.012f, 0.0f}, 0.044f, 0.036f, GREY, METAL, 20);
        s.Tube({k * 0.160f, -0.012f, 0.0f}, {k * 0.166f, -0.012f, 0.0f}, 0.020f, 0.018f, mark, PAINT, 16);
    }
    for (int i = 0; i < 30; ++i)        // a stripe from the forehead to the neck
    {
        const float a = 0.15f + 2.2f * i / 30.0f, b = 0.15f + 2.2f * (i + 1.02f) / 30.0f;
        auto on = [&](float q, float x) { return Vector3{x, 0.1675f * cosf(q), 0.1595f * sinf(q)}; };
        s.Quad(on(a, -0.014f), on(b, -0.014f), on(b, 0.014f), on(a, 0.014f), mark, PAINT);
    }
    s.Tube({0, -0.185f, 0.0f}, {0, -0.135f, 0.0f}, 0.128f, 0.120f, GREY, METAL, 28);
    s.Tube({0, -0.200f, 0.0f}, {0, -0.183f, 0.0f}, 0.142f, 0.140f, DARK, RUBBER, 28);
    s.Ball({0, -0.33f, 0.0f}, {0.265f, 0.155f, 0.150f}, {206, 208, 210, 255}, CLOTH, 14, 24);
    for (float k : {-1.0f, 1.0f})
    {
        s.Ball({k * 0.225f, -0.37f, -0.02f}, {0.088f, 0.115f, 0.100f}, {206, 208, 210, 255}, CLOTH);
        s.Tube({k * 0.10f, -0.20f, 0.075f}, {k * 0.13f, -0.44f, 0.150f}, 0.021f, 0.021f, DARK, CLOTH, 8);
    }
    // The seat behind.
    s.Box({0, -0.42f, 0.175f}, {0.190f, 0.200f, 0.035f}, 0.022f, {58, 62, 68, 255}, CLOTH);
    return s.Load();
}


Mesh Glass()        // the three screens, each with its third of the texture
{
    Shape s;
    s.xf = Frame(DESK, {1, 0, 0}, DESK_UP, DESK_N);
    for (int i = 0; i < 3; ++i)
    {
        const float x = SCREEN_X[i], u0 = i / 3.0f, u1 = (i + 1) / 3.0f, z = 0.0046f;
        const Vector3 n = {0, 0, 1};
        auto at = [&](float a, float b) { s.Corner({x + (2.0f * a - 1.0f) * SCREEN_W, (2.0f * b - 1.0f) * SCREEN_H, z}, n, WHITE, LerpF(u0, u1, a), b); };
        at(0, 0); at(1, 0); at(1, 1); at(0, 0); at(1, 1); at(0, 1);
    }
    return s.Load();
}

// ------------------------------------------------------------------ what moves
Shader g_sh{};
Material g_mat{};
Mesh g_cabin{}, g_crew[2]{}, g_toy{}, g_glass{}, g_string{}, g_fire{};
RenderTexture2D g_live{};
bool g_tried = false, g_ok = false;
int g_loc[11];

float g_yaw = 0.0f, g_pitch = 0.0f, g_yawGoal = 0.0f, g_pitchGoal = 0.0f;
Vector3 g_at = {HOOK.x, HOOK.y - STRING, HOOK.z}, g_speed = {}, g_up = {0, 1, 0};       // the toy
float g_twist = 0.0f, g_twistSpeed = 0.0f;
Vector3 g_pull = {0, -1, 0};        // what pulls at everything in here, in g, as felt by the crew
Vector3 g_lean[2] = {}, g_leanSpeed[2] = {};

bool Ready()
{
    if (g_tried) return g_ok;
    g_tried = true;
    g_sh = LoadShaderFromMemory(CABIN_VS, CABIN_FS);
    if (!IsShaderValid(g_sh) || g_sh.id == rlGetShaderIdDefault()) { TraceLog(LOG_ERROR, "COCKPIT: shader did not build"); return false; }
    static const char *NAMES[11] = {"sunDir", "sunCol", "skyCol", "groundCol", "up", "glow", "lamps", "screens", "live", "time", "flow"};
    for (int i = 0; i < 11; ++i) g_loc[i] = GetShaderLocation(g_sh, NAMES[i]);
    g_mat = LoadMaterialDefault();
    g_mat.shader = g_sh;
    g_cabin = Cabin();
    g_crew[0] = Astronaut({60, 120, 214, 255}); g_crew[1] = Astronaut(ORANGE_C);
    g_toy = Axolotl();
    g_glass = Glass();
    { Shape s; s.Tube({0, 0, 0}, {0, 1, 0}, 0.0014f, 0.0014f, {226, 222, 210, 255}, CLOTH, 6); g_string = s.Load(); }
    { Shape s; const float z = -2.2f; auto at = [&](float x, float y) { s.Corner({x * 4.0f, y * 2.6f, z}, {0, 0, 1}, WHITE, x, y); }; at(-1, -1); at(1, -1); at(1, 1); at(-1, -1); at(1, 1); at(-1, 1); g_fire = s.Load(); }
    g_live = LoadRenderTexture(2304, 432);
    GenTextureMipmaps(&g_live.texture);
    SetTextureFilter(g_live.texture, TEXTURE_FILTER_TRILINEAR);
    return g_ok = true;
}

struct Seat { Vector3 up, right; };         // the cabin in the world: ahead is always away from the usual camera
Seat Sits(float pitch) { return {{sinf(pitch), cosf(pitch), 0.0f}, {cosf(pitch), -sinf(pitch), 0.0f}}; }
Vector3 Inside(const Seat &q, Vector3 w) { return {Vector3DotProduct(w, q.right), Vector3DotProduct(w, q.up), w.z}; }
float PitchOf(const Simulation &s) { return s.separated ? s.shipPitch : s.boosterRotation; }

// What the crew feels, in the world: g and where it pulls.
Vector3 Felt(const Simulation &s)
{
    const float here = s.gravity / 9.81f;
    const bool stands = !s.launched || s.shipCaught || s.shipSplashed || s.orbit == ORB_SURFACE;
    if (stands) return {0.0f, -here, 0.0f};
    const float pitch = PitchOf(s), thr = s.separated ? s.shipThrottleActual : s.boosterThrottle, g = ClampF(s.separated ? s.shipG : s.boosterG, 0.0f, 7.0f);
    const Vector3 back = {-sinf(pitch) * g, -cosf(pitch) * g, 0.0f};
    const bool orbit = s.orbit != ORB_NONE;
    const Vector3 v = {orbit ? (float)s.orbVt : (s.separated ? s.shipVX : s.boosterVX), orbit ? (float)s.orbVr : (s.separated ? s.shipVelocity : s.stackVelocity), 0.0f};
    const float speed = Vector3Length(v), burn = Smooth01(thr / 0.12f);
    const Vector3 brake = speed > 1.0f ? Vector3Scale(v, g / speed) : Vector3{0, -g, 0};       // falling through air: it is thrown forward
    return Vector3Lerp(brake, back, burn);
}
} // namespace

namespace cockpit
{
void Eyes(Camera3D &c, float x, float y, float pitch, float bank)
{
    const Seat q = Sits(pitch);
    const Vector3 right = Vector3RotateByAxisAngle(q.right, q.up, bank), ahead = Vector3RotateByAxisAngle({0, 0, -1}, q.up, bank);        // leaning over in a turn
    const Vector3 middle = {x, y + SHIP_HEIGHT * 0.5f, 0.0f};
    c.position = Vector3Add(middle, Vector3Add(Vector3Scale(q.up, 4.35f), Vector3Scale(ahead, 0.98f)));
    const Vector3 flat = Vector3Add(Vector3Scale(ahead, cosf(g_yaw)), Vector3Scale(right, sinf(g_yaw)));
    const Vector3 look = Vector3Add(Vector3Scale(flat, cosf(g_pitch)), Vector3Scale(q.up, sinf(g_pitch)));
    c.target = Vector3Add(c.position, Vector3Scale(look, 10.0f));
    c.up = q.up;
    c.fovy = 62.0f;
    c.projection = CAMERA_PERSPECTIVE;
}

void Turn(Vector2 by, bool back, float dt)
{
    g_yawGoal = ClampF(g_yawGoal + by.x, -1.15f, 1.15f);
    g_pitchGoal = ClampF(g_pitchGoal - by.y, -0.55f, 0.60f);
    if (back) g_yawGoal = g_pitchGoal = 0.0f;
    const float k = SmoothAlpha(11.0f, dt);
    g_yaw = LerpF(g_yaw, g_yawGoal, k); g_pitch = LerpF(g_pitch, g_pitchGoal, k);
}

void Step(const Simulation &s, float shake, float dt)
{
    if (dt <= 0.0f || s.paused) return;
    dt = std::min(dt, 0.05f);
    const Vector3 want = Inside(Sits(PitchOf(s)), Felt(s));
    g_pull = Vector3Lerp(g_pull, want, SmoothAlpha(9.0f, dt));
    const float t = (float)GetTime();
    const int N = 6;
    const float h = dt / N;
    for (int i = 0; i < N; ++i)
    {
        // A soft toy in cabin air. Everything is a little slower than it would be: it reads better.
        Vector3 a = Vector3Scale(g_pull, 3.6f);
        const float w = 1.5f * shake;
        a = Vector3Add(a, {w * sinf(t * 31.0f + i), 0.6f * w * sinf(t * 43.0f + 1.0f), w * sinf(t * 37.0f + 2.0f)});
        a = Vector3Add(a, {0.010f * sinf(t * 0.7f), 0.012f * sinf(t * 0.9f + 1.0f), 0.010f * sinf(t * 0.5f + 2.0f)});      // the ventilation
        g_speed = Vector3Add(g_speed, Vector3Scale(a, h));
        g_speed = Vector3Scale(g_speed, 1.0f - 0.55f * h);
        g_at = Vector3Add(g_at, Vector3Scale(g_speed, h));
        const Vector3 out = Vector3Subtract(g_at, HOOK);
        const float far = Vector3Length(out);
        if (far > STRING)
        {
            const Vector3 n = Vector3Scale(out, 1.0f / far);
            const float away = Vector3DotProduct(g_speed, n);
            g_at = Vector3Add(HOOK, Vector3Scale(n, STRING));
            if (away > 0.0f) g_speed = Vector3Subtract(g_speed, Vector3Scale(n, away * 1.15f));
        }
        if (g_at.z < -1.13f) { g_at.z = -1.13f; g_speed.z = 0.3f * fabsf(g_speed.z); }          // the window
        if (g_at.y > 0.60f) { g_at.y = 0.60f; g_speed.y = -0.3f * fabsf(g_speed.y); }
    }
    const Vector3 line = Vector3Subtract(HOOK, g_at);
    const float tight = Smooth01((Vector3Length(line) / STRING - 0.93f) / 0.06f), heavy = Smooth01(Vector3Length(g_pull) / 0.12f);
    Vector3 to = Vector3Normalize(Vector3Lerp(Vector3Normalize({0.30f * sinf(t * 0.31f), 1.0f, 0.25f * sinf(t * 0.23f + 1.0f)}), Vector3Normalize(line), std::max(tight * 0.6f, heavy * tight)));
    g_up = Vector3Normalize(Vector3Lerp(g_up, to, SmoothAlpha(3.0f + 9.0f * heavy, dt)));
    g_twistSpeed += (-(heavy * 5.0f + 0.05f) * g_twist - 0.5f * g_twistSpeed + 0.10f * sinf(t * 0.37f) + 2.5f * shake * sinf(t * 5.1f)) * dt;
    g_twist += g_twistSpeed * dt;

    // The heads: pushed aside by the load, and they nod when everything shakes.
    for (int k = 0; k < 2; ++k)
    {
        const Vector3 goal = {-0.07f * g_pull.x, -0.010f * (-g_pull.y - 1.0f), 0.06f * sinf(t * (0.33f + 0.1f * k) + 2.0f * k) * sinf(t * 0.21f + k)};
        const float j = 1.6f * shake;
        Vector3 &x = g_lean[k], &v = g_leanSpeed[k];
        v = Vector3Add(v, Vector3Scale(Vector3Subtract(Vector3Scale(Vector3Subtract(goal, x), 60.0f), Vector3Scale(v, 9.0f)), dt));
        v = Vector3Add(v, {j * dt * 9.0f * sinf(t * 47.0f + 3.0f * k), j * dt * 1.6f * sinf(t * 61.0f + 2.0f * k), 0.0f});
        x = Vector3Add(x, Vector3Scale(v, dt));
    }
}

void Screens(const Simulation &s)
{
    if (!Ready()) return;
    rlDrawRenderBatchActive();
    BeginTextureMode(g_live);
    ClearBackground({3, 7, 11, 255});
    DrawCockpitScreens(s, 768, 432);
    EndTextureMode();
    GenTextureMipmaps(&g_live.texture);         // they are looked at from some way off
}

void Draw(const Simulation &s, const Camera3D &world, float shake)
{
    if (!Ready()) return;
    const SceneEnv &e = render::Env();
    const Seat q = Sits(PitchOf(s));
    const float t = (float)GetTime();

    // Everything in here shivers a little as well.
    Camera3D c = world;
    const float k = 0.0030f * shake;
    c.position = {k * sinf(t * 53.0f), k * sinf(t * 67.0f + 1.0f) - 0.006f * ClampF(-g_pull.y - 1.0f, -1.0f, 4.0f), 0.4f * k * sinf(t * 41.0f)};
    c.target = Vector3Add(c.position, {sinf(g_yaw) * cosf(g_pitch) + 0.8f * k * sinf(t * 47.0f + 2.0f), sinf(g_pitch) + 0.8f * k * sinf(t * 59.0f), -cosf(g_yaw) * cosf(g_pitch)});
    c.up = {0.7f * k * sinf(t * 37.0f), 1, 0};

    const ShipPlace way = PlaceOf(s), upright = way.Leaning(-2.0f * way.lean);
    const float bank = s.shipBank + s.shipOut.bank;
    const Vector3 sun = Vector3RotateByAxisAngle(Inside(q, upright.Tip(way.Back(Vector3Normalize(e.sunDir)))), {0, 1, 0}, -bank), up = Vector3RotateByAxisAngle(Inside(q, upright.Tip({0, 1, 0})), {0, 1, 0}, -bank);
    const float hot = s.separated && !s.shipCrashed ? s.shipHeat : 0.0f, flicker = 0.85f + 0.10f * sinf(t * 23.0f) + 0.05f * sinf(t * 57.0f + 1.0f);
    const Vector3 glow = Vector3Scale({3.4f, 1.15f, 0.42f}, hot * flicker);
    const float lamps = LerpF(0.40f, 0.17f, e.night) - (e.space ? 0.04f : 0.0f), screens = LerpF(0.35f, 0.28f, e.night);
    const Vector3 lightCol = e.sunCol, sky = Vector3Scale(e.ambUp, 1.7f), ground = Vector3Scale(e.ambDown, 1.7f);
    SetShaderValue(g_sh, g_loc[0], &sun, SHADER_UNIFORM_VEC3);
    SetShaderValue(g_sh, g_loc[1], &lightCol, SHADER_UNIFORM_VEC3);
    SetShaderValue(g_sh, g_loc[2], &sky, SHADER_UNIFORM_VEC3);
    SetShaderValue(g_sh, g_loc[3], &ground, SHADER_UNIFORM_VEC3);
    SetShaderValue(g_sh, g_loc[4], &up, SHADER_UNIFORM_VEC3);
    SetShaderValue(g_sh, g_loc[5], &glow, SHADER_UNIFORM_VEC3);
    SetShaderValue(g_sh, g_loc[6], &lamps, SHADER_UNIFORM_FLOAT);
    SetShaderValue(g_sh, g_loc[7], &screens, SHADER_UNIFORM_FLOAT);
    auto live = [&](float on) { SetShaderValue(g_sh, g_loc[8], &on, SHADER_UNIFORM_FLOAT); };

    // Only the depth is wiped: the world stays in the windows.
    rlDrawRenderBatchActive();
    rlColorMask(false, false, false, false);
    rlEnableDepthMask();
    rlClearScreenBuffers();
    rlColorMask(true, true, true, true);
    render::Indoors(c, 0.05f, 12.0f);
    BeginMode3DEx(c, 0.05f, 12.0f);
    rlDisableBackfaceCulling();
    if (hot > 0.02f)
    {
        const Vector3 v = s.orbit != ORB_NONE ? Vector3{(float)s.orbVt, (float)s.orbVr, 0.0f} : Vector3{s.shipVX, s.shipVelocity, 0.0f}, past = Vector3Normalize(Vector3Negate(Inside(q, v)));
        const Vector4 flow = {past.x, past.y, 1.5f * Smooth01(hot / 0.8f) * flicker, 0.0f};
        const float now = fmodf(t, 1000.0f);
        SetShaderValue(g_sh, g_loc[9], &now, SHADER_UNIFORM_FLOAT);
        SetShaderValue(g_sh, g_loc[10], &flow, SHADER_UNIFORM_VEC4);
        live(2.0f);
        rlDisableDepthMask();
        BeginBlendMode(BLEND_ADDITIVE);
        DrawMesh(g_fire, g_mat, MatrixIdentity());
        EndBlendMode();
        rlEnableDepthMask();
    }
    live(0.0f);
    DrawMesh(g_cabin, g_mat, MatrixIdentity());
    for (int i = 0; i < 2; ++i)
    {
        const Vector3 &l = g_lean[i];
        const Matrix m = MatrixMultiply(MatrixMultiply(MatrixRotateY((i ? 0.22f : -0.22f) + 3.0f * l.z), MatrixRotateZ(l.x)), MatrixTranslate((i ? 0.885f : -0.885f) - 0.10f * l.x, -0.40f + l.y, -0.80f));
        DrawMesh(g_crew[i], g_mat, m);
    }
    {
        const Vector3 right = Vector3Normalize(Vector3CrossProduct(g_up, {sinf(g_twist), 0.0f, cosf(g_twist)})), front = Vector3CrossProduct(right, g_up);
        DrawMesh(g_toy, g_mat, Frame(g_at, right, g_up, front));
        // The string; it bulges when nothing pulls at it.
        const float len = Vector3Distance(HOOK, g_at), slack = sqrtf(std::max(STRING * STRING - len * len, 0.0f)) * 0.42f;
        const Vector3 side = {0.75f, 0.0f, 0.66f};
        Vector3 a = g_at;
        for (int i = 1; i <= 12; ++i)
        {
            const float u = i / 12.0f, b = slack * sinf(u * MY_PI) + 0.35f * slack * sinf(u * 2.0f * MY_PI);
            const Vector3 z = Vector3Add(Vector3Lerp(g_at, HOOK, u), Vector3Scale(side, b)), d = Vector3Subtract(z, a);
            const float l = std::max(Vector3Length(d), 1e-4f);
            const Vector3 y = Vector3Scale(d, 1.0f / l), x = Vector3Normalize(Vector3CrossProduct(y, {0.0f, 0.05f, 1.0f}));
            Matrix m = Frame(a, x, y, Vector3CrossProduct(x, y));
            m.m4 *= l * 1.03f; m.m5 *= l * 1.03f; m.m6 *= l * 1.03f;
            DrawMesh(g_string, g_mat, m);
            a = z;
        }
    }
    live(1.0f);
    g_mat.maps[MATERIAL_MAP_DIFFUSE].texture = g_live.texture;
    DrawMesh(g_glass, g_mat, MatrixIdentity());
    rlEnableBackfaceCulling();
    EndMode3D();
}

void Unload()
{
    if (!g_ok) return;
    for (Mesh *m : {&g_cabin, &g_crew[0], &g_crew[1], &g_toy, &g_glass, &g_string, &g_fire}) UnloadMesh(*m);
    UnloadRenderTexture(g_live);
    UnloadShader(g_sh);
    MemFree(g_mat.maps);
    g_ok = false;
}
} // namespace cockpit
