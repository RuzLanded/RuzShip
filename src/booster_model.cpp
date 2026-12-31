// The Super Heavy booster model.

#include "config.h"
#include "util.h"
#include "shapes.h"
#include "raptor.h"
#include "booster_model.h"

void DrawBoosterDetails(float y, float rotation)
{
    float cy = y + BOOSTER_HEIGHT * 0.5f;
    auto pt = [&](Vector3 p) { return RotatePoint(p, cy, rotation); };

    DrawCube(pt({0.0f, y + 8.0f, -1.2f}), 0.52f, 1.05f, 0.035f, {45, 55, 63, 255});
    DrawCube(pt({0.0f, y + 8.0f, -1.225f}), 0.36f, 0.78f, 0.018f, {105, 119, 128, 255});

    // Hot-stage ring
    DrawTube(y + 15.0f, y + 15.12f, 1.21f, 1.21f, 32, 0.0f, 2.0f * MY_PI,
             {220, 225, 228, 255}, rotation, cy);

    DrawSphere(pt({1.2f, y + 12.7f, 0}), 0.10f, RED);
    DrawSphere(pt({-1.2f, y + 12.7f, 0}), 0.10f, GREEN);
}

void DrawBooster(float y, float rotation, float flame, float finDeploy, float finSteer)
{
    bool on = flame > 0.05f;
    float centerY = y + BOOSTER_HEIGHT * 0.5f;
    const float R = 1.18f;
    const float TWO_PI = 2.0f * MY_PI;

    auto point = [&](Vector3 p) { return RotatePoint(p, centerY, rotation); };

    // Tank (brushed steel, heavily soot-stained near the engines),
    // interstage, engine skirt
    DrawSteelTube(y + 0.8f, y + 14.2f, R, R, 48, 0.0f, TWO_PI, STEEL, rotation, centerY,
                  5.0f, y + 0.8f, 5.5f);
    DrawSteelTube(y + 14.2f, y + 16.6f, R, R, 48, 0.0f, TWO_PI, STEEL, rotation, centerY, 7.0f);

    // Hot-stage ring: a slightly wider band with dark vent slots all the way round.
    DrawTube(y + 16.55f, y + 17.0f, R + 0.04f, R + 0.04f, 48, 0.0f, TWO_PI,
             {168, 174, 180, 255}, rotation, centerY);

    for (int i = 0; i < 24; i++)
    {
        float a0 = TWO_PI * i / 24.0f + 0.02f;
        float a1 = a0 + 0.10f;
        float rr = R + 0.10f;
        Vector3 p00 = point({rr * cosf(a0), y + 16.62f, rr * sinf(a0)});
        Vector3 p10 = point({rr * cosf(a1), y + 16.62f, rr * sinf(a1)});
        Vector3 p01 = point({rr * cosf(a0), y + 16.92f, rr * sinf(a0)});
        Vector3 p11 = point({rr * cosf(a1), y + 16.92f, rr * sinf(a1)});
        DrawQuad2(p00, p10, p11, p01, {18, 20, 24, 255});
    }
    DrawTube(y + 0.1f, y + 1.0f, R + 0.02f, R + 0.02f, 32, 0.0f, TWO_PI,
             HEATSHIELD, rotation, centerY);

    // Weld rings
    for (int i = 1; i < 15; i++)
        DrawTube(y + (float)i, y + (float)i + 0.04f, R + 0.04f, R + 0.04f,
                 32, 0.0f, TWO_PI, WELD, rotation, centerY);

    // Vertical seams (fewer lines, pushed out, so they do not moire at distance)
    for (int i = 0; i < 12; i++)
    {
        float a = TWO_PI * i / 12.0f;
        float x = (R + 0.06f) * cosf(a);
        float z = (R + 0.06f) * sinf(a);
        DrawLine3D(point({x, y + 1, z}), point({x, y + 14.1f, z}), DARK_STEEL);
    }

    // Three Super Heavy grid fins. Each fin is an OPEN lattice box, not a
    // solid panel. The actuator angle responds to the flight computer while
    // deployment remains latched after stage separation.
    rlPushMatrix();
    rlTranslatef(0.0f, centerY, 0.0f);
    rlRotatef(rotation * RAD2DEG, 0.0f, 0.0f, 1.0f);
    rlTranslatef(0.0f, -centerY, 0.0f);

    const Color frame = {154, 163, 170, 255};
    const Color lattice = {100, 111, 120, 255};
    const Color actuator = {75, 85, 94, 255};
    const float deploy = ClampF(finDeploy, 0.0f, 1.0f);
    const float span = LerpF(0.10f, 1.34f, deploy);
    const float chord = 1.48f;
    const float yMid = y + 13.35f;
    const float deflect = ClampF(finSteer, -1.0f, 1.0f) * 10.0f;

    auto drawGridFin = [&](int side, int axis)
    {
        const bool alongX = (axis == 0);
        const float root = side * (R - 0.025f);

        rlPushMatrix();
        if (alongX)
        {
            rlTranslatef(root, yMid, 0.0f);
            rlRotatef(deflect * (float)side, 0.0f, 0.0f, 1.0f);
        }
        else
        {
            rlTranslatef(0.0f, yMid, root);
            rlRotatef(-deflect * (float)side, 1.0f, 0.0f, 0.0f);
        }

        const float out = side * span * 0.5f;
        const float halfChord = chord * 0.5f;

        // Hinge barrel and two attachment lugs.
        if (alongX)
        {
            DrawCylinderEx({0, -0.86f, 0}, {0, 0.86f, 0}, 0.105f, 0.105f, 12, DARK_STEEL);
            DrawCube({side * 0.06f, 0.0f, 0.0f}, 0.18f, 0.26f, 0.20f, actuator);
        }
        else
        {
            DrawCylinderEx({0, -0.86f, 0}, {0, 0.86f, 0}, 0.105f, 0.105f, 12, DARK_STEEL);
            DrawCube({0.0f, 0.0f, side * 0.06f}, 0.20f, 0.26f, 0.18f, actuator);
        }

        // Four perimeter rails and the internal open-cell lattice.
        // Coordinates are local: radial span is X for east/west fins and Z
        // for north/south fins; vertical chord is Y.
        if (alongX)
        {
            for (int edge = -1; edge <= 1; edge += 2)
            {
                DrawCube({out, edge * halfChord, 0}, span, 0.065f, 0.075f, frame);
                DrawCube({out + side * span * 0.48f, 0, 0},
                         0.065f, chord, 0.075f, frame);
            }
            for (int row = 1; row <= 4; ++row)
            {
                float yy = -halfChord + chord * row / 5.0f;
                DrawCube({out, yy, 0}, span * 0.91f, 0.032f, 0.045f, lattice);
            }
            for (int col = 1; col <= 3; ++col)
            {
                float xx = side * span * (float)col / 4.0f;
                DrawCube({xx, 0, 0}, 0.035f, chord * 0.90f, 0.045f, lattice);
            }
            // Diagonal braces make the lattice read as a real load-bearing grid.
            for (int k = 0; k < 3; ++k)
            {
                float xx = side * span * (0.18f + 0.30f * k);
                DrawCube({xx, 0.0f, 0.0f}, 0.045f, chord * 0.62f, 0.052f, frame);
            }
        }
        else
        {
            for (int edge = -1; edge <= 1; edge += 2)
            {
                DrawCube({0, edge * halfChord, out}, 0.075f, 0.065f, span, frame);
                DrawCube({0, 0, out + side * span * 0.48f},
                         0.075f, chord, 0.065f, frame);
            }
            for (int row = 1; row <= 4; ++row)
            {
                float yy = -halfChord + chord * row / 5.0f;
                DrawCube({0, yy, out}, 0.045f, 0.032f, span * 0.91f, lattice);
            }
            for (int col = 1; col <= 3; ++col)
            {
                float zz = side * span * (float)col / 4.0f;
                DrawCube({0, 0, zz}, 0.045f, chord * 0.90f, 0.035f, lattice);
            }
            for (int k = 0; k < 3; ++k)
            {
                float zz = side * span * (0.18f + 0.30f * k);
                DrawCube({0.0f, 0.0f, zz}, 0.052f, chord * 0.62f, 0.045f, frame);
            }
        }

        // Visible actuator strut from the body shoulder to the fin root.
        if (alongX)
        {
            DrawCylinderEx({-side * 0.05f, -0.48f, 0},
                           {side * 0.20f, -0.48f, 0},
                           0.045f, 0.035f, 8, actuator);
        }
        else
        {
            DrawCylinderEx({0, -0.48f, -side * 0.05f},
                           {0, -0.48f, side * 0.20f},
                           0.045f, 0.035f, 8, actuator);
        }

        rlPopMatrix();
    };

    drawGridFin(1, 0);
    drawGridFin(-1, 0);
    drawGridFin(1, 1);
    rlPopMatrix();

    // Engine cluster: 33 Raptors (3 + 10 + 20)
    for (int i = 0; i < BOOSTER_ENGINES; i++)
    {
        float ex, ez, er;
        BoosterEngine(i, ex, ez, er);
        DrawEngine(point({ex, y + 0.25f, ez}), er, on, flame, (float)i);
    }
}
