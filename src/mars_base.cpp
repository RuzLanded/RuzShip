// The base on Mars (see mars_base.h). It lies behind the landing pad, seen from the usual camera.
// Size of things: one unit is about four metres, people are 0.4 high.

#include "mars_base.h"
#include "save_path.h"
#include "mars.h"
#include "moon_base.h"
#include "crew.h"
#include "geo.h"
#include "ui.h"
#include "util.h"
#include "raymath.h"
#include <fstream>

namespace
{
const char *FILE_NAME = "mars.txt";
const float G = GROUND_Y;
const Color WHITE_C = {226, 226, 222, 255}, METAL_C = {168, 172, 178, 255}, DARK = {44, 48, 54, 255}, SAND = {150, 96, 66, 255}, ORANGE_C = {226, 104, 34, 255};
const Color GOLD_C = {214, 160, 52, 255}, WARM = {255, 214, 150, 255}, PANE = {150, 176, 196, 255}, GREEN_C = {70, 142, 58, 255}, GROW = {255, 90, 220, 255}, RUBBER = {30, 30, 32, 255};

int g_landings = 0;
bool g_disk = false;

struct At
{
    At(float x, float y, float z, float yaw = 0.0f) { rlPushMatrix(); rlTranslatef(x, y, z); rlRotatef(yaw, 0, 1, 0); }
    ~At() { rlPopMatrix(); }
};

// ------------------------------------------------------------------ parts
void HalfBall(Vector3 base, float r, float high, int sides, Color c)
{
    const int N = 9;
    Vector2 rim[N];
    for (int i = 0; i < N; ++i) { const float a = i * MY_PI * 0.5f / (N - 1); rim[i] = {std::max(r * cosf(a), 0.001f), high * sinf(a)}; }
    geo::Lathe(base, rim, N, sides, c);
}
void Berm(float r, float high)      // sand pushed up against the wall: it keeps the radiation out
{
    const Vector2 rim[5] = {{r + 1.15f, 0.0f}, {r + 0.75f, 0.45f * high}, {r + 0.35f, 0.88f * high}, {r + 0.10f, high}, {r - 0.35f, 0.92f * high}};
    geo::Lathe({0, 0, 0}, rim, 5, 26, SAND);
}
void LitWindow(float a, float r, float y, float w)      // round, on a wall facing outwards at angle a
{
    const Vector3 n = {cosf(a), 0.0f, sinf(a)}, in = {n.x * r, y, n.z * r}, out = {n.x * (r + 0.07f), y, n.z * (r + 0.07f)};
    geo::CylinderEx(in, out, w * 1.22f, w * 1.22f, 12, METAL_C);
    geo::Glowing on(0.95f);
    geo::CylinderEx(out, {n.x * (r + 0.09f), y, n.z * (r + 0.09f)}, w, w, 12, WARM);
}
void Tunnel(Vector3 a, Vector3 b, float r)      // for walking from one house to the next without a suit
{
    geo::CylinderEx(a, b, r, r, 14, WHITE_C);
    const Vector3 d = Vector3Subtract(b, a);
    const float l = Vector3Length(d);
    const int n = std::max(1, (int)(l / 1.1f));
    for (int i = 0; i <= n; ++i)
    {
        const Vector3 p = Vector3Add(a, Vector3Scale(d, (float)i / n)), e = Vector3Scale(d, 0.05f / l);
        geo::CylinderEx(Vector3Subtract(p, e), Vector3Add(p, e), r * 1.07f, r * 1.07f, 14, METAL_C);
    }
}
void Airlock(float from, float to)      // towards +z, a door at the end
{
    Tunnel({0, 0.62f, from}, {0, 0.62f, to}, 0.60f);
    geo::Cube({0, 0.56f, to + 0.03f}, 0.56f, 0.86f, 0.06f, DARK);
    geo::Cube({0, 0.56f, to + 0.07f}, 0.46f, 0.76f, 0.05f, ORANGE_C);
    { geo::Glowing on(0.95f); geo::Cube({0, 0.72f, to + 0.10f}, 0.18f, 0.18f, 0.02f, WARM); geo::Cube({0, 1.32f, to + 0.05f}, 0.34f, 0.07f, 0.10f, WARM); }
    for (int i = 0; i < 3; ++i) geo::Cube({0, 0.13f - 0.045f * i, to + 0.22f + 0.18f * i}, 0.9f, 0.05f, 0.18f, METAL_C);
}
void DomeHouse(float r, float high, int windows, float turn)
{
    Berm(r, 0.62f);
    HalfBall({0, 0.18f, 0}, r, high, 30, WHITE_C);
    const Vector2 band[2] = {{r * 1.004f, 0.30f}, {r * 0.996f, 0.46f}};
    geo::Lathe({0, 0.34f, 0}, band, 2, 30, ORANGE_C);
    for (int i = 0; i < 10; ++i)            // seams of the shell
    {
        const float a = (i + 0.5f) * 0.6283f;
        Vector3 last = {};
        for (int k = 0; k <= 7; ++k)
        {
            const float b = k * 1.45f / 7.0f, rr = 1.004f * r * cosf(b);
            const Vector3 p = {rr * cosf(a), 0.18f + 1.004f * high * sinf(b), rr * sinf(a)};
            if (k) geo::Beam(last, p, 0.045f, 0.045f, METAL_C);
            last = p;
        }
    }
    for (int i = 0; i < windows; ++i) LitWindow(turn + i * 2.0f * MY_PI / windows, r * 0.955f, 0.18f + high * 0.30f, 0.15f + 0.018f * r);
    geo::Cylinder({0, 0.18f + high * 0.985f, 0}, 0.30f, 0.42f, 0.22f, 14, METAL_C);
}
void Mast(float h)
{
    geo::Cylinder({0, 0, 0}, 0.035f, 0.055f, h, 7, METAL_C);
    geo::Glowing on(0.9f);
    geo::SphereEx({0, h + 0.05f, 0}, 0.065f, 4, 7, {255, 50, 40, 255});
}
void Wheel(float x, float z, float r)
{
    geo::CylinderEx({x, r, z - 0.07f}, {x, r, z + 0.07f}, r, r, 12, RUBBER);
    geo::CylinderEx({x, r, z - 0.075f}, {x, r, z + 0.075f}, r * 0.6f, r * 0.6f, 8, METAL_C);
}
void Rover(Color paint)         // front towards +x, 1.9 long
{
    for (float x : {-0.68f, 0.0f, 0.68f}) for (float z : {-0.46f, 0.46f}) Wheel(x, z, 0.21f);
    geo::Cube({0, 0.34f, 0}, 1.8f, 0.10f, 0.66f, DARK);
    {
        geo::Surface skin(geo::PAINT_SKIN);
        const Vector2 side[6] = {{-0.88f, 0.40f}, {0.72f, 0.40f}, {0.90f, 0.58f}, {0.66f, 0.98f}, {-0.70f, 1.02f}, {-0.88f, 0.84f}};
        geo::Prism(side, 6, -0.36f, 0.36f, paint);
    }
    {
        geo::Surface pane(geo::GLASS);
        geo::Beam({0.885f, 0.62f, 0.0f}, {0.700f, 0.93f, 0.0f}, 0.62f, 0.02f, {24, 30, 36, 255});
        for (float z : {-0.365f, 0.365f}) { geo::Cube({0.34f, 0.76f, z}, 0.44f, 0.24f, 0.02f, {24, 30, 36, 255}); geo::Cube({-0.30f, 0.76f, z}, 0.40f, 0.24f, 0.02f, {24, 30, 36, 255}); }
    }
    for (float z : {-0.366f, 0.366f}) geo::Cube({-0.05f, 0.52f, z}, 1.5f, 0.05f, 0.02f, ORANGE_C);
    geo::Cube({-0.35f, 1.06f, 0}, 0.8f, 0.08f, 0.6f, METAL_C);
    geo::Cylinder({-0.75f, 1.0f, 0.24f}, 0.008f, 0.014f, 0.75f, 5, METAL_C);
    geo::Glowing on(0.95f);
    for (float z : {-0.24f, 0.24f}) geo::Cube({0.90f, 0.50f, z}, 0.04f, 0.09f, 0.13f, {255, 250, 235, 255});
    geo::Cube({0.52f, 1.03f, 0}, 0.06f, 0.06f, 0.52f, {255, 240, 210, 255});
}
void SolarRows(int rows, int cols)
{
    for (int r = 0; r < rows; ++r)
        for (int k = 0; k < cols; ++k)
        {
            At at((k - 0.5f * (cols - 1)) * 4.5f, 0.75f, -r * 2.7f);
            for (float x : {-1.6f, 1.6f}) geo::Cube({x, -0.38f, 0}, 0.06f, 0.76f, 0.06f, METAL_C);
            rlRotatef(32.0f, 1, 0, 0);
            geo::Cube({0, -0.03f, 0}, 4.2f, 0.05f, 1.7f, METAL_C);
            geo::Surface skin(geo::SOLAR);
            geo::Cube({0, 0.02f, 0}, 4.2f, 0.04f, 1.7f, {30, 40, 80, 255});
        }
}
void Crates(unsigned seed, int n)
{
    for (int i = 0; i < n; ++i)
    {
        const float s = 0.30f + 0.25f * Hash01(seed + i * 3u);
        const Color c[4] = {WHITE_C, ORANGE_C, METAL_C, {92, 112, 132, 255}};
        At at(1.3f * (Hash01(seed + i * 7u) - 0.5f) * sqrtf((float)n), s * 0.4f, 1.1f * (Hash01(seed + i * 11u) - 0.5f) * sqrtf((float)n), 90.0f * Hash01(seed + i * 13u));
        geo::Cube({0, 0, 0}, s * 1.3f, s * 0.8f, s, c[(int)(Hash01(seed + i * 17u) * 3.99f)]);
        geo::Cube({0, 0, 0}, s * 1.32f, s * 0.10f, s * 1.02f, DARK);
    }
}
void Plants(float len, float wide, unsigned seed)       // a bed of them along x
{
    geo::Cube({0, 0.16f, 0}, len, 0.24f, wide, {112, 84, 64, 255});
    const int n = std::max(2, (int)(len / 0.26f));
    const Color leaf[4] = {GREEN_C, {104, 168, 62, 255}, {48, 118, 66, 255}, {186, 62, 48, 255}};
    geo::Glowing on(0.10f);
    for (int i = 0; i < n; ++i)
    {
        const float r = 0.10f + 0.10f * Hash01(seed + i * 5u);
        geo::SphereEx({-0.5f * len + (i + 0.5f) * len / n, 0.30f + r * 0.6f, (Hash01(seed + i * 3u) - 0.5f) * wide * 0.4f}, r, 4, 6, leaf[(int)(Hash01(seed + i * 9u + i / 6) * 3.4f)]);
    }
}
// Nothing but thin bars where the glass is: one sees right through it anyway.
void GlassHall(float len, float r, unsigned seed)       // along x
{
    geo::Cube({0, 0.05f, 0}, len + 0.3f, 0.10f, 2.0f * r + 0.3f, METAL_C);
    const int ribs = std::max(3, (int)(len / 1.05f)), N = 10;
    for (int i = 0; i <= ribs; ++i)
    {
        const float x = -0.5f * len + len * i / ribs;
        Vector3 last = {};
        for (int k = 0; k <= N; ++k)
        {
            const float a = MY_PI * k / N;
            const Vector3 p = {x, 0.1f + 1.05f * r * sinf(a), r * cosf(a)};
            if (k) geo::Beam(last, p, 0.055f, 0.055f, WHITE_C);
            last = p;
        }
    }
    for (int k = 1; k < N; ++k)
    {
        const float a = MY_PI * k / N;
        geo::Beam({-0.5f * len, 0.1f + 1.05f * r * sinf(a), r * cosf(a)}, {0.5f * len, 0.1f + 1.05f * r * sinf(a), r * cosf(a)}, 0.03f, 0.03f, WHITE_C);
    }
    for (int s = -1; s <= 1; ++s) { At at(0, 0, s * r * 0.58f); Plants(len - 0.7f, r * 0.34f, seed + (unsigned)(s + 1) * 101u); }
    geo::Glowing on(0.95f);
    for (int s = -1; s <= 1; s += 2) geo::Cube({0, 0.1f + r * 0.86f, s * r * 0.30f}, len - 0.9f, 0.05f, 0.10f, GROW);
}
void Tree(float x, float z, float s)
{
    geo::Cylinder({x, 0.1f, z}, 0.05f * s, 0.08f * s, 0.7f * s, 6, {104, 78, 54, 255});
    geo::Glowing on(0.06f);
    geo::SphereEx({x, 0.95f * s, z}, 0.42f * s, 5, 8, GREEN_C);
    geo::SphereEx({x + 0.2f * s, 1.25f * s, z + 0.1f * s}, 0.32f * s, 5, 8, {92, 160, 66, 255});
}

void Board(const char *name, float y, float z)      // over the door, for somebody who comes from the pad
{
    geo::Cube({0, y, z}, 1.92f, 0.52f, 0.06f, WHITE_C);
    for (float x : {-0.8f, 0.8f}) geo::CylinderEx({x, y - 0.2f, z - 0.02f}, {x, y - 0.35f, z - 0.85f}, 0.03f, 0.03f, 6, METAL_C);
    starbase::Sign(name, {-0.76f, y - 0.16f, z + 0.045f}, 0.32f, 0.05f, 0.02f, DARK);
}

// ------------------------------------------------------------------ the pieces, each at its own place
void Habitat()
{
    DomeHouse(2.9f, 2.4f, 9, 0.35f);
    Airlock(2.6f, 4.3f);
    { At at(1.2f, 2.0f, -0.6f); Mast(1.6f); }
    Board("HAB 1", 1.94f, 2.92f);
    { At at(2.9f, 0, 3.6f, 20.0f); Crates(5u, 5); }
}
void Greenhouse()
{
    GlassHall(8.4f, 1.55f, 7u);
    At at(-4.9f, 0, 0);
    geo::Cube({0, 0.75f, 0}, 1.1f, 1.5f, 1.7f, WHITE_C);
    geo::Cube({0, 0.52f, 0.87f}, 0.5f, 0.9f, 0.06f, ORANGE_C);
    geo::Glowing on(0.9f);
    geo::Cube({0, 1.16f, 0.88f}, 0.40f, 0.10f, 0.05f, WARM);
}
void Dish()
{
    geo::Cylinder({0, 0, 0}, 1.1f, 1.3f, 0.5f, 18, METAL_C);
    for (int i = 0; i < 3; ++i)
    {
        const float a = i * 2.0944f + 0.5f, b = a + 2.0944f;
        geo::CylinderEx({1.0f * cosf(a), 0.4f, 1.0f * sinf(a)}, {0.30f * cosf(a), 3.2f, 0.30f * sinf(a)}, 0.08f, 0.06f, 8, WHITE_C);
        for (float u : {0.25f, 0.55f, 0.85f}) { const float r = LerpF(1.0f, 0.30f, u), y = LerpF(0.4f, 3.2f, u); geo::Beam({r * cosf(a), y, r * sinf(a)}, {r * cosf(b), y, r * sinf(b)}, 0.045f, 0.045f, METAL_C); }
    }
    At at(0, 3.4f, 0, 24.0f);
    rlRotatef(48.0f, 1, 0, 0);
    Vector2 rim[8], in[8];
    for (int i = 0; i < 8; ++i) { const float r = 0.10f + 2.5f * i / 7.0f; rim[i] = {r, 0.16f * r * r - 0.03f}; in[i] = {r, 0.16f * r * r}; }
    geo::Lathe({0, 0, 0}, rim, 8, 30, METAL_C);
    geo::Lathe({0, 0.02f, 0}, in, 8, 30, WHITE_C, true);
    for (int i = 0; i < 3; ++i) { const float a = i * 2.0944f; geo::Beam({1.9f * cosf(a), 0.62f, 1.9f * sinf(a)}, {0.06f * cosf(a), 1.95f, 0.06f * sinf(a)}, 0.04f, 0.04f, METAL_C); }
    geo::Cylinder({0, 1.75f, 0}, 0.10f, 0.20f, 0.30f, 10, GOLD_C);
}
void FuelPlant()
{
    geo::Cube({0, 0.05f, 0}, 9.6f, 0.10f, 6.4f, {146, 120, 104, 255});
    for (int i = 0; i < 2; ++i)
    {
        At at(-3.0f + 3.1f * i, 0, -1.2f);
        for (int k = 0; k < 6; ++k) { const float a = k * 1.0472f; geo::CylinderEx({1.25f * cosf(a), 0.1f, 1.25f * sinf(a)}, {1.10f * cosf(a), 1.7f, 1.10f * sinf(a)}, 0.07f, 0.07f, 7, METAL_C); }
        geo::Surface skin(geo::TANK);
        geo::SphereEx({0, 1.85f, 0}, 1.32f, 12, 22, WHITE_C);
    }
    for (int i = 0; i < 3; ++i)
    {
        geo::Surface skin(geo::TANK);
        geo::CylinderEx({-3.6f + 1.25f * i, 0.72f, 1.0f}, {-3.6f + 1.25f * i, 0.72f, 2.7f}, 0.50f, 0.50f, 16, WHITE_C);
        geo::SphereEx({-3.6f + 1.25f * i, 0.72f, 2.7f}, 0.50f, 8, 16, WHITE_C);
    }
    geo::Cylinder({3.0f, 0.1f, -1.4f}, 0.42f, 0.42f, 4.8f, 16, WHITE_C);
    for (float y : {1.2f, 2.4f, 3.6f, 4.7f}) geo::Cylinder({3.0f, y, -1.4f}, 0.60f, 0.60f, 0.06f, 16, METAL_C);
    geo::CylinderEx({3.0f, 4.6f, -1.4f}, {1.2f, 4.6f, -1.4f}, 0.09f, 0.09f, 8, METAL_C);
    geo::CylinderEx({1.2f, 4.6f, -1.4f}, {1.2f, 2.4f, -1.4f}, 0.09f, 0.09f, 8, METAL_C);
    for (float z : {0.3f, 0.6f}) geo::CylinderEx({-4.2f, 0.34f, z}, {4.2f, 0.34f, z}, 0.07f, 0.07f, 8, z < 0.5f ? ORANGE_C : METAL_C);
    for (int i = 0; i < 3; ++i)
    {
        geo::Cube({1.5f + 1.25f * i, 0.55f, 1.9f}, 1.05f, 0.95f, 1.5f, i == 1 ? METAL_C : WHITE_C);
        for (int k = 0; k < 4; ++k) geo::Cube({1.5f + 1.25f * i, 0.30f + 0.18f * k, 2.66f}, 0.80f, 0.05f, 0.04f, DARK);
    }
    { At at(4.3f, 0, -2.6f); Mast(5.6f); }
    starbase::Sign("FUEL", {1.0f, 1.22f, 2.5f}, 0.42f, 0.06f, 0.05f, DARK);
}
void PadRing(bool paved)
{
    if (!paved)
    {
        // Swept sand, a cross of cloth and a few beacons.
        geo::Cylinder({0, 0, 0}, 7.4f, 7.8f, 0.015f, 40, {140, 90, 62, 255});
        for (int i = 0; i < 2; ++i) { At at(0, 0.02f, 0, 45.0f + 90.0f * i); geo::Cube({0, 0, 0}, 7.0f, 0.012f, 0.42f, {222, 212, 200, 255}); }
    }
    else
    {
        {
            geo::Surface skin(geo::CONCRETE_SKIN);
            geo::Cylinder({0, 0, 0}, 8.4f, 8.8f, 0.06f, 48, {166, 142, 126, 255});
        }
        const Vector2 ring[2] = {{6.6f, 0.064f}, {6.15f, 0.066f}}, small[2] = {{2.5f, 0.064f}, {2.25f, 0.066f}};
        geo::Lathe({0, 0, 0}, ring, 2, 48, {236, 232, 224, 255});
        geo::Lathe({0, 0, 0}, small, 2, 32, ORANGE_C);
        for (int i = 0; i < 4; ++i) { At at(0, 0.066f, 0, 90.0f * i); geo::Cube({4.3f, 0, 0}, 2.6f, 0.006f, 0.30f, {236, 232, 224, 255}); }
        for (int i = 0; i < 4; ++i)
        {
            const float a = (45.0f + 90.0f * i) * DEG2RAD;
            At at(13.0f * cosf(a), 0, 13.0f * sinf(a), -45.0f - 90.0f * i);
            geo::Cylinder({0, 0, 0}, 0.07f, 0.12f, 5.0f, 9, METAL_C);
            geo::Cube({-0.12f, 5.0f, 0}, 0.30f, 0.42f, 1.5f, DARK);
            geo::Glowing on(0.95f);
            for (float z : {-0.5f, 0.0f, 0.5f}) geo::Cube({-0.29f, 4.98f, z}, 0.04f, 0.30f, 0.38f, {255, 246, 226, 255});
        }
    }
    const int n = paved ? 24 : 8;
    for (int i = 0; i < n; ++i)
    {
        const float a = (i + 0.5f) * 2.0f * MY_PI / n, r = paved ? 8.55f : 8.0f;
        geo::Cylinder({r * cosf(a), 0, r * sinf(a)}, 0.09f, 0.13f, 0.16f, 8, DARK);
        geo::Glowing on(0.95f);
        geo::SphereEx({r * cosf(a), 0.18f, r * sinf(a)}, 0.085f, 4, 8, paved ? Color{190, 226, 255, 255} : Color{255, 150, 40, 255});
    }
}
void Houses()       // two more, and tunnels between all of them
{
    { At at(-2.7f, 0, 0); DomeHouse(2.3f, 1.9f, 7, 0.9f); }
    { At at(3.3f, 0, -0.6f); DomeHouse(2.6f, 2.2f, 8, 0.2f); Airlock(2.3f, 3.7f); Board("HAB 2", 1.84f, 2.62f); }
    Tunnel({-0.7f, 0.62f, -0.1f}, {1.1f, 0.62f, -0.4f}, 0.52f);
}
void Reactor()
{
    geo::Cylinder({0, 0, 0}, 1.2f, 1.7f, 0.5f, 20, SAND);
    geo::Cylinder({0, 0.4f, 0}, 0.62f, 0.70f, 2.2f, 18, METAL_C);
    HalfBall({0, 2.6f, 0}, 0.62f, 0.5f, 18, WHITE_C);
    for (int i = 0; i < 10; ++i)            // an umbrella that gives the heat away
    {
        At at(0, 0, 0, 36.0f * i);
        rlTranslatef(0.55f, 2.7f, 0);
        rlRotatef(-14.0f, 0, 0, 1);
        geo::Cube({1.35f, 0, 0}, 2.5f, 0.035f, 0.80f, {206, 208, 212, 255});
        geo::Cube({1.35f, -0.04f, 0}, 2.6f, 0.06f, 0.07f, DARK);
    }
    { geo::Glowing on(0.7f); geo::Cylinder({0, 1.3f, 0}, 0.71f, 0.71f, 0.10f, 18, {90, 220, 255, 255}); }
    for (int i = 0; i < 12; ++i)
    {
        const float a = i * 0.5236f, b = a + 0.5236f;
        geo::Cylinder({4.4f * cosf(a), 0, 4.4f * sinf(a)}, 0.035f, 0.035f, 0.7f, 5, ORANGE_C);
        geo::Beam({4.4f * cosf(a), 0.62f, 4.4f * sinf(a)}, {4.4f * cosf(b), 0.62f, 4.4f * sinf(b)}, 0.02f, 0.02f, METAL_C);
    }
    At at(12.0f, 0, 4.0f);
    SolarRows(6, 3);
}
void Workshop()
{
    // A long round hall, open to the front, with the light on inside.
    const int N = 12;
    Vector2 in[N + 1];
    for (int i = 0; i <= N; ++i) { const float a = MY_PI * i / N; in[i] = {1.98f * cosf(a), 0.05f + 1.98f * sinf(a)}; }
    for (int i = 0; i < N; ++i)
    {
        geo::Surface skin(geo::CLADDING);
        const float a = MY_PI * (i + 0.5f) / N;
        At at(2.05f * cosf(a), 0.05f + 2.05f * sinf(a), -2.2f);
        rlRotatef(a * RAD2DEG, 0, 0, 1);
        geo::Cube({0, 0, 0}, 0.09f, 2.05f * MY_PI / N + 0.03f, 4.6f, WHITE_C);
    }
    { geo::Surface lit(geo::LIT); geo::Prism(in, N + 1, -4.5f, -4.3f, WHITE_C); }
    for (int i = 0; i <= N; i += 2) { const float a = MY_PI * i / N; geo::CylinderEx({2.12f * cosf(a), 0.05f + 2.12f * sinf(a), 0.12f}, {2.12f * cosf(a + 0.5236f), 0.05f + 2.12f * sinf(a + 0.5236f), 0.12f}, 0.07f, 0.07f, 7, ORANGE_C); }
    { geo::Glowing on(0.95f); for (float z : {-3.4f, -2.1f, -0.8f}) geo::Cube({0, 1.86f, z}, 0.9f, 0.05f, 0.16f, WARM); }
    { At at(0.1f, 0, -1.5f, -70.0f); Rover({202, 206, 210, 255}); }
    { At at(-1.3f, 0, -2.9f); Crates(41u, 4); }
    { At at(3.4f, 0, -0.4f, 100.0f); Rover({214, 176, 60, 255}); }
    { At at(2.9f, 0, -2.6f); Crates(77u, 7); }
}
void Farm() { for (int i = 0; i < 3; ++i) { At at(0, 0, -4.0f * i); GlassHall(9.4f, 1.6f, 50u + 13u * i); } }
void City()
{
    const float R = 10.0f, H = 7.4f, base = 0.8f;
    {
        geo::Surface skin(geo::CONCRETE_SKIN);
        const Vector2 wall[4] = {{R + 0.55f, 0.0f}, {R + 0.35f, base}, {R - 0.25f, base}, {R - 0.25f, 0.05f}};
        geo::Lathe({0, 0, 0}, wall, 4, 48, {196, 184, 172, 255});
    }
    geo::Cylinder({0, 0, 0}, R - 0.2f, R - 0.2f, 0.09f, 40, {86, 128, 62, 255});
    geo::Cylinder({1.5f, 0.05f, 2.4f}, 1.9f, 1.9f, 0.06f, 24, {60, 120, 160, 255});        // a pond
    for (int i = 0; i < 3; ++i) { At at(0, 0.10f, 0, 60.0f * i); geo::Cube({0, 0, 0}, 2.0f * R - 0.8f, 0.015f, 0.55f, {206, 196, 180, 255}); }
    // The dome: rings and slanting bars, triangles all the way up.
    const int SIDES = 20, RINGS = 6;
    auto at = [&](int ring, float side)
    {
        const float b = 1.40f * ring / RINGS, a = (side + 0.5f * (ring % 2)) * 2.0f * MY_PI / SIDES;
        return Vector3{R * cosf(b) * cosf(a), base + H * sinf(b), R * cosf(b) * sinf(a)};
    };
    for (int r = 0; r < RINGS; ++r)
        for (int i = 0; i < SIDES; ++i)
        {
            const float w = r < 4 ? 0.09f : 0.07f, up = r % 2 ? 1.0f : 0.0f;
            geo::Beam(at(r, (float)i), at(r, i + 1.0f), w, w, WHITE_C);
            geo::Beam(at(r, (float)i), at(r + 1, i + up), w, w, WHITE_C);
            geo::Beam(at(r, (float)i), at(r + 1, i + up - 1.0f), w, w, WHITE_C);
        }
    geo::Cylinder({0, base + H * sinf(1.40f) - 0.05f, 0}, 1.75f, 1.75f, 0.12f, 20, METAL_C);
    for (int i = 0; i < 26; ++i)
    {
        const float a = i * 2.39996f, r = 1.6f + (R - 3.0f) * sqrtf((i + 0.5f) / 26.0f);
        if (i % 3 == 0) { At h(r * cosf(a), 0.08f, r * sinf(a), a * -57.3f); const float y = 0.9f + 0.9f * Hash01(i * 5u); geo::Cube({0, y * 0.5f, 0}, 1.1f, y, 1.0f, WHITE_C); geo::Glowing on(0.9f); for (int k = 0; k < (y > 1.3f ? 2 : 1); ++k) for (float s : {-0.505f, 0.505f}) geo::Cube({0, 0.45f + 0.62f * k, s}, 0.70f, 0.20f, 0.02f, WARM); }
        else Tree(r * cosf(a), r * sinf(a), 0.8f + 0.7f * Hash01(i * 7u));
    }
    geo::Cylinder({0, 0, 0}, 0.12f, 0.20f, 5.2f, 10, WHITE_C);
    { geo::Glowing on(1.0f); geo::SphereEx({0, 5.4f, 0}, 0.45f, 8, 14, {255, 240, 206, 255}); }
    At lock(0, 0, 0);
    Airlock(R + 0.2f, R + 2.4f);
}
void Tower()        // so that one day nobody needs legs here either
{
    const float W = 1.45f, H = 30.0f;
    geo::Cube({0, 0.2f, 0}, 5.0f, 0.4f, 5.0f, {150, 124, 108, 255});
    for (int i = 0; i < 4; ++i)
    {
        const float sx = i & 1 ? W : -W, sz = i & 2 ? W : -W;
        geo::Cube({sx, H * 0.5f, sz}, 0.30f, H, 0.30f, METAL_C);
    }
    for (int k = 0; k < 10; ++k)
    {
        const float y0 = 0.4f + k * 3.0f, y1 = y0 + 2.96f;
        for (int s = -1; s <= 1; s += 2)
        {
            geo::Beam({-W, y1, s * W}, {W, y1, s * W}, 0.16f, 0.16f, METAL_C);
            geo::Beam({s * W, y1, -W}, {s * W, y1, W}, 0.16f, 0.16f, METAL_C);
            geo::Beam({k % 2 ? -W : W, y0, s * W}, {k % 2 ? W : -W, y1, s * W}, 0.11f, 0.11f, DARK);
            geo::Beam({s * W, y0, k % 2 ? -W : W}, {s * W, y1, k % 2 ? W : -W}, 0.11f, 0.11f, DARK);
        }
        geo::Glowing on(0.9f);
        geo::Cube({0, y1 - 0.16f, W}, 0.5f, 0.06f, 0.08f, WARM);
    }
    geo::Cube({0, 19.0f, W + 0.5f}, 3.6f, 1.6f, 0.7f, DARK);
    for (int s = -1; s <= 1; s += 2)
    {
        geo::Beam({s * 1.6f, 19.3f, W + 0.6f}, {s * 2.6f, 19.3f, W + 7.6f}, 0.40f, 0.40f, DARK);
        geo::Beam({s * 1.6f, 18.5f, W + 0.6f}, {s * 2.6f, 19.1f, W + 7.4f}, 0.20f, 0.20f, DARK);
    }
    geo::Cube({0, H + 0.2f, 0}, 3.4f, 0.3f, 3.4f, METAL_C);
    At at(0, H + 0.3f, 0);
    Mast(2.6f);
}
void Axolotl()      // the one that flew along from the start
{
    {
        geo::Surface skin(geo::CONCRETE_SKIN);
        geo::Cylinder({0, 0, 0}, 1.15f, 1.35f, 0.30f, 24, {190, 172, 158, 255});
        geo::Cylinder({0, 0.30f, 0}, 0.80f, 0.92f, 0.85f, 24, {206, 190, 176, 255});
    }
    rlPushMatrix();
    rlTranslatef(0, 1.15f, 0);
    geo::Surface skin(geo::PAINT_SKIN);
    const Color g = {232, 176, 60, 255}, d = {198, 138, 40, 255};
    geo::CylinderEx({0, 0.42f, 0.30f}, {0, 0.34f, -0.62f}, 0.27f, 0.15f, 14, g);
    geo::SphereEx({0, 0.42f, 0.30f}, 0.27f, 8, 14, g);
    geo::CylinderEx({0, 0.34f, -0.60f}, {0.18f, 0.52f, -1.05f}, 0.15f, 0.03f, 10, g);
    geo::Beam({0, 0.52f, -0.35f}, {0.17f, 0.68f, -1.02f}, 0.03f, 0.24f, d);
    rlPushMatrix(); rlTranslatef(0, 0.66f, 0.66f); rlScalef(1.28f, 0.86f, 0.98f); geo::SphereEx({0, 0, 0}, 0.36f, 10, 18, g); rlPopMatrix();
    for (int s = -1; s <= 1; s += 2)
    {
        geo::SphereEx({s * 0.23f, 0.76f, 0.94f}, 0.050f, 6, 9, DARK);
        for (int k = 0; k < 3; ++k)         // gills like feathers
        {
            const float a = (22.0f + 32.0f * k) * DEG2RAD;
            const Vector3 r0 = {s * 0.40f, 0.70f + 0.06f * k, 0.52f}, r1 = {s * (0.40f + 0.46f * cosf(a)), 0.70f + 0.06f * k + 0.46f * sinf(a), 0.36f};
            geo::CylinderEx(r0, r1, 0.055f, 0.025f, 7, d);
            for (float u : {0.35f, 0.6f, 0.85f}) geo::SphereEx(Vector3Lerp(r0, r1, u), 0.075f, 4, 7, d);
        }
        for (float z : {0.34f, -0.40f}) geo::CylinderEx({s * 0.20f, 0.30f, z}, {s * 0.44f, 0.03f, z + 0.12f}, 0.075f, 0.055f, 8, g);
    }
    geo::Beam({-0.13f, 0.575f, 0.995f}, {0.13f, 0.575f, 0.995f}, 0.02f, 0.02f, DARK);
    rlPopMatrix();
}

struct Piece { const char *name, *story; Vector2 at; float yaw; void (*draw)(); float size; };
const Piece PIECES[MARS_PIECES] = {
    {"FIRST HABITAT", "A roof, air and a door that shuts. Nobody sleeps in the rocket any more.", {-14.0f, -24.0f}, 12.0f, Habitat, 4.0f},
    {"GREENHOUSE", "Tomatoes, lettuce, one very proud potato. It is the only green thing for a hundred million kilometres.", {13.0f, -23.0f}, -6.0f, Greenhouse, 4.5f},
    {"BIG ANTENNA", "Calls home in high definition. The answer still takes half an hour.", {27.0f, -34.0f}, 0.0f, Dish, 4.5f},
    {"FUEL PLANT", "Methane and oxygen out of ice and thin air. Now there is a way back.", {-31.0f, -29.0f}, 14.0f, FuelPlant, 6.0f},
    {"REAL LANDING PAD", "Concrete made of Mars, and lights. No more rocks flying about.", {0.0f, 0.0f}, 0.0f, nullptr, 9.0f},
    {"MORE HOUSES", "Two more homes and tunnels between them: visiting the neighbours no longer needs a space suit.", {-1.0f, -32.0f}, 0.0f, Houses, 5.5f},
    {"POWER STATION", "A small reactor and a big solar field. The lights stay on through the longest dust storm.", {-52.0f, -62.0f}, 0.0f, Reactor, 8.0f},
    {"WORKSHOP", "For rovers, robots, and everything else that sand gets into.", {-27.0f, -13.5f}, 24.0f, Workshop, 4.5f},
    {"THE FARM", "Three more halls of green. Strawberries by summer, and summer lasts six months here.", {33.0f, -19.5f}, -12.0f, Farm, 7.0f},
    {"CITY UNDER GLASS", "Trees, a pond, and people in shirts under the open sky of Mars.", {0.0f, -56.0f}, 0.0f, City, 13.0f},
    {"CATCH TOWER 2", "They built a tower. The next ships will not need legs.", {-60.0f, -34.0f}, 30.0f, Tower, 21.0f},
    {"THE GOLDEN AXOLOTL", "The town voted on who gets the first monument on Mars. It was not close.", {8.8f, -13.6f}, -14.0f, Axolotl, 2.6f},
};
const Color HOUSE[4] = {WHITE_C, {222, 204, 184, 255}, {206, 214, 220, 255}, {226, 190, 160, 255}};
const int MOST_HOUSES = 40;

Vector2 HouseAt(int i)          // round the city, ring after ring, the way to the pad stays free
{
    const int ring = i / 10;
    const float a = (25.0f + (i % 10) * 25.5f + 11.0f * (ring % 2)) * DEG2RAD + MY_PI * 0.5f + 0.35f, r = 15.0f + 4.6f * ring;
    return {r * cosf(a), -56.0f + r * sinf(a)};
}
void House(int i)
{
    const Vector2 p = HouseAt(i);
    const float r = 1.15f + 0.6f * Hash01(i * 5u + 3u), h = r * (0.75f + 0.5f * Hash01(i * 7u + 2u));
    At at(p.x, G, p.y, 360.0f * Hash01(i * 3u + 1u));
    HalfBall({0, 0, 0}, r, h, 20, HOUSE[i % 4]);
    for (int k = 0; k < 4; ++k) LitWindow(k * 1.5708f, r * 0.90f, h * 0.34f, 0.15f);
    geo::Cube({r * 0.9f * 0.707f, 0.32f, r * 0.9f * 0.707f}, 0.5f, 0.64f, 0.5f, ORANGE_C);
}
void DrawPiece(int i)
{
    const Piece &p = PIECES[i];
    if (!p.draw) return;
    At at(p.at.x, G, p.at.y, p.yaw);
    p.draw();
}
int Shown(const Simulation &s)      // including the new one, once it stands
{
    return s.marsBase + (SinceMars(s) >= MARS_LATER ? 1 : 0);
}
Vector2 NewAt(int landing)
{
    if (landing <= MARS_PIECES) return PIECES[landing - 1].at;
    return HouseAt(std::min(landing - MARS_PIECES - 1, MOST_HOUSES - 1));
}
void Banner(float x, float z, float k, float now, float wave)       // red, green, blue: the flag of Mars
{
    At at(x, G, z, -18.0f);
    geo::CylinderEx({0, -0.05f, 0}, {0, 0.98f * k, 0}, 0.013f, 0.010f, 7, WHITE_C);
    if (k < 0.98f) return;
    const Color c[3] = {{164, 62, 50, 255}, {84, 132, 82, 255}, {66, 96, 156, 255}};
    const int N = 12;
    auto z0 = [&](float u) { return wave * 0.05f * u * sinf(u * 6.5f - now * 5.0f) ; };
    for (int i = 0; i < N; ++i)
    {
        const float u0 = (float)i / N, u1 = (float)(i + 1) / N;
        geo::Beam({0.54f * u0, 0.79f - 0.03f * u0 * u0, z0(u0)}, {0.54f * u1 + 0.003f, 0.79f - 0.03f * u1 * u1, z0(u1)}, 0.010f, 0.33f, c[i * 3 / N]);
    }
}
} // namespace

// ------------------------------------------------------------------ what has been built so far
void LoadMarsBase(bool onDisk)
{
    g_disk = onDisk;
    if (!onDisk) return;
    std::ifstream in(savepath::Of(FILE_NAME));
    int n = 0;
    g_landings = in >> n && n >= 0 && n < 100000 ? n : 0;
}
int MarsLandings() { return g_landings; }
void CountMarsLanding()
{
    if (!g_disk) return;
    ++g_landings;
    std::ofstream(savepath::Of(FILE_NAME), std::ios::trunc) << g_landings << '\n';
}
const char *MarsPiece(int landing) { return landing < 1 ? "" : (landing <= MARS_PIECES ? PIECES[landing - 1].name : "A NEW HOUSE"); }
const char *MarsPieceStory(int landing) { return landing < 1 ? "" : (landing <= MARS_PIECES ? PIECES[landing - 1].story : "The town keeps growing. Twelve more people call this home."); }
int MarsPeople(int landings) { return 12 * landings; }
float SinceMars(const Simulation &s) { return OnMars(s) && s.landClock >= 0.0 ? (float)(s.clock - s.landClock) : -1.0f; }

const std::vector<ParkedRocket> &MarsShips(int level)
{
    static std::vector<ParkedRocket> ships;
    static int made = -1;
    if (made == level) return ships;
    made = level;
    ships.clear();
    auto stand = [&](float x, float z, float yaw, int serial, float wear) { ships.push_back({false, {x, G + LEG_HEIGHT, z}, yaw, wear, false, serial, 0.0f, 0}); };
    stand(-40.0f, -46.0f, 200.0f, 21, 2.0f);        // the first one came without people
    const Vector2 YARD[7] = {{46.0f, -40.0f}, {58.0f, -32.0f}, {56.0f, -50.0f}, {68.0f, -42.0f}, {66.0f, -60.0f}, {78.0f, -52.0f}, {76.0f, -70.0f}};
    for (int i = 0; i < std::min(level, 7); ++i) stand(YARD[i].x, YARD[i].y, 170.0f + 37.0f * i, 28 + level - i, 1.0f);
    return ships;
}

void DrawMarsSite(int level)
{
    if (!geo::Collecting()) return;
    { At at(0, G, 0); PadRing(level >= 5); }
    for (int i = 0; i < std::min(level, MARS_PIECES); ++i) DrawPiece(i);
    for (int i = 0; i < std::min(level - MARS_PIECES, MOST_HOUSES); ++i) House(i);

    // What the robots have set up before anybody came.
    { At at(-24.0f, G, -44.0f, 8.0f); SolarRows(3, 2); }
    { At at(-37.0f, G, -40.0f, 30.0f); Crates(11u, 9); }
    { At at(17.0f, G, -14.5f, 150.0f); Rover({196, 200, 204, 255}); }
    { At at(20.5f, G, -16.0f, 118.0f); Rover({206, 112, 58, 255}); }
    { At at(-12.0f, G, -12.5f); Mast(3.0f); }
    { At at(12.0f, G, -9.5f); Mast(3.0f); }
    if (level == 0) { At at(6.0f, G, -17.0f, -20.0f); Crates(23u, 8); }
    for (const ParkedRocket &p : MarsShips(level)) { At at(p.pos.x, p.pos.y, p.pos.z, p.yaw); for (int i = 0; i < 4; ++i) DrawLeg((45.0f + 90.0f * i) * DEG2RAD, 1.0f); }

    // Pipes and cables between the pieces.
    auto line = [&](float x0, float z0, float x1, float z1, float r, Color c) { geo::CylinderEx({x0, G + r + 0.03f, z0}, {x1, G + r + 0.03f, z1}, r, r, 6, c); };
    if (level >= 1) line(-24.0f, -43.0f, -15.5f, -27.0f, 0.05f, DARK);
    if (level >= 4) { line(-27.0f, -27.0f, -9.5f, -6.0f, 0.10f, METAL_C); line(-27.0f, -26.6f, -9.2f, -5.6f, 0.07f, ORANGE_C); }
    if (level >= 6) { line(-11.5f, -25.0f, -6.0f, -31.0f, 0.34f, WHITE_C); line(5.0f, -31.0f, 9.0f, -24.0f, 0.34f, WHITE_C); }
    if (level >= 7) line(-48.0f, -60.0f, -26.0f, -46.0f, 0.06f, DARK);
    if (level >= 10) line(0.0f, -43.5f, 0.0f, -35.0f, 0.36f, WHITE_C);

    // One flag for every crew.
    for (int i = 0; i < std::min(level, 16); ++i) Banner(-10.2f - 0.95f * (i % 8), 3.4f + 1.1f * (i / 8), 1.0f, i * 0.7f, 1.0f);

    for (int i = 0; i < 260; ++i)
    {
        const float a = Hash01(i * 5u + 900u) * 2.0f * MY_PI, r = 13.0f + 150.0f * powf(Hash01(i * 5u + 901u), 0.75f), x = r * cosf(a), z = r * sinf(a), k = 0.10f + 0.75f * powf(Hash01(i * 5u + 902u), 3.0f);
        bool free = fabsf(x) > 26.0f || z > -9.0f || z < -22.0f;            // not on the road
        for (const Piece &p : PIECES) if (Vector2Distance({x, z}, p.at) < p.size + 3.0f) free = false;
        for (const ParkedRocket &p : MarsShips(7)) if (Vector2Distance({x, z}, {p.pos.x, p.pos.z}) < 4.0f) free = false;
        if (Vector2Distance({x, z}, {-24.0f, -47.0f}) < 9.0f || Vector2Distance({x, z}, {0.0f, -56.0f}) < 30.0f || Vector2Distance({x, z}, {-40.0f, -68.0f}) < 14.0f || !free) continue;
        At at(x, G + 0.18f * k, z, 360.0f * Hash01(i * 5u + 903u));
        rlScalef(1.0f, 0.68f, 0.85f);
        geo::SphereEx({0, 0, 0}, k, 4, 6, Hash01(i * 3u) < 0.5f ? Color{126, 74, 52, 255} : Color{108, 66, 50, 255});
    }
}

void DrawMarsLife(const Simulation &s, float now, Vector3 eye)
{
    const float since = SinceMars(s);
    // A rover on its rounds between the pad and the houses. While a ship comes in it waits at the far end.
    {
        const bool wait = since < 6.0f && s.orbit == ORB_NONE;
        const float a = wait ? 0.2f : now * 0.085f, x = 21.0f * cosf(a), z = -16.6f + 2.6f * sinf(a), dx = -21.0f * sinf(a), dz = 2.6f * cosf(a);
        if (s.marsBase >= 1) { At at(x, G + 0.012f * sinf(now * 9.0f), z, -atan2f(dz, dx) * RAD2DEG); Rover({226, 228, 230, 255}); }
    }
    if (since >= 0.0f)
    {
        const Vector3 at = {s.moonX, G, 0.0f};
        DrawMoonCrew(at, since, -1.0f, -1.0f, now, eye, true);
        const float up = Smooth01((since - 32.5f) / 3.5f);
        if (up > 0.0f) Banner(at.x + MOON_FLAG.x, MOON_FLAG.z, up, now, 1.0f);
        const float set = Smooth01((since - 31.0f) / 1.0f);
        if (set > 0.0f) { At box(at.x + MOON_GEAR.x, G, MOON_GEAR.z, 24.0f); geo::Cube({0, 0.10f * set, 0}, 0.24f, 0.20f * set, 0.18f, GOLD_C); geo::Cylinder({0, 0.2f * set, 0}, 0.008f, 0.012f, 0.5f * set, 5, METAL_C); }
    }
    DrawMarsPeople(Shown(s), since, now, eye);

    // The new piece rises where the cargo was brought.
    if (since >= MARS_LATER)
    {
        const int n = s.marsBase + 1;
        const float k = Smooth01((since - MARS_LATER - 1.0f) / 3.2f);
        const Vector2 p = NewAt(n);
        if (k > 0.01f && n <= MARS_PIECES + MOST_HOUSES)
        {
            rlPushMatrix();
            rlTranslatef(p.x, G, p.y);
            rlScalef(0.55f + 0.45f * k, k, 0.55f + 0.45f * k);
            rlTranslatef(-p.x, -G, -p.y);
            if (n == 5) { At at(0, G + 0.005f, 0); PadRing(true); }
            else if (n <= MARS_PIECES) DrawPiece(n - 1);
            else House(n - MARS_PIECES - 1);
            rlPopMatrix();
        }
    }
}

void DrawCruiseWings(const Simulation &s, float roll)
{
    if (s.realm != REALM_SUN || s.shipCrashed) return;
    const float day = (float)((s.clock - s.leftEarth) / 86400.0), left = (float)((s.marsDue - s.clock) / 86400.0), k = Smooth01((day - 0.35f) / 0.25f) * Smooth01((left - 1.0f) / 1.2f);
    if (k <= 0.01f) return;
    rlPushMatrix();
    rlTranslatef(s.shipX, s.shipY + SHIP_HEIGHT * 0.5f, 0.0f);
    rlRotatef(-s.shipPitch * RAD2DEG, 0.0f, 0.0f, 1.0f);
    rlRotatef(roll * RAD2DEG, 0.0f, 1.0f, 0.0f);
    rlTranslatef(0.0f, 0.75f - SHIP_HEIGHT * 0.5f, 0.0f);
    for (int side = -1; side <= 1; side += 2)
    {
        geo::CylinderEx({side * 0.9f, 0, 0}, {side * (1.5f + 0.7f * k), 0, 0}, 0.06f, 0.05f, 8, METAL_C);
        // Folded like a paper fan until it is stretched out.
        const int N = 9;
        const float w = 0.98f, a = LerpF(84.0f, 5.0f, k) * DEG2RAD;
        float x = side * (1.5f + 0.7f * k), z = 0.0f;
        for (int i = 0; i < N; ++i)
        {
            const float up = i % 2 ? -1.0f : 1.0f, x1 = x + side * w * cosf(a), z1 = z + up * w * sinf(a);
            { geo::Surface skin(geo::SOLAR); geo::Beam({x, 0, z}, {x1, 0, z1}, 0.025f, 2.5f, {30, 42, 92, 255}); }
            geo::CylinderEx({x1, -1.26f, z1}, {x1, 1.26f, z1}, 0.022f, 0.022f, 6, GOLD_C);
            x = x1; z = z1;
        }
        geo::Beam({side * (1.5f + 0.7f * k), 0, -0.04f}, {x, 0, -0.04f}, 0.03f, 0.05f, METAL_C);
    }
    rlPopMatrix();
}

void MarsLamps(const Simulation &s, float night, std::vector<PointLight> &lights)
{
    if (night < 0.05f) return;
    const float k = 2.6f * night;
    if (Shown(s) >= 5) lights.push_back({{0.0f, G + 6.0f, 6.0f}, 24.0f, {0.95f * k, 0.95f * k, 1.0f * k}});
    if (Shown(s) >= 1) lights.push_back({{-12.0f, G + 3.0f, -17.0f}, 15.0f, {1.0f * k, 0.72f * k, 0.44f * k}});
    if (Shown(s) >= 10) lights.push_back({{0.0f, G + 5.4f, -56.0f}, 24.0f, {1.1f * k, 0.95f * k, 0.70f * k}});
}

void DrawMarsLights(const Simulation &s, float night, float fade, float now)
{
    const int level = Shown(s);
    const float blink = powf(0.5f + 0.5f * sinf(now * 2.6f), 3.0f) * fade * LerpF(0.45f, 1.0f, night), k = night * fade;
    auto red = [&](float x, float y, float z) { render::Lamp({x, G + y, z}, 0.35f, {255, 50, 40, 255}, blink, 2.0f); };
    red(-12.0f, 3.05f, -12.5f); red(12.0f, 3.05f, -9.5f);
    if (level >= 11) red(-60.0f, 33.0f, -34.0f);
    // The lights round the pad run towards the ship that comes in.
    const bool coming = MarsScene(s) && s.orbit == ORB_NONE && !s.marsLanded && !s.shipCrashed;
    const int n = level >= 5 ? 24 : 8;
    for (int i = 0; i < n; ++i)
    {
        const float a = (i + 0.5f) * 2.0f * MY_PI / n, r = n == 24 ? 8.55f : 8.0f, run = coming ? powf(0.5f + 0.5f * sinf(now * 7.0f - a * 4.0f), 4.0f) : 0.45f;
        const Color c = n == 24 ? Color{170, 214, 255, 255} : Color{255, 150, 40, 255};
        const Vector3 p = {r * cosf(a), G + 0.20f, r * sinf(a)};
        render::Lamp(p, 0.30f, c, fade * run * LerpF(0.55f, 1.0f, night), 1.7f);
        if (k > 0.04f) render::Glow(p, 1.6f, c, 0.25f * k * run);
    }
    if (k < 0.04f) return;
    if (level >= 5) for (int i = 0; i < 4; ++i) { const float a = (45.0f + 90.0f * i) * DEG2RAD; const Vector3 p = {12.7f * cosf(a), G + 5.0f, 12.7f * sinf(a)}; render::Lamp(p, 0.8f, {255, 246, 226, 255}, 0.8f * k, 1.7f); render::Glow(p, 4.0f, {255, 246, 226, 255}, 0.13f * k); }
    if (level >= 1) render::Glow({-14.0f, G + 1.6f, -21.0f}, 6.0f, WARM, 0.12f * k);
    if (level >= 2) render::Glow({13.0f, G + 1.3f, -22.6f}, 7.0f, GROW, 0.20f * k);
    if (level >= 6) render::Glow({0.0f, G + 1.6f, -30.0f}, 7.5f, WARM, 0.12f * k);
    if (level >= 8) render::Glow({-27.0f, G + 1.2f, -13.0f}, 4.5f, WARM, 0.20f * k);
    if (level >= 9) render::Glow({33.0f, G + 1.3f, -23.0f}, 10.0f, GROW, 0.20f * k);
    if (level >= 10) { render::Glow({0.0f, G + 4.0f, -56.0f}, 17.0f, {255, 232, 190, 255}, 0.24f * k); render::Lamp({0.0f, G + 5.4f, -56.0f}, 1.2f, {255, 240, 206, 255}, 0.9f * k, 2.0f); }
}

void DrawMarsDust(const Simulation &s)
{
    if (!MarsScene(s) || s.shipCrashed || s.realm != REALM_MARS) return;
    // There is some air here: it rolls outwards in clouds and hangs about for a while.
    const float since = SinceMars(s), h = std::max(s.shipY - G - LEG_HEIGHT, 0.0f), k = since >= 0.0f ? 0.0f : s.shipThrottleActual * (1.0f - Smooth01((h - 4.0f) / 44.0f));
    const float after = since >= 0.0f ? 1.0f - Smooth01(since / 9.0f) : 0.0f, amount = std::max(ClampF(k * 1.9f, 0.0f, 1.0f), after);
    if (amount < 0.01f) return;
    const float t = s.missionTime, x = s.shipX - sinf(s.shipPitch) * h * 0.8f, spread = since >= 0.0f ? 1.0f + since * 0.16f : 1.0f, paved = s.marsBase >= 5 ? 0.45f : 1.0f;
    const Vector3 sun = render::Env().sunDir;
    const float dark = LerpF(1.0f, 0.22f, render::Env().night);
    for (int i = 0; i < 300; ++i)
    {
        const unsigned id = (unsigned)i * 97u;
        const float life = 1.5f + 1.7f * Hash01(id + 1u), cycle = std::min(t, t - std::max(since, 0.0f) + 0.35f * std::max(since, 0.0f)) / life + Hash01(id + 2u), u = cycle - floorf(cycle);
        const unsigned turn = id + 7919u * (unsigned)(int)floorf(cycle);
        const float a = 6.2832f * Hash01(turn + 3u), streak = 0.5f + 0.5f * Smooth01((sinf(a * 5.0f + t * 0.3f) + 0.5f) / 1.2f);
        const float r = (1.4f + sqrtf(u) * (15.0f + 13.0f * Hash01(turn + 4u))) * spread, y = 0.2f + r * (0.03f + 0.13f * Hash01(turn + 5u) * Hash01(turn + 6u)) + 2.6f * u * u * Hash01(turn + 7u);
        const float lit = (0.72f + 0.28f * (cosf(a) * sun.x + sinf(a) * sun.z)) * dark;
        render::Smoke({x + r * cosf(a) + s.windNow * u * 1.5f, G + y, r * sinf(a)}, 0.9f + r * 0.13f, {(unsigned char)(206.0f * lit), (unsigned char)(146.0f * lit), (unsigned char)(106.0f * lit), 255},
                      amount * streak * paved * 0.40f * (1.0f - u) * (1.0f - u) * Smooth01(u / 0.10f), turn);
    }
}

bool MarsCamera(Camera3D &c, const Simulation &s)
{
    const float t = SinceMars(s);
    if (t < MARS_LATER) return t > 0.0f && MoonwalkCamera(c, s);
    if (t > MARS_DONE || s.shipRemote) return false;
    const int n = s.marsBase + 1;
    const float size = n <= MARS_PIECES ? PIECES[n - 1].size : 2.2f, u = (t - MARS_LATER) / (MARS_DONE - MARS_LATER);
    const Vector2 p = NewAt(n);
    // From the side of the pad, a little round it; the pad itself with the ship on it, from the front.
    const float to = n == 5 ? 0.35f : atan2f(-p.x, 8.0f - p.y), a = to + 0.55f - 0.70f * u, d = size * (2.5f - 0.35f * u) + 2.5f;
    c.up = {0, 1, 0};
    c.position = {p.x + d * sinf(a), G + 0.6f + size * (0.55f + 0.20f * u), p.y + d * cosf(a)};
    c.target = {p.x, G + size * (n == 11 ? 0.62f : 0.36f), p.y};
    c.fovy = 48.0f;
    return true;
}

void DrawMarsLater(const Simulation &s, int sw, int sh)
{
    const float t = SinceMars(s) - MARS_LATER, a = Smooth01((t + 0.9f) / 0.7f) * (1.0f - Smooth01((t - 0.7f) / 0.9f));
    if (SinceMars(s) < 0.0f || s.shipRemote) return;
    if (a > 0.0f)
    {
        DrawRectangle(0, 0, sw, sh, Fade(BLACK, a));
        BoldText("30 SOLS LATER", sw * 0.5f, sh * 0.46f, ClampF(sh / 26.0f, 20.0f, 44.0f), Fade(WHITE, a), ALIGN_CENTER);
    }
    const float in = Smooth01((t - 3.0f) / 0.6f) * (1.0f - Smooth01((t - (MARS_DONE - MARS_LATER) + 0.9f) / 0.7f));
    if (in <= 0.0f) return;
    const int n = s.marsBase + 1, w = 560, x = sw / 20, y = sh - sh / 5 - 84;
    DrawRectangle(x, y, w, 96, Fade({6, 10, 16, 255}, 0.72f * in));
    DrawRectangle(x, y, 4, 96, Fade({236, 128, 70, 255}, in));
    UiText(TextFormat("NEW ON MARS   -   LANDING %d", n), x + 20, y + 10, 14, Fade({236, 150, 100, 255}, in));
    UiText(MarsPiece(n), x + 20, y + 27, 26, Fade(WHITE, in));
    UiParagraph(MarsPieceStory(n), x + 20, y + 57, w - 36, 14, Fade({170, 184, 198, 255}, in));
}