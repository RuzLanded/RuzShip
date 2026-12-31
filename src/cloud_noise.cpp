// Bakes the noise the clouds are made of, once at start-up on a few threads.

#include "cloud_noise.h"
#include "util.h"
#include "rlgl.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <thread>
#include <vector>

namespace
{
// raylib has no 3D textures, so these few OpenGL calls are fetched directly.
const int GL_3D = 0x806F, GL_RED_ = 0x1903, GL_R8_ = 0x8229, GL_BYTE_ = 0x1401;
#if defined(_WIN32)
#define GLCALL __stdcall
#else
#define GLCALL
#endif
typedef void(GLCALL *BindFn)(unsigned, unsigned);
typedef void(GLCALL *GenFn)(int, unsigned *);
typedef void(GLCALL *ParamFn)(unsigned, unsigned, int);
typedef void(GLCALL *StoreFn)(unsigned, int);
typedef void(GLCALL *MipFn)(unsigned);
typedef void(GLCALL *Image3DFn)(unsigned, int, int, int, int, int, int, unsigned, unsigned, const void *);
BindFn bindTex = nullptr;

unsigned Hash3(int x, int y, int z, unsigned seed)
{
    unsigned h = (unsigned)x * 374761393u + (unsigned)y * 668265263u + (unsigned)z * 2147483647u + seed * 1274126177u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h = (h ^ (h >> 16)) * 2246822519u;
    return h ^ (h >> 15);
}
int Wrap(int v, int n) { return ((v % n) + n) % n; }

// Gradient noise that repeats after n cells, about -1..1.
float Perlin(float x, float y, float z, int n, unsigned seed)
{
    const int xi = (int)floorf(x), yi = (int)floorf(y), zi = (int)floorf(z);
    const float fx = x - xi, fy = y - yi, fz = z - zi;
    auto fade = [](float t) { return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f); };
    auto corner = [&](int a, int b, int c)
    {
        const unsigned h = Hash3(Wrap(xi + a, n), Wrap(yi + b, n), Wrap(zi + c, n), seed) & 15u;
        const float px = fx - a, py = fy - b, pz = fz - c;
        const float u = h < 8 ? px : py, v = h < 4 ? py : (h == 12 || h == 14 ? px : pz);
        return ((h & 1) ? -u : u) + ((h & 2) ? -v : v);
    };
    const float u = fade(fx), v = fade(fy), w = fade(fz);
    return LerpF(LerpF(LerpF(corner(0, 0, 0), corner(1, 0, 0), u), LerpF(corner(0, 1, 0), corner(1, 1, 0), u), v),
                 LerpF(LerpF(corner(0, 0, 1), corner(1, 0, 1), u), LerpF(corner(0, 1, 1), corner(1, 1, 1), u), v), w);
}

// Round cells: 1 in the middle of a cell, 0 at its edge.
float Cells(float x, float y, float z, int n, unsigned seed)
{
    const int xi = (int)floorf(x), yi = (int)floorf(y), zi = (int)floorf(z);
    float best = 4.0f;
    for (int c = -1; c <= 1; ++c)
        for (int b = -1; b <= 1; ++b)
            for (int a = -1; a <= 1; ++a)
            {
                const unsigned h = Hash3(Wrap(xi + a, n), Wrap(yi + b, n), Wrap(zi + c, n), seed);
                const float dx = xi + a + (h & 1023u) / 1023.0f - x;
                const float dy = yi + b + ((h >> 10) & 1023u) / 1023.0f - y;
                const float dz = zi + c + ((h >> 20) & 1023u) / 1023.0f - z;
                best = std::min(best, dx * dx + dy * dy + dz * dz);
            }
    return ClampF(1.0f - sqrtf(best), 0.0f, 1.0f);
}

void Parallel(int n, const std::function<void(int)> &row)
{
    const int T = std::max(1, std::min(6, (int)std::thread::hardware_concurrency() - 1));
    std::vector<std::thread> pool;
    for (int t = 0; t < T; ++t)
        pool.emplace_back([&, t]() { for (int i = t; i < n; i += T) row(i); });
    for (auto &t : pool) t.join();
}

// Spread the values evenly over 0..1, so that "30% covered" really is 30%.
void Even(std::vector<float> &v)
{
    const int B = 4096;
    float lo = 1e9f, hi = -1e9f;
    for (float x : v) { lo = std::min(lo, x); hi = std::max(hi, x); }
    std::vector<float> sum(B + 1, 0.0f);
    auto bin = [&](float x) { return std::min(B - 1, (int)((x - lo) / (hi - lo + 1e-9f) * B)); };
    for (float x : v) sum[bin(x) + 1] += 1.0f;
    for (int i = 0; i < B; ++i) sum[i + 1] += sum[i];
    for (float &x : v) x = sum[bin(x) + 1] / (float)v.size();
}

std::vector<unsigned char> Bytes(const std::vector<float> &v)
{
    std::vector<unsigned char> b(v.size());
    for (size_t i = 0; i < v.size(); ++i) b[i] = (unsigned char)(255.0f * ClampF(v[i], 0.0f, 1.0f) + 0.5f);
    return b;
}
} // namespace

void BindTexture3D(unsigned id) { if (bindTex) bindTex(GL_3D, id); }
void RemakeMipmaps(unsigned id)
{
    static const MipFn mips = (MipFn)rlGetProcAddress("glGenerateMipmap");
    if (!mips) return;
    rlEnableTexture(id);
    mips(0x0DE1);               // GL_TEXTURE_2D
    rlDisableTexture();
}

CloudNoise MakeCloudNoise()
{
    CloudNoise out;
    bindTex = (BindFn)rlGetProcAddress("glBindTexture");
    const GenFn gen = (GenFn)rlGetProcAddress("glGenTextures");
    const ParamFn param = (ParamFn)rlGetProcAddress("glTexParameteri");
    const StoreFn store = (StoreFn)rlGetProcAddress("glPixelStorei");
    const MipFn mips = (MipFn)rlGetProcAddress("glGenerateMipmap");
    const Image3DFn image = (Image3DFn)rlGetProcAddress("glTexImage3D");
    if (!bindTex || !gen || !param || !store || !mips || !image)
    {
        TraceLog(LOG_ERROR, "RENDER: no 3D textures, clouds are off");
        return out;
    }

    auto upload = [&](const std::vector<float> &v, int n)
    {
        const std::vector<unsigned char> b = Bytes(v);
        unsigned id = 0;
        gen(1, &id);
        bindTex(GL_3D, id);
        store(0x0CF5, 1);                                   // rows are packed tightly
        image(GL_3D, 0, GL_R8_, n, n, n, 0, GL_RED_, GL_BYTE_, b.data());
        mips(GL_3D);
        param(GL_3D, 0x2801, 0x2703);                       // trilinear with mipmaps
        param(GL_3D, 0x2800, 0x2601);
        for (int axis : {0x2802, 0x2803, 0x8072}) param(GL_3D, axis, 0x2901);   // repeat
        bindTex(GL_3D, 0);
        return id;
    };

    const int S = 96;
    std::vector<float> shape((size_t)S * S * S);
    Parallel(S, [&](int z)
    {
        for (int y = 0; y < S; ++y)
            for (int x = 0; x < S; ++x)
            {
                const float u = (float)x / S, v = (float)y / S, w = (float)z / S;
                float p = 0.0f, a = 0.5f;
                for (int o = 0, f = 4; o < 4; ++o, f *= 2, a *= 0.5f) p += a * Perlin(u * f, v * f, w * f, f, 11u + o);
                const float c = 0.60f * Cells(u * 5, v * 5, w * 5, 5, 3u) + 0.27f * Cells(u * 10, v * 10, w * 10, 10, 5u) +
                                0.13f * Cells(u * 20, v * 20, w * 20, 20, 7u);
                shape[((size_t)z * S + y) * S + x] = 0.55f * p + c;
            }
    });
    Even(shape);

    const int D = 48;
    std::vector<float> detail((size_t)D * D * D);
    Parallel(D, [&](int z)
    {
        for (int y = 0; y < D; ++y)
            for (int x = 0; x < D; ++x)
            {
                const float u = (float)x / D, v = (float)y / D, w = (float)z / D;
                detail[((size_t)z * D + y) * D + x] = 0.58f * Cells(u * 4, v * 4, w * 4, 4, 21u) +
                    0.28f * Cells(u * 8, v * 8, w * 8, 8, 23u) + 0.14f * Cells(u * 16, v * 16, w * 16, 16, 25u);
            }
    });
    Even(detail);

    const int M = 512;
    std::vector<float> where((size_t)M * M), tall((size_t)M * M);
    Parallel(M, [&](int y)
    {
        for (int x = 0; x < M; ++x)
        {
            const float u = (float)x / M, v = (float)y / M;
            float p = 0.0f, a = 0.40f, q = 0.0f;
            for (int o = 0, f = 9; o < 5; ++o, f *= 2, a *= 0.62f) p += a * Perlin(u * f, v * f, 0.5f, f, 41u + o);
            p += 0.30f * Cells(u * 34, v * 34, 0.5f, 34, 47u);      // separate heaps rather than smears
            q = Perlin(u * 14, v * 14, 0.5f, 14, 61u) + 0.5f * Perlin(u * 28, v * 28, 0.5f, 28, 62u);
            where[(size_t)y * M + x] = p;
            tall[(size_t)y * M + x] = q;
        }
    });
    Even(where);
    Even(tall);
    // Full precision: with 256 levels the thin edges show contour lines.
    std::vector<float> rg((size_t)M * M * 4, 1.0f);
    for (size_t i = 0; i < where.size(); ++i) { rg[i * 4] = where[i]; rg[i * 4 + 1] = tall[i]; }
    Image img = {rg.data(), M, M, 1, PIXELFORMAT_UNCOMPRESSED_R32G32B32A32};
    Texture2D map = LoadTextureFromImage(img);
    GenTextureMipmaps(&map);
    SetTextureFilter(map, TEXTURE_FILTER_TRILINEAR);
    SetTextureWrap(map, TEXTURE_WRAP_REPEAT);

    out.shape = upload(shape, S);
    out.detail = upload(detail, D);
    out.map = map.id;
    out.ok = out.shape && out.detail && out.map;
    return out;
}

void FreeCloudNoise(CloudNoise &n)
{
    for (unsigned id : {n.shape, n.detail, n.map}) if (id) rlUnloadTexture(id);
    n = CloudNoise{};
}
