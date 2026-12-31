#pragma once

// The bar at the bottom of the screen. It has the layout of the launch broadcasts: engines on
// the outside, then speed, altitude and tanks, a line drawing of the vehicle over the horizon,
// and the clock in the middle.
//
// For playing it also shows what a broadcast leaves out: throttle, percentages, the phase of
// the flight, the direction of travel and the next event. The stream view (F7) hides those.

#include "simulation.h"

int HudBar(int sw, int sh);                                     // height of the bar in pixels; it grows with the window
float HeightShown(const Simulation &s, bool booster);           // metres

// plain = exactly what a broadcast shows.
void DrawTelemetry(const Simulation &s, bool plain, int sw, int sh);

// The three screens in the cockpit, next to each other, each this big. Instead of DrawTelemetry, not as well.
void DrawCockpitScreens(const Simulation &s, int w, int h);
