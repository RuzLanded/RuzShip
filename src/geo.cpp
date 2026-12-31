// Solid scene geometry collected into GPU buffers (see geo.h).

#include "geo.h"
#include "raymath.h"

namespace
{
struct Buffer
{
    std::vector<float> pos, nrm;
    std::vector<unsigned char> col;
    Mesh mesh{};
    int capacity = 0;   // vertices allocated on the GPU
    size_t used = 0;    // vertices collected; the lists are only ever made longer

    void Clear() { used = 0; }
    int Count() const { return (int)used; }
    void Reserve(size_t n) { if (pos.size() < n * 3) { pos.resize(n * 3); nrm.resize(n * 3); col.resize(n * 4); } }

    void Release()
    {
        if (capacity == 0) return;
        // The CPU arrays belong to the vectors above, not to raylib.
        mesh.vertices = nullptr; mesh.normals = nullptr; mesh.colors = nullptr;
        UnloadMesh(mesh);
        mesh = Mesh{};
        capacity = 0;
    }

    void Upload(bool dynamic)
    {
        const int n = Count();
        if (n == 0) { mesh.vertexCount = 0; mesh.triangleCount = 0; return; }

        if (n > capacity)
        {
            Release();
            const int want = dynamic ? n + n / 2 : n;
            Reserve((size_t)want);
            mesh.vertexCount = want;
            mesh.triangleCount = want / 3;
            mesh.vertices = pos.data();
            mesh.normals = nrm.data();
            mesh.colors = col.data();
            UploadMesh(&mesh, dynamic);
            capacity = want;
        }
        else
        {
            UpdateMeshBuffer(mesh, 0, pos.data(), n * 3 * (int)sizeof(float), 0);
            UpdateMeshBuffer(mesh, 2, nrm.data(), n * 3 * (int)sizeof(float), 0);
            UpdateMeshBuffer(mesh, 3, col.data(), n * 4, 0);
        }
        mesh.vertexCount = n;
        mesh.triangleCount = n / 3;
        mesh.vertices = nullptr; mesh.normals = nullptr; mesh.colors = nullptr;
    }
};

Buffer g_static, g_moving, g_own;

// What moves is sent to the card for every picture. Three buffers in turn: the card may still be drawing from the last one.
struct Spare { Mesh mesh{}; int capacity = 0; } g_spare[2];
int g_turn = 0;
void NextBuffer()
{
    std::swap(g_moving.mesh, g_spare[g_turn].mesh);
    std::swap(g_moving.capacity, g_spare[g_turn].capacity);
    g_turn = 1 - g_turn;
}

// The static scenery is cut into square plots, so that what is out of view costs nothing.
struct Plot { Mesh mesh{}; BoundingBox box{}; };
std::vector<Plot> g_plots;
int g_plotTris = 0;
const float PLOT = 48.0f;

void ReleasePlots()
{
    for (Plot &p : g_plots) UnloadMesh(p.mesh);
    g_plots.clear();
}

void CutPlots(const Buffer &b)
{
    ReleasePlots();
    const int tris = b.Count() / 3;
    g_plotTris = tris;
    std::vector<std::pair<int, int>> order((size_t)tris);       // plot, triangle
    for (int t = 0; t < tris; ++t)
    {
        const float *v = &b.pos[(size_t)t * 9];
        const float x = (v[0] + v[3] + v[6]) / 3.0f, z = (v[2] + v[5] + v[8]) / 3.0f;
        order[(size_t)t] = {((int)floorf(x / PLOT) + 500) * 1000 + (int)floorf(z / PLOT) + 500, t};
    }
    std::sort(order.begin(), order.end());
    for (size_t i = 0; i < order.size();)
    {
        size_t e = i;
        while (e < order.size() && order[e].first == order[i].first) ++e;
        const int n = (int)(e - i);
        Plot p;
        p.box = {{1e9f, 1e9f, 1e9f}, {-1e9f, -1e9f, -1e9f}};
        p.mesh.vertexCount = n * 3;
        p.mesh.triangleCount = n;
        p.mesh.vertices = (float *)MemAlloc((unsigned)(n * 9 * sizeof(float)));
        p.mesh.normals = (float *)MemAlloc((unsigned)(n * 9 * sizeof(float)));
        p.mesh.colors = (unsigned char *)MemAlloc((unsigned)(n * 12));
        for (int k = 0; k < n; ++k)
        {
            const size_t t = (size_t)order[i + (size_t)k].second;
            std::copy_n(&b.pos[t * 9], 9, p.mesh.vertices + k * 9);
            std::copy_n(&b.nrm[t * 9], 9, p.mesh.normals + k * 9);
            std::copy_n(&b.col[t * 12], 12, p.mesh.colors + k * 12);
            for (int c = 0; c < 3; ++c)
            {
                const Vector3 q = {b.pos[t * 9 + (size_t)c * 3], b.pos[t * 9 + (size_t)c * 3 + 1], b.pos[t * 9 + (size_t)c * 3 + 2]};
                p.box.min = Vector3Min(p.box.min, q);
                p.box.max = Vector3Max(p.box.max, q);
            }
        }
        UploadMesh(&p.mesh, false);
        MemFree(p.mesh.vertices); MemFree(p.mesh.normals); MemFree(p.mesh.colors);
        p.mesh.vertices = nullptr; p.mesh.normals = nullptr; p.mesh.colors = nullptr;
        g_plots.push_back(p);
        i = e;
    }
}

// Outside one side of the view with all its corners?
bool OutOfView(const BoundingBox &b, const Matrix &m)
{
    int out[6] = {0, 0, 0, 0, 0, 0};
    for (int i = 0; i < 8; ++i)
    {
        const float x = (i & 1) ? b.max.x : b.min.x, y = (i & 2) ? b.max.y : b.min.y, z = (i & 4) ? b.max.z : b.min.z;
        const float cx = m.m0 * x + m.m4 * y + m.m8 * z + m.m12, cy = m.m1 * x + m.m5 * y + m.m9 * z + m.m13,
                    cz = m.m2 * x + m.m6 * y + m.m10 * z + m.m14, cw = m.m3 * x + m.m7 * y + m.m11 * z + m.m15;
        out[0] += cx < -cw; out[1] += cx > cw; out[2] += cy < -cw; out[3] += cy > cw; out[4] += cz < -cw; out[5] += cz > cw;
    }
    for (int k : out) if (k == 8) return true;
    return false;
}
Buffer *g_target = nullptr;
bool g_isMoving = false;
float g_glow = 0.0f;
int g_skin = 0;

// Skip whatever does not belong to the buffer being filled right now.
bool Wanted()
{
    return g_target == &g_own || (g_target && (g_target == &g_moving) == g_isMoving);
}

struct Emitter
{
    Matrix m;
    unsigned char c[4];

    explicit Emitter(Color col) : m(rlGetMatrixTransform())
    {
        c[0] = col.r; c[1] = col.g; c[2] = col.b;
        c[3] = g_skin > 0 ? (unsigned char)(255 - g_skin) : (unsigned char)(255.0f * (1.0f - g_glow));   // alpha stores the glow or the skin
    }

    void V(Vector3 p, Vector3 n)
    {
        Buffer &b = *g_target;
        const size_t i = b.used;
        if ((i + 1) * 3 > b.pos.size()) b.Reserve(std::max<size_t>(i * 2, 8192));
        ++b.used;
        p = Vector3Transform(p, m);
        float *q = b.pos.data() + i * 3, *r = b.nrm.data() + i * 3;
        q[0] = p.x; q[1] = p.y; q[2] = p.z;
        r[0] = m.m0 * n.x + m.m4 * n.y + m.m8 * n.z;
        r[1] = m.m1 * n.x + m.m5 * n.y + m.m9 * n.z;
        r[2] = m.m2 * n.x + m.m6 * n.y + m.m10 * n.z;
        std::copy_n(c, 4, b.col.data() + i * 4);
    }
};
} // namespace

namespace geo
{
static Buffer *g_before = nullptr;
void BeginOwn() { g_own.Clear(); g_before = g_target; g_target = &g_own; }
Mesh EndOwn()
{
    g_target = g_before;
    g_own.Upload(false);
    const Mesh m = g_own.mesh;
    g_own = Buffer{};               // the graphics card has it now
    return m;
}

void BeginStatic() { g_static.Clear(); g_target = &g_static; }
void EndStatic()
{
    CutPlots(g_static);
    g_static = Buffer{};
    g_target = nullptr;
}

void BeginFrame() { g_moving.Clear(); g_target = &g_moving; }
void EndFrame() { NextBuffer(); g_moving.Upload(true); g_target = nullptr; }

void Unload() { ReleasePlots(); for (int i = 0; i < 3; ++i) { g_moving.Release(); if (i < 2) NextBuffer(); } }

Moving::Moving() : prev(g_isMoving) { g_isMoving = true; }
Moving::~Moving() { g_isMoving = prev; }

Glowing::Glowing(float amount) : prev(g_glow) { g_glow = std::max(0.0f, std::min(amount, 1.0f)); }
Glowing::~Glowing() { g_glow = prev; }

Surface::Surface(int skin) : prev(g_skin) { g_skin = skin; }
Surface::~Surface() { g_skin = prev; }

bool Collecting() { return Wanted(); }
bool OutOfView(const BoundingBox &b, const Matrix &m) { return ::OutOfView(b, m); }
int StaticTriangles() { return g_plotTris; }

void Prism(const Vector2 *s, int n, float z0, float z1, Color col)
{
    if (!Wanted()) return;
    Emitter e(col);
    for (int i = 0; i < n; ++i)
    {
        const Vector2 a = s[i], b = s[(i + 1) % n];
        const float dx = b.x - a.x, dy = b.y - a.y, len = sqrtf(dx * dx + dy * dy);
        if (len < 1e-6f) continue;
        const Vector3 N = {dy / len, -dx / len, 0.0f};
        const Vector3 q[4] = {{a.x, a.y, z1}, {b.x, b.y, z1}, {b.x, b.y, z0}, {a.x, a.y, z0}};
        for (int k : {0, 2, 1, 0, 3, 2}) e.V(q[k], N);
    }
    for (int i = 1; i + 1 < n; ++i)
    {
        e.V({s[0].x, s[0].y, z1}, {0, 0, 1}); e.V({s[i].x, s[i].y, z1}, {0, 0, 1}); e.V({s[i + 1].x, s[i + 1].y, z1}, {0, 0, 1});
        e.V({s[0].x, s[0].y, z0}, {0, 0, -1}); e.V({s[i + 1].x, s[i + 1].y, z0}, {0, 0, -1}); e.V({s[i].x, s[i].y, z0}, {0, 0, -1});
    }
}

void Lathe(Vector3 o, const Vector2 *rim, int n, int sides, Color col, bool inside)
{
    if (!Wanted()) return;
    Emitter e(col);
    // Smooth normals along the outline.
    std::vector<Vector2> nr((size_t)n);
    for (int i = 0; i < n; ++i)
    {
        const Vector2 a = rim[std::max(i - 1, 0)], b = rim[std::min(i + 1, n - 1)];
        const float dx = b.x - a.x, dy = b.y - a.y, len = std::max(sqrtf(dx * dx + dy * dy), 1e-6f);
        nr[(size_t)i] = {dy / len, -dx / len};
    }
    auto P = [&](int i, int j) { const float a = 2.0f * MY_PI * j / sides; return Vector3{o.x + rim[i].x * cosf(a), o.y + rim[i].y, o.z + rim[i].x * sinf(a)}; };
    auto M = [&](int i, int j) { const float a = 2.0f * MY_PI * j / sides, s = inside ? -1.0f : 1.0f; return Vector3{s * nr[(size_t)i].x * cosf(a), s * nr[(size_t)i].y, s * nr[(size_t)i].x * sinf(a)}; };
    for (int i = 0; i + 1 < n; ++i)
        for (int j = 0; j < sides; ++j)
        {
            const Vector3 a = P(i, j), b = P(i + 1, j), c = P(i + 1, j + 1), d = P(i, j + 1);
            const Vector3 na = M(i, j), nb = M(i + 1, j), nc = M(i + 1, j + 1), nd = M(i, j + 1);
            if (!inside) { e.V(a, na); e.V(b, nb); e.V(c, nc); e.V(a, na); e.V(c, nc); e.V(d, nd); }
            else { e.V(a, na); e.V(c, nc); e.V(b, nb); e.V(a, na); e.V(d, nd); e.V(c, nc); }
        }
}

void Triangle(const Vector3 p[3], const Vector3 n[3], const Color c[3])
{
    if (!Wanted()) return;
    for (int i = 0; i < 3; ++i)
    {
        Emitter e(c[i]);
        e.V(p[i], n[i]);
    }
}

void Cube(Vector3 c, float w, float h, float l, Color col)
{
    if (!Wanted()) return;
    Emitter e(col);
    const Vector3 half = {w * 0.5f, h * 0.5f, l * 0.5f};

    // For each face: normal axis, and the two axes spanning it.
    for (int axis = 0; axis < 3; ++axis)
        for (int sgn = -1; sgn <= 1; sgn += 2)
        {
            float n[3] = {0, 0, 0};
            n[axis] = (float)sgn;
            const int u = (axis + 1) % 3, v = (axis + 2) % 3;
            auto corner = [&](int su, int sv)
            {
                float p[3];
                p[axis] = (float)sgn; p[u] = (float)su; p[v] = (float)sv;
                return Vector3{c.x + p[0] * half.x, c.y + p[1] * half.y, c.z + p[2] * half.z};
            };
            const Vector3 N = {n[0], n[1], n[2]};
            Vector3 q[4] = {corner(-1, -1), corner(1, -1), corner(1, 1), corner(-1, 1)};
            if (sgn < 0) std::swap(q[1], q[3]);   // keep the winding outward
            e.V(q[0], N); e.V(q[1], N); e.V(q[2], N);
            e.V(q[0], N); e.V(q[2], N); e.V(q[3], N);
        }
}

void Beam(Vector3 a, Vector3 b, float w, float h, Color col)
{
    if (!Wanted()) return;
    Vector3 A = Vector3Subtract(b, a);
    const float len = Vector3Length(A);
    if (len < 1e-5f) return;
    A = Vector3Scale(A, 1.0f / len);
    const Vector3 ref = (fabsf(A.y) < 0.95f) ? Vector3{0, 1, 0} : Vector3{0, 0, 1};
    const Vector3 S = Vector3Normalize(Vector3CrossProduct(ref, A)), U = Vector3CrossProduct(A, S);
    const Vector3 mid = Vector3Scale(Vector3Add(a, b), 0.5f);
    const Vector3 ax[3] = {Vector3Scale(S, w * 0.5f), Vector3Scale(U, h * 0.5f), Vector3Scale(A, len * 0.5f)};
    const Vector3 nr[3] = {S, U, A};

    Emitter e(col);
    for (int k = 0; k < 3; ++k)
        for (int sgn = -1; sgn <= 1; sgn += 2)
        {
            const Vector3 u = ax[(k + 1) % 3], v = ax[(k + 2) % 3];
            auto corner = [&](float su, float sv)
            {
                return Vector3Add(Vector3Add(mid, Vector3Scale(ax[k], (float)sgn)),
                                  Vector3Add(Vector3Scale(u, su), Vector3Scale(v, sv)));
            };
            const Vector3 n = Vector3Scale(nr[k], (float)sgn);
            Vector3 q[4] = {corner(-1, -1), corner(1, -1), corner(1, 1), corner(-1, 1)};
            if (sgn < 0) std::swap(q[1], q[3]);
            e.V(q[0], n); e.V(q[1], n); e.V(q[2], n);
            e.V(q[0], n); e.V(q[2], n); e.V(q[3], n);
        }
}

void CylinderEx(Vector3 a, Vector3 b, float ra, float rb, int sides, Color col)
{
    if (!Wanted()) return;
    Vector3 axis = Vector3Subtract(b, a);
    const float len = Vector3Length(axis);
    if (len < 1e-5f) return;
    axis = Vector3Scale(axis, 1.0f / len);
    sides = std::max(sides, 3);

    Emitter e(col);
    const Vector3 ref = (fabsf(axis.y) < 0.95f) ? Vector3{0, 1, 0} : Vector3{1, 0, 0};
    const Vector3 u = Vector3Normalize(Vector3CrossProduct(ref, axis));
    const Vector3 v = Vector3CrossProduct(axis, u);
    const float slope = (ra - rb) / len;

    auto dir = [&](int i)
    {
        const float t = 2.0f * MY_PI * (float)i / (float)sides;
        return Vector3Add(Vector3Scale(u, cosf(t)), Vector3Scale(v, sinf(t)));
    };
    auto nrm = [&](Vector3 d) { return Vector3Normalize(Vector3Add(d, Vector3Scale(axis, slope))); };

    Vector3 d0 = dir(0), n0 = nrm(d0);
    for (int i = 0; i < sides; ++i)
    {
        const Vector3 d1 = dir(i + 1), n1 = nrm(d1);
        const Vector3 a0 = Vector3Add(a, Vector3Scale(d0, ra)), a1 = Vector3Add(a, Vector3Scale(d1, ra));
        const Vector3 b0 = Vector3Add(b, Vector3Scale(d0, rb)), b1 = Vector3Add(b, Vector3Scale(d1, rb));

        if (ra > 0.0f) { e.V(a0, n0); e.V(a1, n1); e.V(b1, n1); }
        if (rb > 0.0f) { e.V(a0, n0); e.V(b1, n1); e.V(b0, n0); }
        if (ra > 0.0f)
        {
            const Vector3 n = Vector3Negate(axis);
            e.V(a, n); e.V(a1, n); e.V(a0, n);
        }
        if (rb > 0.0f) { e.V(b, axis); e.V(b0, axis); e.V(b1, axis); }
        d0 = d1; n0 = n1;
    }
}

void Cylinder(Vector3 base, float rTop, float rBottom, float h, int slices, Color c)
{
    CylinderEx(base, {base.x, base.y + h, base.z}, rBottom, rTop, slices, c);
}

void SphereEx(Vector3 c, float r, int rings, int slices, Color col)
{
    if (!Wanted()) return;
    Emitter e(col);
    static std::vector<Vector2> down, round;        // cosine and sine of every ring and slice
    down.resize((size_t)rings + 1); round.resize((size_t)slices + 1);
    for (int i = 0; i <= rings; ++i) { const float th = MY_PI * (float)i / (float)rings; down[(size_t)i] = {cosf(th), sinf(th)}; }
    for (int j = 0; j <= slices; ++j) { const float ph = 2.0f * MY_PI * (float)j / (float)slices; round[(size_t)j] = {cosf(ph), sinf(ph)}; }
    auto dir = [&](int i, int j) { const Vector2 a = down[(size_t)i], b = round[(size_t)j]; return Vector3{a.y * b.x, a.x, a.y * b.y}; };
    auto at = [&](Vector3 d) { return Vector3Add(c, Vector3Scale(d, r)); };

    for (int i = 0; i < rings; ++i)
        for (int j = 0; j < slices; ++j)
        {
            const Vector3 p00 = dir(i, j), p01 = dir(i, j + 1), p10 = dir(i + 1, j), p11 = dir(i + 1, j + 1);
            if (i > 0) { e.V(at(p00), p00); e.V(at(p01), p01); e.V(at(p11), p11); }
            if (i < rings - 1) { e.V(at(p00), p00); e.V(at(p11), p11); e.V(at(p10), p10); }
        }
}

void Sphere(Vector3 c, float r, Color col)
{
    const int k = (r < 0.35f) ? 8 : 14;
    SphereEx(c, r, k, k, col);
}

void DrawStaticMesh(Material &m, Matrix xf)
{
    const Matrix view = MatrixMultiply(MatrixMultiply(xf, rlGetMatrixModelview()), rlGetMatrixProjection());
    // All plots share one material and one place: the first sets the shader up, the others only bring their triangles.
    bool ready = false;
    for (const Plot &p : g_plots)
    {
        if (OutOfView(p.box, view)) continue;
        if (ready) { rlEnableVertexArray(p.mesh.vaoId); rlDrawVertexArray(0, p.mesh.vertexCount); continue; }
        DrawMesh(p.mesh, m, xf);
        ready = true;
        rlEnableShader(m.shader.id);
        rlActiveTextureSlot(0);
        rlEnableTexture(m.maps[MATERIAL_MAP_DIFFUSE].texture.id);
    }
    if (!ready) return;
    rlDisableVertexArray();
    rlDisableTexture();
    rlDisableShader();
}
void DrawMovingMesh(Material &m, Matrix xf) { if (g_moving.mesh.vertexCount > 0) DrawMesh(g_moving.mesh, m, xf); }
}
