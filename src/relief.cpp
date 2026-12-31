// See relief.h. The hills are the same as Height() in terrain.cpp, down to the last random number.

#include "relief.h"
#include "renderer.h"
#include "shaders.h"
#include "util.h"
#include <vector>

namespace
{
const char *RELIEF_FS = R"GLSL(
#version 330
uniform int planet;
uniform int part;            // 0 heights, 1 slopes and woods, 2 the same for the processor, 3 picture from above
uniform float half_;
uniform float size;          // of the target, in pixels
uniform sampler2D tall;      // what part 0 made
uniform sampler2D made;      // what part 1 made
out vec4 finalColor;

float hash1(uint n)          // Hash01() in util.cpp
{
    n = n * 747796405u + 2891336453u;
    n = ((n >> ((n >> 28u) + 4u)) ^ n) * 277803737u;
    n = (n >> 22u) ^ n;
    return float(n & 0xFFFFFFu) / 16777216.0;
}
float at(ivec2 c) { return hash1(uint(c.x + 4096) * 7919u ^ uint(c.y + 4096) * 104729u); }
float vnoise(vec2 p)
{
    ivec2 i = ivec2(floor(p));
    vec2 f = fract(p); f = f * f * (3.0 - 2.0 * f);
    return mix(mix(at(i), at(i + ivec2(1, 0)), f.x), mix(at(i + ivec2(0, 1)), at(i + ivec2(1, 1)), f.x), f.y);
}
float fbm(vec2 p, int n)
{
    float a = 0.5, s = 0.0, t = 0.0;
    for (int i = 0; i < n; i++, a *= 0.5)
    {
        s += a * vnoise(p); t += a;
        p = vec2(1.6 * p.x + 1.2 * p.y + 3.1, -1.2 * p.x + 1.6 * p.y + 7.7);
    }
    return s / t;
}
float ridge(vec2 p)
{
    float a = 0.5, s = 0.0, t = 0.0;
    for (int i = 0; i < 6; i++, a *= 0.5)
    {
        float r = 1.0 - abs(vnoise(p) * 2.0 - 1.0);
        s += a * r * r; t += a;
        p = vec2(1.6 * p.x + 1.2 * p.y + 1.3, -1.2 * p.x + 1.6 * p.y + 9.2);
    }
    return s / t;
}
float craters(vec2 p, float cell, float depth)
{
    float h = 0.0;
    ivec2 c = ivec2(floor(p / cell));
    for (int i = -1; i <= 1; i++)
        for (int j = -1; j <= 1; j++)
        {
            uint id = uint(c.x + i + 999) * 73856093u ^ uint(c.y + j + 999) * 19349663u;
            if (hash1(id) > 0.62) continue;
            float r = cell * (0.16 + 0.26 * hash1(id + 1u));
            vec2 o = (vec2(c + ivec2(i, j)) + 0.2 + 0.6 * vec2(hash1(id + 2u), hash1(id + 3u))) * cell;
            float d = length(p - o) / r;
            if (d > 2.0) continue;
            float bowl = d < 1.0 ? d * d - 1.0 : 0.0, rim = exp(-pow((d - 1.0) * 3.2, 2.0)) * 0.38;
            h += (bowl + rim) * depth * r / cell * 2.4;
        }
    return h;
}
float s01(float x) { x = clamp(x, 0.0, 1.0); return x * x * (3.0 - 2.0 * x); }
float coast(float z) { return 78.0 + 9.0 * sin(z * 0.021) + 5.0 * sin(z * 0.057 + 2.0) - 4.5 + 40.0 * sin(z * 0.0021); }
const float GROUND = -2.84, SEA = -3.39;
const vec2 TOWN = vec2(-195.0, -740.0);

float hills(vec2 p)
{
    float r = length(p), field = s01((length(p - vec2(190.0, 0.0)) - 34.0) / 60.0);
    if (planet == 0)
    {
        float k = field * s01((r - 150.0) / 170.0), far = s01((r - 700.0) / 1500.0);
        return GROUND + k * (craters(p, 260.0, 26.0) + craters(p + vec2(900.0, 0.0), 90.0, 8.0) + (fbm(p / 330.0, 5) - 0.45) * 34.0) +
               far * pow(fbm(p / 900.0 + vec2(5.0, 0.0), 4), 2.0) * 560.0;
    }
    if (planet == 1)
    {
        float k = field * s01((r - 150.0) / 200.0), far = s01((r - 420.0) / 1100.0);
        float dune = pow(1.0 - abs(sin(p.x * 0.021 + 3.0 * fbm(p / 210.0, 3) * 2.2 + p.y * 0.006)), 1.6) * 7.0;
        float m = fbm(p / 620.0 + vec2(2.0, 1.0), 5);
        float mesa = s01((m - 0.47) / 0.055) * 0.62 + s01((m - 0.57) / 0.05) * 0.38;
        return GROUND + k * (dune + (fbm(p / 120.0, 4) - 0.4) * 12.0) + far * mesa * 190.0;
    }
    float off = p.x - coast(p.y);
    if (off > 0.0) return SEA - min(off * 0.09, 16.0);
    float beach = s01((off + 16.0) / 16.0), inland = s01((-off - 14.0) / 420.0);
    float k = inland * s01((r - 205.0) / 260.0), far = inland * s01((r - 520.0) / 1500.0);
    float range = 0.35 + 0.65 * s01((fbm(p / 1500.0 + vec2(8.0, 0.0), 2) - 0.32) / 0.3);
    float h = mix(GROUND, SEA, beach) + k * fbm(p / 240.0, 4) * 30.0 + far * range * pow(ridge(p / 980.0 + vec2(4.0, 0.0)), 1.5) * (planet == 3 ? 520.0 : 400.0);
    return mix(h, mix(GROUND + 1.5, SEA, beach), 1.0 - s01((length(p - TOWN) - 225.0) / 190.0));
}

// Furrows that run down a slope: waves across it, a little different round every point of a loose grid.
// side = across the slope. Returns the height, -1..1, and which way it rises.
vec3 furrows(vec2 p, vec2 side)
{
    ivec2 i = ivec2(floor(p));
    vec2 f = fract(p);
    vec3 s = vec3(0.0);
    float w = 0.0;
    for (int a = -1; a <= 2; a++)
        for (int b = -1; b <= 2; b++)
        {
            ivec2 o = ivec2(a, b);
            vec2 d = f - vec2(o) - 0.5 * (vec2(at(i + o), at(i + o + ivec2(371, 97))) - 0.5);
            float k = exp(-2.0 * dot(d, d)), turn = 6.28318 * dot(d, side);
            s += vec3(cos(turn), -sin(turn) * 6.28318 * side) * k;
            w += k;
        }
    return s / w;
}
// Water takes most where it is steep, and every furrow feeds a larger one.
float worn(vec2 p, float h, float cell, float deep, float gentle, float steep)
{
    const float E = 5.0;
    vec2 g = vec2(hills(p + vec2(E, 0.0)) - h, hills(p + vec2(0.0, E)) - h) / E;
    float sum = 0.0;
    for (int i = 0; i < 6; i++)
    {
        float l = length(g);
        vec2 side = l > 1e-4 ? vec2(-g.y, g.x) / l : vec2(0.0);
        float k = smoothstep(gentle, steep, l);
        if (k <= 0.0) break;
        vec3 n = furrows(p / cell + float(i) * 13.7, side);
        sum += deep * k * (n.x * 0.5 - 0.5);
        g += deep * k * 0.5 * n.yz / cell;
        cell *= 0.52; deep *= 0.54;
    }
    return sum;
}

float shape(vec2 p)
{
    float h = hills(p), r = length(p);
    if (planet == 0)
    {
        float k = s01((length(p - vec2(190.0, 0.0)) - 34.0) / 60.0) * s01((r - 150.0) / 170.0);
        return h + k * (craters(p + 31.0, 41.0, 3.4) + craters(p + 7.0, 19.0, 1.5) + craters(p, 9.5, 0.7) + (fbm(p / 26.0, 4) - 0.5) * 2.2);
    }
    if (planet == 1)
    {
        float k = s01((length(p - vec2(190.0, 0.0)) - 34.0) / 60.0) * s01((r - 150.0) / 200.0);
        h += worn(p, h, 95.0, 26.0, 0.28, 0.95);
        // Old, half buried craters, and ripples the wind has left.
        h += k * (craters(p + 211.0, 170.0, 11.0) + craters(p + 60.0, 52.0, 3.0) + (fbm(p / 31.0, 4) - 0.5) * 2.4);
        return h + k * 0.30 * sin(p.x * 0.55 + 5.0 * fbm(p / 45.0, 3) + p.y * 0.12);
    }
    float inland = s01((coast(p.y) - p.x - 40.0) / 160.0) * s01((r - 230.0) / 200.0) * s01((length(p - TOWN) - 260.0) / 160.0);
    if (inland <= 0.0) return h;
    return h + inland * (worn(p, h, 165.0, 34.0, 0.17, 0.90) + (fbm(p / 44.0, 4) - 0.5) * 3.2);
}

float hash(vec2 p)
{
    vec3 q = fract(vec3(p.xyx) * 0.1031);
    q += dot(q, q.yzx + 33.33);
    return fract((q.x + q.y) * q.z);
}
float noise(vec2 p)
{
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash(i), hash(i + vec2(1, 0)), f.x), mix(hash(i + vec2(0, 1)), hash(i + vec2(1, 1)), f.x), f.y);
}
)GLSL" GROUND_GLSL R"GLSL(

void main()
{
    vec2 uv = gl_FragCoord.xy / size, p = (uv * 2.0 - 1.0) * half_;
    if (part == 0) { finalColor = vec4(shape(p), 0.0, 0.0, 1.0); return; }
    float h = textureLod(tall, uv, 0.0).r, e = 1.0 / float(textureSize(tall, 0).x);
    if (part == 2) { finalColor = vec4(h, textureLod(made, uv, 0.0).b, 0.0, 1.0); return; }
    if (part == 3)
    {
        vec4 m = textureLod(made, uv, log2(4096.0 / size));
        float a = hash(p), lod = log2(4096.0 / size);
        vec2 g = (m.xy * 255.0 - 128.0) / 127.0;
        vec3 c = groundTone(planet, p, textureLod(tall, uv, lod).r, sqrt(max(1.0 - dot(g, g), 0.0)), textureLod(made, uv, 5.0).xy, m.z, m.w, 2.0 * half_ / size);
        c = mix(c, vec3(0.44, 0.447, 0.424), (planet > 1 ? 0.6 : 0.0) * (1.0 - s01((length(p - TOWN) - 190.0) / 45.0)));
        finalColor = vec4(c, textureLod(tall, uv, lod).r);
        return;
    }
    vec2 g = vec2(textureLod(tall, uv - vec2(e, 0.0), 0.0).r - textureLod(tall, uv + vec2(e, 0.0), 0.0).r,
                  textureLod(tall, uv - vec2(0.0, e), 0.0).r - textureLod(tall, uv + vec2(0.0, e), 0.0).r) / (4.0 * e * half_);
    vec3 n = normalize(vec3(g.x, 1.0, g.y));
    float cut = clamp(0.5 + (textureLod(tall, uv, 4.5).r - h) * 0.07, 0.0, 1.0), wood = 0.0;
    if (planet > 1)
    {
        float off = p.x - coast(p.y), r = length(p), town = length(p - TOWN);
        // Trees stand on a small step in the ground as well: only a whole slope that is too steep stays bare.
        float w = 8.0 * e;
        vec2 slope = vec2(textureLod(tall, uv - vec2(w, 0.0), 3.0).r - textureLod(tall, uv + vec2(w, 0.0), 3.0).r,
                          textureLod(tall, uv - vec2(0.0, w), 3.0).r - textureLod(tall, uv + vec2(0.0, w), 3.0).r) / (4.0 * w * half_);
        float stiff = 0.8 * length(slope) + 0.2 * length(g);
        float much = fbm(p / 350.0 + 20.0, 5) + 0.10 * (cut - 0.5) + 0.07 * s01((h - 6.0) / 45.0) - 0.05 * s01((h - 70.0) / 60.0);
        wood = smoothstep(0.485, 0.550, much) * (1.0 - smoothstep(0.75, 1.20, stiff)) * (1.0 - smoothstep(88.0, 128.0, h + 34.0 * (fbm(p / 60.0, 3) - 0.5)));
        wood *= s01((-off - 55.0) / 90.0) * s01((r - 165.0) / 120.0) * s01((town - 262.0) / 50.0);
        // The road to the town stays clear.
        float t = clamp((-150.0 - p.y) / 375.0, 0.0, 1.0);
        if (p.y > -540.0 && p.y < 0.0) wood *= s01((abs(p.x - mix(-84.0, -155.0, t * t * (3.0 - 2.0 * t))) - 6.0) / 14.0);
    }
    float d = hash(gl_FragCoord.xy) - 0.5;          // spreads the steps of eight bits
    bool plain = dot(g, g) < 1e-9;
    finalColor = vec4((128.0 + 127.0 * n.xz + (plain ? 0.0 : d)) / 255.0, wood, cut);
}
)GLSL";

const int FINE = 4096, READ = 1536, ABOVE = 1024;
int g_world = -1;
float g_half = 1.0f;
unsigned g_map = 0, g_picture = 0;
std::vector<float> g_tall;
std::vector<unsigned char> g_wood;

template <class T> float Look(const std::vector<T> &v, float x, float z)
{
    if (v.empty()) return 0.0f;
    const float u = ClampF((x / g_half * 0.5f + 0.5f) * READ - 0.5f, 0.0f, READ - 1.001f), w = ClampF((z / g_half * 0.5f + 0.5f) * READ - 0.5f, 0.0f, READ - 1.001f);
    const int i = (int)u, j = (int)w;
    const T *a = &v[(size_t)j * READ + i], *b = a + READ;
    return LerpF(LerpF((float)a[0], (float)a[1], u - i), LerpF((float)b[0], (float)b[1], u - i), w - j);
}
} // namespace

namespace relief
{
void Unload()
{
    if (g_map) rlUnloadTexture(g_map);
    if (g_picture) rlUnloadTexture(g_picture);
    g_map = g_picture = 0;
    g_tall.clear(); g_wood.clear();
    g_world = -1;
}

bool Bake(int planet, float half)
{
    if (planet == g_world) return g_map > 0;
    Unload();
    g_world = planet; g_half = half;
    static Shader sh{};
    if (sh.id == 0) sh = LoadShaderFromMemory(nullptr, RELIEF_FS);
    if (sh.id == 0 || sh.id == rlGetShaderIdDefault()) return false;
    auto loc = [&](const char *n) { return GetShaderLocation(sh, n); };
    SetShaderValue(sh, loc("planet"), &planet, SHADER_UNIFORM_INT);
    SetShaderValue(sh, loc("half_"), &half, SHADER_UNIFORM_FLOAT);

    unsigned tall = 0, made = 0;
    auto run = [&](int part, int n, int format)
    {
        RenderTexture2D t{};
        t.id = rlLoadFramebuffer();
        t.texture = {rlLoadTexture(nullptr, n, n, format, 1), n, n, 1, format};
        rlEnableFramebuffer(t.id);
        rlFramebufferAttach(t.id, t.texture.id, RL_ATTACHMENT_COLOR_CHANNEL0, RL_ATTACHMENT_TEXTURE2D, 0);
        const bool ok = rlFramebufferComplete(t.id);
        rlDisableFramebuffer();
        if (!ok) { rlUnloadFramebuffer(t.id); rlUnloadTexture(t.texture.id); return 0u; }
        const float size = (float)n;
        SetShaderValue(sh, loc("part"), &part, SHADER_UNIFORM_INT);
        SetShaderValue(sh, loc("size"), &size, SHADER_UNIFORM_FLOAT);
        BeginTextureMode(t);
        rlDisableColorBlend();
        BeginShaderMode(sh);
        rlEnableShader(sh.id);
        const unsigned from[2] = {tall, made};
        for (int i = 0; i < 2; ++i)
        {
            int slot = 8 + i;
            rlActiveTextureSlot(slot); rlEnableTexture(from[i]);
            rlSetUniform(loc(i ? "made" : "tall"), &slot, SHADER_UNIFORM_INT, 1);
        }
        rlActiveTextureSlot(0);
        DrawRectangle(0, 0, n, n, WHITE);
        EndShaderMode();
        rlDrawRenderBatchActive();
        rlEnableColorBlend();
        EndTextureMode();
        rlUnloadFramebuffer(t.id);
        return t.texture.id;
    };
    auto smooth = [](unsigned id, int n, int format, int filter)
    {
        Texture2D t = {id, n, n, 1, format};
        GenTextureMipmaps(&t);
        SetTextureFilter(t, filter);
        SetTextureWrap(t, TEXTURE_WRAP_CLAMP);
    };
    const int R32 = PIXELFORMAT_UNCOMPRESSED_R32, RGBA8 = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8, RGBA32 = PIXELFORMAT_UNCOMPRESSED_R32G32B32A32, RGBA16 = PIXELFORMAT_UNCOMPRESSED_R16G16B16A16;
    tall = run(0, FINE, R32);
    if (!tall) return false;
    smooth(tall, FINE, R32, TEXTURE_FILTER_TRILINEAR);
    made = run(1, FINE, RGBA8);
    smooth(made, FINE, RGBA8, TEXTURE_FILTER_TRILINEAR);
    const unsigned read = run(2, READ, RGBA32);
    if (float *px = read ? (float *)rlReadTexturePixels(read, READ, READ, RGBA32) : nullptr)
    {
        g_tall.resize((size_t)READ * READ); g_wood.resize(g_tall.size());
        for (size_t i = 0; i < g_tall.size(); ++i) { g_tall[i] = px[i * 4]; g_wood[i] = (unsigned char)(255.0f * ClampF(px[i * 4 + 1], 0.0f, 1.0f)); }
        MemFree(px);
    }
    if (read) rlUnloadTexture(read);
    g_picture = run(3, ABOVE, RGBA16);
    if (g_picture) smooth(g_picture, ABOVE, RGBA16, TEXTURE_FILTER_TRILINEAR);
    rlUnloadTexture(tall);
    SetTextureFilter({made, FINE, FINE, 13, RGBA8}, TEXTURE_FILTER_ANISOTROPIC_8X);
    if (g_tall.empty()) { rlUnloadTexture(made); return false; }
    g_map = made;
    return true;
}
int World() { return g_map ? g_world : -1; }
float Half() { return g_half; }
float Height(float x, float z) { return Look(g_tall, x, z); }
float Wood(float x, float z) { return Look(g_wood, x, z) / 255.0f; }
unsigned Map() { return g_map; }
unsigned Picture() { return g_picture; }
}
