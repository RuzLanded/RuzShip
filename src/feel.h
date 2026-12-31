#pragma once

// What the rocket feels like: how hard the controller and the picture shake.
//
// The more thrust, the more shaking. A hand (and an eye) gets used to anything that stays the
// same, so a burn starts at full force and then settles, and every change of thrust comes
// through at once. On top come the air at max-Q, the heat of an entry, thrusters, knocks and
// a heartbeat in the last seconds of the countdown.

struct Ride
{
    float thrust = 0.0f;        // 0..1: throttle, and how many engines burn (ThrustFelt)
    float near = 0.0f;          // 1 = on the ground, which throws the noise back .. 0 = high up
    float air = 0.0f;           // 0..1 the air tears at the hull
    float heat = 0.0f;          // 0..1 plasma
    float jets = 0.0f;          // 0..1 thrusters
    float g = 1.0f;             // what it weighs
    float jolt = 0.0f;          // knocks: Simulation::shake
    float countdown = -1.0f;    // seconds to liftoff, negative = not counting
    bool still = true;          // paused, a menu, a replay: nothing
};

struct Feel
{
    float low = 0.0f, high = 0.0f;      // the two motors, 0..1
    float shake = 0.0f;                 // of the picture, 0..1, without the knocks
    unsigned char light[3] = {0, 0, 0}; // light bar of a PlayStation controller
};

const int SHAKE_LEVELS = 4;             // OFF, SOFT, NORMAL, STRONG
const char *ShakeName(int level);
float ShakeForce(int level);

// All 33 engines of Super Heavy = 1. One engine alone still counts for more than 1/33.
float ThrustFelt(float throttle, float engines);

Feel UpdateFeel(const Ride &r, float force, float dt);      // once a frame
void Tap(float low, float high, float seconds);             // a knock for the hands only
