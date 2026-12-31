// Mechazilla, modelled on the Starbase launch tower: nine stacked truss sections,
// one carriage that rides the front columns, one pair of catch arms, hoist cables
// with their winch at the base, and the ship quick-disconnect arm.
#include "config.h"
#include "util.h"
#include "mechazilla.h"
#include "model_file.h"
#include "renderer.h"
#include "raymath.h"
#include "geo_draw.h"

namespace
{
using namespace tower;

const Color STEEL_MID = {86, 92, 99, 255};
const Color STEEL_LIGHT = {122, 129, 137, 255};
const Color STEEL_DARK = {52, 57, 63, 255};
const Color ARM = {60, 64, 70, 255};
const Color ARM_LIGHT = {84, 89, 96, 255};
const Color GRATING = {70, 75, 81, 255};
const Color CONCRETE = {146, 146, 142, 255};
const Color CABLE = {34, 36, 40, 255};
const Color GALV = {164, 171, 178, 255};
const Color YELLOW_PAINT = {196, 152, 40, 255};
const Color RAIL_STEEL = {176, 181, 186, 255};
const Color BUMPER = {206, 206, 200, 255};
const Color LOX = {120, 165, 190, 255};
const Color CH4 = {172, 118, 72, 255};

void Bar(Vector3 a, Vector3 b, float w, Color c) { geo::Beam(a, b, w, w, c); }
void Pipe(Vector3 a, Vector3 b, float r, Color c) { DrawCylinderEx(a, b, r, r, 8, c); }

// ---------- the fixed tower ----------

void Foundation()
{
    {
        geo::Surface skin(geo::CONCRETE_SKIN);
        DrawCube({0, LOW, Z}, 6.4f, 1.0f, 5.7f, CONCRETE);
        DrawCube({0, LOW + 0.62f, Z}, 4.7f, 0.5f, 4.7f, CONCRETE);
    }
    for (int sx = -1; sx <= 1; sx += 2)
        for (int sz = -1; sz <= 1; sz += 2)
        {
            DrawCube({sx * HALF, BASE, Z + sz * HALF}, 0.80f, 0.14f, 0.80f, STEEL_DARK);
            for (int bx = -1; bx <= 1; bx += 2)
                for (int bz = -1; bz <= 1; bz += 2)
                    DrawCylinder({sx * HALF + bx * 0.31f, BASE + 0.05f, Z + sz * HALF + bz * 0.31f}, 0.045f, 0.045f, 0.14f, 6, GALV);
        }
    // Ground-level equipment room between the legs.
    DrawCube({0, BASE + 0.75f, Z - 0.35f}, 2.3f, 1.4f, 1.9f, {112, 118, 124, 255});
    DrawCube({0.4f, BASE + 0.62f, Z + 0.62f}, 0.55f, 1.1f, 0.06f, STEEL_DARK);
}

void Frame()
{
    for (int sx = -1; sx <= 1; sx += 2)
        for (int sz = -1; sz <= 1; sz += 2)
        {
            const float x = sx * HALF, z = Z + sz * HALF;
            DrawCube({x, 0.5f * (BASE + TOP), z}, 0.42f, TOP - BASE, 0.42f, STEEL_MID);
            for (int i = 0; i <= SECTIONS; ++i)      // bolted joints between the sections
            {
                DrawCube({x, Floor(i), z}, 0.54f, 0.16f, 0.54f, STEEL_DARK);
                DrawCube({x, Floor(i) + 0.10f, z}, 0.50f, 0.03f, 0.50f, STEEL_LIGHT);
            }
        }

    // One face at a time: u runs along the face, k = 0 front, 1 right, 2 back, 3 left.
    auto at = [](int k, float u, float y)
    {
        switch (k)
        {
            case 0: return Vector3{u, y, Z + HALF};
            case 1: return Vector3{HALF, y, Z - u};
            case 2: return Vector3{-u, y, Z - HALF};
            default: return Vector3{-HALF, y, Z + u};
        }
    };
    for (int i = 0; i < SECTIONS; ++i)
    {
        const float y0 = Floor(i), ym = y0 + SECTION * 0.5f, y1 = y0 + SECTION;
        for (int k = 0; k < 4; ++k)
        {
            geo::Beam(at(k, -HALF, y1), at(k, HALF, y1), 0.20f, 0.30f, STEEL_MID);
            geo::Beam(at(k, -HALF, ym), at(k, HALF, ym), 0.14f, 0.18f, STEEL_MID);
            Bar(at(k, -HALF, y0 + 0.1f), at(k, 0, ym), 0.15f, STEEL_LIGHT);
            Bar(at(k, HALF, y0 + 0.1f), at(k, 0, ym), 0.15f, STEEL_LIGHT);
            Bar(at(k, 0, ym), at(k, -HALF, y1 - 0.1f), 0.15f, STEEL_LIGHT);
            Bar(at(k, 0, ym), at(k, HALF, y1 - 0.1f), 0.15f, STEEL_LIGHT);
            // Gusset plate where the diagonals meet.
            const bool frontal = (k % 2) == 0;
            DrawCube(at(k, 0, ym), frontal ? 0.52f : 0.20f, 0.46f, frontal ? 0.20f : 0.52f, STEEL_DARK);
        }
    }

    // Guide rails the carriage rolls on: front and outer side of the front columns.
    for (int sx = -1; sx <= 1; sx += 2)
    {
        const float mid = 0.5f * (BASE + TOP) + 0.8f, len = TOP - BASE - 1.8f;
        DrawCube({sx * HALF, mid, Z + HALF + 0.24f}, 0.14f, len, 0.10f, RAIL_STEEL);
        DrawCube({sx * (HALF + 0.24f), mid, Z + HALF}, 0.10f, len, 0.14f, RAIL_STEEL);
    }
}

void Interior()
{
    // Lift shaft in the back left corner.
    const float ex = -0.85f, ez = Z - 0.80f, er = 0.42f;
    for (int sx = -1; sx <= 1; sx += 2)
        for (int sz = -1; sz <= 1; sz += 2)
            DrawCube({ex + sx * er, 0.5f * (BASE + TOP), ez + sz * er}, 0.07f, TOP - BASE, 0.07f, GALV);
    for (float y = BASE + 1.4f; y < TOP; y += SECTION * 0.5f)
        for (int s = -1; s <= 1; s += 2)
        {
            DrawCube({ex, y, ez + s * er}, 2.0f * er, 0.05f, 0.05f, GALV);
            DrawCube({ex + s * er, y, ez}, 0.05f, 0.05f, 2.0f * er, GALV);
        }
    DrawCube({ex, Floor(2) + 0.65f, ez}, 0.70f, 1.15f, 0.70f, YELLOW_PAINT);

    for (int i = 1; i <= SECTIONS; ++i)
    {
        const float y = Floor(i);
        // Grating floor with the stairwell and lift shaft left open.
        DrawCube({0, y + 0.10f, Z + 0.62f}, 2.9f, 0.05f, 1.55f, GRATING);
        DrawCube({0.02f, y + 0.10f, Z - 0.80f}, 0.36f, 0.05f, 1.35f, GRATING);
        for (int s = -1; s <= 1; s += 2)
        {
            DrawCube({s * 1.42f, y + 0.58f, Z + 0.60f}, 0.035f, 0.035f, 1.5f, YELLOW_PAINT);
            DrawCube({s * 1.42f, y + 0.36f, Z + 0.60f}, 0.03f, 0.03f, 1.5f, GALV);
        }
        DrawCube({0, y + 0.58f, Z + 1.36f}, 2.84f, 0.035f, 0.035f, YELLOW_PAINT);
        DrawCube({0, y + 0.36f, Z + 1.36f}, 2.84f, 0.03f, 0.03f, GALV);

        // Work light under the floor above.
        geo::Glowing on(0.8f);
        DrawCube({0.0f, y - 0.24f, Z + 0.9f}, 0.60f, 0.07f, 0.14f, {255, 236, 196, 255});
    }

    // Zig-zag stairs in the back right corner.
    for (int i = 0; i < SECTIONS; ++i)
        for (int half = 0; half < 2; ++half)
        {
            const float y0 = Floor(i) + half * SECTION * 0.5f, y1 = y0 + SECTION * 0.5f;
            const float z = Z - 0.55f - half * 0.55f;
            const float xa = half ? 1.30f : 0.30f, xb = half ? 0.30f : 1.30f;
            geo::Beam({xa, y0 + 0.1f, z}, {xb, y1 + 0.1f, z}, 0.42f, 0.06f, GALV);
            for (int s = -1; s <= 1; s += 2)
                Bar({xa, y0 + 0.6f, z + s * 0.22f}, {xb, y1 + 0.6f, z + s * 0.22f}, 0.03f, YELLOW_PAINT);
            DrawCube({xb, y1 + 0.08f, Z - 0.82f}, 0.34f, 0.05f, 1.0f, GRATING);
        }
}

const float QD_Y = 18.6f;                                 // ship aft end on the stack
const Vector3 QD_PIVOT = {3.35f, QD_Y, Z - 1.35f};

void Services()
{
    const float back = Z - HALF - 0.34f;
    // Propellant and gas lines climb the back face and turn off to the ship arm.
    const Color line[5] = {LOX, LOX, CH4, GALV, GALV};
    for (int i = 0; i < 5; ++i)
    {
        const float x = 0.15f + i * 0.27f, r = i < 3 ? 0.10f : 0.055f;
        const float top = QD_Y - 0.45f + i * 0.17f;
        Pipe({x, LOW + 0.6f, back}, {x, top, back}, r, line[i]);
        Pipe({x, top, back}, {QD_PIVOT.x, top, back}, r, line[i]);
        Pipe({x, LOW + 0.6f, back}, {x, LOW + 0.6f, back - 1.6f}, r, line[i]);
        DrawSphere({x, top, back}, r * 1.05f, line[i]);
        DrawSphere({x, LOW + 0.6f, back}, r * 1.05f, line[i]);
    }
    for (float y = BASE + 1.0f; y < QD_Y - 0.6f; y += SECTION * 0.5f)
        DrawCube({0.68f, y, back + 0.10f}, 1.45f, 0.08f, 0.16f, STEEL_DARK);
    // Cable ladder all the way up.
    DrawCube({-0.55f, 0.5f * (BASE + TOP), back + 0.12f}, 0.42f, TOP - BASE - 0.6f, 0.08f, STEEL_DARK);
    for (float y = BASE + 0.8f; y < TOP - 0.4f; y += 0.62f)
        DrawCube({-0.55f, y, back + 0.05f}, 0.48f, 0.05f, 0.08f, GALV);

    // Bracket that carries the ship quick-disconnect arm, clear of the carriage.
    const float px = QD_PIVOT.x, pz = QD_PIVOT.z;
    for (int s = -1; s <= 1; s += 2)
    {
        const float y = QD_Y + s * 0.95f;
        Bar({HALF, y, Z - HALF}, {px, y, pz}, 0.24f, STEEL_MID);
        Bar({-0.2f, y, Z - HALF - 0.12f}, {px, y, pz}, 0.18f, STEEL_MID);
    }
    Bar({HALF, QD_Y - 0.95f, Z - HALF}, {px, QD_Y + 0.95f, pz}, 0.14f, STEEL_LIGHT);
    Bar({HALF, QD_Y - 3.0f, Z - HALF}, {px, QD_Y - 0.95f, pz}, 0.18f, STEEL_MID);
    DrawCylinderEx({px, QD_Y - 1.15f, pz}, {px, QD_Y + 1.15f, pz}, 0.24f, 0.24f, 14, STEEL_DARK);
}

// Sheave positions of the four hoist lines, shared by the roof and the carriage.
float LineX(int i) { return (i - 1.5f) * 0.52f; }

void HoistAndRoof()
{
    // Winch at the foot of the tower.
    const float wz = Z - 4.1f;
    DrawCube({0, LOW - 0.15f, wz}, 5.2f, 0.6f, 2.5f, CONCRETE);
    for (int s = -1; s <= 1; s += 2)
    {
        DrawCube({s * 1.35f, LOW + 0.75f, wz}, 0.22f, 1.4f, 1.5f, STEEL_DARK);
        DrawCylinderEx({s * 1.12f, LOW + 0.95f, wz}, {s * 1.24f, LOW + 0.95f, wz}, 0.78f, 0.78f, 24, YELLOW_PAINT);
        DrawCylinderEx({s * 1.5f, LOW + 0.95f, wz}, {s * 2.25f, LOW + 0.95f, wz}, 0.40f, 0.40f, 16, {70, 96, 120, 255});
        DrawCube({s * 1.9f, LOW + 0.35f, wz}, 0.8f, 0.4f, 0.9f, STEEL_DARK);
    }
    DrawCylinderEx({-1.12f, LOW + 0.95f, wz}, {1.12f, LOW + 0.95f, wz}, 0.56f, 0.56f, 24, CABLE);

    // Crown: deep beams overhanging the front, with the sheaves the lines run over.
    const float y = TOP + 0.35f;
    for (int s = -1; s <= 1; s += 2)
    {
        geo::Beam({s * HALF, y, Z - HALF - 0.5f}, {s * HALF, y, Z + HALF + 1.0f}, 0.28f, 0.52f, STEEL_MID);
        geo::Beam({-HALF, y, Z + s * HALF}, {HALF, y, Z + s * HALF}, 0.24f, 0.44f, STEEL_MID);
        geo::Beam({s * 0.95f, y + 0.36f, Z - HALF - 0.6f}, {s * 0.95f, y + 0.36f, Z + HALF + 1.1f}, 0.18f, 0.34f, STEEL_DARK);
        Bar({s * HALF, y - 1.4f, Z + HALF}, {s * HALF, y - 0.1f, Z + HALF + 0.9f}, 0.16f, STEEL_MID);
    }
    geo::Beam({-HALF, y, Z + HALF + 0.95f}, {HALF, y, Z + HALF + 0.95f}, 0.24f, 0.44f, STEEL_MID);
    DrawCube({0, y + 0.24f, Z}, 3.0f, 0.06f, 3.0f, GRATING);
    const float front = Z + HALF + 0.62f, rear = Z - HALF - 0.62f;
    for (int i = 0; i < 4; ++i)
    {
        const float x = LineX(i);
        for (float z : {front - 0.30f, rear + 0.30f})
        {
            DrawCylinderEx({x - 0.06f, y + 0.62f, z}, {x + 0.06f, y + 0.62f, z}, 0.36f, 0.36f, 18, YELLOW_PAINT);
            DrawCylinderEx({x - 0.09f, y + 0.62f, z}, {x + 0.09f, y + 0.62f, z}, 0.12f, 0.12f, 10, STEEL_DARK);
        }
        Pipe({x, y + 0.97f, front - 0.30f}, {x, y + 0.97f, rear + 0.30f}, 0.03f, CABLE);
        Pipe({x, y + 0.62f, rear - 0.05f}, {x * 0.8f, LOW + 1.35f, wz + 0.35f}, 0.03f, CABLE);
    }
    // Machinery house, handrail, lightning rod.
    DrawCube({-0.1f, y + 1.35f, Z - 0.1f}, 1.7f, 0.55f, 1.3f, {112, 118, 124, 255});
    DrawCube({-0.1f, y + 1.65f, Z - 0.1f}, 1.85f, 0.08f, 1.45f, STEEL_DARK);
    for (int s = -1; s <= 1; s += 2)
    {
        for (float h : {0.55f, 0.85f})
        {
            DrawCube({s * 1.62f, y + h, Z}, 0.035f, 0.035f, 3.3f, YELLOW_PAINT);
            DrawCube({0, y + h, Z + s * 1.62f}, 3.3f, 0.035f, 0.035f, YELLOW_PAINT);
        }
        for (int k = -2; k <= 2; ++k)
            DrawCube({s * 1.62f, y + 0.55f, Z + k * 0.8f}, 0.035f, 0.65f, 0.035f, YELLOW_PAINT);
    }
    DrawCylinder({1.25f, y + 0.25f, Z - 1.25f}, 0.02f, 0.06f, 3.2f, 8, GALV);
}

// ---------- the moving parts ----------

const float PIVOT_X = 2.0f, PIVOT_Z = HINGE_Z;
const float ARM_LEN = 8.4f;
const float ARM_W = 0.42f;                                 // half width at the hinge

void CatchArm(float railY, int side, float a)
{
    const Vector3 dir = {side * sinf(a), 0, cosf(a)}, in = {-side * cosf(a), 0, sinf(a)};
    // d = distance from the hinge, s = towards the rocket, y = below the rail top.
    auto P = [&](float d, float s, float y)
    {
        return Vector3{side * PIVOT_X + dir.x * d + in.x * s, railY + y, PIVOT_Z + dir.z * d + in.z * s};
    };
    auto W = [](float d) { return LerpF(ARM_W, 0.32f, d / ARM_LEN); };
    // Deep at the hinge, shallow at the tip; the top stays level.
    auto Low = [](float d) { return -LerpF(2.55f, 0.95f, Smooth01(d / ARM_LEN * 0.9f + 0.05f)); };

    const int N = 9;
    const float top = -0.16f, d0 = 0.35f;
    for (int i = 0; i < N; ++i)
    {
        const float da = d0 + (ARM_LEN - d0) * i / N, db = d0 + (ARM_LEN - d0) * (i + 1) / N;
        for (int s = -1; s <= 1; s += 2)
        {
            geo::Beam(P(da, s * W(da), top), P(db, s * W(db), top), 0.17f, 0.22f, ARM);
            geo::Beam(P(da, s * W(da), Low(da)), P(db, s * W(db), Low(db)), 0.17f, 0.20f, ARM);
            Bar(P(db, s * W(db), top), P(db, s * W(db), Low(db)), 0.11f, ARM_LIGHT);
            if (i % 2) Bar(P(da, s * W(da), top), P(db, s * W(db), Low(db)), 0.11f, ARM_LIGHT);
            else Bar(P(da, s * W(da), Low(da)), P(db, s * W(db), top), 0.11f, ARM_LIGHT);
        }
        Bar(P(db, -W(db), Low(db)), P(db, W(db), Low(db)), 0.10f, ARM);
        Bar(P(da, (i % 2) ? -W(da) : W(da), Low(da)), P(db, (i % 2) ? W(db) : -W(db), Low(db)), 0.08f, ARM_LIGHT);
    }
    // Hinge end: tall post with the two hinge knuckles.
    geo::Beam(P(d0, 0, 0.0f), P(d0, 0, -2.75f), 2.0f * ARM_W + 0.15f, 0.34f, ARM);
    for (float y : {-0.35f, -2.35f})
    {
        const Vector3 h = P(0, 0, y);
        DrawCylinderEx({h.x, h.y - 0.24f, h.z}, {h.x, h.y + 0.24f, h.z}, 0.30f, 0.30f, 16, STEEL_DARK);
        geo::Beam(P(0, 0, y), P(d0, 0, y), 0.44f, 0.34f, ARM);
    }
    // Deck plate, and the catch rail the fins or lugs come to rest on.
    geo::Beam(P(0.3f, 0, -0.06f), P(ARM_LEN, 0, -0.06f), 0.66f, 0.05f, GRATING);
    geo::Beam(P(1.9f, ARM_W - 0.02f, -0.05f), P(ARM_LEN - 0.15f, 0.36f, -0.05f), 0.20f, 0.12f, RAIL_STEEL);
    for (float d = 2.1f; d < ARM_LEN - 0.3f; d += 0.62f)   // shock absorbers under the rail
        DrawCylinderEx(P(d, W(d) + 0.02f, -0.12f), P(d, W(d) + 0.02f, -0.42f), 0.07f, 0.07f, 8, YELLOW_PAINT);
    // Bumpers that guide the hull.
    geo::Beam(P(3.0f, W(3.0f) + 0.11f, -0.62f), P(6.7f, W(6.7f) + 0.11f, -0.62f), 0.10f, 0.26f, BUMPER);
    for (float d = 3.2f; d < 6.7f; d += 0.65f)
        geo::Beam(P(d, W(d) + 0.10f, -0.62f), P(d + 0.07f, W(d) + 0.10f, -0.62f), 0.14f, 0.32f, STEEL_DARK);
    // Handrail along the outside.
    Bar(P(0.6f, -ARM_W, 0.42f), P(ARM_LEN, -0.34f, 0.42f), 0.03f, YELLOW_PAINT);
    for (int i = 0; i <= 8; ++i)
    {
        const float d = 0.6f + (ARM_LEN - 0.6f) * i / 8.0f;
        Bar(P(d, -W(d), 0.0f), P(d, -W(d), 0.42f), 0.03f, YELLOW_PAINT);
    }
    geo::Beam(P(ARM_LEN, 0, top + 0.1f), P(ARM_LEN, 0, Low(ARM_LEN) - 0.1f), 0.80f, 0.12f, STEEL_DARK);

    // Hydraulic ram that swings the arm.
    const Vector3 r0 = {side * 0.85f, railY - 1.35f, PIVOT_Z - 0.32f}, r1 = P(1.75f, 0.30f, -1.35f);
    const Vector3 rm = Vector3Lerp(r0, r1, 0.58f);
    DrawCylinderEx(r0, rm, 0.15f, 0.15f, 12, STEEL_DARK);
    DrawCylinderEx(rm, r1, 0.08f, 0.08f, 10, {212, 216, 220, 255});
}

void Carriage(float railY, float left, float right)       // the angle of each arm
{
    const float front = PIVOT_Z - 0.32f, hi = railY + 0.35f, lo = railY - 3.05f;
    for (int s = -1; s <= 1; s += 2)
    {
        const float x = s * PIVOT_X;
        geo::Beam({x, lo, front}, {x, hi, front}, 0.34f, 0.34f, ARM);
        // Side frames reach back around the tower and clamp it.
        for (float y : {hi - 0.15f, lo + 0.15f})
        {
            Bar({x, y, front}, {x, y, Z - 0.55f}, 0.24f, ARM);
            // Roller sets on the guide rails.
            DrawCube({s * (HALF + 0.36f), y, Z + HALF}, 0.16f, 0.62f, 0.34f, STEEL_DARK);
            for (int k = -1; k <= 1; k += 2)
                DrawCylinderEx({s * (HALF - 0.09f), y + k * 0.18f, Z + HALF + 0.38f},
                               {s * (HALF + 0.09f), y + k * 0.18f, Z + HALF + 0.38f}, 0.10f, 0.10f, 10, GALV);
        }
        Bar({x, lo + 0.15f, front}, {x, hi - 0.15f, Z - 0.55f}, 0.16f, ARM_LIGHT);
        geo::Beam({x, lo + 0.05f, Z - 0.55f}, {x, hi - 0.05f, Z - 0.55f}, 0.22f, 0.22f, ARM);
    }
    for (float y : {hi - 0.15f, railY - 1.35f, lo + 0.15f})
        geo::Beam({-PIVOT_X, y, front}, {PIVOT_X, y, front}, 0.30f, 0.36f, ARM);
    for (int s = -1; s <= 1; s += 2)
    {
        Bar({s * PIVOT_X, hi - 0.2f, front}, {0, railY - 1.35f, front}, 0.15f, ARM_LIGHT);
        Bar({s * PIVOT_X, lo + 0.2f, front}, {0, railY - 1.35f, front}, 0.15f, ARM_LIGHT);
    }
    DrawCube({0, railY - 1.35f, front + 0.24f}, 0.95f, 0.75f, 0.22f, STEEL_DARK);   // hydraulic unit

    // Hoist lines up to the crown sheaves.
    for (int i = 0; i < 4; ++i)
    {
        const float x = LineX(i);
        DrawCube({x, hi + 0.08f, front}, 0.16f, 0.30f, 0.22f, YELLOW_PAINT);
        Pipe({x, hi + 0.1f, front}, {x, TOP + 0.97f, Z + HALF + 0.66f}, 0.03f, CABLE);
    }
    CatchArm(railY, -1, left);
    CatchArm(railY, 1, right);
}
void Carriage(float railY, float open)
{
    const float a = LerpF(ARM_CLOSED, ARM_OPEN, open);
    Carriage(railY, a, a);
}

void ShipQDArm(float q)
{
    // Swings around a vertical pivot: over the rocket when connected, out to the side
    // when retracted.
    const Vector3 tipOn = {0.80f, 0, -1.05f};
    const float on = atan2f(tipOn.x - QD_PIVOT.x, tipOn.z - QD_PIVOT.z);
    const float len = sqrtf((tipOn.x - QD_PIVOT.x) * (tipOn.x - QD_PIVOT.x) + (tipOn.z - QD_PIVOT.z) * (tipOn.z - QD_PIVOT.z)) - 0.30f;
    const float a = LerpF(1.45f, on, Smooth01(q));
    const Vector3 dir = {sinf(a), 0, cosf(a)}, sd = {cosf(a), 0, -sinf(a)};
    auto P = [&](float d, float s, float y)
    {
        return Vector3{QD_PIVOT.x + dir.x * d + sd.x * s, QD_Y + y, QD_PIVOT.z + dir.z * d + sd.z * s};
    };
    const int N = 7;
    const float w = 0.30f;
    auto H = [&](float d) { return LerpF(0.80f, 0.42f, d / len); };
    for (int i = 0; i < N; ++i)
    {
        const float da = len * i / N, db = len * (i + 1) / N;
        for (int s = -1; s <= 1; s += 2)
        {
            Bar(P(da, s * w, H(da)), P(db, s * w, H(db)), 0.12f, STEEL_MID);
            Bar(P(da, s * w, -H(da)), P(db, s * w, -H(db)), 0.12f, STEEL_MID);
            Bar(P(db, s * w, -H(db)), P(db, s * w, H(db)), 0.08f, STEEL_LIGHT);
            const float f = (i % 2) ? 1.0f : -1.0f;
            Bar(P(da, s * w, f * H(da)), P(db, s * w, -f * H(db)), 0.08f, STEEL_LIGHT);
        }
        Bar(P(db, -w, -H(db)), P(db, w, -H(db)), 0.08f, STEEL_MID);
    }
    geo::Beam(P(0, 0, 0.95f), P(0, 0, -0.95f), 0.70f, 0.40f, STEEL_DARK);
    geo::Beam(P(0.1f, 0, -0.30f), P(len, 0, -0.18f), 0.46f, 0.04f, GRATING);

    // Propellant lines along the arm, then a slack loop into the head.
    const Color line[4] = {LOX, CH4, GALV, CABLE};
    for (int i = 0; i < 4; ++i)
    {
        const float s = (i - 1.5f) * 0.14f, r = i < 2 ? 0.075f : 0.045f;
        Pipe(P(0, s, 0.05f), P(len - 1.1f, s, 0.02f), r, line[i]);
        Pipe(P(len - 1.1f, s, 0.02f), P(len - 0.55f, s, -0.42f), r, line[i]);
        Pipe(P(len - 0.55f, s, -0.42f), P(len, s, -0.10f), r, line[i]);
    }
    // Head: shroud, plate and seals that mate with the ship.
    geo::Beam(P(len - 0.35f, 0, 0.05f), P(len + 0.05f, 0, 0.05f), 0.86f, 1.05f, STEEL_DARK);
    geo::Beam(P(len + 0.04f, 0, 0.05f), P(len + 0.12f, 0, 0.05f), 0.66f, 0.80f, GALV);
    for (int s = -1; s <= 1; s += 2)
        DrawCylinderEx(P(len + 0.10f, s * 0.16f, 0.12f), P(len + 0.17f, s * 0.16f, 0.12f), 0.11f, 0.11f, 12, s < 0 ? LOX : CH4);
}

// ---------- the model made outside the game (tools/models/solids.py) ----------

// In the file the carriage stands high up, the arms are 17 degrees open and the ship arm reaches out.
const float FILE_RAIL = 29.757f, FILE_OPEN = 17.0f * DEG2RAD, SET_IN = 0.040f;      // SET_IN: these arms close a little less far to touch the pins
const float PIN_X = 1.44f;                                // the hinge pins of the arms
const Vector3 QD_AT = {-2.55f, 17.62f, Z + 1.25f};        // where the arm for the ship turns
const float QD_FILE_X = -0.8533f, QD_FILE_Z = Z + 2.0f, QD_FILE_Y = 20.12f, QD_LONG = 1.30f, QD_BASE = 0.2096f;     // QD_BASE: which way it points in the file

struct Standing { float x = 0, z = 0; bool on = false; MechaState arms; };
PackedModel model;
bool haveModel = false;
Standing towers[2];

void DressTower(const PackedPart &p, SurfaceLook &k, const void *with)
{
    k.shaded = true;
    k.spec = p.paint == PP_ARM ? 0.30f : 0.16f; k.shine = 26.0f;
    if (p.paint == PP_CONCRETE) k.spec = 0.03f;
    if (p.paint == PP_LAMP) k.burn = 0.15f + 5.0f * *(const float *)with;
}

void ArmAngles(const MechaState &s, float out[2])
{
    const float a = LerpF(ARM_CLOSED, ARM_OPEN, ClampF(s.open, 0.0f, 1.0f));
    out[0] = (s.free ? s.angle[0] : a) + SET_IN; out[1] = (s.free ? s.angle[1] : a) + SET_IN;
}
Matrix TurnAt(Vector3 c, float angle) { return MatrixMultiply(MatrixMultiply(MatrixTranslate(-c.x, -c.y, -c.z), MatrixRotateY(angle)), MatrixTranslate(c.x, c.y, c.z)); }

void Joints(const MechaState &s, Matrix j[4])
{
    float open[2];
    ArmAngles(s, open);
    const Matrix up = MatrixTranslate(0.0f, s.carriage - FILE_RAIL, 0.0f);
    j[0] = up;
    j[1] = MatrixMultiply(TurnAt({-PIN_X, 0, HINGE_Z}, -(open[0] - FILE_OPEN)), up);
    j[2] = MatrixMultiply(TurnAt({PIN_X, 0, HINGE_Z}, open[1] - FILE_OPEN), up);
    const float q = Smooth01(ClampF(s.shipQDOut, 0.0f, 1.0f)), way = LerpF(-1.50f, 0.285f, q);      // out to the side, or across to the ship
    j[3] = MatrixMultiply(MatrixMultiply(MatrixMultiply(MatrixTranslate(-QD_FILE_X, -QD_FILE_Y, -QD_FILE_Z), MatrixRotateY(-QD_BASE)), MatrixScale(1.0f, 1.0f, QD_LONG)),
                          MatrixMultiply(MatrixRotateY(way), MatrixTranslate(QD_AT.x, QD_AT.y, QD_AT.z)));
}

// What ties the parts together: ropes, the cylinders that swing the arms, the bracket of the ship arm.
void Links(const MechaState &s)
{
    float open[2];
    ArmAngles(s, open);
    for (int i = 0; i < 4; ++i)
    {
        const float x = (i < 2 ? -1.0f : 1.0f) * (i % 3 ? 0.133f : 0.400f);
        Pipe({x, s.carriage + 0.30f, Z + 1.84f}, {x, 33.02f, Z + 1.84f}, 0.016f, CABLE);
    }
    for (int k = 0; k < 2; ++k)
    {
        const float side = k ? 1.0f : -1.0f, a = open[k] - FILE_OPEN;
        for (int low = 0; low < 2; ++low)
        {
            const float y = s.carriage + (low ? -3.40f : -0.48f);
            const Vector3 fixed = {side * 0.373f, y, Z + (low ? 2.166f : 2.150f)};
            // The far end sits on the arm: turned about the pin like the arm itself.
            const float px = (low ? 1.573f : 2.107f) - PIN_X, pz = low ? 0.373f : 1.616f;
            const Vector3 end = {side * (PIN_X + px * cosf(a) + pz * sinf(a)), y, HINGE_Z - px * sinf(a) + pz * cosf(a)}, mid = Vector3Lerp(fixed, end, 0.56f);
            DrawCylinderEx(fixed, mid, low ? 0.052f : 0.062f, low ? 0.052f : 0.062f, 14, {104, 108, 112, 255});
            DrawCylinderEx(mid, end, 0.030f, 0.030f, 12, {212, 216, 220, 255});
            for (const Vector3 &e : {fixed, end}) DrawCylinderEx({e.x, e.y - 0.075f, e.z}, {e.x, e.y + 0.075f, e.z}, 0.050f, 0.050f, 12, STEEL_DARK);
        }
    }
    for (int k = -1; k <= 1; k += 2)
    {
        const float y = QD_AT.y + 0.42f * k;
        Bar({-HALF, y, Z + HALF - 0.1f}, {QD_AT.x, y, QD_AT.z}, 0.15f, ARM);
        Bar({-HALF, y, Z + 0.2f}, {QD_AT.x, y, QD_AT.z}, 0.13f, ARM);
    }
    Bar({-HALF, QD_AT.y - 1.55f, Z + HALF - 0.1f}, {QD_AT.x, QD_AT.y - 0.42f, QD_AT.z}, 0.11f, ARM);
    DrawCylinderEx({QD_AT.x, QD_AT.y - 0.60f, QD_AT.z}, {QD_AT.x, QD_AT.y + 0.60f, QD_AT.z}, 0.10f, 0.10f, 16, STEEL_DARK);
}
void Ground()
{
    geo::Surface skin(geo::CONCRETE_SKIN);
    DrawCube({0, LOW - 0.42f, Z}, 6.0f, 0.50f, 5.4f, CONCRETE);
}
void BeaconPosts()
{
    for (int sx = -1; sx <= 1; sx += 2) for (int sz = -1; sz <= 1; sz += 2) Pipe({sx * HALF, TOP - 0.1f, Z + sz * HALF}, {sx * HALF, TOP + 0.90f, Z + sz * HALF}, 0.022f, GALV);
}
} // namespace

bool LoadTowerModel()
{
    haveModel = LoadPacked("assets/models/tower.bin", model, 4) && model.joints.size() == 4;
    if (!haveModel) { UnloadPacked(model); TraceLog(LOG_WARNING, "TOWER: assets/models/tower.bin is missing or damaged, using the simple one"); }
    return haveModel;
}
void UnloadTowerModel() { UnloadPacked(model); haveModel = false; }
void TowersMoved() { for (Standing &t : towers) t.on = false; }
void DrawTowerModels(float night, float fade, bool still)
{
    if (!haveModel) return;
    const Matrix shift = render::WorldShift();
    for (const Standing &t : towers)
    {
        if (!t.on) continue;
        Matrix joints[4];
        Joints(t.arms, joints);
        const Matrix place = MatrixMultiply(MatrixTranslate(t.x, 0.0f, t.z), shift);
        if (still)          // for the shadows of the site, which are kept: without what moves
        {
            static PackedModel trunk;
            trunk.groups.clear();
            for (const PackedGroup &g : model.groups) if (g.joint < 0) trunk.groups.push_back(g);
            trunk.parts = model.parts;
            DrawPacked(trunk, place, joints, SOLID_SCENERY, 1.0f, DressTower, &night);
        }
        else DrawPacked(model, place, joints, SOLID_SCENERY, fade, DressTower, &night);
    }
}

static void Beacons(float time)
{
        geo::Glowing on(0.5f + 0.5f * sinf(time * 4.5f));       // aviation warning lights
        for (int sx = -1; sx <= 1; sx += 2)
            for (int sz = -1; sz <= 1; sz += 2)
                DrawSphere({sx * HALF, TOP + 0.95f, Z + sz * HALF}, 0.11f, RED);
}
// The state of a tower without one: nothing on it moves.
static const MechaState PARKED = [] { MechaState s; s.open = 0.85f; s.carriage = 23.5f; s.shipQDOut = 0.0f; return s; }();

void DrawTowerAt(float time, float x, float z, const MechaState *arms)
{
    rlPushMatrix();
    rlTranslatef(x, 0.0f, z);
    if (haveModel)
    {
        const MechaState &s = arms ? *arms : PARKED;
        towers[1] = {x, z, true, s};
        if (geo::Collecting()) { Ground(); BeaconPosts(); }
        geo::Moving moving;
        Beacons(time);
        Links(s);
        rlPopMatrix();
        return;
    }
    if (geo::Collecting())
    {
        Foundation();
        Frame();
        Interior();
        Services();
        HoistAndRoof();
        if (!arms) { Carriage(23.5f, 0.85f); ShipQDArm(0.0f); }
    }
    geo::Moving moving;
    Beacons(time);
    if (arms && arms->free) { Carriage(arms->carriage, arms->angle[0], arms->angle[1]); ShipQDArm(ClampF(arms->shipQDOut, 0.0f, 1.0f)); }
    else if (arms) { Carriage(arms->carriage, ClampF(arms->open, 0.0f, 1.0f)); ShipQDArm(ClampF(arms->shipQDOut, 0.0f, 1.0f)); }
    rlPopMatrix();
}

void DrawTower(float time, float armOpen, float carriageY, float shipQDOut)
{
    if (haveModel)
    {
        MechaState s;
        s.open = armOpen; s.carriage = carriageY; s.shipQDOut = shipQDOut;
        towers[0] = {0.0f, 0.0f, true, s};
        if (geo::Collecting()) { Ground(); BeaconPosts(); }
        geo::Moving moving;
        Beacons(time);
        Links(s);
        return;
    }
    if (geo::Collecting())
    {
        Foundation();
        Frame();
        Interior();
        Services();
        HoistAndRoof();
    }

    geo::Moving moving;
    Beacons(time);
    Carriage(carriageY, ClampF(armOpen, 0.0f, 1.0f));
    ShipQDArm(ClampF(shipQDOut, 0.0f, 1.0f));
}

float Slew(float cur, float target, float rate, float dt)
{
    float d = target - cur;
    float step = rate * dt;
    if (fabsf(d) <= step) return target;
    return cur + (d > 0.0f ? step : -step);
}
