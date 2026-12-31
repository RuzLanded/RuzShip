#ifndef AFTERFIRE_H
#define AFTERFIRE_H

// What engines do when they are switched off or on: none of them is perfect. The last propellant in the
// pipes burns on as a lazy orange flame, licks round the skirt, pops once or twice and dies, every bell
// a little different. Up in the vacuum it only puffs out. After a catch a small fire can go on for a while.

#include "particles.h"
#include "raylib.h"
#include <vector>

namespace afterfire
{
struct Stage
{
    bool there = false, caught = false;
    unsigned long long lit = 0;         // the engines that burn, one bit each
    Vector3 nozzle = {0, 0, 0}, axis = {0, -1, 0};      // the engine end, and where the gas goes, in the world
    float roll = 0.0f, heading = 0.0f;
    Vector3 going = {0, 0, 0};          // how it moves
    float air = 1.0f;                   // how thick that is: 1 = at the ground
    unsigned seed = 0;
};
// cut: the picture jumped, forget everything. pops gets how loud each vehicle popped just now, 0 = not.
void Update(const Stage (&s)[2], float dt, bool cut, std::vector<Particle> &particles, float (&pops)[2]);
void Draw(const Stage (&s)[2], float time);        // between BeginMode3D and FlushGlow
}

#endif