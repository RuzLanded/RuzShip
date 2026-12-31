// The space station from outside (see station.h): rooms in a row, a long truss over them, four solar wings at one
// end, and at the other a wheel that turns, so that those who live in it have some weight.
//
// In units of the world, the middle of the node at (0, 0, 0), +x along the flight. The rooms fit the ones inside.

#include "station.h"
#include "geo.h"
#include "renderer.h"
#include "util.h"
#include "raymath.h"
#include "rlgl.h"

namespace station
{
namespace
{
const Color SHELL = {222, 224, 228, 255}, PALE = {190, 194, 200, 255}, STEEL_C = {132, 137, 145, 255}, DARK = {58, 62, 70, 255}, GOLD_C = {206, 160, 74, 255}, CELL = {24, 38, 92, 255}, CELL_B = {34, 52, 116, 255},
            LAMP = {255, 214, 150, 255}, COLD = {150, 205, 255, 255};
const float BEAM_Y = 1.15f, WHEEL_X = 11.0f, WHEEL_R = 5.5f, WINGS_X = -9.2f;

Mesh g_rooms{}, g_frame{}, g_wheel{}, g_sleeve{};
bool g_ready = false;

// A pressurised can along x, with its rings, seams and rails.
void Can(float x0, float x1, float r, Color c)
{
    const float cone = 0.10f;
    geo::CylinderEx({x0 + cone, 0, 0}, {x1 - cone, 0, 0}, r, r, 36, c);
    geo::CylinderEx({x0, 0, 0}, {x0 + cone, 0, 0}, r * 0.72f, r, 36, PALE);
    geo::CylinderEx({x1 - cone, 0, 0}, {x1, 0, 0}, r, r * 0.72f, 36, PALE);
    const int n = std::max(2, (int)((x1 - x0) / 0.55f));
    for (int i = 0; i <= n; ++i)
    {
        const float x = LerpF(x0 + cone, x1 - cone, (float)i / n);
        geo::CylinderEx({x - 0.014f, 0, 0}, {x + 0.014f, 0, 0}, r + 0.016f, r + 0.016f, 36, i % 2 ? STEEL_C : PALE);
    }
    for (int k = 0; k < 8; ++k)         // shields against small stones, a little off the hull
    {
        const float a = (k + 0.5f) * MY_PI / 4.0f;
        if (k % 2) for (int i = 0; i < n; ++i)
        {
            const float xa = LerpF(x0 + cone, x1 - cone, (i + 0.12f) / n), xb = LerpF(x0 + cone, x1 - cone, (i + 0.88f) / n);
            geo::Beam({xa, cosf(a) * (r + 0.012f), sinf(a) * (r + 0.012f)}, {xb, cosf(a) * (r + 0.012f), sinf(a) * (r + 0.012f)}, 0.22f, 0.020f, i % 3 ? Color{208, 210, 214, 255} : Color{236, 236, 238, 255});
        }
        else geo::CylinderEx({x0 + 0.2f, cosf(a) * (r + 0.05f), sinf(a) * (r + 0.05f)}, {x1 - 0.2f, cosf(a) * (r + 0.05f), sinf(a) * (r + 0.05f)}, 0.009f, 0.009f, 6, GOLD_C);
    }
}
void Port(float x, float a, float r, float size)     // a lit window in the hull
{
    const Vector3 n = {0, cosf(a), sinf(a)}, at = {x, n.y * r, n.z * r};
    geo::CylinderEx(at, Vector3Add(at, Vector3Scale(n, 0.030f)), size * 1.35f, size * 1.25f, 18, DARK);
    geo::Glowing on(0.85f);
    geo::CylinderEx(Vector3Add(at, Vector3Scale(n, 0.020f)), Vector3Add(at, Vector3Scale(n, 0.034f)), size, size, 18, LAMP);
}

void Rooms()
{
    geo::Sphere({0, 0, 0}, 0.52f, SHELL);
    geo::CylinderEx({-0.40f, 0, 0}, {0.40f, 0, 0}, 0.50f, 0.50f, 32, SHELL);
    geo::CylinderEx({0, 0, -0.64f}, {0, 0, 0.64f}, 0.24f, 0.24f, 24, PALE);             // closed hatches to both sides
    for (float k : {-1.0f, 1.0f}) geo::CylinderEx({0, 0, k * 0.60f}, {0, 0, k * 0.68f}, 0.29f, 0.27f, 24, STEEL_C);
    geo::CylinderEx({0, 0.30f, 0}, {0, 0.92f, 0}, 0.16f, 0.16f, 18, STEEL_C);           // up to the truss
    Can(0.50f, 2.82f, 0.50f, SHELL);
    geo::CylinderEx({2.78f, 0, 0}, {3.02f, 0, 0}, 0.30f, 0.30f, 24, DARK);
    Can(2.98f, 4.44f, 0.54f, {214, 224, 216, 255});
    geo::CylinderEx({-0.78f, 0, 0}, {-0.40f, 0, 0}, 0.30f, 0.30f, 24, DARK);
    Can(-2.42f, -0.60f, 0.50f, {228, 222, 212, 255});
    // The cupola, on the side.
    const float cx = 6.6f * METRE;
    geo::CylinderEx({cx, 0, 0.40f}, {cx, 0, 0.52f}, 0.30f, 0.29f, 24, STEEL_C);
    {
        geo::Glowing on(0.30f);
        geo::CylinderEx({cx, 0, 0.50f}, {cx, 0, 0.735f}, 0.262f, 0.200f, 6, {70, 92, 118, 255});
    }
    for (int i = 0; i < 6; ++i)
    {
        const float a = i * MY_PI / 3.0f;
        geo::Beam({cx + cosf(a) * 0.268f, sinf(a) * 0.268f, 0.50f}, {cx + cosf(a) * 0.206f, sinf(a) * 0.206f, 0.742f}, 0.026f, 0.026f, PALE);
        const float b = a + MY_PI / 3.0f;
        geo::Beam({cx + cosf(a) * 0.206f, sinf(a) * 0.206f, 0.742f}, {cx + cosf(b) * 0.206f, sinf(b) * 0.206f, 0.742f}, 0.024f, 0.024f, PALE);
    }
    // The window at the far end of the garden glows pink.
    {
        geo::Glowing on(0.8f);
        geo::Cube({4.445f, 0.02f, 0.0f}, 0.012f, 0.36f, 0.50f, {240, 120, 190, 255});
    }
    for (int i = 0; i < 4; ++i) Port(0.95f + 0.45f * i, MY_PI * 0.30f, 0.50f, 0.045f);
    for (int i = 0; i < 3; ++i) Port(-0.95f - 0.48f * i, MY_PI * 0.32f, 0.50f, 0.050f);
    Port(-5.0f * METRE, MY_PI * 0.5f, 0.50f, 0.070f);
    // Down to Starship.
    geo::CylinderEx({0, -0.95f, 0}, {0, -0.40f, 0}, 0.27f, 0.27f, 28, PALE);
    geo::CylinderEx({0, -1.02f, 0}, {0, -0.93f, 0}, 0.34f, 0.34f, 28, STEEL_C);
    for (int i = 0; i < 8; ++i) { const float a = i * MY_PI / 4.0f; geo::Beam({cosf(a) * 0.30f, -1.10f, sinf(a) * 0.30f}, {cosf(a) * 0.30f, -0.95f, sinf(a) * 0.30f}, 0.05f, 0.05f, DARK); }
}

void Truss(float x0, float x1, float y, float half)
{
    const int n = (int)((x1 - x0) / (2.2f * half));
    const float d = (x1 - x0) / n;
    for (float sy : {-1.0f, 1.0f}) for (float sz : {-1.0f, 1.0f}) geo::CylinderEx({x0, y + sy * half, sz * half}, {x1, y + sy * half, sz * half}, 0.026f, 0.026f, 8, PALE);
    for (int i = 0; i <= n; ++i)
    {
        const float x = x0 + d * i;
        for (float s : {-1.0f, 1.0f})
        {
            geo::CylinderEx({x, y + s * half, -half}, {x, y + s * half, half}, 0.016f, 0.016f, 6, STEEL_C);
            geo::CylinderEx({x, y - half, s * half}, {x, y + half, s * half}, 0.016f, 0.016f, 6, STEEL_C);
            if (i == n) continue;
            const float up = i % 2 ? 1.0f : -1.0f;
            geo::CylinderEx({x, y - up * half, s * half}, {x + d, y + up * half, s * half}, 0.014f, 0.014f, 6, STEEL_C);
            geo::CylinderEx({x, y + s * half, -up * half}, {x + d, y + s * half, up * half}, 0.014f, 0.014f, 6, STEEL_C);
        }
    }
}

// One wing, along +y from the truss, its cells towards +-z.
void Wing()
{
    const float r0 = 1.25f, r1 = 8.2f, half = 0.98f;
    geo::CylinderEx({0, 0.2f, 0}, {0, r1, 0}, 0.045f, 0.030f, 10, PALE);
    geo::Beam({-half, r0, 0}, {half, r0, 0}, 0.07f, 0.07f, STEEL_C);
    geo::Beam({-half, r1, 0}, {half, r1, 0}, 0.07f, 0.07f, STEEL_C);
    const int rows = 18;
    const float d = (r1 - r0 - 0.12f) / rows;
    for (int i = 0; i < rows; ++i) for (int k = 0; k < 6; ++k)
    {
        const float side = k < 3 ? -1.0f : 1.0f, w = 0.29f, x = side * (0.10f + w * 0.5f + (k % 3) * (w + 0.012f));
        geo::Cube({x, r0 + 0.06f + d * (i + 0.5f), 0}, w, d - 0.022f, 0.016f, (i * 5 + k * 3) % 7 < 2 ? CELL_B : CELL);
    }
    for (int i = 0; i <= rows; i += 3) geo::Beam({-half, r0 + 0.06f + d * i, 0}, {half, r0 + 0.06f + d * i, 0}, 0.022f, 0.030f, GOLD_C);
}

void Frame()
{
    Truss(WINGS_X - 0.7f, WHEEL_X - 1.0f, BEAM_Y, 0.24f);
    // The way to the wheel runs inside the truss.
    geo::CylinderEx({0.0f, BEAM_Y, 0}, {WHEEL_X - 0.8f, BEAM_Y, 0}, 0.15f, 0.15f, 18, SHELL);
    for (int i = 0; i < 14; ++i) geo::CylinderEx({0.5f + 0.7f * i, BEAM_Y, 0}, {0.54f + 0.7f * i, BEAM_Y, 0}, 0.165f, 0.165f, 18, STEEL_C);
    geo::CylinderEx({WHEEL_X - 0.95f, BEAM_Y, 0}, {WHEEL_X - 0.62f, BEAM_Y, 0}, 0.40f, 0.62f, 32, STEEL_C);
    for (int i = 0; i < 4; ++i)
    {
        rlPushMatrix();
        rlTranslatef(WINGS_X, BEAM_Y, 0);
        rlRotatef(42.0f + 90.0f * i, 1, 0, 0);
        rlRotatef(24.0f, 0, 1, 0);               // turned towards the sun
        Wing();
        rlPopMatrix();
    }
    geo::CylinderEx({WINGS_X - 0.35f, BEAM_Y, 0}, {WINGS_X + 0.35f, BEAM_Y, 0}, 0.36f, 0.36f, 24, PALE);
    // White radiators, folded like paper.
    for (float x : {-6.2f, -4.4f}) for (int k = 0; k < 6; ++k)
    {
        const float y0 = BEAM_Y + 0.42f + 0.46f * k, lean = k % 2 ? 0.05f : -0.05f;
        geo::Beam({x, y0, -lean}, {x, y0 + 0.44f, lean}, 1.25f, 0.024f, {236, 238, 240, 255});
        geo::CylinderEx({x - 0.62f, y0, -lean}, {x + 0.62f, y0, -lean}, 0.018f, 0.018f, 6, STEEL_C);
    }
    // Boxes with batteries and pumps, tanks, an arm, a dish.
    for (int i = 0; i < 9; ++i)
    {
        const float x = -7.6f + 1.72f * i, z = i % 2 ? 0.42f : -0.42f;
        geo::Cube({x, BEAM_Y, z}, 0.62f, 0.34f, 0.30f, i % 3 ? Color{204, 206, 210, 255} : GOLD_C);
        geo::Cube({x, BEAM_Y + 0.19f, z}, 0.50f, 0.03f, 0.22f, DARK);
    }
    for (float z : {-0.46f, 0.46f}) { geo::Sphere({3.5f, BEAM_Y + 0.05f, z}, 0.26f, SHELL); geo::Sphere({4.15f, BEAM_Y + 0.05f, z}, 0.26f, SHELL); }
    {
        const Vector3 a = {2.2f, BEAM_Y + 0.24f, 0.2f}, b = {3.3f, BEAM_Y + 1.7f, 0.9f}, c = {4.8f, BEAM_Y + 1.1f, 1.7f};
        geo::CylinderEx(a, b, 0.05f, 0.05f, 12, SHELL); geo::CylinderEx(b, c, 0.045f, 0.045f, 12, SHELL);
        for (const Vector3 &q : {a, b, c}) geo::Sphere(q, 0.085f, STEEL_C);
    }
    geo::CylinderEx({-2.0f, BEAM_Y + 0.2f, -0.2f}, {-2.0f, BEAM_Y + 1.5f, -0.5f}, 0.028f, 0.028f, 8, STEEL_C);
    {
        const Vector2 dish[] = {{0.04f, 0.0f}, {0.24f, 0.05f}, {0.44f, 0.17f}, {0.56f, 0.32f}};
        rlPushMatrix(); rlTranslatef(-2.0f, BEAM_Y + 1.5f, -0.5f); rlRotatef(-28.0f, 0, 0, 1);
        geo::Lathe({0, 0, 0}, dish, 4, 32, SHELL); geo::Lathe({0, 0.006f, 0}, dish, 4, 32, PALE, true);
        geo::CylinderEx({0, 0.03f, 0}, {0, 0.38f, 0}, 0.016f, 0.010f, 8, DARK);
        rlPopMatrix();
    }
    for (float x : {WINGS_X - 0.8f, WHEEL_X - 1.1f}) { geo::Glowing on(1.0f); geo::Sphere({x, BEAM_Y + 0.36f, 0}, 0.05f, {255, 70, 60, 255}); }
}

// Round the x axis, its middle at (0, 0, 0).
void Wheel()
{
    const int N = 12;
    geo::CylinderEx({-0.62f, 0, 0}, {0.62f, 0, 0}, 0.66f, 0.66f, 40, SHELL);
    geo::CylinderEx({0.62f, 0, 0}, {0.92f, 0, 0}, 0.66f, 0.34f, 40, PALE);
    for (float x : {-0.45f, 0.0f, 0.45f}) geo::CylinderEx({x - 0.02f, 0, 0}, {x + 0.02f, 0, 0}, 0.69f, 0.69f, 40, STEEL_C);
    for (int i = 0; i < N; ++i)
    {
        rlPushMatrix();
        rlRotatef(i * 360.0f / N, 1, 0, 0);
        const float half = WHEEL_R * tanf(MY_PI / N);
        // A house on the rim, its floor outside; every second one bigger.
        const bool big = i % 2 == 0;
        const float w = big ? 0.92f : 0.66f, h = big ? 0.78f : 0.58f, l = big ? 1.86f : 1.50f;
        geo::Cube({0, WHEEL_R, 0}, 2 * w * 0.5f, h, l, SHELL);
        geo::Cube({0, WHEEL_R + h * 0.5f + 0.02f, 0}, w * 0.86f, 0.06f, l * 0.90f, DARK);
        geo::Cube({0, WHEEL_R - h * 0.5f - 0.02f, 0}, w * 0.70f, 0.05f, l * 0.72f, i % 4 == 0 ? GOLD_C : PALE);
        for (float s : {-1.0f, 1.0f})
        {
            geo::Cube({s * (w * 0.5f + 0.012f), WHEEL_R, 0}, 0.03f, h * 0.80f, l * 0.94f, PALE);
            geo::Glowing on(0.9f);
            for (int k = 0; k < (big ? 4 : 3); ++k) geo::Cube({s * (w * 0.5f + 0.030f), WHEEL_R + 0.06f, (k - (big ? 1.5f : 1.0f)) * 0.40f}, 0.012f, 0.16f, 0.24f, (i * 3 + k) % 5 ? LAMP : COLD);
        }
        // The way over to the next one.
        const float a = MY_PI / N;
        const Vector3 p = {0, WHEEL_R, half * 0.60f}, q = {0, (WHEEL_R * cosf(2 * a) + half * 0.60f * sinf(2 * a)), (WHEEL_R * sinf(2 * a) - half * 0.60f * cosf(2 * a))};
        geo::CylinderEx(p, q, 0.20f, 0.20f, 16, DARK);
        geo::CylinderEx(Vector3Lerp(p, q, 0.46f), Vector3Lerp(p, q, 0.54f), 0.23f, 0.23f, 16, STEEL_C);
        rlPopMatrix();
    }
    for (int i = 0; i < 4; ++i)
    {
        const float a = i * MY_PI * 0.5f;
        const Vector3 d = {0, cosf(a), sinf(a)};
        geo::CylinderEx(Vector3Scale(d, 0.60f), Vector3Scale(d, WHEEL_R - 0.36f), 0.19f, 0.19f, 18, SHELL);
        for (int k = 1; k < 7; ++k) { const float r = 0.6f + 0.66f * k; geo::CylinderEx(Vector3Scale(d, r - 0.03f), Vector3Scale(d, r + 0.03f), 0.215f, 0.215f, 18, k % 3 ? STEEL_C : GOLD_C); }
        // Wires from the hub hold it together.
        for (float x : {-0.55f, 0.55f}) for (float b : {-0.42f, 0.42f})
            geo::CylinderEx({x, cosf(a) * 0.6f, sinf(a) * 0.6f}, {0, cosf(a + b) * (WHEEL_R - 0.35f), sinf(a + b) * (WHEEL_R - 0.35f)}, 0.012f, 0.012f, 5, STEEL_C);
    }
}
} // namespace

void DrawOutside(Vector3 origin, float time, float docked, bool inside)
{
    if (!g_ready)
    {
        g_ready = true;
        rlPushMatrix(); rlLoadIdentity();
        geo::BeginOwn(); Rooms(); g_rooms = geo::EndOwn();
        geo::BeginOwn(); Frame(); g_frame = geo::EndOwn();
        geo::BeginOwn(); Wheel(); g_wheel = geo::EndOwn();
        geo::BeginOwn();                        // the soft tunnel that comes down to the ship, one unit long
        for (int i = 0; i < 8; ++i) geo::CylinderEx({0, -(i + 0.92f) / 8.0f, 0}, {0, -i / 8.0f, 0}, i % 2 ? 0.25f : 0.27f, i % 2 ? 0.27f : 0.25f, 28, i % 2 ? PALE : SHELL);
        g_sleeve = geo::EndOwn();
        rlPopMatrix();
        TraceLog(LOG_INFO, "STATION: %d triangles outside", g_rooms.triangleCount + g_frame.triangleCount + g_wheel.triangleCount);
    }
    rlDrawRenderBatchActive();
    SurfaceLook look;
    look.spec = 0.35f; look.shine = 40.0f;
    const Matrix at = MatrixTranslate(origin.x, origin.y, origin.z);
    if (!inside)
    {
        DrawMesh(g_rooms, render::Solid(SOLID_SCENERY, look), at);
        if (docked > 0.02f) DrawMesh(g_sleeve, render::Solid(SOLID_SCENERY, look), MatrixMultiply(MatrixMultiply(MatrixScale(1.0f, 0.56f * docked, 1.0f), MatrixTranslate(0.0f, -1.02f, 0.0f)), at));
    }
    DrawMesh(g_frame, render::Solid(SOLID_SCENERY, look), at);
    DrawMesh(g_wheel, render::Solid(SOLID_SCENERY, look), MatrixMultiply(MatrixMultiply(MatrixRotateX(time * 0.20f), MatrixTranslate(WHEEL_X, BEAM_Y, 0.0f)), at));
}

void UnloadOutside()
{
    if (!g_ready) return;
    for (Mesh *m : {&g_rooms, &g_frame, &g_wheel, &g_sleeve}) UnloadMesh(*m);
    g_ready = false;
}
} // namespace station
