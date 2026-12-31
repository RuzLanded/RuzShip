#pragma once

// The working day of Starbase. The next ship leaves its Mega Bay on a transporter, the arms of pad 1
// lift it onto the booster there, it is filled, emptied and brought back. A crane stacks rings, tankers
// bring propellant, and on the test site a ship fires its engines now and then.
//
// When a countdown starts everything is brought to where it is safe, and then it waits until the flight
// is over: the roads are shut, no engine is tested, nothing hangs on a hook. This file only knows where
// things are; starbase_work.cpp draws them.

#include "config.h"
#include "mechazilla.h"

namespace ops
{
enum Place { ROLLOUT, PAD, BAYS, YARD, TANKS, TEST, PLACES };       // what the tour shows

enum Step       // of the ship that rolls out
{
    INSIDE, DOOR_UP, DRIVE_OUT, INSPECT, ARMS_DOWN, GRIP, LIFT, SWING_IN, SET_DOWN, LET_GO, FILL,
    EMPTY, TAKE, RAISE, SWING_OUT, LOWER, RELEASE, ARMS_UP, DRIVE_BACK, STEPS
};

struct Pose { Vector3 pos = {0, 0, 0}; float yaw = 0.0f; };         // yaw in degrees, as rlRotatef about y turns; the front looks along +x

// The test site west of the highway.
const float TEST_X = -100.0f, TEST_Z = 4.0f, TEST_DECK = GROUND_Y + 4.3f;

// The crane in the yard and the two stacks it works on.
const Vector2 CRANE_AT = {16.0f, -67.5f};
const float CRANE_BOOM = 27.0f, CRANE_ANGLE = 1.18f, CRANE_A = 75.0f, CRANE_B = 200.0f;        // degrees
const float RING_H = 1.29f;                                         // three rings welded together
const Vector2 CLOCK = {-12.0f, 26.0f};                              // the countdown clock, next to the stands
Vector2 CraneSpot(float yaw);                                       // under its hook

struct Day
{
    Step step = INSIDE;
    Pose mover, ship;               // the transporter and what it brings
    bool held = false;              // the ship hangs in the arms
    bool stacked = false;           // it stands on the booster at pad 1
    float door[2] = {1.0f, 0.0f};   // of the Mega Bays: 0 shut, 1 open
    MechaState arms;                // at pad 1
    float fill = 0.0f;              // propellant in the stack there, 0..1
    float speed = 0.0f;             // of the transporter
    int waits = 0;                  // it stands because of 1 the crane, 2 a tanker, 3 the door

    float craneYaw = CRANE_A, hook = 10.0f;     // degrees; height of the hook above the ground
    bool craneLoad = false;
    int rings[2] = {3, 1};          // at A and at B

    bool tanker = false;            // one is on its way or unloading
    Pose truck;
    float hose = 0.0f;              // 1 = connected

    float gate[3] = {0.0f, 1.0f, 1.0f};         // barriers: to the cross road, to the pads, on the beach road; 1 = up
    float burn = 0.0f, sinceBurn = 99.0f, frost = 0.0f;         // test site: thrust, seconds since it went out, cold tanks
    float water = 0.0f;             // it floods the test stand
    float burnT = 0.0f, burnLen = 0.0f;             // seconds since ignition; how long the last test lasted

    float bridge = 0.0f;            // clock of the bridge cranes in the bays
    float lift = 0.0f;              // and of the work platforms
    bool closed = false;            // a countdown or a flight
    bool twoTowers = false;         // pad 1 belongs to the flights
};

void Update(float dt, float alarm, bool twoTowers);     // once a frame; alarm = seconds since the countdown began, below 0 = a working day
const Day &Now();
void Restart(unsigned tests = 0);                       // begins the day again

// What the player can order. False: not now.
bool Do(Place p);
bool Camera(Camera3D &c, Place p, float t);
const char *Name(Place p);
const char *Doing(Place p);             // what happens there right now
const char *Order(Place p);             // what a press of the button does, "" = nothing

float Length(int road);                 // 0 rollout, 1 tanker, 2 forklift
Pose OnRoad(int road, float s);
}
