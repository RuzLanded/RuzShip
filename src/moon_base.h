#pragma once

// What there is to see on the Moon: landing legs, the lift, the flag, instruments, dust, people.

#include "simulation.h"

float LegsOut(const Simulation &s);                 // 0 = folded away, 1 = down
void DrawLeg(float angle, float out);               // one of the four, from the lower end of the hull
// Both inside geo::BeginFrame.
void DrawMoonGear(const Simulation &s, float roll);                       // on Starship itself: legs, hatch, lift
void DrawMoonBase(const Simulation &s, float now, Vector3 eye);           // on the ground
void DrawMoonDust(const Simulation &s);                                   // with the smoke
bool MoonwalkCamera(Camera3D &camera, const Simulation &s);               // among them; false = nothing to see there now