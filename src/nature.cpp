// See nature.h.

#include "nature.h"
#include "geo.h"
#include "relief.h"
#include "renderer.h"
#include "site.h"
#include "terrain.h"
#include "util.h"
#include "raymath.h"
#include "rlgl.h"

namespace
{
struct One { float x, y, z, size; unsigned char turn, tone, rank, spare; };      // as it lies in the memory of the card
struct Plot { int from[2] = {0, 0}, count[2] = {0, 0}; BoundingBox box{}; };       // two kinds
const float PLOT = 96.0f, REACH = 1250.0f, STEP = 2.7f;
const int AT = 10, LOOK = 11;           // attributes, also in WORLD_VS

int g_world = -1, g_drawn = 0, g_count = 0;
unsigned g_buffer = 0;
std::vector<Plot> g_plots;
Mesh g_shape[2][3]{};                   // kind, detail
bool g_shaped = false;

void Cone(float y0, float y1, float r, int sides, Vector3 low, Vector3 high, float spin)
{
    for (int i = 0; i < sides; ++i)
    {
        const float a = 2.0f * MY_PI * i / sides + spin, b = 2.0f * MY_PI * (i + 1) / sides + spin, m = 0.5f * (a + b), up = r / (y1 - y0);
        const Vector3 p[3] = {{r * cosf(a), y0, r * sinf(a)}, {0.0f, y1, 0.0f}, {r * cosf(b), y0, r * sinf(b)}};
        const Vector3 n[3] = {Vector3Normalize({cosf(a), up, sinf(a)}), Vector3Normalize({cosf(m), up, sinf(m)}), Vector3Normalize({cosf(b), up, sinf(b)})};
        auto col = [](Vector3 c) { return Color{(unsigned char)c.x, (unsigned char)c.y, (unsigned char)c.z, 255}; };
        const Color c[3] = {col(low), col(high), col(low)};
        geo::Triangle(p, n, c);
    }
}
void Ball(Vector3 c, float r, float flat, int rings, int slices, Vector3 low, Vector3 high, unsigned rough, unsigned leafy = 0)      // rough = a rock, leafy = a crown: uneven, but softly shaded
{
    auto at = [&](int i, int j)
    {
        const float t = MY_PI * i / rings, f = 2.0f * MY_PI * (j % slices) / slices;
        const float k = rough ? 0.72f + 0.56f * Hash01(rough + (unsigned)(i * 31 + (i == 0 || i == rings ? 0 : j % slices))) : leafy ? 0.80f + 0.38f * Hash01(leafy + (unsigned)(i * 31 + (i == 0 || i == rings ? 0 : j % slices))) : 1.0f;
        return Vector3{sinf(t) * cosf(f) * k, cosf(t) * k * flat, sinf(t) * sinf(f) * k};
    };
    auto tri = [&](Vector3 a, Vector3 b, Vector3 d)
    {
        const Vector3 q[3] = {a, b, d}, side = Vector3Normalize(Vector3CrossProduct(Vector3Subtract(b, a), Vector3Subtract(d, a)));
        Vector3 p[3], n[3]; Color col[3];
        for (int i = 0; i < 3; ++i)
        {
            const float u = ClampF(q[i].y / flat * 0.5f + 0.5f, 0.0f, 1.0f);
            const Vector3 v = Vector3Lerp(low, high, u);
            p[i] = {c.x + q[i].x * r, c.y + q[i].y * r, c.z + q[i].z * r}; n[i] = rough ? side : Vector3Normalize(q[i]);
            col[i] = {(unsigned char)v.x, (unsigned char)v.y, (unsigned char)v.z, 255};
        }
        geo::Triangle(p, n, col);
    };
    for (int i = 0; i < rings; ++i)
        for (int j = 0; j < slices; ++j)
        {
            const Vector3 a = at(i, j), b = at(i, j + 1), d = at(i + 1, j), e = at(i + 1, j + 1);
            if (i > 0) tri(a, b, e);
            if (i < rings - 1) tri(a, e, d);
        }
}

// Everything is one unit tall and stands on the ground at 0.
void MakeShapes(int planet)
{
    for (auto &k : g_shape) for (Mesh &m : k) { if (m.vertexCount > 0) UnloadMesh(m); m = Mesh{}; }
    const bool other = planet == 3;
    const Vector3 needleLow = other ? Vector3{26, 66, 70} : Vector3{26, 42, 24}, needleHigh = other ? Vector3{48, 108, 104} : Vector3{52, 78, 42};
    const Vector3 leafLow = other ? Vector3{40, 84, 66} : Vector3{34, 48, 24}, leafHigh = other ? Vector3{80, 128, 100} : Vector3{74, 96, 46};
    const Color bark = {84, 66, 50, 255};
    for (int d = 0; d < 3; ++d)
    {
        for (int k = 0; k < 2; ++k)
        {
            geo::BeginOwn();
            if (planet < 2)
            {
                const Vector3 low = planet == 1 ? Vector3{88, 54, 40} : Vector3{96, 94, 92}, high = planet == 1 ? Vector3{150, 98, 70} : Vector3{150, 147, 142};
                Ball({0, 0.10f, 0}, 0.62f, k ? 0.55f : 0.80f, d == 0 ? 5 : d == 1 ? 3 : 2, d == 0 ? 8 : d == 1 ? 5 : 4, low, high, 5u + 40u * k);
            }
            else if (k == 0)
            {
                if (d == 0)
                {
                    geo::CylinderEx({0, -0.12f, 0}, {0, 0.30f, 0}, 0.026f, 0.018f, 5, bark);
                    for (int i = 0; i < 6; ++i)
                    {
                        const float u = i / 6.0f, y = 0.10f + 0.80f * u;
                        Cone(y, y + 0.30f - 0.13f * u, 0.215f * powf(1.0f - u, 0.8f) + 0.022f, 8, Vector3Scale(needleLow, 0.75f + 0.5f * u), Vector3Lerp(needleLow, needleHigh, 0.35f + 0.65f * u), 1.3f * i);
                    }
                }
                else if (d == 1) { Cone(0.06f, 0.62f, 0.215f, 5, needleLow, Vector3Lerp(needleLow, needleHigh, 0.6f), 0.3f); Cone(0.42f, 1.0f, 0.135f, 5, Vector3Lerp(needleLow, needleHigh, 0.3f), needleHigh, 1.0f); }
                else Cone(0.0f, 1.0f, 0.20f, 4, needleLow, needleHigh, 0.4f);
            }
            else if (d == 0)
            {
                geo::CylinderEx({0, -0.12f, 0}, {0, 0.45f, 0}, 0.040f, 0.024f, 5, bark);
                for (int i = 0; i < 9; ++i)
                {
                    const float a = 2.4f * i + 0.7f, u = i / 8.0f, out = 0.235f * sqrtf(1.0f - 0.85f * u);
                    Ball({out * cosf(a), 0.36f + 0.42f * u + 0.05f * Hash01(i * 5u + 2u), out * sinf(a)}, 0.195f - 0.05f * u + 0.04f * Hash01(i * 5u + 1u), 0.80f, 5, 8, Vector3Scale(leafLow, 0.7f + 0.4f * u), Vector3Lerp(leafLow, leafHigh, 0.5f + 0.5f * u), 0, 100u + 60u * i);
                }
            }
            else if (d == 1) { geo::CylinderEx({0, -0.12f, 0}, {0, 0.35f, 0}, 0.036f, 0.030f, 3, bark); Ball({0, 0.58f, 0}, 0.37f, 1.05f, 4, 7, leafLow, leafHigh, 0, 900u); }
            else Ball({0, 0.55f, 0}, 0.37f, 1.1f, 2, 4, leafLow, leafHigh, 0);
            g_shape[k][d] = geo::EndOwn();
        }
    }
    g_shaped = true;
}

// How many of them are left at a distance: the same line is in WORLD_VS.
float Share(float d, float reach) { return powf(std::min(180.0f / std::max(d, 1.0f), 1.0f), 1.1f) * (1.0f - Smooth01((d / reach - 0.72f) / 0.28f)); }

bool BlocksView(float x, float z)        // of the camera at the pad
{
    const float t = ClampF((x * -58.0f + z * 66.0f) / (58.0f * 58.0f + 66.0f * 66.0f), 0.0f, 1.15f), dx = x + 58.0f * t, dz = z - 66.0f * t;
    return dx * dx + dz * dz < 13.0f * 13.0f;
}

void Plant(int planet)
{
    struct Seed { int plot; One one; int kind; float order; };
    std::vector<Seed> all;
    const int N = (int)(REACH / STEP), WIDE = 40;
    all.reserve(150000);
    for (int i = -N; i <= N; ++i)
        for (int j = -N; j <= N; ++j)
        {
            const unsigned id = (unsigned)((i + 3000) * 6007 + (j + 3000)) * 5u;
            const float x = (i + 0.15f + 0.7f * Hash01(id)) * STEP, z = (j + 0.15f + 0.7f * Hash01(id + 1u)) * STEP, r = sqrtf(x * x + z * z), dice = Hash01(id + 2u);
            if (r > REACH || r < 24.0f) continue;
            float size, chance;
            int kind = 0;
            const float slow = 0.5f + 0.25f * sinf(x * 0.047f + 1.3f) + 0.25f * sinf(z * 0.053f + x * 0.021f);
            if (planet >= 2)
            {
                if (x > Coast(z) - 24.0f) continue;
                const float wood = relief::Wood(x, z), town = sqrtf((x - TOWN_X) * (x - TOWN_X) + (z - TOWN_Z) * (z - TOWN_Z));
                chance = 0.95f * wood;
                if (r < 300.0f) chance = std::max(chance, 0.16f * Smooth01((slow - 0.52f) / 0.3f) * Smooth01((x - Coast(z) + 24.0f) / -40.0f));
                if (town < 214.0f) chance = 0.06f;
                else if (r > 250.0f && town > 235.0f) chance = std::max(chance, 0.006f);
                if (dice > chance) continue;
                if (r < 420.0f && (BlocksView(x, z) || site::Built(x, z, 2.6f))) continue;
                const float y = relief::Height(x, z);
                kind = Hash01(id + 3u) < ClampF(0.72f - 0.012f * (y - 8.0f) - (r < 300.0f ? 0.1f : 0.0f), 0.04f, 0.8f) ? 1 : 0;
                size = (kind ? 1.35f : 1.75f) + (kind ? 1.0f : 1.7f) * Hash01(id + 4u);
                if (town < 214.0f) size *= 0.62f;
            }
            else
            {
                // Stones, a few large ones and many small.
                chance = 0.012f + 0.09f * Smooth01((slow - 0.55f) / 0.4f) + 0.05f * Smooth01((r - 300.0f) / 500.0f);
                if (dice > chance || r > 900.0f || (r < 150.0f && site::Built(x, z, 3.0f)) || (x - DIVERT_X) * (x - DIVERT_X) + z * z < 26.0f * 26.0f || BlocksView(x, z)) continue;
                const float h = Hash01(id + 4u);
                kind = Hash01(id + 3u) < 0.5f ? 1 : 0;
                size = 0.14f + 0.26f * h + 1.9f * powf(h, 14.0f);
            }
            Seed s;
            s.plot = ((int)floorf(x / PLOT) + WIDE / 2) * WIDE + (int)floorf(z / PLOT) + WIDE / 2;
            s.kind = kind; s.order = Hash01(id * 3u + 77u);
            s.one = {x, TerrainHeight(planet, x, z) - 0.05f * size, z, size, (unsigned char)(255.0f * Hash01(id + 9u)), (unsigned char)(255.0f * Hash01(id + 10u)), 0, 0};
            all.push_back(s);
        }
    std::sort(all.begin(), all.end(), [](const Seed &a, const Seed &b) { return a.plot != b.plot ? a.plot < b.plot : a.kind != b.kind ? a.kind < b.kind : a.order < b.order; });
    std::vector<One> out;
    out.reserve(all.size());
    g_plots.clear();
    for (size_t i = 0; i < all.size();)
    {
        Plot p;
        p.box = {{1e9f, 1e9f, 1e9f}, {-1e9f, -1e9f, -1e9f}};
        const int here = all[i].plot;
        for (int k = 0; k < 2; ++k)
        {
            size_t e = i;
            while (e < all.size() && all[e].plot == here && all[e].kind == k) ++e;
            p.from[k] = (int)out.size(); p.count[k] = (int)(e - i);
            for (size_t q = i; q < e; ++q)
            {
                One o = all[q].one;
                o.rank = (unsigned char)(255.0f * (q - i) / std::max((float)(e - i), 1.0f));
                p.box.min = Vector3Min(p.box.min, {o.x - o.size, o.y - o.size, o.z - o.size}); p.box.max = Vector3Max(p.box.max, {o.x + o.size, o.y + 1.4f * o.size, o.z + o.size});
                out.push_back(o);
            }
            i = e;
        }
        g_plots.push_back(p);
    }
    g_count = (int)out.size();
    if (g_buffer) rlUnloadVertexBuffer(g_buffer);
    g_buffer = g_count ? rlLoadVertexBuffer(out.data(), (int)(out.size() * sizeof(One)), false) : 0;
    rlDisableVertexBuffer();
}
// The meadow goes with the camera: tufts on a grid, so that the same ones stand in the same places when it comes back.
const float MEADOW = 40.0f, GAP = 0.40f, PATCH = 14.0f;
const int PATCHES = 8, MOST = 42000;
struct Meadow { unsigned buffer = 0; int world = -1; Vector2 at = {1e9f, 0.0f}; double when = -1.0; int from[PATCHES * PATCHES] = {}, count[PATCHES * PATCHES] = {}; BoundingBox box[PATCHES * PATCHES]{}; Mesh tuft{}; } g_meadow;

void MakeTuft(int planet)
{
    const Vector3 low = planet == 3 ? Vector3{40, 82, 70} : Vector3{58, 74, 36}, high = planet == 3 ? Vector3{96, 148, 118} : Vector3{140, 144, 78};
    auto col = [](Vector3 c) { return Color{(unsigned char)c.x, (unsigned char)c.y, (unsigned char)c.z, 255}; };
    if (g_meadow.tuft.vertexCount > 0) UnloadMesh(g_meadow.tuft);
    geo::BeginOwn();
    if (planet < 2)         // stones
    {
        const Vector3 dark = planet == 1 ? Vector3{92, 54, 38} : Vector3{78, 77, 75}, light = planet == 1 ? Vector3{158, 98, 68} : Vector3{150, 148, 144};
        Ball({0, 0.10f, 0}, 0.60f, 0.72f, 3, 6, dark, light, 77u);
        g_meadow.tuft = geo::EndOwn();
        return;
    }
    for (int i = 0; i < 6; ++i)
    {
        const float a = 1.047f * i + 0.6f * Hash01(i * 7u + 3u), tall = 0.62f + 0.38f * Hash01(i * 7u + 4u), lean = 0.22f + 0.38f * Hash01(i * 7u + 5u), w = 0.050f;
        const Vector3 out = {cosf(a), 0.0f, sinf(a)}, side = {-sinf(a) * w, 0.0f, cosf(a) * w};
        auto on = [&](float u, float s) { return Vector3{out.x * (0.05f + lean * u * u) + side.x * s, tall * u - 0.03f, out.z * (0.05f + lean * u * u) + side.z * s}; };
        const Vector3 n = Vector3Normalize({out.x * 0.45f, 1.0f, out.z * 0.45f}), N[3] = {n, n, n};
        const Color c0 = col(low), c1 = col(Vector3Lerp(low, high, 0.55f)), c2 = col(high);
        const Vector3 p[3][3] = {{on(0.0f, -1), on(0.0f, 1), on(0.55f, 0.75f)}, {on(0.0f, -1), on(0.55f, 0.75f), on(0.55f, -0.75f)}, {on(0.55f, -0.75f), on(0.55f, 0.75f), on(1.0f, 0)}};
        const Color c[3][3] = {{c0, c0, c1}, {c0, c1, c1}, {c1, c1, c2}};
        for (int k = 0; k < 3; ++k) geo::Triangle(p[k], N, c[k]);
    }
    g_meadow.tuft = geo::EndOwn();
}

void Grow(int planet, Vector3 eye)
{
    static std::vector<One> all[PATCHES * PATCHES], out;
    for (auto &v : all) v.clear();
    Meadow &m = g_meadow;
    const float left = eye.x - 0.5f * PATCHES * PATCH, back = eye.z - 0.5f * PATCHES * PATCH, wide = MEADOW + 6.0f;
    const int i0 = (int)floorf((eye.x - wide) / GAP), i1 = (int)ceilf((eye.x + wide) / GAP), j0 = (int)floorf((eye.z - wide) / GAP), j1 = (int)ceilf((eye.z + wide) / GAP);
    for (int i = i0; i <= i1; ++i)
        for (int j = j0; j <= j1; ++j)
        {
            const unsigned id = (unsigned)((i + 9000) * 18013 + (j + 9000)) * 7u;
            const float x = (i + Hash01(id)) * GAP, z = (j + Hash01(id + 1u)) * GAP, dx = x - eye.x, dz = z - eye.z, d2 = dx * dx + dz * dz;
            if (d2 > wide * wide || d2 < 0.8f) continue;
            const int plot = std::min(std::max((int)((x - left) / PATCH), 0), PATCHES - 1) * PATCHES + std::min(std::max((int)((z - back) / PATCH), 0), PATCHES - 1);
            if (planet < 2)
            {
                // Stones: in fields, very many small ones and now and then a large one.
                const float field = 0.5f + 0.28f * sinf(x * 0.23f + 1.9f * sinf(z * 0.13f)) + 0.22f * sinf(z * 0.37f + 1.5f * sinf(x * 0.19f)), h = Hash01(id + 3u);
                if (Hash01(id + 2u) > 0.03f + 0.40f * field * field || site::Built(x, z, 0.5f)) continue;
                const float size = 0.022f + 0.045f * h + 0.24f * powf(h, 14.0f);
                all[plot].push_back({x, TerrainHeight(planet, x, z) - 0.12f * size, z, size, (unsigned char)(255.0f * Hash01(id + 4u)), (unsigned char)(255.0f * Hash01(id + 5u)), (unsigned char)(id * 37u >> 3), 0});
                continue;
            }
            // Thick in some places, thin in others, none on the sand and where people have built.
            const float lush = 0.5f + 0.22f * sinf(x * 0.31f + 1.7f * sinf(z * 0.11f)) + 0.20f * sinf(z * 0.43f + 1.3f * sinf(x * 0.17f)), shore = Coast(z) - x;
            if (Hash01(id + 2u) > 0.35f + 0.65f * lush || shore < 17.0f + 5.0f * Hash01(id + 6u) || site::Built(x, z, 0.35f)) continue;
            if (relief::Wood(x, z) > 0.6f) continue;
            const float h = Hash01(id + 3u), size = (0.13f + 0.20f * h) * (0.65f + 0.75f * lush);
            all[plot].push_back({x, TerrainHeight(planet, x, z) - 0.01f, z, size, (unsigned char)(255.0f * Hash01(id + 4u)), (unsigned char)(255.0f * ClampF(0.25f + 0.5f * lush + 0.35f * (Hash01(id + 5u) - 0.5f), 0.0f, 1.0f)), (unsigned char)(id * 37u >> 3), 0});
        }
    out.clear();
    for (int p = 0; p < PATCHES * PATCHES; ++p)
    {
        m.from[p] = (int)out.size();
        BoundingBox &b = m.box[p] = {{1e9f, 1e9f, 1e9f}, {-1e9f, -1e9f, -1e9f}};
        for (const One &o : all[p])
        {
            if ((int)out.size() >= MOST) break;
            b.min = Vector3Min(b.min, {o.x - o.size, o.y, o.z - o.size}); b.max = Vector3Max(b.max, {o.x + o.size, o.y + o.size, o.z + o.size});
            out.push_back(o);
        }
        m.count[p] = (int)out.size() - m.from[p];
    }
    if (!m.buffer) m.buffer = rlLoadVertexBuffer(nullptr, MOST * (int)sizeof(One), true);
    if (!out.empty()) rlUpdateVertexBuffer(m.buffer, out.data(), (int)(out.size() * sizeof(One)), 0);
    rlDisableVertexBuffer();
    if (m.world != planet) MakeTuft(planet);
    m.world = planet; m.at = {eye.x, eye.z}; m.when = GetTime();
}

// The numbers of each one, for the shape that is drawn next.
void Feed(unsigned buffer, int from)
{
    rlEnableVertexBuffer(buffer);
    const int at = from * (int)sizeof(One);
    rlEnableVertexAttribute(AT); rlSetVertexAttribute(AT, 4, RL_FLOAT, false, sizeof(One), at); rlSetVertexAttributeDivisor(AT, 1);
    rlEnableVertexAttribute(LOOK); rlSetVertexAttribute(LOOK, 4, RL_UNSIGNED_BYTE, true, sizeof(One), at + 16); rlSetVertexAttributeDivisor(LOOK, 1);
}

// Sets the shader up; the shapes only bring their triangles.
Matrix Begin(float fade, float reach, float sway)
{
    SurfaceLook look;
    look.spec = 0.02f;
    const Material &m = render::Solid(SOLID_SCENERY, look, fade);
    const Matrix place = render::WorldShift(), view = MatrixMultiply(MatrixMultiply(place, rlGetMatrixModelview()), rlGetMatrixProjection());
    render::Many(true, reach, sway);
    rlDrawRenderBatchActive();
    rlEnableShader(m.shader.id);
    const float white[4] = {1, 1, 1, 1};
    if (m.shader.locs[SHADER_LOC_COLOR_DIFFUSE] >= 0) rlSetUniform(m.shader.locs[SHADER_LOC_COLOR_DIFFUSE], white, SHADER_UNIFORM_VEC4, 1);
    rlSetUniformMatrix(m.shader.locs[SHADER_LOC_MATRIX_MVP], view);
    if (m.shader.locs[SHADER_LOC_MATRIX_MODEL] >= 0) rlSetUniformMatrix(m.shader.locs[SHADER_LOC_MATRIX_MODEL], place);
    return view;
}
void End()
{
    rlDisableVertexArray();
    rlDisableVertexBuffer();
    rlDisableShader();
    render::Many(false, 1.0f, 0.0f);
}
} // namespace

namespace nature
{
void Stone(Vector3 at, float r, Color low, Color high, unsigned seed)
{
    Ball(at, r, 0.60f + 0.25f * Hash01(seed), 6, 10, {(float)low.r, (float)low.g, (float)low.b}, {(float)high.r, (float)high.g, (float)high.b}, 1000u + 97u * seed);
}

void Grass(int planet, float fade)
{
    if (render::Quality() == 0 || render::Strained() || fade < 0.4f || relief::World() != planet) return;
    const Vector3 eye = render::Eye();
    if (eye.x * eye.x + eye.z * eye.z > REACH * REACH || eye.y - TerrainHeight(planet, eye.x, eye.z) > 12.0f) return;
    Meadow &m = g_meadow;
    const float gone = hypotf(eye.x - m.at.x, eye.z - m.at.y);
    if (m.world != planet || gone > MEADOW || (gone > 5.0f && GetTime() - m.when > 0.2)) Grow(planet, eye);
    const Matrix view = Begin(fade, MEADOW, planet >= 2 ? 4.0f : 0.0f);
    if (planet >= 2) rlDisableBackfaceCulling();
    for (int p = 0; p < PATCHES * PATCHES; ++p)
    {
        if (m.count[p] <= 0 || geo::OutOfView(m.box[p], view)) continue;
        rlEnableVertexArray(m.tuft.vaoId);
        Feed(m.buffer, m.from[p]);
        rlDrawVertexArrayInstanced(0, m.tuft.vertexCount, m.count[p]);
    }
    rlEnableBackfaceCulling();
    End();
}

void Ready(int planet)
{
    if (planet == g_world) return;
    g_world = planet;
    const double t0 = GetTime();
    MakeShapes(planet);
    Plant(planet);
    TraceLog(LOG_INFO, "NATURE: %d in %d plots, %.0f ms", g_count, (int)g_plots.size(), (GetTime() - t0) * 1000.0);
}

void Draw(int planet, float fade, bool all)
{
    if (planet != g_world || !g_buffer || fade < 0.4f) return;
    const Vector3 eye = render::Eye();
    const float reach = all ? 1e6f : render::Quality() == 0 ? 420.0f : render::Quality() == 1 ? (render::Strained() ? 560.0f : 850.0f) : 1250.0f;
    if (!all && eye.y > reach + 150.0f) return;
    const Matrix view = Begin(fade, reach, planet >= 2 ? 1.0f : 0.0f);
    int drawn = 0;
    for (const Plot &p : g_plots)
    {
        if (geo::OutOfView(p.box, view)) continue;
        float d = 0.0f;
        if (!all)
        {
            const Vector3 n = {ClampF(eye.x, p.box.min.x, p.box.max.x), ClampF(eye.y, p.box.min.y, p.box.max.y), ClampF(eye.z, p.box.min.z, p.box.max.z)};
            d = Vector3Distance(n, eye);
        }
        const float share = all ? 1.0f : Share(d, reach);
        if (share <= 0.0f) continue;
        const int fine = all ? 1 : d < 90.0f ? 0 : d < 300.0f ? 1 : 2;
        for (int k = 0; k < 2; ++k)
        {
            const int many = std::min((int)ceilf((share + 0.01f) * p.count[k]), p.count[k]);
            if (many <= 0) continue;
            const Mesh &s = g_shape[k][fine];
            rlEnableVertexArray(s.vaoId);
            Feed(g_buffer, p.from[k]);
            rlDrawVertexArrayInstanced(0, s.vertexCount, many);
            drawn += many;
        }
    }
    End();
    g_drawn = drawn;
}

int Drawn() { return g_drawn; }

void Unload()
{
    if (g_buffer) rlUnloadVertexBuffer(g_buffer);
    g_buffer = 0;
    if (g_meadow.buffer) rlUnloadVertexBuffer(g_meadow.buffer);
    if (g_meadow.tuft.vertexCount > 0) UnloadMesh(g_meadow.tuft);
    g_meadow = Meadow{};
    for (auto &k : g_shape) for (Mesh &m : k) { if (m.vertexCount > 0) UnloadMesh(m); m = Mesh{}; }
    g_world = -1;
}
}
