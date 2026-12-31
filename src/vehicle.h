#pragma once

// What a rocket is built from. In the classic flights it is always the same one, and every number here is 1:
// then all of this gives exactly what the plain formulas give. A space program (program.h) builds its own:
// stronger engines, longer tanks, a heavier hull, cargo. Mass and thrust go into the same equations as before.

struct Simulation;

struct Vehicle
{
    bool own = false;                           // built in the assembly hall
    float thrustB = 1.0f, thrustS = 1.0f;       // of the engines, Super Heavy and Starship
    float ispB = 1.0f, ispS = 1.0f;             // how far they get with a tonne of propellant
    float tankB = 1.0f, tankS = 1.0f;           // propellant
    float dryB = 1.0f, dryS = 1.0f;             // everything else
    float cargo = 0.0f;                         // t, in the hold
    float heat = 1.0f;                          // how much of the heat gets through the tiles
};

const float SHIP_FULL_T = 440.0f, SHIP_EMPTY = 1.0f / 1.5f;     // t with full tanks in the equations, and the share that is left when they are empty

float CargoLeft(const Simulation &s);                   // t: what has not been put into orbit yet
float ShipWeight(const Simulation &s, float fuel);      // mass of Starship, 1 = the usual one with as much in its tanks
float ShipMaxAccel(const Simulation &s, float fuel);
float ShipKg(const Simulation &s);                      // for the air
float ShipBurn(const Simulation &s);                    // how fast the gauge falls, 1 = as usual
float BoosterWeight(const Simulation &s);
float BoosterPower(const Simulation &s);                // what the landing engines can do
float BoosterBurn(const Simulation &s);
float StagingFuel(const Simulation &s);                 // % of propellant at which Super Heavy lets go

// The rocket equation: how much speed Starship still has in its tanks (units/s; one unit is ten metres).
float ShipDeltaV(const Simulation &s, float from, float to = 0.0f);