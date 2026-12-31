#pragma once

// The best run in the picture: see-through, and gone when the two are in the same place.

#include "ghost.h"
#include "vehicle_models.h"

void DrawGhosts(const VehicleModels &models, const Simulation &s, float originY, float now);    // inside the 3D pass, after everything solid
void DrawGhostNames(const Simulation &s, const Camera3D &cam, float originY, int watching, int sw, int sh, int bottom);
// Over the finished picture. watching = what the camera follows (0 both, 1 Super Heavy, 2 Starship), bottom = where the readouts begin.
