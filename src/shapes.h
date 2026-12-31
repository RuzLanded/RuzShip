#pragma once

// Low-level mesh helpers: shaded quads, tubes, brushed-steel hull, heat-shield tiles.

#include "config.h"

void DrawTri2(Vector3 a, Vector3 b, Vector3 c, Color col);

void DrawQuad2(Vector3 a, Vector3 b, Vector3 c, Vector3 d, Color col);

void DrawTube(float y0, float y1, float r0, float r1, int seg,
              float a0, float a1, Color base, float rotation, float centerY);

// One quad with a colour per vertex (smooth shading), both windings.
void DrawQuadG(Vector3 a, Vector3 b, Vector3 c, Vector3 d,
               Color ca, Color cb, Color cc, Color cd);

// Brushed stainless-steel shading for one vertex:
//  soft diffuse light + sharp specular streak + cool sky rim + soot staining.
Color SteelShade(float tm, float ym, Color base, float tint,
                 float sootBottom, float sootHeight);

// Brushed stainless-steel tube with smooth per-vertex shading.
//  (sootBottom = world y where the stain is strongest, sootHeight = fade length)
void DrawSteelTube(float y0, float y1, float r0, float r1, int seg,
                   float a0, float a1, Color base, float rotation, float centerY,
                   float seed, float sootBottom = 0.0f, float sootHeight = 0.0f);

// Heat-shield tile tube. Cold = black ceramic, hot = glowing orange/white with
// per-tile flickering so it looks like tiles heating unevenly.
void DrawHotTiles(float y0, float y1, float r0, float r1, int seg,
                  float a0, float a1, float heat, float seed, float time);
