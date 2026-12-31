// The frame pipeline: shadow map -> HDR scene -> bloom -> tone curve -> FXAA.

#include "renderer.h"
#include "shaders.h"
#include "cloud_noise.h"
#include "site.h"
#include "relief.h"
#include "frame_time.h"
#include "util.h"
#include "raymath.h"
#include <condition_variable>
#include <cstring>
#include <mutex>
#include <thread>

namespace
{
// A shader plus where its uniforms are and what was last written to them: the same value is not sent twice. With
// hundreds of parts and twenty values each that is a good part of what a frame costs the processor.
// Names have to be plain text in the source, they are told apart by their address.
struct Program
{
    Shader sh{};
    struct Known { const char *name = nullptr; int loc = -1; };
    struct Value { float v[3] = {}; int n = 0; };
    std::vector<Known> known = std::vector<Known>(512);
    int names = 0;
    std::vector<Value> last;

    void Load(const char *vs, const char *fs, const char *name)
    {
        sh = LoadShaderFromMemory(vs, fs);
        known.assign(known.size(), Known{}); names = 0; last.clear();
        ok = sh.id > 0 && sh.id != rlGetShaderIdDefault();
        if (!ok) TraceLog(LOG_ERROR, "RENDER: shader '%s' failed to build", name);
    }
    int Loc(const char *n)
    {
        const size_t mask = known.size() - 1;
        size_t at = (((size_t)n >> 2) * 0x9E3779B1u >> 7) & mask;
        for (; known[at].name; at = (at + 1) & mask) if (known[at].name == n) return known[at].loc;
        const int loc = GetShaderLocation(sh, n);
        if (names < (int)mask) { known[at] = {n, loc}; ++names; }        // one place always stays empty, or the search would not end
        return loc;
    }
    void Send(const char *n, const void *v, int size, int type)
    {
        const int loc = Loc(n);
        if (loc < 0) return;
        if ((size_t)loc >= last.size()) last.resize((size_t)loc + 1);
        Value &w = last[(size_t)loc];
        if (w.n == size && memcmp(w.v, v, (size_t)size * 4) == 0) return;
        w.n = size; memcpy(w.v, v, (size_t)size * 4);
        SetShaderValue(sh, loc, v, type);
    }
    void F(const char *n, float v) { Send(n, &v, 1, SHADER_UNIFORM_FLOAT); }
    void I(const char *n, int v) { Send(n, &v, 1, SHADER_UNIFORM_INT); }
    void V2(const char *n, float x, float y) { float v[2] = {x, y}; Send(n, v, 2, SHADER_UNIFORM_VEC2); }
    void V3(const char *n, Vector3 v) { Send(n, &v, 3, SHADER_UNIFORM_VEC3); }
    bool ok = false;
};

struct Sprite { Vector3 pos; float size; Color col; int cell, rot; float key; float sun[4] = {1, 1, 1, 1}, open[4] = {1, 1, 1, 1}; Vector3 way = {0, 0, 0}; };       // light that gets through the rest of the cloud to each corner

const int SHADOW_SIZE = 4096;
const int BLOOM_LEVELS = 5;
const int SHADOW_SLOT = 10, FAR_SLOT = 16, SITE_SLOT = 17, LAMP_SLOT = 18, RELIEF_SLOT = 21;

Program world, water, depthOnly, early, lensPass, sky, body, smoke, glow, plume, holo, plasma, down, up, composite, meter, fxaa, aoPass, aoBlur, cloudShade, cloudMarch, cloudMix, upscale, sharpen;
RenderTexture2D large[2];            // the picture put together so far, and the one before
int largeAt = 0;
int mode = render::UPSCALE_OFF, step_ = 0;   // step_ = of the automatic one
float dice = 0.0f;                   // a different pattern of noise every frame
struct Look { Vector3 F, R, U, eye; float tx, ty; bool on = false; } lookNow, lookWas;
struct Body { Vector3 a, b; float r = 0.0f; } hullNow[2], hullWas[2];
bool cabinView = false, newView = true;
bool indoors = false, indoorsNow = false;
Vector3 indoorEye = {0, 0, 0}, indoorMoved = {0, 0, 0}, indoorNow[3] = {{0, 0, -1}, {1, 0, 0}, {0, 1, 0}}, indoorWas[3] = {{0, 0, -1}, {1, 0, 0}, {0, 1, 0}};
Vector2 indoorClip = {0.05f, 60.0f};
Vector2 shiftPx = {0, 0};            // of this frame, in pixels of the scene
Vector3 rayF;                        // the middle of the picture, for everything that is drawn ray by ray
Material material{};
Texture2D puffs{};
RenderTexture2D gauge[2]{};             // the exposure meter, this picture and the one before
int gaugeAt = 0;
float gaugeTime = -1.0f;
RenderTexture2D hdr{}, ldr{}, lens{}, ao[2]{}, bloom[BLOOM_LEVELS]{};
RenderTexture2D mirror{}, mirrorColor{};  // the second one is the first without its depth buffer
const int MIRROR_SLOT = 22, HASH_SLOT = 23;
unsigned hashTex = 0;
bool mirrorOn = false;               // the ground has a picture to mirror
float soaked = 0.0f;                 // what the water deluge has left on the pad
// The same numbers as hash() in the shaders, for whole numbers from -128 to 127, each with its neighbours to the right and above.
void MakeHashes()
{
    auto fr = [](float v) { return v - floorf(v); };
    auto hash = [&](int x, int y)
    {
        x = ((x + 128) & 255) - 128; y = ((y + 128) & 255) - 128;
        float a = fr(x * 0.1031f), b = fr(y * 0.1031f), c = a;
        const float d = a * (b + 33.33f) + b * (c + 33.33f) + c * (a + 33.33f);
        a += d; b += d; c += d;
        return fr((a + b) * c);
    };
    std::vector<float> t(256 * 256 * 4);
    for (int y = 0; y < 256; ++y)
        for (int x = 0; x < 256; ++x)
            for (int k = 0; k < 4; ++k) t[(size_t)((y * 256 + x) * 4 + k)] = hash(x + (k & 1), y + (k >> 1));
    hashTex = rlLoadTexture(t.data(), 256, 256, PIXELFORMAT_UNCOMPRESSED_R32G32B32A32, 1);
}
unsigned paintInto = 0, paintBack = 0, paintDepth = 0;     // where the flames are drawn: normally the scene
int paintW = 0, paintH = 0;
unsigned shadowFbo = 0, shadowTex = 0, farFbo = 0, farTex = 0;
Vector3 farSun = {0, 0, 0};
Matrix farVP{};

// Clouds. The march writes two layers and the distance it saw, at reduced size.
const float CLOUD_BASE = 320.0f, CLOUD_TOP = 620.0f;     // same as in cloud_shaders.cpp
const int SHADE_SIZE = 512, SHADE_SLOT = 12, SHAPE_SLOT = 13, DETAIL_SLOT = 14, MAP_SLOT = 15;
const float SHADE_REACH = 3000.0f;
CloudNoise noise3;
RenderTexture2D cloudShadeRT{}, hdrColor{};              // hdrColor: the scene without its depth buffer
unsigned cloudFbo = 0;
Texture2D cloudTex[3]{};                                 // behind, in front, distance
CloudLook clouds;
unsigned landTex = 0;
int landWorld = -1;
float landHalf = 1.0f;
float cloudPresence = 0.0f, cloudLow = 1.0f, cloudReach = 0.0f, cloudNear = 1.0f, cloudFar = 9000.0f;
Vector4 shadeArea = {0, 0, 1, 0};
int quality = 1;
bool strained = false;      // automatic upscaling, already at the smallest picture, and still far too slow: another game is running next to this one
bool bareGround = false;
bool inShadow = false, shadowOk = false, moonGround = false;
bool ahead = false, covered = false;     // only distances are being drawn; that has been done in this frame
bool inMirror = false;
float shadowDense = 20.0f;               // texels per unit of the shadow map that is being drawn

SceneEnv env;
Camera3D cam{};
Vector3 camF, camR, camU;
float shiftY = 0.0f, alt = 0.0f;
int W = 0, H = 0;         // window
int SW = 0, SH = 0;       // scene buffer
std::vector<Sprite> smokes, glows;
Vector3 shadowAt = {2.0f, 14.0f, -30.0f};
float shadowReach = 66.0f;
float travelA = 0.0f, travelB = 0.0f, travelMix = 0.0f;

float Lin(float v) { return powf(std::max(v, 0.0f), 2.2f); }
Vector3 Lin(Vector3 v) { return {Lin(v.x), Lin(v.y), Lin(v.z)}; }

RenderTexture2D LoadTarget(int w, int h, int format, bool depth)
{
    RenderTexture2D t{};
    w = std::max(w, 1); h = std::max(h, 1);
    t.id = rlLoadFramebuffer();
    t.texture = {rlLoadTexture(nullptr, w, h, format, 1), w, h, 1, format};
    rlEnableFramebuffer(t.id);
    rlFramebufferAttach(t.id, t.texture.id, RL_ATTACHMENT_COLOR_CHANNEL0, RL_ATTACHMENT_TEXTURE2D, 0);
    if (depth)
    {
        t.depth = {rlLoadTextureDepth(w, h, false), w, h, 1, 19};   // readable, for occlusion
        rlFramebufferAttach(t.id, t.depth.id, RL_ATTACHMENT_DEPTH, RL_ATTACHMENT_TEXTURE2D, 0);
    }
    if (!rlFramebufferComplete(t.id)) TraceLog(LOG_ERROR, "RENDER: framebuffer %dx%d incomplete", w, h);
    rlDisableFramebuffer();
    SetTextureFilter(t.texture, TEXTURE_FILTER_BILINEAR);
    SetTextureWrap(t.texture, TEXTURE_WRAP_CLAMP);
    return t;
}

// Everything whose size depends on how many pixels the scene has. The automatic upscaling keeps one set for each of its
// steps: making new ones in the middle of a flight costs four pictures.
struct Targets
{
    RenderTexture2D hdr{}, ldr{}, lens{}, ao[2]{}, hdrColor{};
    unsigned cloudFbo = 0;
    Texture2D cloudTex[3]{};
    int w = 0, h = 0;
};
std::vector<Targets> kept;

void Swap(Targets &t)
{
    std::swap(t.hdr, hdr); std::swap(t.ldr, ldr); std::swap(t.lens, lens); std::swap(t.hdrColor, hdrColor); std::swap(t.cloudFbo, cloudFbo);
    for (int i = 0; i < 2; ++i) std::swap(t.ao[i], ao[i]);
    for (int i = 0; i < 3; ++i) std::swap(t.cloudTex[i], cloudTex[i]);
    std::swap(t.w, SW); std::swap(t.h, SH);
}
void FreeSet()
{
    if (hdr.id) UnloadRenderTexture(hdr);
    if (ldr.id) UnloadRenderTexture(ldr);
    if (lens.id) UnloadRenderTexture(lens);
    for (auto &a : ao) { if (a.id) UnloadRenderTexture(a); a = RenderTexture2D{}; }
    hdr = ldr = lens = RenderTexture2D{};
    if (hdrColor.id) rlUnloadFramebuffer(hdrColor.id);
    if (cloudFbo) rlUnloadFramebuffer(cloudFbo);
    for (auto &t : cloudTex) { if (t.id) rlUnloadTexture(t.id); t = Texture2D{}; }
    hdrColor = RenderTexture2D{};
    cloudFbo = 0;
    SW = SH = 0;
}
void FreeTargets()
{
    FreeSet();
    for (Targets &t : kept) { Swap(t); FreeSet(); }
    kept.clear();
    for (auto &b : bloom) { if (b.id) UnloadRenderTexture(b); b = RenderTexture2D{}; }
    if (mirrorColor.id) rlUnloadFramebuffer(mirrorColor.id);
    if (mirror.id) UnloadRenderTexture(mirror);
    mirror = mirrorColor = RenderTexture2D{};
}
// Point a sampler at a slot raylib leaves alone.
void Attach(Program &p, const char *name, int slot, unsigned tex, bool solid = false)
{
    rlEnableShader(p.sh.id);
    rlActiveTextureSlot(slot);
    if (solid) BindTexture3D(tex); else rlEnableTexture(tex);
    rlSetUniform(p.Loc(name), &slot, SHADER_UNIFORM_INT, 1);
    rlActiveTextureSlot(0);
}

void MakeCloudTargets()
{
    // On a large screen the clouds stop growing, they are soft anyway.
    const float most = quality == 0 ? 640.0f : quality == 1 ? 960.0f : 1280.0f;
    const float k = std::min(quality == 0 ? 1.0f / 3.0f : quality == 1 ? 0.5f : 0.6667f, most / (float)std::max(W, 1));
    const float less = mode == render::UPSCALE_OFF ? 1.0f : std::min(0.72f * SW / std::max(W * k, 1.0f), 1.0f);      // the frames before help them too
    const int w = std::max((int)std::max(W * k * less, std::min(W * k, 640.0f)), 1), h = std::max((int)((float)H * w / std::max(W, 1)), 1);
    cloudFbo = rlLoadFramebuffer();
    rlEnableFramebuffer(cloudFbo);
    for (int i = 0; i < 3; ++i)
    {
        const int f = i == 2 ? PIXELFORMAT_UNCOMPRESSED_R32 : PIXELFORMAT_UNCOMPRESSED_R16G16B16A16;
        cloudTex[i] = {rlLoadTexture(nullptr, w, h, f, 1), w, h, 1, f};
        SetTextureFilter(cloudTex[i], i == 2 ? TEXTURE_FILTER_POINT : TEXTURE_FILTER_BILINEAR);
        SetTextureWrap(cloudTex[i], TEXTURE_WRAP_CLAMP);
        rlFramebufferAttach(cloudFbo, cloudTex[i].id, RL_ATTACHMENT_COLOR_CHANNEL0 + i, RL_ATTACHMENT_TEXTURE2D, 0);
    }
    rlEnableFramebuffer(cloudFbo);
    rlActiveDrawBuffers(3);
    if (!rlFramebufferComplete(cloudFbo)) TraceLog(LOG_ERROR, "RENDER: cloud buffer incomplete");

    hdrColor.id = rlLoadFramebuffer();
    hdrColor.texture = hdr.texture;
    rlEnableFramebuffer(hdrColor.id);
    rlFramebufferAttach(hdrColor.id, hdr.texture.id, RL_ATTACHMENT_COLOR_CHANNEL0, RL_ATTACHMENT_TEXTURE2D, 0);
    rlDisableFramebuffer();
}

// What all three cloud shaders share.
void CloudField(Program &p)
{
    Attach(p, "shapeTex", SHAPE_SLOT, noise3.shape, true);
    Attach(p, "detailTex", DETAIL_SLOT, noise3.detail, true);
    Attach(p, "mapTex", MAP_SLOT, noise3.map);
    p.F("cover", clouds.cover); p.F("storm", clouds.storm); p.F("drift", clouds.drift);
    p.F("lowDown", cloudLow); p.F("flown", travelA);
}

const float STEPS[] = {1.0f, 0.85f, 0.75f, 0.67f, 0.58f, 0.50f};      // of the automatic one
const float LEAST_LINES = 480.0f;    // it does not go below this many, or small windows turn to mush
int LastStep() { int s = 5; while (s > 0 && STEPS[s] * H < LEAST_LINES) --s; return s; }
float Share()
{
    switch (mode)
    {
        case render::UPSCALE_AUTO: return STEPS[step_];
        case render::UPSCALE_NATIVE: return 1.0f;
        case render::UPSCALE_QUALITY: return 0.67f;
        case render::UPSCALE_BALANCED: return 0.58f;
        case render::UPSCALE_PERFORMANCE: return 0.50f;
        default: return quality == 2 ? 1.5f : 1.0f;
    }
}
void Resize(int w, int h)
{
    static int drawn = -1;
    const float k = Share();
    const int sw = std::max((int)(w * k), 2), sh = std::max((int)(h * k), 2);
    const bool put = mode != render::UPSCALE_OFF;
    if (put != (large[0].id > 0) || large[0].texture.width != (put ? w : 0) || large[0].texture.height != (put ? h : 0))
    {
        for (auto &t : large) { if (t.id) UnloadRenderTexture(t); t = put ? LoadTarget(w, h, PIXELFORMAT_UNCOMPRESSED_R16G16B16A16, false) : RenderTexture2D{}; }
        newView = true;
    }
    const int kind = quality * 10 + put + 100 * (mode == render::UPSCALE_AUTO);
    const bool same = hdr.id && W == w && H == h && drawn == kind;
    if (same && SW == sw && SH == sh) return;
    auto make = [&](int cw, int ch)
    {
        SW = cw; SH = ch;
        for (auto &a : ao) a = LoadTarget(cw / 2, ch / 2, PIXELFORMAT_UNCOMPRESSED_R16G16B16A16, false);
        hdr = LoadTarget(cw, ch, PIXELFORMAT_UNCOMPRESSED_R16G16B16A16, true);
        ldr = LoadTarget(put ? cw : w, put ? ch : h, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8, false);
        lens = LoadTarget(cw / 2, ch / 2, PIXELFORMAT_UNCOMPRESSED_R16G16B16A16, false);
        SetTextureFilter(hdr.texture, TEXTURE_FILTER_BILINEAR);
        MakeCloudTargets();
    };
    if (same)                           // another step of the automatic one
    {
        for (Targets &t : kept) if (t.w == sw && t.h == sh) { Swap(t); return; }
        kept.emplace_back(); Swap(kept.back());
        make(sw, sh);
        return;
    }
    drawn = kind;
    FreeTargets();
    W = w; H = h;
    for (int i = 0; i < BLOOM_LEVELS; ++i)
        bloom[i] = LoadTarget(w >> (i + 1), h >> (i + 1), PIXELFORMAT_UNCOMPRESSED_R16G16B16A16, false);
    if (mode == render::UPSCALE_AUTO)
        for (int i = 0; i <= LastStep(); ++i)
        {
            const int cw = std::max((int)(w * STEPS[i]), 2), ch = std::max((int)(h * STEPS[i]), 2);
            if (cw == sw && ch == sh) continue;
            make(cw, ch);
            // Used once: only then does the driver really set them up.
            for (RenderTexture2D *t : {&hdr, &ldr, &lens, &ao[0], &ao[1]}) { BeginTextureMode(*t); ClearBackground(BLACK); EndTextureMode(); }
            { RenderTexture2D c{}; c.id = cloudFbo; c.texture = cloudTex[0]; BeginTextureMode(c); ClearBackground(BLACK); EndTextureMode(); }
            kept.emplace_back(); Swap(kept.back());
        }
    make(sw, sh);
}
// Four smoke puffs in one texture: rg = surface slope, a = density.
void MakePuffs()
{
    const int C = 128, S = C * 2;
    std::vector<float> d((size_t)S * S, 0.0f);
    auto vnoise = [](float x, float y, unsigned seed)
    {
        const int xi = (int)floorf(x), yi = (int)floorf(y);
        const float fx = Smooth01(x - xi), fy = Smooth01(y - yi);
        auto h = [&](int a, int b) { return Hash01((unsigned)(a + 512) * 7919u + (unsigned)(b + 512) * 104729u + seed * 31u); };
        return LerpF(LerpF(h(xi, yi), h(xi + 1, yi), fx), LerpF(h(xi, yi + 1), h(xi + 1, yi + 1), fx), fy);
    };
    for (int cell = 0; cell < 4; ++cell)
        for (int y = 0; y < C; ++y)
            for (int x = 0; x < C; ++x)
            {
                const float u = (x + 0.5f) / C * 2.0f - 1.0f, v = (y + 0.5f) / C * 2.0f - 1.0f;
                float n = 0.0f, a = 0.5f, f = 2.6f;
                for (int o = 0; o < 5; ++o, a *= 0.55f, f *= 2.05f)
                    n += a * vnoise(u * f + 11.0f, v * f + 5.0f, (unsigned)(cell * 97 + o * 13 + 1));
                const float r = sqrtf(u * u + v * v);
                const float edge = Smooth01((1.0f - r) / 0.62f);
                d[(size_t)((cell / 2) * C + y) * S + (cell % 2) * C + x] =
                    ClampF((edge * 1.42f - (1.0f - n) * 0.98f) * 1.45f, 0.0f, 1.0f) * Smooth01((1.0f - r) / 0.25f);
            }

    std::vector<unsigned char> px((size_t)S * S * 4);
    for (int y = 0; y < S; ++y)
        for (int x = 0; x < S; ++x)
        {
            const int x0 = std::max(x - 1, 0), x1 = std::min(x + 1, S - 1), y0 = std::max(y - 1, 0), y1 = std::min(y + 1, S - 1);
            const float gx = d[(size_t)y * S + x0] - d[(size_t)y * S + x1], gy = d[(size_t)y0 * S + x] - d[(size_t)y1 * S + x];
            unsigned char *p = &px[((size_t)y * S + x) * 4];
            p[0] = (unsigned char)(255.0f * ClampF(0.5f + gx * 4.0f, 0, 1));
            p[1] = (unsigned char)(255.0f * ClampF(0.5f + gy * 4.0f, 0, 1));
            p[2] = 255;
            p[3] = (unsigned char)(255.0f * d[(size_t)y * S + x]);
        }
    Image img = {px.data(), S, S, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
    puffs = LoadTextureFromImage(img);
    GenTextureMipmaps(&puffs);
    SetTextureFilter(puffs, TEXTURE_FILTER_TRILINEAR);
}

void SetLights(Program &p, const std::vector<PointLight> &L)
{
    float pos[16] = {}, col[12] = {};
    for (size_t i = 0; i < L.size() && i < 4; ++i)
    {
        pos[i * 4] = L[i].pos.x; pos[i * 4 + 1] = L[i].pos.y - shiftY; pos[i * 4 + 2] = L[i].pos.z;
        pos[i * 4 + 3] = L[i].reach;
        col[i * 3] = L[i].color.x; col[i * 3 + 1] = L[i].color.y; col[i * 3 + 2] = L[i].color.z;
    }
    SetShaderValueV(p.sh, p.Loc("lightPos"), pos, SHADER_UNIFORM_VEC4, 4);
    SetShaderValueV(p.sh, p.Loc("lightCol"), col, SHADER_UNIFORM_VEC3, 4);
    p.V3("sunDir", env.sunDir);
    p.V3("sunCol", env.sunCol);
    p.V3("ambUp", env.ambUp);
    p.V3("ambDown", env.ambDown);
}

float lampPos[16], lampCol[12];      // the same lights at their real height, for the clouds

void FullQuad(int w, int h)            // as far away as anything can be
{
    rlBegin(RL_QUADS);
    rlColor4ub(255, 255, 255, 255);
    rlTexCoord2f(0, 0); rlVertex3f(0, 0, -1.0f);
    rlTexCoord2f(0, 1); rlVertex3f(0, (float)h, -1.0f);
    rlTexCoord2f(1, 1); rlVertex3f((float)w, (float)h, -1.0f);
    rlTexCoord2f(1, 0); rlVertex3f((float)w, 0, -1.0f);
    rlEnd();
}

void Blit(const Texture2D &t, int w, int h)   // keeps render textures upright
{
    DrawTexturePro(t, {0, 0, (float)t.width, -(float)t.height}, {0, 0, (float)w, (float)h}, {0, 0}, 0, WHITE);
}

// Lay one sheet of clouds over the scene and carry on drawing into it.
void Overlay(int layer)
{
    Attach(cloudMix, "layer", SHAPE_SLOT, cloudTex[layer].id);
    Attach(cloudMix, "layerDepth", DETAIL_SLOT, cloudTex[2].id);
    Attach(cloudMix, "depthTex", SHADOW_SLOT, hdr.depth.id);
    cloudMix.V2("clip", cloudNear, cloudFar);
    cloudMix.V2("size", (float)SW, (float)SH);
    BeginTextureMode(hdrColor);
    BeginBlendMode(BLEND_ALPHA_PREMULTIPLY);
    BeginShaderMode(cloudMix.sh);
    FullQuad(SW, SH);
    EndShaderMode();
    EndBlendMode();
    EndTextureMode();
    // The shadow map goes back to its slot.
    rlActiveTextureSlot(SHADOW_SLOT);
    rlEnableTexture(shadowTex);
    rlActiveTextureSlot(0);
    BeginTextureMode(hdr);
}

void DrawSprites(std::vector<Sprite> &list)
{
    rlSetTexture(puffs.id);
    rlBegin(RL_QUADS);
    for (const Sprite &s : list)
    {
        Vector3 r = Vector3Scale(camR, s.size), u = Vector3Scale(camU, s.size);
        const float a = Vector3DotProduct(s.way, camR), b = Vector3DotProduct(s.way, camU), fast = sqrtf(a * a + b * b);
        if (fast > 0.5f)
        {
            const float longer = std::min(fast * 0.085f, 2.2f);
            r = Vector3Scale(Vector3Add(Vector3Scale(camR, b / fast), Vector3Scale(camU, -a / fast)), s.size / (1.0f + 0.30f * longer));
            u = Vector3Scale(Vector3Add(Vector3Scale(camR, a / fast), Vector3Scale(camU, b / fast)), s.size * (1.0f + longer));
        }
        const float tx = 2.0f * s.cell, ty = 2.0f * s.rot;
        rlColor4ub(s.col.r, s.col.g, s.col.b, s.col.a);
        rlNormal3f(s.sun[0], s.open[0], 0.0f);
        rlTexCoord2f(tx, ty);               rlVertex3f(s.pos.x - r.x - u.x, s.pos.y - r.y - u.y, s.pos.z - r.z - u.z);
        rlNormal3f(s.sun[1], s.open[1], 0.0f);
        rlTexCoord2f(tx + 1.0f, ty);        rlVertex3f(s.pos.x + r.x - u.x, s.pos.y + r.y - u.y, s.pos.z + r.z - u.z);
        rlNormal3f(s.sun[2], s.open[2], 0.0f);
        rlTexCoord2f(tx + 1.0f, ty + 1.0f); rlVertex3f(s.pos.x + r.x + u.x, s.pos.y + r.y + u.y, s.pos.z + r.z + u.z);
        rlNormal3f(s.sun[3], s.open[3], 0.0f);
        rlTexCoord2f(tx, ty + 1.0f);        rlVertex3f(s.pos.x - r.x + u.x, s.pos.y - r.y + u.y, s.pos.z - r.z + u.z);
    }
    rlEnd();
    rlSetTexture(0);
}

bool MakeSprite(Sprite &s, Vector3 pos, float size, Color c, float alpha, int cell, unsigned seed)
{
    pos.y -= shiftY;
    const Vector3 d = Vector3Subtract(pos, cam.position);
    const float depth = Vector3DotProduct(d, camF);
    if (alpha < 0.004f || depth < -size) return false;
    // Do not let a puff fill the whole screen when the camera flies through it.
    alpha *= ClampF((depth - 0.8f) / std::max(size * 0.9f, 1.0f), 0.0f, 1.0f);
    if (alpha < 0.004f) return false;
    c.a = (unsigned char)(255.0f * ClampF(alpha, 0.0f, 1.0f));
    s = {pos, size, c, cell, (int)((seed >> 3) & 63u), depth};
    return true;
}

// Big clouds shade themselves. All puffs go into a coarse box of density. Layer by layer, away from the sun
// and down from the sky, it adds up how much is in the way; the corners of the puffs look it up.
struct Puff { Vector3 pos; float size, a; };
struct Shade { std::vector<Puff> puffs; std::vector<float> box, sunny, sky; Vector3 from = {0, 0, 0}, sun = {0, 1, 0}; bool ok = false; };
const int NX = 72, NY = 30, NZ = 48;
const float CELL = 1.6f;

void FillShade(Shade &d)
{
    std::vector<float> &box = d.box, &sunny = d.sunny, &sky = d.sky;
    box.assign((size_t)NX * NY * NZ, 0.0f); sunny.assign(box.size(), 0.0f); sky.assign(box.size(), 0.0f);
    Vector3 mid = {0, 0, 0};
    float all = 0.0f, low = 1e9f;
    for (const Puff &s : d.puffs)
    {
        const float w = s.a * s.size * s.size;
        mid.x += s.pos.x * w; mid.z += s.pos.z * w; all += w; low = std::min(low, s.pos.y);
    }
    d.ok = all > 0.0f;
    if (!d.ok) return;
    const Vector3 from = d.from = {mid.x / all - 0.5f * NX * CELL, low - CELL, mid.z / all - 0.5f * NZ * CELL};
    for (const Puff &s : d.puffs)
    {
        const float R = std::max(0.62f * s.size, 0.8f * CELL), thick = s.a / 255.0f * 0.55f * s.size * s.size / (R * R * R);
        const float cx = (s.pos.x - from.x) / CELL, cy = (s.pos.y - from.y) / CELL, cz = (s.pos.z - from.z) / CELL, r = R / CELL;
        const int x0 = std::max((int)ceilf(cx - r), 0), x1 = std::min((int)floorf(cx + r), NX - 1), y0 = std::max((int)ceilf(cy - r), 0), y1 = std::min((int)floorf(cy + r), NY - 1),
                  z0 = std::max((int)ceilf(cz - r), 0), z1 = std::min((int)floorf(cz + r), NZ - 1);
        for (int z = z0; z <= z1; ++z)
            for (int y = y0; y <= y1; ++y)
                for (int x = x0; x <= x1; ++x)
                {
                    const float d2 = ((x - cx) * (x - cx) + (y - cy) * (y - cy) + (z - cz) * (z - cz)) / (r * r);
                    if (d2 < 1.0f) box[((size_t)z * NY + y) * NX + x] += thick * (1.0f - d2);
                }
    }
    auto sweep = [&](std::vector<float> &sum, Vector3 way)
    {
        const float l[3] = {way.x, way.y, way.z};
        const int N[3] = {NX, NY, NZ}, S[3] = {1, NX, NX * NY};
        const int a = fabsf(l[0]) > fabsf(l[1]) ? (fabsf(l[0]) > fabsf(l[2]) ? 0 : 2) : (fabsf(l[1]) > fabsf(l[2]) ? 1 : 2), b = (a + 1) % 3, c = (a + 2) % 3;
        const int side = l[a] > 0.0f ? 1 : -1;
        const float len = CELL / fabsf(l[a]), db = l[b] / fabsf(l[a]), dc = l[c] / fabsf(l[a]);
        const int ob = (int)floorf(db), oc = (int)floorf(dc);
        const float fb = db - ob, fc = dc - oc;
        for (int n = 1; n < N[a]; ++n)          // nothing in the outermost layer
        {
            const int i = side > 0 ? N[a] - 1 - n : n;
            for (int k = 0; k < N[c]; ++k)
                for (int j = 0; j < N[b]; ++j)
                {
                    auto get = [&](int jj, int kk) { if (jj < 0 || kk < 0 || jj >= N[b] || kk >= N[c]) return 0.0f; const size_t q = (size_t)(i + side) * S[a] + (size_t)jj * S[b] + (size_t)kk * S[c]; return sum[q] + len * box[q]; };
                    const int jj = j + ob, kk = k + oc;
                    sum[(size_t)i * S[a] + (size_t)j * S[b] + (size_t)k * S[c]] = LerpF(LerpF(get(jj, kk), get(jj + 1, kk), fb), LerpF(get(jj, kk + 1), get(jj + 1, kk + 1), fb), fc);
                }
        }
    };
    sweep(sunny, d.sun);
    sweep(sky, {0.0f, 1.0f, 0.0f});
}

// It is worked out next to the game, on a thread of its own: the picture uses what was finished last, a
// hundredth of a second old. Films and test pictures wait for it.
class ShadeWorker
{
    std::thread thread;
    std::mutex lock;
    std::condition_variable wake;
    Shade job;
    bool busy = false, done = false, quit = false;
public:
    Shade now;                  // what the picture uses
    float age = 9.0f;           // seconds since the smoke in there was looked at
    void Give(Shade &next, bool wait)
    {
        if (wait) { FillShade(next); std::swap(now, next); age = 0.0f; return; }
        std::unique_lock<std::mutex> hold(lock);
        if (!thread.joinable()) thread = std::thread([this]()
        {
            std::unique_lock<std::mutex> mine(lock);
            for (;;)
            {
                wake.wait(mine, [this]() { return busy || quit; });
                if (quit) return;
                mine.unlock(); FillShade(job); mine.lock();         // nobody else touches it while busy
                busy = false; done = true;
            }
        });
        if (busy) return;
        if (done) { std::swap(now, job); done = false; age = 0.0f; }
        std::swap(job, next);
        busy = true;
        wake.notify_one();
    }
    void Stop()
    {
        { std::lock_guard<std::mutex> hold(lock); quit = true; }
        wake.notify_one();
        if (thread.joinable()) thread.join();
    }
} shadeWorker;
bool exact = false;

void ShadeSmoke(std::vector<Sprite> &list)
{
    shadeWorker.age += GetFrameTime();
    if (list.size() < 80) return;
    static Shade next;
    next.puffs.clear();
    for (const Sprite &s : list) next.puffs.push_back({{s.pos.x, s.pos.y + shiftY, s.pos.z}, s.size, (float)s.col.a});       // real heights: the picture may be shifted differently by the time it is done
    next.sun = Vector3Normalize({env.sunDir.x, std::max(env.sunDir.y, 0.10f), env.sunDir.z});
    shadeWorker.Give(next, exact || shadeWorker.age > 0.25f || !shadeWorker.now.ok);
    const Shade &done = shadeWorker.now;
    if (!done.ok) return;
    const Vector3 from = {done.from.x, done.from.y - shiftY, done.from.z}, sun = next.sun.y > 0.0f ? next.sun : done.sun;
    auto at = [&](const std::vector<float> &from_, Vector3 p)
    {
        const float x = (p.x - from.x) / CELL, y = (p.y - from.y) / CELL, z = (p.z - from.z) / CELL;
        if (x < 0.0f || y < 0.0f || z < 0.0f || x >= NX - 1 || y >= NY - 1 || z >= NZ - 1) return 0.0f;
        const int i = (int)x, j = (int)y, k = (int)z;
        const float u = x - i, v = y - j, w = z - k;
        const float *b = &from_[((size_t)k * NY + j) * NX + i], *c = b + (size_t)NX * NY;
        return LerpF(LerpF(LerpF(b[0], b[1], u), LerpF(b[NX], b[NX + 1], u), v), LerpF(LerpF(c[0], c[1], u), LerpF(c[NX], c[NX + 1], u), v), w);
    };
    for (Sprite &s : list)
        for (int i = 0; i < 4; ++i)
        {
            // Corners at the edge of what is visible of the puff, a little on the side of the light.
            const float x = (i == 1 || i == 2 ? 0.6f : -0.6f) * s.size, y = (i > 1 ? 0.6f : -0.6f) * s.size, out = 0.35f * s.size;
            const Vector3 p = Vector3Add(s.pos, Vector3Add(Vector3Scale(camR, x), Vector3Scale(camU, y)));
            s.sun[i] = expf(-0.55f * at(done.sunny, Vector3Add(p, Vector3Scale(sun, out))));
            s.open[i] = 0.12f + 0.88f * expf(-0.30f * at(done.sky, {p.x, p.y + out, p.z}));
        }
}

} // namespace

namespace render
{
bool Init(const std::function<void(float)> &told)
{
    int made = 0;
    auto next = [&]() { if (told) told(made++ / 24.0f); };
    next(); world.Load(WORLD_VS, WORLD_FS, "world");
    next(); water.Load(WORLD_VS, WATER_FS, "water");
    next(); depthOnly.Load(WORLD_VS, DEPTH_FS, "depth");
    next(); early.Load(WORLD_VS, EARLY_FS, "early depth");
    next(); lensPass.Load(nullptr, LENS_FS, "lens");
    next(); sky.Load(nullptr, SKY_FS, "sky");
    next(); body.Load(nullptr, BODY_FS, "body");
    next(); smoke.Load(SPRITE_VS, SMOKE_FS, "smoke");
    next(); glow.Load(SPRITE_VS, GLOW_FS, "glow");
    next(); plume.Load(SPRITE_VS, PLUME_FS, "plume");
    next(); holo.Load(WORLD_VS, HOLO_FS, "holo");
    next(); plasma.Load(SPRITE_VS, PLASMA_FS, "plasma");
    next(); down.Load(nullptr, BLOOM_DOWN_FS, "bloom down");
    next(); up.Load(nullptr, BLOOM_UP_FS, "bloom up");
    next(); composite.Load(nullptr, COMPOSITE_FS, "composite");
    next(); meter.Load(nullptr, METER_FS, "meter");
    for (auto &g : gauge) g = LoadTarget(1, 1, PIXELFORMAT_UNCOMPRESSED_R16G16B16A16, false);
    next(); fxaa.Load(nullptr, FXAA_FS, "fxaa");
    next(); upscale.Load(nullptr, UPSCALE_FS, "upscale");
    next(); sharpen.Load(nullptr, SHARPEN_FS, "sharpen");
    next(); aoPass.Load(nullptr, AO_FS, "occlusion");
    next(); aoBlur.Load(nullptr, AO_BLUR_FS, "occlusion blur");

    next(); cloudShade.Load(nullptr, CLOUD_SHADOW_FS, "cloud shadow");
    next(); cloudMarch.Load(nullptr, CLOUD_FS, "clouds");
    next(); cloudMix.Load(nullptr, CLOUD_MIX_FS, "cloud layer");
    noise3 = MakeCloudNoise();
    cloudShadeRT = LoadTarget(SHADE_SIZE, SHADE_SIZE, PIXELFORMAT_UNCOMPRESSED_R16G16B16A16, false);

    material = LoadMaterialDefault();
    MakePuffs();

    shadowFbo = rlLoadFramebuffer();
    shadowTex = rlLoadTextureDepth(SHADOW_SIZE, SHADOW_SIZE, false);
    rlEnableFramebuffer(shadowFbo);
    rlFramebufferAttach(shadowFbo, shadowTex, RL_ATTACHMENT_DEPTH, RL_ATTACHMENT_TEXTURE2D, 0);
    shadowOk = rlFramebufferComplete(shadowFbo);
    farFbo = rlLoadFramebuffer();
    farTex = rlLoadTextureDepth(SHADOW_SIZE, SHADOW_SIZE, false);
    rlEnableFramebuffer(farFbo);
    rlFramebufferAttach(farFbo, farTex, RL_ATTACHMENT_DEPTH, RL_ATTACHMENT_TEXTURE2D, 0);
    if (!rlFramebufferComplete(farFbo)) TraceLog(LOG_ERROR, "RENDER: site shadow buffer incomplete");
    rlDisableFramebuffer();

    return world.ok && water.ok && depthOnly.ok && early.ok && lensPass.ok && sky.ok && body.ok && smoke.ok && glow.ok && plume.ok &&
           plasma.ok && down.ok && up.ok && composite.ok && fxaa.ok && upscale.ok && sharpen.ok && aoPass.ok && aoBlur.ok &&
           cloudShade.ok && cloudMarch.ok && cloudMix.ok;
}

void Exact(bool on) { exact = on; }

void Unload()
{
    shadeWorker.Stop();
    FreeTargets();
    for (auto &t : large) { if (t.id) UnloadRenderTexture(t); t = RenderTexture2D{}; }
    for (Program *p : {&world, &water, &depthOnly, &early, &lensPass, &sky, &body, &smoke, &glow, &plume, &holo, &plasma, &down, &up, &composite, &meter, &fxaa, &aoPass, &aoBlur, &cloudShade, &cloudMarch, &cloudMix, &upscale, &sharpen})
        if (p->ok) UnloadShader(p->sh);
    if (material.maps) MemFree(material.maps);
    material = Material{};
    UnloadTexture(puffs);
    UnloadRenderTexture(cloudShadeRT);
    FreeCloudNoise(noise3);
    site::Unload();
    if (farTex) rlUnloadTexture(farTex);
    if (farFbo) rlUnloadFramebuffer(farFbo);
    if (shadowTex) rlUnloadTexture(shadowTex);
    if (shadowFbo) rlUnloadFramebuffer(shadowFbo);
}

void BareGround(bool on) { bareGround = on; }
void GroundPicture(unsigned texture, int planet, float half) { landTex = texture; landWorld = planet; landHalf = half; }
void SetQuality(int level) { quality = std::max(0, std::min(level, 2)); }
int Quality() { return quality; }
bool Strained() { return strained; }
void SetUpscaling(int m) { mode = std::max(0, std::min(m, (int)UPSCALES - 1)); }
int Upscaling() { return mode; }
const char *UpscaleName(int m)
{
    static const char *NAMES[UPSCALES] = {"OFF", "AUTOMATIC", "NATIVE", "QUALITY", "BALANCED", "PERFORMANCE"};
    return NAMES[std::max(0, std::min(m, (int)UPSCALES - 1))];
}
void Hull(int which, Vector3 a, Vector3 b, float radius) { hullNow[which & 1] = {a, b, radius}; }
void Inside(bool cabin) { if (cabin != cabinView) newView = true; cabinView = cabin; }
void Indoors(const Camera3D &c, float nearP, float farP)
{
    if (!indoors || Vector3Distance(c.position, indoorEye) > 1.5f) newView = true;
    indoorMoved = Vector3Subtract(c.position, indoorEye); indoorEye = c.position; indoorClip = {nearP, farP}; indoors = true; indoorsNow = true;
    const float ty = tanf(c.fovy * DEG2RAD * 0.5f), tx = ty * W / std::max(H, 1);
    const Vector3 f = Vector3Normalize(Vector3Subtract(c.target, c.position)), r = Vector3Normalize(Vector3CrossProduct(f, c.up)), u = Vector3CrossProduct(r, f);
    for (int i = 0; i < 3; ++i) indoorWas[i] = indoorNow[i];
    indoorNow[0] = f; indoorNow[1] = Vector3Scale(r, tx); indoorNow[2] = Vector3Scale(u, ty);
}
void NewView() { newView = true; }
void Pace(float want)
{
    static const bool always = getenv("STARSHIP_TEST_STRAIN");             // tests
    if (always) strained = true;
    if (mode != UPSCALE_AUTO || want <= 0.0f) { strained = false; return; }
    // The time stamps of the graphics card also count the moments in which it waits for the processor, and with a picture
    // every 7 ms that is most of them. So what counts is whether the pictures really come too late. One step up is simply
    // tried out: if that was too much it goes back, and waits longer before the next try.
    const int MANY = 32;
    static float last32[MANY] = {}, late = 0.0f, easy = 0.0f, rest = 1.5f, tried = 99.0f, shut[6] = {}, wait[6] = {15, 15, 15, 15, 15, 15};
    static int seen = 0, slow = 0;                  // pictures since the last change, and how many too late in a row
    const int last = LastStep();
    step_ = std::min(step_, last);
    const float dt = GetFrameTime();
    auto afresh = [&](float pause) { seen = slow = 0; late = easy = 0.0f; rest = std::max(rest, pause); };
    for (float &s : shut) s = std::max(s - dt, 0.0f);
    rest = std::max(rest - dt, 0.0f); tried += dt;
    if (dt > 0.2f) { afresh(0.5f); return; }        // loading, or the window was moved
    if (rest > 0.0f) return;
    last32[seen++ % MANY] = dt * 1000.0f;
    if (seen < MANY) return;
    // The average of the last pictures; a single one that took very long is something else and counts like the next one.
    float sum = 0.0f, most = 0.0f, second = 0.0f;
    for (float t : last32) { sum += t; if (t > most) { second = most; most = t; } else second = std::max(second, t); }
    const float took = (sum - most + second) / MANY;
    // At the end of that road the extras go: soft edges of shadows, trees far away, the meadow. They come back when there is room.
    static float hard = 0.0f, room = 0.0f;
    if (step_ == last && last > 0 && took > 1.38f * want) { hard += dt; room = 0.0f; } else { hard = 0.0f; room = took < 1.12f * want || step_ < last ? room + dt : 0.0f; }
    if (!strained && hard > 2.0f) { strained = true; room = 0.0f; if (getenv("STARSHIP_TEST_STAGES")) TraceLog(LOG_INFO, "PACE: strained, %.1f ms", took); }
    if (strained && room > 8.0f && !always) { strained = false; hard = 0.0f; if (getenv("STARSHIP_TEST_STAGES")) TraceLog(LOG_INFO, "PACE: at ease, %.1f ms", took); }
    if (took > 1.03f * want) { ++slow; late += dt; } else { slow = 0; late = 0.0f; }
    easy = took < 1.012f * want && step_ > 0 && shut[step_ - 1] <= 0.0f ? easy + dt : 0.0f;
    if (slow > MANY && late > 0.4f && step_ < last)          // for so long that none of the pictures is from before
    {
        if (tried < 6.0f) { shut[step_] = wait[step_]; wait[step_] = std::min(2.0f * wait[step_], 120.0f); }
        const float from = STEPS[step_];
        while (step_ < last) { ++step_; const float q = STEPS[step_] / from; if (took * (0.45f + 0.55f * q * q) < 0.97f * want) break; }
        tried = 99.0f;
        afresh(0.25f);
    }
    else if (easy > 2.0f) { --step_; tried = 0.0f; afresh(0.25f); }
}
float Scale() { return W > 0 ? (float)SW / (float)W : 1.0f; }
const SceneEnv &Env() { return env; }

void Prepare(const SceneEnv &e, const std::vector<PointLight> &lights,
             const Camera3D &c, float originY, float altitude, int w, int h)
{
    env = e;
    env.sunDir = Vector3Normalize(env.sunDir);
    for (int i = 0; i < 4; ++i)
    {
        const PointLight L = i < (int)lights.size() ? lights[i] : PointLight{{0, 0, 0}, 0.0f, {0, 0, 0}};
        lampPos[i * 4] = L.pos.x; lampPos[i * 4 + 1] = L.pos.y; lampPos[i * 4 + 2] = L.pos.z; lampPos[i * 4 + 3] = L.reach;
        lampCol[i * 3] = L.color.x; lampCol[i * 3 + 1] = L.color.y; lampCol[i * 3 + 2] = L.color.z;
    }
    cam = c;
    shiftY = originY;
    alt = altitude;
    camF = Vector3Normalize(Vector3Subtract(cam.target, cam.position));
    camR = Vector3Normalize(Vector3CrossProduct(camF, cam.up));
    camU = Vector3CrossProduct(camR, camF);
    smokes.clear();
    glows.clear();
    covered = false;
    Resize(w, h);

    // A little to the side, differently every frame: Halton, bases 2 and 3.
    {
        static unsigned count = 0;
        rayF = camF; shiftPx = {0, 0}; dice = 0.0f;
        const float ty = tanf(cam.fovy * 0.5f * DEG2RAD), tx = ty * (float)W / (float)H;
        if (mode != UPSCALE_OFF)
        {
            auto halton = [](unsigned i, unsigned base) { float f = 1.0f, r = 0.0f; for (; i; i /= base) { f /= base; r += f * (i % base); } return r; };
            const float more = (float)W / (float)SW;
            const unsigned round = (unsigned)std::max(8.0f, std::min(ceilf(8.0f * more * more), 32.0f));
            ++count;
            shiftPx = {halton(count % round + 1, 2) - 0.5f, halton(count % round + 1, 3) - 0.5f};
            dice = fmodf((count % 1024) * 0.61803399f, 1.0f);
            const float x = 2.0f * shiftPx.x / SW, y = 2.0f * shiftPx.y / SH;
            rayF = Vector3Subtract(camF, Vector3Add(Vector3Scale(camR, tx * x), Vector3Scale(camU, ty * y)));
            ShiftPicture(x, y);
        }
        else ShiftPicture(0.0f, 0.0f);
        lookNow = {camF, camR, camU, {cam.position.x, cam.position.y + shiftY, cam.position.z}, tx, ty, true};
        for (Program *p : {&world, &water, &plume, &plasma, &aoPass, &cloudMarch}) p->F("dice", dice);
    }

    // From higher up the ground lies under the same blue haze as the planet around it (main() in SKY_FS).
    {
        const float space = Smooth01((alt - 500.0f) / 3000.0f), up = expf(-std::max(alt, 0.0f) / 780.0f);
        const Vector3 limb = Vector3Scale(env.world == 1 ? Vector3{0.80f, 0.52f, 0.36f} : env.world == 3 ? Vector3{0.30f, 0.75f, 0.72f} : Vector3{0.32f, 0.60f, 1.0f}, LerpF(0.12f, 1.0f, 1.0f - env.night));
        const float atm = env.space ? 0.0f : env.atm;
        const Vector4 haze = {atm * (1.0f - up) * 0.20f, atm * up / 14000.0f, Smooth01((alt - 300.0f) / 1200.0f), space};
        for (Program *p : {&world, &water, &cloudMarch})
        {
            SetShaderValue(p->sh, p->Loc("haze"), &haze, SHADER_UNIFORM_VEC4);
            p->V3("hazeNear", env.zenith); p->V3("hazeFar", env.horizon); p->V3("hazeLimb", limb);
        }
    }

    // What the steel mirrors: sky above, ground below; in space the sky is
    // black and the lit planet underneath takes over.
    const float air = expf(-std::max(alt, 0.0f) / 780.0f);
    const float day = LerpF(1.0f, 0.08f, env.night);
    // Grass would tint the steel green, so the mirrored ground is greyed down.
    const Vector3 gl = Lin(env.ground);
    const float gm = (gl.x + gl.y + gl.z) / 3.0f;
    const Vector3 groundEnv = Vector3Lerp(gl, {gm, gm, gm}, 0.6f);
    const Vector3 hz = Lin(env.horizon), zn = Lin(env.zenith);
    const Vector3 planet = Vector3Scale(env.world == 2 || env.world == 3 ? Vector3{0.30f, 0.42f, 0.60f}
                                                                       : Lin(env.ground), day);
    world.V3("envHorizon", Vector3Lerp(Vector3Scale(planet, 0.5f), hz, air));
    water.V3("envHorizon", hz); water.V3("envZenith", Vector3Scale(zn, 0.95f));
    water.V3("camPos", cam.position); water.F("originY", shiftY);
    water.V3("fogCol", hz); water.F("fogK", env.fogK * air);
    water.F("time", (float)SceneTime()); water.F("shadowOn", 0.0f);
    SetLights(water, lights);
    world.F("sea", HasSea(env.world) ? 1.0f : 0.0f);
    world.I("biome", env.world);
    world.F("reliefHalf", relief::World() == env.world ? relief::Half() : 0.0f);
    Attach(world, "reliefTex", RELIEF_SLOT, relief::Map());
    if (!hashTex) MakeHashes();
    Attach(world, "hashTex", HASH_SLOT, hashTex);
    world.V3("envZenith", Vector3Scale(zn, air * 0.9f + 0.02f));
    world.V3("envGround", Vector3Lerp(planet, Vector3Scale(groundEnv, 1.1f * day), air));

    world.V3("camPos", cam.position);
    world.F("originY", shiftY);
    world.V3("fogCol", hz);
    world.F("fogK", env.fogK * air);
    world.F("lampGlow", LerpF(0.6f, 5.0f, env.night));
    world.F("bare", bareGround ? 1.0f : 0.0f);
    world.V2("gale", env.dust, fmodf((float)SceneTime(), 3600.0f));
    world.F("rain", env.wet); world.F("soak", soaked); world.F("soft", quality > 0 && !strained ? 1.0f : 0.0f);
    world.F("shadowOn", 0.0f);
    world.F("clipY", -1e9f);
    world.F("fill", 0.40f * (1.0f - air * ClampF(env.space ? 0.0f : 1.6f * env.atm, 0.0f, 1.0f)));
    SetLights(world, lights);

    SetLights(smoke, lights);
    smoke.V3("camR", camR); smoke.V3("camU", camU); smoke.V3("camF", camF);
    smoke.V3("camPos", cam.position);
    smoke.V2("resolution", (float)SW, (float)SH);
    smoke.F("softOn", 0.0f); smoke.F("murk", env.dust > 0.0f ? 0.8f * env.fogK * air : 0.0f);
    glow.F("gain", 2.4f);
}

void PlanetTravel(float a, float b, float mix) { travelA = a; travelB = b; travelMix = mix; }
void ShadowFocus(Vector3 centre, float reach) { shadowAt = centre; shadowReach = reach; }

void ShadowPass(const std::function<void()> &drawSolids)
{
    if (quality == 0 || !shadowOk || alt > 420.0f) return;

    // The box covers the pad, the tower and the assembly building, or the landing offshore.
    const float R = shadowReach;
    const Vector3 focus = {shadowAt.x, shadowAt.y - shiftY, shadowAt.z};
    const Vector3 eye = Vector3Add(focus, Vector3Scale(env.sunDir, 140.0f));
    const Matrix view = MatrixLookAt(eye, focus, {0, 1, 0});
    const Matrix proj = MatrixOrtho(-R, R, -R, R, 10.0, 290.0);

    rlDrawRenderBatchActive();
    const Matrix oldProj = rlGetMatrixProjection(), oldView = rlGetMatrixModelview();
    rlEnableFramebuffer(shadowFbo);
    rlViewport(0, 0, SHADOW_SIZE, SHADOW_SIZE);
    rlEnableDepthTest();
    rlClearScreenBuffers();
    rlSetMatrixProjection(proj);
    rlSetMatrixModelview(view);

    inShadow = true; shadowDense = SHADOW_SIZE / (2.0f * R);
    drawSolids();
    inShadow = false;

    rlDrawRenderBatchActive();
    rlDisableDepthTest();
    rlDisableFramebuffer();
    rlViewport(0, 0, rlGetFramebufferWidth(), rlGetFramebufferHeight());
    rlSetMatrixProjection(oldProj);
    rlSetMatrixModelview(oldView);

    SetShaderValueMatrix(world.sh, world.Loc("lightVP"), MatrixMultiply(view, proj));
    world.F("shadowOn", 1.0f);
    SetShaderValueMatrix(water.sh, water.Loc("lightVP"), MatrixMultiply(view, proj));
    water.F("shadowOn", 1.0f);
}

void SiteShadow(const std::function<void()> &drawStatic, bool changed)
{
    const bool on = quality > 0 && shadowOk && alt < 420.0f;
    static bool stale = false;          // built while nobody was near enough to see it
    stale = stale || changed;
    if (on && (stale || Vector3Distance(farSun, env.sunDir) > 0.002f))
    {
        farSun = env.sunDir;
        stale = false;
        const float R = 112.0f, keep = shiftY;
        const Vector3 focus = {-18.0f, 8.0f, -40.0f}, eye = Vector3Add(focus, Vector3Scale(env.sunDir, 170.0f));
        const Matrix view = MatrixLookAt(eye, focus, {0, 1, 0}), proj = MatrixOrtho(-R, R, -R, R, 10.0, 340.0);
        rlDrawRenderBatchActive();
        const Matrix oldProj = rlGetMatrixProjection(), oldView = rlGetMatrixModelview();
        rlEnableFramebuffer(farFbo);
        rlViewport(0, 0, SHADOW_SIZE, SHADOW_SIZE);
        rlEnableDepthTest();
        rlClearScreenBuffers();
        rlSetMatrixProjection(proj);
        rlSetMatrixModelview(view);
        shiftY = 0.0f;                  // this map is kept, so it uses real positions
        inShadow = true; shadowDense = SHADOW_SIZE / (2.0f * R);
        drawStatic();
        inShadow = false;
        rlDrawRenderBatchActive();
        shiftY = keep;
        rlDisableDepthTest();
        rlDisableFramebuffer();
        rlViewport(0, 0, rlGetFramebufferWidth(), rlGetFramebufferHeight());
        rlSetMatrixProjection(oldProj);
        rlSetMatrixModelview(oldView);
        farVP = MatrixMultiply(view, proj);
    }
    SetShaderValueMatrix(world.sh, world.Loc("farVP"), farVP);
    world.F("farOn", on ? 1.0f : 0.0f);
    Attach(world, "farShadow", FAR_SLOT, farTex);
    Attach(world, "siteMap", SITE_SLOT, site::GroundMap());
    Attach(world, "siteLight", LAMP_SLOT, site::LightMap());
}

void Clouds(const CloudLook &look)
{
    clouds = look;
    const float high = cam.position.y + shiftY;
    cloudPresence = (look.on && noise3.ok) ? 1.0f - Smooth01((high - 3500.0f) / 3300.0f) : 0.0f;      // above, they are painted on the planet
    cloudLow = 1.0f - Smooth01((high - 2000.0f) / 2500.0f);
    cloudReach = 7000.0f + 2.0f * std::max(high, 0.0f);

    // Shadow of the layer, for the ground, the sea, the vehicles and the sunbeams.
    shadeArea = {0, 0, SHADE_REACH, 0};
    if (cloudPresence > 0.0f && high < 2000.0f && env.sunDir.y > 0.05f)
    {
        const float up = std::max(env.sunDir.y, 0.12f), rise = std::max(CLOUD_BASE - std::max(high, 0.0f), 0.0f) / up;
        shadeArea = {cam.position.x + env.sunDir.x * rise, cam.position.z + env.sunDir.z * rise, SHADE_REACH, 1.0f};
        CloudField(cloudShade);
        cloudShade.V3("sunDir", env.sunDir);
        cloudShade.V3("area", {shadeArea.x, shadeArea.y, shadeArea.z});
        BeginTextureMode(cloudShadeRT);
        rlDisableColorBlend();
        BeginShaderMode(cloudShade.sh);
        FullQuad(SHADE_SIZE, SHADE_SIZE);
        EndShaderMode();
        rlEnableColorBlend();
        EndTextureMode();
    }
    // Under a closed sky the light is already dimmed as a whole.
    const float depth = LerpF(0.80f, 0.35f, env.overcast) * cloudPresence;
    for (Program *p : {&world, &water})
    {
        Attach(*p, "cloudShade", SHADE_SLOT, cloudShadeRT.texture.id);
        SetShaderValue(p->sh, p->Loc("shadeArea"), &shadeArea, SHADER_UNIFORM_VEC4);
        p->F("shadeDepth", shadeArea.w > 0.5f ? depth : 0.0f);
    }
    smoke.F("veil", 0.0f); glow.F("veil", 0.0f);
    Attach(world, "mirrorMap", MAP_SLOT, noise3.map);
    world.V3("mirrorSky", {std::min(clouds.cover, 1.1f), clouds.drift, look.on && noise3.ok && !env.space ? cloudPresence * cloudLow : 0.0f});
}

void CloudsBehind(float nearP, float farP, float split)
{
    if (cloudPresence <= 0.0f) return;
    cloudNear = nearP; cloudFar = farP;
    EndTextureMode();

    Program &p = cloudMarch;
    CloudField(p);
    Attach(p, "depthTex", SHADOW_SLOT, hdr.depth.id);
    Attach(p, "shadeTex", SHADE_SLOT, cloudShadeRT.texture.id);
    SetShaderValue(p.sh, p.Loc("shadeArea"), &shadeArea, SHADER_UNIFORM_VEC4);
    const int cw = cloudTex[0].width, ch = cloudTex[0].height;
    p.V2("size", (float)cw, (float)ch); p.V2("clip", nearP, farP);
    p.V3("camF", rayF); p.V3("camR", camR); p.V3("camU", camU);
    p.F("tanF", tanf(cam.fovy * 0.5f * DEG2RAD)); p.F("aspect", (float)W / (float)H);
    p.V3("eye", {cam.position.x, cam.position.y + shiftY, cam.position.z});
    p.F("split", split); p.F("reach", cloudReach); p.F("presence", cloudPresence);
    p.I("steps", quality == 0 ? 44 : quality == 1 ? 72 : 110);
    p.I("sunSteps", quality == 0 ? 3 : quality == 1 ? 4 : 6);
    SetLights(p, {});
    {
        // Real heights in here, so the lamps must not be shifted.
        p.V3("sunCol", Vector3Scale(env.sunCol, 1.0f / (1.0f - 0.86f * env.overcast)));
        SetShaderValueV(p.sh, p.Loc("lightPos"), lampPos, SHADER_UNIFORM_VEC4, 4);
        SetShaderValueV(p.sh, p.Loc("lightCol"), lampCol, SHADER_UNIFORM_VEC3, 4);
    }
    const float air = expf(-std::max(alt, 0.0f) / 780.0f);
    p.V3("fogCol", Lin(env.horizon)); p.F("fogK", env.fogK * air);
    p.F("beams", shadeArea.w > 0.5f ? 7.0e-5f * ClampF(clouds.cover * 1.6f, 0.0f, 1.0f) * (1.0f - 0.7f * env.night) : 0.0f);
    SetShaderValue(p.sh, p.Loc("bolt"), &clouds.bolt, SHADER_UNIFORM_VEC4);

    RenderTexture2D rt{};
    rt.id = cloudFbo; rt.texture = cloudTex[0];
    BeginTextureMode(rt);
    rlDisableColorBlend();
    BeginShaderMode(p.sh);
    FullQuad(cw, ch);
    EndShaderMode();
    rlEnableColorBlend();
    EndTextureMode();

    Overlay(0);

    // Lamps and smoke on the ground, seen from above the layer, are covered by it.
    const float eye = cam.position.y + shiftY;
    for (Program *s : {&smoke, &glow})
    {
        Attach(*s, "veilTex", SHADE_SLOT, cloudTex[0].id);
        s->F("veil", eye > CLOUD_BASE ? 1.0f : 0.0f);
        s->F("veilBelow", CLOUD_BASE - shiftY);
        s->V2("resolution", (float)SW, (float)SH);
    }
}

void CloudsFront()
{
    if (cloudPresence <= 0.0f) return;
    EndTextureMode();
    Overlay(1);
}

void Soak(float much) { soaked = much; }
void NoMirror() { mirrorOn = false; for (Program *p : {&world, &water}) p->F("mirrorOn", 0.0f); }

void Mirror(float y, bool all, float nearP, float farP, const std::function<void(bool)> &solids, const std::function<void()> &fire)
{
    static int turn = 0; static Vector3 wasAt{}, wasF{}; static float wasY = 1e9f;
    const float h = y - shiftY;
    if (quality == 0 || cam.position.y < h + 0.2f || fabsf(camR.y) > 0.02f) { NoMirror(); return; }
    // Every other frame will do for something that lies in rippling water, as long as the camera does not jump.
    const bool same = mirrorOn && mirror.id && quality < 2 && wasY == y && Vector3Distance(Eye(), wasAt) < 1.0f && Vector3DotProduct(camF, wasF) > 0.9995f;
    if (same && (++turn & (strained ? 3 : 1)))
    {
        world.F("mirrorY", h);
        for (Program *p : {&world, &water}) p->V2("sceneSize", (float)SW, (float)SH);        // the picture may just have become smaller
        water.V3("camR", camR);
        return;
    }
    wasAt = Eye(); wasF = camF; wasY = y;
    NoMirror();
    mirrorOn = true;
    if (!mirror.id)
    {
        mirror = LoadTarget(W / 3, H / 3, PIXELFORMAT_UNCOMPRESSED_R16G16B16A16, true);
        mirrorColor.id = rlLoadFramebuffer(); mirrorColor.texture = mirror.texture;
        rlEnableFramebuffer(mirrorColor.id);
        rlFramebufferAttach(mirrorColor.id, mirror.texture.id, RL_ATTACHMENT_COLOR_CHANNEL0, RL_ATTACHMENT_TEXTURE2D, 0);
        rlDisableFramebuffer();
        RemakeMipmaps(mirror.texture.id);
        SetTextureFilter(mirror.texture, TEXTURE_FILTER_TRILINEAR);
        rlTextureParameters(mirror.texture.id, RL_TEXTURE_MIN_FILTER, RL_TEXTURE_FILTER_MIP_LINEAR);
    }
    // The eye as far below the water as it is above. That picture is what the water shows, upside down.
    const Camera3D keep = cam;
    const Vector3 F = camF, R = camR, U = camU;
    const float n0 = cloudNear, f0 = cloudFar, sx = 2.0f * shiftPx.x / SW, sy = 2.0f * shiftPx.y / SH;
    cam.position.y = 2.0f * h - cam.position.y; cam.target.y = 2.0f * h - cam.target.y; cam.up = {0, 1, 0};
    camF = Vector3Normalize(Vector3Subtract(cam.target, cam.position)); camR = Vector3Normalize(Vector3CrossProduct(camF, cam.up)); camU = Vector3CrossProduct(camR, camF);
    std::vector<Sprite> smokesNow, glowsNow;
    std::swap(smokes, smokesNow); std::swap(glows, glowsNow);
    cloudNear = nearP; cloudFar = farP;
    ShiftPicture(0.0f, 0.0f);
    world.V3("camPos", cam.position); world.F("clipY", h + 0.02f);
    paintInto = mirrorColor.id; paintBack = mirror.id; paintDepth = mirror.depth.id; paintW = mirror.texture.width; paintH = mirror.texture.height;

    BeginTextureMode(mirror);
    ClearBackground(BLANK);
    rlEnableShader(world.sh.id);
    int slot = SHADOW_SLOT;
    rlActiveTextureSlot(slot); rlEnableTexture(shadowTex);
    rlSetUniform(world.Loc("shadowMap"), &slot, SHADER_UNIFORM_INT, 1);
    rlActiveTextureSlot(0);
    BeginMode3DEx(cam, nearP, farP);
    inMirror = true;
    solids(all);
    inMirror = false;
    rlDrawRenderBatchActive();
    fire();
    FlushGlow();
    EndMode3D();
    EndTextureMode();
    RemakeMipmaps(mirror.texture.id);

    paintInto = 0;
    cam = keep; camF = F; camR = R; camU = U; cloudNear = n0; cloudFar = f0;
    std::swap(smokes, smokesNow); std::swap(glows, glowsNow);
    ShiftPicture(mode != UPSCALE_OFF ? sx : 0.0f, mode != UPSCALE_OFF ? sy : 0.0f);
    world.V3("camPos", cam.position); world.F("clipY", -1e9f);
    for (Program *p : {&world, &water})
    {
        Attach(*p, "mirrorTex", MIRROR_SLOT, mirror.texture.id);
        p->F("mirrorOn", 1.0f); p->V2("sceneSize", (float)SW, (float)SH);
    }
    world.F("mirrorY", h);
    water.V3("camR", camR); water.F("tanF", tanf(cam.fovy * 0.5f * DEG2RAD));
}

void BeginScene()
{
    BeginTextureMode(hdr);
    ClearBackground(BLACK);

    // Park the shadow map in a slot raylib does not use.
    rlEnableShader(world.sh.id);
    int slot = SHADOW_SLOT;
    rlActiveTextureSlot(slot);
    rlEnableTexture(shadowTex);
    rlSetUniform(world.Loc("shadowMap"), &slot, SHADER_UNIFORM_INT, 1);
    rlEnableShader(water.sh.id);
    rlSetUniform(water.Loc("shadowMap"), &slot, SHADER_UNIFORM_INT, 1);
    rlActiveTextureSlot(0);
}

void SolidFirst(const std::function<void()> &draw)
{
    rlDrawRenderBatchActive();
    rlColorMask(false, false, false, false);
    ahead = true;
    draw();
    ahead = false;
    rlDrawRenderBatchActive();
    rlColorMask(true, true, true, true);
    covered = true;
}

void DrawSky()
{
    sky.V2("resolution", (float)SW, (float)SH);
    sky.F("fine", std::min((float)SW / (float)W, 1.0f));
    sky.V3("camF", rayF); sky.V3("camR", camR); sky.V3("camU", camU);
    sky.F("tanF", tanf(cam.fovy * 0.5f * DEG2RAD));
    sky.F("altitude", env.skyHigh >= 0.0f ? env.skyHigh : cam.position.y + shiftY);
    sky.F("time", (float)SceneTime());
    sky.V3("sunDir", env.sunDir);
    sky.V3("horizonCol", env.horizon); sky.V3("zenithCol", env.zenith); sky.V3("sunTint", env.sunTint);
    sky.F("atm", env.space ? 0.0f : env.atm); sky.F("night", env.night); sky.F("overcast", env.space ? 0.0f : env.overcast);
    sky.I("world", env.space ? -1 : env.world);
    sky.V3("groundCol", env.ground);
    sky.V2("camXZ", cam.position.x, cam.position.z);
    sky.V3("travel", {travelA, travelB, travelMix});
    Attach(sky, "shapeTex", SHAPE_SLOT, noise3.shape, true);
    Attach(sky, "mapTex", MAP_SLOT, noise3.map);
    Attach(sky, "landTex", DETAIL_SLOT, landTex);
    sky.F("landHalf", landTex && !env.space && landWorld == env.world ? landHalf : 0.0f);
    sky.V3("sunLin", env.sunCol); sky.V3("ambUpLin", env.ambUp); sky.V3("ambDownLin", env.ambDown);
    sky.F("cover", noise3.ok ? clouds.cover : 0.0f); sky.F("drift", clouds.drift); sky.F("lowDown", cloudLow);
    sky.V3("nearClouds", {cloudPresence, cloudReach, ClampF((clouds.on ? clouds.cover : 0.0f) - 0.2f, 0.0f, 1.0f)});
    if (covered) { rlDrawRenderBatchActive(); rlEnableDepthTest(); rlDisableDepthMask(); }      // only where nothing solid is in front of it
    BeginShaderMode(sky.sh);
    FullQuad(SW, SH);
    EndShaderMode();
    if (covered) { rlDrawRenderBatchActive(); rlDisableDepthTest(); rlEnableDepthMask(); }
}

void DrawBody(const BodyLook &b, Vector3 f, Vector3 r, Vector3 u, float tanHalf, Vector2 middle, float half, Rectangle area)
{
    static const Vector3 GROUND[5] = {{0.47f, 0.46f, 0.44f}, {0.62f, 0.43f, 0.31f}, {0.40f, 0.45f, 0.27f}, {0.30f, 0.44f, 0.36f}, {0.60f, 0.585f, 0.56f}};
    static const float ATM[5] = {0.0f, 0.55f, 1.0f, 1.35f, 0.0f};
    auto in = [&](Vector3 v) { return Vector3{Vector3DotProduct(v, b.X), Vector3DotProduct(v, b.Y), Vector3DotProduct(v, b.Z)}; };
    body.V2("middle", middle.x, middle.y);
    body.F("halfH", half); body.F("tanF", tanHalf);
    body.V3("camP", in(b.eye)); body.V3("camF", in(f)); body.V3("camR", in(r)); body.V3("camU", in(u));
    body.V3("sun", in(b.sun));
    body.I("world", b.world); body.F("radius", b.radius); body.F("high", b.high);
    body.V3("groundCol", GROUND[b.world]); body.F("atm", ATM[b.world]); body.F("overcast", 0.0f);
    body.F("time", fmodf((float)SceneTime(), 50000.0f)); body.F("plain", b.plain ? 1.0f : 0.0f);
    BeginBlendMode(BLEND_ALPHA_PREMULTIPLY);
    BeginShaderMode(body.sh);
    DrawRectangleRec(area, Fade(WHITE, b.alpha));
    EndShaderMode();
    EndBlendMode();
}
void DrawBody(const BodyLook &b)
{
    if (b.alpha <= 0.003f) return;
    DrawBody(b, rayF, camR, camU, tanf(cam.fovy * 0.5f * DEG2RAD), {SW * 0.5f, SH * 0.5f}, SH * 0.5f, {0, 0, (float)SW, (float)SH});
}

static float g_near = 1.0f, g_far = 9000.0f;
void Occlusion(float nearP, float farP)
{
    g_near = nearP; g_far = farP;
    if (quality == 0) return;
    EndTextureMode();

    aoPass.V2("clip", nearP, farP);
    aoPass.F("tanF", tanf(cam.fovy * 0.5f * DEG2RAD));
    aoPass.F("aspect", (float)W / (float)H);
    BeginTextureMode(ao[0]);
    BeginShaderMode(aoPass.sh);
    Blit(hdr.depth, ao[0].texture.width, ao[0].texture.height);
    EndShaderMode();
    EndTextureMode();

    aoBlur.F("apply", 0.0f);
    BeginTextureMode(ao[1]);
    BeginShaderMode(aoBlur.sh);
    Blit(ao[0].texture, ao[1].texture.width, ao[1].texture.height);
    EndShaderMode();
    EndTextureMode();

    BeginTextureMode(hdr);              // keeps what is already drawn
    aoBlur.F("apply", 1.0f);
    BeginBlendMode(BLEND_MULTIPLIED);
    BeginShaderMode(aoBlur.sh);
    Blit(ao[1].texture, SW, SH);
    EndShaderMode();
    EndBlendMode();

    // The smoke reads the distances to fade out where it touches something.
    int slot = SHADOW_SLOT + 1;
    rlEnableShader(smoke.sh.id);
    rlActiveTextureSlot(slot);
    rlEnableTexture(ao[1].texture.id);
    rlSetUniform(smoke.Loc("sceneDepth"), &slot, SHADER_UNIFORM_INT, 1);
    rlActiveTextureSlot(0);
    smoke.F("softOn", 1.0f);
}

void EndScene() { EndTextureMode(); }

static Vector4 g_ring = {0, 0, 0, 0};
void Shock(Vector4 ring) { g_ring = ring; }
static PhotoLook g_photo;
void Photo(const PhotoLook &look) { g_photo = look; }
void Scorch(const Vector4 marks[4], float embers)
{
    SetShaderValueV(world.sh, world.Loc("blasts"), marks, SHADER_UNIFORM_VEC4, 4);
    world.F("embers", embers);
}
static float g_glitch = 0.0f;
static bool g_lost = false;
void Reception(float glitch, bool lost) { g_glitch = glitch; g_lost = lost; }

// The small picture and what has been there so far become the large one.
static void PutTogether()
{
    const Look &n = lookNow, &o = lookWas;
    const Vector3 moved = Vector3Subtract(n.eye, o.eye);
    if (!o.on || Vector3Length(moved) > 120.0f || Vector3DotProduct(n.F, o.F) < 0.92f) newView = true;
    Program &p = upscale;
    p.V2("small", (float)SW, (float)SH); p.V2("big", (float)W, (float)H);
    p.V2("jitter", shiftPx.x, shiftPx.y); p.V2("clip", g_near, g_far);
    p.V3("nowF", n.F); p.V3("nowR", Vector3Scale(n.R, n.tx)); p.V3("nowU", Vector3Scale(n.U, n.ty));
    p.V3("wasF", o.F); p.V3("wasR", Vector3Scale(o.R, 1.0f / std::max(o.tx, 1e-4f))); p.V3("wasU", Vector3Scale(o.U, 1.0f / std::max(o.ty, 1e-4f)));
    p.V3("moved", moved);
    float a[8] = {}, b[8] = {}, wa[6] = {}, wb[6] = {};
    for (int i = 0; i < 2; ++i)
    {
        const Body &h = hullNow[i], &w = hullWas[i];
        if (h.r <= 0.0f || w.r <= 0.0f || Vector3Distance(h.a, w.a) > 120.0f) continue;
        const Vector3 v[4] = {Vector3Subtract(h.a, n.eye), Vector3Subtract(h.b, n.eye), Vector3Subtract(w.a, o.eye), Vector3Subtract(w.b, o.eye)};
        a[i * 4] = v[0].x; a[i * 4 + 1] = v[0].y; a[i * 4 + 2] = v[0].z; a[i * 4 + 3] = h.r;
        b[i * 4] = v[1].x; b[i * 4 + 1] = v[1].y; b[i * 4 + 2] = v[1].z;
        wa[i * 3] = v[2].x; wa[i * 3 + 1] = v[2].y; wa[i * 3 + 2] = v[2].z;
        wb[i * 3] = v[3].x; wb[i * 3 + 1] = v[3].y; wb[i * 3 + 2] = v[3].z;
    }
    SetShaderValueV(p.sh, p.Loc("hullA"), a, SHADER_UNIFORM_VEC4, 2); SetShaderValueV(p.sh, p.Loc("hullB"), b, SHADER_UNIFORM_VEC4, 2);
    SetShaderValueV(p.sh, p.Loc("wasA"), wa, SHADER_UNIFORM_VEC3, 2); SetShaderValueV(p.sh, p.Loc("wasB"), wb, SHADER_UNIFORM_VEC3, 2);
    if (indoors && !indoorsNow) { indoors = false; newView = true; }
    indoorsNow = false;
    auto back = [](Vector3 v) { return Vector3Scale(v, 1.0f / std::max(Vector3DotProduct(v, v), 1e-6f)); };
    p.V3("inF", indoorNow[0]); p.V3("inR", indoorNow[1]); p.V3("inU", indoorNow[2]);
    p.V3("inWasF", indoorWas[0]); p.V3("inWasR", back(indoorWas[1])); p.V3("inWasU", back(indoorWas[2]));
    p.V3("inMoved", indoorMoved); p.V2("inClip", indoorClip.x, indoorClip.y);
    p.F("cabin", indoors ? 1.0f : 0.0f); p.F("fresh", newView ? 1.0f : 0.0f); p.F("most", 14.0f);
    Attach(p, "depthTex", SHADOW_SLOT, hdr.depth.id);
    Attach(p, "before", LAMP_SLOT + 2, large[largeAt].texture.id);
    largeAt = 1 - largeAt;

    BeginTextureMode(large[largeAt]);
    rlDrawRenderBatchActive();
    rlDisableColorBlend();                  // the alpha is a number of its own
    BeginShaderMode(p.sh);
    Blit(ldr.texture, W, H);
    EndShaderMode();
    rlDrawRenderBatchActive();
    rlEnableColorBlend();
    EndTextureMode();

    sharpen.F("amount", (float)SW / W > 0.95f ? 0.25f : 0.50f);
    BeginShaderMode(sharpen.sh);
    Blit(large[largeAt].texture, W, H);
    EndShaderMode();

    lookWas = lookNow;
    for (int i = 0; i < 2; ++i) { hullWas[i] = hullNow[i]; hullNow[i].r = 0.0f; }
    newView = false;
}

void Present(const float heat[16])
{
    composite.F("glitch", g_glitch); composite.F("lost", g_lost ? 1.0f : 0.0f);
    // Bloom: shrink step by step, then add the blurred levels back up.
    for (int i = 0; i < BLOOM_LEVELS; ++i)
    {
        down.F("first", i == 0 ? 1.0f : 0.0f);
        BeginTextureMode(bloom[i]);
        ClearBackground(BLACK);
        BeginShaderMode(down.sh);
        Blit(i == 0 ? hdr.texture : bloom[i - 1].texture, bloom[i].texture.width, bloom[i].texture.height);
        EndShaderMode();
        EndTextureMode();
    }
    up.F("gain", 0.80f);
    for (int i = BLOOM_LEVELS - 1; i > 0; --i)
    {
        BeginTextureMode(bloom[i - 1]);
        BeginBlendMode(BLEND_ADDITIVE);
        BeginShaderMode(up.sh);
        Blit(bloom[i].texture, bloom[i - 1].texture.width, bloom[i - 1].texture.height);
        EndShaderMode();
        EndBlendMode();
        EndTextureMode();
    }

    {
        // The exposure follows within a second or so; after a pause it is there at once.
        const float now = (float)SceneTime(), step = now - gaugeTime;
        meter.F("follow", gaugeTime < 0.0f || step < 0.0f || step > 1.0f ? 1.0f : 1.0f - expf(-1.7f * step));
        gaugeTime = now;
        const int last = gaugeAt; gaugeAt = 1 - gaugeAt;
        Attach(meter, "before", LAMP_SLOT + 1, gauge[last].texture.id);
        BeginTextureMode(gauge[gaugeAt]);
        rlDisableColorBlend();
        BeginShaderMode(meter.sh);
        Blit(hdr.texture, 1, 1);
        EndShaderMode();
        rlDrawRenderBatchActive();
        rlEnableColorBlend();
        EndTextureMode();
        Attach(composite, "meterTex", LAMP_SLOT + 1, gauge[gaugeAt].texture.id);
    }
    composite.F("time", (float)SceneTime());
    composite.F("aspect", (float)W / (float)H);
    composite.F("bloomK", 0.30f);
    SetShaderValue(composite.sh, composite.Loc("ring"), &g_ring, SHADER_UNIFORM_VEC4);
    {
        const float shapes[4] = {0.0f, 2.39f, 1.0f, 0.8f}, p[4] = {g_photo.exposure, (float)g_photo.filter, g_photo.vignette, g_photo.blur};
        SetShaderValue(composite.sh, composite.Loc("photo"), p, SHADER_UNIFORM_VEC4);
        composite.F("shape", shapes[g_photo.frame & 3]);
        composite.V2("clip", g_near, g_far);
        Attach(composite, "depthTex", SHADOW_SLOT, hdr.depth.id);
    }
    {
        // Light shafts while the sun is in or near the picture.
        float s[4] = {0, 0, 0, 0};
        const float front = Vector3DotProduct(env.sunDir, camF);
        if (quality > 0 && front > 0.05f && env.night < 0.5f)
        {
            const float t = tanf(cam.fovy * 0.5f * DEG2RAD) * front;
            const float x = Vector3DotProduct(env.sunDir, camR) / (t * (float)W / (float)H), y = Vector3DotProduct(env.sunDir, camU) / t;
            const float out = std::max(fabsf(x), fabsf(y));
            s[0] = x * 0.5f + 0.5f; s[1] = y * 0.5f + 0.5f;
            s[2] = 0.85f * ClampF((1.6f - out) / 0.6f, 0.0f, 1.0f) * (1.0f - 0.9f * env.overcast) * std::min(env.atm, 1.0f) *
                   expf(-std::max(alt, 0.0f) / 700.0f);
            s[3] = ClampF((1.25f - out) / 0.4f, 0.0f, 1.0f) * (1.0f - env.overcast);
        }
        const float streak = quality > 0 ? 0.25f + 0.75f * env.night : 0.0f;
        const bool on = s[2] > 0.001f || s[3] > 0.001f || streak > 0.001f;
        composite.F("lensOn", on ? 1.0f : 0.0f);
        if (on)
        {
            lensPass.F("aspect", (float)W / (float)H); lensPass.F("dice", dice); lensPass.F("streak", streak);
            SetShaderValue(lensPass.sh, lensPass.Loc("sun"), s, SHADER_UNIFORM_VEC4);
            lensPass.V3("sunTint", env.sunTint);
            Attach(lensPass, "sceneTex", LAMP_SLOT + 2, hdr.texture.id);
            BeginTextureMode(lens);
            rlDisableColorBlend();
            BeginShaderMode(lensPass.sh);
            Blit(bloom[0].texture, lens.texture.width, lens.texture.height);
            EndShaderMode();
            rlDrawRenderBatchActive();
            rlEnableColorBlend();
            EndTextureMode();
            Attach(composite, "lensTex", LAMP_SLOT + 2, lens.texture.id);
        }
    }
    SetShaderValueV(composite.sh, composite.Loc("heat"), heat, SHADER_UNIFORM_VEC4, 4);

    const bool put = mode != UPSCALE_OFF;
    if (quality > 0 || put) { BeginTextureMode(ldr); ClearBackground(BLACK); }
    BeginShaderMode(composite.sh);
    SetShaderValueTexture(composite.sh, composite.Loc("bloomTex"), bloom[0].texture);
    Blit(hdr.texture, put ? SW : W, put ? SH : H);
    EndShaderMode();
    ShiftPicture(0.0f, 0.0f);
    if (put)
    {
        EndTextureMode();
        PutTogether();
    }
    else if (quality > 0)
    {
        EndTextureMode();
        BeginShaderMode(fxaa.sh);
        Blit(ldr.texture, W, H);
        EndShaderMode();
    }
}

Material &Solid(SolidKind kind, const SurfaceLook &k, float fade)
{
    material.shader = inShadow ? depthOnly.sh : ahead ? early.sh : world.sh;
    if (inShadow) return material;
    if (ahead) { early.F("most", kind == SOLID_TERRAIN ? 2800.0f : 1e6f); return material; }
    material.maps[MATERIAL_MAP_DIFFUSE].color = k.color;
    world.I("kind", (int)kind);
    world.F("fade", fade);
    world.F("spec", k.spec); world.F("shine", k.shine); world.F("metal", k.metal);
    world.F("heat", k.heat); world.F("tiles", k.tiles);
    world.F("frost", k.frost); world.F("scorch", k.scorch); world.F("burn", k.burn); world.V3("tank", k.tank);
    world.I("livery", k.livery); world.F("tall", k.tall);
    world.F("shaded", k.shaded ? 1.0f : 0.0f); world.F("modelled", k.modelled); world.V2("cut", k.cut.x, k.cut.y);
    world.F("wear", k.wear); world.F("soot", k.soot); world.F("sootH", k.sootH); world.F("unitScale", k.unitScale);
    if (moonGround) { world.F("moon", 0.0f); world.V3("bend", {0, 0, 0}); moonGround = false; }
    return material;
}

Material &MoonGround(Vector2 under, float radius, float fade)
{
    SurfaceLook look;
    look.spec = 0.0f;
    Material &m = Solid(SOLID_TERRAIN, look, fade);
    world.F("moon", 1.0f);
    world.V3("bend", {under.x, under.y, 0.5f / radius});
    moonGround = true;
    return m;
}

Material &Water(const SeaLook &k, float fade)
{
    material.shader = water.sh;
    water.F("fade", fade);
    water.F("wind", k.wind); water.F("green", k.green);
    SetShaderValue(water.sh, water.Loc("splash"), &k.splash, SHADER_UNIFORM_VEC4);
    SetShaderValue(water.sh, water.Loc("wash"), &k.wash, SHADER_UNIFORM_VEC4);
    return material;
}

Material &Holo(float strength)
{
    material.shader = holo.sh;
    material.maps[MATERIAL_MAP_DIFFUSE].color = {96, 214, 255, 255};
    holo.V3("eye", cam.position); holo.V3("bend", {0, 0, 0});
    holo.F("time", (float)fmod(SceneTime(), 1000.0)); holo.F("strength", strength);
    return material;
}
void HoloState(bool on)
{
    rlDrawRenderBatchActive();
    if (on) { rlEnableBackfaceCulling(); rlDisableDepthMask(); BeginBlendMode(BLEND_ADDITIVE); }
    else { EndBlendMode(); rlEnableDepthMask(); }
}

Matrix WorldShift() { return MatrixTranslate(0.0f, -shiftY, 0.0f); }
Vector3 Eye() { return {cam.position.x, cam.position.y + shiftY, cam.position.z}; }
bool Sees(Vector3 c, float r, float &dense)
{
    if (inShadow) { dense = std::min(shadowDense * 0.55f, 40.0f); return true; }         // never the finest: nobody sees that in a shadow
    const Vector3 d = Vector3Subtract(c, cam.position);
    const float tall = tanf(cam.fovy * 0.5f * DEG2RAD), far_ = Vector3Length(d), want = quality == 0 ? 0.6f : quality == 2 ? 1.35f : 1.0f;
    dense = 0.5f * (float)SH / (std::max(far_ - 0.6f * r, 0.5f) * tall) * want * (strained ? 0.6f : 1.0f);
    if (inMirror) { dense = std::min(dense * 0.35f, 40.0f); return true; }
    if (far_ < r * 1.3f + 1.0f) return true;
    const float wide = tall * (float)SW / (float)std::max(SH, 1), z = Vector3DotProduct(d, camF);
    if (z < -r) return false;
    const float x = fabsf(Vector3DotProduct(d, camR)), y = fabsf(Vector3DotProduct(d, camU));
    return x < z * wide + r * sqrtf(1.0f + wide * wide) * 1.05f && y < z * tall + r * sqrtf(1.0f + tall * tall) * 1.05f;
}
void Many(bool on, float reach, float sway)
{
    Program &p = inShadow ? depthOnly : ahead ? early : world;
    p.F("many", on ? 1.0f : 0.0f);
    if (!on) return;
    const Vector3 e = Eye();
    const Vector4 v = {e.x, e.y, e.z, reach};
    SetShaderValue(p.sh, p.Loc("manyEye"), &v, SHADER_UNIFORM_VEC4);
    p.V2("breeze", fmodf((float)SceneTime(), 3600.0f), inShadow ? 0.0f : 0.035f * sway * (1.0f + 1.6f * env.overcast));
}

void Smoke(Vector3 pos, float size, Color c, float alpha, unsigned seed)
{
    Sprite s;
    if (MakeSprite(s, pos, size, c, alpha, (int)(seed & 3u), seed)) smokes.push_back(s);
}
void Glow(Vector3 pos, float size, Color c, float alpha)
{
    Sprite s;
    if (MakeSprite(s, pos, size, c, alpha, 4, 0)) glows.push_back(s);
}
void Lamp(Vector3 pos, float size, Color c, float alpha, float pixels)
{
    const Vector3 d = Vector3Subtract({pos.x, pos.y - shiftY, pos.z}, cam.position);
    const float depth = Vector3DotProduct(d, camF);
    if (depth < 1.0f) return;
    const float least = pixels * depth * 2.0f * tanf(cam.fovy * 0.5f * DEG2RAD) / 720.0f;
    if (size < least) { alpha *= powf(size / least, 0.45f); size = least; }     // dimmer, but it does not vanish
    Glow(pos, size, c, alpha);
}
void Flame(Vector3 pos, float size, Color c, float alpha, unsigned seed, Vector3 way)
{
    Sprite s;
    if (MakeSprite(s, pos, size, c, alpha, (int)(seed & 3u), seed)) { s.way = way; glows.push_back(s); }
}

void FlushSmoke()
{
    if (smokes.empty()) return;
    std::sort(smokes.begin(), smokes.end(), [](const Sprite &a, const Sprite &b) { return a.key > b.key; });
    if (quality > 0) ShadeSmoke(smokes);
    rlDrawRenderBatchActive();
    rlDisableDepthMask();
    const bool rich = quality > 0 && noise3.ok;
    smoke.F("rich", rich ? 1.0f : 0.0f); smoke.F("originY", shiftY); smoke.F("time", fmodf((float)SceneTime(), 3600.0f));
    Attach(smoke, "shapeTex", SHAPE_SLOT, noise3.shape, true); Attach(smoke, "detailTex", DETAIL_SLOT, noise3.detail, true);
    BeginShaderMode(smoke.sh);
    DrawSprites(smokes);
    EndShaderMode();
    rlEnableDepthMask();
    smokes.clear();
}

void FlushGlow()
{
    if (glows.empty()) return;
    rlDrawRenderBatchActive();
    rlDisableDepthMask();
    BeginBlendMode(BLEND_ADDITIVE);
    glow.F("rich", quality > 0 && noise3.ok ? 1.0f : 0.0f); glow.F("time", fmodf((float)SceneTime(), 3600.0f));
    Attach(glow, "shapeTex", SHAPE_SLOT, noise3.shape, true); Attach(glow, "detailTex", DETAIL_SLOT, noise3.detail, true);
    BeginShaderMode(glow.sh);
    DrawSprites(glows);
    EndShaderMode();
    EndBlendMode();
    rlEnableDepthMask();
    glows.clear();
}

void Plume(const PlumeLook &k)
{
    if (k.thr < 0.02f || k.length < 0.1f || !noise3.ok) return;
    Vector3 at = k.at;
    at.y -= shiftY;
    const Vector3 axis = Vector3Normalize(k.axis);

    // A cone that holds all of it. Its far side is drawn, so it also works from the inside.
    const float settle = std::max(k.radius, std::min(k.grow, k.radius + k.length * fabsf(k.slope)));
    float r0 = 1.35f * k.radius, r1 = 1.75f * (settle + k.mix * k.length + 2.0f * k.splash * k.radius);
    r1 = std::max(r1, LerpF(r1, r0 + k.length * tanf(std::min(k.fan * 0.42f, 1.02f)), k.thin));
    const float slope = std::max((r1 - r0) / k.length, 0.02f);
    r0 += 0.4f * std::min(settle - k.radius, k.radius * 3.0f) * (k.slope > 0.0f ? 1.0f : 0.0f);
    const Vector3 mid = Vector3Add(at, Vector3Scale(axis, 0.5f * k.length));
    const float reach = 0.5f * k.length + r0 + slope * k.length;
    if (Vector3DotProduct(Vector3Subtract(mid, cam.position), camF) < -reach) return;

    float a[12] = {}, b[12] = {}, c[3] = {};
    int jets = 0;
    for (int i = 0; i < 3; ++i)
    {
        const JetRing &q = k.ring[i];
        a[i * 4] = (float)q.count; a[i * 4 + 1] = (float)q.first; a[i * 4 + 2] = q.dist; a[i * 4 + 3] = q.phase;
        b[i * 4] = q.bell; b[i * 4 + 1] = q.grow; b[i * 4 + 2] = q.slope; b[i * 4 + 3] = std::max(q.cell, 0.01f);
        c[i] = q.shocks;
        for (int e = 0; e < q.count; ++e) jets += (int)((k.lit >> (q.first + e)) & 1ull);
    }
    if (!jets) return;

    rlDrawRenderBatchActive();
    Attach(plume, "shapeTex", SHAPE_SLOT, noise3.shape, true);
    Attach(plume, "detailTex", DETAIL_SLOT, noise3.detail, true);
    const unsigned into = paintInto ? paintInto : hdrColor.id, back = paintInto ? paintBack : hdr.id;
    Attach(plume, "depthTex", MAP_SLOT, paintInto ? paintDepth : hdr.depth.id);
    plume.V2("clip", cloudNear, cloudFar); plume.V2("resolution", (float)(paintInto ? paintW : SW), (float)(paintInto ? paintH : SH));
    plume.V3("camPos", cam.position); plume.V3("camDir", camF);
    plume.V3("at", at); plume.V3("axis", axis); plume.V3("sideX", k.sideX); plume.V3("sideZ", k.sideZ);
    plume.F("len", k.length); plume.F("time", (float)fmod(SceneTime(), 1000.0)); plume.F("seed", 0.137f * k.seed); plume.F("thr", k.thr);
    const float shape[4] = {k.radius, k.grow, k.slope, k.mix}, gas[4] = {k.thin, k.burn, k.splash, k.apart};
    SetShaderValue(plume.sh, plume.Loc("shape"), shape, SHADER_UNIFORM_VEC4);
    SetShaderValue(plume.sh, plume.Loc("gas"), gas, SHADER_UNIFORM_VEC4);
    plume.V2("fan", k.fan, k.sharp); plume.V2("cone", r0, slope);
    SetShaderValueV(plume.sh, plume.Loc("ringA"), a, SHADER_UNIFORM_VEC4, 3);
    SetShaderValueV(plume.sh, plume.Loc("ringB"), b, SHADER_UNIFORM_VEC4, 3);
    SetShaderValueV(plume.sh, plume.Loc("ringC"), c, SHADER_UNIFORM_FLOAT, 3);
    const int lit[2] = {(int)(k.lit & 0x1FFFFull), (int)((k.lit >> 17) & 0xFFFFull)};
    SetShaderValue(plume.sh, plume.Loc("lit"), lit, SHADER_UNIFORM_IVEC2);
    plume.F("load", std::max(1.0f, 0.95f * sqrtf((float)jets)));

    // It reads how far the scene is away, so it is drawn into the picture without its depth buffer.
    rlEnableFramebuffer(into);
    rlDisableDepthMask();
    rlDisableDepthTest();
    rlSetCullFace(RL_CULL_FACE_FRONT);
    BeginBlendMode(BLEND_ADDITIVE);
    BeginShaderMode(plume.sh);
    const int SIDES = 16;
    const float out = 1.02f / cosf(MY_PI / SIDES);
    Vector3 u = Vector3CrossProduct(axis, fabsf(axis.y) < 0.9f ? Vector3{0, 1, 0} : Vector3{1, 0, 0});
    u = Vector3Normalize(u);
    const Vector3 w = Vector3CrossProduct(axis, u);
    auto rim = [&](int i, bool far)
    {
        const float an = 2.0f * MY_PI * i / SIDES, r = out * (far ? r0 + slope * k.length : r0);
        return Vector3Add(Vector3Add(at, Vector3Scale(axis, far ? k.length : 0.0f)), Vector3Add(Vector3Scale(u, r * cosf(an)), Vector3Scale(w, r * sinf(an))));
    };
    auto V = [](Vector3 p) { rlVertex3f(p.x, p.y, p.z); };
    const Vector3 tip = Vector3Add(at, Vector3Scale(axis, k.length));
    rlBegin(RL_TRIANGLES);
    rlColor4ub(255, 255, 255, 255);
    for (int i = 0; i < SIDES; ++i)
    {
        const Vector3 n0 = rim(i, false), n1 = rim(i + 1, false), f0 = rim(i, true), f1 = rim(i + 1, true);
        V(n0); V(n1); V(f1); V(n0); V(f1); V(f0);      // around, seen from outside anticlockwise
        V(at); V(n1); V(n0);
        V(tip); V(f0); V(f1);
    }
    rlEnd();
    EndShaderMode();
    EndBlendMode();
    rlSetCullFace(RL_CULL_FACE_BACK);
    rlEnableDepthTest();
    rlEnableDepthMask();
    rlEnableFramebuffer(back);
}
void Plasma(Vector3 center, Vector3 hullDir, float halfLength, float heat, Vector3 flight)
{
    if (heat < 0.008f || !noise3.ok) return;
    // What the eye sees starts long before the tiles get really hot.
    heat = powf(heat, 0.62f) * Smooth01((heat - 0.008f) / 0.03f);
    center.y -= shiftY;
    const float reach = 15.0f + 24.0f * heat;
    const Vector3 ball = Vector3Subtract(center, Vector3Scale(flight, reach * 0.7f));
    const float depth = Vector3DotProduct(Vector3Subtract(ball, cam.position), camF);
    if (depth < -reach) return;

    // A card in front of the ball it fills; the shader works out the hull in the way by itself.
    const float at = std::max(depth - reach, 0.6f), k = tanf(cam.fovy * 0.5f * DEG2RAD);
    const Vector3 mid = Vector3Add(cam.position, Vector3Scale(camF, at));
    const float px = Vector3DotProduct(Vector3Subtract(ball, cam.position), camR), py = Vector3DotProduct(Vector3Subtract(ball, cam.position), camU);
    const float top = k * at * 1.02f, wide = top * (float)W / (float)H;
    float x0 = -wide, x1 = wide, y0 = -top, y1 = top;
    if (depth > reach * 1.2f)
    {
        const float s = at / (depth - reach) * reach * 1.1f, c = at / depth;
        x0 = std::max(x0, std::min(px * c, px) - s); x1 = std::min(x1, std::max(px * c, px) + s);
        y0 = std::max(y0, std::min(py * c, py) - s); y1 = std::min(y1, std::max(py * c, py) + s);
        if (x1 <= x0 || y1 <= y0) return;
    }
    auto V = [&](float x, float y)
    {
        const Vector3 p = Vector3Add(mid, Vector3Add(Vector3Scale(camR, x), Vector3Scale(camU, y)));
        rlVertex3f(p.x, p.y, p.z);
    };

    rlDrawRenderBatchActive();
    Attach(plasma, "shapeTex", SHAPE_SLOT, noise3.shape, true);
    Attach(plasma, "detailTex", DETAIL_SLOT, noise3.detail, true);
    plasma.V3("camPos", cam.position); plasma.V3("centre", center);
    plasma.V3("hullDir", hullDir); plasma.V3("flight", flight);
    plasma.F("halfLen", halfLength); plasma.F("reach", reach);
    plasma.F("time", (float)fmod(SceneTime(), 1000.0));
    plasma.F("heat", heat);
    rlDisableDepthMask();
    rlDisableDepthTest();
    rlDisableBackfaceCulling();
    BeginBlendMode(BLEND_ADDITIVE);
    BeginShaderMode(plasma.sh);
    rlBegin(RL_QUADS);
    rlColor4ub(255, 255, 255, 255);
    V(x0, y0); V(x1, y0); V(x1, y1); V(x0, y1);
    rlEnd();
    EndShaderMode();
    EndBlendMode();
    rlEnableBackfaceCulling();
    rlEnableDepthTest();
    rlEnableDepthMask();
}
}
