#pragma once

// The mission to Mars: burn out of Earth orbit, half a year round the Sun, straight into the air of
// Mars, belly flop, and down on legs next to the base (see mars_base.h).
//
// The two worlds are as small as all the others here, but they are as far from the Sun as the real
// ones and move as fast, so the trip takes as long as the real one: about two hundred days. As on
// the way to the Moon only one body pulls at a time: the Earth, the Sun, and then Mars.

#include "simulation.h"
#include "moon.h"

const double MARS_RADIUS = 33900.0;
const double EARTH_ORBIT = 1.496e10, MARS_ORBIT = 2.279e10;     // from the Sun

enum Realm { REALM_EARTH, REALM_SUN, REALM_MARS };

inline bool MarsFlight(const Simulation &s) { return s.orbit > ORB_HOMEBOUND; }     // between the refuelling and the entry
inline bool OnMars(const Simulation &s) { return MarsMission(s) && s.marsLanded; }
// Everything that is about the scenery on Mars: the ship has left the Earth for good.
inline bool MarsScene(const Simulation &s) { return MarsMission(s) && s.realm != REALM_EARTH; }

void BeginMarsFlight(Simulation &s);        // refuelled, in orbit round the Earth
void UpdateMarsFlight(Simulation &s, float dt);
void MarsAction(Simulation &s);             // T

// What CanRush, ToNextEvent and Rush in moon.h come down to on this mission.
bool MarsCanRush(const Simulation &s);
double MarsNextEvent(const Simulation &s);
double MarsRush(Simulation &s, double want);
double MarsPace(const Simulation &s);       // seconds of flight per second while time runs ahead

const char *MarsPhaseName(const Simulation &s);
const char *MarsNextName(const Simulation &s);

inline const char *NextName(const Simulation &s) { return MarsFlight(s) ? MarsNextName(s) : MoonNextName(s); }     // on either mission

double MarsShipAngle(const Simulation &s);          // as ShipAngle
enum World { WORLD_EARTH, WORLD_SUN, WORLD_MARS };
Heavenly SeeWorld(const Simulation &s, World w);    // as SeeEarth
int CruiseDay(const Simulation &s);                 // days since the burn, 0 = has not left yet
const char *CruiseLog(const Simulation &s);         // what is going on on board, "" = nothing worth telling
float LegsOutMars(const Simulation &s);             // 0 folded, 1 out

struct SunPoint { double t, x, y; };                // seconds from now, position from the Sun
SunPoint WorldPlace(const Simulation &s, World w, double later);
void MarsPath(const Simulation &s, std::vector<SunPoint> &out);         // the way ahead, as far as Mars
void MarsTrail(const Simulation &s, std::vector<SunPoint> &out);        // the way flown so far round the Sun; empty when it is not there