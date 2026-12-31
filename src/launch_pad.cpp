// Launch Pad 2: the mount on its flame trench, plus the plumbing around it.
//
// The mount, trench walls, twin exits, centre diverter and railings come from
// "Ship 42 / Pad 2 Reconstruction" by Jay1023CN, CC BY 4.0
// (https://github.com/Jay1023CN/ship42-pad2-reconstruction), cut out of the scene,
// rescaled and recoloured by tools/convert_pad2.py. Everything else is drawn here.

#include "config.h"
#include "util.h"
#include "environment.h"
#include "raymath.h"
#include <cstring>
#include "geo_draw.h"

namespace
{
struct PadTriangle { Vector3 p[3], n[3]; unsigned char c[4]; };

const Color CONCRETE = {150, 148, 141, 255};
const Color STEEL_DK = {52, 58, 65, 255};
const Color STEEL_MD = {96, 104, 112, 255};
const Color STEEL_LT = {150, 157, 163, 255};
const Color WATER = {74, 120, 152, 255};
const Color LOX_PIPE = {176, 200, 212, 255};
const Color CH4_PIPE = {182, 124, 72, 255};
const Color TANK_WHITE = {226, 229, 231, 255};
const Color HAZARD = {204, 160, 44, 255};

const std::vector<PadTriangle> &PadMesh()
{
    static std::vector<PadTriangle> tris;
    static bool tried = false;
    if (tried) return tris;
    tried = true;
    int size = 0;
    unsigned char *data = LoadFileData("assets/models/pad2.bin", &size);
    unsigned n = 0;
    if (data && size >= 8 && std::memcmp(data, "PAD2", 4) == 0) std::memcpy(&n, data + 4, 4);
    if (n > 0 && n < 100000 && (size_t)size == 8 + (size_t)n * sizeof(PadTriangle))
    {
        tris.resize(n);
        std::memcpy(tris.data(), data + 8, (size_t)n * sizeof(PadTriangle));
    }
    else TraceLog(LOG_WARNING, "PAD: assets/models/pad2.bin is missing or damaged, drawing a plain mount");
    if (data) UnloadFileData(data);
    return tris;
}

// Concrete, and what 33 engines have done to it: black in the throat and along
// the trench floor, fading towards the exits, streaks down the outer walls.
Color Weathered(Color c, Vector3 p)
{
    const bool concrete = c.r > 200;
    if (concrete) c = CONCRETE;
    float k = 1.0f;
    if (fabsf(p.z) < 2.0f && p.y < DECK_TOP - 0.05f)
        k *= LerpF(0.34f, 0.80f, Smooth01((fabsf(p.x) - 1.5f) / 6.5f));
    if (concrete)
    {
        const float streak = 0.5f + 0.5f * sinf(p.x * 5.1f + 1.7f * sinf(p.x * 2.3f + p.z));
        k *= 0.90f + 0.10f * streak - 0.10f * Smooth01((p.y - GROUND_Y) / 3.0f) * streak;
    }
    return {(unsigned char)(c.r * k), (unsigned char)(c.g * k), (unsigned char)(c.b * k), 255};
}

void Mount()
{
    const std::vector<PadTriangle> &mesh = PadMesh();
    for (const PadTriangle &t : mesh)
    {
        const Color base = {t.c[0], t.c[1], t.c[2], 255};
        const Color c[3] = {Weathered(base, t.p[0]), Weathered(base, t.p[1]), Weathered(base, t.p[2])};
        geo::Surface skin(base.r > 200 ? geo::CONCRETE_SKIN : geo::PLAIN);
        geo::Triangle(t.p, t.n, c);
    }
    if (mesh.empty())
        for (int s = -1; s <= 1; s += 2)      // plain stand-in: two walls and a deck
        {
            DrawCube({0, 0.5f * (GROUND_Y - 0.3f), s * 2.1f}, 9.0f, -GROUND_Y - 0.3f, 0.6f, CONCRETE);
            DrawCube({s * 1.95f, 0.0f, 0}, 0.86f, 0.6f, 4.76f, STEEL_DK);
            DrawCube({0, 0.0f, s * 1.95f}, 3.04f, 0.6f, 0.86f, STEEL_DK);
        }

    // Hold-down arms: twenty of them reach in under the booster's aft ring.
    for (int i = 0; i < 20; ++i)
    {
        const float a = 2.0f * MY_PI * (i + 0.5f) / 20.0f, ca = cosf(a), sa = sinf(a);
        auto P = [&](float r, float y) { return Vector3{r * ca, y, r * sa}; };
        geo::Beam(P(1.62f, 0.30f), P(1.13f, 0.30f), 0.15f, 0.12f, STEEL_MD);
        geo::Beam(P(1.17f, 0.35f), P(1.04f, 0.35f), 0.19f, 0.05f, STEEL_LT);
        DrawCylinderEx(P(1.55f, 0.24f), P(1.24f, 0.05f), 0.035f, 0.035f, 6, STEEL_LT);
    }
    // Water-cooled top plate: seams, and rows of outlets around the opening.
    for (int k = -3; k <= 3; ++k)
        for (int s = -1; s <= 1; s += 2)
        {
            DrawCube({k * 0.62f, DECK_TOP + 0.006f, s * 2.02f}, 0.012f, 0.012f, 0.62f, {36, 41, 47, 255});
            DrawCube({s * 2.02f, DECK_TOP + 0.006f, k * 0.62f}, 0.62f, 0.012f, 0.012f, {36, 41, 47, 255});
        }
    for (int ring = 0; ring < 2; ++ring)
        for (int i = 0; i < 40; ++i)
        {
            const float a = 2.0f * MY_PI * (i + 0.5f * ring) / 40.0f, r = 1.84f + 0.22f * ring;
            DrawCylinder({r * cosf(a), DECK_TOP, r * sinf(a)}, 0.022f, 0.030f, 0.035f, 6, STEEL_LT);
        }
    // Hazard line around the edge of the deck.
    for (int s = -1; s <= 1; s += 2)
    {
        DrawCube({0, DECK_TOP + 0.008f, s * 2.28f}, 3.8f, 0.010f, 0.035f, HAZARD);
        DrawCube({s * 2.28f, DECK_TOP + 0.008f, 0}, 0.035f, 0.010f, 3.8f, HAZARD);
    }
}

// Booster quick disconnects: one hood for methane, one for oxygen, on the side of
// the deck away from the tower. They pull back into their hoods before liftoff.
void BoosterQD(float connected)
{
    for (int i = 0; i < 2; ++i)
    {
        const float a = MY_PI * 0.5f + (i ? 0.62f : -0.62f), ca = cosf(a), sa = sinf(a);
        const Color pipe = i ? LOX_PIPE : CH4_PIPE;
        auto P = [&](float r, float y) { return Vector3{r * ca, y, r * sa}; };
        geo::Beam(P(2.02f, 0.66f), P(2.62f, 0.66f), 0.56f, 0.72f, STEEL_DK);
        geo::Beam(P(1.98f, 1.05f), P(2.68f, 1.00f), 0.64f, 0.07f, STEEL_MD);
        geo::Beam(P(2.00f, 0.66f), P(2.03f, 0.66f), 0.40f, 0.52f, {18, 20, 24, 255});
        DrawCylinderEx(P(2.60f, 0.52f), P(3.05f, 0.10f), 0.085f, 0.085f, 10, pipe);
        DrawCylinderEx(P(3.05f, 0.10f), P(4.35f, GROUND_Y + 0.25f), 0.085f, 0.085f, 10, pipe);
        DrawCylinderEx(P(4.35f, GROUND_Y + 0.25f), P(8.0f, GROUND_Y + 0.25f), 0.085f, 0.085f, 10, pipe);

        geo::Moving moving;
        const float tip = LerpF(1.72f, 1.10f, Smooth01(connected));
        for (int s = -1; s <= 1; s += 2)
            geo::Beam(P(2.05f, 0.66f + s * 0.13f), P(tip + 0.10f, 0.66f + s * 0.13f), 0.10f, 0.06f, STEEL_LT);
        geo::Beam(P(tip + 0.14f, 0.66f), P(tip, 0.66f), 0.34f, 0.42f, STEEL_MD);
        DrawCylinderEx(P(2.05f, 0.66f), P(tip + 0.10f, 0.66f), 0.07f, 0.07f, 10, pipe);
    }
}

void Pipe(std::initializer_list<Vector3> path, float r, Color c)
{
    const Vector3 *prev = nullptr;
    for (const Vector3 &p : path)
    {
        if (prev) DrawCylinderEx(*prev, p, r, r, 10, c);
        DrawSphere(p, r * 1.04f, c);
        prev = &p;
    }
}

// Upright tank with a domed top, wind girders, a caged ladder and a railing on the roof.
void StandingTank(float x, float z, float r, float h, Color band, bool stairs)
{
    const float y = GROUND_Y;
    {
        geo::Surface skin(geo::TANK);
        Vector2 rim[9] = {{r, 0.2f}, {r, h}};
        for (int i = 1; i < 8; ++i) { const float a = 1.5708f * i / 7.0f; rim[i + 1] = {std::max(r * cosf(a), 0.02f), h + 0.42f * r * sinf(a)}; }
        geo::Lathe({x, y, z}, rim, 9, 32, TANK_WHITE);
    }
    {
        geo::Surface skin(geo::CONCRETE_SKIN);
        DrawCylinder({x, y, z}, r + 0.14f, r + 0.18f, 0.30f, 32, CONCRETE);
    }
    DrawCylinder({x, y + h * 0.84f, z}, r + 0.012f, r + 0.012f, h * 0.05f, 32, band);
    for (int k = 1; k < 4; ++k) DrawCylinder({x, y + h * 0.235f * k, z}, r + 0.030f, r + 0.030f, 0.045f, 32, STEEL_LT);
    // Ladder on the side facing the pad.
    for (int s = -1; s <= 1; s += 2) DrawCube({x + s * 0.11f, y + h * 0.5f + 0.15f, z + r + 0.10f}, 0.025f, h + 0.3f, 0.025f, HAZARD);
    for (float ly = 0.2f; ly < h; ly += 0.17f) DrawCube({x, y + ly, z + r + 0.10f}, 0.22f, 0.02f, 0.02f, HAZARD);
    for (float ly = 1.1f; ly < h; ly += 0.55f)
        for (int k = 0; k < 6; ++k)
        {
            const float a = MY_PI * k / 6.0f, b = MY_PI * (k + 1) / 6.0f;
            geo::Beam({x + 0.17f * cosf(a), y + ly, z + r + 0.10f + 0.20f * sinf(a)}, {x + 0.17f * cosf(b), y + ly, z + r + 0.10f + 0.20f * sinf(b)}, 0.018f, 0.03f, HAZARD);
        }
    for (int k = 0; k < 16; ++k)
    {
        const float a = 2.0f * MY_PI * k / 16.0f, b = 2.0f * MY_PI * (k + 1) / 16.0f, q = r - 0.03f;
        for (float e : {0.18f, 0.34f}) geo::Beam({x + q * cosf(a), y + h + e, z + q * sinf(a)}, {x + q * cosf(b), y + h + e, z + q * sinf(b)}, 0.018f, 0.018f, HAZARD);
        DrawCube({x + q * cosf(a), y + h + 0.17f, z + q * sinf(a)}, 0.018f, 0.34f, 0.018f, HAZARD);
    }
    DrawCylinder({x, y + h + 0.40f * r, z}, 0.09f, 0.09f, 0.30f, 10, STEEL_LT);
    DrawCylinder({x + r * 0.45f, y + h + 0.30f * r, z}, 0.05f, 0.05f, 0.48f, 8, STEEL_LT);
    if (stairs)
        for (int k = 0; k < 34; ++k)        // spiral stairs on one of them
        {
            const float a = -0.5f + 0.105f * k, sy = y + 0.3f + (h - 0.3f) * k / 34.0f;
            geo::Beam({x + r * cosf(a), sy, z + r * sinf(a)}, {x + (r + 0.30f) * cosf(a), sy, z + (r + 0.30f) * sinf(a)}, 0.13f, 0.025f, STEEL_LT);
            const float b = a + 0.105f, e = r + 0.30f;
            geo::Beam({x + e * cosf(a), sy + 0.30f, z + e * sinf(a)}, {x + e * cosf(b), sy + 0.30f + (h - 0.3f) / 34.0f, z + e * sinf(b)}, 0.022f, 0.022f, HAZARD);
        }
}

// Water for the deck and the diverter: tanks, manifold and risers.
void WaterSystem()
{
    const float y = GROUND_Y + 0.32f;
    for (int i = 0; i < 5; ++i)
    {
        const float x = -24.5f + i * 2.5f, z = -17.0f;
        StandingTank(x, z, 1.02f, 6.4f, WATER, i == 2);
        Pipe({{x, y, z + 1.0f}, {x, y, z + 2.2f}}, 0.13f, WATER);
        DrawCube({x, y + 0.24f, z + 1.6f}, 0.26f, 0.24f, 0.26f, HAZARD);
    }
    Pipe({{-24.5f, y, -14.8f}, {-9.6f, y, -14.8f}, {-9.6f, y, -4.9f}, {-6.6f, y, -4.9f}}, 0.24f, WATER);
    Pipe({{-9.6f, y, -4.9f}, {-9.6f, y, 4.9f}, {6.0f, y, 4.9f}}, 0.24f, WATER);
    Pipe({{-9.6f, y, -4.9f}, {-3.6f, y, -4.6f}}, 0.20f, WATER);
    for (float z = -14.0f; z < 5.0f; z += 2.4f) DrawCube({-9.6f, GROUND_Y + 0.08f, z}, 0.7f, 0.16f, 0.22f, CONCRETE);
    // Risers up the sloping wall to the deck.
    for (int i = 0; i < 4; ++i)
    {
        const float x = -1.8f + i * 1.2f;
        Pipe({{x, y, 4.9f}, {x, GROUND_Y + 0.7f, 4.1f}, {x, 0.02f, 2.72f}, {x, 0.02f, 2.40f}}, 0.085f, WATER);
        DrawCube({x, y + 0.26f, 4.9f}, 0.24f, 0.22f, 0.24f, HAZARD);
    }
}

void Apron()
{
    const float y = GROUND_Y;
    // The slabs are painted by the terrain shader (site.cpp); here only the kerbs that lead
    // the exhaust away from the trench.
    geo::Surface skin(geo::CONCRETE_SKIN);
    for (int s = -1; s <= 1; s += 2)
    {
        for (int e = -1; e <= 1; e += 2)
            geo::Beam({s * 7.7f, y + 0.22f, e * 2.0f}, {s * 14.0f, y + 0.14f, e * 3.3f}, 0.24f, 0.36f, CONCRETE);
    }
}

void Surroundings()
{
    const float y = GROUND_Y;
    // Service bunker beside the mount, with its cable trench.
    { geo::Surface skin(geo::CONCRETE_SKIN); DrawCube({13.5f, y + 0.95f, -8.2f}, 4.2f, 1.9f, 3.6f, CONCRETE); }
    DrawCube({13.5f, y + 1.96f, -8.2f}, 4.5f, 0.14f, 3.9f, STEEL_MD);
    for (int i = 0; i < 3; ++i)
    {
        DrawCube({12.2f + i * 1.3f, y + 0.72f, -6.38f}, 0.62f, 1.24f, 0.06f, STEEL_DK);
        DrawCylinder({12.2f + i * 1.3f, y + 2.03f, -8.6f}, 0.28f, 0.28f, 0.32f, 12, STEEL_LT);
    }
    DrawCube({8.0f, y + 0.14f, -5.6f}, 8.0f, 0.18f, 0.5f, STEEL_MD);

    // Propellant farm: vertical oxygen and methane tanks behind a low wall.
    for (int i = 0; i < 6; ++i)
    {
        const float x = 19.0f + (i % 3) * 3.6f, z = -17.0f + (i / 3) * 3.8f;
        const Color band = (i / 3) ? CH4_PIPE : LOX_PIPE;
        StandingTank(x, z, 1.35f, 6.6f, band, i == 3);
    }
    for (int i = 0; i < 2; ++i)
    {
        const Color c = i ? CH4_PIPE : LOX_PIPE;
        const float z = -11.6f + i * 0.5f, h = y + 0.5f + i * 0.02f;
        Pipe({{26.0f, h, z}, {10.5f, h, z}, {10.5f, h, 6.2f + i * 0.5f}, {4.6f, h, 6.2f + i * 0.5f}}, 0.12f, c);
        for (float x = 11.5f; x < 26.0f; x += 2.8f) DrawCube({x, y + 0.2f, z}, 0.16f, 0.4f, 0.3f, STEEL_DK);
    }
    {
        geo::Surface skin(geo::CONCRETE_SKIN);
        DrawCube({22.6f, y + 0.45f, -19.4f}, 12.5f, 0.9f, 0.25f, CONCRETE);
        DrawCube({16.6f, y + 0.45f, -15.2f}, 0.25f, 0.9f, 8.6f, CONCRETE);
    }
    for (int i = 0; i < 2; ++i)      // horizontal gas bottles
    {
        {
            geo::Surface skin(geo::TANK);
            Vector2 rim[12];
            for (int k = 0; k < 6; ++k)
            {
                const float a = 1.5708f * k / 5.0f;
                rim[k] = {std::max(1.05f * sinf(a), 0.02f), -5.5f + 0.5f * (1.0f - cosf(a))};
                rim[11 - k] = {rim[k].x, -rim[k].y};
            }
            rlPushMatrix();
            rlTranslatef(27.5f, y + 1.35f, 8.0f + i * 2.8f);
            rlRotatef(-90.0f, 0, 0, 1);
            geo::Lathe({0, 0, 0}, rim, 12, 28, TANK_WHITE);
            rlPopMatrix();
        }
        for (float x : {23.6f, 31.4f}) DrawCylinderEx({x - 0.14f, y + 1.35f, 8.0f + i * 2.8f}, {x + 0.14f, y + 1.35f, 8.0f + i * 2.8f}, 1.062f, 1.062f, 28, i ? CH4_PIPE : LOX_PIPE);
        DrawCube({27.5f, y + 2.43f, 8.0f + i * 2.8f}, 8.6f, 0.04f, 0.42f, STEEL_MD);
        for (int s = -1; s <= 1; s += 2) DrawCube({27.5f, y + 2.70f, 8.0f + i * 2.8f + s * 0.21f}, 8.6f, 0.025f, 0.025f, HAZARD);
        for (float x : {24.0f, 31.0f}) DrawCube({x, y + 0.35f, 8.0f + i * 2.8f}, 0.5f, 0.8f, 1.8f, STEEL_DK);
    }

    // Floodlight poles.

    for (int sx = -1; sx <= 1; sx += 2)
    {
        const Vector3 p = {sx * 8.6f, y, -4.8f};
        DrawCylinder(p, 0.08f, 0.14f, 9.0f, 8, STEEL_DK);
        geo::Beam({p.x - 0.7f, y + 9.0f, p.z}, {p.x + 0.7f, y + 9.0f, p.z}, 0.10f, 0.10f, STEEL_DK);
        geo::Glowing on(0.9f);
        for (int k = -1; k <= 1; ++k) DrawCube({p.x + k * 0.5f, y + 9.12f, p.z + 0.10f}, 0.34f, 0.24f, 0.10f, {255, 244, 214, 255});
    }
}
} // namespace

void DrawLaunchPad(float boosterQDOut)
{
    if (geo::Collecting())      // the part that never moves
    {
        Apron();
        Mount();
        WaterSystem();
        Surroundings();
    }
    BoosterQD(ClampF(boosterQDOut, 0.0f, 1.0f));
}