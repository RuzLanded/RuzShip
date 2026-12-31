#pragma once

// What makes the big moments hit: the picture jumps, tilts and springs back, time stands still
// for a blink or slows down, and a shock ring runs through the air. Only for the eyes: the
// flight itself knows nothing of it.

#include "raylib.h"

struct Punch
{
    bool on = true;                     // the player can switch it off
    float zoom = 0.0f, zoomV = 0.0f;    // springs: field of view, camera tilt, drop of the camera
    float tilt = 0.0f, tiltV = 0.0f;
    float drop = 0.0f, dropV = 0.0f;
    float swing = 0.0f, swingV = 0.0f;  // follows the hull as it swings, a little late
    float freeze = 0.0f;                // real seconds that time still stands
    float slow = 1.0f, slowT = 0.0f, slowFor = 1.0f;     // slow motion: how slow, seconds left, out of
    float flash = 0.0f;                 // light of an ignition
    Vector3 ringAt = {0, 0, 0};
    float ringT = 99.0f, ringPower = 0.0f;
};

void Hit(Punch &p, float power, float side = 1.0f);          // side: which way the picture tips
void SlowDown(Punch &p, float rate, float seconds);
void Ring(Punch &p, Vector3 at, float power);
void Calm(Punch &p);                                         // a cut, a reset: nothing carries over

float PunchTime(Punch &p, float dt);                         // once a frame: how fast time goes, 0..1
void UpdatePunch(Punch &p, float dt, float hull, float g);   // hull = angle it swings at, g = what it feels
void PunchCamera(const Punch &p, Camera3D &camera);
Vector4 PunchRing(const Punch &p, const Camera3D &camera, float originY, float aspect);      // for render::Shock
