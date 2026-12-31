// Starship and Super Heavy meshes, generated in code.
//
// Scale: 9 m diameter = 2.14 units; Starship 12 units, Super Heavy 17 units tall.
// Drawn part by part with the world shader, each part with its own paint.

#include "vehicle_models.h"
#include "config.h"
#include "util.h"
#include "raptor.h"
#include "renderer.h"
#include "raymath.h"
#include <functional>
#include <cstring>
#include <cstdio>

namespace
{
const float R = 1.07f;              // hull radius
const float NOSE_Y = 7.95f;         // where the barrel ends and the nose begins
const float FIN_Y = 15.36f;
const float BOOSTER_TOP = 15.85f;   // hull top; the hot-stage ring sits above

const Paint STEEL_PAINT = {{204, 209, 214, 255}, 0.90f, 60.0f, 0.95f, 0.0f, 0.0f};
const Paint BOOSTER_STEEL = {{200, 205, 210, 255}, 0.90f, 55.0f, 0.95f, 0.0f, 0.75f};
const Paint TRIM = {{150, 156, 163, 255}, 0.60f, 40.0f, 0.45f, 0.0f, 0.0f};
// tiles: 1 = heat shield of the hull (its edge follows the tiles), 1.2 = tiles elsewhere, 2 = engine bell
const Paint TILE_PAINT = {{31, 32, 35, 255}, 0.20f, 14.0f, 0.0f, 1.2f, 0.0f};
const Paint SHIELD_PAINT = {{31, 32, 35, 255}, 0.20f, 14.0f, 0.0f, 1.0f, 0.0f};
const Paint LETTERS = {{22, 24, 28, 255}, 0.20f, 20.0f, 0.0f, 0.0f, 0.0f};
const Paint DARK = {{34, 36, 40, 255}, 0.15f, 14.0f, 0.0f, 0.0f, 0.0f};
const Paint BELL = {{158, 154, 150, 255}, 0.90f, 46.0f, 0.62f, 2.0f, 0.0f};
const Paint PLUMBING = {{92, 95, 100, 255}, 0.60f, 34.0f, 0.40f, 0.0f, 0.0f};
const Paint FIN_PAINT = {{122, 124, 126, 255}, 0.50f, 30.0f, 0.40f, 0.0f, 0.0f};
const Paint WHITE_COAT = {{228, 230, 231, 255}, 0.30f, 26.0f, 0.04f, 0.0f, 0.0f};
const Paint GREY_COAT = {{176, 180, 184, 255}, 0.30f, 24.0f, 0.06f, 0.0f, 0.0f};
const Paint SOLAR_CELLS = {{22, 32, 74, 255}, 0.90f, 56.0f, 0.30f, 0.0f, 0.0f};
const Paint WINDOW = {{16, 21, 30, 255}, 1.00f, 90.0f, 0.30f, 0.0f, 0.0f};
const Paint TARGET = {{216, 112, 34, 255}, 0.20f, 20.0f, 0.0f, 0.0f, 0.0f};

using Curve = std::function<float(float)>;

bool g_coarse = false;                              // building the simpler model
int Seg(int fine) { return g_coarse ? std::max(6, fine * 2 / 5) : fine; }
float g_stretch = 0.0f;                             // extra length of the barrel (the tanker)
const float TANKER_STRETCH = 1.5f;

struct Builder
{
    std::vector<float> pos, nrm;

    void V(Vector3 p, Vector3 n)
    {
        pos.insert(pos.end(), {p.x, p.y, p.z});
        nrm.insert(nrm.end(), {n.x, n.y, n.z});
    }
    void Quad(const Vector3 p[4], const Vector3 n[4])
    {
        for (int i : {0, 1, 2, 0, 2, 3}) V(p[i], n[i]);
    }
    void Flat(Vector3 a, Vector3 b, Vector3 c, Vector3 d, Vector3 n)
    {
        const Vector3 p[4] = {a, b, c, d}, m[4] = {n, n, n, n};
        Quad(p, m);
    }

    // Surface of revolution between two angles that may depend on the height.
    void Lathe(float y0, float y1, int rows, int seg, const Curve &rad, const Curve &a0, const Curve &a1, Vector3 at = {0, 0, 0})
    {
        auto point = [&](int i, int j, Vector3 &p, Vector3 &n)
        {
            const float y = LerpF(y0, y1, (float)i / rows), e = (y1 - y0) * 0.01f;
            const float a = LerpF(a0(y), a1(y), (float)j / seg), r = rad(y);
            const float lo = ClampF(y - e, std::min(y0, y1), std::max(y0, y1)), hi = ClampF(y + e, std::min(y0, y1), std::max(y0, y1));
            const float slope = (rad(hi) - rad(lo)) / (hi - lo);
            p = {at.x + r * cosf(a), at.y + y, at.z + r * sinf(a)};
            n = Vector3Normalize({cosf(a), -slope, sinf(a)});
        };
        for (int i = 0; i < rows; ++i)
            for (int j = 0; j < seg; ++j)
            {
                Vector3 p[4], n[4];
                point(i, j, p[0], n[0]); point(i + 1, j, p[1], n[1]);
                point(i + 1, j + 1, p[2], n[2]); point(i, j + 1, p[3], n[3]);
                Quad(p, n);
            }
    }
    void Round(float y0, float y1, int rows, int seg, const Curve &rad, Vector3 at = {0, 0, 0})
    {
        Lathe(y0, y1, rows, seg, rad, [](float) { return 0.0f; }, [](float) { return 2.0f * MY_PI; }, at);
    }
    void Tube(float y0, float y1, float r, int seg, Vector3 at = {0, 0, 0})
    {
        Round(y0, y1, 1, seg, [r](float) { return r; }, at);
    }
    void Disc(float y, float r0, float r1, int seg, float ny, Vector3 at = {0, 0, 0})
    {
        for (int j = 0; j < seg; ++j)
        {
            const float a = 2.0f * MY_PI * j / seg, b = 2.0f * MY_PI * (j + 1) / seg;
            Flat({at.x + r0 * cosf(a), at.y + y, at.z + r0 * sinf(a)}, {at.x + r1 * cosf(a), at.y + y, at.z + r1 * sinf(a)},
                 {at.x + r1 * cosf(b), at.y + y, at.z + r1 * sinf(b)}, {at.x + r0 * cosf(b), at.y + y, at.z + r0 * sinf(b)}, {0, ny, 0});
        }
    }
    // Raised band around the hull.
    void Band(float y0, float y1, float r, float out, int seg)
    {
        Tube(y0, y1, r + out, seg);
        Disc(y0, r - 0.01f, r + out, seg, -1);
        Disc(y1, r - 0.01f, r + out, seg, 1);
    }
    // Box given by its centre and three half axes.
    void Box(Vector3 c, Vector3 u, Vector3 v, Vector3 w)
    {
        const Vector3 ax[3] = {u, v, w};
        for (int k = 0; k < 3; ++k)
            for (int s = -1; s <= 1; s += 2)
            {
                const Vector3 n = Vector3Normalize(Vector3Scale(ax[k], (float)s)), o = Vector3Add(c, Vector3Scale(ax[k], (float)s));
                const Vector3 a = ax[(k + 1) % 3], b = ax[(k + 2) % 3];
                Flat(Vector3Subtract(Vector3Subtract(o, a), b), Vector3Subtract(Vector3Add(o, a), b),
                     Vector3Add(Vector3Add(o, a), b), Vector3Add(Vector3Subtract(o, a), b), n);
            }
    }
    void Bar(Vector3 a, Vector3 b, float w, float h)
    {
        const Vector3 d = Vector3Subtract(b, a), A = Vector3Normalize(d);
        const Vector3 ref = fabsf(A.y) < 0.95f ? Vector3{0, 1, 0} : Vector3{0, 0, 1};
        const Vector3 S = Vector3Normalize(Vector3CrossProduct(ref, A)), U = Vector3CrossProduct(A, S);
        Box(Vector3Scale(Vector3Add(a, b), 0.5f), Vector3Scale(S, w * 0.5f), Vector3Scale(U, h * 0.5f), Vector3Scale(d, 0.5f));
    }
    // Turned shape standing on the hull: rim = (radius, height above the hull).
    void Boss(float a, float y, float hull, const std::vector<Vector2> &rim, int seg)
    {
        const Vector3 o = {cosf(a), 0, sinf(a)}, t = {-sinf(a), 0, cosf(a)};
        auto P = [&](Vector2 q, float b) { const float w = q.x * cosf(b), u = q.x * sinf(b), r = hull + q.y; return Vector3{o.x * r + t.x * w, y + u, o.z * r + t.z * w}; };
        for (size_t i = 0; i + 1 < rim.size(); ++i)
        {
            const Vector2 d = Vector2Normalize({rim[i + 1].x - rim[i].x, rim[i + 1].y - rim[i].y});
            for (int j = 0; j < seg; ++j)
            {
                const float b0 = 2.0f * MY_PI * j / seg, b1 = 2.0f * MY_PI * (j + 1) / seg;
                auto N = [&](float b) { return Vector3Normalize(Vector3{o.x * -d.x + (t.x * cosf(b)) * d.y, sinf(b) * d.y, o.z * -d.x + (t.z * cosf(b)) * d.y}); };
                const Vector3 p[4] = {P(rim[i], b0), P(rim[i + 1], b0), P(rim[i + 1], b1), P(rim[i], b1)}, n[4] = {N(b0), N(b0), N(b1), N(b1)};
                Quad(p, n);
            }
        }
    }
    // Round body along a path, for fairings. t runs from 0 to 1.
    void Sweep(int rows, int seg, const std::function<Vector3(float)> &path, const Curve &rad)
    {
        auto ring = [&](int i, int j, Vector3 &p, Vector3 &n)
        {
            const float s = (float)i / rows, e = 0.004f, b = 2.0f * MY_PI * j / seg;
            const Vector3 c = path(s), A = Vector3Normalize(Vector3Subtract(path(std::min(s + e, 1.0f)), path(std::max(s - e, 0.0f))));
            const Vector3 S = Vector3Normalize(Vector3CrossProduct(fabsf(A.y) < 0.95f ? Vector3{0, 1, 0} : Vector3{0, 0, 1}, A)), U = Vector3CrossProduct(A, S);
            const Vector3 d = Vector3Add(Vector3Scale(S, cosf(b)), Vector3Scale(U, sinf(b)));
            const float len = Vector3Distance(path(std::min(s + e, 1.0f)), path(std::max(s - e, 0.0f)));
            const float slope = (rad(std::min(s + e, 1.0f)) - rad(std::max(s - e, 0.0f))) / std::max(len, 1e-5f);
            p = Vector3Add(c, Vector3Scale(d, rad(s)));
            n = Vector3Normalize(Vector3Subtract(d, Vector3Scale(A, ClampF(slope, -3.0f, 3.0f))));
        };
        for (int i = 0; i < rows; ++i)
            for (int j = 0; j < seg; ++j)
            {
                Vector3 p[4], n[4];
                ring(i, j, p[0], n[0]); ring(i + 1, j, p[1], n[1]); ring(i + 1, j + 1, p[2], n[2]); ring(i, j + 1, p[3], n[3]);
                Quad(p, n);
            }
    }
    // Upright strip standing on the hull at angle a.
    void Rib(float a, float y0, float y1, float width, float depth)
    {
        const Vector3 o = {cosf(a), 0, sinf(a)}, t = {-sinf(a), 0, cosf(a)};
        const float mid = R + depth * 0.5f - 0.01f;
        Box({o.x * mid, 0.5f * (y0 + y1), o.z * mid}, Vector3Scale(o, depth * 0.5f + 0.01f), {0, 0.5f * (y1 - y0), 0}, Vector3Scale(t, width * 0.5f));
    }

    void Finish(std::vector<VehiclePart> &out, const Paint &paint, int joint = -1, int engines = 0)
    {
        VehiclePart part;
        part.engines = engines;
        part.paint = paint;
        part.joint = joint;
        Mesh &m = part.mesh;
        m.vertexCount = (int)pos.size() / 3;
        m.triangleCount = m.vertexCount / 3;
        const unsigned bytes = (unsigned)(pos.size() * sizeof(float));
        m.vertices = (float *)MemAlloc(bytes);
        m.normals = (float *)MemAlloc(bytes);
        std::copy(pos.begin(), pos.end(), m.vertices);
        std::copy(nrm.begin(), nrm.end(), m.normals);
        UploadMesh(&m, false);
        out.push_back(part);
        pos.clear();
        nrm.clear();
    }
};

// Bell opening at 'exit', mounted at 'top'.
void Raptor(Builder &bell, Builder &pipes, float x, float z, float top, float exit, float re, int seg)
{
    const Vector3 at = {x, 0, z};
    seg = Seg(seg);
    const float throat = LerpF(exit, top, 0.62f), rt = re * 0.34f, len = throat - exit;
    bell.Round(exit, throat, g_coarse ? 5 : 12, seg, [=](float y) { return LerpF(re, rt, powf(ClampF((y - exit) / len, 0, 1), 1.75f)); }, at);
    bell.Round(exit - 0.004f, exit + len * 0.07f, 1, seg, [=](float) { return re * 1.035f; }, at);        // rolled lip
    if (!g_coarse)
    {
        bell.Disc(exit - 0.004f, re * 0.965f, re * 1.035f, seg, -1, at);
        // Collector ring at the throat, then the chamber with its flange.
        pipes.Round(throat - re * 0.16f, throat + re * 0.16f, 5, seg, [=](float y) { const float t = (y - throat) / (re * 0.165f); return rt * 0.98f + re * 0.17f * sqrtf(std::max(1.0f - t * t, 0.0f)); }, at);
        pipes.Tube(LerpF(throat, top, 0.66f), LerpF(throat, top, 0.74f), re * 0.70f, seg, at);
        pipes.Disc(LerpF(throat, top, 0.66f), re * 0.5f, re * 0.70f, seg, -1, at);
    }
    // Chamber, turbopumps and feed lines.
    pipes.Round(throat, top, 3, seg / 2 + 4, [=](float y) { return LerpF(rt, re * 0.58f, Smooth01((y - throat) / (top - throat) * 2.0f)); }, at);
    const float a = atan2f(z, x + 1e-4f), h = top - throat;
    for (int s = -1; s <= 1; s += 2)
        pipes.Tube(throat + h * 0.15f, top, re * 0.24f, Seg(12), {x + re * 0.66f * cosf(a + s * 1.25f), 0, z + re * 0.66f * sinf(a + s * 1.25f)});
    pipes.Bar({x + re * 0.52f * cosf(a), throat + h * 0.2f, z + re * 0.52f * sinf(a)}, {x + re * 0.60f * cosf(a), top, z + re * 0.60f * sinf(a)}, re * 0.16f, re * 0.16f);
}

void TankerPipes(Builder &b);
void TankerMarks(Builder &b);

// What is bolted on, only in the model for close by: straps over the raceways, boxes for their
// connections, plates, bolts and nozzles.
void Straps(Builder &b, float a, float y0, float y1, float width, float depth)
{
    if (g_coarse) return;
    for (float y = y0; y < y1; y += 0.62f) b.Rib(a, y, y + 0.035f, width + 0.045f, depth + 0.010f);
    for (float y = y0 + 1.55f; y < y1 - 0.4f; y += 3.72f) b.Rib(a, y, y + 0.24f, width + 0.085f, depth + 0.022f);
}
void Bolts(Builder &b, float a, float y, float ra, float ry, int n, float hull)      // round a plate
{
    for (int j = 0; j < n && !g_coarse; ++j)
    {
        const float e = 2.0f * MY_PI * (j + 0.5f) / n;
        b.Boss(a + ra * cosf(e), y + ry * sinf(e), hull, {{0.013f, 0.0f}, {0.013f, 0.012f}, {0.001f, 0.014f}}, 6);
    }
}
void Plate(Builder &b, float a, float half, float y0, float y1, float out)           // a doubler, bent like the hull
{
    b.Lathe(y0, y1, 1, Seg(12), [out](float) { return R + out; }, [=](float) { return a - half; }, [=](float) { return a + half; });
    for (int s = -1; s <= 1; s += 2)        // its edges
    {
        b.Rib(a + s * half, y0, y1, 0.012f, out);
        b.Lathe(s < 0 ? y0 : y1 - 0.012f, s < 0 ? y0 + 0.012f : y1, 1, Seg(12), [out](float) { return R + out + 0.003f; }, [=](float) { return a - half; }, [=](float) { return a + half; });
    }
}
void Thrusters(Builder &b, Builder &dark, float a, float y)         // four cold gas nozzles on a small block
{
    b.Boss(a, y, R - 0.01f, {{0.105f, 0.0f}, {0.095f, 0.050f}, {0.001f, 0.056f}}, 4);
    for (int j = 0; j < 4; ++j)
    {
        const float e = MY_PI * 0.5f * j, da = 0.045f / R * cosf(e), dy = 0.045f * sinf(e);
        b.Boss(a + da, y + dy, R + 0.035f, {{0.016f, 0.0f}, {0.026f, 0.040f}, {0.021f, 0.040f}}, 10);
        dark.Boss(a + da, y + dy, R + 0.035f, {{0.021f, 0.036f}, {0.001f, 0.030f}}, 10);
    }
}

// ---------------------------------------------------------------- Starship
float ShipRadius(float y){
    if (y <= NOSE_Y + g_stretch) return R;
    const float t = ClampF((y - NOSE_Y - g_stretch) / (SHIP_HEIGHT - NOSE_Y), 0.0f, 1.0f);
    return std::max(R * powf(1.0f - powf(t, 1.9f), 0.72f), 0.004f);
}
// Half angle covered by heat-shield tiles, measured from the windward side.
float TileAngle(float y)
{
    return LerpF(1.60f, 2.05f, Smooth01((y - NOSE_Y) / 3.2f));
}

struct Hinge { float angle; int side; bool aft; };
const Hinge HINGES[4] = {{1.5708f, 1, true}, {-1.5708f, -1, true}, {1.92f, 1, false}, {-1.92f, -1, false}};

Vector3 HingePoint(int i)
{
    const float r = R - 0.02f;
    return {r * cosf(HINGES[i].angle), 0.0f, r * sinf(HINGES[i].angle)};
}

void Flap(std::vector<VehiclePart> &out, int i)
{
    const Hinge &h = HINGES[i];
    const Vector3 o = {cosf(h.angle), 0, sinf(h.angle)};                                  // outwards
    const Vector3 wind = Vector3Scale({-o.z, 0, o.x}, -(float)h.side);                    // tiled side
    const Vector3 base = HingePoint(i);
    // Outline as (distance from the hinge, height), counter-clockwise.
    const Vector2 aft[6] = {{0.0f, 0.28f}, {0.90f, 0.28f}, {0.99f, 0.40f}, {0.99f, 1.62f}, {0.90f, 1.88f}, {0.0f, 3.42f}};
    const Vector2 fwd[6] = {{-0.10f, 7.92f}, {0.62f, 7.98f}, {0.72f, 8.10f}, {0.72f, 8.72f}, {0.62f, 8.96f}, {-0.34f, 10.05f}};
    const Vector2 *p = h.aft ? aft : fwd;
    // Round the corners off (not the two at the hinge).
    std::vector<Vector2> rim(p, p + 6);
    const float raise = h.aft ? 0.0f : g_stretch;
    for (Vector2 &q : rim) q.y += raise;
    for (int pass = 0; pass < 3; ++pass)
    {
        std::vector<Vector2> next = {rim.front()};
        for (size_t k = 0; k + 1 < rim.size(); ++k)
        {
            if (k > 0) next.push_back(Vector2Lerp(rim[k], rim[k + 1], 0.22f));
            if (k + 2 < rim.size()) next.push_back(Vector2Lerp(rim[k], rim[k + 1], 0.78f));
        }
        next.push_back(rim.back());
        rim = next;
    }
    float y0 = 1e9f, y1 = -1e9f;
    for (const Vector2 &q : rim) { y0 = std::min(y0, q.y); y1 = std::max(y1, q.y); }
    auto outer = [&](float y)           // the outline at this height
    {
        float x = -1.0f;
        for (size_t k = 0; k + 1 < rim.size(); ++k)
        {
            const Vector2 a = rim[k], b = rim[k + 1];
            if (y < std::min(a.y, b.y) - 1e-5f || y > std::max(a.y, b.y) + 1e-5f) continue;
            x = std::max(x, fabsf(b.y - a.y) < 1e-5f ? std::max(a.x, b.x) : LerpF(a.x, b.x, ClampF((y - a.y) / (b.y - a.y), 0, 1)));
        }
        return x;
    };
    auto inner = [&](float y) { return LerpF(rim.front().x, rim.back().x, ClampF((y - rim.front().y) / (rim.back().y - rim.front().y), 0, 1)); };
    // Thick at the hinge, thin outside, with a round nose all along the edge.
    auto half = [&](float x, float y)
    {
        float d = 1e9f;
        for (size_t k = 0; k + 1 < rim.size(); ++k)
        {
            const Vector2 a = rim[k], ab = Vector2Subtract(rim[k + 1], a);
            const float t = ClampF(((x - a.x) * ab.x + (y - a.y) * ab.y) / std::max(ab.x * ab.x + ab.y * ab.y, 1e-9f), 0, 1);
            const float ex = a.x + ab.x * t - x, ey = a.y + ab.y * t - y;
            d = std::min(d, sqrtf(ex * ex + ey * ey));
        }
        const float body = LerpF(h.aft ? 0.092f : 0.078f, 0.040f, ClampF(x / 0.95f, 0, 1)), e = ClampF(d / 0.075f, 0, 1);
        return body * sqrtf(std::max(1.0f - (1.0f - e) * (1.0f - e), 0.0f));
    };
    auto at = [&](Vector2 q, float side)
    {
        const float w = half(q.x, q.y) * side;
        return Vector3{base.x + o.x * q.x + wind.x * w, q.y, base.z + o.z * q.x + wind.z * w};
    };
    auto normal = [&](Vector2 q, float side)
    {
        const float e = 0.006f, dx = (half(q.x + e, q.y) - half(q.x - e, q.y)) / (2 * e), dy = (half(q.x, q.y + e) - half(q.x, q.y - e)) / (2 * e);
        return Vector3Normalize({wind.x * side - o.x * ClampF(dx, -4, 4), -ClampF(dy, -4, 4), wind.z * side - o.z * ClampF(dx, -4, 4)});
    };
    Builder tiles, steel;
    const int rows = Seg(40), cols = Seg(16);
    auto node = [&](int i, int j)
    {
        const float y = LerpF(y0 + 0.0005f, y1 - 0.0005f, 0.5f - 0.5f * cosf(MY_PI * i / rows)), a = inner(y), b = std::max(outer(y), a);
        return Vector2{LerpF(a, b, 1.0f - powf(1.0f - (float)j / cols, 2.0f)), y};
    };
    for (int i = 0; i < rows; ++i)
        for (int j = 0; j < cols; ++j)
            for (int s = -1; s <= 1; s += 2)
            {
                const Vector2 q[4] = {node(i, j), node(i + 1, j), node(i + 1, j + 1), node(i, j + 1)};
                Vector3 v[4], n[4];
                for (int k = 0; k < 4; ++k) { v[k] = at(q[k], (float)s); n[k] = normal(q[k], (float)s); }
                // The tiles wrap around the edge onto the bare side.
                (s > 0 || j >= cols - 3 ? tiles : steel).Quad(v, n);
            }
    // Frames on the bare side.
    for (int k = 1; k <= 5; ++k)
    {
        const float y = h.aft ? 0.28f + k * 0.33f : 7.98f + k * 0.17f + raise;
        const Vector3 a = at({0.04f, y}, -1.05f), b = at({outer(y) - 0.13f, y}, -1.12f);
        steel.Bar(a, b, 0.022f, 0.022f);
    }
    tiles.Finish(out, TILE_PAINT, i);
    steel.Finish(out, STEEL_PAINT, i);
}

// The engines are the same on every Starship.
void ShipEngines(std::vector<VehiclePart> &out)
{
    Builder bell, pipes, big;
    for (int i = 0; i < 3; ++i)
    {
        const float a = 2.0f * MY_PI * i / 3.0f + MY_PI / 2.0f, v = a + MY_PI / 3.0f;
        Raptor(bell, pipes, 0.215f * cosf(a), 0.215f * sinf(a), 0.80f, 0.16f, 0.150f, 36);
        Raptor(big, pipes, 0.665f * cosf(v), 0.665f * sinf(v), 0.80f, 0.04f, 0.285f, 48);
    }
    if (!g_coarse)
        for (int i = 0; i < 3; ++i)
        {
            // The large bells are stiffened by hoops and braced to the skirt; the ones in the middle are moved by two rods each.
            const float a = 2.0f * MY_PI * i / 3.0f + MY_PI / 2.0f, v = a + MY_PI / 3.0f, exit = 0.04f, len = 0.62f * 0.76f;
            const Vector3 at = {0.665f * cosf(v), 0, 0.665f * sinf(v)};
            auto wide = [=](float y) { return LerpF(0.285f, 0.285f * 0.34f, powf(ClampF((y - exit) / len, 0, 1), 1.75f)); };
            for (float y : {0.115f, 0.195f, 0.275f})
            {
                const float r = wide(y) + 0.013f;
                big.Tube(y - 0.009f, y + 0.009f, r, 40, at);
                for (int s = -1; s <= 1; s += 2) big.Disc(y + s * 0.009f, wide(y) - 0.004f, r, 40, (float)s, at);
            }
            for (int s = -1; s <= 1; s += 2)
            {
                pipes.Bar({at.x + 0.17f * cosf(v + s * 1.1f), 0.40f, at.z + 0.17f * sinf(v + s * 1.1f)}, {(R - 0.05f) * cosf(v + s * 0.34f), 0.70f, (R - 0.05f) * sinf(v + s * 0.34f)}, 0.022f, 0.022f);
                const Vector3 mid = {0.215f * cosf(a), 0, 0.215f * sinf(a)};
                pipes.Bar({mid.x + 0.075f * cosf(a + s * 0.9f), 0.50f, mid.z + 0.075f * sinf(a + s * 0.9f)}, {mid.x + 0.19f * cosf(a + s * 0.75f), 0.80f, mid.z + 0.19f * sinf(a + s * 0.75f)}, 0.026f, 0.026f);
            }
        }
    bell.Finish(out, BELL, 5, 1);
    big.Finish(out, BELL, -1, 3);
    pipes.Finish(out, PLUMBING);
}
void DockingPort(Builder &b, float a, float y)
{
    b.Boss(a, y, R - 0.03f, {{0.175f, 0.0f}, {0.170f, 0.055f}, {0.150f, 0.075f}, {0.118f, 0.075f}, {0.105f, 0.045f}, {0.052f, 0.010f}, {0.034f, 0.055f}, {0.002f, 0.062f}}, Seg(32));
    for (int j = 0; j < 6 && !g_coarse; ++j)
    {
        const float e = MY_PI * j / 3.0f, w = 0.158f / R;
        b.Boss(a + w * cosf(e), y + 0.158f * sinf(e), R + 0.03f, {{0.014f, 0.0f}, {0.014f, 0.022f}, {0.001f, 0.026f}}, 8);
    }
}

void BuildShip(std::vector<VehiclePart> &out, bool tanker = false)
{
    Builder b;
    g_stretch = tanker ? TANKER_STRETCH : 0.0f;
    const float NOSE = NOSE_Y + g_stretch, TOP = SHIP_HEIGHT + g_stretch, X = g_stretch;

    // Bare steel on the leeward side, tiles standing slightly proud on the other.
    // The tiled shell reaches a little further; the shader leaves out every tile whose middle
    // lies past the edge, so the border steps from tile to tile.
    auto leeA = [](float y) { return TileAngle(y) - 0.09f; };
    auto leeB = [](float y) { return 2.0f * MY_PI - TileAngle(y) + 0.09f; };
    b.Lathe(0.0f, NOSE, tanker ? 20 : 6, Seg(120), ShipRadius, leeA, leeB);
    b.Lathe(NOSE, TOP, Seg(64), Seg(120), ShipRadius, leeA, leeB);
    b.Finish(out, STEEL_PAINT);

    auto tileR = [](float y) { return ShipRadius(y) + 0.014f; };
    auto winA = [](float y) { return -TileAngle(y) - 0.07f; };
    auto winB = [](float y) { return TileAngle(y) + 0.07f; };
    b.Lathe(0.06f, NOSE, tanker ? 20 : 6, Seg(120), tileR, winA, winB);
    b.Lathe(NOSE, TOP, Seg(64), Seg(120), tileR, winA, winB);
    b.Finish(out, SHIELD_PAINT);
    // Fairings over the flap hinges.
    for (int i = 0; i < 4; ++i)
    {
        const Vector3 h = HingePoint(i);
        if (HINGES[i].aft)
            b.Sweep(Seg(40), Seg(26), [h](float t) { return Vector3{h.x * 0.985f, LerpF(0.14f, 4.15f, t), h.z * 0.985f}; },
                    [](float t) { return 0.004f + 0.150f * sqrtf(ClampF(t / 0.045f, 0, 1)) * (1.0f - Smooth01((t - 0.74f) / 0.26f)); });
        else            // follows the curve of the nose
        {
            const float c = cosf(HINGES[i].angle), s = sinf(HINGES[i].angle);
            b.Sweep(Seg(40), Seg(26), [c, s, X](float t) { const float y = LerpF(7.62f, 10.45f, t) + X, r = ShipRadius(y) - 0.02f; return Vector3{r * c, y, r * s}; },
                    [](float t) { return 0.004f + 0.132f * Smooth01(t / 0.14f) * (1.0f - Smooth01((t - 0.55f) / 0.45f)); });
        }
    }
    b.Finish(out, TILE_PAINT);
    for (int i = 0; i < 4; ++i) Flap(out, i);

    // Trim: aft ring, stringers, cable raceways, payload door frame, catch lugs.
    b.Band(0.0f, 0.10f, R, 0.012f, Seg(120));
    const int ribs = Seg(52);
    for (int k = 0; k <= ribs; ++k)
    {
        const float a = LerpF(TileAngle(0) + 0.14f, 2.0f * MY_PI - TileAngle(0) - 0.14f, (float)k / ribs);
        b.Rib(a, 0.16f, 1.30f, 0.011f, 0.016f);
        b.Rib(a, 7.18f + X, 7.88f + X, 0.009f, 0.012f);
    }
    // Four docking ports on the lee side, vents, the plate the tower arm mates with, antennas.
    for (int k = 0; k < 4; ++k)
    {
        const float a = MY_PI + (k & 1 ? 0.66f : -0.66f), y = k & 2 ? 5.75f : 2.05f;
        DockingPort(b, a, y);
    }
    for (int s = -1; s <= 1; s += 2)
    {
        b.Boss(MY_PI + s * 1.05f, 7.45f + X, R - 0.01f, {{0.050f, 0.0f}, {0.040f, 0.040f}, {0.026f, 0.040f}, {0.020f, 0.005f}, {0.001f, 0.004f}}, 14);
        b.Boss(MY_PI + s * 1.18f, 1.62f, R - 0.01f, {{0.050f, 0.0f}, {0.040f, 0.040f}, {0.026f, 0.040f}, {0.020f, 0.005f}, {0.001f, 0.004f}}, 14);
        b.Boss(MY_PI + s * 0.18f, 0.62f, R - 0.01f, {{0.066f, 0.0f}, {0.066f, 0.028f}, {0.046f, 0.030f}, {0.040f, 0.006f}, {0.001f, 0.006f}}, 16);
    }
    b.Rib(MY_PI, 0.34f, 0.92f, 0.60f, 0.012f);
    b.Rib(MY_PI - 0.32f, 1.3f, 7.7f, 0.075f, 0.035f);
    b.Rib(MY_PI + 0.32f, 1.3f, 6.1f, 0.055f, 0.030f);
    for (int s = -1; s <= 1; s += 2)
    {
        b.Box({0, 7.72f + X, s * (R + 0.03f)}, {0.12f, 0, 0}, {0, 0.05f, 0}, {0, 0, 0.05f});   // under the forward flaps
        for (int k = 0; k < 9 && !tanker; ++k)      // door frame, bent around the hull
        {
            const float a0 = MY_PI + (k - 4.5f) * 0.075f, a1 = a0 + 0.078f, y = 6.95f + s * 0.11f, r = R + 0.008f;
            b.Bar({r * cosf(a0), y, r * sinf(a0)}, {r * cosf(a1), y, r * sinf(a1)}, 0.02f, 0.02f);
        }
    }
    if (tanker)
    {
        TankerPipes(b);
        for (float y : {1.42f, 4.30f, 8.90f}) b.Lathe(y, y + 0.055f, 1, Seg(80), [](float) { return R + 0.016f; }, leeA, leeB);
    }
    b.Finish(out, TRIM);
    // The small things: straps, plates with their bolts, couplings, hinges on the bare side, nozzles.
    Builder small, black;
    if (!g_coarse)
    {
        Straps(small, MY_PI - 0.32f, 1.50f, 7.6f, 0.075f, 0.035f);
        Straps(small, MY_PI + 0.32f, 1.80f, 6.0f, 0.055f, 0.030f);
        for (float y : {1.36f, 4.52f, 7.04f + X}) small.Lathe(y, y + 0.040f, 1, 80, [](float) { return R + 0.007f; }, leeA, leeB);          // where the domes are welded in
        // The plate the arm of the tower docks with: two large couplings are there, six small ones and the bolts.
        for (int j = 0; j < 6; ++j) small.Boss(MY_PI + 0.085f * (j - 2.5f), 0.82f, R + 0.004f, {{0.026f, 0.0f}, {0.026f, 0.020f}, {0.016f, 0.022f}, {0.013f, 0.004f}, {0.001f, 0.004f}}, 12);
        for (int j = 0; j < 9; ++j) for (float y : {0.37f, 0.90f}) small.Boss(MY_PI + 0.064f * (j - 4), y, R + 0.008f, {{0.010f, 0.0f}, {0.010f, 0.010f}, {0.001f, 0.012f}}, 6);
        for (int i = 0; i < 4; ++i)         // knuckles of the hinges, only where there are no tiles
        {
            const Vector3 h = HingePoint(i);
            if (HINGES[i].aft)
                for (int j = 0; j < 5; ++j)
                {
                    const float y = 0.62f + 0.58f * j;
                    small.Lathe(y, y + 0.16f, 1, 14, [](float) { return 0.163f; }, [](float) { return 0.62f * MY_PI; }, [](float) { return 1.38f * MY_PI; }, {h.x * 0.985f, 0, h.z * 0.985f});
                    for (int e = 0; e < 2; ++e) small.Lathe(y + 0.16f * e - 0.006f, y + 0.16f * e + 0.006f, 1, 14, [](float) { return 0.170f; }, [](float) { return 0.62f * MY_PI; }, [](float) { return 1.38f * MY_PI; }, {h.x * 0.985f, 0, h.z * 0.985f});
                }
        }
        for (int s = -1; s <= 1; s += 2)
        {
            small.Rib(MY_PI + s * 0.385f, 6.78f, 7.62f, 0.022f, 0.026f);            // the rails of the payload door
            // The lugs it is caught by: a plate behind them, webs below, a round head.
            for (int j = -1; j <= 1; j += 2) small.Box({j * 0.095f, 7.61f + X, s * (R + 0.035f)}, {0.012f, 0, 0}, {0, 0.085f, 0}, {0, 0, 0.045f});
            small.Bar({-0.135f, 7.72f + X, s * (R + 0.085f)}, {0.135f, 7.72f + X, s * (R + 0.085f)}, 0.062f, 0.062f);
            Thrusters(small, black, MY_PI + s * 0.62f, 7.62f + X);
            Bolts(small, MY_PI + s * 0.18f, 0.62f, 0.075f / R, 0.075f, 8, R);
            small.Boss(MY_PI + s * 0.52f, 1.16f, R + 0.004f, {{0.060f, 0.0f}, {0.054f, 0.030f}, {0.030f, 0.034f}, {0.026f, 0.010f}, {0.001f, 0.010f}}, 16);       // lifting points
        }
        small.Finish(out, TRIM);
        black.Finish(out, DARK);
    }
    if (tanker)
    {
        // Marks to aim at when docking, and a band around the back.
        TankerMarks(b);
        b.Finish(out, TARGET);
        b.Tube(0.0f, 0.82f, R - 0.03f, Seg(72));
        b.Disc(0.82f, 0.0f, R, Seg(72), -1);
        b.Finish(out, DARK);
        ShipEngines(out);
        g_stretch = 0.0f;
        return;
    }
    // Flat antennas and a pair of camera pods.
    for (int s = -1; s <= 1; s += 2)
        for (int k = 0; k < 2; ++k)
        {
            const float a = MY_PI + s * (0.26f + 0.26f * k), y = 8.35f, r = ShipRadius(y) + 0.004f;
            const Vector3 o = {cosf(a), 0.0f, sinf(a)}, t = {-sinf(a), 0, cosf(a)};
            b.Box({r * o.x, y, r * o.z}, Vector3Scale(o, 0.012f), {0.0f, 0.17f, 0.0f}, Vector3Scale(t, 0.10f));
        }
    for (int s = -1; s <= 1; s += 2) b.Boss(MY_PI + s * 0.95f, 6.35f, R - 0.01f, {{0.034f, 0.0f}, {0.030f, 0.045f}, {0.001f, 0.056f}}, 10);
    b.Finish(out, DARK);

    // Door over the payload slot: slides up along the hull.
    b.Lathe(6.80f, 7.10f, 1, 12, [](float) { return R + 0.016f; }, [](float) { return MY_PI - 0.36f; }, [](float) { return MY_PI + 0.36f; });
    b.Finish(out, STEEL_PAINT, 4);

    // Payload slot, engine bay.
    b.Lathe(6.85f, 7.05f, 1, 10, [](float) { return R + 0.004f; }, [](float) { return MY_PI - 0.33f; }, [](float) { return MY_PI + 0.33f; });
    b.Tube(0.0f, 0.82f, R - 0.03f, Seg(72));
    b.Disc(0.82f, 0.0f, R, Seg(72), -1);
    b.Finish(out, DARK);

    ShipEngines(out);
}

// Pipes as thick as an arm run along the back from port to port and up to the longer tanks.
void TankerPipes(Builder &b)
{
    for (int s = -1; s <= 1; s += 2)
    {
        const float a = MY_PI + s * 0.66f, c = MY_PI + s * 1.12f;
        b.Sweep(Seg(30), Seg(16), [a](float t) { const float r = R + 0.045f; return Vector3{r * cosf(a), LerpF(2.20f, 5.60f, t), r * sinf(a)}; }, [](float) { return 0.075f; });
        b.Sweep(Seg(40), Seg(16), [c](float t) { const float r = R + 0.035f * std::min(1.0f, 12.0f * std::min(t, 1.0f - t)); return Vector3{r * cosf(c), LerpF(0.9f, 8.75f, t), r * sinf(c)}; }, [](float t) { return 0.004f + 0.082f * std::min(1.0f, 24.0f * std::min(t, 1.0f - t)); });
        for (float y : {2.65f, 3.35f, 4.05f, 4.75f, 5.30f}) b.Boss(a, y, R - 0.01f, {{0.115f, 0.0f}, {0.115f, 0.05f}, {0.001f, 0.05f}}, 6);     // clamps
    }
}
void TankerMarks(Builder &b)
{
    auto leeA = [](float y) { return TileAngle(y) - 0.09f; };
    auto leeB = [](float y) { return 2.0f * MY_PI - TileAngle(y) + 0.09f; };
    for (int k = 0; k < 4; ++k) b.Boss(MY_PI + (k & 1 ? 0.66f : -0.66f), k & 2 ? 5.75f : 2.05f, R + 0.002f, {{0.285f, 0.0f}, {0.285f, 0.014f}, {0.205f, 0.014f}, {0.205f, 0.0f}}, Seg(36));
    for (float y : {6.62f, 7.02f}) b.Lathe(y, y + 0.22f, 1, Seg(80), [](float) { return R + 0.010f; }, leeA, leeB);
}

// The lander for the Moon: painted white, no flaps and no tiles because it never comes back into
// the air. Solar cells around the hull, landing engines high up so that they do not dig into the
// ground, and room for the legs (moon_base.cpp draws those, the hatch and the lift).
void BuildLander(std::vector<VehiclePart> &out)
{
    Builder b;
    auto round = [&](float y0, float y1, int rows, float out_, int seg) { b.Round(y0, y1, rows, seg, [out_](float y) { return ShipRadius(y) + out_; }); };
    auto patch = [&](float a, float half, float y0, float y1, int rows, int seg, float out_)
    { b.Lathe(y0, y1, rows, seg, [out_](float y) { return ShipRadius(y) + out_; }, [a, half](float) { return a - half; }, [a, half](float) { return a + half; }); };

    // Bare steel around the engines, everything above it is painted.
    round(0.0f, 1.60f, 2, 0.0f, Seg(120));
    b.Finish(out, STEEL_PAINT);
    round(1.60f, NOSE_Y, 8, 0.004f, Seg(120));
    round(NOSE_Y, 11.02f, Seg(48), 0.004f, Seg(120));
    for (int i = 0; i < 4; ++i)             // housings of the legs
    {
        const float a = (45.0f + 90.0f * i) * DEG2RAD, c = cosf(a), s = sinf(a);
        b.Sweep(Seg(40), Seg(26), [c, s](float t) { const float y = LerpF(0.62f, 3.35f, t), r = R - 0.03f; return Vector3{r * c, y, r * s}; },
                [](float t) { return 0.004f + 0.205f * sqrtf(ClampF(t / 0.05f, 0, 1)) * (1.0f - Smooth01((t - 0.62f) / 0.38f)); });
    }
    b.Finish(out, WHITE_COAT);

    // The cap over the docking port in the nose, seams, frames of the windows, solar rack.
    round(11.02f, SHIP_HEIGHT, Seg(24), 0.012f, Seg(80));
    for (float y : {3.62f, 7.04f, 8.42f, 10.05f}) round(y, y + 0.022f, 1, 0.010f, Seg(120));
    round(4.42f, 6.24f, 1, 0.010f, Seg(120));
    for (int i = 0; i < 8; ++i) patch((22.5f + 45.0f * i) * DEG2RAD, 0.235f, 8.76f, 9.60f, 8, 8, 0.012f);
    b.Finish(out, GREY_COAT);
    for (int i = 0; i < 8; ++i) patch((22.5f + 45.0f * i) * DEG2RAD, 0.195f, 8.82f, 9.54f, 8, 8, 0.018f);
    b.Finish(out, WINDOW);
    for (int i = 0; i < 24; ++i)
        for (int j = 0; j < 3; ++j) patch((7.5f + 15.0f * i) * DEG2RAD, 0.122f, 4.47f + 0.59f * j, 5.02f + 0.59f * j, 1, 3, 0.022f);
    b.Finish(out, SOLAR_CELLS);

    // Twelve landing engines in four groups, blowing down and away from the hull.
    Builder dark;
    for (int i = 0; i < LANDER_THRUSTERS; ++i)
    {
        const float a = LanderThruster(i), c = cosf(a), s = sinf(a);
        b.Boss(a, LANDER_THRUSTER_Y, R - 0.01f, {{0.128f, 0.0f}, {0.120f, 0.040f}, {0.100f, 0.040f}, {0.096f, 0.014f}}, Seg(28));
        b.Sweep(4, Seg(18), [c, s](float t) { const float r = LerpF(R - 0.03f, R + 0.115f, t); return Vector3{r * c, LANDER_THRUSTER_Y + LerpF(0.05f, -0.135f, t), r * s}; }, [](float t) { return LerpF(0.030f, 0.078f, sqrtf(t)); });
        dark.Boss(a, LANDER_THRUSTER_Y, R - 0.01f, {{0.100f, 0.016f}, {0.001f, 0.016f}}, Seg(28));
    }
    // Ports on both sides: the tanker comes from above, the ship that brings the crew home from below.
    for (int k = 0; k < 8; ++k) DockingPort(b, (k & 4 ? 0.0f : MY_PI) + (k & 1 ? 0.62f : -0.62f), k & 2 ? 4.05f : 2.05f);
    b.Band(0.0f, 0.10f, R, 0.012f, Seg(120));
    b.Band(1.56f, 1.62f, R, 0.012f, Seg(120));
    const int ribs = Seg(76);
    for (int k = 0; k < ribs; ++k) b.Rib(2.0f * MY_PI * k / ribs, 0.16f, 1.50f, 0.011f, 0.016f);
    for (int s = -1; s <= 1; s += 2)
    {
        b.Box({0, 7.72f, s * (R + 0.03f)}, {0.12f, 0, 0}, {0, 0.05f, 0}, {0, 0, 0.05f});       // the arms lift it by these
        b.Rib(MY_PI + s * 0.22f, 1.7f, 4.35f, 0.07f, 0.035f);
        b.Rib(s * 0.22f, 1.7f, 4.35f, 0.07f, 0.035f);
        for (float y : {3.95f, 8.18f}) b.Boss(MY_PI * 0.5f * s + 0.42f, y, ShipRadius(y) - 0.01f, {{0.050f, 0.0f}, {0.040f, 0.040f}, {0.026f, 0.040f}, {0.020f, 0.005f}, {0.001f, 0.004f}}, 14);
    }
    b.Finish(out, TRIM);
    b = dark;
    b.Tube(0.0f, 0.82f, R - 0.03f, Seg(72));
    b.Disc(0.82f, 0.0f, R, Seg(72), -1);
    b.Finish(out, DARK);
    ShipEngines(out);
}

// ------------------------------------------------------------- Super Heavy
void GridFin(std::vector<VehiclePart> &out, int i)
{
    const float a = MY_PI * 0.5f * i;
    const Vector3 o = {cosf(a), 0, sinf(a)}, t = {-sinf(a), 0, cosf(a)};
    auto P = [&](float r, float w) { return Vector3{o.x * r + t.x * w, FIN_Y, o.z * r + t.z * w}; };
    const float r0 = R + 0.16f, r1 = R + 1.12f, W = 0.50f, H = 0.15f;
    Builder b;
    b.Bar(P(r0, -W), P(r1, -W), 0.035f, H + 0.02f);
    b.Bar(P(r0, W), P(r1, W), 0.035f, H + 0.02f);
    b.Bar(P(r0, -W), P(r0, W), 0.045f, H + 0.03f);
    b.Bar(P(r1, -W), P(r1, W), 0.035f, H + 0.02f);
    for (float c = r0 - W + 0.13f; c < r1 + W; c += 0.145f)      // diagonal lattice, both ways
    {
        const float lo = std::max(r0, c - W), hi = std::min(r1, c + W);
        if (hi - lo < 0.03f) continue;
        b.Bar(P(lo, lo - c), P(hi, hi - c), 0.016f, H);
        b.Bar(P(lo, c - lo), P(hi, c - hi), 0.016f, H);
    }
    b.Bar(P(R - 0.02f, 0), P(r0 + 0.05f, 0), 0.24f, 0.17f);      // hinge shaft
    for (int s = -1; s <= 1 && !g_coarse; s += 2)
    {
        b.Bar(P(R + 0.06f, s * 0.09f), P(r0 + 0.01f, s * 0.40f), 0.045f, H);              // webs that spread the load
        b.Bar(P(r0 + 0.02f, s * (W + 0.026f)), P(r1 - 0.05f, s * (W + 0.026f)), 0.020f, 0.05f);        // a rail on the outside of the frame
        for (int j = 0; j < 4; ++j) b.Box(P(r1 + 0.020f, s * (0.10f + 0.10f * j)), Vector3Scale(o, 0.012f), {0, 0.030f, 0}, Vector3Scale(t, 0.020f));
    }
    b.Finish(out, FIN_PAINT, i);
}

// Everything small on Super Heavy.
void BoosterFittings(std::vector<VehiclePart> &out)
{
    if (g_coarse) return;
    Builder b, dark;
    Straps(b, -MY_PI * 0.5f - 0.16f, 0.9f, 14.6f, 0.10f, 0.05f);
    Straps(b, -MY_PI * 0.5f + 0.10f, 1.2f, 14.6f, 0.06f, 0.04f);
    for (int i = 0; i < 3; ++i)             // where the fins go through the hull: plate, housing of the motor, gussets
    {
        const float a = MY_PI * 0.5f * i;
        const Vector3 o = {cosf(a), 0, sinf(a)}, t = {-sinf(a), 0, cosf(a)};
        auto P = [&](float r, float w, float y) { return Vector3{o.x * r + t.x * w, y, o.z * r + t.z * w}; };
        Plate(b, a, 0.32f, FIN_Y - 0.27f, FIN_Y + 0.33f, 0.016f);
        Bolts(b, a, FIN_Y + 0.03f, 0.28f, 0.25f, 16, R + 0.014f);
        b.Boss(a, FIN_Y, R + 0.010f, {{0.215f, 0.0f}, {0.200f, 0.060f}, {0.165f, 0.095f}, {0.120f, 0.100f}}, 28);
        for (int s = -1; s <= 1; s += 2)
        {
            b.Bar(P(R + 0.02f, s * 0.36f, FIN_Y + 0.20f), P(R + 0.09f, s * 0.36f, FIN_Y + 0.20f), 0.10f, 0.13f);           // the motors on both sides
            b.Bar(P(R + 0.055f, s * 0.36f, FIN_Y + 0.20f), P(R + 0.055f, s * 0.16f, FIN_Y + 0.05f), 0.035f, 0.035f);
        }
    }
    for (int s = -1; s <= 1; s += 2)        // the pins it is caught by: a plate, two webs, and a round head
    {
        const float a = s > 0 ? 0.0f : MY_PI;
        for (int j = -1; j <= 1; j += 2)
            b.Box({s * (R + 0.055f), 15.13f, j * 0.13f}, {0.055f, 0, 0}, {0, 0.085f, 0}, {0, 0, 0.014f});
        b.Bar({s * (R + 0.16f), 15.235f, -0.175f}, {s * (R + 0.16f), 15.235f, 0.175f}, 0.075f, 0.075f);
        Bolts(b, a, 15.10f, 0.20f, 0.07f, 8, R + 0.010f);
    }
    // The ring of ports the pad spins the outer engines up through, between the stringers.
    for (int k = 0; k < 20; ++k)
    {
        const float a = 2.0f * MY_PI * (k + 0.5f) / 20.0f, q = fabsf(fmodf(a + 0.5f * MY_PI, 0.5f * MY_PI) - 0.25f * MY_PI);
        if (q < 0.20f) continue;            // the chines are there
        b.Boss(a, 0.66f, R, {{0.052f, 0.0f}, {0.046f, 0.036f}, {0.032f, 0.036f}, {0.028f, 0.012f}}, 14);
        dark.Boss(a, 0.66f, R, {{0.028f, 0.012f}, {0.001f, 0.010f}}, 14);
    }
    for (int k = 0; k < 4; ++k)             // straps and panels on the chines
    {
        const float a = MY_PI * 0.25f + MY_PI * 0.5f * k;
        const Vector3 o = {cosf(a), 0, sinf(a)}, t = {-sinf(a), 0, cosf(a)};
        const float d = 0.17f, w0 = 0.17f, w1 = 0.09f, e = 0.009f;
        auto P = [&](float r, float w, float y) { return Vector3{o.x * r + t.x * w, y, o.z * r + t.z * w}; };
        auto strap = [&](float y, float h)
        {
            for (int s = -1; s <= 1; s += 2)
                b.Flat(P(R - 0.02f, s * (w0 + e), y), P(R + d + e, s * (w1 + e), y), P(R + d + e, s * (w1 + e), y + h), P(R - 0.02f, s * (w0 + e), y + h), Vector3Normalize(Vector3Add(Vector3Scale(t, (float)s), Vector3Scale(o, 0.45f))));
            b.Flat(P(R + d + e, -w1 - e, y), P(R + d + e, w1 + e, y), P(R + d + e, w1 + e, y + h), P(R + d + e, -w1 - e, y + h), o);
        };
        for (float y = 0.62f; y < 4.95f; y += 0.72f) strap(y, 0.045f);
        for (float y = 0.88f; y < 4.6f; y += 1.44f)         // a door in it, with a dark handle
        {
            const Vector3 c = P(R + d + 0.003f, 0.0f, y + 0.18f);
            b.Box(c, Vector3Scale(o, 0.004f), {0, 0.15f, 0}, Vector3Scale(t, 0.062f));
            dark.Box({c.x + o.x * 0.006f + t.x * 0.035f, c.y, c.z + o.z * 0.006f + t.z * 0.035f}, Vector3Scale(o, 0.004f), {0, 0.030f, 0}, Vector3Scale(t, 0.008f));
        }
        // Lifting points and the nozzles it turns round with, high up between the fins.
        b.Boss(a, 15.60f, R - 0.01f, {{0.075f, 0.0f}, {0.068f, 0.045f}, {0.040f, 0.050f}, {0.034f, 0.012f}, {0.001f, 0.010f}}, 18);
        Bolts(b, a, 15.60f, 0.062f / R, 0.062f, 6, R + 0.026f);
        Thrusters(b, dark, a + 0.30f, 15.30f);
    }
    for (int k = 0; k < 60; ++k)            // bolts of the hot-stage ring
        b.Boss(2.0f * MY_PI * k / 60.0f, BOOSTER_TOP + 0.08f, R + 0.004f, {{0.014f, 0.0f}, {0.014f, 0.012f}, {0.001f, 0.014f}}, 6);
    for (int s = -1; s <= 1; s += 2)        // plates round the vents, and the cameras that look down
    {
        Bolts(b, MY_PI * 0.5f + s * 0.62f, 1.05f, 0.165f / R, 0.165f, 14, R);
        b.Boss(s * 0.55f, 14.98f, R - 0.01f, {{0.050f, 0.0f}, {0.044f, 0.070f}, {0.001f, 0.082f}}, 12);
        dark.Box({(R + 0.03f) * cosf(s * 0.55f), 14.925f, (R + 0.03f) * sinf(s * 0.55f)}, {0.018f, 0, 0}, {0, 0.012f, 0}, {0, 0, 0.018f});
    }
    b.Finish(out, TRIM);
    dark.Finish(out, DARK);
}

void BuildBooster(std::vector<VehiclePart> &out){
    Builder b;
    b.Round(0.40f, BOOSTER_TOP, 8, Seg(144), [](float) { return R; });
    b.Finish(out, BOOSTER_STEEL);

    // Stringers over the thrust section and below the fins, seams, raceways, chines.
    const int low = Seg(96), high = Seg(84);
    for (int k = 0; k < low; ++k) b.Rib(2.0f * MY_PI * k / low, 0.50f, 2.55f, 0.012f, 0.020f);
    for (int k = 0; k < high; ++k) b.Rib(2.0f * MY_PI * k / high, 13.35f, 14.70f, 0.011f, 0.017f);
    // Plate where the pad arms mate, vents and lifting points.
    for (int s = -1; s <= 1; s += 2)
    {
        b.Boss(MY_PI * 0.5f + s * 0.62f, 1.05f, R + 0.01f, {{0.150f, 0.0f}, {0.150f, 0.030f}, {0.110f, 0.034f}, {0.100f, 0.008f}, {0.001f, 0.008f}}, Seg(28));
        b.Boss(MY_PI * 0.5f + s * 0.30f, 14.95f, R - 0.01f, {{0.070f, 0.0f}, {0.058f, 0.050f}, {0.038f, 0.050f}, {0.030f, 0.006f}, {0.001f, 0.006f}}, 16);
        b.Boss(MY_PI * 0.5f + s * 0.22f, 7.42f, R - 0.01f, {{0.060f, 0.0f}, {0.048f, 0.044f}, {0.032f, 0.044f}, {0.026f, 0.006f}, {0.001f, 0.006f}}, 16);
    }
    b.Band(0.38f, 0.50f, R, 0.020f, Seg(120));
    b.Band(2.55f, 2.62f, R, 0.014f, Seg(120));
    b.Band(7.10f, 7.16f, R, 0.012f, Seg(120));        // common dome
    b.Band(14.75f, 14.82f, R, 0.012f, Seg(120));
    b.Rib(-MY_PI * 0.5f - 0.16f, 0.6f, 14.7f, 0.10f, 0.05f);
    b.Rib(-MY_PI * 0.5f + 0.10f, 0.6f, 14.7f, 0.06f, 0.04f);
    for (int k = 0; k < 4; ++k)
    {
        const float a = MY_PI * 0.25f + MY_PI * 0.5f * k;
        const Vector3 o = {cosf(a), 0, sinf(a)}, t = {-sinf(a), 0, cosf(a)};
        const float d = 0.17f, w0 = 0.17f, w1 = 0.09f;
        auto P = [&](float r, float w, float y) { return Vector3{o.x * r + t.x * w, y, o.z * r + t.z * w}; };
        for (int seg = 0; seg < 2; ++seg)       // straight body, then a taper into the hull
        {
            const float y0 = seg ? 5.0f : 0.55f, y1 = seg ? 6.2f : 5.0f, e = seg ? 0.0f : d;
            for (int s = -1; s <= 1; s += 2)
                b.Flat(P(R - 0.02f, s * w0, y0), P(R + d, s * w1, y0), P(R + e, s * w1, y1), P(R - 0.02f, s * w0, y1),
                       Vector3Normalize(Vector3Add(Vector3Scale(t, (float)s), Vector3Scale(o, 0.45f))));
            b.Flat(P(R + d, -w1, y0), P(R + d, w1, y0), P(R + e, w1, y1), P(R + e, -w1, y1), Vector3Normalize({o.x, seg ? 0.14f : 0.0f, o.z}));
        }
        b.Flat(P(R, -w0, 0.55f), P(R + d, -w1, 0.55f), P(R + d, w1, 0.55f), P(R, w0, 0.55f), {0, -1, 0});
    }
    for (int s = -1; s <= 1; s += 2)            // catch lugs under two of the fins
        b.Box({s * (R + 0.07f), 15.235f, 0}, {0.09f, 0, 0}, {0, 0.03f, 0}, {0, 0, 0.16f});

    // Hot-stage ring: open truss between two rings.
    const float h0 = BOOSTER_TOP, h1 = BOOSTER_HEIGHT;
    b.Band(h0, h0 + 0.16f, R - 0.02f, 0.025f, 72);
    b.Band(h1 - 0.14f, h1, R - 0.02f, 0.020f, 72);
    const int N = 30;
    for (int k = 0; k < N; ++k)
    {
        const float a = 2.0f * MY_PI * k / N, c = 2.0f * MY_PI * (k + 0.5f) / N, d = 2.0f * MY_PI * (k + 1) / N, r = R - 0.03f;
        b.Bar({r * cosf(a), h0 + 0.14f, r * sinf(a)}, {r * cosf(c), h1 - 0.12f, r * sinf(c)}, 0.04f, 0.04f);
        b.Bar({r * cosf(c), h1 - 0.12f, r * sinf(c)}, {r * cosf(d), h0 + 0.14f, r * sinf(d)}, 0.04f, 0.04f);
        b.Bar({r * cosf(a), h0 + 0.14f, r * sinf(a)}, {r * cosf(a), h1 - 0.12f, r * sinf(a)}, 0.03f, 0.03f);
    }
    b.Finish(out, TRIM);

    // Forward dome under the ring, engine bay shield.
    b.Round(h0 - 0.05f, h0 + 0.62f, 10, 40, [=](float y) { const float t = ClampF((y - h0 + 0.05f) / 0.67f, 0, 1); return (R - 0.10f) * sqrtf(std::max(1.0f - t * t, 0.0004f)); });
    b.Tube(0.30f, 0.46f, R - 0.02f, 60);
    b.Disc(0.42f, 0.0f, R, 60, -1);
    b.Finish(out, DARK);
    BoosterFittings(out);
    for (int i = 0; i < 3; ++i) GridFin(out, i);   // three fins in a T; none on the tower side (-z)

    Builder bell[3], pipes;
    for (int i = 0; i < BOOSTER_ENGINES; ++i)
    {
        float x, z, r;
        BoosterEngine(i, x, z, r);
        Raptor(bell[i < 3 ? 0 : i < 13 ? 1 : 2], pipes, x, z, 0.44f, i < 13 ? -0.02f : 0.02f, r, 28);
    }
    for (int k = 0; k < 3; ++k) bell[k].Finish(out, BELL, k < 2 ? 5 : -1, k + 1);
    pipes.Finish(out, PLUMBING);
}

// ------------------------------------------------------------- wreckage
// Moves the geometry to its own centre and stores it.
void Break(Builder &b, std::vector<Fragment> &out, const Paint &paint)
{
    Vector3 c = {0, 0, 0};
    const size_t n = b.pos.size() / 3;
    for (size_t i = 0; i < n; ++i) { c.x += b.pos[i * 3]; c.y += b.pos[i * 3 + 1]; c.z += b.pos[i * 3 + 2]; }
    c = Vector3Scale(c, 1.0f / n);
    float reach = 0.0f;
    for (size_t i = 0; i < n; ++i)
    {
        b.pos[i * 3] -= c.x; b.pos[i * 3 + 1] -= c.y; b.pos[i * 3 + 2] -= c.z;
        reach = std::max(reach, sqrtf(b.pos[i * 3] * b.pos[i * 3] + b.pos[i * 3 + 1] * b.pos[i * 3 + 1] + b.pos[i * 3 + 2] * b.pos[i * 3 + 2]));
    }
    std::vector<VehiclePart> one;
    b.Finish(one, paint);
    out.push_back({one[0], c, reach});
}

// Torn sheets of the hull: rows of curved panels whose edges do not run straight.
void Panels(std::vector<Fragment> &out, float y0, float y1, int rows, int around, const Curve &rad, const Paint &lee, const Paint &wind, unsigned seed)
{
    for (int i = 0; i < rows; ++i)
    {
        const float a = LerpF(y0, y1, (float)i / rows), c = LerpF(y0, y1, (float)(i + 1) / rows);
        for (int j = 0; j < around; ++j)
        {
            auto edge = [=](int k)
            {
                const int m = k % around;
                const float base = 2.0f * MY_PI * (k + 0.5f * (i % 2)) / around;
                return Curve([=](float y) { return base + 0.16f * sinf(y * 5.1f + m * 2.3f + seed) + 0.09f * sinf(y * 13.7f + m * 4.1f); });
            };
            const float mid = 2.0f * MY_PI * (j + 0.5f + 0.5f * (i % 2)) / around;
            Builder b;
            b.Lathe(a, c, 5, 7, rad, edge(j), edge(j + 1));
            // Stringers on the inside, bent out where it tore.
            for (int k = 1; k <= 2; ++k)
            {
                const float an = LerpF(edge(j)(a), edge(j + 1)(a), k / 3.0f), r = rad(0.5f * (a + c)) - 0.05f;
                b.Bar({r * cosf(an), a - 0.12f * k, r * sinf(an)}, {r * cosf(an), c + 0.18f, r * sinf(an)}, 0.03f, 0.06f);
            }
            Break(b, out, cosf(mid) > 0.05f ? wind : lee);
        }
    }
}

// A whole section of the hull with the metal torn into petals at one end or both.
void Section(std::vector<Fragment> &out, float y0, float y1, bool tornTop, bool tornBottom, const Curve &rad, const Paint &paint, unsigned seed)
{
    const int seg = 40, rows = 6;
    auto jag = [&](int j, unsigned s)
    {
        j %= seg;
        const float a = 6.2832f * j / seg;
        return 0.34f * sinf(a * 3.0f + s) + 0.22f * sinf(a * 7.0f + 2.0f * s) + 0.42f * (Hash01((unsigned)j * 7u + s * 101u) - 0.5f);
    };
    Builder b;
    for (int j = 0; j < seg; ++j)
        for (int i = 0; i < rows; ++i)
        {
            Vector3 p[4], n[4];
            const int at[4][2] = {{i, j}, {i + 1, j}, {i + 1, j + 1}, {i, j + 1}};
            for (int k = 0; k < 4; ++k)
            {
                const float a = 6.2832f * at[k][1] / seg, lo = y0 + (tornBottom ? jag(at[k][1], seed + 5u) : 0.0f), hi = y1 + (tornTop ? jag(at[k][1], seed) : 0.0f);
                const float u = (float)at[k][0] / rows, y = LerpF(lo, hi, u);
                // Petals bent outwards by the pressure.
                const float bend = 0.30f * (tornTop ? powf(u, 5.0f) : 0.0f) + 0.24f * (tornBottom ? powf(1.0f - u, 5.0f) : 0.0f);
                const float r = rad(ClampF(y, 0.0f, 1000.0f)) + bend * (0.4f + 0.6f * sinf(a * 5.0f + seed) * sinf(a * 5.0f + seed));
                p[k] = {r * cosf(a), y, r * sinf(a)};
                n[k] = {cosf(a), 0.0f, sinf(a)};
            }
            b.Quad(p, n);
        }
    for (int k = 0; k < 10; ++k)            // stringers
    {
        const float a = 6.2832f * (k + 0.3f) / 10.0f, r = rad(0.5f * (y0 + y1)) - 0.05f;
        b.Bar({r * cosf(a), y0 + 0.1f, r * sinf(a)}, {r * cosf(a), y1 + 0.15f * (k & 1), r * sinf(a)}, 0.03f, 0.06f);
    }
    Break(b, out, paint);
    out.back().round = rad(0.5f * (y0 + y1));
    out.back().half = 0.5f * (y1 - y0);
}

void BuildFragments(VehicleModels &m)
{
    Paint burnt = BOOSTER_STEEL; burnt.soot = 0.5f; burnt.col = {168, 170, 172, 255};
    const Curve hull = [](float) { return R; };
    Section(m.boosterBits, 0.30f, 3.0f, true, false, hull, burnt, 3u);              // engine section
    Panels(m.boosterBits, 2.9f, 7.6f, 2, 5, hull, burnt, burnt, 3u);
    Section(m.boosterBits, 7.4f, 9.8f, true, true, hull, burnt, 7u);
    Panels(m.boosterBits, 9.7f, 13.4f, 2, 5, hull, burnt, burnt, 5u);
    Section(m.boosterBits, 13.2f, BOOSTER_TOP, false, true, hull, burnt, 9u);       // top, with the fins gone
    Section(m.shipBits, 0.10f, 2.5f, true, false, hull, STEEL_PAINT, 13u);
    Panels(m.shipBits, 2.4f, NOSE_Y, 3, 5, hull, STEEL_PAINT, TILE_PAINT, 11u);
    Section(m.shipBits, NOSE_Y, SHIP_HEIGHT - 0.02f, false, true, ShipRadius, TILE_PAINT, 17u);     // the nose stays in one piece
    m.shipBits.back().round = 0.75f * R;
    // The lander has no flaps to lose.
    Section(m.landerBits, 0.10f, 2.5f, true, false, hull, STEEL_PAINT, 13u);
    Panels(m.landerBits, 2.4f, NOSE_Y, 3, 5, hull, WHITE_COAT, WHITE_COAT, 11u);
    Section(m.landerBits, NOSE_Y, SHIP_HEIGHT - 0.02f, false, true, ShipRadius, WHITE_COAT, 17u);
    m.landerBits.back().round = 0.75f * R;
    Builder b;

    for (int i = 0; i < 4; ++i)             // flaps and grid fins come off whole
    {
        std::vector<VehiclePart> flap;
        Flap(flap, i);
        for (VehiclePart &p : flap)
        {
            b.pos.assign(p.mesh.vertices, p.mesh.vertices + p.mesh.vertexCount * 3);
            b.nrm.assign(p.mesh.normals, p.mesh.normals + p.mesh.vertexCount * 3);
            if (&p == &flap[0]) Break(b, m.shipBits, p.paint);
            b.pos.clear(); b.nrm.clear();
            UnloadMesh(p.mesh);
        }
    }
    for (int i = 0; i < 3; ++i)
    {
        std::vector<VehiclePart> fin;
        GridFin(fin, i);
        b.pos.assign(fin[0].mesh.vertices, fin[0].mesh.vertices + fin[0].mesh.vertexCount * 3);
        b.nrm.assign(fin[0].mesh.normals, fin[0].mesh.normals + fin[0].mesh.vertexCount * 3);
        Break(b, m.boosterBits, FIN_PAINT);
        UnloadMesh(fin[0].mesh);
    }
    for (int i = 0; i < 2; ++i)             // halves of the hot-staging ring
    {
        const float a0 = MY_PI * i, h0 = BOOSTER_TOP, h1 = BOOSTER_HEIGHT;
        for (int k = 0; k < 14; ++k)
        {
            const float a = a0 + MY_PI * k / 14.0f, c = a0 + MY_PI * (k + 1) / 14.0f, r = R - 0.02f;
            b.Bar({r * cosf(a), h0, r * sinf(a)}, {r * cosf(c), h0, r * sinf(c)}, 0.10f, 0.12f);
            b.Bar({r * cosf(a), h1, r * sinf(a)}, {r * cosf(c), h1, r * sinf(c)}, 0.10f, 0.12f);
            b.Bar({r * cosf(a), h0, r * sinf(a)}, {r * cosf(c), h1, r * sinf(c)}, 0.04f, 0.04f);
        }
        Break(b, m.boosterBits, TRIM);
    }
    for (int i = 0; i < 9; ++i)             // engines, singly
    {
        Builder pipes;
        const float a = 2.0f * MY_PI * i / 9.0f;
        Raptor(b, pipes, 0.8f * cosf(a), 0.8f * sinf(a), 0.95f, 0.0f, 0.16f, 14);
        b.pos.insert(b.pos.end(), pipes.pos.begin(), pipes.pos.end());
        b.nrm.insert(b.nrm.end(), pipes.nrm.begin(), pipes.nrm.end());
        if (i >= 6) { Builder copy = b; Break(copy, m.landerBits, BELL); }
        Break(b, i < 6 ? m.boosterBits : m.shipBits, BELL);
    }
}

// Satellite: a flat body with one long solar wing. Built about the origin.
void BuildOrbitParts(std::vector<VehiclePart> &out)
{
    Builder b;
    b.Box({0, 0, 0}, {0.34f, 0, 0}, {0, 0.028f, 0}, {0, 0, 0.20f});
    for (int i = -1; i <= 1; ++i) b.Box({0.20f * i, -0.04f, 0.0f}, {0.07f, 0, 0}, {0, 0.015f, 0}, {0, 0, 0.13f});
    b.Finish(out, {{196, 190, 176, 255}, 0.7f, 40.0f, 0.6f, 0.0f, 0.0f});
    for (int s = -1; s <= 1; s += 2)
        for (int i = 0; i < 6; ++i)         // a unit long, stretched as it unfolds
            b.Box({0.0f, 0.0f, s * (0.08f + 0.155f * (i + 0.5f))}, {0.17f, 0, 0}, {0, 0.006f, 0}, {0, 0, 0.070f});
    b.Finish(out, {{26, 38, 84, 255}, 0.9f, 50.0f, 0.35f, 0.0f, 0.0f});
    b.Box({0, 0, 0}, {0.10f, 0, 0}, {0, 0.5f, 0}, {0, 0, 0.10f});
    b.Finish(out, TRIM);
}

// The space telescope. It looks along +x, stands on +y, and is folded up like a parcel at first.
enum { SCOPE_BUS, SCOPE_PANEL, SCOPE_FRONT, SCOPE_BACK, SCOPE_SHIELD, SCOPE_TOWER, SCOPE_LEFT, SCOPE_RIGHT, SCOPE_ARM, SCOPE_JOINTS };
const float SCOPE_SIDE = 0.181f, SCOPE_COL = 1.5f * SCOPE_SIDE, SCOPE_ROW = 1.732f * SCOPE_SIDE, SCOPE_MID = 0.98f;     // the 18 mirrors
const Vector3 SCOPE_HINGE = {0.10f, 0.0f, 1.5f * SCOPE_COL};
const float SCOPE_DOOR = 0.50f, SCOPE_DOOR_LOW = 4.85f, SCOPE_DOOR_HIGH = 7.65f;
const Paint GOLD_COAT = {{255, 186, 62, 255}, 1.0f, 80.0f, 0.90f, 0.0f, 0.0f}, FOIL = {{206, 160, 88, 255}, 0.9f, 30.0f, 0.70f, 0.0f, 0.0f}, SHIELD_FILM = {{190, 172, 190, 255}, 0.9f, 30.0f, 0.45f, 0.0f, 0.0f}, SHIELD_WARM = {{176, 128, 158, 255}, 0.8f, 30.0f, 0.35f, 0.0f, 0.0f};

void MirrorColumn(Builder &gold, Builder &back, int col)
{
    const int rows = 5 - abs(col);
    for (int i = 0; i < rows; ++i)
    {
        const float z = col * SCOPE_COL, y = SCOPE_MID + (i - 0.5f * (rows - 1)) * SCOPE_ROW;
        if (col == 0 && i == 2)         // the hole in the middle: what the light goes through to the cameras
        {
            back.Sweep(2, 14, [=](float t) { return Vector3{0.06f + 0.30f * t, y, z}; }, [](float t) { return 0.105f - 0.035f * t; });
            continue;
        }
        // Each a little hollow, and turned a little towards the middle.
        const Vector3 c = {0.10f + 0.10f * ((y - SCOPE_MID) * (y - SCOPE_MID) + z * z), y, z};
        auto P = [&](int k, float r, float x) { const float a = MY_PI / 3.0f * k; const float py = y + r * sinf(a), pz = z + r * cosf(a); return Vector3{x + 0.10f * ((py - SCOPE_MID) * (py - SCOPE_MID) + pz * pz), py, pz}; };
        auto N = [&](Vector3 p) { return Vector3Normalize({1.0f, -0.55f * (p.y - SCOPE_MID), -0.55f * p.z}); };
        for (int k = 0; k < 6; ++k)
        {
            const Vector3 a = P(k, SCOPE_SIDE * 0.965f, 0.10f), b = P(k + 1, SCOPE_SIDE * 0.965f, 0.10f), d = P(k, SCOPE_SIDE * 0.90f, 0.06f), e = P(k + 1, SCOPE_SIDE * 0.90f, 0.06f);
            gold.V(c, N(c)); gold.V(a, N(a)); gold.V(b, N(b));
            const float m = MY_PI / 3.0f * (k + 0.5f);
            back.Flat(a, b, e, d, {0.0f, sinf(m), cosf(m)});
            back.V({0.06f, y, z}, {-1, 0, 0}); back.V(d, {-1, 0, 0}); back.V(e, {-1, 0, 0});
        }
    }
}

void BuildScope(std::vector<VehiclePart> &out, std::vector<VehiclePart> &door)
{
    Builder b, g;
    // The part on the warm side, with engines, radio and radiators.
    b.Box({0, -0.36f, 0}, {0.30f, 0, 0}, {0, 0.15f, 0}, {0, 0, 0.30f});
    b.Finish(out, FOIL, SCOPE_BUS);
    for (int s = -1; s <= 1; s += 2) b.Box({0, -0.36f, s * 0.315f}, {0.24f, 0, 0}, {0, 0.12f, 0}, {0, 0, 0.012f});
    b.Tube(-0.62f, -0.50f, 0.07f, 14, {0.12f, 0, 0.12f});
    b.Disc(-0.62f, 0.0f, 0.13f, 18, -1, {0.12f, 0, 0.12f});
    b.Finish(out, WHITE_COAT, SCOPE_BUS);
    b.Box({0, -0.19f, 0}, {0.34f, 0, 0}, {0, 0.02f, 0}, {0, 0, 0.34f});
    b.Finish(out, DARK, SCOPE_BUS);
    // Solar panel: five pieces in a row.
    for (int i = 0; i < 5; ++i) b.Box({-0.33f - 0.245f * (i + 0.5f), -0.44f, 0}, {0.115f, 0, 0}, {0, 0.010f, 0}, {0, 0, 0.27f});
    b.Finish(out, SOLAR_CELLS, SCOPE_PANEL);
    for (int s = -1; s <= 1; s += 2) b.Bar({-0.28f, -0.455f, s * 0.20f}, {-1.55f, -0.455f, s * 0.20f}, 0.018f, 0.018f);
    b.Finish(out, TRIM, SCOPE_PANEL);
    // What the shield is folded up on.
    for (int s = -1; s <= 1; s += 2)
    {
        b.Box({s * 1.36f, -0.15f, 0}, {1.02f, 0, 0}, {0, 0.018f, 0}, {0, 0, 0.30f});
        for (int k = 0; k < 6; ++k) b.Bar({s * (0.45f + 0.36f * k), -0.115f, -0.30f}, {s * (0.45f + 0.36f * k), -0.115f, 0.30f}, 0.022f, 0.03f);
        b.Finish(out, GREY_COAT, s > 0 ? SCOPE_FRONT : SCOPE_BACK);
    }
    // Five films as thin as a hair, one above the other.
    for (int i = 0; i < 5; ++i)
    {
        const float k = 1.0f - 0.035f * i, y = -0.075f + 0.062f * i;
        const Vector2 rim[8] = {{2.52f, 0.22f}, {0.55f, 1.72f}, {-0.55f, 1.72f}, {-2.52f, 0.22f}, {-2.52f, -0.22f}, {-0.55f, -1.72f}, {0.55f, -1.72f}, {2.52f, -0.22f}};
        const float up = 0.05f * (i + 1);
        for (int e = 0; e < 8; ++e)
        {
            const Vector2 p = rim[e], q = rim[(e + 1) % 8];
            for (int j = 0; j < 4; ++j)         // pulled tight along the edge it hangs through a little
            {
                auto at = [&](float t) { const float in = 1.0f - 0.10f * 4.0f * t * (1.0f - t) * (Vector2Distance(p, q) > 0.6f ? 1.0f : 0.0f); return Vector3{LerpF(p.x, q.x, t) * k * in, y + up * 0.4f, LerpF(p.y, q.y, t) * k * in}; };
                const Vector3 a = at(j / 4.0f), c = at((j + 1) / 4.0f), m = {0, y, 0};
                const Vector3 n = Vector3Normalize(Vector3{-0.06f * (a.x + c.x), 1.0f, -0.06f * (a.z + c.z)});
                b.V(m, {0, 1, 0}); b.V(a, n); b.V(c, n);
            }
        }
        if (i == 0) b.Finish(out, SHIELD_WARM, SCOPE_SHIELD);
    }
    b.Finish(out, SHIELD_FILM, SCOPE_SHIELD);
    for (int s = -1; s <= 1; s += 2) b.Bar({0, -0.12f, s * 0.30f}, {0, -0.12f, s * 1.74f}, 0.035f, 0.035f);
    b.Finish(out, TRIM, SCOPE_SHIELD);
    // The tower, the frame behind the mirrors, the box with the cameras.
    b.Tube(-0.30f, 0.42f, 0.085f, 16, {-0.14f, 0, 0});
    b.Box({-0.20f, SCOPE_MID, 0}, {0.17f, 0, 0}, {0, 0.36f, 0}, {0, 0, 0.30f});
    b.Finish(out, FOIL, SCOPE_TOWER);
    for (int col = -1; col <= 1; ++col) MirrorColumn(g, b, col);
    for (int s = -1; s <= 1; s += 2) b.Bar({0.03f, 0.36f, s * 0.20f}, {0.03f, 1.60f, s * 0.20f}, 0.05f, 0.05f);
    g.Finish(out, GOLD_COAT, SCOPE_TOWER);
    b.Finish(out, DARK, SCOPE_TOWER);
    for (int s = -1; s <= 1; s += 2)
    {
        MirrorColumn(g, b, 2 * s);
        b.Bar({0.03f, 0.60f, s * 2 * SCOPE_COL}, {0.03f, 1.36f, s * 2 * SCOPE_COL}, 0.04f, 0.04f);
        g.Finish(out, GOLD_COAT, s < 0 ? SCOPE_LEFT : SCOPE_RIGHT);
        b.Finish(out, DARK, s < 0 ? SCOPE_LEFT : SCOPE_RIGHT);
    }
    // Three legs hold the small mirror out in front.
    const Vector3 tip = {1.45f, SCOPE_MID, 0};
    for (int s = -1; s <= 1; s += 2) b.Bar({0.10f, 0.42f, s * 0.44f}, {tip.x, tip.y - 0.04f, s * 0.06f}, 0.026f, 0.026f);
    b.Bar({0.10f, 1.84f, 0}, {tip.x, tip.y + 0.07f, 0}, 0.026f, 0.026f);
    b.Sweep(1, 16, [tip](float t) { return Vector3{tip.x + 0.05f * t, tip.y, 0}; }, [](float) { return 0.095f; });
    b.Finish(out, DARK, SCOPE_ARM);
    for (int k = 0; k < 16; ++k)
    {
        const float a = 2.0f * MY_PI * k / 16, c = 2.0f * MY_PI * (k + 1) / 16;
        for (Vector3 p : {tip, Vector3{tip.x, tip.y + 0.09f * sinf(a), 0.09f * cosf(a)}, Vector3{tip.x, tip.y + 0.09f * sinf(c), 0.09f * cosf(c)}}) b.V(p, {-1, 0, 0});
    }
    b.Finish(out, GOLD_COAT, SCOPE_ARM);

    // The way out of Starship: a dark opening on the bare side of the hull, and the door over it.
    auto from = [](float) { return MY_PI - SCOPE_DOOR; };
    auto to = [](float) { return MY_PI + SCOPE_DOOR; };
    b.Lathe(SCOPE_DOOR_LOW, SCOPE_DOOR_HIGH, 1, 20, [](float) { return R + 0.040f; }, from, to);
    b.Finish(door, DARK);
    for (float y : {SCOPE_DOOR_LOW, SCOPE_DOOR_HIGH}) b.Lathe(y - 0.03f, y + 0.03f, 1, 20, [](float) { return R + 0.052f; }, from, to);
    for (int s = -1; s <= 1; s += 2) b.Rib(MY_PI + s * SCOPE_DOOR, SCOPE_DOOR_LOW - 0.03f, SCOPE_DOOR_HIGH + 0.03f, 0.05f, 0.056f);
    b.Finish(door, TRIM);
    b.Lathe(SCOPE_DOOR_LOW + 0.03f, SCOPE_DOOR_HIGH - 0.03f, 1, 20, [](float) { return R + 0.060f; }, [](float) { return MY_PI - SCOPE_DOOR + 0.02f; }, [](float) { return MY_PI + SCOPE_DOOR - 0.02f; });
    b.Finish(door, STEEL_PAINT, 0);
}
// Numbers and letters, painted on around angle 0. Strokes on a grid 4 wide, 6 high.
const char GLYPHS[] = "SBHT0123456789";
void BuildGlyphs(std::vector<VehiclePart> &out)
{
    const char *strokes[] = {"46 06 03 43 40 00", "00 06 36 45 44 33 03|33 42 41 30 00", "00 06|40 46|03 43", "06 46|26 20", "00 06 46 40 00", "15 26 20", "06 46 43 03 00 40", "06 46 40 00|13 43", "06 03 43|46 40",
                             "46 06 03 43 40 00", "46 06 00 40 43 03", "06 46 20", "00 06 46 40 00|03 43", "00 40 46 06 03 43"};
    const float u = 0.105f, thick = 0.082f, r = R + 0.004f;
    for (const char *s : strokes)
    {
        Builder b;
        bool down = false;
        Vector2 from = {0, 0};
        for (const char *p = s; *p;)
        {
            if (*p == '|') { down = false; ++p; continue; }
            if (*p == ' ') { ++p; continue; }
            const Vector2 to = {(p[0] - '2') * u, (p[1] - '3') * u};
            p += 2;
            if (down)
            {
                const Vector2 d = Vector2Normalize(Vector2Subtract(to, from)), side = {-d.y * thick * 0.5f, d.x * thick * 0.5f};
                const Vector2 a = Vector2Subtract(from, Vector2Scale(d, thick * 0.5f)), c = Vector2Add(to, Vector2Scale(d, thick * 0.5f));
                const int n = 1 + (int)(fabsf(c.x - a.x) / 0.05f);
                auto on = [&](Vector2 q) { const float w = -q.x / R; return Vector3{r * cosf(w), q.y, r * sinf(w)}; };
                auto nr = [&](Vector2 q) { const float w = -q.x / R; return Vector3{cosf(w), 0.0f, sinf(w)}; };
                for (int i = 0; i < n; ++i)
                {
                    const Vector2 g = Vector2Lerp(a, c, (float)i / n), h = Vector2Lerp(a, c, (float)(i + 1) / n);
                    const Vector2 q[4] = {Vector2Subtract(g, side), Vector2Subtract(h, side), Vector2Add(h, side), Vector2Add(g, side)};
                    const Vector3 v[4] = {on(q[0]), on(q[1]), on(q[2]), on(q[3])}, m[4] = {nr(q[0]), nr(q[1]), nr(q[2]), nr(q[3])};
                    b.Quad(v, m);
                }
            }
            from = to; down = true;
        }
        b.Finish(out, LETTERS);
    }
}

void DrawParts(const std::vector<VehiclePart> &parts, Matrix xf, const VehicleLook &look, const Matrix *joints, Vector3 tank = {0, 1, 0}, bool booster = false)
{
    const float heat = look.heat;
    rlDrawRenderBatchActive();
    rlDisableBackfaceCulling();
    const float flicker = 0.92f + 0.08f * sinf((float)SceneTime() * 31.0f);
    if (look.holo > 0.0f)
    {
        render::HoloState(true);
        for (const VehiclePart &p : parts) DrawMesh(p.mesh, render::Holo(look.holo), p.joint >= 0 ? MatrixMultiply(joints[p.joint], xf) : xf);
        render::HoloState(false);
        return;
    }
    for (const VehiclePart &p : parts)
    {
        SurfaceLook k;
        k.color = p.paint.col; k.spec = p.paint.spec; k.shine = p.paint.shine; k.metal = p.paint.metal;
        k.tiles = p.paint.tiles; k.soot = p.paint.soot; k.sootH = 3.6f; k.wear = look.wear > 0.0f ? 1.0f - expf(-0.45f * look.wear) : 0.0f;
        k.heat = (p.paint.tiles > 0.5f && p.paint.tiles < 1.5f) ? ClampF(heat * flicker, 0.0f, 1.0f) : 0.0f;
        k.frost = look.frost; k.tank = tank; k.scorch = look.scorch;
        k.livery = look.livery; k.tall = booster ? 15.9f : 12.0f;
        if (p.engines > 0 && look.lit > 0)
        {
            const float share = p.engines == 1 ? 1.0f : p.engines == 2 ? ClampF((look.lit - 3) / 10.0f, 0, 1) : ClampF(booster ? (look.lit - 13) / 20.0f : (look.lit - 3) / 3.0f, 0, 1);
            k.burn = look.burn * share * flicker;
        }
        DrawMesh(p.mesh, render::Solid(SOLID_VEHICLE, k), p.joint >= 0 ? MatrixMultiply(joints[p.joint], xf) : xf);
    }
    rlEnableBackfaceCulling();
}

Matrix About(Vector3 c, Vector3 axis, float angle)
{
    return MatrixMultiply(MatrixMultiply(MatrixTranslate(-c.x, -c.y, -c.z), MatrixRotate(axis, angle)), MatrixTranslate(c.x, c.y, c.z));
}

// ---------------------------------------------- the models made outside the game
const float TANKER_CUT = 3.90f;                      // a tanker is the same ship with a longer middle: drawn twice, cut here

struct Costume { const VehicleLook *look; bool booster; Vector3 tank; Vector2 cut; float flicker; };
void Dress(const PackedPart &p, SurfaceLook &k, const void *with)
{
    const Costume &c = *(const Costume *)with;
    const VehicleLook &look = *c.look;
    auto set = [&](float spec, float shine, float metal, float tiles, float soot) { k.spec = spec; k.shine = shine; k.metal = metal; k.tiles = tiles; k.soot = soot; };
    k.shaded = true; k.modelled = 2.0f; k.cut = c.cut;
    switch (p.paint)
    {
        case PP_STEEL: case PP_BOOSTER: set(0.90f, 60.0f, 0.95f, 0.0f, c.booster ? 0.30f : 0.0f); k.modelled = 1.0f; k.livery = look.livery; break;
        case PP_SHIELD: case PP_TILE: set(0.22f, 16.0f, 0.0f, 1.3f, 0.0f); break;
        case PP_BRIGHT: set(0.85f, 55.0f, 0.88f, 0.0f, c.booster ? 0.30f : 0.0f); break;
        case PP_TRIM: set(0.60f, 40.0f, 0.55f, 0.0f, 0.0f); break;
        case PP_BELL: set(0.90f, 46.0f, 0.62f, 2.0f, 0.0f); break;
        case PP_PIPE: set(0.60f, 34.0f, 0.45f, 0.0f, 0.0f); break;
        case PP_FIN: set(0.45f, 26.0f, 0.25f, 0.0f, 0.0f); break;
        case PP_DECK: set(0.25f, 24.0f, 0.0f, 0.0f, 0.0f); break;
        default: set(0.15f, 14.0f, 0.0f, 0.0f, 0.0f); break;
    }
    k.sootH = 3.6f;
    k.wear = look.wear > 0.0f ? 1.0f - expf(-0.45f * look.wear) : 0.0f;
    k.heat = k.tiles > 0.5f && k.tiles < 1.5f ? ClampF(look.heat * c.flicker, 0.0f, 1.0f) : 0.0f;
    k.frost = look.frost; k.tank = c.tank; k.scorch = look.scorch; k.tall = c.booster ? 15.9f : 12.0f;
    if (p.engines > 0 && look.lit > 0)
    {
        const float share = p.engines == 1 ? 1.0f : p.engines == 2 ? ClampF((look.lit - 3) / 10.0f, 0, 1) : ClampF(c.booster ? (look.lit - 13) / 20.0f : (look.lit - 3) / 3.0f, 0, 1);
        k.burn = look.burn * share * c.flicker;
    }
}

void DrawReal(const PackedModel &m, const Matrix &place, const Matrix *joints, const VehicleLook &look, bool booster, Vector3 tank, Vector2 cut = {-1e9f, 1e9f})
{
    if (look.holo > 0.0f)
    {
        render::HoloState(true);
        for (const PackedPart &p : m.parts)
            if (p.lod == 1) DrawMesh(p.mesh, render::Holo(look.holo), p.joint >= 0 ? MatrixMultiply(joints[p.joint], place) : place);
        render::HoloState(false);
        return;
    }
    rlDrawRenderBatchActive();
    rlDisableBackfaceCulling();
    const Costume c = {&look, booster, tank, cut, 0.92f + 0.08f * sinf((float)SceneTime() * 31.0f)};
    DrawPacked(m, place, joints, SOLID_VEHICLE, 1.0f, Dress, &c, look.coarse ? 0.6f : 1.0f);
    rlEnableBackfaceCulling();
}

const int REAL_JOINTS = 6;          // four hinges, the payload door, the engines
void LoadReal(VehicleModels &m)
{
    if (!LoadPacked("assets/models/starship.bin", m.realShip, REAL_JOINTS) || m.realShip.joints.size() < 4) UnloadPacked(m.realShip);
    if (!LoadPacked("assets/models/superheavy.bin", m.realBooster, REAL_JOINTS) || m.realBooster.joints.size() < 3) UnloadPacked(m.realBooster);
    if (m.realShip.parts.empty()) return;
    Builder b;
    for (const PackedGroup &g : m.realShip.groups)      // the opening behind the payload door
        if (g.joint == 4)
        {
            const float half = asinf(ClampF(0.92f * g.high.z / R, 0.0f, 1.0f));
            b.Lathe(g.low.y + 0.03f, g.high.y - 0.03f, 1, 24, [](float) { return R + 0.006f; }, [half](float) { return MY_PI - half; }, [half](float) { return MY_PI + half; });
            b.Finish(m.slot, DARK);
        }
    for (int k = 0; k < 4; ++k) DockingPort(b, MY_PI + (k & 1 ? 0.66f : -0.66f), k & 2 ? 5.75f : 2.05f);
    TankerPipes(b);
    b.Finish(m.tankerGear, TRIM);
    TankerMarks(b);
    b.Finish(m.tankerGear, TARGET);
}
} // namespace

void LoadVehicleModels(VehicleModels& m)
{
    LoadReal(m);
    const bool ship = m.realShip.parts.empty(), booster = m.realBooster.parts.empty();
    if (ship) { BuildShip(m.ship); BuildShip(m.tanker, true); }
    BuildLander(m.lander);
    if (booster) BuildBooster(m.booster);
    g_coarse = true;
    if (ship) { BuildShip(m.shipFar); BuildShip(m.tankerFar, true); }
    BuildLander(m.landerFar);
    if (booster) BuildBooster(m.boosterFar);
    BuildGlyphs(m.glyphs);
    BuildFragments(m);
    BuildOrbitParts(m.orbit);
    BuildScope(m.scope, m.scopeDoor);
    g_coarse = false;
    m.starshipLoaded = !ship || !m.ship.empty();
    m.boosterLoaded = !booster || !m.booster.empty();
    if (ship || booster) TraceLog(LOG_WARNING, "VEHICLES: assets/models/%s is missing or damaged, using the simple model", ship ? "starship.bin" : "superheavy.bin");
    int tris = 0;
    for (const auto *v : {&m.ship, &m.lander, &m.tanker, &m.booster}) for (const VehiclePart &p : *v) tris += p.mesh.triangleCount;
    TraceLog(LOG_INFO, "VEHICLES: %d triangles built", tris);
}

void UnloadVehicleModels(VehicleModels& m)
{
    for (auto *v : {&m.ship, &m.booster, &m.orbit, &m.scope, &m.scopeDoor, &m.shipFar, &m.boosterFar, &m.lander, &m.landerFar, &m.tanker, &m.tankerFar, &m.glyphs, &m.slot, &m.tankerGear}) for (VehiclePart &p : *v) UnloadMesh(p.mesh);
    UnloadPacked(m.realShip); UnloadPacked(m.realBooster);
    for (auto *v : {&m.shipBits, &m.boosterBits, &m.landerBits}) for (Fragment &f : *v) UnloadMesh(f.part.mesh);
    m = VehicleModels{};
}

// Letter and number in a row, centred on 'angle' (seen from outside) at height y.
static void DrawSerial(const VehicleModels &m, char kind, int serial, float angle, float y, float size, Matrix xf, int livery = 0)
{
    if (serial <= 0 || m.glyphs.empty()) return;
    char text[12];
    snprintf(text, sizeof(text), "%c%d", kind, serial);
    const int n = (int)strlen(text);
    VehicleLook plain;
    for (int i = 0; i < n; ++i)
    {
        const char *g = strchr(GLYPHS, text[i]);
        if (!g) continue;
        const float a = angle - ((float)i - 0.5f * (n - 1)) * 0.62f * size / R;
        std::vector<VehiclePart> letter = {m.glyphs[(size_t)(g - GLYPHS)]};
        if (livery >= 2 && livery != 5 && livery != 9) letter[0].paint.col = {236, 238, 240, 255};       // white on the dark ones
        DrawParts(letter, MatrixMultiply(MatrixMultiply(MatrixMultiply(MatrixScale(1.0f, size, size), MatrixRotateY(-a)), MatrixTranslate(0.0f, y, 0.0f)), xf), plain, nullptr);
    }
}

// The bells lean, their mounts stay where they are.
static Matrix Lean(float slope, float mount)
{
    Matrix s = MatrixIdentity();
    s.m4 = slope;
    s.m12 = -slope * mount;
    return s;
}

void DrawStarshipModel(const VehicleModels& m, float baseY, const VehicleLook &look, float door)
{
    Matrix flaps[REAL_JOINTS];
    flaps[5] = Lean(-0.16f * look.gimbal, 0.80f);
    flaps[4] = MatrixTranslate(0.0f, 0.32f * door, 0.0f);
    for (int i = 0; i < 4; ++i)
        flaps[i] = About(HingePoint(i), {0, 1, 0}, -HINGES[i].side * (look.flaps ? look.flaps[i] : FLAP_STOWED));
    const Matrix place = MatrixTranslate(0.0f, baseY, 0.0f);
    if (look.kind == SHIP_LANDER)
    {
        DrawParts(look.coarse ? m.landerFar : m.lander, place, look, flaps, {0.10f, 1.60f, 0.80f});
        if (!look.coarse) for (int s = 0; s < 2; ++s) DrawSerial(m, 'H', look.serial, MY_PI * (0.5f + s), 3.02f, 0.80f, place);
        return;
    }
    const bool tanker = look.kind == SHIP_TANKER;
    if (!m.realShip.parts.empty())
    {
        const std::vector<PackedJoint> &hinge = m.realShip.joints;
        for (int i = 0; i < 4; ++i) flaps[i] = About(hinge[i].at, hinge[i].axis, (i & 1 ? 1.0f : -1.0f) * (look.flaps ? look.flaps[i] : FLAP_STOWED));
        if (tanker)
        {
            const Matrix up = MatrixTranslate(0.0f, baseY + TANKER_STRETCH, 0.0f);
            DrawReal(m.realShip, place, flaps, look, false, {1.35f, 8.60f, 5.10f}, {-1e9f, TANKER_CUT});
            DrawReal(m.realShip, up, flaps, look, false, {1.35f - TANKER_STRETCH, 8.60f - TANKER_STRETCH, 5.10f - TANKER_STRETCH}, {TANKER_CUT - TANKER_STRETCH, 1e9f});
            if (look.holo <= 0.0f) DrawParts(m.tankerGear, place, look, nullptr);
        }
        else
        {
            DrawReal(m.realShip, place, flaps, look, false, {1.35f, 7.05f, 4.55f});
            if (door > 0.01f && look.holo <= 0.0f) DrawParts(m.slot, place, look, nullptr);
        }
        if (!look.coarse && look.holo <= 0.0f) DrawSerial(m, tanker ? 'T' : 'S', look.serial, MY_PI - 0.90f, 4.05f, 0.66f, place, look.livery);
        return;
    }
    DrawParts(look.coarse ? (tanker ? m.tankerFar : m.shipFar) : (tanker ? m.tanker : m.ship), place, look, flaps, {1.35f, tanker ? 8.60f : 7.05f, tanker ? 5.10f : 4.55f});
    if (!look.coarse) DrawSerial(m, tanker ? 'T' : 'S', look.serial, MY_PI - 0.90f, 4.05f, 0.66f, place, look.livery);
}

void DrawFragment(const Fragment &f, Matrix place, float glow)
{
    static std::vector<VehiclePart> one(1);
    one[0] = f.part;
    if (glow > 0.01f) one[0].paint.tiles = 1.2f;      // hot metal, and scorched
    const float dark = 0.55f;
    one[0].paint.col = {(unsigned char)(f.part.paint.col.r * dark), (unsigned char)(f.part.paint.col.g * dark), (unsigned char)(f.part.paint.col.b * dark), 255};
    VehicleLook look;
    look.heat = glow;
    DrawParts(one, place, look, nullptr);
}

void DrawSatellite(const VehicleModels &m, Vector3 at, float age)
{
    const float open = Smooth01((age - 4.0f) / 5.0f), turn = 0.05f * age;
    const Matrix place = MatrixMultiply(MatrixRotateXYZ({0.1f * sinf(turn), turn * 0.6f, 0.0f}), MatrixTranslate(at.x, at.y, at.z));
    DrawParts({m.orbit[0]}, place, {}, nullptr);
    if (open > 0.01f) DrawParts({m.orbit[1]}, MatrixMultiply(MatrixScale(1.0f, 1.0f, 0.2f + 2.0f * open), place), {}, nullptr);
}

void DrawTelescope(const VehicleModels &m, Vector3 at, float age)
{
    auto part = [age](float from, float to) { return Smooth01((age - from) / (to - from)); };
    // It leaves lying on its back, and stands up once it is clear.
    const float up = part(8.5f, 14.5f), shield = part(18.0f, 25.0f), tight = part(24.5f, 28.0f), rise = 0.24f * part(16.0f, 18.5f);
    const Matrix place = MatrixMultiply(MatrixMultiply(MatrixMultiply(MatrixTranslate(0, -0.70f, 0), MatrixRotateY(-1.15f * up - 0.006f * std::max(age - 14.0f, 0.0f))), MatrixRotateZ(-0.5f * MY_PI * (1.0f - up) - 0.10f * up)), MatrixTranslate(at.x, at.y, at.z));
    Matrix j[SCOPE_JOINTS];
    for (Matrix &k : j) k = MatrixIdentity();
    j[SCOPE_PANEL] = About({-0.31f, -0.44f, 0}, {0, 0, 1}, -1.55f * (1.0f - part(9.5f, 12.5f)));
    j[SCOPE_FRONT] = About({0.36f, -0.15f, 0}, {0, 0, 1}, 1.56f * (1.0f - part(13.0f, 17.0f)));
    j[SCOPE_BACK] = About({-0.36f, -0.15f, 0}, {0, 0, 1}, -1.56f * (1.0f - part(13.6f, 17.6f)));
    j[SCOPE_SHIELD] = MatrixScale(1.0f, 0.15f + 0.85f * tight, 0.10f + 0.90f * shield);
    j[SCOPE_TOWER] = MatrixTranslate(0, rise, 0);
    j[SCOPE_LEFT] = MatrixMultiply(About({SCOPE_HINGE.x, 0, -SCOPE_HINGE.z}, {0, 1, 0}, 1.75f * (1.0f - part(30.5f, 33.0f))), j[SCOPE_TOWER]);
    j[SCOPE_RIGHT] = MatrixMultiply(About(SCOPE_HINGE, {0, 1, 0}, -1.75f * (1.0f - part(32.6f, 35.4f))), j[SCOPE_TOWER]);
    j[SCOPE_ARM] = MatrixMultiply(MatrixMultiply(MatrixMultiply(MatrixTranslate(-0.10f, 0, 0), MatrixScale(0.18f + 0.82f * part(27.5f, 30.5f), 1, 1)), MatrixTranslate(0.10f, 0, 0)), j[SCOPE_TOWER]);
    if (shield > 0.0f) { DrawParts(m.scope, place, {}, j); return; }
    std::vector<VehiclePart> folded;            // the films are still in their boxes
    for (const VehiclePart &p : m.scope) if (p.joint != SCOPE_SHIELD) folded.push_back(p);
    DrawParts(folded, place, {}, j);
}

void DrawScopeDoor(const VehicleModels &m, float baseY, const VehicleLook &look, float open)
{
    const float a = MY_PI + SCOPE_DOOR, r = R + 0.06f;
    const Matrix hinge = About({r * cosf(a), 0, r * sinf(a)}, {0, 1, 0}, 2.2f * Smooth01(open));
    DrawParts(m.scopeDoor, MatrixTranslate(0.0f, baseY, 0.0f), look, &hinge);
}
void DrawDockingStruts(const VehicleModels &m, Vector3 at, float amount)
{
    if (amount < 0.02f) return;
    for (int i = -1; i <= 1; i += 2)
        DrawParts({m.orbit[2]}, MatrixMultiply(MatrixScale(1.0f, 0.62f * amount, 1.0f), MatrixTranslate(at.x + 2.6f * i, at.y, at.z)), {}, nullptr);
}

void DrawBoosterModel(const VehicleModels& m, float baseY, float centerY, float rotation, const VehicleLook &look)
{
    // Same rotation sign as the exhaust plume: the engines must point away from
    // the direction the boostback pushes.
    rlPushMatrix();
    rlTranslatef(0.0f, centerY, 0.0f);
    rlRotatef(-rotation * RAD2DEG, 0.0f, 0.0f, 1.0f);
    rlTranslatef(0.0f, -centerY, 0.0f);
    Matrix fins[REAL_JOINTS];
    fins[4] = MatrixIdentity();
    fins[5] = Lean(-0.16f * look.gimbal, 0.44f);
    for (int i = 0; i < 4; ++i)
    {
        const float a = MY_PI * 0.5f * i;
        const Vector3 o = {cosf(a), 0, sinf(a)};
        fins[i] = About({0, FIN_Y, 0}, o, look.fins && i < 3 ? look.fins[i] : 0.0f);
    }
    const Matrix place = MatrixTranslate(0.0f, baseY, 0.0f);
    if (!m.realBooster.parts.empty())
    {
        fins[5] = Lean(-0.16f * look.gimbal, 0.66f);
        for (int i = 0; i < 3; ++i) fins[i] = About(m.realBooster.joints[i].at, m.realBooster.joints[i].axis, look.fins ? look.fins[i] : 0.0f);
        DrawReal(m.realBooster, place, fins, look, true, {1.60f, 14.55f, 11.07f});
    }
    else DrawParts(look.coarse ? m.boosterFar : m.booster, place, look, fins, {1.00f, 14.55f, 7.13f}, true);
    if (!look.coarse && look.holo <= 0.0f) for (int s = 0; s < 2; ++s) DrawSerial(m, 'B', look.serial, s ? MY_PI * 1.04f : MY_PI * 0.5f, 12.45f, 0.62f, place, look.livery);
    rlPopMatrix();
}
