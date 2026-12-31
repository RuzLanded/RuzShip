// Low-level mesh helpers: shaded quads, tubes, brushed-steel hull, heat-shield tiles.

#include "config.h"
#include "util.h"
#include "shapes.h"

void DrawTri2(Vector3 a, Vector3 b, Vector3 c, Color col)
{
    DrawTriangle3D(a, b, c, col);
    DrawTriangle3D(c, b, a, col);
}

void DrawQuad2(Vector3 a, Vector3 b, Vector3 c, Vector3 d, Color col)
{
    DrawTri2(a, b, c, col);
    DrawTri2(a, c, d, col);
}

void DrawTube(float y0, float y1, float r0, float r1, int seg,
              float a0, float a1, Color base, float rotation, float centerY)
{
    for (int i = 0; i < seg; ++i)
    {
        float t0 = a0 + (a1 - a0) * (float)i / seg;
        float t1 = a0 + (a1 - a0) * (float)(i + 1) / seg;
        float tm = 0.5f * (t0 + t1);

        float d = cosf(tm) * 0.45f + sinf(tm) * 0.80f;
        float k = ClampF(0.78f + 0.24f * d, 0.45f, 1.0f);

        Color c = {
            (unsigned char)(base.r * k),
            (unsigned char)(base.g * k),
            (unsigned char)(base.b * k),
            base.a
        };

        Vector3 p00 = RotatePoint({r0 * cosf(t0), y0, r0 * sinf(t0)}, centerY, rotation);
        Vector3 p10 = RotatePoint({r0 * cosf(t1), y0, r0 * sinf(t1)}, centerY, rotation);
        Vector3 p01 = RotatePoint({r1 * cosf(t0), y1, r1 * sinf(t0)}, centerY, rotation);
        Vector3 p11 = RotatePoint({r1 * cosf(t1), y1, r1 * sinf(t1)}, centerY, rotation);

        DrawQuad2(p00, p10, p11, p01, c);
    }
}

// One quad with a colour per vertex (smooth shading), both windings.
void DrawQuadG(Vector3 a, Vector3 b, Vector3 c, Vector3 d,
               Color ca, Color cb, Color cc, Color cd)
{
    rlCheckRenderBatchLimit(12);
    rlBegin(RL_TRIANGLES);
    auto v = [](Vector3 p, Color col) { rlColor4ub(col.r, col.g, col.b, col.a); rlVertex3f(p.x, p.y, p.z); };
    v(a, ca); v(b, cb); v(c, cc);   v(c, cc); v(b, cb); v(a, ca);
    v(a, ca); v(c, cc); v(d, cd);   v(d, cd); v(c, cc); v(a, ca);
    rlEnd();
}

// Brushed stainless-steel shading for one vertex:
//  soft diffuse light + sharp specular streak + cool sky rim + soot staining.
Color SteelShade(float tm, float ym, Color base, float tint,
                 float sootBottom, float sootHeight)
{
    const float LIGHT = 1.06f;   // direction of the fake sun around the hull

    float soot = 0.0f;
    if (sootHeight > 0.0f)
        soot = 1.0f - Smooth01((ym - sootBottom) / sootHeight);

    float diff = 0.5f + 0.5f * cosf(tm - LIGHT);
    float spec = powf(std::max(0.0f, cosf(tm - LIGHT - 0.30f)), 22.0f);
    float rim  = powf(std::max(0.0f, cosf(tm - LIGHT + 2.5f)), 8.0f);

    float k  = (0.58f + 0.38f * diff) * tint * (1.0f - 0.38f * soot);
    float sp = spec * 78.0f * (1.0f - soot);

    float r = base.r * k + sp + rim * 10.0f + soot * 14.0f;
    float g = base.g * k + sp + rim * 18.0f + soot * 4.0f;
    float b = base.b * k + sp + rim * 30.0f - soot * 8.0f;

    return {(unsigned char)ClampF(r, 0, 255), (unsigned char)ClampF(g, 0, 255),
            (unsigned char)ClampF(b, 0, 255), base.a};
}

// Brushed stainless-steel tube with smooth per-vertex shading.
//  (sootBottom = world y where the stain is strongest, sootHeight = fade length)
void DrawSteelTube(float y0, float y1, float r0, float r1, int seg,
                   float a0, float a1, Color base, float rotation, float centerY,
                   float seed, float sootBottom, float sootHeight)
{
    float len = fabsf(y1 - y0);
    int rows = std::max(1, (int)(len / 0.9f));
    unsigned int sd = (unsigned int)(seed * 977.0f);

    auto tintAt = [&](int row, int j)
    {
        // very subtle panel-to-panel variation (blends smoothly across quads)
        return 0.975f + 0.05f * Hash01(sd + (unsigned)row * 131u + (unsigned)(j / 6) * 17u);
    };
    auto P = [&](float rad, float y, float t)
    {
        return RotatePoint({rad * cosf(t), y, rad * sinf(t)}, centerY, rotation);
    };

    for (int row = 0; row < rows; ++row)
    {
        float f0 = (float)row / rows, f1 = (float)(row + 1) / rows;
        float ya = LerpF(y0, y1, f0), yb = LerpF(y0, y1, f1);
        float ra = LerpF(r0, r1, f0), rb = LerpF(r0, r1, f1);

        for (int i = 0; i < seg; ++i)
        {
            float t0 = a0 + (a1 - a0) * (float)i / seg;
            float t1 = a0 + (a1 - a0) * (float)(i + 1) / seg;

            Color c00 = SteelShade(t0, ya, base, tintAt(row, i),     sootBottom, sootHeight);
            Color c10 = SteelShade(t1, ya, base, tintAt(row, i + 1), sootBottom, sootHeight);
            Color c01 = SteelShade(t0, yb, base, tintAt(row, i),     sootBottom, sootHeight);
            Color c11 = SteelShade(t1, yb, base, tintAt(row, i + 1), sootBottom, sootHeight);

            DrawQuadG(P(ra, ya, t0), P(ra, ya, t1), P(rb, yb, t1), P(rb, yb, t0),
                      c00, c10, c11, c01);
        }
    }
}

// Heat-shield tile tube. Cold = black ceramic, hot = glowing orange/white with
// per-tile flickering so it looks like tiles heating unevenly.
void DrawHotTiles(float y0, float y1, float r0, float r1, int seg,
                  float a0, float a1, float heat, float seed, float time)
{
    int rows = std::max(1, (int)(fabsf(y1 - y0) / 1.0f));
    unsigned int tick = (unsigned int)(time * 9.0f);

    for (int row = 0; row < rows; ++row)
    {
        float f0 = (float)row / rows;
        float f1 = (float)(row + 1) / rows;
        float ya = LerpF(y0, y1, f0), yb = LerpF(y0, y1, f1);
        float ra = LerpF(r0, r1, f0), rb = LerpF(r0, r1, f1);

        for (int i = 0; i < seg; ++i)
        {
            float t0 = a0 + (a1 - a0) * (float)i / seg;
            float t1 = a0 + (a1 - a0) * (float)(i + 1) / seg;
            float tm = 0.5f * (t0 + t1);

            float d = cosf(tm) * 0.45f + sinf(tm) * 0.80f;
            float k = ClampF(0.78f + 0.24f * d, 0.45f, 1.0f);

            unsigned int n = (unsigned int)(seed * 131.0f) + (unsigned int)row * 53u +
                             (unsigned int)i * 7u + tick * 977u;
            float shimmer = 0.55f + 0.45f * Hash01(n);
            float g = ClampF(heat * shimmer * 1.2f - 0.04f, 0.0f, 1.0f);

            Color c = {
                (unsigned char)ClampF(HEATSHIELD.r * k + 255.0f * g, 0.0f, 255.0f),
                (unsigned char)ClampF(HEATSHIELD.g * k + 150.0f * g * g + 45.0f * g, 0.0f, 255.0f),
                (unsigned char)ClampF(HEATSHIELD.b * k + 80.0f * g * g * g, 0.0f, 255.0f),
                255
            };

            Vector3 p00 = {ra * cosf(t0), ya, ra * sinf(t0)};
            Vector3 p10 = {ra * cosf(t1), ya, ra * sinf(t1)};
            Vector3 p01 = {rb * cosf(t0), yb, rb * sinf(t0)};
            Vector3 p11 = {rb * cosf(t1), yb, rb * sinf(t1)};

            DrawQuad2(p00, p10, p11, p01, c);
        }
    }
}
