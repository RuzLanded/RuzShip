// Ground around the launch site: a heightfield per planet, flat near the pad.

#include "terrain.h"
#include "util.h"
#include "renderer.h"
#include "relief.h"
#include "geo.h"
#include "raymath.h"
#include <thread>

namespace
{
const float OUTER = 4300.0f, MOON_OUTER = 8800.0f;
const int RINGS = 200, SECTORS = 320, MOON_SITE = 100;       // MOON_SITE = a "planet" for this file only

// The ground is cut like a cake: what is out of view costs nothing.
const int WEDGES = 12, FINE_RINGS = 180, FINE_SECTORS = 48;
struct Wedge { Mesh mesh{}; BoundingBox box{}; } g_wedge[WEDGES];
Mesh g_sea{}, g_moon{};
int g_planet = -1;

float VNoise(float x, float y)
{
    const int xi = (int)floorf(x), yi = (int)floorf(y);
    const float fx = Smooth01(x - xi), fy = Smooth01(y - yi);
    auto h = [](int a, int b) { return Hash01((unsigned)(a + 4096) * 7919u ^ (unsigned)(b + 4096) * 104729u); };
    return LerpF(LerpF(h(xi, yi), h(xi + 1, yi), fx), LerpF(h(xi, yi + 1), h(xi + 1, yi + 1), fx), fy);
}

float Fbm(float x, float y, int n)
{
    float a = 0.5f, s = 0.0f, t = 0.0f;
    for (int i = 0; i < n; ++i, a *= 0.5f)
    {
        s += a * VNoise(x, y); t += a;
        const float nx = 1.6f * x + 1.2f * y + 3.1f, ny = -1.2f * x + 1.6f * y + 7.7f;
        x = nx; y = ny;
    }
    return s / t;
}

float Ridge(float x, float y)
{
    float a = 0.5f, s = 0.0f, t = 0.0f;
    for (int i = 0; i < 6; ++i, a *= 0.5f)
    {
        const float r = 1.0f - fabsf(VNoise(x, y) * 2.0f - 1.0f);
        s += a * r * r; t += a;
        const float nx = 1.6f * x + 1.2f * y + 1.3f, ny = -1.2f * x + 1.6f * y + 9.2f;
        x = nx; y = ny;
    }
    return s / t;
}

// Bowls with raised rims, one possible crater per grid cell.
float Craters(float x, float z, float cell, float depth)
{
    float h = 0.0f;
    const int cx = (int)floorf(x / cell), cz = (int)floorf(z / cell);
    for (int i = -1; i <= 1; ++i)
        for (int j = -1; j <= 1; ++j)
        {
            const unsigned id = (unsigned)(cx + i + 999) * 73856093u ^ (unsigned)(cz + j + 999) * 19349663u;
            if (Hash01(id) > 0.62f) continue;
            const float r = cell * (0.16f + 0.26f * Hash01(id + 1));
            const float px = (cx + i + 0.2f + 0.6f * Hash01(id + 2)) * cell, pz = (cz + j + 0.2f + 0.6f * Hash01(id + 3)) * cell;
            const float d = sqrtf((x - px) * (x - px) + (z - pz) * (z - pz)) / r;
            if (d > 2.0f) continue;
            const float bowl = (d < 1.0f) ? (d * d - 1.0f) : 0.0f;
            const float rim = expf(-powf((d - 1.0f) * 3.2f, 2.0f)) * 0.38f;
            h += (bowl + rim) * depth * r / cell * 2.4f;
        }
    return h;
}

float Height(int planet, float x, float z)
{
    const float r = sqrtf(x * x + z * z);
    if (planet == MOON_SITE)
    {
        // A valley between old, rounded mountains. Starship comes down along it, from the left.
        const float level = Smooth01((r - 34.0f) / 110.0f), wide = Smooth01((r - 260.0f) / 700.0f);
        const float side = fabsf(z + 120.0f * sinf(x * 0.0011f)) - (x < 0.0f ? 420.0f : 420.0f - 300.0f * Smooth01((x - 900.0f) / 1600.0f));
        const float walls = Smooth01(side / 1500.0f) * Smooth01((r - 500.0f) / 1500.0f);
        const float m = Fbm(x / 1250.0f + 11.0f, z / 1250.0f + 3.0f, 5);
        return GROUND_Y + level * (Craters(x, z, 74.0f, 5.0f) + (Fbm(x / 120.0f + 3.0f, z / 120.0f, 4) - 0.5f) * 7.0f) +
               wide * (Craters(x + 340.0f, z + 90.0f, 420.0f, 30.0f) + Craters(x, z + 60.0f, 170.0f, 13.0f) + (Fbm(x / 520.0f, z / 520.0f + 6.0f, 4) - 0.5f) * 40.0f) +
               walls * powf(std::max(m - 0.14f, 0.0f), 1.45f) * 1150.0f;
    }
    // Dry worlds keep a level field where a booster comes down that cannot be caught.
    const float field = Smooth01((sqrtf((x - DIVERT_X) * (x - DIVERT_X) + z * z) - 34.0f) / 60.0f);
    if (planet == 0)
    {
        const float k = field * Smooth01((r - 150.0f) / 170.0f), far = Smooth01((r - 700.0f) / 1500.0f);
        return GROUND_Y + k * (Craters(x, z, 260.0f, 26.0f) + Craters(x + 900, z, 90.0f, 8.0f) +
                               (Fbm(x / 330.0f, z / 330.0f, 5) - 0.45f) * 34.0f) +
               far * powf(Fbm(x / 900.0f + 5.0f, z / 900.0f, 4), 2.0f) * 560.0f;
    }
    if (planet == 1)
    {
        const float k = field * Smooth01((r - 150.0f) / 200.0f), far = Smooth01((r - 420.0f) / 1100.0f);
        const float dune = powf(1.0f - fabsf(sinf(x * 0.021f + 3.0f * Fbm(x / 210.0f, z / 210.0f, 3) * 2.2f + z * 0.006f)), 1.6f) * 7.0f;
        const float m = Fbm(x / 620.0f + 2.0f, z / 620.0f + 1.0f, 5);
        const float mesa = Smooth01((m - 0.47f) / 0.055f) * 0.62f + Smooth01((m - 0.57f) / 0.05f) * 0.38f;
        return GROUND_Y + k * (dune + (Fbm(x / 120.0f, z / 120.0f, 4) - 0.4f) * 12.0f) + far * mesa * 190.0f;
    }
    const float tall = (planet == 3) ? 520.0f : 400.0f;
    const float off = x - Coast(z);                 // out to sea; negative = inland
    if (off > 0.0f) return SEA_Y - std::min(off * 0.09f, 16.0f);
    const float beach = Smooth01((off + 16.0f) / 16.0f), inland = Smooth01((-off - 14.0f) / 420.0f);
    const float k = inland * Smooth01((r - 205.0f) / 260.0f), far = inland * Smooth01((r - 520.0f) / 1500.0f);
    const float range = 0.35f + 0.65f * Smooth01((Fbm(x / 1500.0f + 8.0f, z / 1500.0f, 2) - 0.32f) / 0.3f);
    const float h = LerpF(GROUND_Y, SEA_Y, beach) + k * Fbm(x / 240.0f, z / 240.0f, 4) * 30.0f + far * range * powf(Ridge(x / 980.0f + 4.0f, z / 980.0f), 1.5f) * tall;
    const float town = sqrtf((x - TOWN_X) * (x - TOWN_X) + (z - TOWN_Z) * (z - TOWN_Z));
    return LerpF(h, LerpF(GROUND_Y + 1.5f, SEA_Y, beach), 1.0f - Smooth01((town - 225.0f) / 190.0f));
}

Color Tone(Color c, float k)
{
    return {(unsigned char)ClampF(c.r * k, 0, 255), (unsigned char)ClampF(c.g * k, 0, 255), (unsigned char)ClampF(c.b * k, 0, 255), 255};
}

Color GroundColor(int planet, float x, float z, float y, float ny)
{
    const float n = Fbm(x / 95.0f + 30.0f, z / 95.0f, 4);
    if (planet == MOON_SITE) return Tone(LerpColor({140, 137, 132, 255}, {160, 157, 151, 255}, Smooth01((y - 60.0f) / 160.0f)), 0.80f + 0.36f * n);
    if (planet == 0) return Tone({134, 131, 126, 255}, 0.80f + 0.42f * n);
    if (planet == 1)
    {
        const Color sand = Tone({172, 118, 84, 255}, 0.84f + 0.34f * n), rock = {122, 78, 58, 255};
        return LerpColor(rock, sand, Smooth01((ny - 0.62f) / 0.28f));
    }
    const Color grass = (planet == 3) ? Color{46, 92, 78, 255} : Color{66, 92, 46, 255};
    const Color dry = (planet == 3) ? Color{92, 104, 74, 255} : Color{116, 112, 66, 255};
    Color c = LerpColor(grass, dry, Smooth01((n - 0.36f) / 0.34f));
    c = LerpColor(c, {104, 98, 90, 255}, Smooth01((0.90f - ny) / 0.16f));
    c = LerpColor(c, {110, 106, 100, 255}, Smooth01((y - 85.0f) / 70.0f));
    return LerpColor(c, {236, 240, 246, 255}, Smooth01((y - 150.0f - 50.0f * (n - 0.5f)) / 32.0f) * Smooth01((ny - 0.45f) / 0.25f));
}

void Release()
{
    for (Wedge &w : g_wedge) { if (w.mesh.vertexCount > 0) UnloadMesh(w.mesh); w = Wedge{}; }
    if (g_sea.vertexCount > 0) UnloadMesh(g_sea);
    g_sea = Mesh{};
    relief::Unload();
    render::GroundPicture(0, -1, OUTER);
}

void Shape(Mesh &mesh, int planet, float outer)
{
    const int stride = SECTORS + 1;
    mesh.vertexCount = (RINGS + 1) * stride;
    mesh.triangleCount = RINGS * SECTORS * 2;
    mesh.vertices = (float *)MemAlloc((unsigned)(mesh.vertexCount * 3 * sizeof(float)));
    mesh.normals = (float *)MemAlloc((unsigned)(mesh.vertexCount * 3 * sizeof(float)));
    mesh.colors = (unsigned char *)MemAlloc((unsigned)(mesh.vertexCount * 4));
    mesh.indices = (unsigned short *)MemAlloc((unsigned)(mesh.triangleCount * 3 * sizeof(unsigned short)));

    int v = 0;
    for (int i = 0; i <= RINGS; ++i)
    {
        const float u = (float)i / RINGS;
        const float r = 100.0f * u + (outer - 100.0f) * powf(u, 2.4f);
        const float e = std::max(2.0f, r * 0.012f);
        for (int j = 0; j <= SECTORS; ++j, ++v)
        {
            const float a = 2.0f * MY_PI * (j % SECTORS) / SECTORS;
            const float x = r * cosf(a), z = r * sinf(a), y = Height(planet, x, z);
            const Vector3 n = Vector3Normalize({Height(planet, x - e, z) - Height(planet, x + e, z), 2.0f * e,
                                                Height(planet, x, z - e) - Height(planet, x, z + e)});
            const Color c = GroundColor(planet, x, z, y, n.y);
            mesh.vertices[v * 3] = x; mesh.vertices[v * 3 + 1] = y; mesh.vertices[v * 3 + 2] = z;
            mesh.normals[v * 3] = n.x; mesh.normals[v * 3 + 1] = n.y; mesh.normals[v * 3 + 2] = n.z;
            mesh.colors[v * 4] = c.r; mesh.colors[v * 4 + 1] = c.g; mesh.colors[v * 4 + 2] = c.b;
            mesh.colors[v * 4 + 3] = (unsigned char)(255.0f * (1.0f - Smooth01((r / outer - 0.62f) / 0.36f)));       // only used on the Moon
        }
    }
    int k = 0;
    for (int i = 0; i < RINGS; ++i)
        for (int j = 0; j < SECTORS; ++j)
        {
            const unsigned short p = (unsigned short)(i * stride + j), q = (unsigned short)(p + stride);
            const unsigned short tri[6] = {p, (unsigned short)(p + 1), (unsigned short)(q + 1), p, (unsigned short)(q + 1), q};
            for (unsigned short t : tri) mesh.indices[k++] = t;
        }
    UploadMesh(&mesh, false);
}

// How high the ground really is: with the gullies of relief.cpp, where there are any.
float Ground(int planet, float x, float z) { return relief::World() == planet ? relief::Height(x, z) : Height(planet, x, z); }

void Cut(Wedge &w, int planet, int k)
{
    const int stride = FINE_SECTORS + 1;
    Mesh &m = w.mesh;
    m.vertexCount = (FINE_RINGS + 1) * stride;
    m.triangleCount = FINE_RINGS * FINE_SECTORS * 2;
    m.vertices = (float *)MemAlloc((unsigned)(m.vertexCount * 3 * sizeof(float)));
    m.normals = (float *)MemAlloc((unsigned)(m.vertexCount * 3 * sizeof(float)));
    m.colors = (unsigned char *)MemAlloc((unsigned)(m.vertexCount * 4));
    m.indices = (unsigned short *)MemAlloc((unsigned)(m.triangleCount * 3 * sizeof(unsigned short)));
    w.box = {{1e9f, 1e9f, 1e9f}, {-1e9f, -1e9f, -1e9f}};
    const bool plain = relief::World() != planet;
    int v = 0;
    for (int i = 0; i <= FINE_RINGS; ++i)
    {
        const float u = (float)i / FINE_RINGS, r = 100.0f * u + (OUTER - 100.0f) * powf(u, 1.9f), e = std::max(2.0f, r * 0.006f);
        for (int j = 0; j <= FINE_SECTORS; ++j, ++v)
        {
            const int turn = (k * FINE_SECTORS + j) % (WEDGES * FINE_SECTORS);
            const float a = 2.0f * MY_PI * turn / (WEDGES * FINE_SECTORS), x = r * cosf(a), z = r * sinf(a), y = Ground(planet, x, z);
            const Vector3 n = Vector3Normalize({Ground(planet, x - e, z) - Ground(planet, x + e, z), 2.0f * e, Ground(planet, x, z - e) - Ground(planet, x, z + e)});
            const Color c = plain ? GroundColor(planet, x, z, y, n.y) : WHITE;          // otherwise the shader paints it
            m.vertices[v * 3] = x; m.vertices[v * 3 + 1] = y; m.vertices[v * 3 + 2] = z;
            m.normals[v * 3] = n.x; m.normals[v * 3 + 1] = n.y; m.normals[v * 3 + 2] = n.z;
            m.colors[v * 4] = c.r; m.colors[v * 4 + 1] = c.g; m.colors[v * 4 + 2] = c.b; m.colors[v * 4 + 3] = 255;
            w.box.min = Vector3Min(w.box.min, {x, y, z}); w.box.max = Vector3Max(w.box.max, {x, y, z});
        }
    }
    int q = 0;
    for (int i = 0; i < FINE_RINGS; ++i)
        for (int j = 0; j < FINE_SECTORS; ++j)
        {
            const unsigned short p = (unsigned short)(i * stride + j), o = (unsigned short)(p + stride);
            for (unsigned short t : {p, (unsigned short)(p + 1), (unsigned short)(o + 1), p, (unsigned short)(o + 1), o}) m.indices[q++] = t;
        }
}

void Build(int planet)
{
    Release();
    g_planet = planet;
    const double t0 = GetTime();
    const bool fine = relief::Bake(planet, OUTER);
    const double t1 = GetTime();
    std::vector<std::thread> pool;
    for (int k = 0; k < WEDGES; ++k) pool.emplace_back([planet, k]() { Cut(g_wedge[k], planet, k); });
    for (std::thread &t : pool) t.join();
    for (Wedge &w : g_wedge) UploadMesh(&w.mesh, false);
    if (HasSea(planet) && fine) render::GroundPicture(relief::Picture(), planet, OUTER);
    TraceLog(LOG_INFO, "GROUND: world %d, %s, %.0f ms on the card, %.0f ms of shape", planet, fine ? "in detail" : "plain", (t1 - t0) * 1000.0, (GetTime() - t1) * 1000.0);
}
// A plain sheet from the beach to the horizon; the shader cuts out the coast line.
void BuildSea()
{
    const int NX = 24, NZ = 32;
    const float x0 = 10.0f;
    g_sea.vertexCount = g_sea.triangleCount = 0;
    std::vector<Vector3> p;
    auto at = [&](int i, int j)
    {
        const float u = (float)i / NX, v = (float)j / NZ * 2.0f - 1.0f;
        return Vector3{x0 + (OUTER - x0) * u * u, SEA_Y, OUTER * v * fabsf(v)};
    };
    for (int i = 0; i < NX; ++i)
        for (int j = 0; j < NZ; ++j)
            for (const Vector3 &q : {at(i, j), at(i, j + 1), at(i + 1, j + 1), at(i, j), at(i + 1, j + 1), at(i + 1, j)}) p.push_back(q);
    g_sea.vertexCount = (int)p.size();
    g_sea.triangleCount = g_sea.vertexCount / 3;
    g_sea.vertices = (float *)MemAlloc((unsigned)(p.size() * sizeof(Vector3)));
    std::copy(p.begin(), p.end(), (Vector3 *)g_sea.vertices);
    UploadMesh(&g_sea, false);
}
} // namespace

void ReadyTerrain(int planet) { if (planet != g_planet) Build(planet); }

void DrawTerrain(int planet, float fade)
{
    if (planet != g_planet) return;
    SurfaceLook look;
    look.spec = 0.0f;
    Material &m = render::Solid(SOLID_TERRAIN, look, fade);
    const Matrix view = MatrixMultiply(MatrixMultiply(render::WorldShift(), rlGetMatrixModelview()), rlGetMatrixProjection());
    for (const Wedge &w : g_wedge) if (!geo::OutOfView(w.box, view)) DrawMesh(w.mesh, m, render::WorldShift());
}

void DrawMoonGround(float siteX, float underX, float radius, float fade)
{
    if (g_moon.vertexCount == 0) Shape(g_moon, MOON_SITE, MOON_OUTER);
    DrawMesh(g_moon, render::MoonGround({underX, 0.0f}, radius, fade), MatrixMultiply(MatrixTranslate(siteX, 0.0f, 0.0f), render::WorldShift()));
}
float MoonGroundHeight(float x, float z) { return Height(MOON_SITE, x, z); }

void DrawSea(const SeaLook &look, float fade)
{
    if (g_sea.vertexCount == 0) BuildSea();
    DrawMesh(g_sea, render::Water(look, fade), render::WorldShift());
}

float TerrainHeight(int planet, float x, float z) { return Ground(planet, x, z); }

void UnloadTerrain()
{
    Release();
    g_planet = -1;
    if (g_moon.vertexCount > 0) UnloadMesh(g_moon);
    g_moon = Mesh{};
}
