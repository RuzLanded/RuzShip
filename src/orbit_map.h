#pragma once

// The orbit map: the planet as a ball, the path of Starship around it, highest and lowest
// point, Super Heavy, the tower and the place where it comes down.
//
// There is a small one in the corner of the screen, always seen from the side and always
// showing the whole path, and a big one (M) that can be turned and zoomed. The flight goes
// on behind the big one, so Starship can be flown from it.

#include "simulation.h"

namespace orbitmap
{
struct Hand                      // what the player does to the big map this frame
{
    Vector2 turn = {0, 0};       // rad, right and up
    float zoom = 0.0f;           // notches, > 0 = closer
    bool reset = false;
    Vector2 pointer = {-1, -1};  // reads off the path where it points; below zero = there is none
};

// Numbers that go with the picture. Times in seconds, below zero = there is none.
struct Facts
{
    float high = 0.0f;           // highest point ahead (height)
    float toHigh = -1.0f, toLow = -1.0f, period = -1.0f;
    float miss = 0.0f;           // where it comes down, seen from the tower
};

void Prepare();                  // builds its shader: while loading, or the flight stands still for a moment when the map first shows
void Reset();                    // new flight, or a jump in a recording: starts afresh and closes the big map
void Open(bool on);
bool IsOpen();
bool Covers();                   // the big map hides everything behind it

bool Worthwhile(const Simulation &s);      // is there a path to show?
bool Wide();                               // it shows the Earth and the Moon and the way between them

void Update(const Simulation &s, const Hand &hand, float dt);
void DrawSmall(const Simulation &s, Rectangle area);
void DrawBig(const Simulation &s, int sw, int sh, int below);       // below = room taken by instruments at the bottom
const Facts &Now();
void KeepClear(Rectangle r);      // names of the big map stay out of here in the next picture

void Unload();
}
