#pragma once

// The air round a hull, made visible: threads of smoke, the shock wave, the pressure on the skin.
//
//   - The threads follow a flow field: sources along the hull where its cross-section changes and the
//     potential flow round a cylinder for the part of the wind that comes from the side (slender-body
//     theory), and behind the hull a slow, restless wake with its two vortices.
//   - The shock wave has the shape F. S. Billig measured on spheres and cylinders (1967): a hyperbola that
//     stands closer to the hull the faster the air comes, and leans back to the Mach angle far out.
//   - The pressure on the skin: from the speed along it below Mach 1, Newton's sine-squared law above.
// Only for the eye. The forces come from aero.h.

#include "aero.h"
#include "raylib.h"

namespace airflow
{
const float SKIN = 1.06f;               // radius of both hulls in the world (units)

struct Body
{
    aero::Hull hull = aero::SHIP;
    Vector3 base = {0, 0, 0};           // the middle of the engine end
    Vector2 nose = {0, 1};              // from there to the nose, length 1
    Vector2 wind = {0, -1};             // which way the air moves past it, length 1
    float mach = 0.0f;
};
float Length(aero::Hull h);             // in the world (units)
float Radius(aero::Hull h, float s);    // s from the engine end
float PerMetre(aero::Hull h);           // units in the world for a metre of the real thing

const int LINES = 84, POINTS = 110;
struct Threads
{
    int lines = 0, count[LINES] = {};
    Vector3 at[LINES][POINTS];
    float speed[LINES][POINTS], age[LINES][POINTS];     // 1 = the speed of the free air; how long the air took to get here
};
// rows threads above each other, deep of them behind each other. aside, before, behind: how far round the hull they reach.
void Trace(Threads &t, const Body &b, int rows, int deep, float aside, float before, float behind, float time);
void DrawThreads(const Threads &t, Vector3 eye, float width, float time, float strength);
void DrawShock(const Body &b, Vector3 eye, float strength, float aside);
float Pressure(const Body &b, Vector3 at, Vector3 out);         // coefficient on the skin; out = away from the hull
}
