// The things between the things: what a launch site is full of once people have worked on it for
// years. All of it stands still, so it is built once and costs next to nothing to draw.

#include "starbase.h"
#include "starbase_parts.h"
#include "site.h"
#include "util.h"
#include "raymath.h"
#include "geo_draw.h"

namespace
{
using namespace parts;

const Color PORCELAIN = {122, 92, 78, 255}, GRID_GREEN = {104, 118, 112, 255}, WOOD = {150, 116, 78, 255}, FIRE_RED = {190, 34, 28, 255};
const Color SIGN_GREEN = {22, 96, 62, 255}, WHITE_P = {236, 238, 240, 255}, FROSTED = {206, 222, 232, 255}, CABIN = {226, 228, 230, 255};

void Rail(float x0, float z0, float x1, float z1, float h, Color c)       // two bars on posts
{
    const float len = hypotf(x1 - x0, z1 - z0);
    const int n = std::max(1, (int)(len / 0.8f));
    for (int i = 0; i <= n; ++i) { const float t = (float)i / n; Bar({LerpF(x0, x1, t), 0.0f, LerpF(z0, z1, t)}, {LerpF(x0, x1, t), h, LerpF(z0, z1, t)}, 0.025f, c); }
    for (float k : {0.55f, 1.0f}) Bar({x0, h * k, z0}, {x1, h * k, z1}, 0.022f, c);
}
void Bollard(float x, float z)
{
    DrawCylinder({x, 0, z}, 0.055f, 0.055f, 0.27f, 8, YELLOW_P);
    DrawCylinder({x, 0.19f, z}, 0.057f, 0.057f, 0.035f, 8, RUBBER);
}
void Insulator(Vector3 p, float h, float r)       // a stack of porcelain plates, standing
{
    DrawCylinder(p, r * 0.5f, r * 0.5f, h, 6, PORCELAIN);
    for (int k = 0; k < 4; ++k) DrawCylinder({p.x, p.y + h * (0.12f + 0.22f * k), p.z}, r * 0.55f, r, h * 0.09f, 8, PORCELAIN);
}
void Wire(Vector3 a, Vector3 b, float sag, int n, float w)
{
    Vector3 p = a;
    for (int i = 1; i <= n; ++i)
    {
        const float t = (float)i / n;
        const Vector3 q = {LerpF(a.x, b.x, t), LerpF(a.y, b.y, t) - 4.0f * sag * t * (1.0f - t), LerpF(a.z, b.z, t)};
        Bar(p, q, w, RUBBER);
        p = q;
    }
}

// ------------------------------------------------------------------ power
void Transformer()
{
    { geo::Surface skin(geo::CONCRETE_SKIN); Slab(-0.95f, 0.95f, 0.0f, 0.14f, -0.75f, 0.75f, CONCRETE); }
    {
        geo::Surface skin(geo::PAINT_SKIN);
        Slab(-0.60f, 0.60f, 0.14f, 1.02f, -0.34f, 0.34f, GRID_GREEN);
        Slab(-0.64f, 0.64f, 1.02f, 1.07f, -0.38f, 0.38f, GRID_GREEN);
        for (int s = -1; s <= 1; s += 2) for (int k = 0; k < 8; ++k) Slab(-0.53f + k * 0.15f, -0.50f + k * 0.15f, 0.24f, 0.94f, std::min(s * 0.34f, s * 0.60f), std::max(s * 0.34f, s * 0.60f), GRID_GREEN);
        DrawCylinderEx({-0.52f, 1.42f, -0.20f}, {0.30f, 1.42f, -0.20f}, 0.13f, 0.13f, 12, GRID_GREEN);
    }
    for (float x : {-0.36f, 0.14f}) Bar({x, 1.07f, -0.20f}, {x, 1.32f, -0.20f}, 0.05f, STEEL_MD);
    for (int k = -1; k <= 1; ++k) Insulator({k * 0.36f, 1.07f, 0.14f}, 0.42f, 0.07f);
    Slab(0.60f, 0.78f, 0.40f, 0.86f, -0.18f, 0.18f, STEEL_MD);
}
void Substation()
{
    At at(-16.0f, G, -34.0f);
    for (int i = 0; i < 2; ++i) { At t(-2.3f + 4.6f * i, 0.0f, 0.4f); Transformer(); }
    { geo::Surface skin(geo::CONCRETE_SKIN); Slab(-0.10f, 0.10f, 0.0f, 1.75f, -0.75f, 1.55f, CONCRETE); }          // a wall in case one of them burns
    // The frame the lines hang from, bars on their posts, a small house with the switches.
    for (int s = -1; s <= 1; s += 2) Lattice({s * 4.3f, 0.0f, 3.0f}, {s * 4.3f, 4.1f, 3.0f}, 0.40f, 6, 0.045f, GALV, 0.0f);
    Lattice({-4.5f, 4.1f, 3.0f}, {4.5f, 4.1f, 3.0f}, 0.36f, 11, 0.045f, GALV, 0.0f);
    for (int k = 0; k < 6; ++k)
    {
        const float x = (k < 3 ? -2.3f : 2.3f) + (k % 3 - 1) * 0.36f, xt = (k < 3 ? -2.3f : 2.3f) + (k % 3 - 1) * 0.80f;
        Insulator({xt, 3.44f, 3.0f}, 0.46f, 0.07f);
        Wire({xt, 3.44f, 3.0f}, {xt, 1.62f, 1.75f}, 0.10f, 4, 0.018f);
        Wire({xt, 1.62f, 1.75f}, {x, 1.49f, 0.54f}, 0.06f, 3, 0.018f);
    }
    for (int k = 0; k < 3; ++k) DrawCylinderEx({-3.9f, 1.62f, 1.75f + 0.22f * k}, {3.9f, 1.62f, 1.75f + 0.22f * k}, 0.028f, 0.028f, 6, GALV);
    for (float x : {-3.7f, 0.0f, 3.7f})
    {
        for (int k = 0; k < 3; ++k) Insulator({x, 1.22f, 1.75f + 0.22f * k}, 0.38f, 0.055f);
        Slab(x - 0.06f, x + 0.06f, 0.0f, 1.22f, 1.90f, 2.02f, GALV);
        Slab(x - 0.07f, x + 0.07f, 1.17f, 1.22f, 1.65f, 2.28f, GALV);
    }
    { geo::Surface skin(geo::CLADDING); Slab(-3.4f, 1.2f, 0.12f, 0.92f, -3.4f, -2.1f, CABIN); }
    Slab(-3.5f, 1.3f, 0.92f, 1.00f, -3.5f, -2.0f, STEEL_MD);
    Slab(-3.4f, 1.2f, 0.0f, 0.12f, -3.4f, -2.1f, STEEL_DK);
    for (float x : {-2.9f, 0.5f}) Slab(x - 0.14f, x + 0.14f, 0.12f, 0.66f, -2.1f, -2.07f, STEEL_MD);
    for (float x : {-2.0f, -1.2f, -0.4f}) { Slab(x - 0.24f, x + 0.24f, 0.30f, 0.74f, -2.1f, -1.92f, GREY_WALL); for (int k = 0; k < 4; ++k) Slab(x - 0.20f, x + 0.20f, 0.36f + 0.09f * k, 0.39f + 0.09f * k, -1.92f, -1.90f, STEEL_DK); }
    for (int k = 0; k < 4; ++k) { geo::Surface skin(geo::PAINT_SKIN); Slab(2.0f + k * 0.55f, 2.48f + k * 0.55f, 0.06f, 0.78f, -3.2f, -2.5f, GRID_GREEN); Slab(2.05f + k * 0.55f, 2.43f + k * 0.55f, 0.12f, 0.72f, -2.5f, -2.48f, {88, 100, 95, 255}); }
    // Fence, with the yellow plates that tell to keep out.
    Rail(-5.2f, -4.2f, 5.2f, -4.2f, 0.62f, GALV); Rail(5.2f, -4.2f, 5.2f, 4.2f, 0.62f, GALV); Rail(-5.2f, 4.2f, -0.7f, 4.2f, 0.62f, GALV); Rail(0.7f, 4.2f, 5.2f, 4.2f, 0.62f, GALV); Rail(-5.2f, -4.2f, -5.2f, 4.2f, 0.62f, GALV);
    for (float x : {-3.2f, 3.2f}) for (int s = -1; s <= 1; s += 2) DrawCube({x, 0.40f, s * 4.23f}, 0.26f, 0.20f, 0.02f, YELLOW_P);
}
void PowerLine()       // wooden poles along the highway, and where the cable goes under the ground
{
    const float X = site::HIGHWAY_X - 3.9f;
    Vector3 last[3] = {};
    for (int i = 0; i < 10; ++i)
    {
        const float z = -147.0f + 13.6f * i;
        DrawCylinder({X, G, z}, 0.055f, 0.085f, 5.6f, 7, {104, 84, 64, 255});
        Bar({X - 0.72f, G + 5.20f, z}, {X + 0.72f, G + 5.20f, z}, 0.09f, {104, 84, 64, 255});
        for (int s = -1; s <= 1; s += 2) Bar({X + s * 0.45f, G + 5.18f, z}, {X, G + 4.78f, z}, 0.030f, GALV);
        for (int k = 0; k < 3; ++k)
        {
            const Vector3 p = {X + (k - 1) * 0.62f, G + 5.24f + (k == 1 ? 0.34f : 0.0f), z}, top = {p.x, p.y + 0.18f, z};
            Insulator(p, 0.18f, 0.05f);
            if (i) Wire(last[k], top, 0.55f, 7, 0.018f);
            last[k] = top;
        }
        if (i % 3 == 1) { geo::Surface skin(geo::PAINT_SKIN); DrawCylinder({X + 0.24f, G + 3.9f, z}, 0.15f, 0.15f, 0.52f, 12, GREY_WALL); }
        if (i == 9)
        {
            for (int k = 0; k < 3; ++k) Bar({X + 0.10f, G, z - 0.05f + 0.05f * k}, {X + 0.10f, G + 4.7f, z - 0.05f + 0.05f * k}, 0.035f, RUBBER);
            Bar({X, G + 5.0f, z}, {X, G, z + 2.6f}, 0.018f, GALV);
        }
    }
}
void Generator(float x, float z, float yaw)
{
    At at(x, G, z, yaw);
    Slab(-0.85f, 0.85f, 0.06f, 0.14f, -0.32f, 0.32f, STEEL_DK);
    { geo::Surface skin(geo::PAINT_SKIN); Slab(-0.80f, 0.80f, 0.14f, 0.72f, -0.30f, 0.30f, {234, 200, 60, 255}); }
    for (int s = -1; s <= 1; s += 2) for (int k = 0; k < 6; ++k) Slab(-0.70f, -0.20f, 0.24f + 0.07f * k, 0.27f + 0.07f * k, s * 0.303f - 0.004f, s * 0.303f + 0.004f, STEEL_DK);
    Slab(0.10f, 0.42f, 0.30f, 0.58f, 0.296f, 0.308f, STEEL_DK);
    DrawCylinder({-0.55f, 0.72f, 0}, 0.045f, 0.045f, 0.20f, 8, STEEL_MD);
    Pipe({{0.80f, 0.20f, 0.1f}, {1.05f, 0.03f, 0.15f}, {1.9f, 0.03f, 0.55f}}, 0.022f, RUBBER);
}
void LightTower(float x, float z, float yaw)       // on its trailer, wound up
{
    At at(x, G, z, yaw);
    { geo::Surface skin(geo::PAINT_SKIN); Slab(-0.42f, 0.42f, 0.12f, 0.46f, -0.24f, 0.24f, YELLOW_P); }
    Bar({0.42f, 0.14f, 0}, {0.95f, 0.12f, 0}, 0.05f, STEEL_DK);
    for (int s = -1; s <= 1; s += 2) { Wheel(-0.05f, 0.09f, s * 0.29f, 0.09f, 0.06f); Bar({s * 0.36f, 0.14f, -0.5f}, {s * 0.36f, 0.14f, 0.5f}, 0.04f, STEEL_DK); for (int e = -1; e <= 1; e += 2) Bar({s * 0.36f, 0.0f, e * 0.5f}, {s * 0.36f, 0.16f, e * 0.5f}, 0.04f, STEEL_DK); }
    Bar({0.28f, 0.40f, 0}, {0.28f, 1.35f, 0}, 0.085f, GALV); Bar({0.28f, 1.30f, 0}, {0.28f, 2.15f, 0}, 0.062f, GALV); Bar({0.28f, 2.10f, 0}, {0.28f, 2.75f, 0}, 0.042f, GALV);
    Bar({0.28f, 2.72f, -0.36f}, {0.28f, 2.72f, 0.36f}, 0.035f, STEEL_DK);
    for (int k = 0; k < 4; ++k)
    {
        const float lz = -0.30f + 0.20f * k;
        DrawCube({0.32f, 2.64f, lz}, 0.07f, 0.15f, 0.16f, STEEL_DK);
        geo::Glowing on(0.9f);
        DrawCube({0.362f, 2.635f, lz}, 0.012f, 0.12f, 0.13f, {240, 246, 255, 255});
    }
}

// ------------------------------------------------------------------ propellant and water
void Vaporiser(float x, float z)       // tall tubes with fins: air warms the liquid until it is gas
{
    At at(x, G, z);
    { geo::Surface skin(geo::CONCRETE_SKIN); Slab(-0.66f, 0.66f, 0.0f, 0.12f, -0.66f, 0.66f, CONCRETE); }
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j)
        {
            const float px = -0.45f + 0.30f * i, pz = -0.45f + 0.30f * j;
            Slab(px - 0.115f, px + 0.115f, 0.34f, 3.3f, pz - 0.008f, pz + 0.008f, FROSTED);
            Slab(px - 0.008f, px + 0.008f, 0.34f, 3.3f, pz - 0.115f, pz + 0.115f, FROSTED);
        }
    for (int s = -1; s <= 1; s += 2)
        for (int e = -1; e <= 1; e += 2) Bar({s * 0.60f, 0.1f, e * 0.60f}, {s * 0.60f, 3.4f, e * 0.60f}, 0.05f, GALV);
    for (float y : {0.34f, 1.85f, 3.36f}) for (int s = -1; s <= 1; s += 2) { Bar({-0.60f, y, s * 0.60f}, {0.60f, y, s * 0.60f}, 0.045f, GALV); Bar({s * 0.60f, y, -0.60f}, {s * 0.60f, y, 0.60f}, 0.045f, GALV); }
    for (int i = 0; i < 4; ++i) { DrawCylinderEx({-0.45f + 0.30f * i, 3.32f, -0.47f}, {-0.45f + 0.30f * i, 3.32f, 0.47f}, 0.03f, 0.03f, 6, GALV); DrawCylinderEx({-0.45f + 0.30f * i, 0.30f, -0.47f}, {-0.45f + 0.30f * i, 0.30f, 0.47f}, 0.03f, 0.03f, 6, WHITE_P); }
}
void Vaporisers()
{
    for (int i = 0; i < 6; ++i) Vaporiser(18.0f + 1.85f * i, -22.0f);
    Pipe({{17.2f, G + 0.30f, -21.1f}, {28.4f, G + 0.30f, -21.1f}, {28.4f, G + 0.30f, -13.4f}, {27.3f, G + 0.30f, -13.4f}}, 0.07f, WHITE_P);
    Pipe({{17.2f, G + 3.60f, -22.9f}, {29.0f, G + 3.60f, -22.9f}, {29.0f, G + 0.26f, -22.9f}, {29.0f, G + 0.26f, -10.6f}}, 0.07f, CH4_RED);
    for (int i = 0; i < 6; ++i) Bar({18.0f + 1.85f * i, G + 3.32f, -22.47f}, {18.0f + 1.85f * i, G + 3.60f, -22.9f}, 0.06f, CH4_RED);
}
void WaterCannon(float x, float z, float yaw)
{
    At at(x, G, z, yaw);
    { geo::Surface skin(geo::CONCRETE_SKIN); Slab(-0.34f, 0.34f, 0.0f, 0.10f, -0.34f, 0.34f, CONCRETE); }
    DrawCylinder({0, 0.10f, 0}, 0.075f, 0.095f, 0.58f, 10, FIRE_RED);
    DrawSphereEx({0, 0.72f, 0}, 0.115f, 6, 10, FIRE_RED);
    DrawCylinderEx({0, 0.72f, 0}, {0.72f, 1.06f, 0}, 0.062f, 0.050f, 10, FIRE_RED);
    DrawCylinderEx({0.72f, 1.06f, 0}, {0.92f, 1.155f, 0}, 0.050f, 0.080f, 10, {60, 62, 66, 255});
    DrawCylinderEx({0, 0.34f, -0.17f}, {0, 0.34f, -0.13f}, 0.10f, 0.10f, 10, YELLOW_P);
    Bar({0, 0.34f, -0.15f}, {0, 0.34f, 0.0f}, 0.03f, STEEL_DK);
}
void Hydrant(float x, float z)
{
    DrawCylinder({x, G, z}, 0.045f, 0.060f, 0.19f, 8, FIRE_RED);
    DrawSphereEx({x, G + 0.19f, z}, 0.050f, 5, 8, FIRE_RED);
    DrawCylinderEx({x - 0.085f, G + 0.13f, z}, {x + 0.085f, G + 0.13f, z}, 0.026f, 0.026f, 6, WHITE_P);
}

// ------------------------------------------------------------------ the laydown yard
void SteelCoil(float x, float z)       // what the rings are rolled from: 1.8 m wide, some ten tons
{
    {
        geo::Surface skin(geo::STEEL_SKIN);
        DrawCylinderEx({x, 0.42f, z - 0.215f}, {x, 0.42f, z + 0.215f}, 0.36f, 0.36f, 24, {198, 203, 208, 255});
    }
    for (int s = -1; s <= 1; s += 2)
    {
        for (float r : {0.30f, 0.24f}) DrawCylinderEx({x, 0.42f, z + s * 0.210f}, {x, 0.42f, z + s * (0.224f - 0.02f * (0.36f - r))}, r, r, 20, r > 0.27f ? Color{150, 155, 161, 255} : Color{176, 181, 187, 255});
        DrawCylinderEx({x, 0.42f, z + s * 0.212f}, {x, 0.42f, z + s * 0.228f}, 0.14f, 0.14f, 14, {26, 28, 31, 255});
        Slab(x + s * 0.24f - 0.07f, x + s * 0.24f + 0.07f, 0.0f, 0.18f, z - 0.24f, z + 0.24f, WOOD);
    }
    Slab(x - 0.365f, x + 0.365f, 0.40f, 0.44f, z - 0.03f, z + 0.03f, STEEL_DK);
}
void PipeRack(float x, float z, float r, Color c, int most)
{
    At at(x, 0.0f, z);
    for (int e = -1; e <= 1; e += 2) { Slab(-0.75f, 0.75f, 0.0f, 0.10f, e * 1.1f - 0.06f, e * 1.1f + 0.06f, STEEL_DK); for (int s = -1; s <= 1; s += 2) Slab(s * 0.72f - 0.04f, s * 0.72f + 0.04f, 0.0f, 0.95f, e * 1.1f - 0.05f, e * 1.1f + 0.05f, STEEL_DK); }
    for (int row = 0; row < 5; ++row)
    {
        const int n = std::min(most, (int)(1.34f / (2.0f * r))) - row;
        for (int i = 0; i < n; ++i)
        {
            const float px = (i - 0.5f * (n - 1)) * 2.0f * r, py = 0.10f + r + row * 1.74f * r, off = 0.12f * (Hash01((unsigned)(row * 17 + i * 5 + (int)(x * 9.0f + 300.0f))) - 0.5f);
            DrawCylinderEx({px, py, -1.65f + off}, {px, py, 1.65f + off}, r * 0.98f, r * 0.98f, 9, c);
            for (int s = -1; s <= 1; s += 2) DrawCylinderEx({px, py, s * 1.645f + off}, {px, py, s * 1.655f + off}, r * 0.78f, r * 0.78f, 9, {20, 22, 25, 255});
        }
    }
}
void CableReel(float x, float z, float yaw, float r)
{
    At at(x, 0.0f, z, yaw);
    for (int s = -1; s <= 1; s += 2) { DrawCylinderEx({0, r, s * 0.20f - 0.02f}, {0, r, s * 0.20f + 0.02f}, r, r, 18, WOOD); DrawCylinderEx({0, r, s * 0.225f - 0.004f}, {0, r, s * 0.225f + 0.004f}, 0.06f, 0.06f, 8, STEEL_DK); }
    DrawCylinderEx({0, r, -0.18f}, {0, r, 0.18f}, r * 0.74f, r * 0.74f, 16, {26, 28, 32, 255});
}
void Skip(float x, float z, float yaw, Color c)     // for rubbish, open at the top
{
    At at(x, 0.0f, z, yaw);
    const Vector2 side[4] = {{-0.62f, 0.06f}, {0.62f, 0.06f}, {0.88f, 0.52f}, {-0.88f, 0.52f}};
    geo::Prism(side, 4, -0.42f, -0.39f, c); geo::Prism(side, 4, 0.39f, 0.42f, c);
    Slab(-0.62f, 0.62f, 0.06f, 0.09f, -0.42f, 0.42f, c);
    for (int s = -1; s <= 1; s += 2) { geo::Beam({s * 0.62f, 0.07f, 0}, {s * 0.88f, 0.52f, 0}, 0.80f, 0.03f, c); Bar({-0.88f, 0.52f, s * 0.41f}, {0.88f, 0.52f, s * 0.41f}, 0.05f, c); }
    for (int k = 0; k < 7; ++k) { At bit(-0.5f + 0.17f * k, 0.30f + 0.08f * (k % 3), 0.18f * (k % 2) - 0.09f, 47.0f * k); DrawCube({0, 0, 0}, 0.36f, 0.10f, 0.16f, k % 3 ? WOOD : Color{170, 176, 182, 255}); }
}
void Bottles(float x, float z, Color c)      // gas for the welders, in a cage
{
    At at(x, 0.0f, z);
    for (int i = 0; i < 4; ++i) for (int j = 0; j < 2; ++j) { DrawCylinder({-0.21f + 0.14f * i, 0.05f, -0.07f + 0.14f * j}, 0.055f, 0.055f, 0.32f, 8, c); DrawCylinder({-0.21f + 0.14f * i, 0.37f, -0.07f + 0.14f * j}, 0.018f, 0.050f, 0.06f, 8, c); }
    for (int s = -1; s <= 1; s += 2) for (int e = -1; e <= 1; e += 2) Bar({s * 0.31f, 0, e * 0.17f}, {s * 0.31f, 0.50f, e * 0.17f}, 0.025f, YELLOW_P);
    for (float y : {0.04f, 0.26f, 0.50f}) for (int s = -1; s <= 1; s += 2) { Bar({-0.31f, y, s * 0.17f}, {0.31f, y, s * 0.17f}, 0.018f, YELLOW_P); Bar({s * 0.31f, y, -0.17f}, {s * 0.31f, y, 0.17f}, 0.018f, YELLOW_P); }
}
void Tote(float x, float y, float z)
{
    DrawCube({x, y + 0.16f, z}, 0.26f, 0.24f, 0.26f, {224, 230, 232, 255});
    for (float h : {0.05f, 0.16f, 0.28f}) for (int s = -1; s <= 1; s += 2) { Bar({x - 0.14f, y + h, z + s * 0.14f}, {x + 0.14f, y + h, z + s * 0.14f}, 0.012f, GALV); Bar({x + s * 0.14f, y + h, z - 0.14f}, {x + s * 0.14f, y + h, z + 0.14f}, 0.012f, GALV); }
    DrawCube({x, y + 0.02f, z}, 0.29f, 0.04f, 0.29f, WOOD);
}
void Offices()          // site cabins, two high, with stairs outside
{
    At at(4.6f, 0.0f, -4.4f);
    for (int f = 0; f < 2; ++f)
        for (int i = 0; i < 3; ++i)
        {
            const float x = -2.0f + 1.5f * i, y = 0.06f + 0.70f * f;
            { geo::Surface skin(geo::CLADDING); Slab(x - 0.72f, x + 0.72f, y, y + 0.66f, -1.45f, 1.45f, i == 1 ? Color{70, 108, 150, 255} : CABIN); }
            Slab(x - 0.74f, x + 0.74f, y + 0.62f, y + 0.69f, -1.47f, 1.47f, GREY_WALL);
            { geo::Surface skin(geo::GLASS); Slab(x - 0.02f, x + 0.52f, y + 0.28f, y + 0.54f, 1.45f, 1.465f, DARK_WALL); }
            Slab(x - 0.52f, x - 0.26f, y + 0.02f, y + 0.54f, 1.45f, 1.47f, STEEL_MD);
            DrawCube({x + 0.30f, y + 0.42f, -1.53f}, 0.26f, 0.20f, 0.14f, WHITE_P);
        }
    Slab(-2.75f, 1.75f, 0.73f, 0.77f, 1.47f, 2.05f, STEEL_MD);
    { At up(0.0f, 0.76f, 2.05f); Rail(-2.75f, 0.0f, 1.75f, 0.0f, 0.26f, YELLOW_P); }
    for (float x : {-2.7f, -0.5f, 1.7f}) Bar({x, 0, 2.0f}, {x, 0.75f, 2.0f}, 0.05f, STEEL_MD);
    geo::Beam({3.05f, 0.02f, 1.76f}, {1.75f, 0.75f, 1.76f}, 0.46f, 0.05f, STEEL_MD);
    for (int s = -1; s <= 1; s += 2) Bar({3.05f, 0.26f, 1.76f + s * 0.23f}, {1.75f, 1.00f, 1.76f + s * 0.23f}, 0.022f, YELLOW_P);
}
void Laydown()
{
    At at(-32.0f, G, -67.6f);
    for (int k = 0; k < 9; ++k) SteelCoil(-6.2f + (k % 5) * 0.95f + (k / 5) * 0.4f, 5.9f - (k / 5) * 0.75f);
    PipeRack(-5.8f, 1.4f, 0.095f, GALV, 7); PipeRack(-3.8f, 1.4f, 0.13f, LOX_BLUE, 5); PipeRack(-1.8f, 1.4f, 0.075f, {150, 92, 58, 255}, 8);
    Offices();
    CableReel(1.2f, 5.6f, 15.0f, 0.36f); CableReel(2.0f, 5.9f, -30.0f, 0.36f); CableReel(1.7f, 4.7f, 80.0f, 0.28f); CableReel(2.6f, 4.9f, 10.0f, 0.28f);
    Skip(5.6f, 5.4f, 90.0f, {150, 78, 40, 255}); Skip(6.9f, 5.4f, 90.0f, {54, 92, 128, 255});
    for (int k = 0; k < 4; ++k) Bottles(4.2f, 1.2f + 0.75f * k, k & 1 ? Color{150, 34, 30, 255} : Color{60, 110, 76, 255});
    for (int k = 0; k < 7; ++k) Tote(5.8f + 0.34f * (k % 4), k > 3 ? 0.31f : 0.0f, 1.6f + (k > 3 ? 0.0f : 0.02f));
    for (int k = 0; k < 6; ++k) { At plate(0.9f, 0.05f + 0.035f * k, 1.6f, 2.5f * (k % 3) - 2.0f); geo::Surface skin(geo::STEEL_SKIN); DrawCube({0, 0, 0}, 1.7f, 0.03f, 2.3f, {188, 193, 198, 255}); }         // plates
    for (int s = -1; s <= 1; s += 2) Slab(0.0f, 1.8f, 0.0f, 0.035f, 1.6f + s * 0.8f - 0.05f, 1.6f + s * 0.8f + 0.05f, WOOD);
    Container(-5.2f, 0.0f, -3.4f, 90.0f, 3u); Container(-4.4f, 0.0f, -3.4f, 90.0f, 8u); Container(-4.8f, 0.62f, -3.4f, 90.5f, 5u);
    for (int k = 0; k < 3; ++k)     // more conveniences
    {
        const float x = -1.6f + 0.5f * k;
        DrawCube({x, 0.27f, -6.6f}, 0.28f, 0.54f, 0.28f, k == 1 ? Color{60, 140, 90, 255} : Color{40, 100, 170, 255});
        DrawCube({x, 0.555f, -6.6f}, 0.30f, 0.04f, 0.30f, WHITE_P);
        DrawCube({x, 0.26f, -6.455f}, 0.19f, 0.44f, 0.012f, WHITE_P);
    }
    LightTower(-7.0f, -6.6f, 40.0f); Generator(2.0f, -6.7f, 0.0f);
    geo::Surface skin(geo::CONCRETE_SKIN);      // blocks round it
    for (int k = 0; k < 9; ++k) if (k != 4) Slab(-7.3f + k * 1.75f - 0.42f, -7.3f + k * 1.75f + 0.42f, 0.0f, 0.24f, 7.3f, 7.52f, CONCRETE);
}
void Scaffold(float x, float z, float half, int floors)     // tubes and planks round something that is being built
{
    At at(x, G, z, 30.0f);
    const float H = 0.48f, out = half + 0.42f;
    const Color tube = {186, 190, 194, 255};
    for (int side = 0; side < 4; ++side)
    {
        At turned(0, 0, 0, 90.0f * side);
        for (int f = 0; f <= floors; ++f)
        {
            const float y = f * H;
            for (float r : {half, out}) if (f) Bar({-out, y, r}, {out, y, r}, 0.024f, tube);
            if (f && f <= floors) Slab(-out, half, y - 0.015f, y + 0.012f, half, out, WOOD);
            if (f && f < floors + 1) for (float h : {0.13f, 0.25f}) Bar({-out, y + h, out}, {out, y + h, out}, 0.018f, tube);
        }
        for (int k = 0; k < 4; ++k)
        {
            const float px = LerpF(-out, half, k / 3.0f);
            for (float r : {half, out}) Bar({px, 0, r}, {px, floors * H + 0.27f, r}, 0.026f, tube);
        }
        for (int f = 0; f < floors; ++f) Bar({f & 1 ? half : -half, f * H, out}, {f & 1 ? -half : half, (f + 1) * H, out}, 0.020f, tube);
    }
    for (int f = 0; f < floors; ++f)
        for (int s = -1; s <= 1; s += 2) Bar({-0.40f + s * 0.09f + 0.30f * f, f * H, out + 0.05f}, {-0.40f + s * 0.09f + 0.30f * f, (f + 1) * H + 0.1f, out + 0.05f}, 0.018f, YELLOW_P);
    for (int k = 0; k < floors * 4; ++k) Bar({-0.49f + 0.30f * (k / 4), (k + 0.5f) * H / 4.0f, out + 0.05f}, {-0.31f + 0.30f * (k / 4), (k + 0.5f) * H / 4.0f, out + 0.05f}, 0.014f, YELLOW_P);
}

// ------------------------------------------------------------------ on the walls
void Louvre(float w, float h)      // flat on z = 0, centred in x, from y = 0 up
{
    Slab(-w * 0.5f, w * 0.5f, 0, h, 0.0f, 0.03f, STEEL_DK);
    const int n = (int)(h / 0.13f);
    for (int k = 0; k < n; ++k) Slab(-w * 0.5f + 0.05f, w * 0.5f - 0.05f, (k + 0.25f) * h / n, (k + 0.70f) * h / n, 0.02f, 0.065f, GREY_WALL);
}
void Door(bool lamp)
{
    Slab(-0.17f, 0.17f, 0.0f, 0.56f, 0.0f, 0.04f, STEEL_DK);
    Slab(-0.14f, 0.14f, 0.02f, 0.53f, 0.03f, 0.055f, GREY_WALL);
    Slab(0.08f, 0.11f, 0.24f, 0.27f, 0.05f, 0.075f, STEEL_DK);
    Slab(-0.26f, 0.26f, 0.66f, 0.69f, 0.0f, 0.26f, STEEL_MD);
    if (!lamp) return;
    geo::Glowing on(0.9f);
    DrawCube({0, 0.62f, 0.07f}, 0.18f, 0.045f, 0.08f, LAMP);
}
void BayFittings(float x, bool left)       // the halls: see MegaBay() for the measures
{
    const float W = 15.0f, H = 25.5f, f = 9.0f, DW = 9.4f;
    At at(x, G, -92.0f);
    for (int s = -1; s <= 1; s += 2)
    {
        const float wall = s * (W * 0.5f + 0.18f), mid = s * (DW * 0.5f + 0.5f * (W - DW) * 0.5f);
        for (float z : {-7.6f, -2.6f, 2.4f, 6.6f})          // rain pipes with their brackets
        {
            DrawCylinder({wall + s * 0.09f, 0.0f, z}, 0.07f, 0.07f, H + 0.1f, 7, GALV);
            for (float y = 1.6f; y < H; y += 3.0f) DrawCube({wall + s * 0.06f, y, z}, 0.14f, 0.05f, 0.20f, STEEL_MD);
            DrawCube({wall + s * 0.10f, H + 0.05f, z}, 0.28f, 0.30f, 0.34f, GALV);
        }
        for (float y : {8.2f, 15.4f})       // where the sheets meet
        {
            Slab(std::min(wall, wall + s * 0.035f), std::max(wall, wall + s * 0.035f), y, y + 0.14f, -f, f, GREY_WALL);
            Slab(mid - 1.28f, mid + 1.24f, y, y + 0.14f, f, f + 0.035f, GREY_WALL);
        }
        {
            At side(wall, 0.0f, 0.0f, s * 90.0f);
            for (float u : {-5.0f, 0.0f, 4.6f}) { At here(u, 2.2f, 0.0f); Louvre(1.9f, 1.05f); }
            for (float u : {-5.0f, 4.6f}) { At here(u, 18.4f, 0.0f); Louvre(1.9f, 1.05f); }
            { At here(2.4f, 0.0f, 0.06f); Door(true); }
        }
        { At here(mid + s * 0.35f, 0.0f, f + 0.06f); Door(true); }
        // Cooling units, switch boxes and cable up the front, posts that keep lorries off the door.
        for (int k = 0; k < 2; ++k)
        {
            const float px = mid - s * (0.45f + 0.62f * k);
            DrawCube({px, 0.30f, f + 0.42f}, 0.52f, 0.52f, 0.42f, {196, 199, 202, 255});
            DrawCylinder({px, 0.56f, f + 0.42f}, 0.17f, 0.17f, 0.03f, 12, STEEL_DK);
            DrawCube({px, 0.30f, f + 0.635f}, 0.42f, 0.38f, 0.01f, STEEL_DK);
        }
        DrawCube({mid + s * 0.90f, 1.25f, f + 0.10f}, 0.40f, 0.70f, 0.20f, STEEL_MD);
        Bar({mid + s * 0.90f, 1.6f, f + 0.06f}, {mid + s * 0.90f, 14.2f, f + 0.06f}, 0.07f, STEEL_MD);
        for (int k = 0; k < 3; ++k)
        {
            DrawCube({mid + s * 0.90f, 14.2f, f + 0.12f}, 0.30f, 0.20f, 0.20f, STEEL_DK);
            Bollard(s * (DW * 0.5f + 0.5f + 0.55f * k), f + 0.95f);
        }
        {
            geo::Glowing on(0.95f);
            for (float y : {5.6f, 11.4f}) DrawCube({mid, y, f + 0.10f}, 0.46f, 0.10f, 0.20f, LAMP);
        }
    }
    // A caged ladder up the outer side wall.
    const float lx = (left ? -1.0f : 1.0f) * (W * 0.5f + 0.42f), e = left ? -1.0f : 1.0f;
    for (int s = -1; s <= 1; s += 2) Bar({lx, 0.2f, 0.9f + s * 0.11f}, {lx, H + 0.9f, 0.9f + s * 0.11f}, 0.03f, YELLOW_P);
    for (float y = 0.3f; y < H + 0.8f; y += 0.24f) Bar({lx, y, 0.79f}, {lx, y, 1.01f}, 0.018f, YELLOW_P);
    for (float y = 1.0f; y < H + 0.7f; y += 0.9f)
        for (int k = 0; k < 4; ++k)
        {
            const float a = MY_PI * k / 4.0f, b = MY_PI * (k + 1) / 4.0f;
            Bar({lx + e * 0.30f * sinf(a), y, 0.9f - 0.16f * cosf(a)}, {lx + e * 0.30f * sinf(b), y, 0.9f - 0.16f * cosf(b)}, 0.020f, YELLOW_P);
        }
}
void FactoryFittings()
{
    const float x0 = -76.0f, z1 = -84.4f, H = 7.4f;
    At at(0, G, 0);
    for (int k = 0; k < 4; ++k)
    {
        const float dx = -72.0f + k * 9.6f;
        for (float x : {dx - 0.55f, dx + 4.75f}) { Bollard(x, z1 + 0.55f); Bollard(x, z1 + 0.95f); }
        DrawCylinder({dx + 6.0f, 0.0f, z1 + 0.09f}, 0.06f, 0.06f, H, 7, GALV);
        { At here(dx + 7.2f, 0.0f, z1 + 0.05f); Door(true); }
        for (int s = 0; s < 2; ++s) Slab(dx + 0.1f + s * 3.6f, dx + 0.5f + s * 3.6f, 0.25f, 0.55f, z1 + 0.10f, z1 + 0.28f, RUBBER);          // what the lorries bump against
        const char *number[4] = {"1", "2", "3", "4"};
        Text(number[k], {dx + 4.62f, 2.9f, z1 + 0.10f}, 0.9f, 0.13f, 0.05f, WHITE_P);
        for (int i = 0; i < 5; ++i) Slab(dx + 0.15f + i * 0.85f, dx + 0.22f + i * 0.85f, 0.012f, 0.02f, z1 + 1.0f, z1 + 4.2f, YELLOW_P);
    }
    for (float x = x0 + 1.0f; x < -23.0f; x += 1.62f) Slab(x - 0.03f, x + 0.03f, 2.1f, 5.3f, z1 - 0.05f, z1 + 0.02f, GREY_WALL);        // bars between the panes
    for (float y : {3.16f, 4.24f}) Slab(x0 + 0.2f, -21.2f, y - 0.02f, y + 0.02f, z1 - 0.05f, z1 + 0.015f, GREY_WALL);
    for (float z : {-90.0f, -96.0f, -102.0f}) { At here(x0 - 0.02f, 2.6f, z, -90.0f); Louvre(2.4f, 1.3f); }
    for (int k = 0; k < 3; ++k)       // chimneys of the ovens and the paint shop
    {
        const Vector3 p = {-29.0f + 2.1f * k, H, -101.0f};
        DrawCylinder(p, 0.26f, 0.30f, 2.6f + 0.5f * k, 14, GALV);
        DrawCylinder({p.x, H + 2.75f + 0.5f * k, p.z}, 0.05f, 0.42f, 0.22f, 14, GALV);
        for (int j = 0; j < 3; ++j) Bar({p.x, H + 1.9f, p.z}, {p.x + 1.1f * cosf(2.1f * j), H, p.z + 1.1f * sinf(2.1f * j)}, 0.02f, STEEL_DK);
    }
    // Yard for deliveries: pallets with crates next to the doors.
    for (int k = 0; k < 7; ++k)
    {
        const float x = -66.9f + (k % 4) * 0.52f + (k / 4) * 9.6f, z = z1 + 0.75f;
        DrawCube({x, 0.03f, z}, 0.42f, 0.06f, 0.42f, WOOD);
        DrawCube({x, 0.06f + 0.14f, z}, 0.38f, 0.28f, 0.38f, k % 3 == 0 ? Color{184, 142, 92, 255} : k % 3 == 1 ? Color{214, 218, 222, 255} : Color{96, 120, 150, 255});
    }
}
void OfficeFittings()
{
    At at(-64.0f, G, -69.75f);
    for (int k = 0; k < 5; ++k)         // on the roof
    {
        const float x = -10.6f + (k < 2 ? 1.8f * k : 14.2f + 2.0f * (k - 2)), z = -2.2f;
        if (k < 2 || k > 2) { DrawCube({x, 5.45f, z + 3.2f}, 1.2f, 0.62f, 0.9f, {186, 190, 194, 255}); DrawCylinder({x, 5.76f, z + 3.2f}, 0.30f, 0.30f, 0.06f, 14, STEEL_DK); }
    }
    for (int k = 0; k < 4; ++k)          // benches and a stand for bicycles
    {
        const float x = -5.0f + 3.2f * k;
        Slab(x - 0.42f, x + 0.42f, 0.20f, 0.24f, 5.95f, 6.15f, WOOD);
        for (int s = -1; s <= 1; s += 2) Slab(x + s * 0.32f - 0.03f, x + s * 0.32f + 0.03f, 0.0f, 0.20f, 5.97f, 6.13f, STEEL_DK);
    }
    for (int k = 0; k < 7; ++k) for (int s = 0; s < 2; ++s) { const float x = -10.8f + 0.26f * k; Bar({x, 0.0f, 5.85f + 0.42f * s}, {x, 0.22f, 5.85f + 0.42f * s}, 0.02f, GALV); if (s) Bar({x, 0.22f, 5.85f}, {x, 0.22f, 6.27f}, 0.02f, GALV); }
}

// ------------------------------------------------------------------ along the roads
void Direction(float x, float z, float yaw, const char *one, const char *two)       // seen from the side it turns to
{
    At at(x, G, z, yaw);
    const float h = 0.24f, w = std::max(TextWidth(one, h), TextWidth(two, h)) + 0.62f;
    for (int s = -1; s <= 1; s += 2) Bar({s * w * 0.32f, 0, -0.04f}, {s * w * 0.32f, 1.62f, -0.04f}, 0.05f, GALV);
    { geo::Surface skin(geo::PAINT_SKIN); Slab(-w * 0.5f, w * 0.5f, 0.72f, 1.62f, 0.0f, 0.03f, SIGN_GREEN); }
    for (float y : {0.74f, 1.60f}) Slab(-w * 0.5f + 0.02f, w * 0.5f - 0.02f, y - 0.008f, y + 0.008f, 0.03f, 0.036f, WHITE_P);
    Text(one, {-w * 0.5f + 0.31f, 1.26f, 0.038f}, h, 0.042f, 0.012f, WHITE_P);
    Text(two, {-w * 0.5f + 0.31f, 0.84f, 0.038f}, h, 0.042f, 0.012f, WHITE_P);
}
void StopSign(float x, float z, float yaw)
{
    At at(x, G, z, yaw);
    Bar({0, 0, -0.02f}, {0, 0.82f, -0.02f}, 0.03f, GALV);
    Vector2 rim[8], in[8];
    for (int i = 0; i < 8; ++i) { const float a = MY_PI * (0.25f * i + 0.125f); rim[i] = {0.20f * cosf(a), 0.72f + 0.20f * sinf(a)}; in[i] = {0.183f * cosf(a), 0.72f + 0.183f * sinf(a)}; }
    geo::Prism(rim, 8, 0.0f, 0.012f, WHITE_P);
    geo::Prism(in, 8, 0.004f, 0.016f, FIRE_RED);
    Text("STOP", {-0.5f * TextWidth("STOP", 0.085f), 0.678f, 0.018f}, 0.085f, 0.016f, 0.006f, WHITE_P);
}
void Roadside()
{
    Direction(-7.4f, site::CROSS_Z + 2.35f, 90.0f, "PAD 2", "THE YARD");
    Direction(-55.6f, site::CROSS_Z - 2.55f, 0.0f, "PAD 1", "TANK FARM");
    Direction(site::HIGHWAY_X + 2.7f, -52.0f, 180.0f, "RUZBASE", "THE BEACH");
    StopSign(-81.4f, site::CROSS_Z + 2.2f, -90.0f);
    StopSign(-40.9f, 31.6f, 0.0f);
    StopSign(-4.6f, site::CROSS_Z - 2.3f, 180.0f);
    for (float x = -46.0f; x > -58.0f; x -= 2.4f) Bollard(x, site::CROSS_Z + 2.0f);
}
} // namespace

void DrawDetails(int planet)
{
    BayFittings(-10.0f, true);
    BayFittings(10.0f, false);
    FactoryFittings();
    OfficeFittings();
    Substation();
    if (planet >= 2) PowerLine();
    Vaporisers();
    Laydown();
    Scaffold(-15.8f, -61.6f, 1.22f, 4);
    for (int s = -1; s <= 1; s += 2) { WaterCannon(s * 19.3f, 13.3f, s > 0 ? 145.0f : 35.0f); WaterCannon(s * 19.3f, -13.3f, s > 0 ? 215.0f : -35.0f); }
    WaterCannon(-49.8f, -9.8f, 135.0f); WaterCannon(-79.2f, -9.8f, 45.0f); WaterCannon(-79.2f, -38.2f, -45.0f);
    for (const Vector2 &p : {Vector2{-20.6f, 0.0f}, Vector2{20.6f, 4.2f}, Vector2{-5.0f, -30.0f}, Vector2{5.0f, -30.0f}, Vector2{-24.0f, -76.0f}, Vector2{-48.4f, -34.0f}, Vector2{-48.6f, -60.0f}}) Hydrant(p.x, p.y);
    LightTower(23.6f, -2.0f, 200.0f); LightTower(-21.8f, 5.6f, 20.0f); LightTower(-23.4f, -26.5f, 60.0f); LightTower(20.6f, -79.4f, 130.0f); LightTower(-52.0f, -6.6f, 200.0f); LightTower(9.4f, -30.8f, 100.0f);
    Generator(25.6f, -0.6f, 20.0f); Generator(-23.2f, 7.4f, 90.0f); Generator(-50.6f, -6.0f, 0.0f);
    Roadside();
}