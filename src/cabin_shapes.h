#pragma once

// Building blocks for what is seen from close by: the cockpit and the rooms of the space station. In metres.
// Every corner carries its colour, what it is made of (Kind, in uv.x) and how much it shines (uv.y).

#include "config.h"
#include "util.h"
#include "raymath.h"
#include <cstring>
#include <vector>

namespace cabin
{
enum Kind { PAINT, CLOTH, METAL, GLOSS, SHINES, RUBBER, LEAF, WATER };

struct Shape
{
    std::vector<float> p, n, t;
    std::vector<unsigned char> c;
    Matrix xf = MatrixIdentity();

    void Corner(Vector3 at, Vector3 nn, Color k, float u, float v)
    {
        at = Vector3Transform(at, xf);
        nn = Vector3Normalize({xf.m0 * nn.x + xf.m4 * nn.y + xf.m8 * nn.z, xf.m1 * nn.x + xf.m5 * nn.y + xf.m9 * nn.z, xf.m2 * nn.x + xf.m6 * nn.y + xf.m10 * nn.z});
        p.insert(p.end(), {at.x, at.y, at.z}); n.insert(n.end(), {nn.x, nn.y, nn.z}); t.insert(t.end(), {u, v});
        c.insert(c.end(), {k.r, k.g, k.b, k.a});
    }
    void Tri(Vector3 a, Vector3 b, Vector3 d, Color k, Kind m, float v = 1.0f)
    {
        const Vector3 nn = Vector3Normalize(Vector3CrossProduct(Vector3Subtract(b, a), Vector3Subtract(d, a)));
        Corner(a, nn, k, (float)m, v); Corner(b, nn, k, (float)m, v); Corner(d, nn, k, (float)m, v);
    }
    void Quad(Vector3 a, Vector3 b, Vector3 d, Vector3 e, Color k, Kind m, float v = 1.0f) { Tri(a, b, d, k, m, v); Tri(a, d, e, k, m, v); }

    // With its edges taken off, so that they catch the light.
    void Box(Vector3 at, Vector3 h, float bevel, Color k, Kind m, float v = 1.0f)
    {
        const float b = std::min(bevel, 0.98f * std::min(h.x, std::min(h.y, h.z)));
        auto pt = [&](int axis, float sx, float sy, float sz)      // on the face of this axis, at a corner of it
        {
            const Vector3 i = {h.x - (axis == 0 ? 0.0f : b), h.y - (axis == 1 ? 0.0f : b), h.z - (axis == 2 ? 0.0f : b)};
            return Vector3{at.x + sx * i.x, at.y + sy * i.y, at.z + sz * i.z};
        };
        for (float s : {-1.0f, 1.0f})
        {
            Face(pt(0, s, -s, -1), pt(0, s, s, -1), pt(0, s, s, 1), pt(0, s, -s, 1), {s, 0, 0}, k, m, v);
            Face(pt(1, -1, s, -s), pt(1, -1, s, s), pt(1, 1, s, s), pt(1, 1, s, -s), {0, s, 0}, k, m, v);
            Face(pt(2, -s, -1, s), pt(2, s, -1, s), pt(2, s, 1, s), pt(2, -s, 1, s), {0, 0, s}, k, m, v);
            for (float q : {-1.0f, 1.0f})
            {
                Face(pt(0, s, q, -1), pt(0, s, q, 1), pt(1, s, q, 1), pt(1, s, q, -1), {s, q, 0}, k, m, v);
                Face(pt(1, -1, s, q), pt(1, 1, s, q), pt(2, 1, s, q), pt(2, -1, s, q), {0, s, q}, k, m, v);
                Face(pt(2, q, -1, s), pt(2, q, 1, s), pt(0, q, 1, s), pt(0, q, -1, s), {q, 0, s}, k, m, v);
                for (float w : {-1.0f, 1.0f}) { const Vector3 nn = Vector3Normalize({s, q, w}); Corner(pt(0, s, q, w), nn, k, (float)m, v); Corner(pt(1, s, q, w), nn, k, (float)m, v); Corner(pt(2, s, q, w), nn, k, (float)m, v); }
            }
        }
    }
    void Face(Vector3 a, Vector3 b, Vector3 d, Vector3 e, Vector3 nn, Color k, Kind m, float v)
    {
        nn = Vector3Normalize(nn);
        for (const Vector3 &q : {a, b, d, a, d, e}) Corner(q, nn, k, (float)m, v);
    }
    void Ball(Vector3 at, Vector3 r, Color k, Kind m, int rings = 14, int sides = 20, float v = 1.0f)
    {
        auto on = [&](int i, int j) { const float a = i * MY_PI / rings, b = j * 2.0f * MY_PI / sides; return Vector3{sinf(a) * sinf(b), cosf(a), sinf(a) * cosf(b)}; };
        auto put = [&](Vector3 q) { Corner({at.x + r.x * q.x, at.y + r.y * q.y, at.z + r.z * q.z}, {q.x / r.x, q.y / r.y, q.z / r.z}, k, (float)m, v); };
        for (int i = 0; i < rings; ++i) for (int j = 0; j < sides; ++j)
        {
            const Vector3 a = on(i, j), b = on(i + 1, j), d = on(i + 1, j + 1), e = on(i, j + 1);
            put(a); put(b); put(d); put(a); put(d); put(e);
        }
    }
    void Tube(Vector3 a, Vector3 b, float ra, float rb, Color k, Kind m, int sides = 12, float v = 1.0f)
    {
        const Vector3 along = Vector3Normalize(Vector3Subtract(b, a)), side = Vector3Normalize(Vector3CrossProduct(along, fabsf(along.y) < 0.9f ? Vector3{0, 1, 0} : Vector3{1, 0, 0})), other = Vector3CrossProduct(along, side);
        auto way = [&](int j) { const float q = j * 2.0f * MY_PI / sides; return Vector3Add(Vector3Scale(side, cosf(q)), Vector3Scale(other, sinf(q))); };
        for (int j = 0; j < sides; ++j)
        {
            const Vector3 u = way(j), w = way(j + 1), a0 = Vector3Add(a, Vector3Scale(u, ra)), a1 = Vector3Add(a, Vector3Scale(w, ra)), b0 = Vector3Add(b, Vector3Scale(u, rb)), b1 = Vector3Add(b, Vector3Scale(w, rb));
            Corner(a0, u, k, (float)m, v); Corner(b0, u, k, (float)m, v); Corner(b1, w, k, (float)m, v);
            Corner(a0, u, k, (float)m, v); Corner(b1, w, k, (float)m, v); Corner(a1, w, k, (float)m, v);
            for (const Vector3 &q : {b0, b1, b}) Corner(q, along, k, (float)m, v);
            for (const Vector3 &q : {a1, a0, a}) Corner(q, Vector3Negate(along), k, (float)m, v);
        }
    }
    Mesh Load()
    {
        Mesh m{};
        m.vertexCount = (int)p.size() / 3; m.triangleCount = m.vertexCount / 3;
        auto keep = [](const void *from, size_t bytes) { void *to = MemAlloc((unsigned)bytes); memcpy(to, from, bytes); return to; };
        m.vertices = (float *)keep(p.data(), p.size() * 4); m.normals = (float *)keep(n.data(), n.size() * 4);
        m.texcoords = (float *)keep(t.data(), t.size() * 4); m.colors = (unsigned char *)keep(c.data(), c.size());
        UploadMesh(&m, false);
        return m;
    }
};

const Color WHITE_C = {214, 216, 218, 255}, GREY = {120, 124, 130, 255}, DARK = {42, 45, 50, 255}, BLACK_C = {20, 21, 24, 255}, SEAL = {16, 16, 18, 255}, ORANGE_C = {232, 118, 40, 255};

// A frame of its own: x across, y up, z towards the head.
inline Matrix Frame(Vector3 at, Vector3 x, Vector3 y, Vector3 z)
{
    Matrix m = MatrixIdentity();
    m.m0 = x.x; m.m1 = x.y; m.m2 = x.z; m.m4 = y.x; m.m5 = y.y; m.m6 = y.z; m.m8 = z.x; m.m9 = z.y; m.m10 = z.z; m.m12 = at.x; m.m13 = at.y; m.m14 = at.z;
    return m;
}

// A wall with a window in it: hx, hy = half the opening; the wall goes from x0, y0 to x1, y1.
inline void Pane(Shape &s, Matrix place, float hx, float hy, float x0, float y0, float x1, float y1, float r = 0.16f, Color wall = WHITE_C)
{
    s.xf = place;
    const int K = 9;
    std::vector<Vector2> dir;       // round the corners
    for (int q = 0; q < 4; ++q) for (int i = 0; i < K; ++i) { const float a = (q + (float)i / (K - 1)) * MY_PI * 0.5f; dir.push_back({cosf(a), sinf(a)}); }
    auto edge = [&](int i, float out, float z)
    {
        i %= 4 * K;
        const int q = i / K;
        const float sx = (q == 0 || q == 3) ? 1.0f : -1.0f, sy = q < 2 ? 1.0f : -1.0f;
        return Vector3{sx * (hx - r) + (r + out) * dir[i].x, sy * (hy - r) + (r + out) * dir[i].y, z};
    };
    auto corner = [&](int i) { const int q = (i % (4 * K)) / K; return Vector3{(q == 0 || q == 3) ? x1 : x0, q < 2 ? y1 : y0, 0.0f}; };
    struct Step { float out, z; Color c; Kind k; };
    const Step rim[] = {{0.066f, 0.0f, GREY, METAL}, {0.058f, 0.020f, GREY, METAL}, {0.020f, 0.024f, GREY, METAL}, {0.010f, 0.006f, SEAL, RUBBER}, {0.0f, 0.0f, SEAL, RUBBER}, {-0.004f, -0.05f, DARK, PAINT}, {0.0f, -0.12f, DARK, PAINT}};
    for (int i = 0; i < 4 * K; ++i)
    {
        const Vector3 a = edge(i, 0.062f, 0.0f), b = edge(i + 1, 0.062f, 0.0f), oa = corner(i), ob = corner(i + 1);
        if ((i + 1) % K == 0) s.Quad(oa, ob, b, a, wall, PAINT); else s.Tri(oa, b, a, wall, PAINT);
        for (int j = 0; j + 1 < 7; ++j)
        {
            // Smooth round the corners, with an edge between the steps.
            const Vector3 p0 = edge(i, rim[j].out, rim[j].z), p1 = edge(i + 1, rim[j].out, rim[j].z), q0 = edge(i, rim[j + 1].out, rim[j + 1].z), q1 = edge(i + 1, rim[j + 1].out, rim[j + 1].z);
            const float dz = rim[j + 1].z - rim[j].z, dr = rim[j + 1].out - rim[j].out;
            auto nn = [&](int k) { const Vector2 d = dir[k % (4 * K)]; return Vector3{d.x * dz, d.y * dz, -dr}; };
            const Color c = rim[j + 1].c; const float m = (float)rim[j + 1].k;
            s.Corner(p0, nn(i), c, m, 1); s.Corner(p1, nn(i + 1), c, m, 1); s.Corner(q1, nn(i + 1), c, m, 1);
            s.Corner(p0, nn(i), c, m, 1); s.Corner(q1, nn(i + 1), c, m, 1); s.Corner(q0, nn(i), c, m, 1);
        }
        if (i % 3 == 1) { const Vector3 b0 = edge(i, 0.040f, 0.020f), b1 = edge(i, 0.040f, 0.027f); s.Tube(b0, b1, 0.0065f, 0.0055f, {168, 172, 178, 255}, METAL, 8); }
    }
    s.xf = MatrixIdentity();
}

// An axolotl. It hangs by the top of its head at (0, 0, 0) and looks this way.
inline Mesh Axolotl()
{
    Shape s;
    const Color ROSE = {255, 196, 210, 255}, PALE = {255, 232, 234, 255}, HOT = {250, 128, 168, 255}, INK = {26, 18, 24, 255};
    s.Ball({0, -0.048f, 0}, {0.060f, 0.045f, 0.047f}, ROSE, CLOTH, 16, 22);
    s.Ball({0, -0.060f, 0.012f}, {0.047f, 0.028f, 0.040f}, PALE, CLOTH, 12, 18);
    for (float k : {-1.0f, 1.0f})
    {
        s.Ball({k * 0.033f, -0.044f, 0.0385f}, {0.0085f, 0.0095f, 0.0060f}, INK, GLOSS, 10, 12);
        s.Ball({k * 0.030f, -0.040f, 0.0435f}, {0.0024f, 0.0024f, 0.0016f}, {255, 255, 255, 255}, SHINES, 6, 8, 0.8f);
        s.Ball({k * 0.043f, -0.060f, 0.0330f}, {0.0090f, 0.0050f, 0.0040f}, HOT, CLOTH, 8, 10);
        // Three feathery gills on each side.
        for (int i = 0; i < 3; ++i)
        {
            const float a = 0.62f - 0.52f * i, l = 0.050f - 0.004f * i;
            const Vector3 from = {k * 0.050f, -0.030f - 0.014f * i, -0.006f}, to = {from.x + k * l * cosf(a), from.y + l * sinf(a), -0.016f};
            s.Tube(from, to, 0.0080f, 0.0040f, HOT, CLOTH, 8);
            for (int j = 1; j <= 6; ++j)
            {
                const Vector3 q = Vector3Lerp(from, to, j / 6.0f);
                for (float w : {-1.0f, 1.0f}) s.Ball({q.x - k * sinf(a) * 0.007f * w, q.y + cosf(a) * 0.007f * w, q.z}, {0.0062f, 0.0062f, 0.0050f}, HOT, CLOTH, 6, 8);
            }
        }
        s.Ball({k * 0.030f, -0.108f, 0.014f}, {0.011f, 0.019f, 0.011f}, ROSE, CLOTH, 8, 10);
        s.Ball({k * 0.021f, -0.150f, 0.012f}, {0.013f, 0.016f, 0.015f}, ROSE, CLOTH, 8, 10);
    }
    for (int i = 0; i < 6; ++i)         // it smiles
    {
        auto on = [](int j) { const float x = -0.015f + 0.005f * j; return Vector3{x, -0.0625f + 14.0f * x * x, 0.0515f}; };
        s.Tube(on(i), on(i + 1), 0.0012f, 0.0012f, INK, RUBBER, 5);
    }
    s.Ball({0, -0.118f, -0.002f}, {0.033f, 0.042f, 0.029f}, ROSE, CLOTH, 14, 18);
    s.Ball({0, -0.118f, 0.010f}, {0.023f, 0.032f, 0.021f}, PALE, CLOTH, 12, 14);
    s.Ball({0, -0.148f, -0.032f}, {0.007f, 0.022f, 0.036f}, HOT, CLOTH, 10, 12);
    s.Tube({0, -0.004f, 0}, {0, 0.003f, 0}, 0.004f, 0.003f, GREY, METAL, 8);
    return s.Load();
}
} // namespace cabin
