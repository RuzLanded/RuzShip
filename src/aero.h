#pragma once

// Aerodynamics: the air of each planet, and what it does to the three hulls.
//
// Everything in here is calculated in SI units with the real size and mass of the vehicles.
//   - The air: hydrostatic balance dp/dh = -p g M / (R T) through layers of given temperature. For
//     the Earth these are the layers of the ISA standard atmosphere. The planets of the game are
//     smaller than the real ones, so their air is squeezed as well: AIR_SQUEEZE times lower.
//   - The hulls: Jorgensen's method for slender bodies from nose first to tail first (NASA TR R-474):
//     potential flow plus crossflow drag, with fins and flaps on top. That gives the force along the
//     hull, the force across it, and where it acts.
//   - Heat: Sutton and Graves for the flow at the stagnation point, Stefan-Boltzmann for the
//     temperature at which the hull radiates it away again.
// In the world 1 unit is 10 m and speeds are 10 m/s. Accelerations count in m/s2, so that speeds
// change ten times faster than in reality: a flight takes minutes, but the balance of all forces is right.

#include "simulation.h"

namespace aero
{
const float AIR_SQUEEZE = 2.4f;
const float RHO0 = 1.225f;                  // kg/m3 at sea level on Earth
const float CALIBRE = 9.0f, SECTION = 63.62f;       // diameter (m), and the area all coefficients refer to (m2)

struct Air { float temp, press, rho, sound; };      // K, Pa, kg/m3, m/s
Air At(int planet, float y);                // y: height in units
float Rho(int planet, float y);             // density, the Earth at sea level = 1
float HeightOf(int planet, float rho);      // where the air is this thin

enum Hull { STACK, BOOSTER, SHIP };
struct Body
{
    float length, volume, side, middle;     // m, m3; area seen from the side (m2) and its centre, from the engine end
    float cg;                               // centre of mass, from the engine end (m)
    float spread;                           // crossflow over a body of finite length: share of that of an endless one
};
const Body &BodyOf(Hull h);
float ShipMass(float fuel, int planet = 2);     // kg; to Mars it takes no more than it needs
// On the way home there is still propellant in the tanks, as the gauges say. That makes them fall fast:
// Super Heavy comes in at 1200 km/h and more, and has to light its engines a kilometre up.
const float BOOSTER_MASS = 520000.0f;
const float STACK_FULL = 5000000.0f;

struct Load
{
    float alpha = 0, mach = 0, q = 0;       // nose to the direction of flight (rad); dynamic pressure (Pa)
    float ca = 0, cn = 0, cd = 0, cl = 0;   // coefficients along and across the hull, and against and across the flight
    float ax = 0, ay = 0;                   // acceleration
    float along = 0, across = 0;            // the same along the nose, and towards the side with the heat shield
    float drag = 0, lift = 0;               // the same against and across the direction of flight (lift > 0 = to the left of it)
    float spin = 0, damp = 0;               // turning about the centre of mass (rad/s2, and per rad/s)
    float cop = 0;                          // centre of pressure, from the engine end (m)
    float mass = 1;
};
// Flying at vx, vy through the air. fore, aft: how far the flaps are out, 0..1 (ship and stack).
Load On(Hull h, int planet, float mass, float y, float vx, float vy, float rotation, float fore = 0.8f, float aft = 0.8f);
// The same for coefficients only.
Load Shape(Hull h, float alpha, float mach, float fore, float aft);

// Quick ones for looking ahead: deceleration = this * Rho * speed^2.
float EndOn(Hull h, float mass, float mach, bool tailFirst);
float Broadside(Hull h, float mass, float mach);
// Speed at which it falls steadily at this height: booster tail first, ship on its belly.
float Terminal(Hull h, int planet, float g, float mass, float y);
// What the fins or flaps can turn it with at this dynamic pressure (rad/s2).
float Grip(Hull h, float q);

// Speed of the wind, in units/s.
float Wind(const Simulation &s, float y);
// What the air does to a vehicle right now.
Load Now(const Simulation &s, Hull h);

float HeatFlux(int planet, float y, float speed);       // W/m2 at the stagnation point
float WallTemp(int planet, float y, float flux);        // K
float Glow(int planet, float y, float speed);           // the same as 0..1 and beyond, for the picture
}