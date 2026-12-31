#pragma once

// Aerodynamics in flight, for the eye (F3): the forces as arrows, smoke round the hull, and the numbers.

#include "aero.h"
#include "raylib.h"

namespace aeroview
{
const Color DRAG = {255, 104, 88, 255}, LIFT = {104, 176, 255, 255}, PUSH = {255, 182, 76, 255}, WEIGHT = {206, 212, 220, 255}, PATH = {128, 226, 156, 255};

// Shared with the wind tunnel.
void Arrow(Vector2 from, Vector2 to, float width, Color c, const char *label, bool leftward = false);
void Marker(Vector2 at, bool pressure, const char *label);                                      // centre of mass, or of pressure
const char *Force(float newton);
float Steady(aero::Hull h, int planet, float g, float mass, float y, float alpha, float fore, float aft);        // the speed at which drag carries the weight
void AngleChart(Rectangle r, aero::Hull h, float mach, float fore, float aft, float alpha);     // drag and lift over the angle to the air
void MachChart(Rectangle r, aero::Hull h, float alpha, float fore, float aft, float mach);      // drag over the Mach number

// Inside the 3D scene.
void Smoke(const Simulation &s, bool ship, float originY, Vector3 eye, float time);
// Over the picture.
void Arrows(const Simulation &s, bool ship, float originY, const Camera3D &camera);
void Panel(const Simulation &s, bool ship, int sw);
void JetPanel(const Simulation &s, bool ship, int x, int y);       // the gas behind the engines, and the equations it follows
}
