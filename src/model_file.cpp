// Reads the packed models (see model_file.h).

#include "model_file.h"
#include "renderer.h"
#include "raymath.h"
#include "rlgl.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <cstdlib>

namespace
{
// Never past the end: a file that was cut short must not take the game with it.
struct Reader
{
    const unsigned char *at, *end;
    bool ok = true;
    const unsigned char *Take(size_t n)
    {
        if (!ok || (size_t)(end - at) < n) { ok = false; return nullptr; }
        const unsigned char *p = at;
        at += n;
        return p;
    }
    template <class T> T Get()
    {
        T v{};
        if (const unsigned char *p = Take(sizeof(T))) memcpy(&v, p, sizeof(T));
        return v;
    }
};
const uint32_t MOST_RAW = 200u << 20;
}

bool LoadPacked(const char *file, PackedModel &out, int most)
{
    out = PackedModel{};
    int size = 0;
    unsigned char *data = FileExists(file) ? LoadFileData(file, &size) : nullptr;
    if (!data) return false;
    uint32_t raw = 0;
    if (size > 8) memcpy(&raw, data + 4, 4);
    int got = 0;
    unsigned char *plain = size > 8 && !memcmp(data, "VEH2", 4) && raw > 8 && raw < MOST_RAW ? DecompressData(data + 8, size - 8, &got) : nullptr;
    UnloadFileData(data);
    if (!plain) return false;
    Reader r{plain, plain + got};
    r.ok = (uint32_t)got == raw;
    const uint32_t joints = r.Get<uint32_t>();
    if (joints > 64) r.ok = false;
    for (uint32_t i = 0; r.ok && i < joints; ++i) out.joints.push_back(r.Get<PackedJoint>());
    const uint32_t parts = r.Get<uint32_t>();
    for (uint32_t i = 0; r.ok && i < parts; ++i)
    {
        PackedPart p;
        p.lod = r.Get<uint8_t>(); p.paint = r.Get<uint8_t>(); p.joint = r.Get<int8_t>(); p.engines = r.Get<uint8_t>(); p.band = r.Get<uint8_t>(); r.Take(3);
        const uint32_t nv = r.Get<uint32_t>(), ni = r.Get<uint32_t>();
        const Vector3 low = r.Get<Vector3>(), span = r.Get<Vector3>();
        if (nv == 0 || nv > 65536 || ni == 0 || ni % 3 != 0 || ni > 3000000 || p.paint >= PP_COUNT || p.lod > 2 || p.joint < -1 || p.joint >= most) { r.ok = false; break; }
        const unsigned char *pos = r.Take(6u * nv), *nrm = r.Take(3u * nv), *col = r.Take(4u * nv), *idx = r.Take(2u * ni);
        if (!r.ok) break;
        Mesh &m = p.mesh;
        m.vertexCount = (int)nv; m.triangleCount = (int)ni / 3;
        m.vertices = (float *)MemAlloc(nv * 12); m.normals = (float *)MemAlloc(nv * 12);
        m.colors = (unsigned char *)MemAlloc(nv * 4); m.indices = (unsigned short *)MemAlloc(ni * 2);
        for (uint32_t k = 0; k < nv; ++k)
        {
            uint16_t q[3];
            memcpy(q, pos + 6 * k, 6);
            m.vertices[3 * k] = low.x + span.x * q[0] / 65535.0f; m.vertices[3 * k + 1] = low.y + span.y * q[1] / 65535.0f; m.vertices[3 * k + 2] = low.z + span.z * q[2] / 65535.0f;
            for (int a = 0; a < 3; ++a) m.normals[3 * k + a] = (float)(signed char)nrm[3 * k + a] / 127.0f;
        }
        memcpy(m.colors, col, 4u * nv);
        memcpy(m.indices, idx, 2u * ni);
        for (uint32_t k = 0; k < ni; ++k) if (m.indices[k] >= nv) { r.ok = false; break; }
        p.low = low; p.high = {low.x + span.x, low.y + span.y, low.z + span.z};
        if (r.ok) UploadMesh(&m, false);
        MemFree(m.vertices); MemFree(m.normals); MemFree(m.colors);
        m.vertices = m.normals = nullptr; m.colors = nullptr;
        if (!r.ok) { MemFree(m.indices); break; }
        out.parts.push_back(p);
    }
    MemFree(plain);
    if (!r.ok || out.parts.empty()) { UnloadPacked(out); return false; }
    std::stable_sort(out.parts.begin(), out.parts.end(), [](const PackedPart &a, const PackedPart &b) { return a.paint < b.paint; });      // fewer changes of the paint
    for (int i = 0; i < (int)out.parts.size(); ++i)
    {
        const PackedPart &p = out.parts[i];
        PackedGroup *g = nullptr;
        for (PackedGroup &q : out.groups) if (q.joint == p.joint && (p.joint >= 0 || q.band == p.band)) g = &q;
        if (!g) { out.groups.push_back({p.joint, p.band, p.low, p.high, {}}); g = &out.groups.back(); }
        g->low = Vector3Min(g->low, p.low); g->high = Vector3Max(g->high, p.high);
        g->parts[p.lod].push_back(i);
    }
    return true;
}

void UnloadPacked(PackedModel &m)
{
    for (PackedPart &p : m.parts) UnloadMesh(p.mesh);
    m = PackedModel{};
}

void DrawPacked(const PackedModel &m, const Matrix &place, const Matrix *joints, int kind, float fade, void (*dress)(const PackedPart &, SurfaceLook &, const void *), const void *with, float finer)
{
    const Matrix outer = rlGetMatrixTransform();
    for (const PackedGroup &g : m.groups)
    {
        const Matrix own = g.joint >= 0 && joints ? MatrixMultiply(joints[g.joint], place) : place, all = MatrixMultiply(own, outer);
        const Vector3 c = Vector3Transform(Vector3Scale(Vector3Add(g.low, g.high), 0.5f), all);
        float dense = 0.0f;
        if (!render::Sees(c, 0.5f * Vector3Distance(g.low, g.high), dense)) continue;
        dense *= finer;
        const int lod = dense > 44.0f ? 0 : dense > 11.0f ? 1 : 2;
        for (int i : g.parts[lod])
        {
            SurfaceLook k;
            dress(m.parts[i], k, with);
            DrawMesh(m.parts[i].mesh, render::Solid((SolidKind)kind, k, fade), own);
        }
    }
}