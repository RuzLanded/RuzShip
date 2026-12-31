#pragma once

// Atmosphere effects: speed streaks, Max-Q vapour, exhaust on the ground.

#include "approach.h"
#include "config.h"

// Air streaks that rush past the camera when moving fast in thick air.
void DrawSpeedStreaks(float phase, float speed, float altitude, float cx);

// Max-Q condensation around the ship whose base is at (x, y).
void DrawMaxQ(const ShipPlace &at, float y, float amount, float time);

void DrawTrenchFire(float amount, float time);      // exhaust leaving both ends of the flame trench
void DrawPlumeGroundWash(float x, float groundY, float altitude, float thr, float radius, float z = 0.0f);
