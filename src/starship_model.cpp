// The Starship upper stage model.

#include "config.h"
#include "util.h"
#include "shapes.h"
#include "raptor.h"
#include "starship_model.h"

void DrawStarshipDetails(float y)
{
    const float R = 1.18f;

    // Payload / header-tank separation band
    DrawTube(y + 6.6f, y + 6.7f, R + 0.03f, R + 0.03f, 40, 0.0f, 2.0f * MY_PI,
             {215, 222, 226, 255}, 0.0f, 0.0f);

    // Navigation lights on the forward flap tips
    DrawSphere({0.06f, y + 8.2f, R + 0.7f}, 0.08f, RED);
    DrawSphere({0.06f, y + 8.2f, -(R + 0.7f)}, 0.08f, GREEN);
}

void DrawTileLines(float y0, float y1, float r0, float r1,
                   int seg, float a0, float a1)
{
    Color line = {70, 76, 84, 255};

    for (int i = 0; i <= seg; ++i)
    {
        float t = a0 + (a1 - a0) * (float)i / seg;
        DrawLine3D({r0 * cosf(t), y0, r0 * sinf(t)},
                   {r1 * cosf(t), y1, r1 * sinf(t)}, line);
    }
}

void DrawTileRing(float y, float r, float a0, float a1, int seg)
{
    Color line = {70, 76, 84, 255};

    for (int i = 0; i < seg; ++i)
    {
        float t0 = a0 + (a1 - a0) * (float)i / seg;
        float t1 = a0 + (a1 - a0) * (float)(i + 1) / seg;

        DrawLine3D({r * cosf(t0), y, r * sinf(t0)},
                   {r * cosf(t1), y, r * sinf(t1)}, line);
    }
}

void DrawStarship(float y, bool on, float heat, float flapDeploy)
{
    const float R = 1.18f;
    const float BODY0 = 0.6f;
    const float BODY1 = 9.0f;
    const float NOSE_LEN = 3.0f;
    const float TWO_PI = 2.0f * MY_PI;
    const float tNow = (float)SceneTime();

    // Heat-shield tiles cover the +X side (the belly in a belly-flop),
    // brushed steel covers the rest. Flaps sit on the +/-Z sides.
    const float TILE_A0 = -1.5f;
    const float TILE_A1 = 1.5f;
    const float STEEL_A0 = TILE_A1;
    const float STEEL_A1 = TILE_A0 + TWO_PI;

    // Body: steel and tiles meet at the same radius (no overlapping surfaces).
    DrawSteelTube(y + BODY0, y + BODY1, R, R, 40, STEEL_A0, STEEL_A1, STEEL,
                  0.0f, 0.0f, 1.0f, y + BODY0, 3.2f);
    DrawHotTiles(y + BODY0, y + BODY1, R, R, 14, TILE_A0, TILE_A1, heat, 1.0f, tNow);

    // Weld rings (thin raised polished bands)
    for (int i = 1; i <= 8; i++)
        DrawTube(y + BODY0 + i * 1.0f, y + BODY0 + i * 1.0f + 0.04f,
                 R + 0.04f, R + 0.04f, 40, 0.0f, TWO_PI, WELD, 0.0f, 0.0f);

    // Tile grid lines
    DrawTileLines(y + BODY0, y + BODY1, R + 0.06f, R + 0.06f, 14, TILE_A0, TILE_A1);
    for (int i = 0; i <= 12; i++)
        DrawTileRing(y + BODY0 + i * (BODY1 - BODY0) / 12.0f, R + 0.06f,
                     TILE_A0, TILE_A1, 14);

    // Ogive nose cone
    const int NOSE_SEG = 8;
    for (int k = 0; k < NOSE_SEG; ++k)
    {
        float t0 = (float)k / NOSE_SEG;
        float t1 = (float)(k + 1) / NOSE_SEG;

        float y0 = y + BODY1 + t0 * NOSE_LEN;
        float y1 = y + BODY1 + t1 * NOSE_LEN;

        float r0 = R * powf(1.0f - t0 * t0, 0.7f);
        float r1 = R * powf(1.0f - t1 * t1, 0.7f);

        DrawSteelTube(y0, y1, r0, r1, 40, STEEL_A0, STEEL_A1, STEEL,
                      0.0f, 0.0f, 2.0f + (float)k);
        DrawHotTiles(y0, y1, r0, r1, 14, TILE_A0, TILE_A1, heat, 20.0f + k, tNow);
    }

    // Aft skirt and base plate
    DrawTube(y + 0.1f, y + 0.7f, R + 0.02f, R + 0.02f, 40, 0.0f, TWO_PI,
             HEATSHIELD, 0.0f, 0.0f);
    DrawCylinder({0, y + 0.12f, 0}, R, R, 0.05f, 32, HEATSHIELD);

    // Flaps: 2 small forward, 2 large aft, on the +/-Z sides so they stick out
    // sideways like wings during the belly-flop. They glow with the shield.
    Color flapC = {
        (unsigned char)(28 + 190.0f * heat),
        (unsigned char)(30 + 80.0f * heat),
        (unsigned char)(34 + 20.0f * heat),
        255
    };

    auto flapPoint = [](Vector3 p, Vector3 hinge, float angle)
    {
        float yy = p.y - hinge.y;
        float zz = p.z - hinge.z;
        float c = cosf(angle), sn = sinf(angle);
        return Vector3{p.x, hinge.y + yy * c - zz * sn,
                       hinge.z + yy * sn + zz * c};
    };

    float flapAngle = ClampF(flapDeploy, 0.0f, 0.75f);

    for (int sgn = -1; sgn <= 1; sgn += 2)
    {
        float s = (float)sgn;

        for (int side = -1; side <= 1; side += 2)
        {
            float x = side * 0.05f;

            // Forward flap
            Vector3 fa = {x, y + 8.7f, s * (R - 0.05f)};
            Vector3 fb = {x, y + 6.9f, s * (R - 0.05f)};
            Vector3 fc = {x, y + 7.1f, s * (R + 0.95f)};
            Vector3 fd = {x, y + 8.2f, s * (R + 0.70f)};
            Vector3 fh = {0.0f, y + 8.7f, s * (R - 0.05f)};
            DrawQuad2(flapPoint(fa, fh, -s * flapAngle),
                      flapPoint(fb, fh, -s * flapAngle),
                      flapPoint(fc, fh, -s * flapAngle),
                      flapPoint(fd, fh, -s * flapAngle), flapC);

            // Aft flap
            Vector3 aa = {x, y + 4.6f, s * (R - 0.05f)};
            Vector3 ab = {x, y + 0.7f, s * (R - 0.05f)};
            Vector3 ac = {x, y + 0.9f, s * (R + 2.00f)};
            Vector3 ad = {x, y + 3.7f, s * (R + 1.40f)};
            Vector3 ah = {0.0f, y + 4.6f, s * (R - 0.05f)};
            DrawQuad2(flapPoint(aa, ah, s * flapAngle),
                      flapPoint(ab, ah, s * flapAngle),
                      flapPoint(ac, ah, s * flapAngle),
                      flapPoint(ad, ah, s * flapAngle), flapC);
        }

        // Hinge fairings at the flap roots
        DrawCylinderEx({0.0f, y + 6.9f, s * (R + 0.03f)}, {0.0f, y + 8.7f, s * (R + 0.03f)},
                       0.11f, 0.11f, 10, DARK_STEEL);
        DrawCylinderEx({0.0f, y + 0.7f, s * (R + 0.03f)}, {0.0f, y + 4.6f, s * (R + 0.03f)},
                       0.14f, 0.14f, 10, DARK_STEEL);

        // Steel edge lines
        DrawLine3D({0.06f, y + 7.1f, s * (R + 0.95f)}, {0.06f, y + 8.2f, s * (R + 0.70f)}, STEEL);
        DrawLine3D({0.06f, y + 0.9f, s * (R + 2.00f)}, {0.06f, y + 3.7f, s * (R + 1.40f)}, STEEL);
    }

    // 3 sea-level Raptors on the outside
    for (int i = 0; i < 3; i++)
    {
        float a = MY_PI * 0.5f + TWO_PI * i / 3.0f;
        DrawEngine({0.80f * cosf(a), y + 0.2f, 0.80f * sinf(a)}, 0.24f, on, 0.0f, (float)i);
    }

    // 3 vacuum Raptors (bigger bells) in the middle
    for (int i = 0; i < 3; i++)
    {
        float a = MY_PI / 6.0f + TWO_PI * i / 3.0f;
        DrawEngine({0.40f * cosf(a), y + 0.2f, 0.40f * sinf(a)}, 0.33f, on, 0.0f, 10.0f + i);
    }

}
