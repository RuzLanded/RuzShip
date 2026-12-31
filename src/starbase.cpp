// The launch site: Mega Bays, factory, second pad, tank farm, rocket garden, cranes,
// traffic and crew. Lengths follow the vehicles: about 4.2 m to a unit.

#include "starbase.h"
#include "starbase_parts.h"
#include "site.h"
#include "site_ops.h"
#include "util.h"
#include "mechazilla.h"
#include "renderer.h"
#include "raymath.h"
#include <cstring>
#include "geo_draw.h"

namespace
{
using namespace parts;

// ------------------------------------------------------------------ the halls
void MegaBay(float x, int number)
{
    const float W = 15.0f, D = 18.0f, H = 25.5f, z = -92.0f, DW = 9.4f, DH = 21.0f, side = (W - DW) * 0.5f;
    At at(x, G, z);
    const float f = D * 0.5f;
    {
        geo::Surface skin(geo::CLADDING);
        for (int s = -1; s <= 1; s += 2)
        {
            Slab(s * W * 0.5f - 0.18f, s * W * 0.5f + 0.18f, 0.7f, H, -f, f, WHITE_WALL);
            Slab(s * (DW * 0.5f + side * 0.5f) - side * 0.5f, s * (DW * 0.5f + side * 0.5f) + side * 0.5f, 0.7f, H, f - 0.32f, f, WHITE_WALL);
        }
        Slab(-W * 0.5f, W * 0.5f, 0.7f, H, -f, -f + 0.32f, WHITE_WALL);
        Slab(-DW * 0.5f, DW * 0.5f, DH, H, f - 0.32f, f, WHITE_WALL);
    }
    {
        geo::Surface skin(geo::CONCRETE_SKIN);      // plinth
        for (int s = -1; s <= 1; s += 2)
        {
            Slab(s * W * 0.5f - 0.24f, s * W * 0.5f + 0.24f, 0.0f, 0.75f, -f - 0.05f, f + 0.05f, CONCRETE);
            Slab(s * (DW * 0.5f + side * 0.5f) - side * 0.5f, s * (DW * 0.5f + side * 0.5f) + side * 0.5f, 0.0f, 0.75f, f - 0.36f, f + 0.06f, CONCRETE);
        }
        Slab(-W * 0.5f, W * 0.5f, 0.0f, 0.75f, -f - 0.06f, -f + 0.36f, CONCRETE);
    }
    {
        geo::Surface skin(geo::GLASS);              // light bands
        Slab(-W * 0.5f + 0.8f, W * 0.5f - 0.8f, H - 3.15f, H - 1.05f, f - 0.1f, f + 0.045f, DARK_WALL);
        for (int s = -1; s <= 1; s += 2) Slab(s * W * 0.5f - 0.225f, s * W * 0.5f + 0.225f, H - 3.15f, H - 1.05f, -f + 1.2f, f - 1.2f, DARK_WALL);
    }
    for (int s = -1; s <= 1; s += 2)                // door frame, corner posts
    {
        Slab(s * DW * 0.5f - 0.28f, s * DW * 0.5f + 0.28f, 0.0f, DH + 0.4f, f - 0.10f, f + 0.26f, DARK_WALL);
        Slab(s * W * 0.5f - 0.24f, s * W * 0.5f + 0.24f, 0.0f, H + 0.1f, f - 0.2f, f + 0.08f, GREY_WALL);
        for (int k = 0; k < 8; ++k) Slab(s * DW * 0.5f - 0.285f, s * DW * 0.5f + 0.285f, 0.2f + k * 0.36f, 0.38f + k * 0.36f, f - 0.05f, f + 0.27f, YELLOW_P);
    }
    Slab(-DW * 0.5f - 0.3f, DW * 0.5f + 0.3f, DH, DH + 0.55f, f - 0.1f, f + 0.30f, DARK_WALL);
    {
        geo::Surface skin(geo::ROOFING);
        Slab(-W * 0.5f - 0.1f, W * 0.5f + 0.1f, H, H + 0.25f, -f - 0.1f, f + 0.1f, {188, 190, 190, 255});
    }
    for (int s = -1; s <= 1; s += 2)                // parapet
    {
        Slab(s * (W * 0.5f + 0.1f) - 0.09f, s * (W * 0.5f + 0.1f) + 0.09f, H, H + 0.7f, -f - 0.19f, f + 0.19f, GREY_WALL);
        Slab(-W * 0.5f - 0.1f, W * 0.5f + 0.1f, H, H + 0.7f, s * (f + 0.1f) - 0.09f, s * (f + 0.1f) + 0.09f, GREY_WALL);
    }
    for (int k = 0; k < 6; ++k)                     // roof plant
    {
        const float px = -4.6f + (k % 3) * 4.6f, pz = -4.0f + (k / 3) * 7.0f;
        DrawCube({px, H + 0.75f, pz}, 2.0f, 0.95f, 1.4f, {176, 180, 184, 255});
        for (int s = -1; s <= 1; s += 2) DrawCylinder({px + s * 0.48f, H + 1.22f, pz}, 0.36f, 0.36f, 0.12f, 14, STEEL_DK);
    }

    // Inside: columns, girts, crane runway and lamps.
    {
        geo::Surface skin(geo::LIT);
        Slab(-W * 0.5f + 0.19f, W * 0.5f - 0.19f, 0.0f, H - 0.1f, -f + 0.33f, -f + 0.40f, {172, 177, 182, 255});
        for (int s = -1; s <= 1; s += 2)
        {
            Slab(s * (W * 0.5f - 0.22f) - 0.035f, s * (W * 0.5f - 0.22f) + 0.035f, 0.0f, H - 0.1f, -f + 0.3f, f - 0.34f, {160, 165, 171, 255});
            for (int k = 0; k <= 6; ++k)
            {
                const float cz = -f + 0.75f + k * (D - 1.5f) / 6.0f;
                Slab(s * (W * 0.5f - 0.55f) - 0.22f, s * (W * 0.5f - 0.55f) + 0.22f, 0.0f, H - 1.2f, cz - 0.10f, cz + 0.10f, {118, 126, 134, 255});
            }
            for (int k = 1; k <= 7; ++k) Slab(s * (W * 0.5f - 0.36f) - 0.10f, s * (W * 0.5f - 0.36f) + 0.10f, k * 3.0f, k * 3.0f + 0.16f, -f + 0.4f, f - 0.5f, {118, 126, 134, 255});
            Slab(s * (W * 0.5f - 0.95f) - 0.22f, s * (W * 0.5f - 0.95f) + 0.22f, H - 3.2f, H - 2.7f, -f + 0.5f, f - 0.6f, YELLOW_P);
            for (int k = 0; k < 4; ++k)             // work galleries along the walls
            {
                const float y = 3.4f + k * 3.9f, in = s * (W * 0.5f - 1.15f);
                Slab(in - 0.62f, in + 0.62f, y, y + 0.09f, -f + 0.6f, f - 1.4f, {104, 110, 117, 255});
                for (float h : {0.26f, 0.48f}) Slab(in - s * 0.62f - 0.018f, in - s * 0.62f + 0.018f, y + h, y + h + 0.03f, -f + 0.6f, f - 1.4f, YELLOW_P);
                for (int m = 0; m <= 8; ++m) { const float pz = LerpF(-f + 0.6f, f - 1.4f, m / 8.0f); Slab(in - s * 0.62f - 0.018f, in - s * 0.62f + 0.018f, y, y + 0.5f, pz - 0.018f, pz + 0.018f, YELLOW_P); }
            }
        }
        for (int k = 0; k <= 5; ++k)                // roof trusses
        {
            const float tz = -f + 1.2f + k * (D - 2.4f) / 5.0f;
            Slab(-W * 0.5f + 0.4f, W * 0.5f - 0.4f, H - 0.55f, H - 0.35f, tz - 0.08f, tz + 0.08f, {104, 110, 117, 255});
            Slab(-W * 0.5f + 0.4f, W * 0.5f - 0.4f, H - 1.60f, H - 1.45f, tz - 0.08f, tz + 0.08f, {104, 110, 117, 255});
            for (int m = 0; m < 10; ++m) Bar({LerpF(-W * 0.5f + 0.4f, W * 0.5f - 0.4f, m / 10.0f), (m & 1) ? H - 1.5f : H - 0.45f, tz}, {LerpF(-W * 0.5f + 0.4f, W * 0.5f - 0.4f, (m + 1) / 10.0f), (m & 1) ? H - 0.45f : H - 1.5f, tz}, 0.09f, {104, 110, 117, 255});
        }
        Slab(-W * 0.5f + 0.2f, W * 0.5f - 0.2f, H - 0.3f, H - 0.2f, -f + 0.3f, f - 0.3f, {150, 155, 160, 255});
    }
    for (int r = 0; r < 4; ++r)
        for (int k = 0; k < 4; ++k)
        {
            geo::Glowing on(0.95f);
            DrawCube({-4.8f + k * 3.2f, H - 1.72f, -f + 2.9f + r * 4.0f}, 1.5f, 0.08f, 0.28f, LAMP);
        }

    // Stair tower on the outer side, lettering, corner beacons.
    const float out = (number == 1 ? -1.0f : 1.0f) * (W * 0.5f + 1.15f);
    {
        geo::Surface skin(geo::CLADDING);
        Slab(out - 1.0f, out + 1.0f, 0.0f, H + 1.3f, f - 4.4f, f - 1.8f, DARK_WALL);
    }
    {
        geo::Surface skin(geo::GLASS);
        Slab(out - 0.5f, out + 0.5f, 1.0f, H + 0.6f, f - 1.85f, f - 1.75f, DARK_WALL);
    }
    Text(number == 1 ? "MEGA BAY 1" : "MEGA BAY 2", {-0.5f * TextWidth("MEGA BAY 1", 0.62f), DH + 0.62f, f + 0.06f}, 0.62f, 0.11f, 0.08f, DARK_WALL);
    Text(number == 1 ? "1" : "2", {-W * 0.5f + 0.62f, 16.6f, f + 0.04f}, 2.5f, 0.34f, 0.08f, DARK_WALL);
}

void Factory()
{
    const float x0 = -76.0f, x1 = -21.0f, z0 = -108.0f, z1 = -84.4f, H = 7.4f;
    At at(0, G, 0);
    {
        geo::Surface skin(geo::CLADDING);
        Slab(x0, x1, 5.3f, H, z1 - 0.3f, z1, WHITE_WALL);
        Slab(x0, x1, 0.6f, 2.1f, z1 - 0.3f, z1, WHITE_WALL);
        Slab(x0, x0 + 0.3f, 0.6f, H, z0, z1, WHITE_WALL);
        Slab(x1 - 0.3f, x1, 0.6f, H, z0, z1, WHITE_WALL);
        Slab(x0, x1, 0.6f, H, z0, z0 + 0.3f, WHITE_WALL);
        for (int k = 0; k < 4; ++k)     // roller doors
        {
            const float dx = -72.0f + k * 9.6f;
            Slab(dx, dx + 4.2f, 0.0f, 4.7f, z1 - 0.05f, z1 + 0.10f, {112, 120, 130, 255});
        }
    }
    {
        geo::Surface skin(geo::GLASS);
        Slab(x0 + 0.2f, x1 - 0.2f, 2.1f, 5.3f, z1 - 0.35f, z1 - 0.05f, DARK_WALL);
        Slab(-34.0f, -23.0f, 0.3f, 9.4f, z1 - 1.0f, z1 + 1.6f, DARK_WALL);          // entrance hall
    }
    {
        geo::Surface skin(geo::CONCRETE_SKIN);
        Slab(x0 - 0.06f, x1 + 0.06f, 0.0f, 0.62f, z0 - 0.06f, z1 + 0.05f, CONCRETE);
    }
    for (int k = 0; k < 4; ++k)
    {
        const float dx = -72.0f + k * 9.6f;
        for (int s = 0; s < 2; ++s) Slab(dx + s * 4.2f - 0.12f, dx + s * 4.2f + 0.12f, 0.0f, 4.9f, z1, z1 + 0.2f, DARK_WALL);
        Slab(dx - 0.12f, dx + 4.32f, 4.7f, 4.95f, z1, z1 + 0.7f, DARK_WALL);
    }
    Slab(-34.4f, -22.6f, 9.4f, 9.75f, z1 - 1.4f, z1 + 2.6f, WHITE_WALL);
    for (float px : {-34.1f, -22.9f}) Slab(px - 0.15f, px + 0.15f, 0.0f, 9.4f, z1 + 2.2f, z1 + 2.5f, WHITE_WALL);
    {
        geo::Surface skin(geo::ROOFING);
        Slab(x0, x1, H - 0.05f, H + 0.15f, z0, z1, {196, 198, 198, 255});
    }
    for (int s = 0; s < 2; ++s)
    {
        Slab(x0 - 0.05f, x1 + 0.05f, H, H + 0.55f, (s ? z1 : z0) - 0.12f, (s ? z1 : z0) + 0.12f, DARK_WALL);
        Slab((s ? x1 : x0) - 0.12f, (s ? x1 : x0) + 0.12f, H, H + 0.55f, z0, z1, DARK_WALL);
    }
    // Rows of skylights like saw teeth, air handling, ducts.
    for (int k = 0; k < 7; ++k)
    {
        const float rx = -73.0f + k * 5.6f;
        const Vector2 tooth[3] = {{rx, H + 0.1f}, {rx + 2.6f, H + 0.1f}, {rx + 0.5f, H + 1.5f}};
        geo::Surface skin(k & 1 ? geo::GLASS : geo::ROOFING);
        geo::Prism(tooth, 3, z0 + 3.0f, z1 - 7.5f, {186, 190, 194, 255});
    }
    for (int k = 0; k < 9; ++k)
    {
        const float rx = -73.0f + k * 4.5f;
        DrawCube({rx, H + 0.65f, z1 - 4.4f}, 2.2f, 1.0f, 1.5f, {180, 184, 188, 255});
        DrawCylinder({rx - 0.5f, H + 1.15f, z1 - 4.4f}, 0.42f, 0.42f, 0.12f, 14, STEEL_DK);
        DrawCylinder({rx + 0.5f, H + 1.15f, z1 - 4.4f}, 0.42f, 0.42f, 0.12f, 14, STEEL_DK);
        Bar({rx, H + 0.5f, z1 - 5.1f}, {rx, H + 0.5f, z1 - 7.3f}, 0.5f, GALV);
    }
    {
        geo::Glowing on(0.55f);
        Text("RUZFACTORY", {-72.5f, 5.72f, z1 + 0.10f}, 1.30f, 0.22f, 0.12f, {250, 252, 255, 255});
    }
    for (float lx = -80.0f; lx < -22.0f; lx += 7.0f)
        if (lx > x0 && lx < -35.0f)
        {
            geo::Glowing on(0.95f);
            DrawCube({lx, 5.15f, z1 + 0.16f}, 0.42f, 0.10f, 0.26f, LAMP);
        }
}

void Office()
{
    const float x0 = -76.0f, x1 = -52.0f, z0 = -73.5f, z1 = -66.0f;
    At at(0, G, 0);
    {
        geo::Surface skin(geo::GLASS);
        Slab(x0, x1, 0.1f, 5.0f, z0, z1, DARK_WALL);
        Slab(x0 + 7.0f, x1 - 5.0f, 5.0f, 6.4f, z0 + 1.0f, z1 - 1.0f, DARK_WALL);
    }
    for (int k = 0; k <= 3; ++k) Slab(x0 - 0.5f, x1 + 0.5f, k * 1.66f - 0.02f, k * 1.66f + 0.20f, z0 - 0.5f, z1 + (k ? 0.9f : 1.6f), WHITE_WALL);
    Slab(x0 + 6.6f, x1 - 4.6f, 6.4f, 6.6f, z0 + 0.6f, z1 - 0.4f, WHITE_WALL);
    for (int k = 0; k <= 8; ++k) Slab(LerpF(x0, x1, k / 8.0f) - 0.09f, LerpF(x0, x1, k / 8.0f) + 0.09f, 0.0f, 5.0f, z1 + 0.6f, z1 + 0.78f, WHITE_WALL);
    // Dish and masts of the control room on the roof.
    DrawCylinder({x1 - 2.6f, 5.2f, z0 + 3.0f}, 0.14f, 0.2f, 1.3f, 10, GALV);
    rlPushMatrix();
    rlTranslatef(x1 - 2.6f, 6.9f, z0 + 3.0f);
    rlRotatef(-38.0f, 0, 0, 1);
    Vector2 dish[8], back[8];
    for (int i = 0; i < 8; ++i) { const float r = 0.05f + 1.35f * i / 7.0f; dish[i] = back[i] = {r, 0.22f * r * r}; }
    geo::Lathe({0, 0, 0}, dish, 8, 26, {236, 238, 240, 255});
    geo::Lathe({0, 0.02f, 0}, back, 8, 26, {236, 238, 240, 255}, true);
    Bar({0, 0, 0}, {0, 0.95f, 0}, 0.05f, STEEL_DK);
    rlPopMatrix();
    for (int k = 0; k < 3; ++k) DrawCylinder({x0 + 2.0f + k * 1.2f, 5.2f, z0 + 2.0f}, 0.015f, 0.04f, 3.0f + k * 0.8f, 6, GALV);
    // Low concrete planters at the door.
    geo::Surface skin(geo::CONCRETE_SKIN);
    for (int k = 0; k < 4; ++k) Slab(x0 + 2.0f + k * 6.0f, x0 + 5.0f + k * 6.0f, 0.0f, 0.34f, z1 + 1.9f, z1 + 2.6f, CONCRETE);
}

void Tent(float x, float z, float len, float wide, float high)
{
    Vector2 arch[15];
    for (int i = 0; i < 15; ++i) { const float a = MY_PI * i / 14.0f; arch[i] = {0.5f * wide * cosf(a), high * powf(std::max(sinf(a), 0.0f), 0.62f)}; }
    At at(x, G, z);
    geo::Prism(arch, 15, -len * 0.5f, len * 0.5f, {228, 230, 230, 255});
    for (int k = 0; k <= 6; ++k)
        for (int i = 0; i < 14; ++i)
            Bar({arch[i].x * 1.004f, arch[i].y * 1.004f, LerpF(-0.5f, 0.5f, k / 6.0f) * len}, {arch[i + 1].x * 1.004f, arch[i + 1].y * 1.004f, LerpF(-0.5f, 0.5f, k / 6.0f) * len}, 0.07f, GALV);
    Slab(-wide * 0.24f, wide * 0.24f, 0.0f, high * 0.72f, len * 0.5f, len * 0.5f + 0.05f, {58, 64, 72, 255});
}

// ------------------------------------------------------------------ propellant
void LyingTank(float len, float r, Color band)      // along z, centred
{
    {
        geo::Surface skin(geo::TANK);
        Vector2 rim[12];
        for (int i = 0; i < 6; ++i)
        {
            const float a = 1.5708f * i / 5.0f;
            rim[i] = {std::max(r * sinf(a), 0.02f), -0.5f * len + 0.55f * r * (1.0f - cosf(a))};
            rim[11 - i] = {rim[i].x, -rim[i].y};
        }
        rlPushMatrix();
        rlTranslatef(0, 0.55f + r, 0);
        rlRotatef(90.0f, 1, 0, 0);
        geo::Lathe({0, 0, 0}, rim, 12, 28, TANK_WHITE);
        rlPopMatrix();
    }
    const float y = 0.55f + r;
    for (int s = -1; s <= 1; s += 2)
    {
        DrawCylinderEx({0, y, s * len * 0.33f - 0.16f}, {0, y, s * len * 0.33f + 0.16f}, r * 1.012f, r * 1.012f, 28, band);
        geo::Surface skin(geo::CONCRETE_SKIN);
        Slab(-r * 0.86f, r * 0.86f, 0.0f, 0.55f + r * 0.42f, s * len * 0.27f - 0.18f, s * len * 0.27f + 0.18f, CONCRETE);
    }
    // Walkway on top with its ladder, valves in front.
    Slab(-0.22f, 0.22f, y + r + 0.05f, y + r + 0.08f, -len * 0.36f, len * 0.36f, STEEL_MD);
    for (int s = -1; s <= 1; s += 2)
    {
        Slab(s * 0.22f - 0.012f, s * 0.22f + 0.012f, y + r + 0.30f, y + r + 0.325f, -len * 0.36f, len * 0.36f, YELLOW_P);
        for (int k = 0; k <= 5; ++k) { const float pz = LerpF(-0.36f, 0.36f, k / 5.0f) * len; Slab(s * 0.22f - 0.012f, s * 0.22f + 0.012f, y + r + 0.05f, y + r + 0.32f, pz - 0.012f, pz + 0.012f, YELLOW_P); }
        Bar({s * 0.11f, 0.0f, len * 0.5f + 0.10f}, {s * 0.11f, y + r + 0.3f, len * 0.5f + 0.10f}, 0.03f, YELLOW_P);
    }
    for (float ly = 0.2f; ly < y + r; ly += 0.16f) Bar({-0.11f, ly, len * 0.5f + 0.10f}, {0.11f, ly, len * 0.5f + 0.10f}, 0.02f, YELLOW_P);
    DrawCylinder({0, y + r, -len * 0.42f}, 0.05f, 0.05f, 0.55f, 8, GALV);
    Pipe({{r * 0.5f, 0.75f, len * 0.5f - 0.1f}, {r * 0.5f, 0.75f, len * 0.5f + 0.35f}, {r * 0.5f, 0.24f, len * 0.5f + 0.35f}, {r * 0.5f, 0.24f, len * 0.5f + 0.95f}}, 0.07f, GALV);
    DrawCylinderEx({r * 0.5f - 0.12f, 0.75f, len * 0.5f + 0.18f}, {r * 0.5f + 0.12f, 0.75f, len * 0.5f + 0.18f}, 0.09f, 0.09f, 10, band);
}

void PumpSkid(unsigned id)
{
    Slab(-0.95f, 0.95f, 0.0f, 0.12f, -0.5f, 0.5f, STEEL_DK);
    const Color c = id % 3 == 0 ? LOX_BLUE : id % 3 == 1 ? GALV : CH4_RED;
    DrawCylinderEx({-0.75f, 0.42f, 0.1f}, {0.05f, 0.42f, 0.1f}, 0.24f, 0.24f, 16, {74, 98, 122, 255});
    DrawCylinderEx({0.05f, 0.42f, 0.1f}, {0.35f, 0.42f, 0.1f}, 0.15f, 0.15f, 12, STEEL_MD);
    DrawCylinder({0.55f, 0.12f, 0.1f}, 0.20f, 0.20f, 0.62f, 14, c);
    Pipe({{0.55f, 0.74f, 0.1f}, {0.55f, 1.0f, 0.1f}, {-0.2f, 1.0f, 0.1f}, {-0.2f, 1.0f, -0.4f}, {-0.2f, 0.2f, -0.4f}}, 0.055f, c);
    DrawCube({-0.55f, 0.52f, -0.34f}, 0.5f, 0.8f, 0.24f, {190, 193, 196, 255});
}

void TankFarm()
{
    // Two rows of lying tanks between the pads, a low wall around them, pumps in front.
    for (int row = 0; row < 2; ++row)
        for (int i = 0; i < 6; ++i)
        {
            At at(-45.2f + i * 3.3f, G, row ? -20.6f : -31.8f);
            LyingTank(8.6f, 1.18f, i < 3 ? LOX_BLUE : (i < 5 ? CH4_RED : N2_GREEN));
        }
    for (int i = 0; i < 6; ++i) { At at(-45.2f + i * 3.3f, G, -13.6f); PumpSkid((unsigned)i); }
    At at(0, G, 0);
    for (int k = 0; k < 4; ++k)     // manifolds between the rows
    {
        const Color c[4] = {LOX_BLUE, LOX_BLUE, CH4_RED, GALV};
        const float z = -26.55f + k * 0.26f, zf = -15.4f + k * 0.26f;
        DrawCylinderEx({-46.6f, 0.26f, z}, {-26.8f, 0.26f, z}, 0.085f, 0.085f, 10, c[k]);
        Pipe({{-46.6f, 0.26f, zf}, {-24.2f + k * 0.26f, 0.26f, zf}, {-24.2f + k * 0.26f, 0.26f, -26.0f}, {-24.2f + k * 0.26f, 3.0f, -26.0f}}, 0.085f, c[k]);
        // Pipe bridge: over the road to pad 2, and the other way to pad 1.
        Pipe({{-24.2f + k * 0.26f, 3.0f, -26.0f}, {-8.0f, 3.0f, -26.0f + k * 0.26f}, {-6.6f, 3.0f, -20.0f + k * 0.26f}, {-6.6f, 0.0f, -20.0f + k * 0.26f}}, 0.085f, c[k]);
        Pipe({{-46.6f, 0.26f, z}, {-48.4f, 0.26f, z}, {-48.4f, 0.26f, -28.6f + k * 0.26f}, {-59.0f, 0.26f, -28.6f + k * 0.26f}}, 0.085f, c[k]);
    }
    for (float x : {-20.0f, -14.5f, -9.0f})
    {
        for (int s = -1; s <= 1; s += 2) Slab(x - 0.08f, x + 0.08f, 0.0f, 3.2f, -25.6f + s * 0.75f - 0.08f, -25.6f + s * 0.75f + 0.08f, STEEL_MD);
        Slab(x - 0.09f, x + 0.09f, 2.72f, 2.88f, -26.6f, -24.6f, STEEL_MD);
    }
    geo::Surface skin(geo::CONCRETE_SKIN);
    Slab(-47.3f, -26.2f, 0.0f, 0.62f, -38.9f, -38.6f, CONCRETE);
    Slab(-47.4f, -47.1f, 0.0f, 0.62f, -38.9f, -30.0f, CONCRETE);
    Slab(-47.4f, -47.1f, 0.0f, 0.62f, -25.0f, -12.2f, CONCRETE);
    Slab(-26.4f, -26.1f, 0.0f, 0.62f, -38.9f, -27.6f, CONCRETE);
    Slab(-47.3f, -30.0f, 0.0f, 0.62f, -12.3f, -12.0f, CONCRETE);
}

// ------------------------------------------------------------------ pad 1
SiteLook look;
bool Built(int up) { return look.level[up] > 0; }

void PadOne(float time)
{
    DrawTowerAt(time, site::PAD1_X, site::PAD1_Z, Built(UP_TOWER) ? &look.arms : &ops::Now().arms);
    if (!geo::Collecting()) return;
    const float top = site::PAD1_DECK - G;
    At at(site::PAD1_X, G, site::PAD1_Z);
    {
        geo::Surface skin(geo::CONCRETE_SKIN);
        for (int i = 0; i < 6; ++i)     // six leaning legs
        {
            const float a = MY_PI / 6.0f + i * MY_PI / 3.0f;
            DrawCylinderEx({3.0f * cosf(a), 0.0f, 3.0f * sinf(a)}, {2.05f * cosf(a), top - 0.95f, 2.05f * sinf(a)}, 0.46f, 0.40f, 18, CONCRETE);
            DrawCylinder({3.0f * cosf(a), 0.0f, 3.0f * sinf(a)}, 0.72f, 0.78f, 0.34f, 20, CONCRETE);
        }
    }
    // The table: a deep steel ring with its hood boxes and hold-downs.
    const Vector2 out[4] = {{1.95f, top - 1.05f}, {2.55f, top - 0.85f}, {2.62f, top - 0.25f}, {2.40f, top - 0.04f}}, in[3] = {{1.95f, top - 1.05f}, {1.36f, top - 0.75f}, {1.30f, top - 0.02f}}, lid[2] = {{2.40f, top - 0.04f}, {1.30f, top - 0.02f}};
    geo::Lathe({0, 0, 0}, out, 4, 48, {106, 112, 120, 255});
    geo::Lathe({0, 0, 0}, in, 3, 48, {54, 58, 64, 255}, true);
    geo::Lathe({0, 0, 0}, lid, 2, 48, {92, 98, 106, 255});
    for (int i = 0; i < 20; ++i)
    {
        const float a = 2.0f * MY_PI * (i + 0.5f) / 20.0f, c = cosf(a), s = sinf(a);
        geo::Beam({1.72f * c, top + 0.10f, 1.72f * s}, {1.16f * c, top + 0.10f, 1.16f * s}, 0.17f, 0.20f, STEEL_MD);
        geo::Beam({2.58f * c, top - 0.55f, 2.58f * s}, {2.74f * c, top - 0.55f, 2.74f * s}, 0.34f, 0.44f, STEEL_DK);
        Bar({2.40f * c, top - 0.03f, 2.40f * s}, {2.40f * c, top + 0.32f, 2.40f * s}, 0.03f, YELLOW_P);
        const float b = 2.0f * MY_PI * (i + 1.5f) / 20.0f;
        Bar({2.40f * c, top + 0.31f, 2.40f * s}, {2.40f * cosf(b), top + 0.31f, 2.40f * sinf(b)}, 0.03f, YELLOW_P);
    }
    // Steel plate that is flooded with water, stairs, feed lines, quick disconnect.
    DrawCylinder({0, 0.0f, 0}, 2.35f, 2.45f, 0.16f, 40, {112, 118, 124, 255});
    for (int i = 0; i < 3; ++i)
        for (int k = 0; k < 24; ++k) { const float a = 2.0f * MY_PI * (k + 0.5f * i) / 24.0f, r = 0.7f + 0.65f * i; DrawCylinder({r * cosf(a), 0.16f, r * sinf(a)}, 0.03f, 0.04f, 0.03f, 6, STEEL_DK); }
    for (int k = 0; k < 3; ++k) Pipe({{-9.0f, 0.24f, 5.2f + 0.5f * k}, {-3.4f, 0.24f, 5.2f + 0.5f * k}, {-1.4f, 0.24f, 2.0f}}, 0.17f, {74, 120, 152, 255});
    for (int i = 0; i < 2; ++i)
    {
        const float h = i * (top - 0.2f) * 0.5f, h2 = (i + 1) * (top - 0.2f) * 0.5f, z = 3.4f + i * 0.6f, a = i ? 3.6f : -0.4f, b = i ? -0.4f : 3.6f;
        geo::Beam({a, h, z}, {b, h2, z}, 0.5f, 0.07f, GALV);
        for (int s = -1; s <= 1; s += 2) Bar({a, h + 0.42f, z + s * 0.25f}, {b, h2 + 0.42f, z + s * 0.25f}, 0.03f, YELLOW_P);
        Slab(b - 0.4f, b + 0.4f, h2 - 0.03f, h2 + 0.03f, 3.0f, 4.4f, STEEL_MD);
    }
    Slab(-0.75f, -0.05f, top - 0.1f, top - 0.04f, 2.3f, 4.4f, STEEL_MD);
    Slab(2.2f, 2.9f, top - 0.05f, top + 1.05f, -1.4f, -0.6f, STEEL_DK);
    Pipe({{2.6f, top, -1.0f}, {3.8f, top - 1.0f, -1.6f}, {4.4f, 0.3f, -3.0f}, {4.4f, 0.3f, -6.0f}}, 0.12f, LOX_BLUE);
    Pipe({{2.6f, top - 0.2f, -0.7f}, {4.1f, top - 1.3f, -1.2f}, {4.8f, 0.3f, -2.8f}, {4.8f, 0.3f, -6.0f}}, 0.12f, CH4_RED);
    for (int i = 0; i < 4; ++i)     // water tanks for the plate
    {
        geo::Surface skin(geo::TANK);
        const Vector2 rim[7] = {{1.0f, 0.0f}, {1.0f, 6.0f}, {0.94f, 6.25f}, {0.78f, 6.45f}, {0.5f, 6.6f}, {0.2f, 6.66f}, {0.02f, 6.67f}};
        geo::Lathe({-12.6f + (i % 2) * 2.4f, 0, 5.0f + (i / 2) * 2.6f}, rim, 7, 24, TANK_WHITE);
    }
}

// ------------------------------------------------------------------ small things
void FloodMast(float yaw)
{
    Lattice({0, 0, 0}, {0, 12.6f, 0}, 0.72f, 12, 0.06f, GALV, 0.0f);
    {
        geo::Surface skin(geo::CONCRETE_SKIN);
        DrawCube({0, 0.12f, 0}, 1.4f, 0.3f, 1.4f, CONCRETE);
    }
    DrawCube({0, 12.7f, 0}, 1.5f, 0.10f, 1.2f, STEEL_DK);
    rlPushMatrix();
    rlRotatef(yaw, 0, 1, 0);
    DrawCube({0, 13.25f, 0}, 2.3f, 1.05f, 0.08f, STEEL_DK);
    geo::Glowing on(0.95f);
    for (int i = 0; i < 4; ++i) for (int j = 0; j < 2; ++j) DrawCube({-0.84f + i * 0.56f, 13.0f + j * 0.52f, 0.10f}, 0.44f, 0.38f, 0.10f, {236, 243, 255, 255});
    rlPopMatrix();
}

void LampPost(float x, float z, float dx, float dz)     // the arm reaches towards (dx, dz)
{
    DrawCylinder({x, G, z}, 0.05f, 0.09f, 5.2f, 7, GALV);
    Bar({x, G + 5.15f, z}, {x + dx, G + 5.32f, z + dz}, 0.06f, GALV);
    geo::Glowing on(0.95f);
    DrawCube({x + dx, G + 5.27f, z + dz}, fabsf(dx) > fabsf(dz) ? 0.55f : 0.24f, 0.07f, fabsf(dx) > fabsf(dz) ? 0.24f : 0.55f, LAMP);
}

void Fence(Vector2 a, Vector2 b)
{
    const float len = sqrtf((b.x - a.x) * (b.x - a.x) + (b.y - a.y) * (b.y - a.y));
    const int n = std::max(1, (int)(len / 2.1f));
    for (int i = 0; i <= n; ++i)
    {
        const float x = LerpF(a.x, b.x, (float)i / n), z = LerpF(a.y, b.y, (float)i / n);
        Slab(x - 0.022f, x + 0.022f, G, G + 0.66f, z - 0.022f, z + 0.022f, GALV);
    }
    for (float h : {0.06f, 0.24f, 0.42f, 0.60f, 0.66f}) Bar({a.x, G + h, a.y}, {b.x, G + h, b.y}, 0.012f, {140, 146, 152, 255});
}

void Palm(float x, float z, float s, unsigned id)
{
    const float lean = 0.5f * (Hash01(id) - 0.5f), dir = 6.28f * Hash01(id + 1);
    Vector3 p = {x, G, z};
    for (int k = 0; k < 5; ++k)
    {
        const float t = (k + 1) / 5.0f;
        const Vector3 q = {x + lean * s * t * t * cosf(dir), G + 3.0f * s * t, z + lean * s * t * t * sinf(dir)};
        DrawCylinderEx(p, q, (0.16f - 0.015f * k) * s, (0.145f - 0.015f * k) * s, 7, {118, 98, 76, 255});
        p = q;
    }
    for (int k = 0; k < 13; ++k)
    {
        const float a = 2.399f * k, up = 0.55f - 0.085f * k, L = (1.15f + 0.3f * Hash01(id + 9u + k)) * s;
        Vector3 c0 = p;
        const float tone = 0.8f + 0.4f * Hash01(id + 30u + k);
        for (int j = 0; j < 4; ++j)
        {
            const float t = (j + 1) / 4.0f, w0 = 0.13f * s * (j == 0 ? 0.35f : 1.15f - 0.24f * j), w1 = 0.13f * s * (1.15f - 0.24f * (j + 1)) * (j == 3 ? 0.1f : 1.0f);
            const Vector3 c1 = {p.x + L * t * cosf(a), p.y + L * (up * t - 0.95f * t * t), p.z + L * t * sinf(a)};
            const Vector3 n = {-sinf(a), 0.0f, cosf(a)};
            const Vector3 q[4] = {{c0.x - n.x * w0, c0.y - 0.06f * s, c0.z - n.z * w0}, {c0.x + n.x * w0, c0.y - 0.06f * s, c0.z + n.z * w0}, {c1.x + n.x * w1, c1.y - 0.06f * s, c1.z + n.z * w1}, {c1.x - n.x * w1, c1.y - 0.06f * s, c1.z - n.z * w1}};
            const Color g = {(unsigned char)(64 * tone), (unsigned char)(92 * tone), (unsigned char)(42 * tone), 255}, C[3] = {g, g, g};
            const Vector3 N[3] = {{0, 1, 0}, {0, 1, 0}, {0, 1, 0}};
            for (int side = 0; side < 2; ++side)    // both halves of the frond, seen from above and below
            {
                const Vector3 e0 = side ? q[1] : q[0], e1 = side ? q[2] : q[3];
                const Vector3 A[4][3] = {{c0, c1, e0}, {c1, e1, e0}, {c0, e0, c1}, {c1, e0, e1}};
                for (const auto &tri : A) geo::Triangle(tri, N, C);
            }
            c0 = c1;
        }
    }
}

void SolarField()
{
    for (int row = 0; row < 9; ++row)
        for (int k = 0; k < 2; ++k)
        {
            At at(-104.5f + k * 9.6f, G + 0.85f, -60.0f + row * 4.7f);
            for (float x : {-3.6f, 0.0f, 3.6f}) Slab(x - 0.05f, x + 0.05f, -0.85f, 0.0f, -0.05f, 0.05f, GALV);
            rlRotatef(24.0f, 1, 0, 0);
            Slab(-4.4f, 4.4f, -0.05f, 0.0f, -1.05f, 1.05f, GALV);
            geo::Surface skin(geo::SOLAR);
            Slab(-4.4f, 4.4f, 0.0f, 0.04f, -1.05f, 1.05f, {30, 40, 80, 255});
        }
}

// ------------------------------------------------------------------ the yard and the roads
void Yard()
{
    struct Item { float x, z; int kind, n; };
    const Item items[] = {{-19.5f, -66.0f, 0, 4}, {-16.2f, -66.6f, 0, 3}, {-19.8f, -62.2f, 0, 5}, {-15.8f, -61.6f, 1, 1}, {-12.4f, -59.6f, 2, 0}, {-19.6f, -70.4f, 0, 2}, {19.6f, -60.4f, 1, 2}, {-15.6f, -71.0f, 2, 0}};
    for (const Item &i : items)
    {
        At at(i.x, G, i.z, 30.0f * i.n);
        if (i.kind == 0) RingStack(i.n);
        else if (i.kind == 1) NoseCone(i.n, i.n == 2);
        else Dome();
    }
    for (int k = 0; k < 7; ++k) { At at(8.0f + (k % 4) * 0.8f, G, -58.6f - (k / 4) * 0.9f); SpareEngine(); }
    for (int k = 0; k < 3; ++k)     // spare grid fins lying flat
    {
        At at(3.0f + k * 1.4f, G + 0.12f, -58.2f, 8.0f * k);
        for (int i = 0; i <= 6; ++i) { Slab(-0.5f, 0.5f, 0.0f, 0.15f, -0.5f + i / 6.0f - 0.012f, -0.5f + i / 6.0f + 0.012f, {112, 114, 118, 255}); Slab(-0.5f + i / 6.0f - 0.012f, -0.5f + i / 6.0f + 0.012f, 0.0f, 0.15f, -0.5f, 0.5f, {112, 114, 118, 255}); }
    }
    { At at(-4.6f, G, -70.0f, 90.0f); Transporter(3.6f, 1.9f); }
    { At at(-4.6f, G + 0.38f, -70.0f); RingStack(5); }
    { At at(-13.0f, G, -76.0f, 200.0f); BoomLift(2.2f, 3.6f); }
    // The rocket garden: stands, a kerb and a path (the rockets are drawn by main.cpp).
    for (const ParkedRocket &p : ParkedRockets(0.0f))
        if (p.moves) continue;
        else if (p.pos.z > -60.0f) { if (p.booster && p.pos.x > 0.0f) { At at(p.pos.x, G, p.pos.z); Stand(p.pos.y - G, YELLOW_P); geo::Surface skin(geo::CONCRETE_SKIN); DrawCylinder({0, 0, 0}, 1.9f, 1.95f, 0.10f, 32, CONCRETE); } }
        else if (p.pos.x > 20.0f) { At at(p.pos.x, G, p.pos.z); Stand(p.pos.y - G, {58, 63, 70, 255}); geo::Surface skin(geo::CONCRETE_SKIN); DrawCylinder({0, 0, 0}, 1.9f, 1.95f, 0.10f, 32, CONCRETE); }
        else if (p.pos.z < -80.0f) { At at(p.pos.x, G, p.pos.z); Stand(p.pos.y - G, YELLOW_P); }
}

const float PAD_CRANE = -52.0f;         // it helps out at the tank farm and keeps clear of the arms
bool Living(int planet) { return planet >= 2; }

void Grounds(int planet)
{
    // Fence round the pads, with gaps for the roads.
    Fence({-81.0f, 27.0f}, {-44.4f, 27.0f}); Fence({-41.2f, 27.0f}, {41.0f, 27.0f}); Fence({41.0f, 27.0f}, {41.0f, -41.0f});
    Fence({41.0f, -41.0f}, {39.4f, -41.0f}); Fence({35.4f, -41.0f}, {5.4f, -41.0f}); Fence({-5.4f, -41.0f}, {-59.4f, -41.0f}); Fence({-71.2f, -41.0f}, {-81.0f, -41.0f}); Fence({-81.0f, -41.0f}, {-81.0f, 27.0f});
    // Gatehouse and barriers on the way in.
    for (float x : {-46.4f, -57.0f})
    {
        const float z = x < -50.0f ? -47.5f : 24.6f;
        At at(x, G, z);
        DrawCube({0, 0.45f, 0}, 1.1f, 0.9f, 0.9f, WHITE_WALL);
        { geo::Surface skin(geo::GLASS); DrawCube({0, 0.52f, 0}, 1.13f, 0.34f, 0.93f, DARK_WALL); }
        DrawCube({0, 0.95f, 0}, 1.5f, 0.10f, 1.3f, DARK_WALL);
        DrawCube({1.0f, 0.18f, 0.2f}, 0.14f, 0.36f, 0.14f, YELLOW_P);
        if (x < -50.0f) for (int k = 0; k < 6; ++k) DrawCube({1.0f, 0.55f + k * 0.42f, 0.2f}, 0.05f, 0.42f, 0.06f, k & 1 ? Color{230, 230, 230, 255} : Color{200, 34, 28, 255});       // that one is always up
    }
    {
        geo::Surface skin(geo::CONCRETE_SKIN);      // lines of concrete barriers
        const Vector2 jersey[6] = {{-0.13f, 0.0f}, {0.13f, 0.0f}, {0.13f, 0.06f}, {0.045f, 0.16f}, {0.035f, 0.25f}, {-0.035f, 0.25f}};
        for (int i = 0; i < 26; ++i)
        {
            const bool south = i < 14;
            At at(south ? 14.0f + i * 1.0f : 6.0f + (i - 14) * 1.0f, G, south ? 24.2f : -47.2f, 90.0f);
            geo::Prism(jersey, 6, -0.44f, 0.44f, CONCRETE);
        }
    }
    // Car park.
    for (int row = 0; row < 3; ++row)
        for (int i = 0; i < 17; ++i)
        {
            const float x = -76.6f + i * 2.05f, z = -61.4f + row * 4.6f + (row == 2 ? 0.4f : 0.0f);
            Slab(x - 1.02f - 0.02f, x - 1.02f + 0.02f, G + 0.012f, G + 0.018f, z - 0.75f, z + 0.75f, {214, 214, 208, 255});
            const unsigned id = (unsigned)(row * 100 + i + 700);
            if (Hash01(id) < 0.26f) continue;
            At at(x, G, z + 0.12f * (Hash01(id + 1) - 0.5f), 90.0f + (Hash01(id + 2) < 0.5f ? 180.0f : 0.0f) + 3.0f * (Hash01(id + 3) - 0.5f));
            Car((int)(Hash01(id + 4) * 2.99f), CarPaint(id + 5));
        }
    // Machines on the pads and in the yard.
    struct Placed { float x, z, yaw; int kind; };
    const Placed cars[] = {{-9.6f, -17.6f, 20, 0}, {9.4f, -16.0f, 170, 2}, {24.0f, 3.4f, 182, 0}, {-50.4f, -12.0f, 95, 0}, {-54.0f, -34.8f, 10, 2}, {-74.6f, -34.0f, 60, 0},
                           {-11.0f, -60.0f, 40, 0}, {13.4f, -73.6f, 100, 0}, {21.6f, -80.2f, 90, 2}, {-26.6f, -79.0f, 4, 1}, {33.4f, -60.6f, 95, 0}, {-88.0f, -40.0f, 90, 0}, {40.0f, 12.0f, 90, 0}, {57.0f, 32.8f, 4, 1}, {53.6f, 35.4f, 183, 0}};
    for (const Placed &p : cars) { At at(p.x, G, p.z, p.yaw); Car(p.kind, CarPaint((unsigned)(p.x * 13 + p.z * 7 + 9000))); }
    const Placed trucks[] = {{32.6f, -12.0f, 90, 1}, {-34.0f, -80.6f, 0, 0}, {-60.6f, -80.8f, 90, 2}, {29.0f, 16.0f, 0, 1}};
    for (const Placed &p : trucks) { At at(p.x, G, p.z, p.yaw); Truck(p.kind == 1, p.kind == 2 ? Color{40, 70, 120, 255} : Color{216, 218, 220, 255}, (unsigned)(p.x * 3 + 400)); }
    const float boxes[][3] = {{30.4f, -36.0f, 90}, {31.4f, -36.0f, 90}, {32.4f, -36.0f, 90}, {30.4f, -32.6f, 90}, {-54.0f, 8.0f, 0}, {-54.0f, 9.2f, 0}, {-50.6f, 8.4f, 0}, {34.6f, -84.4f, 0}, {34.6f, -85.4f, 0}, {-75.0f, 12.6f, 90}, {-73.8f, 12.6f, 90}};
    for (int i = 0; i < 11; ++i)
    {
        Container(boxes[i][0], G, boxes[i][1], boxes[i][2], (unsigned)i * 7u + 1u);
        if (i % 3 != 2) Container(boxes[i][0] + 0.03f, G + 0.62f, boxes[i][1], boxes[i][2] + 1.0f, (unsigned)i * 5u + 3u);
    }
    if (!Built(UP_TOWER)) { At at(-50.5f, G, -17.5f, PAD_CRANE); Crane(33.0f, 1.24f, 5.0f, {206, 164, 30, 255}); }       // would stand in the way
    // Centre line dashes and the crossing.
    for (float x = -82.0f; x < 60.0f; x += 2.4f) Slab(x, x + 1.1f, G + 0.012f, G + 0.020f, site::BEACH_ROAD_Z - 0.045f, site::BEACH_ROAD_Z + 0.045f, {206, 166, 44, 255});
    for (float z = -148.0f; z < 32.0f; z += 2.4f) Slab(site::HIGHWAY_X - 0.045f, site::HIGHWAY_X + 0.045f, G + 0.012f, G + 0.020f, z, z + 1.1f, {206, 166, 44, 255});
    for (float x = -82.0f; x < 36.0f; x += 2.4f) if (fabsf(x + 0.5f) > 5.0f) Slab(x, x + 1.1f, G + 0.012f, G + 0.020f, site::CROSS_Z - 0.04f, site::CROSS_Z + 0.04f, {206, 166, 44, 255});
    for (int s = -1; s <= 1; s += 2) Slab(s * 3.7f - 0.06f, s * 3.7f + 0.06f, G + 0.012f, G + 0.020f, -57.5f, -14.5f, {214, 164, 34, 255});
    for (int s = -1; s <= 1; s += 2) for (int k = 0; k < 6; ++k) Slab(-2.4f + k * 0.9f, -1.9f + k * 0.9f, G + 0.012f, G + 0.020f, site::CROSS_Z + s * 2.6f - 0.35f, site::CROSS_Z + s * 2.6f + 0.35f, {222, 222, 216, 255});
    // Lamp posts; they match site::Lights().
    for (const site::Light &l : site::Lights())
    {
        if (l.pos.y > 13.0f && l.pos.z > -80.0f)
        {
            const bool test = l.pos.x < -88.0f;
            const float px = test ? ops::TEST_X : l.pos.x < -40.0f ? site::PAD1_X : 0.0f, pz = test ? ops::TEST_Z : l.pos.z < -39.0f ? (l.pos.z < -50.0f ? -75.0f : -25.0f) : (l.pos.x < -40.0f ? site::PAD1_Z : 0.0f);
            At at(l.pos.x, G, l.pos.z);
            FloodMast(atan2f(px - l.pos.x, pz - l.pos.z) * RAD2DEG);
        }
        else if (fabsf(l.pos.y - 5.2f) < 0.1f)
        {
            float dx = 0.0f, dz = 0.0f;
            if (fabsf(l.pos.x - (site::HIGHWAY_X + 2.3f)) < 0.1f) dx = -0.9f;
            else if (fabsf(l.pos.x) < 5.1f && l.pos.z > -52.0f && l.pos.z < -20.0f) dx = l.pos.x > 0 ? -0.9f : 0.9f;
            else dz = l.pos.z < -50.0f ? -0.9f : (l.pos.z < 0.0f ? 0.9f : -0.9f);
            LampPost(l.pos.x, l.pos.z, dx, dz);
        }
    }
    // The name of the place, in big letters by the road.
    {
        const char *name = "RUZBASE";
        const float h = 2.1f, w = TextWidth(name, h), x = -27.5f, z = -50.0f;
        { geo::Surface skin(geo::CONCRETE_SKIN); Slab(x - w * 0.5f - 0.6f, x + w * 0.5f + 0.6f, G, G + 0.34f, z - 0.5f, z + 0.5f, CONCRETE); }
        geo::Surface skin(geo::PAINT_SKIN);
        Text(name, {x - w * 0.5f, G + 0.50f, z}, h, 0.36f, 0.42f, {232, 234, 236, 255});
        geo::Surface plain(geo::PLAIN);
        geo::Glowing on(0.5f);
        Text(name, {x - w * 0.5f, G + 0.50f, z + 0.20f}, h, 0.20f, 0.06f, {246, 250, 255, 255});
    }
    if (Living(planet))
    {
        for (int i = 0; i < 12; ++i) Palm(-76.0f + i * 3.0f, -64.6f, 0.85f + 0.3f * Hash01(i * 3u + 50u), (unsigned)i * 41u + 5u);
        for (int i = 0; i < 9; ++i) Palm(-37.0f + i * 2.4f, -52.0f + 0.5f * (i & 1), 0.8f + 0.35f * Hash01(i * 3u + 90u), (unsigned)i * 37u + 805u);
        for (int i = 0; i < 9; ++i) Palm(site::HIGHWAY_X + 4.2f + 0.4f * Hash01(i * 5u), -58.0f + i * 5.4f, 0.8f + 0.4f * Hash01(i * 3u + 150u), (unsigned)i * 31u + 1805u);
        for (int i = 0; i < 6; ++i) Palm(30.0f + i * 4.6f, 38.4f + Hash01(i * 7u), 0.9f + 0.4f * Hash01(i * 3u + 250u), (unsigned)i * 29u + 2805u);
    }
}
} // namespace

// ------------------------------------------------------------------ what money has built
namespace
{
const Vector2 STANDS_AT[3] = {{-20.0f, 29.6f}, {-36.0f, 29.6f}, {13.0f, 29.6f}};
const float STAND_W = 13.0f;
const int STAND_ROWS = 5;

// Rows of seats that look at the pads, with people on them.
void Visitors(Vector2 at, unsigned id)
{
    At here(at.x, G, at.y);
    for (int r = 0; r < STAND_ROWS; ++r)
    {
        const float y = 0.18f + 0.26f * r, z = -1.05f + 0.52f * r;
        { geo::Surface skin(geo::CONCRETE_SKIN); Slab(-0.5f * STAND_W, 0.5f * STAND_W, 0.0f, y, z - 0.26f, z + 0.26f, CONCRETE); }
        Slab(-0.5f * STAND_W, 0.5f * STAND_W, y + 0.10f, y + 0.13f, z - 0.02f, z + 0.16f, r & 1 ? Color{58, 108, 168, 255} : Color{214, 218, 222, 255});
        for (int i = 0; i < 40; ++i)
        {
            const unsigned h = id * 977u + r * 131u + i * 7u;
            if (Hash01(h) < 0.16f) continue;
            const float x = -0.5f * STAND_W + 0.24f + i * (STAND_W - 0.48f) / 39.0f + 0.05f * (Hash01(h + 1) - 0.5f), up = Hash01(h + 2) < 0.25f ? 0.12f : 0.0f;
            const Color shirt[8] = {{214, 60, 50, 255}, {240, 240, 236, 255}, {52, 96, 170, 255}, {240, 180, 50, 255}, {50, 140, 92, 255}, {40, 44, 52, 255}, {240, 130, 160, 255}, {120, 170, 214, 255}};
            const Color skin[4] = {{236, 196, 164, 255}, {206, 158, 120, 255}, {150, 104, 74, 255}, {98, 66, 48, 255}};
            geo::Cube({x, y + 0.20f + up, z + 0.04f}, 0.13f, 0.18f + up, 0.09f, shirt[(int)(Hash01(h + 3) * 7.99f)]);
            geo::Cube({x, y + 0.34f + 1.5f * up, z + 0.03f}, 0.062f, 0.075f, 0.066f, skin[(int)(Hash01(h + 4) * 3.99f)]);
            geo::Cube({x, y + 0.382f + 1.5f * up, z + 0.04f}, 0.070f, 0.022f, 0.072f, Hash01(h + 5) < 0.4f ? shirt[(int)(Hash01(h + 6) * 7.99f)] : Color{52, 40, 32, 255});
        }
    }
    // A roof on posts, and flags.
    const float back = -1.05f + 0.52f * STAND_ROWS;
    for (int i = 0; i <= 4; ++i) { const float x = -0.5f * STAND_W + i * STAND_W / 4.0f; Bar({x, 0.0f, back}, {x, 2.75f, back}, 0.09f, GALV); Bar({x, 2.75f, back}, {x, 2.95f, -1.0f}, 0.06f, GALV); }
    { geo::Surface skin(geo::CLADDING); geo::Beam({0.0f, 2.80f, back + 0.1f}, {0.0f, 3.00f, -1.15f}, STAND_W + 0.3f, 0.05f, WHITE_WALL); }
}

void WorkTent(float x, float z, int n)
{
    Tent(x, z, 7.4f, 3.6f, 2.3f);
    { At at(x + 3.6f, G, z - 1.6f, 20.0f * n); BoomLift(2.0f + 0.5f * n, 3.2f + n); }
    { At at(x + 3.8f, G, z + 0.6f, 200.0f + 30.0f * n); Car(1, CarPaint(40u + n)); }
    for (int i = 0; i < 3; ++i) { At at(x + 3.0f + 0.9f * i, G, z + 2.6f, 14.0f * i); SpareEngine(); }
}

void Extras()
{
    static const Vector2 TENT[3] = {{-42.0f, 0.5f}, {-42.0f, 8.6f}, {-60.0f, 0.5f}};
    for (int i = 0; i < look.level[UP_CREW]; ++i) WorkTent(TENT[i].x, TENT[i].y, i);
    if (look.level[UP_CREW] >= 2) { At at(-33.0f, G, 13.4f, 180.0f); Truck(false, {216, 120, 40, 255}, 77u); }
    if (look.level[UP_CREW] >= 3) { At at(-52.0f, G, 13.4f, 0.0f); Transporter(4.4f, 2.2f); }
    for (int i = 0; i < look.level[UP_STANDS]; ++i) Visitors(STANDS_AT[i], (unsigned)i + 1u);
    if (Built(UP_TILES))            // a black-and-white hall with the name of what it makes
    {
        const float len = look.level[UP_TILES] > 1 ? 15.0f : 8.0f, x = 28.0f - 0.5f * len;
        { At along(x, 0.0f, -36.4f, 90.0f); Tent(0.0f, 0.0f, len, 4.4f, 2.6f); }
        geo::Surface skin(geo::PAINT_SKIN);
        for (int i = 0; i < (int)(len / 0.62f); ++i)          // rows of tiles laid out to dry
            for (int r = 0; r < 3; ++r) DrawCylinder({x - 0.5f * len + 0.5f + i * 0.60f + (r & 1) * 0.30f, G + 0.42f, -40.5f + r * 0.52f}, 0.29f, 0.29f, 0.06f, 6, {26, 28, 32, 255});
        for (int s = -1; s <= 1; s += 2) Slab(x - 0.5f * len, x + 0.5f * len, G + 0.34f, G + 0.40f, -40.0f + s * 0.62f - 0.05f, -40.0f + s * 0.62f + 0.05f, GALV);
        for (int i = 0; i <= (int)(len / 2.0f); ++i) for (int s = -1; s <= 1; s += 2) Bar({x - 0.5f * len + i * 2.0f, G, -40.0f + s * 0.62f}, {x - 0.5f * len + i * 2.0f, G + 0.36f, -40.0f + s * 0.62f}, 0.06f, GALV);
    }
}
} // namespace

int SiteLook::Key() const
{
    unsigned k = (unsigned)resting.size();
    for (int l : level) k = k * 4 + (unsigned)l;
    for (const FleetBooster &b : resting) k = k * 31 + (unsigned)b.serial;
    if (program) { k = k * 31 + 7u; for (int h : hall) k = k * 31 + (unsigned)h; }
    return (int)(k & 0xFFFFFFu);
}
void ShowSite(const SiteLook &now) { look = now; }

bool SiteCamera(Camera3D &c, int up, float t)
{
    struct View { Vector3 from, at; float fov; };
    static const View VIEWS[UPGRADES] = {
        {{-36.0f, 12.0f, 16.0f}, {-70.0f, 17.0f, -20.0f}, 58.0f}, {{4.0f, 7.0f, -10.0f}, {17.0f, 6.0f, -29.0f}, 52.0f}, {{-27.0f, 6.0f, 20.0f}, {-43.0f, 0.0f, 3.0f}, 46.0f},
        {{17.5f, 3.4f, -53.0f}, {14.5f, 1.4f, -36.0f}, 48.0f}, {{-34.0f, 2.2f, 20.5f}, {-18.0f, -0.8f, 29.8f}, 48.0f}};
    if (up < 0 || up >= UPGRADES) return false;
    const View &v = VIEWS[up];
    const float a = 0.10f * sinf(t * 0.22f);
    const Vector3 d = {v.from.x - v.at.x, v.from.y - v.at.y, v.from.z - v.at.z};
    c.position = {v.at.x + d.x * cosf(a) - d.z * sinf(a), v.from.y + 0.4f * sinf(t * 0.31f), v.at.z + d.x * sinf(a) + d.z * cosf(a)};
    c.target = v.at;
    c.up = {0, 1, 0};
    c.fovy = v.fov;
    return true;
}

const std::vector<ParkedRocket> &ParkedRockets(float time)
{
    static std::vector<ParkedRocket> all;
    all = {
        {true, {site::PAD1_X, site::PAD1_DECK, site::PAD1_Z}, 48.0f, 0.0f, false, 21, 0.35f},  // next in line, on pad 1; the side without a fin where the arm comes down
        {true, {-10.0f, G + 0.9f, -92.5f}, 20.0f, 0.0f, false, 23, 0.0f},                     // Mega Bay 1
        {false, {12.5f, G + 0.9f, -96.2f}, 62.0f, 0.0f, false, 45, 0.0f, 2},                 // Mega Bay 2: a tanker
        {false, {24.8f, G + 1.0f, -64.0f}, -70.0f, 0.0f, false, 24, 0.0f},                    // the garden
        {false, {31.6f, G + 1.0f, -70.0f}, -110.0f, 0.0f, false, 1, 0.0f, 1},                 // and the first lander for the Moon
        {true, {25.4f, G + 1.0f, -76.5f}, 30.0f, 3.0f, false, 7, 0.0f},
        {false, {ops::TEST_X, ops::TEST_DECK, ops::TEST_Z}, -30.0f, 0.0f, false, 44, 0.0f},   // on the test stand
        {false, {0.0f, G + 1.0f, 0.0f}, -90.0f, 0.0f, true, 43, 0.0f},                        // on its way to pad 1, or on top of the booster there
    };
    (void)time;
    const ops::Day &d = ops::Now();
    all.back().pos = d.ship.pos; all.back().yaw = d.ship.yaw; all.back().frost = 0.9f * d.fill;
    all[all.size() - 2].frost = 0.85f * d.frost; all[all.size() - 2].burn = d.burn;
    all[0].frost = 0.35f + 0.6f * d.fill;
    if (Built(UP_TOWER)) all.erase(all.begin());        // that pad has to be clear
    for (size_t i = 0; i < look.resting.size() && i < 4; ++i)
        all.push_back({true, {12.0f + 5.4f * i, G + 0.9f, -28.6f}, 35.0f * i, (float)look.resting[i].flights, false, look.resting[i].serial, 0.0f});
    return all;
}

void starbase::Sign(const char *text, Vector3 at, float h, float thick, float depth, Color c) { Text(text, at, h, thick, depth, c); }
void starbase::Vehicle(int kind, Color paint) { Car(kind, paint); }
void starbase::Lift(float reach, float lift) { BoomLift(reach, lift); }

void DrawStarbase(int planet, float time, const CrewScene &crew)
{
    if (geo::Collecting())      // what never moves
    {
        MegaBay(-10.0f, 1);
        MegaBay(10.0f, 2);
        Factory();
        Office();
        Tent(29.0f, -100.0f, 13.0f, 6.4f, 3.7f);
        TankFarm();
        SolarField();
        Yard();
        Extras();
        Grounds(planet);
        DrawSights();
        DrawDetails(planet);
        DrawCrewProps();
        DrawProgramSite(look);
    }
    { geo::Moving moving; DrawProgramDishes(look, time); }
    PadOne(time);
    DrawWork(planet, time, crew);
    DrawCrew(crew);
}

void DrawStarbaseLights(int planet, float night, float fade)
{
    (void)planet;
    const float k = night * fade, t = (float)SceneTime();
    // Red beacons on everything tall, day and night.
    const float blink = powf(0.5f + 0.5f * sinf(t * 2.6f), 3.0f) * fade * LerpF(0.35f, 1.0f, night);
    auto beacon = [&](Vector3 p) { render::Lamp(p, 0.45f, RED_LAMP, blink, 2.2f); if (night > 0.3f) render::Glow(p, 2.2f, RED_LAMP, 0.20f * blink * night); };
    for (int s = -1; s <= 1; s += 2)
    {
        for (int e = -1; e <= 1; e += 2) beacon({s * 10.0f + e * 7.4f, G + 26.5f, -83.0f});
        beacon({site::PAD1_X + s * tower::HALF, tower::TOP + 0.95f, site::PAD1_Z + tower::Z});
    }
    const Vector3 a = CraneTip(27.0f, 1.18f), b = CraneTip(33.0f, 1.24f);
    const float turn = ops::Now().craneYaw * DEG2RAD;
    beacon({ops::CRANE_AT.x + a.x * cosf(turn), G + a.y + 0.4f, ops::CRANE_AT.y - a.x * sinf(turn)});
    DrawWorkLights(night, fade);
    DrawProgramLights(look, k, blink);
    if (!Built(UP_TOWER)) beacon({-50.5f + b.x * cosf(PAD_CRANE * DEG2RAD), G + b.y + 0.4f, -17.5f - b.x * sinf(PAD_CRANE * DEG2RAD)});
    if (k < 0.04f) return;
    for (const site::Light &l : site::Lights())
    {
        const Vector3 p = {l.pos.x, G + l.pos.y + 0.05f, l.pos.z};
        const bool mast = l.pos.y > 13.0f && l.pos.z > -80.0f, bay = l.pos.y > 13.0f && !mast;
        if (bay) continue;
        render::Lamp(p, mast ? 1.15f : 0.42f, l.col, (mast ? 0.85f : 0.9f) * k, 1.7f);
        render::Glow(p, mast ? 5.0f : 2.4f, l.col, (mast ? 0.15f : 0.12f) * k * k);
    }
    for (int i = 1; i <= tower::SECTIONS; ++i) render::Lamp({site::PAD1_X, tower::Floor(i) - 0.30f, site::PAD1_Z + tower::Z + 0.9f}, 0.33f, {255, 218, 160, 255}, 0.8f * k, 1.6f);
    for (int s = -1; s <= 1; s += 2) render::Glow({s * 10.0f, G + 12.0f, -83.5f}, 14.0f, {255, 224, 176, 255}, 0.10f * k);
}

void DrawStarbaseVapour(int planet, float t, float wind)
{
    DrawWorkVapour(planet, t, wind);
    // Cold gas: from the booster on pad 1, the relief valves of the tanks and the pumps.
    struct Vent { Vector3 p; float size, amount; };
    const Vent vents[] = {{{site::PAD1_X + 1.1f, site::PAD1_DECK + 14.9f, site::PAD1_Z + 0.4f}, 1.5f, 0.42f}, {{site::PAD1_X - 1.1f, site::PAD1_DECK + 7.2f, site::PAD1_Z + 0.4f}, 1.1f, 0.30f}, {{site::PAD1_X + 2.6f, site::PAD1_DECK + 0.2f, site::PAD1_Z + 0.8f}, 1.6f, 0.36f},
                         {{-45.2f, G + 3.5f, -35.4f}, 0.9f, 0.34f}, {{-38.6f, G + 3.5f, -24.2f}, 0.9f, 0.34f}, {{-35.3f, G + 0.8f, -13.0f}, 1.1f, 0.30f}, {{19.0f, G + 8.2f, -17.0f}, 1.0f, 0.34f}};
    const float air = PLANETS[planet].air > 0.02f ? 1.0f : 0.35f;       // without air it is gone at once
    const int each = render::Quality() == 0 ? 5 : 10;
    for (int v = Built(UP_TOWER) ? 3 : 0; v < 7; ++v)
        for (int i = 0; i < each; ++i)
        {
            const float u = fmodf(Hash01(v * 37u + i * 5u) + t * 0.16f, 1.0f), a = 6.28f * Hash01(v * 11u + i);
            const float side = (0.25f + 0.9f * u) * vents[v].size;
            const Vector3 p = {vents[v].p.x + (wind * 3.6f + 0.4f * cosf(a)) * u * vents[v].size + 0.1f * side, vents[v].p.y + (0.9f - 1.3f * u) * u * vents[v].size, vents[v].p.z + (0.35f * sinf(a) + 0.5f) * u * vents[v].size};
            render::Smoke(p, side, {240, 244, 248, 255}, vents[v].amount * air * std::min(u * 6.0f, 1.0f) * (1.0f - u) * (1.0f - u), (unsigned)(v * 97 + i * 13));
        }
}