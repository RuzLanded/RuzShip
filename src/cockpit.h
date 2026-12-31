#pragma once

// The view out of the cockpit of Starship: a real cabin around the camera, with windows, three live
// screens, the crew, and a toy on a string that shows which way is down (or that there is no down).

#include "simulation.h"
#include "raylib.h"

namespace cockpit
{
void Eyes(Camera3D &camera, float shipX, float shipY, float shipPitch, float bank);      // where the head is, and where it looks
void Turn(Vector2 by, bool back, float dt);              // moves the head; back = look ahead again
void Step(const Simulation &s, float shake, float dt);   // the toy and the heads of the crew; once per frame
void Screens(const Simulation &s);                       // before the scene: draws what is on them
void Draw(const Simulation &s, const Camera3D &camera, float shake);         // over the finished scene, before EndScene
void Unload();
}
