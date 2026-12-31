#pragma once

// The three special missions on the screen, see missions.h.

#include "simulation.h"

void DrawHopSite();                                 // the stand and the landing circle: part of what never moves
void DrawHopLegs(const Simulation &s);              // six small feet under the skirt; moves
void DrawFirePanel(const Simulation &s, int sw, int bottom);        // bottom = where the readouts begin
void DrawFirstLight(const Simulation &s, int sw, int sh);
