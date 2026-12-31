#pragma once

// The third dimension of the flight.
//
// Both vehicles are flown in one upright plane: up, and along the way to the sea. This is everything
// across it. Each of them has a place and a speed beside that plane, its nose can lean out of it, and
// the hull can bank. The forces are the same ones: thrust along the hull, the air on its side
// (aero::On, for a body that is as round as these two the same in every plane), the lift of the belly
// tilted over in a bank, and the part of the wind that blows across.
//
// Nothing of this happens as long as nothing pushes: no crosswind, no dogleg, no input.

#include "simulation.h"

// How hard the wind pushes across, as WindAccel() does along (m/s2), and how fast it is (units/s).
float CrossPush(const Simulation &s, float y);
float CrossWind(const Simulation &s, float y);

void UpdateSideways(Simulation &s, float dt);

// Crosswind and dogleg of the flight that is about to begin. A challenge always has the same ones, so
// that ghosts, races and the flight of the day stay fair; other flights differ from one to the next.
void SetCourse(Simulation &s);