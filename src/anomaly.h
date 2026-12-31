#pragma once

// Random in-flight failures of Super Heavy, and the offshore divert that follows
// the serious ones: no catch, a splashdown in the sea instead.

#include "simulation.h"

enum Anomaly
{
    ANOM_NONE,
    ANOM_ASCENT_ENGINE,     // engines out on the way up: the rest carry on
    ANOM_FUEL_LEAK,
    ANOM_BOOSTBACK_RELIGHT, // some of the ten middle engines do not light
    ANOM_LANDING_RELIGHT,   // the landing engines fail their check before ignition
    ANOM_LANDING_ENGINE,    // a centre engine does not light, or quits later on: a middle one stands in, still good for a catch
    ANOM_GRID_FINS,         // jammed
    ANOM_ENGINE_FIRE,       // may end in a breakup
    ANOM_GUIDANCE,          // bad position data: lands well off the spot
    ANOM_TOWER,             // the booster is fine, the tower is not
    ANOM_COUNT
};

// Starship's own failures. The first two mean a splashdown, bad ones a breakup on the way in.
enum ShipAnomaly
{
    SHIP_ANOM_NONE,
    SHIP_ANOM_TILES,        // heat shield tiles lost: the structure burns through
    SHIP_ANOM_FLAP,         // a flap burns: poor control
    SHIP_ANOM_RELIGHT,      // one landing engine does not answer: two have to do
    SHIP_ANOM_ENGINE,       // an engine out on the way up: a longer burn, still good for a catch
    SHIP_ANOM_DOOR,         // payload door jams in orbit: the satellites stay on board
    SHIP_ANOM_COUNT
};

const char *ShipAnomalyName(int a);
bool ShipAnomalyDiverts(int a);
void SetShipAnomaly(Simulation &s, int a, float severity);
void UpdateShipAnomaly(Simulation &s, float dt);
void DivertShip(Simulation &s);

enum AnomalyMode { ANOMALIES_OFF, ANOMALIES_RANDOM, ANOMALIES_ALWAYS, ANOMALY_MODES };

const char *AnomalyModeName(int mode);
const char *AnomalyName(int a);          // short, for the call-outs
bool AnomalyDiverts(int a);
const char *LandingName(int plan);
bool CatchForced(const Simulation &s);   // the divert is overridden
bool SeaPlanned(const Simulation &s);
bool ArmsJammed(const Simulation &s);    // forced to a tower that cannot close its arms

// Decides at the start of a flight what will go wrong, if anything. The same seed
// always gives the same flight.
void PlanAnomaly(Simulation &s, unsigned seed);
float ShipRisk(int tiles = 0);                  // chances of a failure when they come at random. tiles, crew = levels of the
float BoosterRisk(int flights, int crew = 0);   // heat shield shop and the turnaround crew (upgrades.h)
void SetAnomaly(Simulation &s, int a, float severity);   // severity 0..1

void UpdateAnomaly(Simulation &s, float dt);
void Divert(Simulation &s);

void KillEngines(Simulation &s, int first, int last, int count);     // some of these, picked by the seed
int DeadEngines(const Simulation &s, int among);   // failed ones within the first n