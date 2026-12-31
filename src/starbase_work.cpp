// What works at Starbase: the transporter with the next ship, the arms of pad 1, the crane in the yard,
// the bridge cranes and doors of the Mega Bays, tankers, forklift, cars, barriers, the countdown clock and
// the engine tests. Where everything is comes from site_ops.cpp.
//
// Whatever keeps its shape is one mesh, made once and only moved about, so that all of this costs less than
// the few cars that used to be built anew for every picture.

#include "starbase.h"
#include "starbase_parts.h"
#include "site.h"
#include "site_ops.h"
#include "renderer.h"
#include "simulation.h"
#include "geo.h"

namespace
{
using namespace parts;

const int CARS = 9;
enum Shape { S_MOVER, S_CRANE, S_RING, S_TANKER, S_DOOR, S_BRIDGE, S_TROLLEY, S_BARRIER, S_FORKLIFT, S_ENGINE, S_CAR, SHAPES = S_CAR + CARS };
const float ROUND[S_CAR + 1] = {3.2f, 29.0f, 1.8f, 2.8f, 9.6f, 8.0f, 1.2f, 1.2f, 1.0f, 0.8f, 2.8f};       // how far each reaches from its origin

Mesh g_mesh[SHAPES];
bool g_ready = false;
struct Item { int shape; Matrix m; };
std::vector<Item> g_items;

// The bays, as starbase.cpp builds them.
const float BAY_X[2] = {-10.0f, 10.0f}, BAY_Z = -92.0f, BAY_F = 9.0f, BAY_H = 25.5f, DOOR_W = 9.4f, DOOR_H = 21.0f;

void Forklift()
{
    {
        geo::Surface skin(geo::PAINT_SKIN);
        Slab(-0.42f, 0.18f, 0.10f, 0.34f, -0.20f, 0.20f, {226, 142, 28, 255});
        Slab(-0.44f, -0.26f, 0.14f, 0.40f, -0.19f, 0.19f, {52, 56, 62, 255});
    }
    for (float x : {-0.28f, 0.10f}) for (int s = -1; s <= 1; s += 2) Wheel(x, 0.09f, s * 0.20f, 0.09f, 0.07f);
    for (float x : {-0.24f, 0.14f}) for (int s = -1; s <= 1; s += 2) Bar({x, 0.34f, s * 0.17f}, {x * 0.9f, 0.74f, s * 0.16f}, 0.03f, DARK_WALL);
    Slab(-0.26f, 0.16f, 0.74f, 0.77f, -0.19f, 0.19f, DARK_WALL);
    for (int s = -1; s <= 1; s += 2) { Slab(0.21f, 0.26f, 0.05f, 0.95f, s * 0.12f - 0.025f, s * 0.12f + 0.025f, STEEL_DK); Slab(0.26f, 0.72f, 0.06f, 0.085f, s * 0.09f - 0.03f, s * 0.09f + 0.03f, STEEL_DK); }
    DrawCube({-0.12f, 0.46f, 0}, 0.12f, 0.24f, 0.13f, {232, 116, 34, 255});        // the driver
    DrawSphereEx({-0.12f, 0.63f, 0}, 0.05f, 5, 7, {240, 240, 236, 255});
}

void Bake()
{
    if (g_ready) return;
    g_ready = true;
    rlPushMatrix(); rlLoadIdentity();
    for (int i = 0; i < SHAPES; ++i)
    {
        geo::BeginOwn();
        switch (i)
        {
            case S_MOVER: Transporter(4.4f, 2.2f); { At on(0, 0.38f, 0); Stand(0.62f, STEEL_DK); } break;
            case S_CRANE: CraneBody(ops::CRANE_BOOM, ops::CRANE_ANGLE, CRANE_RED); break;
            case S_RING: RingPiece(); break;
            case S_TANKER: Truck(true, {214, 216, 218, 255}, 3u); break;
            case S_DOOR: { geo::Surface skin(geo::CLADDING); Slab(-DOOR_W * 0.5f + 0.2f, DOOR_W * 0.5f - 0.2f, 0.0f, 1.0f, -0.06f, 0.06f, {126, 134, 143, 255}); break; }
            case S_BRIDGE:
                for (int s = -1; s <= 1; s += 2)
                {
                    Slab(-6.8f, 6.8f, 0.0f, 0.65f, s * 0.45f - 0.13f, s * 0.45f + 0.13f, YELLOW_P);
                    Slab(s * 6.6f - 0.18f, s * 6.6f + 0.18f, 0.02f, 0.40f, -0.95f, 0.95f, STEEL_DK);
                }
                break;
            case S_TROLLEY: DrawCube({0, 0.18f, 0}, 1.5f, 0.36f, 1.2f, STEEL_DK); DrawCylinderEx({-0.4f, 0.20f, 0}, {0.4f, 0.20f, 0}, 0.26f, 0.26f, 12, STEEL_MD); break;
            case S_BARRIER: for (int k = 0; k < 8; ++k) Slab(k * 0.125f, (k + 1) * 0.125f, -0.03f, 0.03f, -0.025f, 0.025f, k & 1 ? Color{232, 232, 230, 255} : Color{200, 34, 28, 255}); break;
            case S_FORKLIFT: Forklift(); break;
            case S_ENGINE: SpareEngine(); break;
            default:
            {
                const int c = i - S_CAR;
                if (c % 4 == 3) Truck(false, {214, 216, 218, 255}, (unsigned)c);
                else Car(c % 3, CarPaint((unsigned)c * 11u + 5u));
            }
        }
        g_mesh[i] = geo::EndOwn();
    }
    rlPopMatrix();
}

Matrix Stands(Vector3 p, float yaw) { return MatrixMultiply(MatrixRotateY(yaw * DEG2RAD), MatrixTranslate(p.x, p.y, p.z)); }
void Put(int shape, Vector3 p, float yaw) { g_items.push_back({shape, Stands(p, yaw)}); }

// A bridge crane carries a set of rings from one corner of the hall to another, round the booster in the middle.
struct Bridge { float z, x, hook; bool load; float ringX, ringZ; };
Bridge BridgeAt(float t)
{
    const float A[2] = {4.3f, 5.6f}, B[2] = {-4.3f, -5.4f}, high = 18.0f + 1.7f, low = 0.18f + ops::RING_H + 0.75f;
    const float LEG[7] = {9.0f, 9.0f, 9.0f, 8.0f, 9.0f, 9.0f, 3.0f};        // down, up, along, across, down, up, wait
    const float round = 56.0f;
    float u = fmodf(t, 2.0f * round);
    const bool back = u >= round;
    if (back) u -= round;
    const float *from = back ? B : A, *to = back ? A : B;
    int leg = 0;
    while (leg < 6 && u > LEG[leg]) u -= LEG[leg++];
    const float k = Smooth01(u / LEG[leg]);
    Bridge b = {from[1], from[0], high, false, from[0], from[1]};
    switch (leg)
    {
        case 0: b.hook = LerpF(high, low, k); break;
        case 1: b.hook = LerpF(low, high, k); b.load = true; break;
        case 2: b.z = LerpF(from[1], to[1], k); b.load = true; break;
        case 3: b.z = to[1]; b.x = LerpF(from[0], to[0], k); b.load = true; break;
        case 4: b.z = to[1]; b.x = to[0]; b.hook = LerpF(high, low, k); b.load = true; break;
        case 5: b.hook = LerpF(low, high, k); break;
        default: break;
    }
    if (leg >= 5) { b.z = b.ringZ = to[1]; b.x = b.ringX = to[0]; }
    return b;
}

// The next ship and its hall, the yard, the tank farm, the roads.
void Arrange(float t, float alarm, float start)
{
    const ops::Day &d = ops::Now();
    g_items.clear();
    Put(S_MOVER, d.mover.pos, d.mover.yaw);
    Put(S_CRANE, {ops::CRANE_AT.x, G, ops::CRANE_AT.y}, d.craneYaw);
    const Vector2 spot[2] = {ops::CraneSpot(ops::CRANE_A), ops::CraneSpot(ops::CRANE_B)};
    for (int s = 0; s < 2; ++s) for (int k = 0; k < d.rings[s]; ++k) Put(S_RING, {spot[s].x, G + 0.18f + k * ops::RING_H, spot[s].y}, 20.0f * k);
    if (d.craneLoad) { const Vector2 p = ops::CraneSpot(d.craneYaw); Put(S_RING, {p.x, G + d.hook - 1.35f - ops::RING_H, p.y}, d.craneYaw); }
    if (d.tanker) Put(S_TANKER, d.truck.pos, d.truck.yaw);
    for (int b = 0; b < 2; ++b)
    {
        const float low = DOOR_H * d.door[b], part = (DOOR_H - low) / 3.0f;
        for (int k = 0; k < 3 && part > 0.05f; ++k)
            g_items.push_back({S_DOOR, MatrixMultiply(MatrixScale(1.0f, part - 0.03f, 1.0f), MatrixTranslate(BAY_X[b], G + low + k * part, BAY_Z + BAY_F - 0.56f + k * 0.14f))});
        const Bridge c = BridgeAt(d.bridge + 31.0f * b);
        const float z = b ? 0.3f * c.z - 5.0f : c.z, x = b ? 0.5f * c.x : c.x;                              // over the ships it only looks after its rope
        Put(S_BRIDGE, {BAY_X[b], G + BAY_H - 2.7f, BAY_Z + z}, 0.0f);
        Put(S_TROLLEY, {BAY_X[b] + x, G + BAY_H - 2.05f, BAY_Z + z}, 0.0f);
        if (!b) Put(S_RING, {BAY_X[0] + (c.load ? c.x : c.ringX), G + (c.load ? c.hook - 0.75f - ops::RING_H : 0.18f), BAY_Z + (c.load ? c.z : c.ringZ)}, 0.0f);
    }
    // Barriers: post, direction, length.
    const float way[3][4] = {{-79.5f, -46.1f, -90.0f, 3.9f}, {-45.3f, 24.8f, 0.0f, 3.6f}, {-76.0f, 32.0f, -90.0f, 3.9f}};
    for (int i = 0; i < 3; ++i)
        g_items.push_back({S_BARRIER, MatrixMultiply(MatrixMultiply(MatrixMultiply(MatrixScale(way[i][3], 1.0f, 1.0f), MatrixRotateZ(1.40f * Smooth01(d.gate[i]))), MatrixRotateY(way[i][2] * DEG2RAD)), MatrixTranslate(way[i][0], G + 0.36f, way[i][1]))});
    // The forklift: an engine out to the yard, and back for the next one.
    {
        const float len = ops::Length(2), u = fmodf(d.lift, 64.0f), s = u < 28.0f ? Smooth01(u / 28.0f) * len : (u < 34.0f ? len : (u < 62.0f ? (1.0f - Smooth01((u - 34.0f) / 28.0f)) * len : 0.0f));
        const ops::Pose p = ops::OnRoad(2, s);
        Put(S_FORKLIFT, p.pos, p.yaw);
        if (u < 31.0f) { const float a = p.yaw * DEG2RAD; Put(S_ENGINE, {p.pos.x + 0.52f * cosf(a), G + 0.09f, p.pos.z - 0.52f * sinf(a)}, p.yaw); }
    }
    // Out and back along the highway and the beach road. alarm = seconds since the countdown began: whoever is on
    // the road steps on it, nobody new comes.
    for (int i = 0; i < CARS; ++i)
    {
        const bool back = i & 1;
        const float A = 180.0f, B = 140.0f;
        const float pace = 2.3f + 0.7f * Hash01(i * 7u + 5u);
        float u = fmodf(Hash01(i * 7u + 3u) * (A + B) + (alarm < 0.0f ? t : start) * pace, A + B);
        if (alarm >= 0.0f) { u += alarm * pace * (1.0f + 1.8f * Smooth01(alarm / 3.0f)); if (u > A + B) continue; }
        const float s = back ? A + B - u : u, lane = back ? -0.8f : 0.8f;
        float x, z, yaw;
        if (s < A) { x = site::HIGHWAY_X - lane; z = -146.0f + s; yaw = back ? 90.0f : -90.0f; }
        else { x = site::HIGHWAY_X + (s - A); z = site::BEACH_ROAD_Z + lane; yaw = back ? 180.0f : 0.0f; }
        if (fabsf(s - A) < 1.5f) yaw = back ? 135.0f : -45.0f;
        Put(S_CAR + i, {x, G, z}, yaw);
    }
}

// ------------------------------------------------------------------ the countdown clock by the stands
void Digit(int n, float x, float y, float h, Color c)
{
    static const unsigned char LIT[10] = {0x3f, 0x06, 0x5b, 0x4f, 0x66, 0x6d, 0x7d, 0x07, 0x7f, 0x6f};
    const float w = 0.52f * h, t = 0.10f * h;
    const float seg[7][4] = {{0, h, 1, 0}, {w, 0.75f * h, 0, 0}, {w, 0.25f * h, 0, 0}, {0, 0, 1, 0}, {0, 0.25f * h, 0, 0}, {0, 0.75f * h, 0, 0}, {0, 0.5f * h, 1, 0}};
    for (int i = 0; i < 7; ++i)
        if ((LIT[n] >> i) & 1) DrawCube({x + (seg[i][2] > 0.0f ? 0.5f * w : seg[i][0]), y + seg[i][1], 0.0f}, seg[i][2] > 0.0f ? w - t : t, seg[i][2] > 0.0f ? t : 0.42f * h, 0.04f, c);
}
void Clock(float alarm)
{
    At at(ops::CLOCK.x, G + 1.02f, ops::CLOCK.y + 0.14f);
    geo::Glowing on(1.0f);
    const float left = alarm < 0.0f ? COUNTDOWN : fabsf(COUNTDOWN - alarm);
    const bool past = alarm >= COUNTDOWN;
    const int s = std::min((int)(past ? left : ceilf(left)), 5999);
    const Color amber = {255, 176, 40, 255};
    float x = -1.62f;
    DrawCube({x + 0.16f, 0.72f, 0}, 0.32f, 0.07f, 0.04f, amber); DrawCube({x + 0.16f, 0.36f, 0}, 0.07f, 0.66f, 0.04f, amber);       // T
    DrawCube({x + 0.62f, 0.36f, 0}, 0.24f, 0.07f, 0.04f, amber);
    if (past) DrawCube({x + 0.62f, 0.36f, 0}, 0.07f, 0.24f, 0.04f, amber);
    x += 0.98f;
    const int d[4] = {s / 600, s / 60 % 10, s % 60 / 10, s % 10};
    for (int i = 0; i < 4; ++i) { Digit(d[i], x, 0.0f, 0.72f, amber); x += i == 1 ? 0.74f : 0.55f; if (i == 1) for (float y : {0.22f, 0.50f}) DrawCube({x - 0.20f, y, 0}, 0.07f, 0.07f, 0.04f, amber); }
}

// Dips and rises like somebody who works up there.
float Busy(float t, float period, float low, float high)
{
    const float u = fmodf(t, period) / period;
    return LerpF(low, high, Smooth01(u / 0.12f) * Smooth01((0.88f - u) / 0.12f));
}
} // namespace

void DrawWork(int planet, float time, const CrewScene &crew)
{
    (void)planet;
    geo::Moving moving;
    if (!geo::Collecting()) return;
    Arrange(time, crew.alarm, AlarmStart(crew));
    const ops::Day &d = ops::Now();
    {
        const Vector2 p = ops::CraneSpot(d.craneYaw);
        At at(p.x, G, p.y, d.craneYaw);
        CraneHook(1.0f + ops::CRANE_BOOM * sinf(ops::CRANE_ANGLE), d.hook - 0.35f);
        if (d.craneLoad) Slings(d.hook - 1.35f, d.hook - 0.35f);
    }
    for (int b = 0; b < 2; ++b)
    {
        const Bridge c = BridgeAt(d.bridge + 31.0f * b);
        const float z = b ? 0.3f * c.z - 5.0f : c.z, x = b ? 0.5f * c.x : c.x, hook = b ? 20.4f : c.hook;
        At at(BAY_X[b] + x, G, BAY_Z + z);
        CraneHook(BAY_H - 2.2f, hook);
        if (!b && c.load) Slings(c.hook - 0.75f, c.hook + 0.1f);
    }
    if (d.hose > 0.02f)         // from the back of the tanker to the wall of the farm
    {
        const Vector3 a = {d.truck.pos.x - 1.9f, G + 0.45f, d.truck.pos.z + 0.2f}, b = {a.x - 0.5f, G + 0.62f, -38.85f};
        for (int i = 0; i < 8; ++i)
        {
            const float u0 = d.hose * i / 8.0f, u1 = d.hose * (i + 1) / 8.0f;
            auto P = [&](float u) { return Vector3{LerpF(a.x, b.x, u), LerpF(a.y, b.y, u) - 1.25f * u * (1.0f - u), LerpF(a.z, b.z, u) + 0.0f}; };
            DrawCylinderEx(P(u0), P(u1), 0.05f, 0.05f, 6, {186, 190, 194, 255});
        }
    }
    // Work platforms: at the garden, at the hall and at the second pad.
    { At at(20.6f, G, -72.0f, -20.0f); BoomLift(3.4f, Busy(d.lift, 46.0f, 0.7f, 6.2f)); }
    { At at(27.4f, G, -66.6f, 130.0f); BoomLift(1.9f, Busy(d.lift + 17.0f, 58.0f, 0.7f, 4.6f)); }
    { At at(-71.6f, G, -14.6f, -20.0f); BoomLift(2.4f, Busy(d.lift + 30.0f, 39.0f, 0.7f, 5.4f)); }
    Clock(crew.alarm);
}

void DrawWorkSolids(Material &mat, const Matrix &shift)
{
    if (g_items.empty()) return;
    Bake();
    rlDrawRenderBatchActive();
    const Matrix view = MatrixMultiply(rlGetMatrixModelview(), rlGetMatrixProjection());
    for (const Item &i : g_items)
    {
        const Matrix m = MatrixMultiply(i.m, shift);
        const float r = ROUND[std::min(i.shape, (int)S_CAR)];
        const Vector3 c = {m.m12, m.m13, m.m14};
        if (geo::OutOfView({{c.x - r, c.y - r, c.z - r}, {c.x + r, c.y + r, c.z + r}}, view)) continue;
        DrawMesh(g_mesh[i.shape], mat, m);
    }
}

void DrawWorkLights(float night, float fade)
{
    const ops::Day &d = ops::Now();
    const float t = (float)SceneTime(), k = night * fade;
    const Color AMBER = {255, 160, 40, 255};
    // The transporter flashes while it moves, the barriers while the road is shut.
    if (d.speed > 0.02f)
        for (int s = -1; s <= 1; s += 2)
        {
            const float a = d.mover.yaw * DEG2RAD, blink = powf(0.5f + 0.5f * sinf(t * 7.0f + s), 4.0f);
            const Vector3 p = {d.mover.pos.x + s * 2.1f * cosf(a) + 0.9f * sinf(a), G + 0.62f, d.mover.pos.z - s * 2.1f * sinf(a) + 0.9f * cosf(a)};
            render::Lamp(p, 0.30f, AMBER, blink * fade, 1.8f);
            render::Glow(p, 1.9f, AMBER, (0.10f + 0.30f * night) * blink * fade);
        }
    const Vector3 post[3] = {{-79.5f, G + 0.85f, -46.1f}, {-45.3f, G + 0.85f, 24.8f}, {-76.0f, G + 0.85f, 32.0f}};
    for (int i = 0; i < 3; ++i)
        if (d.closed || (d.gate[i] > 0.02f && d.gate[i] < 0.98f))
            for (int s = -1; s <= 1; s += 2)
            {
                const float blink = Smooth01(4.0f * sinf(t * 6.0f + (s > 0 ? MY_PI : 0.0f)));
                render::Lamp({post[i].x + 0.14f * s, post[i].y, post[i].z + 0.08f}, 0.26f, RED_LAMP, blink * fade, 1.8f);
                render::Glow(post[i], 1.4f, RED_LAMP, (0.08f + 0.25f * night) * blink * fade);
            }
    if (d.tanker && k > 0.05f)
    {
        const float a = d.truck.yaw * DEG2RAD;
        for (int s = -1; s <= 1; s += 2)
        {
            const Vector3 p = {d.truck.pos.x + 2.15f * cosf(a) + 0.2f * s * sinf(a), G + 0.34f, d.truck.pos.z - 2.15f * sinf(a) + 0.2f * s * cosf(a)};
            render::Lamp(p, 0.22f, {255, 248, 226, 255}, 0.9f * k, 1.4f);
            render::Glow({p.x + 0.9f * cosf(a), p.y, p.z - 0.9f * sinf(a)}, 1.7f, {255, 248, 226, 255}, 0.16f * k);
        }
    }
}

void WorkFire(std::vector<PointLight> &lights)
{
    const ops::Day &d = ops::Now();
    if (d.burn < 0.03f) return;
    const float f = d.burn * (0.92f + 0.08f * sinf((float)SceneTime() * 37.0f));
    lights.push_back({{ops::TEST_X - 3.4f, G + 2.4f, ops::TEST_Z}, 30.0f, {4.6f * f, 2.5f * f, 1.4f * f}});
}

void DrawWorkVapour(int planet, float t, float wind)
{
    const ops::Day &d = ops::Now();
    const float air = PLANETS[planet].air > 0.02f ? 1.0f : 0.35f;
    const bool rough = render::Quality() == 0;
    // A vent: cold gas that sinks while the wind takes it.
    auto vent = [&](Vector3 at, float size, float amount, unsigned seed)
    {
        const int each = rough ? 5 : 9;
        if (amount < 0.02f) return;
        for (int i = 0; i < each; ++i)
        {
            const float u = fmodf(Hash01(seed * 37u + i * 5u) + t * 0.17f, 1.0f), a = 6.28f * Hash01(seed * 11u + i), side = (0.25f + 0.9f * u) * size;
            const Vector3 p = {at.x + (wind * 3.6f + 0.4f * cosf(a)) * u * size + 0.1f * side, at.y + (0.9f - 1.5f * u) * u * size, at.z + (0.35f * sinf(a) + 0.5f) * u * size};
            render::Smoke(p, side, {240, 244, 248, 255}, amount * air * std::min(u * 6.0f, 1.0f) * (1.0f - u) * (1.0f - u), seed * 97u + (unsigned)i * 13u);
        }
    };
    if (d.fill > 0.02f && d.stacked)        // the stack at pad 1 breathes
    {
        const float x = d.ship.pos.x, z = d.ship.pos.z, y = d.ship.pos.y;
        vent({x + 1.1f, y + 5.4f, z + 0.5f}, 1.6f, 0.40f * d.fill, 41u); vent({x - 1.0f, y + 1.1f, z + 0.6f}, 1.5f, 0.42f * d.fill, 42u);
        vent({x + 0.9f, y - 5.6f, z + 0.7f}, 1.7f, 0.44f * d.fill, 43u); vent({x - 1.1f, y - 14.0f, z + 0.6f}, 1.7f, 0.40f * d.fill, 44u);
        vent({x + 0.4f, y - 16.6f, z + 1.8f}, 2.2f, 0.34f * d.fill, 45u);
    }
    if (d.hose > 0.05f) { vent({d.truck.pos.x - 2.1f, G + 0.5f, d.truck.pos.z + 0.4f}, 1.0f, 0.42f * d.hose, 51u); vent({d.truck.pos.x - 0.4f, G + 0.95f, d.truck.pos.z}, 0.9f, 0.26f * d.hose, 52u); }

    // The test site: cold tanks, the water, and the cloud the engines leave.
    const float X = ops::TEST_X, Z = ops::TEST_Z;
    if (d.frost > 0.1f) { vent({X + 1.0f, ops::TEST_DECK + 5.6f, Z + 0.6f}, 1.4f, 0.34f * d.frost, 61u); vent({X - 0.9f, ops::TEST_DECK + 1.0f, Z + 0.7f}, 1.3f, 0.36f * d.frost, 62u); }
    if (d.water > 0.05f) for (int s = -1; s <= 1; s += 2) vent({X - 1.8f, G + 1.0f, Z + s * 1.4f}, 1.6f, 0.36f * d.water, 65u + (unsigned)s);
    const float tt = d.burn > 0.05f && d.sinceBurn <= 0.0f ? d.burnT : d.burnLen + d.sinceBurn, life = 11.0f, rate = rough ? 5.0f : 10.0f;
    if (tt > d.burnLen + life || d.burnLen <= 0.0f) return;
    const float carry = PLANETS[planet].air > 0.02f ? 1.0f : 1.9f;
    for (int i = std::max(0, (int)((tt - life) * rate)); i <= (int)(std::min(tt, d.burnLen) * rate); ++i)
    {
        const float age = tt - i / rate;
        if (age < 0.0f || age > life) continue;
        const unsigned h = (unsigned)i * 131u + 17u;
        const float u = age / life, out = 1.0f - expf(-age * 0.62f), far = (13.0f + 10.0f * Hash01(h)) * carry, side = 2.0f * Hash01(h + 1) - 1.0f;
        const Vector3 p = {X - 2.4f - far * out + wind * 1.3f * age, G + 0.9f + (0.55f + 0.8f * Hash01(h + 2)) * age * 1.2f, Z + side * (1.0f + 6.0f * out)};
        const float size = 1.5f + 5.4f * out + 0.35f * age, warm = expf(-age * 2.4f);
        const Color c = LerpColor({232, 234, 236, 255}, {255, 206, 150, 255}, warm);
        render::Smoke(p, size, c, 0.50f * air * std::min(age * 5.0f, 1.0f) * (1.0f - u) * (1.0f - u), h);
    }
}

void UnloadWork()
{
    if (!g_ready) return;
    for (Mesh &m : g_mesh) UnloadMesh(m);
    g_ready = false;
}
