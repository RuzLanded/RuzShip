#pragma once

// Three missions with rules of their own.
//
// The high-altitude test: Starship alone goes up ten kilometres on three engines, then two, then
// one, hangs there for a moment, falls on its belly, flips and lands on a concrete circle, the way
// the first prototypes did it. The static fire: all 33 engines of Super Heavy burn while the clamps
// hold it down, and the player keeps the thrust where the test plan wants it. The space telescope:
// folded up inside Starship, let go in orbit, where it opens like a flower and takes its first picture.

#include "simulation.h"

// ---------- the high-altitude test ----------
const float HOP_TOP = 1000.0f;                  // ten kilometres
void BeginHop(Simulation &s);                   // Starship on its stand, Super Heavy on the pad next door
bool HopRises(const Simulation &s);             // the engines take it up, or it hangs up there
void UpdateHop(Simulation &s, float dt);

// ---------- the static fire ----------
const float FIRE_TIME = 14.0f, FIRE_BAND = 0.07f;       // seconds; how far off the thrust may be
float FireGoal(float t);                        // the thrust the plan asks for, t seconds after ignition
void UpdateFire(Simulation &s, float dt);
int FirePoints(const Simulation &s);            // 0..100, how much of the time it was where it should be
void FireThrottle(Simulation &s, float change, float trigger, float dt);        // the player: keys and stick change it, a trigger sets it

// ---------- the space telescope ----------
const float SCOPE_FREE = 9.0f, SCOPE_OPEN = 36.0f, SCOPE_TIME = 47.0f;      // out of the hull; unfolded; the first picture has been seen
float ScopeAge(const Simulation &s);            // seconds since it left its cradle, below 0 = not yet
void UpdateScopeBay(Simulation &s, float dt);   // doors, cradle; true work is done by the clock
bool ScopeOver(const Simulation &s);
