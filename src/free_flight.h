#pragma once

// Free flight: the player flies the whole thing by hand, the way it is done in a space
// program game. First the stack, then Starship, from the pad to orbit and back down.
//
// Everything is one rigid body in the X/Y plane: thrust along the hull, gravity of a round
// planet, air along and across the hull, and a turn rate that only changes as fast as the
// engines, the thrusters and the flaps can push. The stability assist holds an attitude.

#include "simulation.h"

enum SasMode { SAS_HOLD, SAS_PROGRADE, SAS_RETROGRADE, SAS_UP, SAS_OFF, SAS_MODES };
const char *SasName(int mode);

const float FREE_CATCH = 2.0f;                  // sideways offset the arms still take when Starship is flown by hand
inline bool FreeMission(const Simulation &s) { return s.mission == MISSION_FREE && s.challenge == CHALLENGE_NONE; }

// Angle between the hull and the direction of travel, and of that direction itself.
float PathAngle(const Simulation &s);
float WrapAngle(float a);

// Share of the turning power to use, -1..1: what the keys ask for, or what the stability
// assist needs to hold its attitude. power = turn acceleration available, rate = fastest turn.
float SteerCommand(Simulation &s, float rotation, float omega, float path, float power, float rate);

void BeginFreeShip(Simulation &s);              // right after stage separation
void UpdateFreeShip(Simulation &s, float dt);

// L: the landing computer takes over. Returns what it is going to do, or why it cannot.
const char *HandToAutopilot(Simulation &s);
