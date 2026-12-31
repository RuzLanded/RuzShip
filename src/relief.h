#pragma once

// The ground round the launch site in detail, worked out once on the graphics card when a world is
// entered: the hills of terrain.cpp with the gullies the rain (or an old river, or an impact) has cut into
// them, which way every spot faces, and where the woods stand.

namespace relief
{
bool Bake(int planet, float half);          // outside every drawing mode. half = half the width of the area. False = not possible here
void Unload();
int World();                                // the world it was made for, -1 = none
float Half();
float Height(float x, float z);
float Wood(float x, float z);               // share of trees, 0..1
unsigned Map();                             // xy = slope to the east and south, z = woods, w = how deep in a gully
unsigned Picture();                         // from above: colour, height
}
