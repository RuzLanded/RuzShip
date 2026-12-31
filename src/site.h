#pragma once

// Where everything stands on the launch site, and the painted ground it stands on:
// roads, slabs and gravel are drawn by the terrain shader from a distance map.

#include "config.h"

namespace site
{
// The second pad (its rocket stands at x, z; the tower 7 units behind it).
const float PAD1_X = -64.0f, PAD1_Z = -24.0f;
const float PAD1_DECK = 2.1f;                   // height of its launch mount

const float HIGHWAY_X = -84.0f, BEACH_ROAD_Z = 34.0f, CROSS_Z = -44.0f;

// Square covered by the maps (also in WORLD_FS).
const float MAP_X = -112.0f, MAP_Z = -150.0f, MAP_SIZE = 208.0f;

enum Layer { SLAB = 0, ASPHALT, GRAVEL, GRIME, LAYERS };
float Inside(Layer layer, float x, float z);    // distance to the edge, positive inside
bool Built(float x, float z, float margin);     // on the site, a road or a slab: nothing grows here

struct Light { Vector3 pos; Color col; float power; };      // pos.y above the ground
const std::vector<Light> &Lights();

unsigned GroundMap();       // textures, made on first use
unsigned LightMap();
void Unload();
}