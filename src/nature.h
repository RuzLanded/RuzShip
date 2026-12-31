#pragma once

// What stands on the ground in large numbers: forests on the worlds where something grows, boulders on
// the others. Every tree is the same few triangles drawn many times over; further away there are fewer of
// them with less detail, and far out only the painted woods of the ground are left.

#include "config.h"

namespace nature
{
void Ready(int planet);             // before the frame, after ReadyTerrain()
void Draw(int planet, float fade, bool all = false);     // solid scenery, in any pass. all = without looking at the camera (the shadow map that is kept)
void Grass(int planet, float fade);  // the meadow around a camera that is close to the ground; after Draw(), in the picture itself only
void Stone(Vector3 at, float r, Color low, Color high, unsigned seed);   // a single one, for the scenery
int Drawn();                        // in the last picture
void Unload();
}
