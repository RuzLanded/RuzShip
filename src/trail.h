#pragma once

// What the engines leave behind in the sky: a column of smoke that stands over the site for
// minutes and is slowly blown apart, a contrail where the air is damp and cold, and far up,
// where there is next to no air, a huge glowing bell that spreads out behind the flame.
//
// Every puff remembers when it was made, in mission time. A replay therefore needs nothing
// extra: it shows the puffs that existed at that moment of the flight.

#include "simulation.h"

namespace trail
{
void Clear();                                        // a new flight
void After(float t);                                 // forgets what was made after this moment
void Feed(const Simulation &s);                      // after every step of the simulation
// lit = how much the sun lights up what is high above a dark ground, 0..1
void Draw(const Simulation &s, Vector3 eye, float lit, float fade);
int Count();
}
