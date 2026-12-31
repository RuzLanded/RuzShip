#pragma once

// Behind and beside the main menu: a slow film of the rocket on the pad, and a small moving
// drawing for every line that says what waits behind it.

#include "raylib.h"

namespace title
{
// The camera at this time since the menu opened. Returns how dark the picture is: it dips at every cut.
float Film(Camera3D &camera, float t);

enum Sketch
{
    NONE, RESUME, CAREER, MISSIONS, HOP, STARLINK, TANKER, MOON, MARS, FREE, GAMES, LEVEL, BOOSTER, SHIP, TUNNEL, SETUP, HANGAR, CONTROLS, BASE, STATION, SCOPE, TEST, FIRE, RACE
};
// t = seconds since it was chosen: the lines draw themselves. k = size of a pixel, 1 in a small window.
void Draw(Sketch what, Rectangle box, float t, float k, float alpha);
}