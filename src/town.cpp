// The town up the coast: blocks of houses, a few towers in the middle, lights at night.

#include "town.h"
#include "config.h"
#include "util.h"
#include "geo.h"
#include "renderer.h"
#include "terrain.h"

namespace
{
const float BLOCK_X = 26.0f, BLOCK_Z = 20.0f;       // from street to street (also in shaders.cpp)
const float REACH = 215.0f;

float Dist(float x, float z) { return sqrtf((x - TOWN_X) * (x - TOWN_X) + (z - TOWN_Z) * (z - TOWN_Z)); }

// One pane, standing a little off the wall. n = which way the wall faces.
void Pane(Vector3 c, Vector3 n, float w, float h, Color col)
{
    const Vector3 u = {n.z, 0.0f, -n.x};        // up x n
    auto at = [&](float a, float b) { return Vector3{c.x + u.x * a * w * 0.5f + n.x * 0.04f, c.y + b * h * 0.5f, c.z + u.z * a * w * 0.5f + n.z * 0.04f}; };
    const Vector3 N[3] = {n, n, n};
    const Color C[3] = {col, col, col};
    const Vector3 a[3] = {at(-1, -1), at(1, -1), at(1, 1)}, b[3] = {at(-1, -1), at(1, 1), at(-1, 1)};
    geo::Triangle(a, N, C);
    geo::Triangle(b, N, C);
}

void Building(float x, float z, float w, float d, float h, unsigned id, int planet)
{
    static const Color WALL[] = {{176, 170, 160, 255}, {150, 156, 164, 255}, {188, 178, 158, 255}, {128, 136, 148, 255}, {164, 146, 130, 255}, {204, 202, 196, 255}};
    static const Color ROOF[] = {{120, 74, 58, 255}, {92, 92, 96, 255}, {134, 104, 82, 255}};
    static const Color LIT[] = {{255, 206, 134, 255}, {255, 226, 176, 255}, {214, 232, 255, 255}};
    const float y = TerrainHeight(planet, x, z);
    geo::Cube({x, y + h * 0.5f - 1.0f, z}, w, h + 2.0f, d, WALL[id % 6]);
    if (h < 2.4f)
    {
        geo::Cube({x, y + h + 0.12f, z}, w * 1.08f, 0.24f, d * 1.08f, ROOF[id % 3]);
        geo::Glowing on(0.4f);
        if (Hash01(id + 5) < 0.6f) Pane({x, y + h * 0.5f, z + d * 0.5f}, {0, 0, 1}, w * 0.30f, h * 0.40f, LIT[id % 2]);
        return;
    }
    if (h > 9.0f)       // plant room and a mast
    {
        geo::Cube({x, y + h + 0.5f, z}, w * 0.5f, 1.0f, d * 0.5f, {110, 114, 120, 255});
        if (Hash01(id + 6) < 0.5f) geo::Cube({x, y + h + 2.4f, z}, 0.16f, 3.0f, 0.16f, {150, 60, 54, 255});
    }
    geo::Glowing on(0.4f);
    const bool office = Hash01(id + 7) < 0.45f;
    const float step = h > 9.0f ? 1.15f : 1.0f;
    for (int s = 0; s < 4; ++s)
    {
        const Vector3 n = {s == 0 ? 1.0f : (s == 1 ? -1.0f : 0.0f), 0.0f, s == 2 ? 1.0f : (s == 3 ? -1.0f : 0.0f)};
        if (s == 3 && h < 6.0f) continue;                       // the far side is never seen up close
        const float side = s < 2 ? d : w, out = s < 2 ? w * 0.5f : d * 0.5f;
        const int cols = std::max(1, (int)(side / 1.5f)), rows = std::max(1, (int)((h - 0.8f) / step));
        for (int r = 0; r < rows; ++r)
            for (int c = 0; c < cols; ++c)
            {
                const unsigned k = id * 131u + s * 1009u + r * 37u + c * 7u;
                if (Hash01(k) > (office ? 0.35f + 0.4f * Hash01(id + r * 13u) : 0.46f)) continue;
                const float a = ((c + 0.5f) / cols - 0.5f) * side;
                Pane({x + n.x * out + n.z * a, y + 0.9f + r * step, z + n.z * out - n.x * a}, n, side / cols * 0.72f, step * 0.52f, office ? LIT[1 + id % 2] : LIT[k % 2]);
            }
    }
}

struct Light { Vector3 p; Color c; float a; };
} // namespace

void DrawTown(int planet)
{
    if (planet < 2 || !geo::Collecting()) return;
    const int NX = (int)(REACH / BLOCK_X) + 1, NZ = (int)(REACH / BLOCK_Z) + 1;
    for (int i = -NX; i < NX; ++i)
        for (int j = -NZ; j < NZ; ++j)
        {
            const unsigned id = (unsigned)((i + 50) * 977 + (j + 50) * 61);
            const float cx = TOWN_X + (i + 0.5f) * BLOCK_X, cz = TOWN_Z + (j + 0.5f) * BLOCK_Z, r = Dist(cx, cz);
            if (r > REACH || cx + 14.0f > Coast(cz) - 14.0f || Hash01(id) > 1.05f - 0.35f * r / REACH) continue;
            const float centre = expf(-r * r / 5200.0f);
            const int nx = r < 75.0f ? 2 : 3, nz = 2;
            for (int a = 0; a < nx; ++a)
                for (int b = 0; b < nz; ++b)
                {
                    const unsigned k = id * 17u + a * 5u + b * 3u;
                    if (Hash01(k + 1) < 0.12f) continue;
                    const float lx = 20.0f / nx, lz = 14.0f / nz;
                    const float h = r < 75.0f ? 3.0f + 20.0f * centre * powf(Hash01(k + 2), 1.5f) + 2.0f * Hash01(k + 3)
                                              : (Hash01(k + 2) < 0.12f ? 3.0f + 2.5f * Hash01(k + 3) : 1.0f + 0.8f * Hash01(k + 3));
                    const float w = lx * (0.55f + 0.30f * Hash01(k + 4)), d = lz * (0.55f + 0.30f * Hash01(k + 5));
                    Building(cx - 10.0f + (a + 0.5f) * lx, cz - 7.0f + (b + 0.5f) * lz, w, d, h, k, planet);
                }
        }
}

void DrawTownLights(int planet, float night, float fade)
{
    if (planet < 2 || night * fade < 0.03f) return;
    static std::vector<Light> lights;
    static int built = -1;
    // The road from the site up the coast (also painted in shaders.cpp).
    auto road = [&](float t) { return Vector3{LerpF(-84.0f, TOWN_X + 40.0f, Smooth01(t)), 0.0f, LerpF(-150.0f, TOWN_Z + 215.0f, t)}; };
    if (built != planet)
    {
        built = planet;
        lights.clear();
        const Color sodium = {255, 176, 92, 255}, white = {255, 226, 184, 255};
        const int NX = (int)(REACH / BLOCK_X) + 1, NZ = (int)(REACH / BLOCK_Z) + 1;
        for (int i = -NX; i <= NX; ++i)
            for (int j = -NZ * 2; j <= NZ * 2; ++j)
            {
                const float x = TOWN_X + i * BLOCK_X, z = TOWN_Z + j * BLOCK_Z * 0.5f, r = Dist(x, z);
                if (r > REACH || x > Coast(z) - 16.0f) continue;
                lights.push_back({{x, TerrainHeight(planet, x, z) + 0.9f, z}, Hash01((unsigned)(i * 71 + j * 13 + 9000)) < 0.3f ? white : sodium, 0.95f - 0.35f * r / REACH});
            }
        for (int i = 0; i <= 26; ++i)
        {
            Vector3 p = road(i / 26.0f);
            p.y = TerrainHeight(planet, p.x, p.z) + 0.9f;
            lights.push_back({p, sodium, 0.8f});
        }
    }
    const float k = night * fade;
    for (const Light &l : lights) render::Lamp(l.p, 1.1f, l.c, l.a * k, 2.2f);
    // Cars between the town and the pad.
    const float t = (float)SceneTime();
    for (int i = 0; i < 14; ++i)
    {
        const bool out = i & 1;
        float u = Hash01(i * 7u + 3u) + t * (0.010f + 0.004f * Hash01(i * 7u + 4u));
        u -= floorf(u);
        Vector3 p = road(out ? u : 1.0f - u);
        p.y = TerrainHeight(planet, p.x, p.z) + 0.25f;
        p.x += out ? 0.5f : -0.5f;
        render::Lamp(p, 0.7f, out ? Color{255, 70, 50, 255} : Color{255, 246, 226, 255}, 0.8f * k, 2.0f);
    }
}