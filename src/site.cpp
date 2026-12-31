// Ground plan of the launch site and the maps made from it (see site.h).

#include "site.h"
#include "util.h"

namespace
{
using namespace site;

// Rounded rectangle; a road is one too.
struct Patch { Layer layer; float x0, z0, x1, z1, round; };

const Patch PLAN[] = {
    // Launch pad 2, the road the rockets come down, the yard and the halls.
    {SLAB, -20.0f, -14.0f, 20.0f, 14.0f, 0.6f},
    {SLAB, -4.0f, -58.0f, 4.0f, -10.0f, 0.2f},
    {SLAB, -23.0f, -84.0f, 37.0f, -56.0f, 1.5f},
    {SLAB, -19.5f, -104.0f, 19.5f, -80.0f, 0.5f},
    {SLAB, -86.0f, -83.0f, -20.0f, -77.0f, 0.4f},
    // Launch pad 1.
    {SLAB, -80.0f, -39.0f, -49.0f, -9.0f, 0.6f},
    {SLAB, -71.0f, -46.0f, -60.0f, -34.0f, 0.2f},
    // Test site, air plant and village west of the highway.
    {SLAB, -109.0f, -4.5f, -84.6f, 13.0f, 0.6f},
    {SLAB, -108.5f, -93.0f, -91.0f, -72.5f, 0.6f},
    {ASPHALT, -92.0f, -83.6f, HIGHWAY_X, -81.4f, 0.3f},
    {ASPHALT, -108.0f, 32.8f, HIGHWAY_X, 34.6f, 0.3f},
    {GRAVEL, -111.0f, -10.0f, -87.0f, 18.0f, 4.0f},
    {GRAVEL, -111.0f, 25.0f, -88.0f, 40.0f, 4.0f},
    {GRAVEL, -110.5f, -98.0f, -87.0f, -69.5f, 4.0f},
    {GRIME, -110.0f, 0.5f, -98.0f, 7.5f, 3.4f},
    // Where Starship hops from, and the circle it comes back to.
    {SLAB, 41.6f, -3.4f, 48.4f, 3.4f, 0.6f},
    {SLAB, 49.6f, -7.4f, 64.4f, 7.4f, 7.3f},
    {ASPHALT, 37.0f, -1.2f, 43.0f, 1.2f, 0.2f},
    {GRAVEL, 39.0f, -9.5f, 66.5f, 9.5f, 6.0f},
    {GRIME, 51.0f, -6.0f, 63.0f, 6.0f, 5.9f},
    // Tank farms.
    {SLAB, -47.5f, -39.0f, -26.0f, -12.0f, 0.4f},
    {SLAB, 14.5f, -21.0f, 30.0f, -9.5f, 0.4f},
    {SLAB, 20.0f, 6.0f, 35.0f, 13.5f, 0.4f},
    {SLAB, -27.0f, -20.0f, -11.5f, -12.5f, 0.4f},
    {SLAB, 16.4f, -23.6f, 29.6f, -19.0f, 0.3f},
    // Power, and the yard for material.
    {SLAB, -21.4f, -38.4f, -10.6f, -29.6f, 0.3f},
    {SLAB, -40.0f, -75.4f, -23.0f, -59.8f, 0.6f},
    // The highway to the beach, the road between the pads, car park and service road.
    {ASPHALT, HIGHWAY_X - 1.6f, -400.0f, HIGHWAY_X + 1.6f, BEACH_ROAD_Z + 1.6f, 1.4f},
    {ASPHALT, HIGHWAY_X - 1.6f, BEACH_ROAD_Z - 1.6f, 61.0f, BEACH_ROAD_Z + 1.6f, 1.4f},
    {ASPHALT, HIGHWAY_X - 1.0f, CROSS_Z - 1.7f, 38.6f, CROSS_Z + 1.7f, 0.3f},
    {ASPHALT, -79.0f, -63.0f, -41.0f, -49.5f, 1.0f},
    {ASPHALT, -61.0f, -51.0f, -57.6f, -43.0f, 0.2f},
    {ASPHALT, -45.0f, -78.0f, -41.6f, -61.0f, 0.2f},
    {ASPHALT, 36.2f, -45.6f, 38.6f, 20.0f, 0.6f},
    {ASPHALT, -79.0f, 18.0f, 38.6f, 20.4f, 0.6f},
    {ASPHALT, -44.0f, 19.0f, -41.6f, 34.0f, 0.3f},
    // Gravel under all of it.
    {GRAVEL, -80.5f, -43.0f, 42.0f, 27.0f, 6.0f},
    {GRAVEL, -88.0f, -114.0f, 38.0f, -44.0f, 6.0f},
    {GRAVEL, -110.0f, -64.0f, -89.0f, -16.0f, 3.0f},
    {GRAVEL, HIGHWAY_X - 3.4f, -400.0f, HIGHWAY_X + 3.4f, BEACH_ROAD_Z + 3.4f, 2.0f},
    {GRAVEL, HIGHWAY_X - 3.4f, BEACH_ROAD_Z - 3.4f, 66.0f, BEACH_ROAD_Z + 3.4f, 2.0f},
    // Burnt where the exhaust leaves, dark where machines stand.
    {GRIME, -23.0f, -3.2f, -5.0f, 3.2f, 3.0f},
    {GRIME, 5.0f, -3.2f, 23.0f, 3.2f, 3.0f},
    {GRIME, PAD1_X - 7.0f, PAD1_Z - 7.0f, PAD1_X + 7.0f, PAD1_Z + 7.0f, 6.9f},
    {GRIME, -12.0f, -80.0f, -6.0f, -62.0f, 2.8f},
    {GRIME, 7.0f, -80.0f, 13.0f, -62.0f, 2.8f},
    {GRIME, -3.2f, -80.0f, 3.2f, -12.0f, 1.2f},
};

float Distance(const Patch &p, float x, float z)
{
    const float cx = 0.5f * (p.x0 + p.x1), cz = 0.5f * (p.z0 + p.z1);
    const float dx = fabsf(x - cx) - 0.5f * (p.x1 - p.x0) + p.round, dz = fabsf(z - cz) - 0.5f * (p.z1 - p.z0) + p.round;
    const float ox = std::max(dx, 0.0f), oz = std::max(dz, 0.0f);
    return p.round - sqrtf(ox * ox + oz * oz) - std::min(std::max(dx, dz), 0.0f);
}

unsigned g_ground = 0, g_light = 0;

unsigned Upload(const std::vector<unsigned char> &px, int n)
{
    const unsigned id = rlLoadTexture(px.data(), n, n, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8, 1);
    Texture2D t = {id, n, n, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
    SetTextureFilter(t, TEXTURE_FILTER_BILINEAR);
    SetTextureWrap(t, TEXTURE_WRAP_CLAMP);
    return id;
}
} // namespace

namespace site
{
float Inside(Layer layer, float x, float z)
{
    float d = -1e9f;
    for (const Patch &p : PLAN) if (p.layer == layer) d = std::max(d, Distance(p, x, z));
    return d;
}

bool Built(float x, float z, float margin)
{
    return Inside(GRAVEL, x, z) > -margin || Inside(SLAB, x, z) > -margin || Inside(ASPHALT, x, z) > -margin;
}

const std::vector<Light> &Lights()
{
    static std::vector<Light> all;
    if (!all.empty()) return all;
    const Color sodium = {255, 186, 108, 255}, white = {232, 240, 255, 255}, warm = {255, 224, 176, 255};
    // Floodlight masts: around both pads, over the tank farm and the yard.
    const Vector2 masts[] = {{-29.0f, -9.0f}, {17.5f, 15.0f}, {-27.0f, 9.0f}, {33.0f, -6.0f}, {-80.0f, -10.0f}, {-48.0f, -10.5f}, {-52.0f, -48.2f}, {-15.5f, -48.2f}, {-106.5f, -3.0f}, {-90.0f, 11.4f}, {-22.0f, -58.0f}, {24.0f, -57.5f}};
    for (const Vector2 &m : masts) all.push_back({{m.x, 13.4f, m.y}, white, 260.0f});
    // Street lamps.
    for (float x = -76.0f; x < 34.0f; x += 13.0f) all.push_back({{x, 5.2f, CROSS_Z - 2.3f}, sodium, 26.0f});
    for (float z = -140.0f; z < 30.0f; z += 15.0f) all.push_back({{HIGHWAY_X + 2.3f, 5.2f, z}, sodium, 26.0f});
    for (float x = -72.0f; x < 60.0f; x += 15.0f) all.push_back({{x, 5.2f, BEACH_ROAD_Z + 2.3f}, sodium, 26.0f});
    for (int s = -1; s <= 1; s += 2) for (int k = 0; k < 3; ++k) all.push_back({{s * 5.0f, 5.2f, -21.0f - k * 14.0f}, sodium, 26.0f});
    for (float x = -76.0f; x < -40.0f; x += 11.0f) all.push_back({{x, 5.2f, -56.2f}, warm, 26.0f});
    // Wall lamps along the factory and over the hall doors.
    for (float x = -80.0f; x < -22.0f; x += 7.0f) all.push_back({{x, 4.6f, -83.2f}, warm, 20.0f});
    for (int s = -1; s <= 1; s += 2) for (int k = -1; k <= 1; ++k) all.push_back({{s * 10.0f + k * 3.2f, 14.0f, -88.0f}, warm, 110.0f});
    return all;
}

unsigned GroundMap()
{
    if (g_ground) return g_ground;
    const int N = 1024;
    const float cell = MAP_SIZE / N;
    std::vector<float> best((size_t)N * N * LAYERS, -2.0f);
    for (const Patch &p : PLAN)
    {
        // Only the pixels the patch can reach.
        const int i0 = std::max(0, (int)((p.x0 - 2.0f - MAP_X) / cell)), i1 = std::min(N - 1, (int)((p.x1 + 2.0f - MAP_X) / cell) + 1);
        const int j0 = std::max(0, (int)((p.z0 - 2.0f - MAP_Z) / cell)), j1 = std::min(N - 1, (int)((p.z1 + 2.0f - MAP_Z) / cell) + 1);
        for (int j = j0; j <= j1; ++j)
            for (int i = i0; i <= i1; ++i)
            {
                float &b = best[((size_t)j * N + i) * LAYERS + p.layer];
                b = std::max(b, Distance(p, MAP_X + (i + 0.5f) * cell, MAP_Z + (j + 0.5f) * cell));
            }
    }
    std::vector<unsigned char> px(best.size());
    for (size_t k = 0; k < best.size(); ++k) px[k] = (unsigned char)(ClampF(best[k] / 2.0f, -1.0f, 1.0f) * 127.0f + 128.0f);
    return g_ground = Upload(px, N);
}

unsigned LightMap()
{
    if (g_light) return g_light;
    const int N = 512;
    const float cell = MAP_SIZE / N;
    std::vector<Vector3> sum((size_t)N * N, {0, 0, 0});
    for (const Light &l : Lights())
    {
        const float h = l.pos.y, reach = 4.5f * h + 8.0f;
        const Vector3 c = {powf(l.col.r / 255.0f, 2.2f), powf(l.col.g / 255.0f, 2.2f), powf(l.col.b / 255.0f, 2.2f)};
        const int i0 = std::max(0, (int)((l.pos.x - reach - MAP_X) / cell)), i1 = std::min(N - 1, (int)((l.pos.x + reach - MAP_X) / cell));
        const int j0 = std::max(0, (int)((l.pos.z - reach - MAP_Z) / cell)), j1 = std::min(N - 1, (int)((l.pos.z + reach - MAP_Z) / cell));
        for (int j = j0; j <= j1; ++j)
            for (int i = i0; i <= i1; ++i)
            {
                const float dx = MAP_X + (i + 0.5f) * cell - l.pos.x, dz = MAP_Z + (j + 0.5f) * cell - l.pos.z, d2 = dx * dx + dz * dz;
                const float edge = 1.0f - Smooth01((sqrtf(d2) / reach - 0.6f) / 0.4f);
                const float e = l.power * h / powf(d2 + h * h, 1.5f) * edge;
                Vector3 &s = sum[(size_t)j * N + i];
                s.x += e * c.x; s.y += e * c.y; s.z += e * c.z;
            }
    }
    std::vector<unsigned char> px((size_t)N * N * 4, 255);
    for (size_t k = 0; k < sum.size(); ++k)     // stored as a square root, 1 = light of strength 3
    {
        px[k * 4] = (unsigned char)(255.0f * sqrtf(std::min(sum[k].x / 3.0f, 1.0f)));
        px[k * 4 + 1] = (unsigned char)(255.0f * sqrtf(std::min(sum[k].y / 3.0f, 1.0f)));
        px[k * 4 + 2] = (unsigned char)(255.0f * sqrtf(std::min(sum[k].z / 3.0f, 1.0f)));
    }
    return g_light = Upload(px, N);
}

void Unload()
{
    if (g_ground) rlUnloadTexture(g_ground);
    if (g_light) rlUnloadTexture(g_light);
    g_ground = g_light = 0;
}
}