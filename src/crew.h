#pragma once

// The people of Starbase. On a normal day they weld, hammer, sweep, carry steel and drink
// coffee; when the countdown starts they drop everything and run for the shelters.

#include "config.h"

struct CrewScene
{
    int planet = 2;             // space suits where the air is no good
    float time = 0.0f;          // scene clock
    float alarm = -1.0f;        // seconds since the countdown began, below 0 = a normal working day
    float cheer = -1.0f;        // seconds since something was caught
    float party = -1.0f;        // seconds since both were caught
    float blast = -1.0f;        // seconds since something blew up
    Vector3 eye = {0, 0, 0};    // the camera (real position): people far away are drawn simpler
};

void CrewCamera(Camera3D &camera, float alarm);     // among them while they run
void DrawCrewProps();                       // shelters, crates, tools: what never moves
void DrawCrew(const CrewScene &s);          // inside geo::BeginFrame
float AlarmStart(const CrewScene &s);       // scene time at which everybody stopped working

// ---------- on the Moon ----------
// Two of them ride the lift down, plant a flag, set up instruments and hop about until they are
// called back. at = under the middle of the ship, on the ground; since = seconds since the landing;
// called = when they were told to come back, on the same clock (below 0 = not yet).
const Vector3 MOON_LIFT = {-1.02f, 0.0f, 1.36f}, MOON_FLAG = {-4.4f, 0.0f, 7.4f}, MOON_GEAR = {-1.9f, 0.0f, 8.3f};
const float HATCH_Y = 7.55f;                // above the engine end of the hull
float MoonLiftAt(float since, float called);        // 0 = on the ground, 1 = up at the hatch
void DrawMoonCrew(Vector3 at, float since, float called, float gone, float time, Vector3 eye, bool mars = false);      // gone = seconds since liftoff

// ---------- on Mars ----------
// Those who live there already, more with every landing. since = seconds since the ship came down, below 0 = it has not.
void DrawMarsPeople(int level, float since, float time, Vector3 eye);
