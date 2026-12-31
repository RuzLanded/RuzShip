#pragma once

// What shows the player of a free flight how to land Starship: marks in the world (the way down, where it
// ends, the line above the arms), one short order above the attitude ball, a small side view with the
// height where the ship would stop if it flipped now, and how much thrust it takes to stop in time.
//
// All of it reads the look ahead of landing_help.h, so it is right with the landing help and without.

#include "simulation.h"

namespace guide
{
bool Landing(const Simulation &s);          // on the way down, close enough for all this to mean something
void Marks(const Simulation &s, const Camera3D &cam, float originY, float now, int sw, int sh, int bottom);       // where things are in the world, over the picture
void Order(const Simulation &s, int cx, int cy);                               // the line above the ball
void SideView(const Simulation &s, int right, int top);                        // to the left of this
int SideViewWidth();
// The same from above: tower, arms and where it is beside them, up is away from the viewer. For Super Heavy too.
void TopView(const Simulation &s, bool booster, int right, int top);
int TopViewWidth();
int ViewHeight();
}
