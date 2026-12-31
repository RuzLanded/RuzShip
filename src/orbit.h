#pragma once

// Orbital flight of Starship: insertion, work in orbit, deorbit and guided entry.
//
// Real two-body motion around a planet that is scaled down about ten times, so that an
// orbit takes ten minutes instead of ninety. The ship is described by its height, the
// ground distance flown from the pad and two speeds. On screen it stays where it was and
// the planet turns below it.

#include "simulation.h"

bool OrbitAvailable(int planet);                // the Moon has nothing to brake a returning ship
double PlanetRadius(int planet);                // for the orbit, in world units
double Circumference(int planet);
float OrbitHeight(int planet);
// The Moon of the Moon mission has its true size; the one for hops is bigger.
double PlanetRadius(const Simulation &s);
double Circumference(const Simulation &s);
float OrbitHeight(const Simulation &s);

// Ground distance to the pad, -half .. +half of the circumference; negative = still short of it.
double DownrangeOf(const Simulation &s);
float OrbitSpeed(const Simulation &s);          // total speed
float EntryTop(int planet);                     // the air begins to be felt here, for a ship coming in from an orbit
float EntryEnd(int planet);                     // and here the landing autopilot takes over

void BeginOrbitFlight(Simulation &s);           // right after stage separation
void UpdateOrbit(Simulation &s, float dt);
void OrbitAction(Simulation &s);                // T: do the next step now
// Waiting in orbit for the moment to go home, with the autopilot flying: T lets time run ahead to just before it (s.rush).
// After the deorbit burn it does the same for the fall down to the air.
bool CanSkip(const Simulation &s);
float SkipLeft(const Simulation &s);        // seconds that can be skipped
float SkipScale(const Simulation &s, float before, float dt);      // how fast time runs then: up smoothly, and down again in time

const char *OrbitPhaseName(const Simulation &s);

void OrbitApsides(const Simulation &s, double &high, double &low);     // heights, as if the engines stopped now
double PredictArrival(const Simulation &s);     // where it comes down belly first, seen from the tower
double PredictEntry(const Simulation &s);       // the same with the lift that the guidance counts on

// The way ahead with the engines off, for the map.
struct PathPoint
{
    double t, y, s;             // seconds from now (-1 = not known), height, ground distance
    bool air;                   // braked by the air from here on
};
// From any state (height, ground distance, speed up, speed along). leaveNow = after a deorbit burn
// at this moment. True if it ends on the ground; otherwise it is one time around, or a way out.
bool PredictPath(const Simulation &s, double y, double along, double up, double fast, bool leaveNow, std::vector<PathPoint> &out);

const float DOCK_ROOM = 2.75f;       // from the middle of the ship to the middle of the tanker, or of the station
const float STATION_STAY = 40.0f;    // when nobody goes aboard
inline bool StationMission(const Simulation &s) { return s.mission == MISSION_STATION && s.challenge == CHALLENGE_NONE; }

const int SATELLITES = 12;
const float SAT_INTERVAL = 2.6f;
int SatellitesOut(const Simulation &s);

// Where a satellite or the tanker is, seen from the ship's centre. Follows from the state alone.
Vector3 SatellitePosition(const Simulation &s, int i, float &age);
