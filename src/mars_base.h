#pragma once

// The base on Mars. It starts as a few machines in the sand, and every Starship that lands there
// brings one more piece of it, for good. How many have landed is kept in mars.txt.
//
// Which of it stands during a flight is in Simulation::marsBase, and what happens after the landing
// follows from the clock alone, so replays just work.

#include "simulation.h"
#include "renderer.h"
#include "starbase.h"

const int MARS_PIECES = 12;                 // after these every landing adds a house to the town
const float MARS_LATER = 44.0f, MARS_DONE = 57.0f;     // seconds after the landing: a month goes by, and the new piece has been looked at

void LoadMarsBase(bool onDisk);             // false: test pictures, nothing is read or written
int MarsLandings();
void CountMarsLanding();
const char *MarsPiece(int landing);         // what the landing with this number (from 1) has brought
const char *MarsPieceStory(int landing);
int MarsPeople(int landings);
float SinceMars(const Simulation &s);       // seconds since the landing, below 0 = has not landed

void DrawMarsSite(int level);               // what never moves: inside geo::BeginStatic
void DrawMarsLife(const Simulation &s, float now, Vector3 eye);         // the rest: inside geo::BeginFrame
void DrawCruiseWings(const Simulation &s, float roll);                  // solar wings on the ship, on the way round the Sun
void DrawMarsLights(const Simulation &s, float night, float fade, float now);       // halos, with the glow
void MarsLamps(const Simulation &s, float night, std::vector<PointLight> &lights);
void DrawMarsDust(const Simulation &s);     // with the smoke
const std::vector<ParkedRocket> &MarsShips(int level);      // those that came before
bool MarsCamera(Camera3D &camera, const Simulation &s);     // among the people, then at the new piece; false = nothing to see there now
void DrawMarsLater(const Simulation &s, int sw, int sh);    // the month that goes by, over the picture