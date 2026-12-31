#pragma once

// Mechazilla: the launch tower, its single pair of catch arms ("chopsticks") on a
// lifting carriage, and the ship quick-disconnect arm.

#include "config.h"

// Tower layout, shared with the lamps, the flag and the crew. About 4.2 m of real
// tower per unit, the same scale as the vehicles.
namespace tower
{
const float Z = -7.0f;          // centre of the tower (the rocket stands at 0,0)
const float HALF = 1.6f;        // half width, to the column centres
const float LOW = GROUND_Y + 0.5f;
const float BASE = LOW + 1.0f;  // top of the concrete base
const float SECTION = 4.0f;     // height of one prefabricated section
const int SECTIONS = 9;
const float TOP = BASE + SECTION * SECTIONS;
// The model has a deck every 6 m of the real one; this is the one nearest to where a section ends.
inline float Floor(int level) { const int k = (int)(SECTION * level / 1.5408f + 0.5f); return BASE + 0.04f + 1.5408f * (k > 22 ? 22 : k); }
const float HINGE_Z = Z + 2.0f;                         // the catch arms turn about upright pins here

}

// Height of the catch rails above the base of each vehicle.
const float BOOSTER_RAIL = 15.22f;   // just under the grid fins
const float SHIP_RAIL = 7.66f;       // just under the forward flaps
const float ARMS_PARKED_Y = 12.5f;

struct MechaState
{
    float open = 1.0f;               // arms: 1 = wide open, 0 = closed on the vehicle
    float carriage = ARMS_PARKED_Y;  // height of the catch rails
    float shipQDOut = 1.0f;          // 1 = connected, 0 = retracted
    float boosterQDOut = 1.0f;       // 1 = connected, 0 = retracted
    bool free = false;               // each arm on its own: angle[] counts, not open
    float angle[2] = {0.55f, 0.55f}; // from straight ahead outwards, of the arm at -x and the one at +x (rad)
};

void DrawTower(float time, float armOpen, float carriageY, float shipQDOut);
void DrawTowerAt(float time, float x, float z, const MechaState *arms = nullptr);       // the one at the other pad; without a state nothing moves

bool LoadTowerModel();              // false: assets/models/tower.bin is missing, the tower built in code stands there
void UnloadTowerModel();
void TowersMoved();                 // before the scenery is drawn again: forget which towers there are
void DrawTowerModels(float night, float fade, bool still);       // still: only what never moves

float Slew(float cur, float target, float rate, float dt);
