#pragma once

// The Earth, the Moon and Mars as whole worlds in the sky, and the light out there, for the long missions.
//
// Close to the ground "down" is straight down as everywhere else. Far out it means nothing, so
// there the world the ship has left swings to one side of the picture and the one it is going to
// comes in on the other. On the way in it grows, and sinks below the ship as it does.

#include "simulation.h"
#include "renderer.h"

namespace space
{
bool On(const Simulation &s);                       // the usual sky no longer does
// The light at the camera. usual = what it would be without all this.
SceneEnv Light(const Simulation &s, const SceneEnv &usual, float cameraY);
void Draw(const Simulation &s, Vector3 camera);     // after the sky; real position of the camera
// How many seconds of a coast may pass in one picture: at most "want", and never so many that a world leaps or
// spins through the picture. pace = seconds per second in the last picture, 1 before the first.
double Pace(const Simulation &s, double want, float dt, double &pace);
void Names(const Simulation &s, const Camera3D &camera, float alpha);       // of the worlds that are only dots, over the finished picture
float SiteX(const Simulation &s);                   // where the landing site on the Moon is in the scene now
bool SiteInSight(const Simulation &s);
}