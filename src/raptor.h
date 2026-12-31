#pragma once

// Raptor engines and exhaust plumes (nozzles, layered flames, Mach diamonds, merged cluster plume).

#include "config.h"

// Real Super Heavy engine layout: 3 centre + 10 inner ring + 20 outer ring = 33 Raptors.
const int BOOSTER_ENGINES = 33;

void BoosterEngine(int i, float &x, float &z, float &r);

void DrawPart(Vector3 a, Vector3 b, float radiusA, float radiusB, Color color);

void DrawEngine(Vector3 p, float radius, bool active, float flameLength, float seed);

// Where the bell of an engine ends in the world, and how wide it is. axis = where the gas goes, heading = of the plane it flies in.
Vector3 BellAt(Vector3 nozzle, Vector3 axis, int engine, bool booster, float roll, float heading, float &radius, float out = 0.0f);

// What the gas comes out into.
struct Outside
{
    float press = 101325.0f;                // of the air (Pa)
    float oxygen = 1.0f;                    // share of the oxygen there is at sea level on Earth: the hot gas burns on in it
    float ram = 0.0f;                       // push of the wind straight into the engines (Pa)
};
// Exhaust of a whole cluster, after nozzle.h. nozzle = world position of the engine exits,
// axis = direction the gas leaves, room = free distance to the ground.
// lit = the engines that burn, one bit each.
void DrawBoosterExhaust(Vector3 nozzle, Vector3 axis, float thr, const Outside &air, float engines, unsigned long long lit, float room);
void DrawShipExhaust(Vector3 nozzle, Vector3 axis, float thr, const Outside &air, float engines, float room, float roll, float heading = 0.0f);
void DrawLastJet(Vector3 bell, Vector3 axis, float radius, float strength, const Outside &air, float seed);     // of an engine that has just been cut

// The lander's own landing engines, in four groups of three around the hull.
const int LANDER_THRUSTERS = 12;
const float LANDER_THRUSTER_Y = 6.66f;                  // above the engine end of the hull
float LanderThruster(int i);                            // angle around the hull
void DrawLanderExhaust(float x, float baseY, float pitch, float thr, float ground);
