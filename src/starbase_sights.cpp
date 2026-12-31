// What there is to see at Starbase besides the pads: the test site with its stand and flame deflector, the
// plant that makes oxygen out of air, Starhopper, the village of silver trailers, the sign at the corner,
// the countdown clock. None of it moves.

#include "starbase.h"
#include "starbase_parts.h"
#include "site.h"
#include "site_ops.h"
#include "geo.h"
#include "missions_draw.h"

namespace
{
using namespace parts;

const Color SILVER = {206, 210, 214, 255}, RUST = {128, 92, 66, 255};

void UprightTank(float x, float z, float r, float h, Color band)
{
    geo::Surface skin(geo::TANK);
    const Vector2 rim[8] = {{r, 0.0f}, {r, h}, {r * 0.96f, h + r * 0.16f}, {r * 0.84f, h + r * 0.32f}, {r * 0.62f, h + r * 0.45f}, {r * 0.36f, h + r * 0.53f}, {r * 0.12f, h + r * 0.56f}, {0.02f, h + r * 0.565f}};
    geo::Lathe({x, 0, z}, rim, 8, 28, TANK_WHITE);
    DrawCylinder({x, h * 0.72f, z}, r * 1.012f, r * 1.012f, 0.32f, 28, band);
    geo::Surface plain(geo::PLAIN);
    for (int s = -1; s <= 1; s += 2) Bar({x + s * 0.12f, 0.0f, z + r + 0.08f}, {x + s * 0.12f, h + 0.5f, z + r + 0.08f}, 0.03f, YELLOW_P);
    for (float y = 0.2f; y < h + 0.4f; y += 0.22f) Bar({x - 0.12f, y, z + r + 0.08f}, {x + 0.12f, y, z + r + 0.08f}, 0.02f, YELLOW_P);
}

// ------------------------------------------------------------------ where engines are tried out
void TestSite()
{
    const float top = ops::TEST_DECK - G;
    At at(ops::TEST_X, G, ops::TEST_Z);
    {
        geo::Surface skin(geo::CONCRETE_SKIN);
        for (int sx = -1; sx <= 1; sx += 2) for (int sz = -1; sz <= 1; sz += 2) { Slab(sx * 2.1f - 0.42f, sx * 2.1f + 0.42f, 0.0f, top - 0.8f, sz * 2.1f - 0.42f, sz * 2.1f + 0.42f, CONCRETE); }
        for (int s = -1; s <= 1; s += 2) Slab(-7.6f, 1.6f, 0.0f, 1.5f, s * 1.9f - 0.22f, s * 1.9f + 0.22f, CONCRETE);         // the walls that lead the fire out
        Slab(1.7f, 2.6f, 0.0f, 2.9f, -1.7f, 1.7f, CONCRETE);
    }
    {
        const Vector2 wedge[5] = {{1.75f, 0.0f}, {1.75f, 2.7f}, {0.9f, 1.35f}, {-0.9f, 0.42f}, {-3.4f, 0.05f}};     // the deflector, a steel slide
        geo::Prism(wedge, 5, -1.66f, 1.66f, {104, 96, 90, 255});
    }
    for (int k = 0; k < 7; ++k) DrawCylinderEx({0.95f, 1.42f, -1.4f + 0.46f * k}, {0.75f, 1.46f, -1.4f + 0.46f * k}, 0.06f, 0.05f, 8, GALV);       // water jets
    // The table and the ring that holds the ship down.
    for (int s = -1; s <= 1; s += 2) { Slab(-2.7f, 2.7f, top - 0.85f, top - 0.35f, s * 2.1f - 0.30f, s * 2.1f + 0.30f, STEEL_MD); Slab(s * 2.1f - 0.30f, s * 2.1f + 0.30f, top - 0.85f, top - 0.35f, -2.1f, 2.1f, STEEL_MD); }
    const Vector2 out[3] = {{1.90f, top - 0.80f}, {1.95f, top - 0.20f}, {1.80f, top - 0.04f}}, in[2] = {{1.20f, top - 0.80f}, {1.16f, top - 0.03f}}, lid[2] = {{1.80f, top - 0.04f}, {1.16f, top - 0.03f}};
    geo::Lathe({0, 0, 0}, out, 3, 40, {112, 118, 126, 255});
    geo::Lathe({0, 0, 0}, in, 2, 40, {56, 58, 62, 255}, true);
    geo::Lathe({0, 0, 0}, lid, 2, 40, {92, 98, 106, 255});
    for (int i = 0; i < 12; ++i) { const float a = 2.0f * MY_PI * i / 12.0f; geo::Beam({1.62f * cosf(a), top + 0.08f, 1.62f * sinf(a)}, {1.08f * cosf(a), top + 0.08f, 1.08f * sinf(a)}, 0.18f, 0.20f, YELLOW_P); }
    for (int s = -1; s <= 1; s += 2)
    {
        Slab(-2.9f, 2.9f, top - 0.34f, top - 0.29f, s * 2.45f - 0.42f, s * 2.45f + 0.42f, STEEL_MD);
        for (float h : {0.05f, 0.24f}) Bar({-2.9f, top + h - 0.10f, s * 2.86f}, {2.9f, top + h - 0.10f, s * 2.86f}, 0.03f, YELLOW_P);
        for (int k = 0; k <= 6; ++k) Bar({-2.9f + k * 0.966f, top - 0.30f, s * 2.86f}, {-2.9f + k * 0.966f, top + 0.15f, s * 2.86f}, 0.03f, YELLOW_P);
    }
    for (int i = 0; i < 2; ++i)         // stairs
    {
        const float h = i * 1.98f, x0 = i ? 5.6f : 3.0f, x1 = i ? 3.0f : 5.6f, z = 2.2f + i * 0.55f;
        geo::Beam({x0, h, z}, {x1, h + 1.98f, z}, 0.46f, 0.07f, GALV);
        for (int s = -1; s <= 1; s += 2) Bar({x0, h + 0.42f, z + s * 0.23f}, {x1, h + 2.40f, z + s * 0.23f}, 0.03f, YELLOW_P);
        Slab(x1 - 0.4f, x1 + 0.4f, h + 1.93f, h + 1.99f, 1.9f, 3.1f, STEEL_MD);
    }
    // The mast with the pipes that fill it, and two arms.
    Lattice({3.5f, 0.0f, -1.7f}, {3.5f, 15.0f, -1.7f}, 1.0f, 14, 0.075f, STEEL_MD, 0.0f);
    for (float y : {top + 0.9f, top + 8.8f})
    {
        for (int s = -1; s <= 1; s += 2) Bar({3.1f, y + s * 0.22f, -1.5f}, {1.10f, y + s * 0.10f, -0.42f}, 0.08f, STEEL_MD);
        Pipe({{3.9f, 0.4f, -2.3f}, {3.9f, y, -2.3f}, {3.1f, y, -1.4f}, {1.05f, y, -0.36f}}, 0.09f, y < 8.0f ? LOX_BLUE : CH4_RED);
    }
    DrawCube({3.5f, 15.2f, -1.7f}, 0.9f, 0.10f, 0.9f, STEEL_DK);
    // Its own small tank farm, a water tower and the bunker they watch from.
    UprightTank(8.6f, -6.4f, 0.95f, 5.4f, LOX_BLUE);
    UprightTank(11.0f, -6.4f, 0.95f, 5.4f, LOX_BLUE);
    UprightTank(13.4f, -6.4f, 0.95f, 5.4f, CH4_RED);
    for (int k = 0; k < 2; ++k) Pipe({{8.0f, 0.22f, -5.0f + 0.3f * k}, {5.2f, 0.22f, -5.0f + 0.3f * k}, {3.9f, 0.22f, -3.6f + 0.3f * k}, {3.9f, 0.4f, -2.3f}}, 0.09f, k ? CH4_RED : LOX_BLUE);
    {
        const float x = 13.6f, z = 1.4f;
        for (int k = 0; k < 4; ++k) { const float a = 0.785f + 1.5708f * k; Bar({x + 1.5f * cosf(a), 0.0f, z + 1.5f * sinf(a)}, {x + 0.95f * cosf(a), 6.4f, z + 0.95f * sinf(a)}, 0.16f, GALV); Bar({x + 1.5f * cosf(a), 0.0f, z + 1.5f * sinf(a)}, {x + 1.2f * cosf(a + 1.5708f), 3.2f, z + 1.2f * sinf(a + 1.5708f)}, 0.05f, GALV); }
        geo::Surface skin(geo::TANK);
        Vector2 bowl[17];
        for (int i = 0; i < 17; ++i) { const float a = MY_PI * (i / 16.0f - 0.5f); bowl[i] = {std::max(1.74f * cosf(a), 0.02f), 7.6f + 1.86f * sinf(a)}; }
        geo::Lathe({x, 0, z}, bowl, 17, 36, TANK_WHITE);
        DrawCylinder({x, 0.0f, z}, 0.14f, 0.14f, 5.9f, 10, {74, 120, 152, 255});
    }
    Pipe({{13.6f, 0.24f, 1.4f}, {13.6f, 0.24f, 0.0f}, {2.4f, 0.24f, 0.0f}}, 0.15f, {74, 120, 152, 255});
    {
        geo::Surface skin(geo::CONCRETE_SKIN);
        Slab(12.0f, 15.0f, 0.0f, 1.0f, 5.4f, 7.4f, CONCRETE);
        const Vector2 earth[3] = {{10.6f, 0.0f}, {12.0f, 0.0f}, {12.0f, 1.05f}};
        geo::Prism(earth, 3, 5.2f, 7.6f, {128, 118, 96, 255});
    }
    Slab(11.98f, 15.02f, 0.62f, 0.76f, 5.38f, 7.42f, DARK_WALL);
    Text("TEST SITE", {8.2f, 0.7f, 9.9f}, 0.72f, 0.13f, 0.10f, {232, 234, 236, 255});
    for (float x : {8.0f, 14.2f}) Slab(x - 0.05f, x + 0.05f, 0.0f, 1.6f, 9.82f, 9.88f, GALV);
    Slab(7.9f, 14.3f, 0.58f, 0.64f, 9.82f, 9.88f, GALV);
}

// ------------------------------------------------------------------ oxygen and nitrogen, made out of air
void AirPlant()
{
    At at(-99.0f, G, -84.0f);
    {
        geo::Surface skin(geo::CLADDING);
        Slab(-2.2f, 2.2f, 0.0f, 19.0f, -2.0f, 2.0f, {226, 228, 230, 255});            // the cold box
        Slab(2.2f, 4.6f, 0.0f, 9.5f, -1.4f, 1.4f, {214, 217, 220, 255});
        Slab(-7.4f, -2.8f, 0.0f, 3.4f, 3.4f, 9.4f, {168, 176, 184, 255});               // compressors
    }
    Slab(-2.3f, 2.3f, 19.0f, 19.2f, -2.1f, 2.1f, STEEL_DK);
    for (float y : {4.5f, 9.0f, 13.5f, 18.0f})      // galleries round it
    {
        Slab(-2.9f, 2.9f, y, y + 0.06f, 2.0f, 2.7f, STEEL_MD);
        for (float h : {0.26f, 0.5f}) Bar({-2.9f, y + h, 2.68f}, {2.9f, y + h, 2.68f}, 0.03f, YELLOW_P);
        for (int k = 0; k <= 5; ++k) Bar({-2.9f + 1.16f * k, y, 2.68f}, {-2.9f + 1.16f * k, y + 0.5f, 2.68f}, 0.03f, YELLOW_P);
    }
    for (int k = 0; k < 4; ++k) geo::Beam({k & 1 ? 2.7f : -2.7f, 4.5f * k, 2.35f}, {k & 1 ? -2.7f : 2.7f, 4.5f * (k + 1), 2.35f}, 0.34f, 0.06f, GALV);
    DrawCylinder({5.6f, 0.0f, 3.0f}, 0.75f, 0.80f, 12.0f, 24, {206, 210, 214, 255});       // washes the air
    DrawCylinder({5.6f, 12.0f, 3.0f}, 0.30f, 0.75f, 0.5f, 24, {206, 210, 214, 255});
    for (int k = 0; k < 2; ++k) DrawCylinder({-4.2f - 1.9f * k, 0.0f, -1.0f}, 0.8f, 0.8f, 4.4f, 20, {190, 196, 202, 255});
    Pipe({{5.6f, 11.0f, 2.3f}, {5.6f, 11.0f, 0.0f}, {4.6f, 9.0f, 0.0f}}, 0.24f, GALV);
    Pipe({{-5.0f, 3.4f, 4.0f}, {-5.0f, 5.4f, 4.0f}, {-5.0f, 5.4f, -1.0f}, {-2.2f, 5.4f, -1.0f}}, 0.26f, GALV);
    UprightTank(1.6f, 8.2f, 1.7f, 7.0f, LOX_BLUE);
    UprightTank(5.6f, 8.2f, 1.7f, 7.0f, N2_GREEN);
    for (int k = 0; k < 3; ++k)     // cooling towers with their fans
    {
        const float x = -6.6f + 2.3f * k;
        Slab(x - 1.0f, x + 1.0f, 0.3f, 2.2f, -7.4f, -5.4f, {150, 158, 164, 255});
        DrawCylinder({x, 2.2f, -6.4f}, 0.75f, 0.85f, 0.5f, 20, STEEL_MD);
        DrawCylinder({x, 2.62f, -6.4f}, 0.64f, 0.64f, 0.05f, 20, STEEL_DK);
    }
}

// ------------------------------------------------------------------ the first one that ever flew
void Starhopper(float x, float z)
{
    At at(x, G, z, 24.0f);
    {
        geo::Surface skin(geo::STEEL_SKIN);
        const Vector2 hull[8] = {{HULL, 0.95f}, {HULL + 0.01f, 1.5f}, {HULL - 0.01f, 2.0f}, {HULL + 0.012f, 2.6f}, {HULL, 3.3f}, {HULL * 0.92f, 3.62f}, {HULL * 0.55f, 3.86f}, {0.02f, 3.95f}};
        geo::Lathe({0, 0, 0}, hull, 8, 40, {186, 190, 196, 255});
        const Vector2 floor[2] = {{0.02f, 0.95f}, {HULL, 0.95f}};
        geo::Lathe({0, 0, 0}, floor, 2, 40, {96, 98, 102, 255}, true);
    }
    for (int k = 0; k < 3; ++k)
    {
        const float a = 2.0f * MY_PI * k / 3.0f + 0.4f, c = cosf(a), s = sinf(a);
        {
            geo::Surface skin(geo::STEEL_SKIN);
            DrawCylinderEx({1.42f * c, 3.0f, 1.42f * s}, {1.52f * c, 0.14f, 1.52f * s}, 0.22f, 0.30f, 18, {178, 182, 188, 255});
            geo::Beam({0.96f * c, 2.0f, 0.96f * s}, {1.40f * c, 1.8f, 1.40f * s}, 0.10f, 1.9f, {170, 174, 180, 255});
        }
        DrawCylinder({1.52f * c, 0.0f, 1.52f * s}, 0.34f, 0.36f, 0.14f, 18, STEEL_DK);
    }
    // Cameras, a radar and lamps: today it works as a mast.
    Bar({0.2f, 3.9f, 0.0f}, {0.2f, 5.2f, 0.0f}, 0.06f, GALV);
    DrawCube({0.2f, 5.0f, 0.12f}, 0.7f, 0.12f, 0.10f, DARK_WALL);
    DrawSphereEx({-0.45f, 4.05f, 0.2f}, 0.20f, 8, 12, WHITE_WALL);
    geo::Surface skin(geo::CONCRETE_SKIN);
    DrawCylinder({0, 0, 0}, 2.3f, 2.4f, 0.08f, 32, CONCRETE);
}

// ------------------------------------------------------------------ where some of them live
void Trailer(float x, float z, float yaw, unsigned id)
{
    At at(x, G, z, yaw);
    {
        geo::Surface skin(geo::STEEL_SKIN);
        Vector2 rim[13];            // a loaf: round at both ends
        for (int i = 0; i < 13; ++i) { const float u = i / 12.0f, e = std::min(u, 1.0f - u) / 0.24f; rim[i] = {std::max(0.30f * (e < 1.0f ? sqrtf(1.0f - (1.0f - e) * (1.0f - e)) : 1.0f), 0.02f), (u - 0.5f) * 1.95f}; }
        rlPushMatrix();
        rlTranslatef(0, 0.42f, 0); rlRotatef(90.0f, 0, 0, 1);
        geo::Lathe({0, 0, 0}, rim, 13, 20, SILVER);
        rlPopMatrix();
    }
    for (int s = -1; s <= 1; s += 2) { Wheel(0.12f, 0.09f, s * 0.24f, 0.09f, 0.06f); Wheel(-0.12f, 0.09f, s * 0.24f, 0.09f, 0.06f); }
    for (float wx : {-0.55f, 0.08f, 0.60f}) Slab(wx - 0.14f, wx + 0.14f, 0.44f, 0.60f, 0.255f, 0.292f, {24, 28, 34, 255});
    Slab(-0.26f, -0.10f, 0.16f, 0.62f, 0.27f, 0.302f, {150, 154, 160, 255});
    Bar({0.95f, 0.18f, 0.0f}, {1.25f, 0.18f, 0.0f}, 0.05f, STEEL_DK);
    // An awning, a table and a light at the door.
    const Color cloth[3] = {{214, 84, 52, 255}, {60, 120, 150, 255}, {236, 190, 74, 255}};
    geo::Beam({-0.2f, 0.72f, 0.30f}, {-0.2f, 0.58f, 0.86f}, 1.1f, 0.02f, cloth[id % 3]);
    for (int s = -1; s <= 1; s += 2) Bar({-0.2f + s * 0.52f, 0.0f, 0.84f}, {-0.2f + s * 0.52f, 0.58f, 0.84f}, 0.02f, GALV);
    DrawCylinder({-0.2f, 0.0f, 0.62f}, 0.15f, 0.03f, 0.18f, 10, RUST);
    geo::Glowing on(0.85f);
    DrawCube({-0.02f, 0.60f, 0.31f}, 0.05f, 0.05f, 0.04f, LAMP);
}
void Village()
{
    for (int row = 0; row < 2; ++row)
        for (int i = 0; i < 6; ++i)
            if (row * 6 + i != 4) Trailer(-107.0f + i * 3.1f, 28.6f + row * 8.6f, 6.0f * (Hash01(row * 10u + i) - 0.5f), (unsigned)(row * 7 + i));
    { At at(-94.0f, G, 31.8f, 90.0f); Car(2, CarPaint(3u)); }
    { At at(-94.4f, G, 37.6f, 4.0f); Car(0, CarPaint(12u)); }
    // Lights on a string between posts.
    for (int i = 0; i < 5; ++i)
    {
        const float x0 = -108.0f + i * 3.6f, x1 = x0 + 3.6f;
        Bar({x0, G, 31.6f}, {x0, G + 1.35f, 31.6f}, 0.04f, GALV);
        for (int k = 0; k < 7; ++k)
        {
            const float u = (k + 0.5f) / 7.0f;
            geo::Glowing on(0.9f);
            DrawSphereEx({LerpF(x0, x1, u), G + 1.33f - 0.9f * u * (1.0f - u), 31.6f}, 0.035f, 4, 6, {255, 220, 160, 255});
        }
    }
}

// ------------------------------------------------------------------ at the roads
void Corner()
{
    const char *line = "GATEWAY TO MARS";
    const float h = 0.78f, w = TextWidth(line, h), x = -65.0f, z = 29.8f;
    { geo::Surface skin(geo::CONCRETE_SKIN); Slab(x - w * 0.5f - 0.9f, x + w * 0.5f + 0.9f, G, G + 0.30f, z - 0.4f, z + 0.4f, CONCRETE); }
    { geo::Surface skin(geo::PAINT_SKIN); Slab(x - w * 0.5f - 0.5f, x + w * 0.5f + 0.5f, G + 0.30f, G + 1.62f, z - 0.12f, z + 0.12f, {26, 30, 36, 255}); }
    geo::Glowing on(0.55f);
    Text(line, {x - w * 0.5f, G + 0.56f, z + 0.16f}, h, 0.13f, 0.06f, {250, 250, 252, 255});
}
void ClockBoard()
{
    At at(ops::CLOCK.x, G, ops::CLOCK.y);
    { geo::Surface skin(geo::CONCRETE_SKIN); Slab(-2.1f, 2.1f, 0.0f, 0.42f, -0.35f, 0.35f, CONCRETE); }
    for (int s = -1; s <= 1; s += 2) Slab(s * 1.7f - 0.08f, s * 1.7f + 0.08f, 0.42f, 0.86f, -0.10f, 0.10f, STEEL_MD);
    Slab(-1.95f, 1.95f, 0.82f, 1.98f, -0.12f, 0.12f, {14, 15, 18, 255});
    for (float y : {0.80f, 2.0f}) Slab(-2.0f, 2.0f, y - 0.03f, y + 0.03f, -0.15f, 0.16f, STEEL_MD);
}
void GatePosts()
{
    const Vector2 post[3] = {{-79.5f, -46.1f}, {-45.3f, 24.8f}, {-76.0f, 32.0f}};
    for (const Vector2 &p : post)
    {
        DrawCube({p.x, G + 0.26f, p.y}, 0.24f, 0.52f, 0.24f, YELLOW_P);
        DrawCube({p.x, G + 0.60f, p.y}, 0.05f, 0.24f, 0.05f, STEEL_DK);
        DrawCube({p.x, G + 0.85f, p.y}, 0.42f, 0.16f, 0.10f, DARK_WALL);
    }
    At at(-81.8f, G, -47.6f);       // the guard at the first one
    DrawCube({0, 0.45f, 0}, 0.9f, 0.9f, 0.9f, WHITE_WALL);
    { geo::Surface skin(geo::GLASS); DrawCube({0, 0.52f, 0}, 0.93f, 0.34f, 0.93f, DARK_WALL); }
    DrawCube({0, 0.95f, 0}, 1.2f, 0.10f, 1.2f, DARK_WALL);
}
} // namespace

void DrawSights()
{
    TestSite();
    AirPlant();
    Starhopper(-68.4f, 11.4f);
    Village();
    Corner();
    ClockBoard();
    GatePosts();
    DrawHopSite();
    // Blocks for the rings the crane stacks, and the crane's own tracks.
    for (float yaw : {ops::CRANE_A, ops::CRANE_B})
    {
        const Vector2 p = ops::CraneSpot(yaw);
        for (int i = 0; i < 8; ++i) DrawCube({p.x + HULL * cosf(0.785f * i), G + 0.09f, p.y + HULL * sinf(0.785f * i)}, 0.22f, 0.18f, 0.22f, YELLOW_P);
    }
    At at(ops::CRANE_AT.x, G, ops::CRANE_AT.y, 38.0f);
    CraneTracks();
}
