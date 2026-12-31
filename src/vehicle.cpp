// The mass and the thrust of a rocket that was put together by the player (see vehicle.h).

#include "vehicle.h"
#include "simulation.h"
#include "aero.h"
#include "orbit.h"
#include "missions.h"
#include "util.h"

// Mass of the usual Starship, 1 = full tanks.
static float Usual(float fuel) { return 1.0f / (1.0f + 0.5f * (1.0f - fuel / 100.0f)); }

float CargoLeft(const Simulation &s)
{
    const float all = s.vehicle.cargo;
    if (all <= 0.0f) return 0.0f;
    if (s.mission == MISSION_STARLINK) return all * (1.0f - (float)SatellitesOut(s) / SATELLITES);
    if (s.mission == MISSION_SCOPE) return ScopeAge(s) > SCOPE_FREE ? 0.0f : all;
    if (s.mission == MISSION_STATION) return s.undocked ? 0.0f : all;
    return all;
}

float ShipWeight(const Simulation &s, float fuel)
{
    const Vehicle &v = s.vehicle;
    if (!v.own) return 1.0f;
    const float usual = Usual(fuel);
    return (SHIP_EMPTY * v.dryS + CargoLeft(s) / SHIP_FULL_T + (usual - SHIP_EMPTY) * v.tankS) / usual;
}
float ShipMaxAccel(const Simulation &s, float fuel) { return s.vehicle.own ? ShipMaxAccel(fuel) * s.vehicle.thrustS / ShipWeight(s, fuel) : ShipMaxAccel(fuel); }
float ShipKg(const Simulation &s) { return s.vehicle.own ? aero::ShipMass(s.shipFuel, s.planet) * ShipWeight(s, s.shipFuel) : aero::ShipMass(s.shipFuel, s.planet); }
float ShipBurn(const Simulation &s) { return s.vehicle.own ? s.vehicle.thrustS / (s.vehicle.ispS * s.vehicle.tankS) : 1.0f; }

// It comes home with propellant for the landing: half of that mass is hull, half is what the tanks hold.
float BoosterWeight(const Simulation &s) { return s.vehicle.own ? 0.5f * s.vehicle.dryB + 0.5f * s.vehicle.tankB : 1.0f; }
float BoosterPower(const Simulation &s) { return s.vehicle.own ? BOOSTER_THRUST * s.vehicle.thrustB / BoosterWeight(s) : BOOSTER_THRUST; }
float BoosterBurn(const Simulation &s) { return s.vehicle.own ? s.vehicle.thrustB / (s.vehicle.ispB * s.vehicle.tankB) : 1.0f; }

// The way back takes the same amount whatever the tanks hold.
float StagingFuel(const Simulation &s)
{
    const float usual = StagingFuel(s.gravity);
    return s.vehicle.own ? ClampF(usual * BoosterWeight(s) / (s.vehicle.tankB * s.vehicle.ispB), 40.0f, 92.0f) : usual;
}

float ShipDeltaV(const Simulation &s, float from, float to)
{
    float v = 0.0f;
    const int n = 40;
    for (int i = 0; i < n; ++i)
    {
        const float fuel = from + (to - from) * (i + 0.5f) / n;
        v += ShipMaxAccel(s, fuel) / (1.6f * ShipBurn(s)) * (from - to) / n;
    }
    return v;
}