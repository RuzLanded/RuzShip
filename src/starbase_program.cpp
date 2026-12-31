// What a space program (program.h) builds at Starbase: the research lab, the crew quarters, the tracking station
// whose dishes follow the rocket, and what grows at mission control, the assembly hall and the pad.
// Level 1 to 3 each. Nothing of it stands in the other modes.

#include "starbase.h"
#include "starbase_parts.h"
#include "geo.h"
#include "renderer.h"
#include "geo_draw.h"

namespace
{
using namespace parts;

const Color CREAM = {226, 221, 208, 255}, WOOD = {142, 104, 70, 255}, POOL = {54, 170, 206, 255}, PALE = {236, 238, 240, 255}, SOFT = {92, 132, 74, 255};

// Floors of glass between white slabs: x from x0 to x1, depth d about z = 0, front towards +z.
void Storeys(float x0, float x1, float d, int floors, float tall, bool balcony)
{
    {
        geo::Surface skin(geo::GLASS);
        Slab(x0 + 0.12f, x1 - 0.12f, 0.1f, floors * tall, -0.5f * d + 0.1f, 0.5f * d - 0.1f, DARK_WALL);
    }
    {
        geo::Surface skin(geo::CONCRETE_SKIN);
        Slab(x0 - 0.3f, x1 + 0.3f, 0.0f, 0.14f, -0.5f * d - 0.3f, 0.5f * d + 0.7f, CONCRETE);
    }
    for (int k = 1; k <= floors; ++k) Slab(x0 - 0.15f, x1 + 0.15f, k * tall - 0.09f, k * tall + 0.09f, -0.5f * d - 0.12f, 0.5f * d + (balcony ? 0.55f : 0.25f), WHITE_WALL);
    for (int s = 0; s < 2; ++s) Slab((s ? x1 : x0) - 0.10f, (s ? x1 : x0) + 0.10f, 0.0f, floors * tall, -0.5f * d, 0.5f * d, WHITE_WALL);
    const int bays = std::max(2, (int)((x1 - x0) / 1.25f));
    for (int i = 1; i < bays; ++i) { const float x = LerpF(x0, x1, (float)i / bays); Slab(x - 0.045f, x + 0.045f, 0.1f, floors * tall, 0.5f * d - 0.12f, 0.5f * d + 0.06f, WHITE_WALL); }
    if (balcony)
        for (int k = 1; k < floors; ++k)
        {
            for (float h : {0.22f, 0.40f}) Bar({x0, k * tall + h, 0.5f * d + 0.50f}, {x1, k * tall + h, 0.5f * d + 0.50f}, 0.03f, GALV);
            for (int i = 0; i <= bays; ++i) { const float x = LerpF(x0, x1, (float)i / bays); Bar({x, k * tall, 0.5f * d + 0.50f}, {x, k * tall + 0.42f, 0.5f * d + 0.50f}, 0.03f, GALV); }
        }
    geo::Surface skin(geo::ROOFING);
    Slab(x0 - 0.05f, x1 + 0.05f, floors * tall + 0.09f, floors * tall + 0.13f, -0.5f * d, 0.5f * d, {188, 190, 190, 255});
}
void RoofPlant(float x, float y, float z) { DrawCube({x, y + 0.22f, z}, 0.9f, 0.44f, 0.6f, {176, 180, 184, 255}); DrawCylinder({x, y + 0.44f, z}, 0.2f, 0.2f, 0.06f, 12, STEEL_DK); }
void Mast(float x, float y, float z, float h) { DrawCylinder({x, y, z}, 0.015f, 0.05f, h, 6, GALV); for (int i = 1; i < 4; ++i) Bar({x - 0.22f, y + h * (0.55f + 0.12f * i), z}, {x + 0.22f, y + h * (0.55f + 0.12f * i), z}, 0.02f, GALV); }
void DomeOf(Vector3 at, float r, Color c, int skin)
{
    geo::Surface s(skin);
    Vector2 rim[9];
    for (int i = 0; i < 9; ++i) { const float a = 1.5708f * i / 8.0f; rim[i] = {std::max(r * cosf(a), 0.02f), r * sinf(a)}; }
    geo::Lathe(at, rim, 9, 28, c);
}
void Planter(float x, float z, float w)
{
    { geo::Surface skin(geo::CONCRETE_SKIN); Slab(x - 0.5f * w, x + 0.5f * w, 0.0f, 0.22f, z - 0.16f, z + 0.16f, CONCRETE); }
    for (int i = 0; i < (int)(w / 0.26f); ++i) DrawSphereEx({x - 0.5f * w + 0.16f + 0.26f * i, 0.28f, z}, 0.13f + 0.03f * Hash01((unsigned)i * 7u), 5, 7, SOFT);
}

// ------------------------------------------------------------------ the research lab, between the service road and the fence
void Lab(int level)
{
    At at(-62.0f, G, 23.6f);
    if (level == 1)         // two containers and a tent full of cables
    {
        { geo::Surface skin(geo::CONCRETE_SKIN); Slab(-3.8f, 4.6f, 0.0f, 0.06f, -1.9f, 1.9f, CONCRETE); }
        for (int i = 0; i < 2; ++i)
        {
            const float z = -0.9f + 1.1f * i;
            geo::Surface skin(geo::CLADDING);
            DrawCube({-1.6f, 0.44f, z}, 3.0f, 0.74f, 0.86f, WHITE_WALL);
            geo::Surface glass(geo::GLASS);
            for (int k = 0; k < 3; ++k) Slab(-2.7f + 0.85f * k, -2.2f + 0.85f * k, 0.36f, 0.62f, z + 0.42f, z + 0.45f, DARK_WALL);
        }
        Text("LAB", {-2.0f, 0.86f, 0.70f}, 0.34f, 0.07f, 0.05f, LOX_BLUE);
        for (int s = -1; s <= 1; s += 2) for (int e = -1; e <= 1; e += 2) Bar({2.4f + s * 1.2f, 0.0f, e * 0.9f}, {2.4f + s * 1.2f, 1.1f, e * 0.9f}, 0.05f, GALV);
        const Vector2 roof[3] = {{-1.35f, 1.08f}, {1.35f, 1.08f}, {0.0f, 1.62f}};
        { At t(2.4f, 0.0f, 0.0f); geo::Prism(roof, 3, -1.05f, 1.05f, PALE); }
        for (int i = 0; i < 3; ++i) { DrawCube({1.8f + 0.62f * i, 0.32f, -0.2f}, 0.5f, 0.05f, 0.9f, WOOD); DrawCube({1.8f + 0.62f * i, 0.42f, -0.3f}, 0.24f, 0.16f, 0.3f, i == 1 ? LOX_BLUE : STEEL_DK); }
        Mast(-3.0f, 0.8f, -0.9f, 1.8f);
        { At c(5.6f, 0.0f, 0.9f, 12.0f); Car(1, CarPaint(61u)); }
        return;
    }
    const bool big = level >= 3;
    const float x0 = big ? -7.6f : -4.2f, x1 = big ? 4.4f : 4.2f, d = 3.2f, tall = 1.15f;
    const int floors = big ? 3 : 2;
    Storeys(x0, x1, d, floors, tall, false);
    const float top = floors * tall + 0.13f;
    Text("SCIENCE", {0.5f * (x0 + x1) - 0.5f * TextWidth("SCIENCE", 0.62f), top + 0.10f, 0.5f * d}, 0.62f, 0.11f, 0.10f, LOX_BLUE);
    for (int i = 0; i < (big ? 3 : 2); ++i) RoofPlant(x0 + 1.4f + 1.5f * i, top, -0.7f);
    // The door, and somewhere to sit.
    Slab(-0.7f, 0.7f, 0.86f, 0.94f, 0.5f * d, 0.5f * d + 1.1f, WHITE_WALL);
    for (int s = -1; s <= 1; s += 2) Bar({s * 0.6f, 0.0f, 0.5f * d + 1.0f}, {s * 0.6f, 0.88f, 0.5f * d + 1.0f}, 0.05f, GALV);
    Planter(x0 + 1.6f, 0.5f * d + 0.5f, 2.2f); Planter(x1 - 1.6f, 0.5f * d + 0.5f, 2.2f);
    if (!big) { Mast(3.2f, top, -0.6f, 2.0f); { At c(6.2f, 0.0f, 0.6f, 8.0f); Car(2, CarPaint(8u)); } return; }
    // An observatory on the roof, and a glasshouse where potatoes learn to like Mars.
    DrawCylinder({2.6f, top, -0.2f}, 1.12f, 1.12f, 0.55f, 28, PALE);
    DomeOf({2.6f, top + 0.55f, -0.2f}, 1.12f, PALE, geo::PAINT_SKIN);
    { At slit(2.6f, top + 0.55f, -0.2f, 40.0f); for (int i = 0; i < 7; ++i) { const float a = 0.25f + 0.17f * i, b = a + 0.17f; Bar({1.135f * cosf(a), 1.135f * sinf(a), 0}, {1.135f * cosf(b), 1.135f * sinf(b), 0}, 0.24f, STEEL_DK); } }
    const float gx = 7.4f, half = 2.2f;
    { geo::Surface skin(geo::CONCRETE_SKIN); Slab(gx - half - 0.1f, gx + half + 0.1f, 0.0f, 0.2f, -1.5f, 1.5f, CONCRETE); }
    for (int r = 0; r < 4; ++r) for (int i = 0; i < 12; ++i) DrawSphereEx({gx - half + 0.3f + i * 0.35f, 0.36f + 0.05f * ((i + r) % 3), -1.05f + 0.7f * r}, 0.17f, 4, 6, i % 4 ? SOFT : Color{120, 160, 80, 255});
    for (int r = 0; r < 4; ++r) { geo::Glowing on(0.45f); Slab(gx - half + 0.2f, gx + half - 0.2f, 1.02f, 1.05f, -1.10f + 0.7f * r, -1.02f + 0.7f * r, {255, 120, 220, 255}); }
    for (int i = 0; i <= 8; ++i)
    {
        const float x = gx - half + i * half / 4.0f;
        for (int k = 0; k < 8; ++k) { const float a = MY_PI * k / 8.0f, b = MY_PI * (k + 1) / 8.0f; Bar({x, 0.2f + 1.25f * sinf(a), 1.45f * cosf(a)}, {x, 0.2f + 1.25f * sinf(b), 1.45f * cosf(b)}, 0.05f, WHITE_WALL); }
    }
    for (int k = 1; k < 8; ++k) { const float a = MY_PI * k / 8.0f; Bar({gx - half, 0.2f + 1.25f * sinf(a), 1.45f * cosf(a)}, {gx + half, 0.2f + 1.25f * sinf(a), 1.45f * cosf(a)}, 0.03f, WHITE_WALL); }
}

// ------------------------------------------------------------------ the crew quarters, next to the village
void Crew(int level)
{
    At at(-97.0f, G, 21.4f);
    { geo::Surface skin(geo::CONCRETE_SKIN); Slab(-7.6f, 7.6f, -0.3f, 0.10f, -2.2f, 3.2f, CONCRETE); }
    At up(0.0f, 0.10f, 0.0f);
    if (level == 1)
    {
        for (int i = 0; i < 2; ++i)
        {
            const float x = -4.2f + 3.6f * i;
            { geo::Surface skin(geo::CLADDING); DrawCube({x, 0.40f, -0.8f}, 3.0f, 0.74f, 1.2f, i ? CREAM : WHITE_WALL); }
            { geo::Surface glass(geo::GLASS); Slab(x - 1.2f, x - 0.5f, 0.34f, 0.60f, -0.21f, -0.18f, DARK_WALL); Slab(x + 0.6f, x + 1.2f, 0.34f, 0.60f, -0.21f, -0.18f, DARK_WALL); }
            Slab(x - 0.16f, x + 0.20f, 0.06f, 0.62f, -0.21f, -0.17f, i ? LOX_BLUE : CH4_RED);
        }
        for (int i = 0; i < 2; ++i) { DrawCube({2.6f, 0.26f, -0.4f + 1.3f * i}, 0.9f, 0.05f, 0.4f, WOOD); for (int s = -1; s <= 1; s += 2) DrawCube({2.6f, 0.15f, -0.4f + 1.3f * i + s * 0.34f}, 0.9f, 0.04f, 0.16f, WOOD); }
        Text("CREW", {-3.4f, 0.84f, -0.3f}, 0.34f, 0.07f, 0.05f, CH4_RED);
    }
    else
    {
        const bool big = level >= 3;
        const float x0 = -6.8f, x1 = big ? 2.0f : 0.0f, tall = 0.95f;
        const int floors = big ? 4 : 2;
        { At h(0.0f, 0.0f, -0.6f); Storeys(x0, x1, 2.4f, floors, tall, true); }
        Text("CREW", {0.5f * (x0 + x1) - 0.5f * TextWidth("CREW", 0.6f), floors * tall + 0.22f, 0.5f}, 0.6f, 0.11f, 0.10f, CH4_RED);
        for (int i = 0; i < 2; ++i) RoofPlant(x0 + 1.4f + 1.8f * i, floors * tall + 0.13f, -1.0f);
        Planter(x0 + 1.5f, 1.45f, 2.0f);
    }
    // A hoop, from the first day on.
    Bar({6.9f, 0.0f, 0.2f}, {6.9f, 1.15f, 0.2f}, 0.06f, GALV);
    DrawCube({6.78f, 1.22f, 0.2f}, 0.04f, 0.36f, 0.56f, WHITE_WALL);
    for (int i = 0; i < 10; ++i) { const float a = 0.6283f * i, b = a + 0.6283f; Bar({6.64f + 0.11f * cosf(a), 1.10f, 0.2f + 0.11f * sinf(a)}, {6.64f + 0.11f * cosf(b), 1.10f, 0.2f + 0.11f * sinf(b)}, 0.02f, CRANE_RED); }
    if (level >= 2)         // a pool: training in water is work
    {
        Slab(-6.0f, -1.6f, 0.0f, 0.10f, 1.9f, 3.0f, PALE);
        { geo::Surface skin(geo::PAINT_SKIN); Slab(-5.85f, -1.75f, 0.09f, 0.115f, 2.02f, 2.88f, POOL); }
        for (int i = 0; i < 4; ++i) { const float x = 0.2f + 1.0f * i; DrawCylinder({x, 0.0f, 2.4f}, 0.02f, 0.02f, 0.85f, 6, GALV); DrawCylinder({x, 0.70f, 2.4f}, 0.02f, 0.46f, 0.18f, 10, i & 1 ? Color{230, 90, 60, 255} : Color{70, 140, 200, 255}); }
    }
    if (level >= 3)         // the centrifuge: nine g, twice a week
    {
        { geo::Surface skin(geo::CLADDING); DrawCylinder({4.6f, 0.0f, -0.6f}, 1.55f, 1.55f, 1.3f, 30, WHITE_WALL); }
        { geo::Surface skin(geo::ROOFING); DrawCylinder({4.6f, 1.3f, -0.6f}, 0.25f, 1.62f, 0.34f, 30, GREY_WALL); }
        { geo::Surface skin(geo::GLASS); DrawCylinder({4.6f, 0.80f, -0.6f}, 1.565f, 1.565f, 0.28f, 30, DARK_WALL); }
        Text("9G", {4.3f, 0.30f, 0.98f}, 0.34f, 0.07f, 0.05f, CRANE_RED);
    }
}

// ------------------------------------------------------------------ the tracking station, in the meadow beyond the road
struct Dish { float x, z, tall, r; int level; };
const Dish DISHES[] = {{-52.6f, 43.4f, 1.0f, 1.25f, 1}, {-63.8f, 44.6f, 1.6f, 1.9f, 2}, {-57.2f, 51.0f, 4.4f, 4.6f, 3}};
void Tracking(int level)
{
    {
        geo::Surface skin(geo::CONCRETE_SKIN);
        Slab(-67.0f, -48.5f, G - 0.4f, G + 0.26f, 40.4f, level >= 3 ? 56.6f : 47.6f, CONCRETE);
        Slab(-58.8f, -55.6f, G - 0.3f, G + 0.10f, 36.0f, 40.5f, CONCRETE);        // the way in from the road
    }
    At at(0.0f, G + 0.26f, 0.0f);
    {
        At hut(-58.0f, 0.0f, 43.0f, 180.0f);
        { geo::Surface skin(geo::CLADDING); DrawCube({0.0f, 0.42f, 0.0f}, 3.2f, 0.84f, 1.5f, WHITE_WALL); }
        { geo::Surface skin(geo::GLASS); Slab(-1.2f, 0.4f, 0.36f, 0.66f, 0.74f, 0.78f, DARK_WALL); }
        Slab(0.75f, 1.15f, 0.0f, 0.62f, 0.74f, 0.78f, LOX_BLUE);
        RoofPlant(-0.8f, 0.84f, 0.0f);
        Mast(1.2f, 0.84f, -0.3f, 2.4f);
    }
    for (const Dish &d : DISHES)
    {
        if (d.level > level) continue;
        geo::Surface skin(geo::CONCRETE_SKIN);
        const float w = 0.42f * d.r;
        DrawCylinder({d.x, 0.0f, d.z}, w * 0.86f, w * 1.15f, 0.42f * d.tall, 20, CONCRETE);
        geo::Surface steel(geo::PAINT_SKIN);
        if (d.r > 3.0f)     // the big one turns on a lattice as wide as itself
            for (int i = 0; i < 8; ++i)
            {
                const float a = 0.7854f * i, b = a + 0.7854f;
                const Vector3 lo = {d.x + 2.1f * cosf(a), 0.4f, d.z + 2.1f * sinf(a)}, hi = {d.x + 1.25f * cosf(a), d.tall - 0.5f, d.z + 1.25f * sinf(a)}, lo2 = {d.x + 2.1f * cosf(b), 0.4f, d.z + 2.1f * sinf(b)}, hi2 = {d.x + 1.25f * cosf(b), d.tall - 0.5f, d.z + 1.25f * sinf(b)};
                Bar(lo, hi, 0.13f, PALE); Bar(lo, hi2, 0.07f, PALE); Bar(lo2, hi, 0.07f, PALE); Bar(lo, lo2, 0.13f, GALV); Bar(hi, hi2, 0.13f, PALE);
            }
        else DrawCylinder({d.x, 0.4f * d.tall, d.z}, 0.16f * d.r, 0.24f * d.r, 0.6f * d.tall - 0.1f, 16, PALE);
    }
    Text("TRACKING", {-66.0f, 0.0f, 40.7f}, 0.5f, 0.09f, 0.09f, PALE);
    if (level >= 2) { At c(-51.0f, 0.0f, 46.4f, 100.0f); Car(1, CarPaint(90u)); }
}
// The part that turns. Local: +y is where it looks.
void DishHead(const Dish &d, float yaw, float elev)
{
    At at(d.x, G + 0.26f + d.tall, d.z, yaw);
    const float r = d.r;
    {
        geo::Surface skin(geo::PAINT_SKIN);
        for (int s = -1; s <= 1; s += 2) { Bar({0.0f, -0.10f * r, s * 0.30f * r}, {0.0f, 0.34f * r, s * 0.30f * r}, 0.11f * r, PALE); }
        DrawCube({0.0f, -0.08f * r, 0.0f}, 0.46f * r, 0.12f * r, 0.72f * r, GALV);
    }
    rlPushMatrix();
    rlTranslatef(0.0f, 0.34f * r, 0.0f);
    rlRotatef(elev - 90.0f, 0, 0, 1);
    DrawCube({0.0f, -0.10f * r, 0.0f}, 0.34f * r, 0.30f * r, 0.50f * r, GALV);
    for (int s = -1; s <= 1; s += 2) Bar({-0.55f * r * s, -0.62f * r, -0.16f * r}, {0.0f, 0.0f, -0.16f * r}, 0.05f * r, PALE);      // counterweights
    Vector2 face[9], back[9];
    for (int i = 0; i < 9; ++i) { const float q = r * (0.02f + 0.98f * i / 8.0f), y = 0.08f * r + 0.30f * q * q / r; face[i] = {q, y}; back[i] = {q, y - 0.02f * r}; }
    geo::Surface skin(geo::PAINT_SKIN);
    geo::Lathe({0, 0, 0}, face, 9, 36, PALE, true);
    geo::Lathe({0, 0, 0}, back, 9, 36, {206, 210, 214, 255});
    const int ribs = r > 3.0f ? 16 : 8;
    for (int i = 0; i < ribs; ++i)
    {
        const float a = 2.0f * MY_PI * i / ribs, c = cosf(a), s = sinf(a);
        Bar({0.12f * r * c, -0.10f * r, 0.12f * r * s}, {0.62f * r * c, 0.17f * r, 0.62f * r * s}, 0.022f * r, GALV);
        Bar({0.62f * r * c, 0.17f * r, 0.62f * r * s}, {0.99f * r * c, 0.36f * r, 0.99f * r * s}, 0.018f * r, GALV);
    }
    for (int i = 0; i < 3; ++i) { const float a = 2.0944f * i; Bar({0.72f * r * cosf(a), 0.235f * r, 0.72f * r * sinf(a)}, {0.05f * r * cosf(a), 0.92f * r, 0.05f * r * sinf(a)}, 0.022f * r, STEEL_MD); }
    DrawCylinder({0, 0.88f * r, 0}, 0.13f * r, 0.05f * r, 0.08f * r, 14, STEEL_DK);
    DrawCylinder({0, 0.08f * r, 0}, 0.05f * r, 0.09f * r, 0.20f * r, 12, STEEL_DK);
    rlPopMatrix();
}

// ------------------------------------------------------------------ what grows where something stands already
void Control(int level)         // on the roof of the office
{
    if (level < 2) return;
    At at(-64.0f, G + 6.6f, -69.8f);
    {
        geo::Surface skin(geo::GLASS);
        DrawCylinder({0, 0, 0}, 2.5f, 2.0f, 1.7f, 12, DARK_WALL);
    }
    DrawCylinder({0, 1.7f, 0}, 2.75f, 2.75f, 0.22f, 12, WHITE_WALL);
    DrawCylinder({0, -0.02f, 0}, 2.25f, 2.25f, 0.14f, 12, WHITE_WALL);
    Text("MISSION CONTROL", {-0.5f * TextWidth("MISSION CONTROL", 0.62f), 2.05f, 1.9f}, 0.62f, 0.11f, 0.10f, PALE);
    if (level < 3) return;
    { geo::Surface skin(geo::GLASS); DrawCylinder({0, 1.92f, 0}, 1.7f, 1.4f, 1.2f, 12, DARK_WALL); }
    DrawCylinder({0, 3.12f, 0}, 1.9f, 1.9f, 0.18f, 12, WHITE_WALL);
    DomeOf({-4.6f, 0.0f, 0.2f}, 1.2f, PALE, geo::PAINT_SKIN);
    Lattice({0, 3.2f, 0}, {0, 9.4f, 0}, 0.62f, 9, 0.05f, CRANE_RED, 0.0f);
    for (int k = 0; k < 3; ++k) DrawCylinderEx({0.30f, 5.0f + 1.2f * k, 0.0f}, {0.46f, 5.0f + 1.2f * k, 0.0f}, 0.30f, 0.30f, 14, PALE);
}
void Hall(int level)            // next to Mega Bay 2
{
    if (level >= 2)
    {
        At at(36.6f, G, -94.0f);
        { At a(0.0f, 0.0f, -2.6f); NoseCone(3, false); } { At a(3.0f, 0.0f, -2.2f); RingStack(4); } { At a(0.2f, 0.0f, 0.8f); RingStack(6); } { At a(3.2f, 0.0f, 1.2f); NoseCone(2, true); }
    }
    if (level >= 3)
    {
        At at(28.0f, G, -82.5f);
        for (int s = -1; s <= 1; s += 2) for (int e = -1; e <= 1; e += 2) Lattice({s * 3.4f, 0.0f, e * 1.7f}, {s * 3.4f, 7.6f, e * 1.7f}, 0.36f, 8, 0.05f, YELLOW_P, 0.0f);      // a gantry over a booster section
        for (int e = -1; e <= 1; e += 2) Lattice({-3.6f, 7.8f, e * 1.7f}, {3.6f, 7.8f, e * 1.7f}, 0.44f, 8, 0.055f, YELLOW_P, 0.0f);
        Slab(-0.5f, 0.5f, 7.9f, 8.3f, -2.0f, 2.0f, CRANE_RED);
        for (int s = -1; s <= 1; s += 2) Bar({s * 0.12f, 7.9f, 0.0f}, {s * 0.12f, 5.2f, 0.0f}, 0.03f, RUBBER);
        RingStack(8);
        DrawCube({0.0f, 5.0f, 0.0f}, 0.5f, 0.36f, 0.4f, YELLOW_P);
    }
}
void Pad(int level)             // more water for the pad, beside the service road
{
    if (level < 2) return;
    At at(1.0f, G, 23.6f);
    { geo::Surface skin(geo::CONCRETE_SKIN); Slab(-6.6f, 7.4f, 0.0f, 0.12f, -1.8f, 1.8f, CONCRETE); }
    for (int i = 0; i < (level >= 3 ? 5 : 3); ++i)
    {
        const float x = -5.0f + 2.3f * i;
        geo::Surface skin(geo::TANK);
        const Vector2 rim[6] = {{0.9f, 0.12f}, {0.9f, 4.6f}, {0.84f, 4.9f}, {0.6f, 5.15f}, {0.3f, 5.28f}, {0.02f, 5.32f}};
        geo::Lathe({x, 0, 0}, rim, 6, 26, TANK_WHITE);
        DrawCylinder({x, 3.3f, 0}, 0.915f, 0.915f, 0.3f, 26, LOX_BLUE);
        geo::Surface plain(geo::PLAIN);
        Pipe({{x, 0.35f, -0.9f}, {x, 0.35f, -1.4f}}, 0.10f, LOX_BLUE);
    }
    Pipe({{-5.4f, 0.35f, -1.4f}, {6.6f, 0.35f, -1.4f}}, 0.13f, LOX_BLUE);
    Pipe({{0.0f, 0.35f, -1.4f}, {0.0f, 0.10f, -1.9f}}, 0.13f, LOX_BLUE);
}
} // namespace

void DrawProgramSite(const SiteLook &l)
{
    if (!l.program) return;
    Control(l.hall[0]); Lab(l.hall[1]); Hall(l.hall[2]); Pad(l.hall[3]); Crew(l.hall[4]); Tracking(l.hall[5]);
}

void DrawProgramDishes(const SiteLook &l, float time)
{
    if (!l.program) return;
    static float yaw[3] = {30.0f, 30.0f, 30.0f}, elev[3] = {55.0f, 55.0f, 55.0f}, last = 0.0f;
    const float dt = ClampF(time - last, 0.0f, 0.1f);
    last = time;
    for (int i = 0; i < 3; ++i)
    {
        const Dish &d = DISHES[i];
        if (d.level > l.hall[5]) continue;
        float y = 40.0f + 26.0f * i + 14.0f * sinf(time * 0.05f + i), e = 52.0f + 9.0f * sinf(time * 0.037f + 2.0f * i);
        if (l.follow)
        {
            const float dx = l.aim.x - d.x, dy = l.aim.y - G - d.tall, dz = l.aim.z - d.z;
            y = -atan2f(dz, dx) * RAD2DEG;
            e = ClampF(atan2f(dy, sqrtf(dx * dx + dz * dz)) * RAD2DEG, 6.0f, 89.0f);
        }
        // Heavy things on motors: the bigger, the slower, and never the long way round.
        const float quick = (i == 2 ? 14.0f : 40.0f) * dt, turn = fmodf(y - yaw[i] + 540.0f + 720.0f, 360.0f) - 180.0f;
        yaw[i] += ClampF(turn, -quick, quick); elev[i] += ClampF(e - elev[i], -quick, quick);
        DishHead(d, yaw[i], elev[i]);
    }
}

void DrawProgramLights(const SiteLook &l, float night, float blink)
{
    if (!l.program) return;
    auto beacon = [&](Vector3 p) { render::Lamp(p, 0.40f, RED_LAMP, blink, 2.0f); };
    if (l.hall[0] >= 3) beacon({-64.0f, G + 16.1f, -69.8f});
    if (l.hall[5] >= 1) beacon({-59.2f, G + 3.5f, 43.3f});
    if (l.hall[2] >= 3) beacon({28.0f, G + 8.6f, -82.5f});
    if (night < 0.04f) return;
    const Color warm = {255, 224, 176, 255}, pink = {255, 120, 220, 255};
    auto lamp = [&](Vector3 p, Color c, float r) { render::Lamp(p, 0.36f, c, 0.8f * night, 1.6f); render::Glow(p, r, c, 0.13f * night * night); };
    lamp({-62.0f, G + 1.1f, 26.0f}, warm, 3.0f);
    if (l.hall[1] >= 3) render::Glow({-54.6f, G + 0.8f, 23.6f}, 4.6f, pink, 0.22f * night);
    for (int i = 0; i < 3; ++i) lamp({-101.5f + 4.0f * i, G + 1.2f, 24.3f}, warm, 2.4f);
    lamp({-56.6f, G + 1.1f, 41.9f}, warm, 2.6f);
    if (l.hall[0] >= 2) render::Glow({-64.0f, G + 7.6f, -67.6f}, 5.0f, warm, 0.14f * night);
}
