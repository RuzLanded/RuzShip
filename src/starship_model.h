#pragma once

// The Starship upper stage model.

#include "config.h"

void DrawStarshipDetails(float y);

void DrawTileLines(float y0, float y1, float r0, float r1,
                   int seg, float a0, float a1);

void DrawTileRing(float y, float r, float a0, float a1, int seg);

void DrawStarship(float y, bool on, float heat, float flapDeploy = 0.0f);
