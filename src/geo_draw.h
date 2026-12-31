#pragma once

// Include LAST in a scenery .cpp file: routes the raylib shape calls in that file
// to the geometry buffers in geo.h.

#include "geo.h"

#define DrawCube geo::Cube
#define DrawCylinder geo::Cylinder
#define DrawCylinderEx geo::CylinderEx
#define DrawSphere geo::Sphere
#define DrawSphereEx geo::SphereEx
