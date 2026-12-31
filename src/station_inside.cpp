// The rooms of the space station from within (see station.h), in metres. The world outside has been drawn already;
// this goes over it with a fresh depth buffer, and leaves it to be seen where the windows are.

#include "station.h"
#include "cabin_shapes.h"
#include "pad.h"
#include "renderer.h"
#include "ui.h"
#include "util.h"
#include "raymath.h"
#include "rlgl.h"

using namespace cabin;

namespace station
{
void UnloadOutside();
namespace
{
const char *ROOM_VS = R"(#version 330
in vec3 vertexPosition; in vec3 vertexNormal; in vec2 vertexTexCoord; in vec4 vertexColor;
uniform mat4 mvp, matModel;
out vec3 at, nrm, own; out vec2 uv; out vec4 col;
void main()
{
    at = (matModel * vec4(vertexPosition, 1.0)).xyz; own = vertexPosition;
    nrm = mat3(matModel) * vertexNormal;
    uv = vertexTexCoord; col = vertexColor;
    gl_Position = mvp * vec4(vertexPosition, 1.0);
}
)";
const char *ROOM_FS = R"(#version 330
in vec3 at, nrm, own; in vec2 uv; in vec4 col;
out vec4 finalColor;
const int TUBES = 12, PANES = 9;
uniform vec3 eye, sunDir, sunCol, skyCol, groundCol;
uniform vec4 tube[TUBES];       // the middle of a lamp, and half its length along z
uniform vec3 shine[TUBES];
uniform vec2 zone[TUBES];       // it lights the rooms between these two z
uniform vec3 paneC[PANES], paneN[PANES], paneU[PANES];
uniform vec3 paneH[PANES];      // half width, half height, roundness of the corners
uniform float bright, time;

float hash(vec3 p) { p = fract(p * 0.3183099 + 0.1); p *= 17.0; return fract(p.x * p.y * p.z * (p.x + p.y + p.z)); }
float noise(vec3 x)
{
    vec3 i = floor(x), f = fract(x); f = f * f * (3.0 - 2.0 * f);
    return mix(mix(mix(hash(i), hash(i + vec3(1,0,0)), f.x), mix(hash(i + vec3(0,1,0)), hash(i + vec3(1,1,0)), f.x), f.y),
               mix(mix(hash(i + vec3(0,0,1)), hash(i + vec3(1,0,1)), f.x), mix(hash(i + vec3(0,1,1)), hash(i + vec3(1,1,1)), f.x), f.y), f.z);
}
float within(vec2 z, float p, float soft) { return smoothstep(z.x - soft, z.x, p) * smoothstep(z.y + soft, z.y, p); }
// Which rooms daylight from a window gets into.
float reach(int i, vec3 p) { return within(i < 7 ? vec2(-9.6, -3.4) : (i == 7 ? vec2(-16.7, -11.0) : vec2(2.6, 8.9)), p.z, 0.8); }

float pane(int i, vec3 p, vec3 d, float soft)
{
    float k = dot(d, paneN[i]);
    if (k > -1e-3) return 0.0;
    float t = dot(paneC[i] - p, paneN[i]) / k;
    if (t < 0.0) return 0.0;
    vec3 q = p + d * t - paneC[i];
    float r = paneH[i].z;
    vec2 a = vec2(dot(q, paneU[i]), dot(q, cross(paneN[i], paneU[i]))), e = abs(a) - paneH[i].xy + r;
    float s = length(max(e, 0.0)) + min(max(e.x, e.y), 0.0) - r;
    float open = smoothstep(soft, -soft, s);
    if (i < 7 && p.x < 1.1)         // into the laboratory only through the opening of the cupola
    {
        vec2 o = abs((p + d * ((1.12 - p.x) / max(d.x, 1e-3))).yz - vec2(0.0, -6.6)) - 0.78;
        open *= smoothstep(soft, -soft, max(o.x, o.y));
    }
    return open;
}
float outside(vec3 p, vec3 d, float soft)
{
    float s = 0.0;
    for (int i = 0; i < PANES; i++) { float z = reach(i, p); if (z > 0.0) s = max(s, z * pane(i, p, d, soft)); }
    return s;
}
vec3 sky(vec3 d) { return mix(groundCol, skyCol, smoothstep(-0.35, 0.45, d.y)); }

void main()
{
    vec3 V = normalize(eye - at), n = normalize(nrm);
    if (dot(n, V) < 0.0) n = -n;
    vec3 r = reflect(-V, n);
    float rim = pow(1.0 - max(dot(n, V), 0.0), 5.0);

    // uv.x: 0 paint, 1 cloth, 2 metal, 3 glossy, 4 shines by itself, 5 rubber, 6 leaves, 7 water
    int kind = int(uv.x + 0.5);
    vec3 albedo = pow(col.rgb, vec3(2.2));
    if (kind == 4) { finalColor = vec4(albedo * uv.y * bright, 1.0); return; }
    if (kind == 0) albedo *= 0.97 + 0.06 * noise(own * 23.0);
    if (kind == 1) albedo *= 0.88 + 0.24 * noise(own * vec3(420.0, 420.0, 420.0));
    if (kind == 5) albedo *= 0.85 + 0.30 * noise(own * 120.0);
    if (kind == 6) albedo *= 0.70 + 0.60 * noise(own * 34.0);

    float wrap = kind == 6 ? 1.0 : (kind == 1 ? 0.35 : 0.12), gloss = kind == 3 || kind == 7 ? 0.9 : (kind == 2 ? 0.45 : (kind == 0 ? 0.13 : 0.0));
    vec3 sum = vec3(0.0), spec = vec3(0.0);
    for (int i = 0; i < TUBES; i++)
    {
        float on = within(zone[i], at.z, 1.0);
        if (on <= 0.0 || tube[i].w < 0.0) continue;
        vec3 q = vec3(tube[i].xy, clamp(at.z, tube[i].z - tube[i].w, tube[i].z + tube[i].w)), to = q - at;
        float d2 = dot(to, to);
        to /= sqrt(d2);
        sum += on * shine[i] * (1.15 * max((dot(n, to) + wrap) / (1.0 + wrap), 0.0) / (0.95 + d2) + 0.17 + 0.05 * n.y);
        if (gloss > 0.0)
        {
            // The part of the lamp that a mirror here would show best.
            float along = clamp(at.z + r.z * length(q - at), tube[i].z - tube[i].w, tube[i].z + tube[i].w);
            vec3 h = normalize(vec3(tube[i].xy, along) - at);
            spec += on * shine[i] * pow(max(dot(r, h), 0.0), kind == 3 || kind == 7 ? 260.0 : (kind == 2 ? 46.0 : 22.0)) * (kind == 3 || kind == 7 ? 5.0 : 1.1);
        }
    }
    // Daylight out of the windows, each like a lamp of its size.
    for (int i = 0; i < PANES; i++)
    {
        float z = reach(i, at);
        if (z <= 0.0) continue;
        vec3 to = paneC[i] - at;
        float d2 = dot(to, to);
        to /= sqrt(d2);
        sum += z * sky(-paneN[i]) * max((dot(n, to) + wrap) / (1.0 + wrap), 0.0) * max(dot(-to, paneN[i]), 0.0) * 4.0 * paneH[i].x * paneH[i].y / (3.14159 * d2 + 1.0);
    }
    float sun = dot(n, sunDir) > 0.0 || kind == 6 ? outside(at + n * 0.01, sunDir, 0.02) : 0.0;
    sum += 0.60 * sunCol * sun * (kind == 6 ? 0.35 + 0.65 * abs(dot(n, sunDir)) : max(dot(n, sunDir), 0.0));

    vec3 c = albedo * sum;
    if (gloss > 0.0)
    {
        float f = gloss * mix(kind == 2 ? 0.45 : 0.05, 1.0, rim);
        vec3 tint = kind == 2 ? albedo * 1.7 : vec3(1.0);
        c += tint * f * (spec + sky(r) * outside(at + n * 0.01, r, 0.06) + 0.10 * sum);
        c += sunCol * sun * pow(max(dot(r, sunDir), 0.0), kind == 3 || kind == 7 ? 260.0 : 36.0) * gloss;
    }
    if (kind == 1) c += albedo * sum * 0.25 * pow(1.0 - max(dot(n, V), 0.0), 2.0);
    if (kind == 7)      // clear, so what is behind it shines through, upside down
    {
        float up_ = 0.5 - 0.5 * n.y;
        c = c * 0.35 + sum * mix(vec3(0.26, 0.36, 0.42), vec3(0.74, 0.90, 0.98), smoothstep(0.15, 0.95, up_)) * (0.55 + 0.6 * rim) + (0.10 + 0.55 * rim) * vec3(0.62, 0.86, 1.0);
    }
    finalColor = vec4(c, 1.0);
}
)";

// ------------------------------------------------------------------ light
struct Lamp { Vector4 at; Vector3 col; Vector2 zone; };
const int TUBES_ = 12, PANES_ = 9;
const Lamp LAMPS[TUBES_] = {
    {{-0.92f, 1.02f, 0.0f, 1.0f}, {0.84f, 0.80f, 0.79f}, {-1.5f, 1.5f}},
    {{0.92f, 1.02f, 0.0f, 1.0f}, {0.84f, 0.80f, 0.79f}, {-1.5f, 1.5f}},
    {{-0.88f, 0.92f, -6.1f, 3.7f}, {0.70f, 0.77f, 0.84f}, {-10.3f, -2.1f}},
    {{0.88f, 0.92f, -4.0f, 1.6f}, {0.70f, 0.77f, 0.84f}, {-10.3f, -2.1f}},
    {{0.88f, 0.92f, -8.9f, 1.0f}, {0.70f, 0.77f, 0.84f}, {-10.3f, -2.1f}},
    {{-1.05f, 0.36f, -13.8f, 2.4f}, {0.80f, 0.30f, 0.66f}, {-16.7f, -11.2f}},
    {{1.05f, 0.36f, -13.8f, 2.4f}, {0.80f, 0.30f, 0.66f}, {-16.7f, -11.2f}},
    {{0.0f, 1.12f, -13.8f, 2.2f}, {0.62f, 0.58f, 0.50f}, {-16.7f, -11.2f}},
    {{0.0f, 0.90f, 5.6f, 2.8f}, {1.10f, 1.01f, 0.88f}, {2.2f, 8.9f}},
    {{0.75f, 0.35f, 7.6f, 0.2f}, {0.44f, 0.36f, 0.27f}, {2.2f, 8.9f}},
    {{0.0f, -3.20f, 0.0f, 0.3f}, {0.14f, 0.52f, 0.32f}, {-0.9f, 0.9f}},
    {{0.0f, -2.05f, 0.55f, 0.05f}, {0.42f, 0.44f, 0.46f}, {-0.7f, 0.7f}},
};
const float CUP_X0 = 1.86f, CUP_X1 = 2.74f, CUP_R0 = 1.06f, CUP_R1 = 0.80f, CUP_Z = -6.6f;
struct PaneAt { Vector3 c, n, u, h; };
PaneAt g_panes[PANES_];
void PlacePanes()
{
    for (int i = 0; i < 6; ++i)
    {
        const float a = (i + 0.5f) * MY_PI / 3.0f, cc = 0.8660f, r = 0.5f * (CUP_R0 + CUP_R1) * cc;
        const Vector3 out = {0.0f, sinf(a), cosf(a)}, across = {0.0f, cosf(a), -sinf(a)};
        const Vector3 n = Vector3Negate(Vector3Normalize({(CUP_R0 - CUP_R1) * cc, (CUP_X1 - CUP_X0) * out.y, (CUP_X1 - CUP_X0) * out.z}));
        g_panes[i] = {{0.5f * (CUP_X0 + CUP_X1), r * out.y, CUP_Z + r * out.z}, n, across, {0.40f, 0.37f, 0.08f}};
    }
    g_panes[6] = {{CUP_X1 + 0.03f, 0.0f, CUP_Z}, {-1, 0, 0}, {0, 0, 1}, {0.56f, 0.56f, 0.56f}};
    g_panes[7] = {{0.0f, 0.10f, -16.62f}, {0, 0, 1}, {1, 0, 0}, {0.98f, 0.70f, 0.24f}};
    g_panes[8] = {{1.13f, 0.18f, 5.0f}, {-1, 0, 0}, {0, 0, 1}, {0.38f, 0.38f, 0.38f}};
}

// ------------------------------------------------------------------ shapes
const Color CREAM = {224, 225, 227, 255}, FROST = {212, 218, 224, 255}, BLUE_C = {66, 124, 216, 255}, SKYB = {120, 190, 255, 255}, MINT = {110, 240, 170, 255}, AMBER_C = {255, 190, 90, 255},
            LEAF_A = {70, 150, 52, 255}, LEAF_B = {104, 178, 60, 255}, LEAF_C = {46, 116, 58, 255}, REDC = {214, 44, 32, 255}, NAVY = {36, 52, 92, 255}, WOOD_C = {190, 156, 124, 255};

// Letters of 5 x 7 dots.
void Sign(Shape &s, const char *text, float dot, Color c, Kind k, float v = 1.0f)
{
    struct Glyph { char c; unsigned char row[7]; };
    static const Glyph FONT[] = {
        {'A', {14, 17, 17, 31, 17, 17, 17}}, {'B', {30, 17, 17, 30, 17, 17, 30}}, {'C', {14, 17, 16, 16, 16, 17, 14}}, {'D', {30, 17, 17, 17, 17, 17, 30}}, {'E', {31, 16, 16, 30, 16, 16, 31}},
        {'G', {14, 17, 16, 23, 17, 17, 15}}, {'H', {17, 17, 17, 31, 17, 17, 17}}, {'I', {14, 4, 4, 4, 4, 4, 14}}, {'L', {16, 16, 16, 16, 16, 16, 31}}, {'M', {17, 27, 21, 21, 17, 17, 17}},
        {'N', {17, 25, 21, 19, 17, 17, 17}}, {'O', {14, 17, 17, 17, 17, 17, 14}}, {'P', {30, 17, 17, 30, 16, 16, 16}}, {'R', {30, 17, 17, 30, 20, 18, 17}}, {'S', {15, 16, 16, 14, 1, 1, 30}},
        {'T', {31, 4, 4, 4, 4, 4, 4}}, {'U', {17, 17, 17, 17, 17, 17, 14}}, {'X', {17, 17, 10, 4, 10, 17, 17}}, {'Z', {31, 1, 2, 4, 8, 16, 31}}, {'<', {2, 4, 8, 31, 8, 4, 2}}, {'>', {8, 4, 2, 31, 2, 4, 8}}, {'v', {4, 4, 4, 21, 14, 4, 0}}, {'1', {4, 12, 4, 4, 4, 4, 14}}};
    const float w = 6.0f * dot * (float)strlen(text) - dot;
    float x = -0.5f * w;
    for (const char *p = text; *p; ++p, x += 6.0f * dot)
        for (const Glyph &g : FONT) if (g.c == *p)
            for (int j = 0; j < 7; ++j) for (int i = 0; i < 5; ++i)
                if (g.row[j] >> (4 - i) & 1) s.Quad({x + i * dot, (2.5f - j) * dot, 0}, {x + (i + 1) * dot, (2.5f - j) * dot, 0}, {x + (i + 1) * dot, (3.5f - j) * dot, 0}, {x + i * dot, (3.5f - j) * dot, 0}, c, k, v);
}
Matrix Put(Vector3 local, Matrix place) { return MatrixMultiply(MatrixTranslate(local.x, local.y, local.z), place); }

// A computer with something on its screen, facing +z.
void Laptop(Shape &s, Matrix place, unsigned seed, float w = 0.19f, float h = 0.12f)
{
    s.xf = place;
    s.Box({0, 0, 0}, {w, h, 0.012f}, 0.008f, {34, 36, 42, 255}, PAINT);
    s.Quad({-w + 0.014f, -h + 0.014f, 0.0127f}, {w - 0.014f, -h + 0.014f, 0.0127f}, {w - 0.014f, h - 0.014f, 0.0127f}, {-w + 0.014f, h - 0.014f, 0.0127f}, {10, 26, 48, 255}, SHINES, 1.1f);
    for (int j = 0; j < 7; ++j)
    {
        const float y = h - 0.034f - 0.026f * j, l = 0.05f + 0.22f * Hash01(seed + j * 3u), x = -w + 0.028f;
        if (y < -h + 0.02f) break;
        const Color c = Hash01(seed + j * 5u + 1u) < 0.6f ? SKYB : (Hash01(seed + j * 7u) < 0.5f ? MINT : AMBER_C);
        s.Quad({x, y, 0.0134f}, {x + l, y, 0.0134f}, {x + l, y + 0.010f, 0.0134f}, {x, y + 0.010f, 0.0134f}, c, SHINES, 0.75f);
    }
    s.Box({0, -h - 0.045f, 0.045f}, {w, 0.006f, 0.055f}, 0.005f, {40, 42, 48, 255}, PAINT);
    s.Tube({0, -h - 0.05f, 0.03f}, {0, -h - 0.10f, -0.05f}, 0.010f, 0.010f, GREY, METAL, 8);
}

// One wall full of racks. Local: x along the module, y across the wall, z into the room; len by h.
void Racks(Shape &s, Matrix wall, float len, float h, unsigned seed, bool home)
{
    const int n = std::max(1, (int)(len / 0.98f + 0.5f));
    s.xf = wall;            // nothing of outside may show between them
    s.Quad({-len * 0.5f - 0.05f, -h * 0.5f - 0.12f, -0.055f}, {len * 0.5f + 0.05f, -h * 0.5f - 0.12f, -0.055f}, {len * 0.5f + 0.05f, h * 0.5f + 0.12f, -0.055f}, {-len * 0.5f - 0.05f, h * 0.5f + 0.12f, -0.055f}, {40, 42, 48, 255}, PAINT);
    const float w = len / n, hh = h * 0.5f;
    for (int i = 0; i < n; ++i)
    {
        const Matrix at = Put({-len * 0.5f + w * (i + 0.5f), 0, 0}, wall);
        const unsigned id = seed + i * 31u;
        const float roll = Hash01(id);
        auto rnd = [&](int k) { return Hash01(id * 7u + (unsigned)k * 13u + 5u); };
        s.xf = at;
        const Color base = home ? (i % 2 ? Color{228, 218, 200, 255} : Color{216, 206, 190, 255}) : (i % 2 ? FROST : CREAM);
        s.Box({0, 0, -0.05f}, {w * 0.5f - 0.012f, hh - 0.012f, 0.05f}, 0.018f, base, PAINT);
        if (roll < 0.34f)                   // drawers
        {
            const int rows = 5;
            for (int j = 0; j < rows; ++j) for (int k = 0; k < 2; ++k)
            {
                const float y = -hh + h * (j + 0.5f) / rows, x = (k - 0.5f) * w * 0.47f;
                s.Box({x, y, 0.004f}, {w * 0.222f, h / rows * 0.43f, 0.012f}, 0.007f, rnd(j * 2 + k) < 0.16f ? Color{198, 206, 216, 255} : base, PAINT);
                s.Box({x, y + h / rows * 0.22f, 0.022f}, {0.050f, 0.008f, 0.007f}, 0.004f, DARK, RUBBER);
                if (rnd(j * 2 + k + 20) < 0.4f) s.Box({x - w * 0.12f, y - h / rows * 0.2f, 0.0165f}, {0.030f, 0.012f, 0.0012f}, 0.001f, rnd(j + k * 5 + 40) < 0.5f ? BLUE_C : AMBER_C, PAINT);
            }
        }
        else if (roll < 0.72f)              // experiments
        {
            s.Box({0, 0.02f, 0.006f}, {w * 0.44f, hh * 0.86f, 0.016f}, 0.010f, {92, 98, 110, 255}, PAINT);
            float y = hh * 0.74f;
            for (int j = 0; y > -hh * 0.72f; ++j)
            {
                const float part = 0.09f + 0.10f * rnd(j + 60);
                y -= part;
                const Color face = rnd(j + 70) < 0.5f ? Color{116, 124, 138, 255} : (rnd(j + 71) < 0.5f ? Color{206, 210, 214, 255} : Color{76, 84, 98, 255});
                s.Box({0, y, 0.026f}, {w * 0.40f, part * 0.90f, 0.012f}, 0.006f, face, PAINT);
                const float pick = rnd(j + 80);
                if (pick < 0.34f)           // lights and knobs
                    for (int k = 0; k < 6; ++k)
                    {
                        const float x = w * (-0.32f + 0.128f * k);
                        if (rnd(j * 9 + k) < 0.55f) s.Tube({x, y, 0.036f}, {x, y, 0.056f}, 0.013f, 0.011f, BLACK_C, RUBBER, 10);
                        else s.Box({x, y, 0.039f}, {0.009f, 0.005f, 0.002f}, 0.001f, rnd(j * 7 + k + 9) < 0.7f ? MINT : AMBER_C, SHINES, 1.4f);
                    }
                else if (pick < 0.62f)      // a vent
                    for (int k = 0; k < 9; ++k) s.Box({w * (-0.32f + 0.08f * k), y, 0.040f}, {0.010f, part * 0.62f, 0.003f}, 0.002f, BLACK_C, RUBBER);
                else if (pick < 0.84f)      // a small screen
                {
                    s.Box({-w * 0.16f, y, 0.039f}, {w * 0.16f, part * 0.64f, 0.003f}, 0.002f, BLACK_C, GLOSS);
                    for (int k = 0; k < 12; ++k) { const float x = -w * 0.30f + 0.024f * k, t = part * (0.10f + 0.42f * rnd(j * 5 + k)); s.Box({x, y - part * 0.5f + t * 0.5f + 0.01f, 0.0430f}, {0.006f, t * 0.5f, 0.0008f}, 0.0004f, rnd(j) < 0.5f ? SKYB : MINT, SHINES, 1.0f); }
                    s.Tube({w * 0.22f, y, 0.036f}, {w * 0.22f, y, 0.048f}, 0.024f, 0.024f, GREY, METAL, 14);
                }
                else { s.Box({0, y, 0.040f}, {w * 0.30f, 0.010f, 0.012f}, 0.005f, GREY, METAL); }
                y -= part + 0.012f;
            }
        }
        else if (roll < 0.88f)              // soft bags behind a net
        {
            for (int j = 0; j < 3; ++j)
            {
                const float y = -hh * 0.62f + j * hh * 0.62f;
                s.Box({0.03f * (rnd(j) - 0.5f), y, 0.05f}, {w * 0.38f, hh * 0.28f, 0.075f}, 0.055f, rnd(j + 3) < 0.5f ? Color{236, 236, 232, 255} : Color{196, 206, 214, 255}, CLOTH);
                for (float x : {-0.18f, 0.18f}) s.Box({x * w, y, 0.128f}, {0.014f, hh * 0.285f, 0.004f}, 0.003f, BLUE_C, CLOTH);
                s.Box({0, y + 0.03f, 0.1265f}, {0.05f, 0.03f, 0.002f}, 0.001f, WHITE_C, PAINT);
            }
        }
        else                                // padding
            for (int j = 0; j < 4; ++j) for (int k = 0; k < 2; ++k) s.Box({(k - 0.5f) * w * 0.48f, -hh + h * (j + 0.5f) / 4, 0.01f}, {w * 0.23f, h * 0.115f, 0.030f}, 0.028f, home ? Color{206, 188, 160, 255} : Color{198, 204, 210, 255}, CLOTH);
        // Rails to hold on to, between the racks.
        s.Box({-w * 0.5f, 0, 0.0f}, {0.010f, hh - 0.01f, 0.012f}, 0.004f, {70, 74, 82, 255}, METAL);
        if (i % 2 == 0)
        {
            const float x = w * 0.5f;
            s.Tube({x, -0.26f, 0.062f}, {x, 0.26f, 0.062f}, 0.013f, 0.013f, home ? AMBER_C : BLUE_C, PAINT, 10);
            for (float y : {-0.24f, 0.24f}) s.Tube({x, y, 0.0f}, {x, y, 0.062f}, 0.009f, 0.009f, GREY, METAL, 8);
        }
    }
    s.xf = MatrixIdentity();
}

// The walls of a room: where x, y, z of a wall point to.
Matrix LeftWall(float x, float zMid) { return Frame({x, 0, zMid}, {0, 0, -1}, {0, 1, 0}, {1, 0, 0}); }
Matrix RightWall(float x, float zMid) { return Frame({x, 0, zMid}, {0, 0, 1}, {0, 1, 0}, {-1, 0, 0}); }
Matrix Floor(float y, float zMid) { return Frame({0, y, zMid}, {0, 0, 1}, {1, 0, 0}, {0, 1, 0}); }
Matrix Ceiling(float y, float zMid) { return Frame({0, y, zMid}, {0, 0, -1}, {1, 0, 0}, {0, -1, 0}); }

void LampBar(Shape &s, float x, float y, float z, float half, Color c, float v)
{
    const float k = x > 0 ? 1.0f : -1.0f;
    s.xf = Frame({x, y, z}, {0, 0, 1}, Vector3Normalize({-k * 0.70f, 0.70f, 0}), Vector3Normalize({-k * 0.70f, -0.70f, 0}));
    s.Box({0, 0, 0}, {half, 0.055f, 0.022f}, 0.012f, WHITE_C, PAINT);
    s.Box({0, 0, 0.020f}, {half - 0.02f, 0.036f, 0.006f}, 0.004f, c, SHINES, v);
    s.xf = MatrixIdentity();
}
// Slanted strips in the corners of a square room, that hide where the walls meet.
void Corners(Shape &s, float hx, float hy, float z0, float z1, Color c, float cut = 0.24f)
{
    for (float kx : {-1.0f, 1.0f}) for (float ky : {-1.0f, 1.0f})
    {
        const Vector3 a = {kx * hx, ky * (hy - cut), z0}, b = {kx * (hx - cut), ky * hy, z0}, d = {b.x, b.y, z1}, e = {a.x, a.y, z1};
        s.Quad(a, b, d, e, c, PAINT);
    }
}
// A way through from one module to the next: rounded, dark, with ribs.
void Passage(Shape &s, float z0, float z1, float half)
{
    const int K = 6, N = 4 * K;
    auto at = [&](int i, float grow, float z)
    {
        i %= N;
        const int q = i / K;
        const float a = (q + (float)(i % K) / (K - 1)) * MY_PI * 0.5f, r = 0.20f, sx = (q == 0 || q == 3) ? 1.0f : -1.0f, sy = q < 2 ? 1.0f : -1.0f;
        return Vector3{sx * (half - r) + (r + grow) * cosf(a), sy * (half - r) + (r + grow) * sinf(a), z};
    };
    const int n = std::max(2, (int)(fabsf(z1 - z0) / 0.10f));
    for (int j = 0; j < n; ++j)
    {
        const float a = LerpF(z0, z1, (float)j / n), b = LerpF(z0, z1, (float)(j + 1) / n), m = 0.5f * (a + b);
        for (int i = 0; i < N; ++i)
        {
            s.Quad(at(i, 0.030f, a), at(i + 1, 0.030f, a), at(i + 1, 0.0f, m), at(i, 0.0f, m), {146, 152, 162, 255}, CLOTH);
            s.Quad(at(i, 0.0f, m), at(i + 1, 0.0f, m), at(i + 1, 0.030f, b), at(i, 0.030f, b), {146, 152, 162, 255}, CLOTH);
        }
    }
    const float inward = z1 > z0 ? 0.17f : -0.17f;
    z0 += inward; z1 -= inward;
    s.Tube({-half + 0.03f, 0.25f, z0}, {-half + 0.03f, 0.25f, z1}, 0.020f, 0.020f, {200, 204, 210, 255}, CLOTH, 8);      // cables and an air hose go along
    s.Tube({-half + 0.05f, 0.32f, z0}, {-half + 0.05f, 0.32f, z1}, 0.014f, 0.014f, BLUE_C, CLOTH, 8);
}
void EndWall(Shape &s, float z, bool faces, float hx, float hy, const char *sign)      // with a round-cornered doorway; faces: looks towards +z
{
    const float k = faces ? 1.0f : -1.0f;
    const Matrix m = Frame({0, 0, z}, {k, 0, 0}, {0, 1, 0}, {0, 0, k});
    Pane(s, m, 0.80f, 0.80f, -hx, -hy, hx, hy, 0.20f, CREAM);
    if (sign)
    {
        s.xf = Put({0.0f, 0.955f, 0.012f}, m);
        s.Box({0, 0, -0.004f}, {0.33f, 0.058f, 0.006f}, 0.004f, NAVY, PAINT);
        s.xf = Put({0.0f, 0.955f, 0.0155f}, m);
        Sign(s, sign, 0.0105f, {240, 244, 250, 255}, SHINES, 0.8f);
    }
    s.xf = MatrixIdentity();
}

void Plant(Shape &s, Vector3 at, float size, unsigned seed, bool fruit)
{
    const int leaves = 9;
    for (int i = 0; i < leaves; ++i)
    {
        const float a = i * 2.4f + Hash01(seed + i) * 0.9f, lean = 0.35f + 0.75f * Hash01(seed + i * 3u + 1u), l = size * (0.55f + 0.55f * Hash01(seed + i * 5u + 2u));
        const Vector3 d = {cosf(a) * sinf(lean), cosf(lean), sinf(a) * sinf(lean)}, side = {-sinf(a), 0.0f, cosf(a)};
        const Vector3 mid = Vector3Add(at, Vector3Scale(d, l * 0.55f)), tip = Vector3Add(at, {d.x * l * 1.15f, d.y * l * 0.92f, d.z * l * 1.15f});
        const float w = 0.20f * l;
        const Color c = Hash01(seed + i * 7u) < 0.4f ? LEAF_B : (Hash01(seed + i * 11u) < 0.5f ? LEAF_A : LEAF_C);
        const Vector3 p = Vector3Add(mid, Vector3Scale(side, w)), q = Vector3Subtract(mid, Vector3Scale(side, w));
        s.Tri(at, p, mid, c, LEAF); s.Tri(at, mid, q, c, LEAF); s.Tri(p, tip, mid, c, LEAF); s.Tri(mid, tip, q, c, LEAF);
    }
    if (fruit) for (int i = 0; i < 3; ++i)
    {
        const float a = Hash01(seed + 40u + i) * 6.28f, r = size * 0.36f;
        s.Ball({at.x + cosf(a) * r, at.y + size * (0.35f + 0.25f * i), at.z + sinf(a) * r}, {0.026f, 0.025f, 0.026f}, Hash01(seed + i) < 0.75f ? REDC : AMBER_C, GLOSS, 7, 10);
    }
}

Mesh Rooms()
{
    Shape s;
    // ---- the tunnel up from Starship
    s.xf = MatrixMultiply(MatrixRotateX(-MY_PI * 0.5f), MatrixIdentity());
    {
        // Passage runs along z: turned so that it runs up.
        Shape t;
        Passage(t, 0.0f, 2.25f, 0.62f);
        const Matrix up = Frame({0, -3.45f, 0}, {1, 0, 0}, {0, 0, -1}, {0, 1, 0});
        s.xf = up;
        for (size_t i = 0; i < t.p.size() / 3; ++i) s.Corner({t.p[i * 3], t.p[i * 3 + 1], t.p[i * 3 + 2]}, {t.n[i * 3], t.n[i * 3 + 1], t.n[i * 3 + 2]}, {t.c[i * 4], t.c[i * 4 + 1], t.c[i * 4 + 2], 255}, t.t[i * 2], t.t[i * 2 + 1]);
        s.xf = MatrixIdentity();
    }
    s.Box({0, -2.05f, 0.605f}, {0.30f, 0.035f, 0.012f}, 0.006f, {236, 246, 255, 255}, SHINES, 2.2f);
    s.Box({0, -3.47f, 0}, {0.70f, 0.02f, 0.70f}, 0.01f, {196, 200, 206, 255}, METAL);       // the hatch of Starship
    s.Tube({0, -3.45f, 0}, {0, -3.40f, 0}, 0.46f, 0.44f, {168, 172, 180, 255}, METAL, 32);
    s.Tube({0, -3.40f, 0}, {0, -3.385f, 0}, 0.36f, 0.35f, {120, 126, 136, 255}, METAL, 32);
    for (int i = 0; i < 24; ++i) { const float a = i * MY_PI / 12.0f; s.Box({0.53f * cosf(a), -3.435f, 0.53f * sinf(a)}, {0.022f, 0.006f, 0.022f}, 0.003f, MINT, SHINES, 1.5f); }
    s.xf = Frame({0, -3.378f, 0.0f}, {1, 0, 0}, {0, 0, -1}, {0, 1, 0});
    Sign(s, "RUZSHIP", 0.0125f, WHITE_C, SHINES, 1.1f);
    s.xf = MatrixIdentity();

    // ---- the node
    const float NX = 1.25f, NY = 1.20f, NZ = 1.45f;
    EndWall(s, -NZ, true, NX, NY, "< LAB");
    EndWall(s, NZ, false, NX, NY, "HOME >");
    Pane(s, Frame({0, -NY, 0}, {1, 0, 0}, {0, 0, -1}, {0, 1, 0}), 0.62f, 0.62f, -NX, -NZ, NX, NZ, 0.20f, {188, 192, 198, 255});
    s.Quad({-NX, NY, NZ}, {-NX, NY, -NZ}, {NX, NY, -NZ}, {NX, NY, NZ}, CREAM, PAINT);
    for (float k : {-1.0f, 1.0f})
    {
        const Matrix m = k < 0 ? LeftWall(-NX, 0) : RightWall(NX, 0);
        s.xf = m;
        s.Quad({-NZ, -NY, 0}, {NZ, -NY, 0}, {NZ, NY, 0}, {-NZ, NY, 0}, CREAM, PAINT);
        // A closed hatch with a wheel in the middle.
        s.Tube({0, 0, 0}, {0, 0, 0.05f}, 0.70f, 0.68f, {176, 180, 188, 255}, METAL, 40);
        s.Tube({0, 0, 0.05f}, {0, 0, 0.09f}, 0.60f, 0.54f, WHITE_C, PAINT, 40);
        for (int i = 0; i < 12; ++i) { const float a = i * MY_PI / 6.0f; s.Tube({0.64f * cosf(a), 0.64f * sinf(a), 0.05f}, {0.64f * cosf(a), 0.64f * sinf(a), 0.075f}, 0.018f, 0.016f, GREY, METAL, 8); }
        for (int i = 0; i < 20; ++i) { const float a = i * MY_PI / 10.0f, b = (i + 1.05f) * MY_PI / 10.0f; s.Tube({0.22f * cosf(a), 0.22f * sinf(a), 0.17f}, {0.22f * cosf(b), 0.22f * sinf(b), 0.17f}, 0.016f, 0.016f, ORANGE_C, PAINT, 8); }
        for (int i = 0; i < 3; ++i) { const float a = i * MY_PI * 2.0f / 3.0f + 0.5f; s.Tube({0, 0, 0.13f}, {0.22f * cosf(a), 0.22f * sinf(a), 0.17f}, 0.012f, 0.012f, GREY, METAL, 8); }
        s.Tube({0, 0, 0.09f}, {0, 0, 0.15f}, 0.050f, 0.040f, GREY, METAL, 16);
        Laptop(s, Put({-1.02f, 0.35f, 0.16f}, m), k > 0 ? 11u : 47u);
        s.xf = m;
        for (float x : {-1.15f, 1.15f}) { s.Tube({x, -0.72f, 0.07f}, {x, -0.10f, 0.07f}, 0.014f, 0.014f, BLUE_C, PAINT, 10); for (float y : {-0.70f, -0.12f}) s.Tube({x, y, 0}, {x, y, 0.07f}, 0.010f, 0.010f, GREY, METAL, 8); }
        // Badges of those who were here before.
        for (int i = 0; i < 5; ++i)
        {
            const float x = -0.80f + 0.40f * i;
            const Color c[5] = {BLUE_C, REDC, NAVY, {40, 130, 110, 255}, {230, 170, 50, 255}};
            s.Tube({x, 0.98f, 0.0f}, {x, 0.98f, 0.012f}, 0.085f, 0.083f, c[(i + (k > 0 ? 2 : 0)) % 5], PAINT, 24);
            s.Tube({x, 0.98f, 0.012f}, {x, 0.98f, 0.016f}, 0.060f, 0.060f, WHITE_C, PAINT, 24);
            s.Tri({x - 0.022f, 0.935f, 0.0175f}, {x + 0.022f, 0.935f, 0.0175f}, {x, 1.035f, 0.0175f}, c[(i + 1) % 5], PAINT);
        }
        s.xf = MatrixIdentity();
    }
    Corners(s, NX, NY, -NZ, NZ, FROST, 0.20f);
    LampBar(s, -1.13f, 1.08f, 0, 1.1f, {255, 250, 240, 255}, 2.6f); LampBar(s, 1.13f, 1.08f, 0, 1.1f, {255, 250, 240, 255}, 2.6f);
    s.xf = Frame({0, -NY + 0.012f, 1.10f}, {1, 0, 0}, {0, 0, -1}, {0, 1, 0});
    Sign(s, "RUZSHIP v", 0.0125f, {30, 60, 120, 255}, PAINT);
    s.xf = MatrixIdentity();

    // ---- the laboratory
    Passage(s, -NZ - 0.10f, -2.02f, 0.80f);
    const float LX = 1.12f, LY = 1.08f, L0 = -2.0f, L1 = -10.2f;
    EndWall(s, L0, false, LX, LY, nullptr);
    EndWall(s, L1, true, LX, LY, "< GARDEN");
    Racks(s, LeftWall(-LX, 0.5f * (L0 + L1)), L0 - L1, 2 * LY - 0.24f, 100u, false);
    Racks(s, RightWall(LX, 0.5f * (L0 - 5.62f)), 5.62f + L0, 2 * LY - 0.24f, 300u, false);
    Racks(s, RightWall(LX, 0.5f * (-7.58f + L1)), -7.58f - L1, 2 * LY - 0.24f, 340u, false);
    Racks(s, Floor(-LY, 0.5f * (L0 + L1)), L0 - L1, 2 * LX - 0.44f, 500u, false);
    Racks(s, Ceiling(LY, 0.5f * (L0 + L1)), L0 - L1, 2 * LX - 0.44f, 727u, false);
    Corners(s, LX + 0.01f, LY + 0.01f, L0, L1, FROST);
    LampBar(s, -0.99f, 0.96f, -6.1f, 3.8f, {236, 246, 255, 255}, 2.4f);
    LampBar(s, 0.99f, 0.96f, -4.0f, 1.55f, {236, 246, 255, 255}, 2.4f); LampBar(s, 0.99f, 0.96f, -8.9f, 1.0f, {236, 246, 255, 255}, 2.4f);
    Laptop(s, MatrixMultiply(MatrixRotateY(0.35f), Put({-0.4f, 0.28f, 0.22f}, LeftWall(-LX, -4.1f))), 5u, 0.22f, 0.14f);
    Laptop(s, MatrixMultiply(MatrixRotateY(-0.30f), Put({0.3f, -0.05f, 0.20f}, LeftWall(-LX, -7.2f))), 71u);
    Laptop(s, MatrixMultiply(MatrixRotateX(-0.25f), Put({0.2f, 0.42f, 0.20f}, RightWall(LX, -3.3f))), 93u, 0.22f, 0.14f);
    {   // a glove box, green light inside
        s.xf = Put({0.1f, -0.20f, 0.0f}, RightWall(LX, -4.5f));
        s.Box({0, 0, 0.12f}, {0.36f, 0.26f, 0.12f}, 0.03f, {214, 218, 222, 255}, PAINT);
        s.Box({0, 0.04f, 0.236f}, {0.29f, 0.14f, 0.008f}, 0.006f, {60, 190, 120, 255}, SHINES, 0.55f);
        for (float x : {-0.15f, 0.15f}) { s.Tube({x, -0.16f, 0.23f}, {x, -0.16f, 0.26f}, 0.066f, 0.062f, ORANGE_C, RUBBER, 20); s.Tube({x, -0.16f, 0.255f}, {x, -0.16f, 0.262f}, 0.048f, 0.048f, BLACK_C, RUBBER, 20); }
        s.xf = MatrixIdentity();
    }

    // ---- the cupola
    {
        // The frame of the opening, a short way out, then the dome.
        Pane(s, Frame({LX, 0, CUP_Z}, {0, 0, 1}, {0, 1, 0}, {-1, 0, 0}), 0.90f, 0.90f, -0.985f, -LY, 0.985f, LY, 0.30f, CREAM);
        const int N = 48;
        auto ring = [&](float x, float r, int i)        // six sides, all the way out
        {
            const float a = i * 2.0f * MY_PI / N, cc = cosf(a), ss = sinf(a);
            const float k = r * 0.8660f / cosf(fmodf(a + 10.0f * MY_PI / 3.0f, MY_PI / 3.0f) - MY_PI / 6.0f);
            return Vector3{x, ss * k, CUP_Z + cc * k};
        };
        for (int i = 0; i < N; ++i)
        {
            s.Quad(ring(LX + 0.04f, 1.22f, i), ring(LX + 0.04f, 1.22f, i + 1), ring(1.52f, 1.20f, i + 1), ring(1.52f, 1.20f, i), {168, 174, 184, 255}, CLOTH);
            s.Quad(ring(1.52f, 1.20f, i), ring(1.52f, 1.20f, i + 1), ring(CUP_X0 - 0.02f, CUP_R0, i + 1), ring(CUP_X0 - 0.02f, CUP_R0, i), {204, 208, 214, 255}, PAINT);
        }
        for (int i = 0; i < 6; ++i)     // six panes, their frames thick enough to be seen from the side
        {
            const float a = (i + 0.5f) * MY_PI / 3.0f;
            const PaneAt &p = g_panes[i];
            const Vector3 up = Vector3CrossProduct(p.n, p.u);
            const float w0 = 0.5f * CUP_R0, w1 = 0.5f * CUP_R1, l = 0.5f * hypotf(CUP_X1 - CUP_X0, (CUP_R0 - CUP_R1) * 0.866f), dir = up.x > 0 ? 1.0f : -1.0f;
            s.xf = Frame(p.c, p.u, Vector3Scale(up, dir), Vector3CrossProduct(p.u, Vector3Scale(up, dir)));
            const float face = Vector3DotProduct(Vector3CrossProduct(p.u, Vector3Scale(up, dir)), p.n) > 0 ? 1.0f : -1.0f;
            auto bar = [&](Vector3 q, Vector3 e, float t, Color c) { const Vector3 d = Vector3Subtract(e, q), m = Vector3Lerp(q, e, 0.5f); const Matrix keep = s.xf; const float ln = Vector3Length(d); const Vector3 y = Vector3Scale(d, 1.0f / ln);
                s.xf = MatrixMultiply(Frame(m, Vector3CrossProduct(y, {0, 0, 1}), y, {0, 0, 1}), keep); s.Box({0, 0, face * 0.012f}, {t, ln * 0.5f + 0.01f, 0.030f}, 0.012f, c, PAINT); s.xf = keep; };
            const Color c = {206, 210, 214, 255};
            bar({-w0, -l, 0}, {-w1, l, 0}, 0.050f, c); bar({w0, -l, 0}, {w1, l, 0}, 0.050f, c);
            bar({-w0, -l, 0}, {w0, -l, 0}, 0.060f, c); bar({-w1, l, 0}, {w1, l, 0}, 0.055f, c);
            for (float k : {-1.0f, 1.0f}) for (int j = 0; j < 5; ++j) { const float t = (j + 0.5f) / 5.0f; s.Tube({k * (LerpF(w0, w1, t) - 0.012f), LerpF(-l, l, t), face * 0.040f}, {k * (LerpF(w0, w1, t) - 0.012f), LerpF(-l, l, t), face * 0.052f}, 0.009f, 0.008f, GREY, METAL, 8); }
            (void)a;
        }
        s.xf = MatrixIdentity();
        for (int i = 0; i < N; ++i)     // round the last window
        {
            auto on = [&](int j, float r, float x) { const float a = j * 2.0f * MY_PI / N; return Vector3{x, r * sinf(a), CUP_Z + r * cosf(a)}; };
            s.Quad(ring(CUP_X1, CUP_R1, i), ring(CUP_X1, CUP_R1, i + 1), on(i + 1, 0.60f, CUP_X1 + 0.005f), on(i, 0.60f, CUP_X1 + 0.005f), {206, 210, 214, 255}, PAINT);
            s.Quad(on(i, 0.60f, CUP_X1 + 0.005f), on(i + 1, 0.60f, CUP_X1 + 0.005f), on(i + 1, 0.57f, CUP_X1 + 0.03f), on(i, 0.57f, CUP_X1 + 0.03f), SEAL, RUBBER);
            if (i % 3 == 0) { const Vector3 q = on(i, 0.64f, CUP_X1 + 0.004f); s.Tube(q, {q.x - 0.012f, q.y, q.z}, 0.010f, 0.009f, GREY, METAL, 8); }
        }
        for (float z : {-0.80f, 0.80f}) s.Tube({1.42f, -0.35f, CUP_Z + z}, {1.42f, 0.35f, CUP_Z + z}, 0.014f, 0.014f, BLUE_C, PAINT, 10);
    }

    // ---- the garden
    Passage(s, L1 - 0.10f, -11.12f, 0.80f);
    const float GX = 1.35f, GY = 1.20f, G0 = -11.1f, G1 = -16.6f, GM = 0.5f * (G0 + G1), GL = G0 - G1;
    EndWall(s, G0, false, GX, GY, nullptr);
    Pane(s, Frame({0, 0.10f, G1}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}), 0.98f, 0.70f, -GX, -GY - 0.10f, GX, GY - 0.10f, 0.24f, CREAM);
    s.Quad({-GX, -GY, G0}, {GX, -GY, G0}, {GX, -GY, G1}, {-GX, -GY, G1}, {120, 126, 122, 255}, RUBBER);
    s.Quad({-GX, GY, G0}, {-GX, GY, G1}, {GX, GY, G1}, {GX, GY, G0}, CREAM, PAINT);
    for (float k : {-1.0f, 1.0f})
    {
        s.Quad({k * GX, -GY, G0}, {k * GX, GY, G0}, {k * GX, GY, G1}, {k * GX, -GY, G1}, {206, 214, 206, 255}, PAINT);
        const float tray[3] = {-1.02f, -0.42f, 0.46f};
        for (int t = 0; t < 3; ++t)
        {
            const float y = tray[t], xm = k * (GX - 0.20f);
            const bool gap = k < 0 && t == 1;           // the pump stands there
            for (int part = 0; part < (gap ? 2 : 1); ++part)
            {
                const float z0 = gap ? (part ? PUMP.z - 0.36f : G0 - 0.12f) : G0 - 0.12f, z1 = gap ? (part ? G1 + 0.12f : PUMP.z + 0.36f) : G1 + 0.12f, zm = 0.5f * (z0 + z1), half = 0.5f * (z0 - z1);
                s.Box({xm, y, zm}, {0.20f, 0.050f, half}, 0.015f, WHITE_C, PAINT);
                s.Box({xm, y + 0.052f, zm}, {0.17f, 0.006f, half - 0.03f}, 0.004f, {70, 50, 36, 255}, CLOTH);
                s.Tube({k * (GX - 0.41f), y + 0.01f, z0 - 0.02f}, {k * (GX - 0.41f), y + 0.01f, z1 + 0.02f}, 0.013f, 0.013f, t == 1 ? BLUE_C : GREY, t == 1 ? PAINT : METAL, 8);
                const int n = (int)(2.0f * half / (t == 0 ? 0.17f : 0.21f));
                for (int i = 0; i < n; ++i)
                {
                    const unsigned id = (unsigned)(i * 17 + t * 400 + part * 900 + (k > 0 ? 5000 : 0));
                    const float z = z0 - 2.0f * half * (i + 0.5f) / n;
                    Plant(s, {xm + 0.07f * (Hash01(id + 3u) - 0.5f) * 2.0f, y + 0.055f, z}, t == 1 ? 0.42f + 0.14f * Hash01(id) : 0.22f + 0.12f * Hash01(id), id, t == 1 && Hash01(id + 9u) < 0.6f);
                    if (t != 1) Plant(s, {xm - k * 0.10f, y + 0.055f, z + 0.08f}, 0.17f + 0.08f * Hash01(id + 50u), id + 77u, false);
                }
            }
            if (t < 2) { s.Box({xm, tray[t + 1] - 0.062f, GM}, {0.15f, 0.010f, GL * 0.5f - 0.18f}, 0.006f, DARK, PAINT); s.Box({xm, tray[t + 1] - 0.075f, GM}, {0.05f, 0.006f, GL * 0.5f - 0.22f}, 0.004f, {255, 110, 215, 255}, SHINES, 2.2f); }
        }
    }
    LampBar(s, -1.22f, 1.07f, GM, 2.3f, {255, 226, 190, 255}, 1.3f); LampBar(s, 1.22f, 1.07f, GM, 2.3f, {255, 226, 190, 255}, 1.3f);
    {   // the pump
        s.xf = LeftWall(-GX, PUMP.z);
        s.Box({0, -0.20f, 0.17f}, {0.24f, 0.27f, 0.17f}, 0.04f, BLUE_C, PAINT);
        s.Tube({0, 0.08f, 0.17f}, {0, 0.34f, 0.17f}, 0.11f, 0.11f, {200, 226, 240, 255}, GLOSS, 24);
        for (float y : {0.075f, 0.345f}) s.Tube({0, y - 0.015f, 0.17f}, {0, y + 0.015f, 0.17f}, 0.13f, 0.13f, GREY, METAL, 24);
        s.Tube({0.13f, -0.14f, 0.34f}, {0.13f, -0.14f, 0.37f}, 0.060f, 0.055f, WHITE_C, PAINT, 20);
        s.Box({-0.10f, -0.14f, 0.345f}, {0.060f, 0.060f, 0.012f}, 0.010f, REDC, PAINT);
        s.Tube({-0.24f, -0.30f, 0.17f}, {-0.36f, -0.30f, 0.20f}, 0.022f, 0.022f, GREY, METAL, 10); s.Tube({0.24f, -0.30f, 0.17f}, {0.36f, -0.30f, 0.20f}, 0.022f, 0.022f, GREY, METAL, 10);
        s.xf = MatrixIdentity();
    }

    // ---- the quarters
    Passage(s, 2.12f, NZ + 0.10f, 0.80f);
    const float H0 = 2.1f, H1 = 8.8f, HM = 0.5f * (H0 + H1);
    EndWall(s, H0, true, LX, LY, nullptr);
    s.Quad({-LX, -LY, H1}, {-LX, LY, H1}, {LX, LY, H1}, {LX, -LY, H1}, {218, 208, 190, 255}, PAINT);
    Racks(s, Frame({0, 0, H1 - 0.02f}, {-1, 0, 0}, {0, 1, 0}, {0, 0, -1}), 2 * LX - 0.3f, 2 * LY - 0.24f, 812u, true);
    Racks(s, LeftWall(-LX, 0.5f * (4.9f + H1)), H1 - 4.9f, 2 * LY - 0.24f, 830u, true);
    Racks(s, RightWall(LX, 0.5f * (H0 + 4.42f)), 4.42f - H0, 2 * LY - 0.24f, 871u, true);
    Racks(s, RightWall(LX, 0.5f * (5.58f + H1)), H1 - 5.58f, 2 * LY - 0.24f, 905u, true);
    Racks(s, Ceiling(LY, HM), H1 - H0, 2 * LX - 0.44f, 940u, true);
    s.Quad({-LX, -LY, H1}, {LX, -LY, H1}, {LX, -LY, H0}, {-LX, -LY, H0}, WOOD_C, PAINT);
    for (int i = 0; i < 9; ++i) s.Box({0, -LY + 0.004f, H0 + 0.37f + 0.745f * i}, {LX - 0.2f, 0.006f, 0.006f}, 0.002f, {120, 84, 52, 255}, PAINT);
    Corners(s, LX + 0.01f, LY + 0.01f, H0, H1, {222, 212, 194, 255});
    Pane(s, RightWall(LX, 5.0f), 0.38f, 0.38f, -0.58f, -LY - 0.0f, 0.58f, LY, 0.379f, {222, 212, 194, 255});       // its middle is moved up below
    {   // two sleeping bags on the left, a lamp and pictures over them
        s.xf = LeftWall(-LX, 3.5f);
        s.Quad({-1.4f, -LY, 0}, {1.4f, -LY, 0}, {1.4f, LY, 0}, {-1.4f, LY, 0}, {222, 212, 194, 255}, PAINT);
        for (float x : {-0.70f, 0.62f})
        {
            const Color c = x < 0 ? Color{52, 84, 150, 255} : Color{150, 62, 54, 255};
            s.Box({x, -0.22f, 0.07f}, {0.34f, 0.72f, 0.075f}, 0.070f, c, CLOTH);
            s.Box({x, 0.56f, 0.09f}, {0.24f, 0.13f, 0.070f}, 0.065f, {236, 234, 226, 255}, CLOTH);
            for (float y : {-0.62f, -0.12f}) s.Box({x, y, 0.140f}, {0.35f, 0.022f, 0.012f}, 0.008f, {34, 36, 42, 255}, CLOTH);
        }
        const Color PIC[6][2] = {{{120, 180, 230, 255}, {90, 150, 70, 255}}, {{250, 190, 110, 255}, {60, 80, 130, 255}}, {{190, 220, 240, 255}, {230, 214, 170, 255}}, {{60, 90, 60, 255}, {200, 210, 90, 255}}, {{230, 150, 160, 255}, {120, 60, 90, 255}}, {{30, 34, 60, 255}, {230, 230, 240, 255}}};
        for (int i = 0; i < 6; ++i)
        {
            const float x = -1.10f + 0.43f * i, y = 0.80f + 0.05f * (Hash01(i * 3u) - 0.5f), a = 0.12f * (Hash01(i * 5u + 1u) - 0.5f);
            s.xf = MatrixMultiply(MatrixRotateZ(a), Put({x, y, 0.004f}, LeftWall(-LX, 3.5f)));
            s.Box({0, 0, 0}, {0.13f, 0.10f, 0.003f}, 0.002f, {248, 246, 240, 255}, PAINT);
            s.Quad({-0.115f, -0.07f, 0.0036f}, {0.115f, -0.07f, 0.0036f}, {0.115f, 0.0f, 0.0036f}, {-0.115f, 0.01f, 0.0036f}, PIC[i][1], PAINT);
            s.Quad({-0.115f, 0.01f, 0.0036f}, {0.115f, 0.0f, 0.0036f}, {0.115f, 0.085f, 0.0036f}, {-0.115f, 0.085f, 0.0036f}, PIC[i][0], PAINT);
            s.Tube({0.05f, 0.045f, 0.0037f}, {0.05f, 0.045f, 0.0042f}, 0.018f, 0.018f, {255, 240, 190, 255}, PAINT, 14);
        }
        s.xf = MatrixIdentity();
    }
    // The table, a shelf of books, a treadmill, a string of lights.
    s.Box({0.62f, -0.52f, 3.3f}, {0.42f, 0.020f, 0.50f}, 0.014f, WOOD_C, PAINT);
    for (float z : {2.9f, 3.7f}) s.Tube({0.80f, -LY, z}, {0.72f, -0.53f, z}, 0.020f, 0.020f, GREY, METAL, 10);
    for (int i = 0; i < 5; ++i) s.Box({0.45f + 0.09f * i, -0.46f, 3.05f + 0.10f * i}, {0.045f, 0.045f, 0.07f}, 0.016f, i % 2 ? Color{206, 210, 214, 255} : Color{188, 60, 50, 255}, CLOTH);
    s.Box({-0.45f, -LY + 0.05f, 6.7f}, {0.34f, 0.045f, 0.80f}, 0.020f, {50, 54, 62, 255}, PAINT);
    s.Box({-0.45f, -LY + 0.10f, 6.7f}, {0.25f, 0.010f, 0.72f}, 0.006f, BLACK_C, RUBBER);
    for (float x : {-0.78f, -0.12f}) s.Tube({x, -LY + 0.05f, 7.4f}, {x, -0.10f, 7.5f}, 0.022f, 0.022f, GREY, METAL, 10);
    s.Tube({-0.78f, -0.10f, 7.5f}, {-0.12f, -0.10f, 7.5f}, 0.024f, 0.024f, ORANGE_C, RUBBER, 12);
    for (int i = 0; i < 16; ++i)
    {
        const Color B[5] = {{180, 52, 46, 255}, {46, 96, 150, 255}, {222, 180, 70, 255}, {70, 120, 80, 255}, {110, 70, 130, 255}};
        const float hgt = 0.10f + 0.05f * Hash01(i * 9u);
        s.Box({LX - 0.09f, -0.55f + hgt, 6.10f + 0.052f * i}, {0.075f, hgt, 0.021f}, 0.006f, B[(i * 7) % 5], PAINT);
    }
    s.Box({LX - 0.10f, -0.57f, 6.5f}, {0.10f, 0.014f, 0.48f}, 0.008f, WOOD_C, PAINT); s.Tube({LX - 0.17f, -0.36f, 6.04f}, {LX - 0.17f, -0.36f, 6.96f}, 0.006f, 0.006f, GREY, METAL, 6);
    {
        Vector3 last = {-0.85f, 0.92f, 2.3f};
        const Color B[4] = {{255, 206, 130, 255}, {255, 160, 110, 255}, {255, 226, 170, 255}, {255, 190, 120, 255}};
        for (int i = 1; i <= 34; ++i)
        {
            const float u = i / 34.0f;
            const Vector3 p = {0.86f * cosf(u * 5.0f * MY_PI + MY_PI), 0.93f - 0.10f * fabsf(sinf(u * 5.0f * MY_PI)), 2.3f + 6.2f * u};
            s.Tube(last, p, 0.0035f, 0.0035f, DARK, RUBBER, 5);
            s.Ball({p.x, p.y - 0.022f, p.z}, {0.016f, 0.020f, 0.016f}, B[i % 4], SHINES, 6, 8, 3.2f);
            last = p;
        }
    }
    return s.Load();
}

// ---- what floats
Mesh MakeThing(int i)
{
    Shape s;
    switch (i)
    {
        case BOX:
            s.Box({0, 0, 0}, {0.20f, 0.155f, 0.155f}, 0.030f, ORANGE_C, PAINT);
            for (float x : {-0.11f, 0.11f}) s.Box({x, 0, 0}, {0.022f, 0.160f, 0.160f}, 0.012f, {40, 42, 48, 255}, CLOTH);
            for (float x : {-1.0f, 1.0f}) for (float y : {-1.0f, 1.0f}) for (float z : {-1.0f, 1.0f}) s.Box({x * 0.180f, y * 0.136f, z * 0.136f}, {0.030f, 0.028f, 0.028f}, 0.012f, GREY, METAL);
            s.Tube({-0.06f, 0.185f, 0}, {0.06f, 0.185f, 0}, 0.013f, 0.013f, BLACK_C, RUBBER, 10);
            for (float x : {-0.06f, 0.06f}) s.Tube({x, 0.150f, 0}, {x, 0.185f, 0}, 0.009f, 0.009f, GREY, METAL, 8);
            s.Box({0, 0.0f, 0.157f}, {0.068f, 0.050f, 0.002f}, 0.001f, WHITE_C, PAINT);
            s.xf = MatrixTranslate(0, 0.0f, 0.1605f); Sign(s, "LAB 1", 0.0040f, NAVY, PAINT);
            break;
        case TOY: { s.xf = MatrixTranslate(0, 0, 0); break; }
        case WRENCH:
            s.Box({0, 0, 0}, {0.012f, 0.085f, 0.006f}, 0.004f, {190, 194, 200, 255}, METAL);
            for (float k : {-1.0f, 1.0f}) { s.Tube({0, k * 0.10f, -0.008f}, {0, k * 0.10f, 0.008f}, 0.026f, 0.026f, {190, 194, 200, 255}, METAL, 18); s.Box({0, k * 0.125f, 0}, {0.011f, 0.016f, 0.0095f}, 0.002f, {60, 62, 66, 255}, METAL); }
            break;
        case TOMATO: s.Ball({0, 0, 0}, {0.040f, 0.036f, 0.040f}, REDC, GLOSS, 16, 22); for (int k = 0; k < 5; ++k) { const float a = k * 1.2566f; s.Tri({0, 0.036f, 0}, {0.030f * cosf(a - 0.2f), 0.038f, 0.030f * sinf(a - 0.2f)}, {0.030f * cosf(a + 0.2f), 0.038f, 0.030f * sinf(a + 0.2f)}, LEAF_A, LEAF); } break;
        case BOOK: s.Box({0, 0, 0}, {0.080f, 0.110f, 0.013f}, 0.005f, NAVY, PAINT); s.Box({0.004f, 0, 0}, {0.078f, 0.104f, 0.0095f}, 0.002f, {244, 240, 228, 255}, PAINT); s.Tube({0.0f, 0.02f, 0.0132f}, {0.0f, 0.02f, 0.0142f}, 0.034f, 0.034f, AMBER_C, PAINT, 24); break;
        case POUCH: s.Box({0, 0, 0}, {0.050f, 0.075f, 0.018f}, 0.017f, {206, 210, 214, 255}, METAL); s.Box({0, -0.01f, 0.0185f}, {0.036f, 0.030f, 0.001f}, 0.0008f, {150, 90, 50, 255}, PAINT); s.Tube({0.02f, 0.07f, 0}, {0.03f, 0.13f, 0.01f}, 0.005f, 0.005f, WHITE_C, PAINT, 8); break;
        case MODEL:     // a little Starship on a little Super Heavy
        {
            const Color st = {196, 200, 206, 255};
            s.Tube({0, -0.20f, 0}, {0, 0.02f, 0}, 0.020f, 0.020f, st, METAL, 20);
            s.Tube({0, 0.02f, 0}, {0, 0.13f, 0}, 0.020f, 0.020f, {60, 62, 68, 255}, PAINT, 20);
            s.Ball({0, 0.13f, 0}, {0.020f, 0.050f, 0.020f}, {60, 62, 68, 255}, PAINT, 12, 20);
            for (float k : {-1.0f, 1.0f}) { s.Box({k * 0.026f, 0.045f, 0}, {0.010f, 0.020f, 0.003f}, 0.002f, BLACK_C, PAINT); s.Box({k * 0.022f, 0.140f, 0}, {0.008f, 0.014f, 0.003f}, 0.002f, BLACK_C, PAINT); }
            for (int k = 0; k < 3; ++k) { const float a = k * MY_PI * 0.5f; s.Box({0.026f * cosf(a), 0.002f, 0.026f * sinf(a)}, {0.008f, 0.004f, 0.008f}, 0.002f, DARK, METAL); }
            break;
        }
        case DROP: s.Ball({0, 0, 0}, {0.060f, 0.056f, 0.060f}, {150, 206, 236, 255}, WATER, 20, 28); break;
        default: break;
    }
    return s.Load();
}
Mesh PipBody()
{
    Shape s;
    s.Ball({0, 0, 0}, {0.128f, 0.122f, 0.124f}, {240, 241, 243, 255}, GLOSS, 24, 34);
    s.Ball({0, 0.004f, 0.026f}, {0.108f, 0.088f, 0.106f}, {16, 18, 26, 255}, GLOSS, 22, 30);
    for (float k : {-1.0f, 1.0f})
    {
        s.Tube({k * 0.118f, 0, 0}, {k * 0.144f, 0, 0}, 0.050f, 0.044f, {80, 150, 230, 255}, PAINT, 24);
        for (int i = 0; i < 5; ++i) s.Box({k * 0.1445f, -0.024f + 0.012f * i, 0}, {0.0015f, 0.0035f, 0.030f}, 0.001f, BLACK_C, RUBBER);
    }
    s.Tube({0, 0.115f, 0}, {0, 0.165f, -0.012f}, 0.006f, 0.004f, GREY, METAL, 8);
    s.Ball({0, 0.170f, -0.013f}, {0.011f, 0.011f, 0.011f}, ORANGE_C, SHINES, 8, 10, 1.6f);
    return s.Load();
}
Mesh PipEye() { Shape s; s.Ball({0, 0, 0}, {0.017f, 0.026f, 0.006f}, {120, 230, 255, 255}, SHINES, 12, 16, 2.4f); return s.Load(); }
Mesh PipMouth() { Shape s; for (int i = 0; i < 8; ++i) { auto on = [](int j) { const float x = -0.026f + 0.0065f * j; return Vector3{x, 12.0f * x * x, 0}; }; s.Tube(on(i), on(i + 1), 0.0040f, 0.0040f, {120, 230, 255, 255}, SHINES, 6, 2.0f); } return s.Load(); }
Mesh Slot()         // where the case goes
{
    Shape s;
    s.xf = LeftWall(0, 0);
    for (float k : {-1.0f, 1.0f}) { s.Box({k * 0.25f, 0, 0}, {0.012f, 0.215f, 0.010f}, 0.004f, ORANGE_C, SHINES, 1.8f); s.Box({0, k * 0.205f, 0}, {0.25f, 0.012f, 0.010f}, 0.004f, ORANGE_C, SHINES, 1.8f); }
    return s.Load();
}
Mesh Unit(Color c, Kind k, float v) { Shape s; s.Box({0, 0, 0}, {1, 1, 1}, 0.0f, c, k, v); return s.Load(); }

Shader g_sh{};
Material g_mat{};
Mesh g_rooms{}, g_thing[THINGS]{}, g_pip{}, g_eye{}, g_mouth{}, g_slot{}, g_bar{}, g_drop{};
int g_eyeLoc, g_sun, g_sunCol, g_sky, g_ground, g_bright, g_time;
bool g_tried = false, g_ok = false;

bool Ready()
{
    if (g_tried) return g_ok;
    g_tried = true;
    g_sh = LoadShaderFromMemory(ROOM_VS, ROOM_FS);
    if (!IsShaderValid(g_sh) || g_sh.id == rlGetShaderIdDefault()) { TraceLog(LOG_ERROR, "STATION: shader did not build"); return false; }
    auto loc = [&](const char *n) { return GetShaderLocation(g_sh, n); };
    g_eyeLoc = loc("eye"); g_sun = loc("sunDir"); g_sunCol = loc("sunCol"); g_sky = loc("skyCol"); g_ground = loc("groundCol"); g_bright = loc("bright"); g_time = loc("time");
    PlacePanes();
    Vector4 tube[TUBES_]; Vector3 col[TUBES_], c[PANES_], n[PANES_], u[PANES_], h[PANES_]; Vector2 zone[TUBES_];
    for (int i = 0; i < TUBES_; ++i) { tube[i] = LAMPS[i].at; col[i] = LAMPS[i].col; zone[i] = LAMPS[i].zone; }
    for (int i = 0; i < PANES_; ++i) { c[i] = g_panes[i].c; n[i] = g_panes[i].n; u[i] = g_panes[i].u; h[i] = g_panes[i].h; }
    SetShaderValueV(g_sh, loc("tube"), tube, SHADER_UNIFORM_VEC4, TUBES_); SetShaderValueV(g_sh, loc("shine"), col, SHADER_UNIFORM_VEC3, TUBES_); SetShaderValueV(g_sh, loc("zone"), zone, SHADER_UNIFORM_VEC2, TUBES_);
    SetShaderValueV(g_sh, loc("paneC"), c, SHADER_UNIFORM_VEC3, PANES_); SetShaderValueV(g_sh, loc("paneN"), n, SHADER_UNIFORM_VEC3, PANES_);
    SetShaderValueV(g_sh, loc("paneU"), u, SHADER_UNIFORM_VEC3, PANES_); SetShaderValueV(g_sh, loc("paneH"), h, SHADER_UNIFORM_VEC3, PANES_);
    g_mat = LoadMaterialDefault();
    g_mat.shader = g_sh;
    g_rooms = Rooms();
    for (int i = 0; i < THINGS; ++i) g_thing[i] = i == TOY ? Axolotl() : MakeThing(i);
    g_pip = PipBody(); g_eye = PipEye(); g_mouth = PipMouth(); g_slot = Slot();
    g_bar = Unit({120, 210, 255, 255}, SHINES, 1.8f);
    { Shape s; s.Ball({0, 0, 0}, {1, 1, 1}, {150, 206, 236, 255}, WATER, 8, 12); g_drop = s.Load(); }
    TraceLog(LOG_INFO, "STATION: %d triangles inside", g_rooms.triangleCount);
    return g_ok = true;
}
} // namespace

void DrawInside(const Visit &v, const Camera3D &world, float fovy)
{
    if (!Ready()) return;
    const SceneEnv &e = render::Env();
    const float t = v.t;
    auto in = [](Vector3 w) { return Vector3{w.z, w.y, -w.x}; };          // the other way round than ToWorld
    Camera3D c = world;
    c.position = v.me.at;
    c.target = Vector3Add(v.me.at, Ahead(v));
    c.up = {0, 1, 0};
    c.fovy = fovy;
    const float NEAR = 0.05f, FAR = 40.0f;
    render::Indoors(c, NEAR, FAR);

    const Vector3 sun = in(Vector3Normalize(e.sunDir)), sunCol = e.sunCol, sky = Vector3Scale(e.ambUp, 1.5f), ground = Vector3Scale(e.ambDown, 2.4f);
    const float now = fmodf(t, 1000.0f);
    SetShaderValue(g_sh, g_eyeLoc, &c.position, SHADER_UNIFORM_VEC3);
    SetShaderValue(g_sh, g_sun, &sun, SHADER_UNIFORM_VEC3);
    SetShaderValue(g_sh, g_sunCol, &sunCol, SHADER_UNIFORM_VEC3);
    SetShaderValue(g_sh, g_sky, &sky, SHADER_UNIFORM_VEC3);
    SetShaderValue(g_sh, g_ground, &ground, SHADER_UNIFORM_VEC3);
    SetShaderValue(g_sh, g_time, &now, SHADER_UNIFORM_FLOAT);
    auto bright = [&](float k) { SetShaderValue(g_sh, g_bright, &k, SHADER_UNIFORM_FLOAT); };

    // Only the depth is wiped: the world stays in the windows.
    rlDrawRenderBatchActive();
    rlColorMask(false, false, false, false);
    rlEnableDepthMask();
    rlClearScreenBuffers();
    rlColorMask(true, true, true, true);
    BeginMode3DEx(c, NEAR, FAR);
    rlDisableBackfaceCulling();
    bright(1.0f);
    DrawMesh(g_rooms, g_mat, MatrixIdentity());
    for (int i = 0; i < THINGS; ++i)
    {
        const Body &b = v.thing[i];
        const Matrix turn = QuaternionToMatrix({b.turn[0], b.turn[1], b.turn[2], b.turn[3]});
        // The axolotl is made to hang by its head: here it turns about its middle. It is the big one.
        const Matrix own = i == TOY ? MatrixMultiply(MatrixTranslate(0, 0.085f, 0), MatrixScale(1.35f, 1.35f, 1.35f)) : (i == BOX ? MatrixRotateY(v.boxIn ? MY_PI * 0.5f : 0.0f) : MatrixIdentity());
        Matrix m = MatrixMultiply(own, turn);
        if (i == DROP) { const float w = 0.10f * sinf(t * 3.1f); m = MatrixMultiply(MatrixScale(1.0f + w, 1.0f - w, 1.0f + 0.5f * w), m); }
        DrawMesh(g_thing[i], g_mat, MatrixMultiply(m, MatrixTranslate(b.at.x, b.at.y, b.at.z)));
    }
    if (!v.boxIn)
    {
        bright(0.35f + (v.held == BOX ? 0.65f : 0.25f) * (0.5f + 0.5f * sinf(t * 4.0f)));
        DrawMesh(g_slot, g_mat, MatrixTranslate(-1.09f, BOX_PLACE.y, BOX_PLACE.z));
        bright(1.0f);
    }
    {   // the water in the glass of the pump, and drops on their way to the plants
        const float full = 1.0f - 0.85f * v.water;
        DrawMesh(g_bar, g_mat, MatrixMultiply(MatrixScale(0.06f, 0.125f * full, 0.06f), MatrixTranslate(-1.35f + 0.17f, PUMP.y + 0.25f + 0.21f - 0.125f * (1.0f - full), PUMP.z)));
        if (v.water > 0.0f && (v.water < 1.0f || v.doneT[JOB_GARDEN] < 2.5f))
            for (int i = 0; i < 26; ++i)
            {
                const float u = fmodf(t * 0.5f + i * 0.0385f, 1.0f), side = i % 2 ? 1.0f : -1.0f, r = 0.006f + 0.008f * Hash01(i * 7u);
                DrawMesh(g_drop, g_mat, MatrixMultiply(MatrixScale(r, r, r), MatrixTranslate(-1.05f + 0.12f * sinf(i * 1.7f + t), -0.28f + 0.06f * sinf(i * 2.3f + t * 1.3f), PUMP.z + side * (0.35f + 2.0f * u))));
            }
    }
    {   // Pip
        const Vector3 front = Vector3Normalize(Vector3Subtract(v.me.at, v.pip.at)), right = Vector3Normalize(Vector3CrossProduct({0.10f * sinf(t * 1.3f), 1, 0}, front)), up = Vector3CrossProduct(front, right);
        const Matrix at = Frame(v.pip.at, right, up, front);
        DrawMesh(g_pip, g_mat, at);
        const bool talks = v.sayT < 0.4f + 0.045f * v.say.size();
        const float wink = fmodf(t, 4.3f) < 0.13f ? 0.12f : 1.0f, joy = v.doneT[0] < 3 || v.doneT[1] < 3 || v.doneT[2] < 3 || v.doneT[3] < 3 ? 0.45f : 1.0f;
        for (float k : {-1.0f, 1.0f}) DrawMesh(g_eye, g_mat, MatrixMultiply(MatrixMultiply(MatrixScale(1, wink * joy, 1), MatrixTranslate(k * 0.040f, 0.020f, 0.122f)), at));
        DrawMesh(g_mouth, g_mat, MatrixMultiply(MatrixMultiply(MatrixScale(1, talks ? 0.6f + 1.3f * fabsf(sinf(t * 11.0f)) : 1.0f, 1), MatrixTranslate(0, -0.034f, 0.124f)), at));
    }
    rlEnableBackfaceCulling();
    EndMode3D();
}

void Panel(const Visit &v, int w, int h)
{
    const int x = 26, top = 58;
    const float shown = Smooth01((v.t - 0.8f) / 0.8f);
    DrawRectangleRounded({10, 12, 372, 158}, 0.08f, 8, Fade(Color{8, 14, 22, 255}, 0.62f * shown));
    BoldText("SPACE STATION", (float)x, 34, 15, Fade(WHITE, 0.95f * shown));
    for (int i = 0; i < JOBS; ++i)
    {
        const int y = top + 27 * i;
        const float fresh = ClampF(1.0f - v.doneT[i] / 1.5f, 0.0f, 1.0f);
        const Color c = v.done[i] ? UI_GOOD : WHITE;
        SoftRing({x + 7.0f, y + 9.0f}, 7.0f + 5.0f * fresh, 1.6f, Fade(c, (v.done[i] ? 0.95f : 0.55f) * shown));
        if (v.done[i]) SoftDisc({x + 7.0f, y + 9.0f}, 4.2f, Fade(c, shown));
        UiText(JOB_NAME[i], x + 24, y, 17, Fade(c, (v.done[i] ? 0.70f : 0.92f) * shown));
        const float part = i == JOB_GARDEN ? v.water : (i == JOB_VIEW ? v.view : 0.0f);
        if (!v.done[i] && part > 0.0f) SoftBar((float)x + 24, y + 23.0f, 160.0f * part, 3.0f, UI_INFO, UI_INFO);
    }

    const float cx = w * 0.5f, cy = h * 0.5f;
    const bool aim = v.near_ >= 0 || v.atPump || v.atHatch;
    // Which way the hands point.
    if (v.held < 0) { SoftDisc({cx, cy}, 1.8f, Fade(WHITE, 0.75f)); if (aim) SoftRing({cx, cy}, 11.0f, 1.5f, Fade(WHITE, 0.85f)); }

    static const char *NAME[THINGS] = {"THE ORANGE CASE", "AXEL THE AXOLOTL", "A WRENCH", "A TOMATO", "A BOOK", "COFFEE", "A LITTLE RUZSHIP", "A DROP OF WATER"};
    std::string what;
    if (v.held >= 0) what = "{<A>|E}: LET GO";
    else if (v.atHatch) what = "{<A>|E}: BACK TO RUZSHIP";
    else if (v.atPump) what = "HOLD {<A>|E}: WATER FOR THE PLANTS";
    else if (v.near_ >= 0) what = std::string("{<A>|E}: TAKE ") + NAME[v.near_];
    if (!what.empty())
    {
        const std::string say = pad::Say(what.c_str());
        const int tw = UiMeasure(say.c_str(), 18);
        DrawRectangleRounded({cx - tw * 0.5f - 16, h * 0.5f + 38, tw + 32.0f, 34}, 0.5f, 10, Fade(Color{8, 14, 22, 255}, 0.62f));
        UiText(say.c_str(), (int)(cx - tw * 0.5f), h / 2 + 46, 18, Fade(WHITE, 0.97f));
    }

    // Pip.
    const float life = 1.6f + 0.075f * v.say.size();
    if (!v.say.empty() && v.sayT < life)
    {
        const float a = Smooth01(v.sayT / 0.2f) * Smooth01((life - v.sayT) / 0.4f);
        const std::string said = v.say.substr(0, (size_t)(v.sayT * 42.0f));
        const int size = 20, tw = UiMeasure(v.say.c_str(), size), bw = std::max(tw, 60) + 92, y = h - 118;
        const float left = cx - bw * 0.5f;
        DrawRectangleRounded({left, (float)y - 10, (float)bw, 46}, 0.5f, 12, Fade(Color{8, 14, 22, 255}, 0.72f * a));
        SoftDisc({left + 30, y + 13.0f}, 13, Fade(WHITE, a)); SoftDisc({left + 30, y + 12.0f}, 9.5f, Fade(Color{16, 20, 30, 255}, a));
        for (float k : {-3.6f, 3.6f}) SoftDisc({left + 30 + k, y + 11.0f}, 1.9f, Fade(UI_INFO, a));
        UiText(said.c_str(), (int)left + 56, y + 3, size, Fade(WHITE, a));
    }
    DrawRectangleRounded({cx - 330.0f, h - 46.0f, 660, 28}, 0.5f, 8, Fade(Color{8, 14, 22, 255}, 0.45f * shown));
    const char *keys = pad::Say("{<LS> FLOAT     <RS> LOOK     <RT><LT> UP AND DOWN     <MENU> MENU|W A S D  FLOAT     MOUSE  LOOK     SPACE / SHIFT  UP AND DOWN     E  TAKE     ESC  MENU}");
    UiTextCentered(keys, (int)cx, h - 40, 15, Fade(WHITE, 0.80f * shown));
}

void Unload()
{
    UnloadOutside();
    if (!g_ok) return;
    UnloadMesh(g_rooms);
    for (Mesh &m : g_thing) UnloadMesh(m);
    for (Mesh *m : {&g_pip, &g_eye, &g_mouth, &g_slot, &g_bar, &g_drop}) UnloadMesh(*m);
    UnloadShader(g_sh);
    MemFree(g_mat.maps);
    g_ok = false;
}
} // namespace station
