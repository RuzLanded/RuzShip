#pragma once

// Building blocks of the launch site, shared by starbase.cpp (what stands), starbase_work.cpp (what works)
// and starbase_sights.cpp (what there is to see). Drawn with geo at the current matrix.

#include "config.h"
#include "util.h"
#include "raymath.h"
#include <cstring>
#include <initializer_list>
#include "geo_draw.h"

namespace parts
{
const float G = GROUND_Y;
const Color WHITE_WALL = {214, 217, 220, 255}, GREY_WALL = {150, 156, 163, 255}, DARK_WALL = {52, 57, 64, 255};
const Color STEEL_DK = {50, 56, 63, 255}, STEEL_MD = {98, 105, 113, 255}, GALV = {166, 172, 178, 255};
const Color CONCRETE = {158, 155, 147, 255}, YELLOW_P = {214, 164, 34, 255}, RUBBER = {24, 25, 27, 255};
const Color TANK_WHITE = {232, 234, 235, 255}, LOX_BLUE = {96, 150, 190, 255}, CH4_RED = {184, 92, 52, 255}, N2_GREEN = {92, 150, 104, 255};
const Color LAMP = {255, 242, 210, 255}, CRANE_RED = {188, 44, 34, 255}, RED_LAMP = {255, 50, 40, 255};

// A place to build at: y counts from the ground, yaw turns about the vertical.
struct At
{
    At(float x, float y, float z, float yaw = 0.0f) { rlPushMatrix(); rlTranslatef(x, y, z); rlRotatef(yaw, 0, 1, 0); }
    ~At() { rlPopMatrix(); }
};

inline void Bar(Vector3 a, Vector3 b, float w, Color c) { geo::Beam(a, b, w, w, c); }
inline void Pipe(std::initializer_list<Vector3> path, float r, Color c)
{
    const Vector3 *prev = nullptr;
    for (const Vector3 &p : path)
    {
        if (prev) DrawCylinderEx(*prev, p, r, r, 10, c);
        DrawSphereEx(p, r * 1.03f, 5, 10, c);
        prev = &p;
    }
}
inline void Slab(float x0, float x1, float y0, float y1, float z0, float z1, Color c)
{
    DrawCube({0.5f * (x0 + x1), 0.5f * (y0 + y1), 0.5f * (z0 + z1)}, x1 - x0, y1 - y0, z1 - z0, c);
}

// ------------------------------------------------------------------ lettering
inline const char *Strokes(char c)     // on a grid 4 wide and 6 high; '|' lifts the pen
{
    switch (c)
    {
        case 'A': return "00 04 26 44 40|02 42"; case 'B': return "00 06 36 45 44 33 03|33 42 41 30 00"; case 'C': return "46 06 00 40";
        case 'D': return "00 06 36 45 41 30 00"; case 'E': return "46 06 00 40|03 33"; case 'F': return "46 06 00|03 33";
        case 'G': return "46 06 00 40 43 23"; case 'I': return "20 26"; case 'L': return "06 00 40"; case 'M': return "00 06 23 46 40";
        case 'N': return "00 06 40 46"; case 'O': return "00 06 46 40 00"; case 'P': return "00 06 46 43 03"; case 'R': return "00 06 46 43 03|23 40";
        case 'S': return "46 06 03 43 40 00"; case 'T': return "06 46|26 20"; case 'Y': return "06 23 46|23 20"; case 'H': return "00 06|40 46|03 43";
        case 'U': return "06 00 40 46"; case 'K': return "00 06|46 03 40"; case 'V': return "06 20 46"; case 'W': return "06 10 23 30 46";
        case '1': return "15 26 20"; case '2': return "06 46 43 03 00 40"; case '3': return "06 46 40 00|13 43"; case '4': return "06 03 43|46 40"; case '9': return "40 46 06 03 43"; case '-': return "13 33";
        case 'Z': return "06 46 00 40"; case 'X': return "00 46|06 40"; case 'J': return "46 40 00 02"; case 'Q': return "00 06 46 40 00|22 40"; case '0': return "00 06 46 40 00";
        case '5': return "46 06 03 43 40 00"; case '6': return "46 06 00 40 43 03"; case '7': return "06 46 20"; case '8': return "00 06 46 40 00|03 43"; default: return "";
    }
}
// Reads from left to right for someone looking towards -z.
inline void Text(const char *s, Vector3 at, float h, float thick, float depth, Color c)
{
    const float u = h / 6.0f;
    for (; *s; ++s, at.x += 6.0f * u)
    {
        const char *p = Strokes(*s);
        bool down = false;
        Vector2 from = {0, 0};
        while (*p)
        {
            if (*p == '|') { down = false; ++p; continue; }
            if (*p == ' ') { ++p; continue; }
            const Vector2 to = {at.x + (p[0] - '0') * u, at.y + (p[1] - '0') * u};
            p += 2;
            if (down)
            {
                const float dx = to.x - from.x, dy = to.y - from.y, l = sqrtf(dx * dx + dy * dy), e = 0.5f * thick / l;
                geo::Beam({from.x - dx * e, from.y - dy * e, at.z}, {to.x + dx * e, to.y + dy * e, at.z}, fabsf(dy) > 0.95f * l ? thick : depth, fabsf(dy) > 0.95f * l ? depth : thick, c);
            }
            from = to; down = true;
        }
    }
}
inline float TextWidth(const char *s, float h) { return ((float)std::strlen(s) * 6.0f - 2.0f) * h / 6.0f; }

// ------------------------------------------------------------------ vehicles
inline void Wheel(float x, float y, float z, float r, float w)
{
    DrawCylinderEx({x, y, z - w * 0.5f}, {x, y, z + w * 0.5f}, r, r, 10, RUBBER);
    DrawCylinderEx({x, y, z - w * 0.52f}, {x, y, z + w * 0.52f}, r * 0.55f, r * 0.55f, 8, GALV);
}

inline void Car(int kind, Color paint)     // front towards +x, 1.35 long
{
    geo::Surface skin(geo::PAINT_SKIN);
    const Color glass = {16, 20, 24, 255};
    if (kind == 2)                  // the angular one
    {
        const Vector2 body[6] = {{-0.68f, 0.11f}, {0.66f, 0.11f}, {0.70f, 0.24f}, {0.62f, 0.27f}, {-0.02f, 0.30f}, {-0.70f, 0.31f}};
        const Vector2 roof[4] = {{-0.70f, 0.305f}, {0.62f, 0.262f}, {0.08f, 0.47f}, {-0.02f, 0.47f}};
        const Vector2 pane[4] = {{-0.26f, 0.32f}, {0.42f, 0.30f}, {0.09f, 0.435f}, {-0.02f, 0.435f}};
        geo::Prism(body, 6, -0.25f, 0.25f, {168, 172, 176, 255});
        geo::Prism(roof, 4, -0.21f, 0.21f, {158, 162, 166, 255});
        geo::Prism(pane, 4, -0.216f, 0.216f, glass);
    }
    else
    {
        const bool pickup = kind == 0;
        const Vector2 body[6] = {{-0.66f, 0.10f}, {0.64f, 0.10f}, {0.67f, 0.16f}, {0.66f, 0.26f}, {0.28f, 0.30f}, {-0.67f, 0.30f}};
        const Vector2 cab[4] = {{pickup ? -0.20f : -0.62f, 0.295f}, {0.32f, 0.295f}, {0.13f, 0.445f}, {pickup ? -0.16f : -0.54f, 0.445f}};
        geo::Prism(body, 6, -0.235f, 0.235f, paint);
        geo::Prism(cab, 4, -0.205f, 0.205f, glass);
        const float back = pickup ? -0.17f : -0.55f;
        Slab(back, 0.14f, 0.44f, 0.462f, -0.20f, 0.20f, paint);
        for (int s = -1; s <= 1; s += 2)      // roof pillars
            for (float x : {back + 0.01f, pickup ? 0.0f : -0.20f}) Slab(x - 0.012f, x + 0.012f, 0.29f, 0.45f, s * 0.209f - 0.004f, s * 0.209f + 0.004f, paint);
        if (pickup) Slab(-0.64f, -0.22f, 0.301f, 0.306f, -0.20f, 0.20f, {30, 32, 35, 255});
    }
    for (int s = -1; s <= 1; s += 2)
    {
        Wheel(0.42f, 0.095f, s * 0.215f, 0.095f, 0.07f);
        Wheel(-0.43f, 0.095f, s * 0.215f, 0.095f, 0.07f);
    }
    geo::Surface plain(geo::PLAIN);
    for (int s = -1; s <= 1; s += 2)
    {
        geo::Glowing on(0.55f);
        DrawCube({0.665f, 0.225f, s * 0.17f}, 0.02f, 0.035f, 0.09f, {255, 250, 235, 255});
        DrawCube({-0.672f, 0.245f, s * 0.18f}, 0.012f, 0.05f, 0.05f, {200, 20, 16, 255});
    }
}
inline Color CarPaint(unsigned id)
{
    const Color c[] = {{232, 233, 234, 255}, {232, 233, 234, 255}, {34, 36, 40, 255}, {128, 134, 140, 255}, {140, 26, 24, 255}, {38, 62, 104, 255}, {190, 192, 194, 255}};
    return c[(unsigned)(Hash01(id) * 6.99f)];
}

inline void Truck(bool tanker, Color cab, unsigned id)     // tractor and trailer, 4.2 long
{
    {
        geo::Surface skin(geo::PAINT_SKIN);
        const Vector2 hood[6] = {{1.05f, 0.16f}, {2.10f, 0.16f}, {2.12f, 0.42f}, {1.72f, 0.48f}, {1.60f, 0.78f}, {1.05f, 0.80f}};
        geo::Prism(hood, 6, -0.28f, 0.28f, cab);
        const Vector2 pane[4] = {{1.40f, 0.52f}, {1.70f, 0.52f}, {1.61f, 0.74f}, {1.40f, 0.74f}};
        geo::Prism(pane, 4, -0.285f, 0.285f, {16, 20, 24, 255});
    }
    Slab(-2.0f, 1.9f, 0.18f, 0.27f, -0.16f, 0.16f, STEEL_DK);
    for (float x : {1.80f, 0.85f, 0.60f, -1.45f, -1.72f}) for (int s = -1; s <= 1; s += 2) Wheel(x, 0.12f, s * 0.24f, 0.12f, 0.10f);
    if (tanker)
    {
        geo::Surface skin(geo::TANK);
        const Vector2 rim[8] = {{0.02f, 0.0f}, {0.18f, 0.03f}, {0.28f, 0.12f}, {0.30f, 0.24f}, {0.30f, 2.56f}, {0.28f, 2.68f}, {0.18f, 2.77f}, {0.02f, 2.80f}};
        rlPushMatrix();
        rlTranslatef(0.92f, 0.60f, 0.0f);
        rlRotatef(90.0f, 0, 0, 1);
        geo::Lathe({0, 0, 0}, rim, 8, 18, TANK_WHITE);
        rlPopMatrix();
        Slab(-1.2f, 0.4f, 0.885f, 0.91f, -0.09f, 0.09f, STEEL_MD);
    }
    else
    {
        geo::Surface skin(geo::CLADDING);
        const Color box[] = {{52, 92, 140, 255}, {168, 74, 40, 255}, {206, 208, 210, 255}, {66, 104, 78, 255}};
        Slab(-1.98f, 0.92f, 0.28f, 0.92f, -0.29f, 0.29f, box[id % 4]);
    }
}

inline void Container(float x, float y, float z, float yaw, unsigned id)
{
    const Color c[] = {{44, 84, 132, 255}, {164, 70, 38, 255}, {196, 198, 200, 255}, {62, 100, 74, 255}, {180, 140, 40, 255}};
    At at(x, y, z, yaw);
    geo::Surface skin(geo::CLADDING);
    DrawCube({0, 0.31f, 0}, 2.9f, 0.62f, 0.58f, c[id % 5]);
}

// Flat self-propelled transporter: rows of wheels under a deck. Origin at its centre.
inline void Transporter(float len, float wide)
{
    Slab(-len * 0.5f, len * 0.5f, 0.24f, 0.38f, -wide * 0.5f, wide * 0.5f, {176, 44, 30, 255});
    Slab(-len * 0.5f - 0.7f, -len * 0.5f, 0.20f, 0.52f, -wide * 0.36f, wide * 0.36f, {176, 44, 30, 255});
    const int n = std::max(2, (int)(len / 0.34f));
    for (int i = 0; i < n; ++i)
        for (float k : {-0.42f, -0.24f, 0.24f, 0.42f})
            DrawCylinderEx({(i + 0.5f) / n * len - len * 0.5f, 0.10f, k * wide - 0.04f}, {(i + 0.5f) / n * len - len * 0.5f, 0.10f, k * wide + 0.04f}, 0.10f, 0.10f, 8, RUBBER);
}
// Ring a ship or booster stands on.
inline void Stand(float h, Color c)
{
    for (int i = 0; i < 10; ++i)
    {
        const float a = 2.0f * MY_PI * i / 10, b = 2.0f * MY_PI * (i + 1) / 10, m = 0.5f * (a + b);
        geo::Beam({1.06f * cosf(a), h - 0.10f, 1.06f * sinf(a)}, {1.06f * cosf(b), h - 0.10f, 1.06f * sinf(b)}, 0.24f, 0.20f, c);
        geo::Beam({1.34f * cosf(a), 0.06f, 1.34f * sinf(a)}, {1.34f * cosf(b), 0.06f, 1.34f * sinf(b)}, 0.20f, 0.12f, c);
        Bar({1.34f * cosf(a), 0.06f, 1.34f * sinf(a)}, {1.06f * cosf(m), h - 0.12f, 1.06f * sinf(m)}, 0.10f, c);
        Bar({1.06f * cosf(m), h - 0.12f, 1.06f * sinf(m)}, {1.34f * cosf(b), 0.06f, 1.34f * sinf(b)}, 0.10f, c);
    }
}

// Lattice between two points, square, tapering at both ends: crane booms and masts.
inline void Lattice(Vector3 a, Vector3 b, float wide, int bays, float bar, Color c, float taper = 0.25f)
{
    const Vector3 A = Vector3Normalize(Vector3Subtract(b, a));
    const Vector3 ref = fabsf(A.y) < 0.95f ? Vector3{0, 1, 0} : Vector3{0, 0, 1};
    const Vector3 S = Vector3Normalize(Vector3CrossProduct(ref, A)), U = Vector3CrossProduct(A, S);
    auto P = [&](int i, int k)
    {
        const float t = (float)i / bays, w = 0.5f * wide * (taper > 0.0f ? std::max(0.12f, Smooth01(std::min(t, 1.0f - t) / taper)) : 1.0f);
        const float s = (k == 0 || k == 3) ? -w : w, u = k < 2 ? -w : w;
        return Vector3{LerpF(a.x, b.x, t) + S.x * s + U.x * u, LerpF(a.y, b.y, t) + S.y * s + U.y * u, LerpF(a.z, b.z, t) + S.z * s + U.z * u};
    };
    for (int i = 0; i < bays; ++i)
        for (int k = 0; k < 4; ++k)
        {
            Bar(P(i, k), P(i + 1, k), bar, c);
            if ((i + k) & 1) Bar(P(i, k), P(i + 1, (k + 1) & 3), bar * 0.6f, c);
            else Bar(P(i + 1, k), P(i, (k + 1) & 3), bar * 0.6f, c);
            Bar(P(i + 1, k), P(i + 1, (k + 1) & 3), bar * 0.6f, c);
        }
}

// Crawler crane looking along +x; the hook hangs 'drop' below the tip.
inline Vector3 CraneTip(float boom, float angle) { return {0.9f + boom * cosf(angle), 1.0f + boom * sinf(angle), 0.0f}; }
inline void CraneTracks()
{
    for (int s = -1; s <= 1; s += 2)
    {
        const Vector2 track[6] = {{-1.35f, 0.14f}, {-1.15f, 0.0f}, {1.15f, 0.0f}, {1.35f, 0.14f}, {1.2f, 0.42f}, {-1.2f, 0.42f}};
        geo::Prism(track, 6, s * 0.95f - 0.24f, s * 0.95f + 0.24f, RUBBER);
        for (int k = -3; k <= 3; ++k) DrawCylinderEx({k * 0.34f, 0.17f, s * 0.95f - 0.26f}, {k * 0.34f, 0.17f, s * 0.95f + 0.26f}, 0.12f, 0.12f, 8, STEEL_MD);
    }
    DrawCube({0, 0.40f, 0}, 1.1f, 0.24f, 1.7f, STEEL_DK);
    DrawCylinder({0, 0.5f, 0}, 0.62f, 0.62f, 0.16f, 20, STEEL_DK);
}
inline void CraneBody(float boom, float angle, Color c)        // what turns
{
    {
        geo::Surface skin(geo::PAINT_SKIN);
        DrawCube({-0.35f, 0.98f, 0}, 2.3f, 0.64f, 1.05f, c);
        DrawCube({0.75f, 1.02f, 0.62f}, 0.62f, 0.66f, 0.40f, WHITE_WALL);
        DrawCube({0.84f, 1.10f, 0.625f}, 0.46f, 0.40f, 0.41f, {16, 20, 24, 255});
    }
    for (int k = 0; k < 4; ++k) for (int s = -1; s <= 1; s += 2) DrawCube({-1.70f, 0.80f + k * 0.21f, s * 0.42f}, 0.5f, 0.19f, 0.74f, k & 1 ? STEEL_MD : STEEL_DK);
    const Vector3 foot = {0.9f, 1.0f, 0.0f}, tip = CraneTip(boom, angle), mast = {-2.6f, 5.6f, 0.0f};
    Lattice(foot, tip, 0.62f, (int)(boom / 1.05f), 0.055f, c, 0.07f);
    Lattice({0.2f, 1.2f, 0}, mast, 0.42f, 6, 0.045f, c, 0.12f);
    for (int s = -1; s <= 1; s += 2)
    {
        Bar({mast.x, mast.y, s * 0.12f}, {tip.x, tip.y, s * 0.12f}, 0.022f, RUBBER);
        Bar({mast.x, mast.y, s * 0.12f}, {-1.75f, 1.5f, s * 0.3f}, 0.030f, RUBBER);
    }
    DrawCube({tip.x + 0.1f, tip.y, 0}, 0.5f, 0.3f, 0.4f, c);
}
// The hook hangs from top down to low; the lines run along the rope axis at x = z = 0.
inline void CraneHook(float top, float low)
{
    for (int s = -1; s <= 1; s += 2) Bar({0, top, s * 0.08f}, {0, low + 0.70f, s * 0.08f}, 0.020f, RUBBER);
    DrawCube({0, low + 0.55f, 0}, 0.30f, 0.42f, 0.26f, YELLOW_P);
    DrawCylinderEx({0, low + 0.15f, -0.05f}, {0, low + 0.15f, 0.05f}, 0.13f, 0.13f, 10, STEEL_DK);
}
inline void Crane(float boom, float angle, float drop, Color c)
{
    CraneTracks();
    CraneBody(boom, angle, c);
    const Vector3 tip = CraneTip(boom, angle);
    rlPushMatrix(); rlTranslatef(tip.x + 0.2f, 0, 0);
    CraneHook(tip.y, tip.y - drop - 0.70f);
    rlPopMatrix();
}

inline void BoomLift(float reach, float lift)      // yellow-and-white work platform
{
    DrawCube({0, 0.26f, 0}, 0.85f, 0.18f, 0.50f, {60, 64, 70, 255});
    for (float x : {-0.30f, 0.30f}) for (int s = -1; s <= 1; s += 2) Wheel(x, 0.12f, s * 0.26f, 0.12f, 0.09f);
    DrawCube({-0.15f, 0.46f, 0}, 0.62f, 0.24f, 0.42f, {232, 128, 30, 255});
    const Vector3 a = {-0.30f, 0.60f, 0}, b = {0.40f * reach, 0.55f * lift, 0}, c = {reach, lift, 0};
    Bar(a, b, 0.11f, {232, 230, 222, 255});
    Bar(b, c, 0.08f, {232, 230, 222, 255});
    DrawCube({c.x + 0.16f, c.y - 0.05f, 0}, 0.34f, 0.04f, 0.46f, STEEL_DK);
    for (int s = -1; s <= 1; s += 2)
        for (float h : {0.10f, 0.22f}) { Bar({c.x, c.y + h, s * 0.22f}, {c.x + 0.32f, c.y + h, s * 0.22f}, 0.02f, {232, 128, 30, 255}); Bar({c.x + (s > 0 ? 0.32f : 0.0f), c.y + h, -0.22f}, {c.x + (s > 0 ? 0.32f : 0.0f), c.y + h, 0.22f}, 0.02f, {232, 128, 30, 255}); }
}

// ------------------------------------------------------------------ steelwork on the ground
const float HULL = 1.07f;
inline float NoseRadius(float t) { return std::max(HULL * powf(1.0f - powf(t, 1.9f), 0.72f), 0.02f); }     // like the ship

inline void RingStack(int rings)       // open at the top, standing on blocks
{
    const float h = 0.43f * rings;
    for (int i = 0; i < 8; ++i) { const float a = 0.785f * i; DrawCube({HULL * cosf(a), 0.09f, HULL * sinf(a)}, 0.20f, 0.18f, 0.20f, YELLOW_P); }
    geo::Surface skin(geo::STEEL_SKIN);
    const Vector2 out[2] = {{HULL, 0.18f}, {HULL, 0.18f + h}}, in[2] = {{HULL - 0.03f, 0.18f}, {HULL - 0.03f, 0.18f + h}}, lip[2] = {{HULL, 0.18f + h}, {HULL - 0.03f, 0.18f + h}};
    geo::Lathe({0, 0, 0}, out, 2, 40, {198, 203, 208, 255});
    geo::Lathe({0, 0, 0}, in, 2, 40, {120, 124, 130, 255}, true);
    geo::Lathe({0, 0, 0}, lip, 2, 40, {198, 203, 208, 255});
}
// Three rings welded together, 1.29 high, with the lugs they are lifted by.
inline void RingPiece()
{
    {
        geo::Surface skin(geo::STEEL_SKIN);
        const Vector2 out[6] = {{HULL, 0.0f}, {HULL, 0.42f}, {HULL + 0.004f, 0.43f}, {HULL, 0.44f}, {HULL, 0.86f}, {HULL, 1.29f}}, in[2] = {{HULL - 0.03f, 0.0f}, {HULL - 0.03f, 1.29f}}, lip[2] = {{HULL, 1.29f}, {HULL - 0.03f, 1.29f}};
        geo::Lathe({0, 0, 0}, out, 6, 40, {198, 203, 208, 255});
        geo::Lathe({0, 0, 0}, in, 2, 40, {120, 124, 130, 255}, true);
        geo::Lathe({0, 0, 0}, lip, 2, 40, {198, 203, 208, 255});
    }
    for (int i = 0; i < 24; ++i) { const float a = 0.2618f * i; Bar({(HULL - 0.05f) * cosf(a), 0.02f, (HULL - 0.05f) * sinf(a)}, {(HULL - 0.05f) * cosf(a), 1.27f, (HULL - 0.05f) * sinf(a)}, 0.035f, {150, 154, 160, 255}); }      // stringers inside
    for (int i = 0; i < 4; ++i) { const float a = 1.5708f * i + 0.785f; DrawCube({1.02f * cosf(a), 1.33f, 1.02f * sinf(a)}, 0.10f, 0.12f, 0.10f, YELLOW_P); }
}
inline void Slings(float low, float high)      // four of them, from the lugs to the hook
{
    for (int i = 0; i < 4; ++i) { const float a = 1.5708f * i + 0.785f; Bar({1.02f * cosf(a), low, 1.02f * sinf(a)}, {0, high, 0}, 0.022f, RUBBER); }
}
inline void NoseCone(int rings, bool tiled)
{
    RingStack(rings);
    Vector2 rim[15];
    for (int i = 0; i < 15; ++i) rim[i] = {NoseRadius(i / 14.0f), 0.18f + 0.43f * rings + 4.05f * i / 14.0f};
    geo::Surface skin(tiled ? geo::PLAIN : geo::STEEL_SKIN);
    geo::Lathe({0, 0, 0}, rim, 15, 40, tiled ? Color{36, 37, 40, 255} : Color{198, 203, 208, 255});
}
inline void Dome()
{
    Vector2 rim[9];
    for (int i = 0; i < 9; ++i) { const float a = 1.5708f * i / 8.0f; rim[i] = {std::max(HULL * cosf(a), 0.02f), 0.2f + 0.66f * sinf(a)}; }
    geo::Surface skin(geo::STEEL_SKIN);
    geo::Lathe({0, 0, 0}, rim, 9, 36, {190, 196, 202, 255});
}
inline void SpareEngine()      // on its trolley
{
    DrawCube({0, 0.10f, 0}, 0.42f, 0.06f, 0.42f, YELLOW_P);
    for (int k = 0; k < 4; ++k) DrawSphereEx({(k & 1 ? 0.17f : -0.17f), 0.04f, (k & 2 ? 0.17f : -0.17f)}, 0.04f, 4, 6, RUBBER);
    const Vector2 bell[6] = {{0.155f, 0.16f}, {0.145f, 0.24f}, {0.120f, 0.33f}, {0.085f, 0.41f}, {0.055f, 0.47f}, {0.06f, 0.50f}};
    geo::Surface skin(geo::PAINT_SKIN);
    geo::Lathe({0, 0, 0}, bell, 6, 16, {150, 142, 134, 255});
    DrawCylinder({0, 0.50f, 0}, 0.09f, 0.075f, 0.20f, 10, {120, 124, 130, 255});
    DrawCylinder({0.10f, 0.42f, 0}, 0.04f, 0.04f, 0.26f, 8, {150, 156, 162, 255});
    DrawCylinder({-0.10f, 0.44f, 0.03f}, 0.035f, 0.035f, 0.22f, 8, {128, 96, 70, 255});
}
} // namespace parts
