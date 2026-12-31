#pragma once
#include "raylib.h"
#include "model_file.h"
#include <vector>

struct Paint { Color col; float spec, shine, metal, tiles, soot; };

// One mesh of a vehicle. joint: -1 = fixed, otherwise the flap or fin it moves with.
struct VehiclePart
{
    Mesh mesh{};
    Paint paint{};
    int joint = -1;
    int engines = 0;         // bells: 1 centre, 2 ring around it, 3 outer (or vacuum) engines
};

// Starship comes in three builds: the one that flies home, the lander for the Moon (no flaps, no
// heat shield) and the tanker (longer tanks, no payload door).
enum ShipKind { SHIP_STANDARD, SHIP_LANDER, SHIP_TANKER };

// How a vehicle looks right now.
struct VehicleLook
{
    int kind = SHIP_STANDARD;
    float heat = 0.0f;       // re-entry glow
    float wear = 0.0f;       // flights behind it
    float frost = 0.0f;      // ice on full tanks, 0..1
    float scorch = 0.0f;     // marks of a re-entry, 0..1
    float burn = 0.0f;       // throttle: the bells glow
    int lit = 0;             // engines running
    float gimbal = 0.0f;     // the centre engines steer
    int serial = 0;          // number painted on the hull, 0 = none
    int livery = 0;          // paint job, see progress.h
    const float *fins = nullptr;    // how the three grid fins and the four flaps stand (see simulation.h)
    const float *flaps = nullptr;
    float holo = 0.0f;       // above 0: only a see-through shape, this strong (ghost.h)
    bool coarse = false;     // simpler model for the ones standing far away
};

// Starship and Super Heavy, built in code at start-up (no model files needed).
// World units, base at y = 0, heat shield towards +x, flaps towards +-z.
// A piece of the hull for when a vehicle breaks up. The mesh is centred on itself.
struct Fragment
{
    VehiclePart part;
    Vector3 at;          // its place in the whole vehicle, base at y = 0
    float reach;         // rough radius
    float round = 0.0f, half = 0.0f;    // whole sections of the hull: radius and half length, they roll
};

struct VehicleModels
{
    std::vector<VehiclePart> ship, booster, orbit;      // orbit: satellite body, solar wing, docking strut
    std::vector<VehiclePart> scope, scopeDoor;          // the space telescope, and the big door it leaves through
    std::vector<VehiclePart> shipFar, boosterFar;       // simpler ones
    std::vector<VehiclePart> lander, landerFar, tanker, tankerFar;
    std::vector<VehiclePart> glyphs;                    // S B H T 0..9, bent around the hull at angle 0
    std::vector<Fragment> shipBits, boosterBits, landerBits;
    PackedModel realShip, realBooster;                  // made outside the game (MODEL_ASSETS.md); without the files the ones built in code fly
    std::vector<VehiclePart> slot, tankerGear;          // what the first one still lacks: the opening behind its payload door, and the pipes and marks of a tanker
    bool starshipLoaded = false;
    bool boosterLoaded = false;
};

void LoadVehicleModels(VehicleModels& models);
void UnloadVehicleModels(VehicleModels& models);

// The caller has already moved and pitched the ship.
// door: payload door, 0 shut .. 1 open.
void DrawStarshipModel(const VehicleModels& models, float baseY, const VehicleLook &look, float door = 0.0f);
void DrawFragment(const Fragment &f, Matrix place, float glow);
void DrawSatellite(const VehicleModels &models, Vector3 at, float age);      // screen-space y (origin applied)
void DrawTelescope(const VehicleModels &models, Vector3 at, float age);      // age = seconds since it left its cradle: it unfolds by the clock
void DrawScopeDoor(const VehicleModels &models, float baseY, const VehicleLook &look, float open);
void DrawDockingStruts(const VehicleModels &models, Vector3 at, float amount);
void DrawBoosterModel(const VehicleModels& models, float baseY, float centerY,
                      float rotation, const VehicleLook &look);
