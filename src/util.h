#pragma once

// Small math helpers, thrust, the suicide-burn controller and a custom 3D camera mode.

#include "config.h"

float ClampF(float x, float a, float b);

float SmoothAlpha(float speed, float dt);

float LerpF(float a, float b, float t);

float Smooth01(float p);

// The landing challenges: 1 = full thrust, -1 = none, 0 = as much as keeps the speed, and everything in between.
float HandThrust(float key, float hold);

float RandF(float a, float b);

Vector3 VAdd(Vector3 a, Vector3 b);

Vector3 VLerp(Vector3 a, Vector3 b, float t);

Vector3 RotatePoint(Vector3 p, float centerY, float angle);

// BeginMode3D with our own near/far planes. raylib's default near plane (0.01)
// causes heavy z-fighting on the hull details; near = 1.0 fixes it.
void BeginMode3DEx(Camera3D cam, float nearP, float farP);
void ShiftPicture(float x, float y);        // moves everything drawn that way, in halves of the picture (see upscale_shaders.cpp)

float ShipMaxAccel(float fuel);

// Suicide-burn controller. Returns throttle 0..1.
// Waits until a constant-deceleration burn is needed, then tracks it
// and eases into a soft touchdown near targetY.

Color LerpColor(Color a, Color b, float t);

float Hash01(unsigned int n);

// The clock everything in the scene moves by: flags, flames, people, water. Stands still
// in photo mode. Readouts and menus use GetTime().
double SceneTime();
void AdvanceSceneTime(float dt);
