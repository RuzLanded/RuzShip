#pragma once

// Aboard the space station: floating around without weight, things that drift about, four small jobs, and Pip,
// a round robin that knows its way around. No drawing in here (station_inside.cpp and station_outside.cpp do that).
//
// Everything is in metres. The middle of the node is (0, 0, 0), +y is up, -z leads to the laboratory and the
// garden, +z to the quarters, and the hatch to Starship is at the bottom. In the world -z points along the flight.

#include "config.h"
#include <string>

struct Simulation;

namespace station
{
const float METRE = 1.0f / 3.75f;       // in units of the world, at the scale the rockets are drawn in

enum Job { JOB_BOX, JOB_GARDEN, JOB_TOY, JOB_VIEW, JOBS };
enum Thing { BOX, TOY, WRENCH, TOMATO, BOOK, POUCH, MODEL, DROP, THINGS };
enum Place { TUNNEL, NODE, DOOR_LAB, LAB, CUPOLA, DOOR_GARDEN, GARDEN, DOOR_HOME, HOME, PLACES };
enum Noise { QUIET, NOISE_TALK, NOISE_DONE, NOISE_GRAB, NOISE_BUMP, NOISE_ALL };

struct Room { Vector3 lo, hi; };
extern const Room ROOMS[PLACES];
extern const Vector3 BOX_PLACE, PUMP;   // where the case belongs, and the pump of the garden
extern const char *JOB_NAME[JOBS];

struct Body
{
    Vector3 at = {0, 0, 0}, v = {0, 0, 0}, spin = {0, 0, 0};
    float r = 0.1f;
    float turn[4] = {0, 0, 0, 1};       // a quaternion: how it lies
};

struct Hands                            // what the player does right now
{
    Vector3 push = {0, 0, 0};           // -1..1: right, up, ahead
    Vector2 look = {0, 0};              // turn of the head since the last frame (rad)
    bool use = false, holds = false;    // the button went down; is down
};

struct Visit
{
    float t = 0.0f, yaw = 0.0f, pitch = 0.0f;
    Body me, thing[THINGS], pip;
    int held = -1, near_ = -1;          // in the hand; within reach
    bool done[JOBS] = {}, boxIn = false, leave = false, atHatch = false, atPump = false;
    bool home = true;                   // it is the Earth down there
    float doneT[JOBS] = {9, 9, 9, 9};   // seconds since
    float water = 0.0f, view = 0.0f;    // how far the garden and the look outside are, 0..1
    std::string say;                    // Pip
    float sayT = 0.0f, quiet = 0.0f;    // since it began; since anything was said
    int lines = 0;
    unsigned noises = 0;                // for the speakers, taken out by whoever plays them (bits of Noise)
    float bump = 0.0f;
};

void Enter(Visit &v, bool home = true);                                   // comes up through the hatch
void Step(Visit &v, const Hands &h, float dt);
int JobsDone(const Visit &v);
int Where(Vector3 at);                                  // a Place, -1 = in the wall
bool Fits(Vector3 at, float r);
Vector3 Ahead(const Visit &v);

// The way into the world. origin = the middle of the node there.
inline Vector3 ToWorld(Vector3 d) { return {-d.z, d.y, d.x}; }
void Eyes(const Visit &v, Vector3 origin, Camera3D &camera);

// station_inside.cpp
void DrawInside(const Visit &v, const Camera3D &world, float fovy);
void Panel(const Visit &v, int w, int h);              // the list of jobs, what Pip says, what the buttons do
// station_outside.cpp. origin as above; inside = leaves out the rooms the camera is in
void DrawOutside(Vector3 origin, float time, float docked, bool inside);
void Unload();
}
