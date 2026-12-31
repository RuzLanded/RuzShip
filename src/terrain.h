#pragma once

// Ground around the launch site: a heightfield per planet, flat near the pad.

#include "config.h"
#include "renderer.h"

void ReadyTerrain(int planet);              // before the frame: works the ground out when the planet changes
void DrawTerrain(int planet, float fade);
void DrawSea(const SeaLook &look, float fade);   // after the terrain, only on worlds with water
void DrawMoonGround(float siteX, float underX, float radius, float fade);    // the landing site of the Moon mission
float MoonGroundHeight(float x, float z);        // from the site
void UnloadTerrain();
float TerrainHeight(int planet, float x, float z);
