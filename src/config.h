#pragma once

// Shared constants, colours and tuning numbers.

#include "raylib.h"
#include "rlgl.h"
#include <cmath>
#include <algorithm>
#include <vector>
#include <string>

const float MY_PI = 3.14159265f;

const int INIT_W = 1280;

const int INIT_H = 720;

const float SHIP_HEIGHT = 12.0f;

const float BOOSTER_HEIGHT = 17.0f;

// Height 0 is the base of the booster on its mount. The launch deck stands on
// the trench walls, so the ground around it lies lower.
const float GROUND_Y = -2.84f;

const float DECK_TOP = 0.30f;

const float DECK_HALF = 2.38f;      // half width of the launch deck

// The sea lies downrange (+X) on the worlds that have water. The same coast line is
// used by the terrain, the water and the planet seen from high up (see shaders.cpp).
const float SEA_Y = GROUND_Y - 0.55f;

const float COAST_X = 78.0f;

inline float Coast(float z)
{
    return COAST_X + 9.0f * sinf(z * 0.021f) + 5.0f * sinf(z * 0.057f + 2.0f) - 4.5f + 40.0f * sinf(z * 0.0021f);
}

// Where a booster that cannot be caught comes down instead.
const float DIVERT_X = 190.0f;

// The town up the coast (also in shaders.cpp).
const float TOWN_X = -195.0f, TOWN_Z = -740.0f;

inline bool HasSea(int planet) { return planet >= 2; }

inline bool OverSea(int planet, float x) { return HasSea(planet) && x > Coast(0.0f) + 2.0f; }

// What a falling vehicle hits at this distance from the pad centre.
inline float GroundAt(float x, int planet)
{
    return (fabsf(x) < DECK_HALF) ? 0.0f : (OverSea(planet, x) ? SEA_Y : GROUND_Y);
}

const Color STEEL = {198, 206, 212, 255};

const Color DARK_STEEL = {75, 82, 90, 255};

const Color WELD = {150, 158, 165, 255};

const Color HEATSHIELD = {30, 33, 38, 255};

const Color TOWER = {120, 130, 138, 255};

// ---------------- physics constants ----------------
struct Planet
{
    const char *name;
    float g;
    float air;      // surface air density relative to Earth (0 = vacuum)
    float wind;     // wind strength relative to Earth
};

const Planet PLANETS[] = {
    {"MOON", 1.62f, 0.0f, 0.0f},
    {"MARS", 3.71f, 0.05f, 0.35f},
    {"EARTH", 9.81f, 1.0f, 1.0f},
    {"SUPER-EARTH", 12.5f, 1.4f, 1.2f}
};

const int PLANET_COUNT = 4;

const int DEFAULT_PLANET = 2;

// How the air behaves is in aero.h. This one only shapes pictures and sounds low over the pad.
const float SCALE_HEIGHT = 60.0f;   // units

const float STACK_LIFT = 14.0f;     // pull of all 33 engines on the full stack: 1.43 g on Earth

const float STACK_BURN = 0.0046f;   // share of the stack that leaves with each % of booster propellant

const float SHIP_THRUST = 25.0f;

const float BOOSTER_THRUST = 22.0f;

// The ship is caught stacked on top of the booster.
const float CATCH_HEIGHT = BOOSTER_HEIGHT + 0.5f;

const float CATCH_ZONE_BOTTOM = CATCH_HEIGHT - 2.5f;

const float CATCH_ZONE_TOP = CATCH_HEIGHT + 3.0f;

const float MAX_SHIP_CATCH_SPEED = 9.5f;

// A descending ship is taken here, or higher in the zone once it is this slow.
const float SHIP_GRAB_Y = CATCH_HEIGHT + 0.4f;

const float SHIP_GRAB_SPEED = 1.3f;

const float MAX_BOOSTER_TOUCHDOWN_SPEED = 5.0f;

const float BOOSTER_CATCH_Y = 5.0f;   // booster base height when Mechazilla grabs it

const float LATERAL_TOL = 1.4f;       // max sideways offset for a catch

const float VX_TOL = 2.5f;            // max sideways speed for a catch

// ---------------- re-entry tuning ----------------
const float BELLY_MIN_ALT = 110.0f; // below this there is no room to go flat and flip back

const float FLIP_MARGIN = 26.0f;    // flip when the predicted stop is this far above the catch height
const float FLIP_MARGIN_SLOW = 2.2f;    // the same out of a settled belly-flop: late, low and hard
const float FLIP_HOLD = 1.55f;      // from the start of the flip it only holds its speed this long, while it swings
const float SLAM_POWER = 0.72f;     // then the engines brake it with this much of their thrust, all the way to the arms

const float FLIP_LIGHT = 0.80f;     // hull angle at which the landing engines light, in the middle of the swing (rad)
const float FLIP_DAMP = 0.42f;      // how soon the swing dies away: below 1 it goes past upright and comes back
const float FLIP_THROW = 1.0f;      // share of the sideways push of the burning engines that is left after gimballing
const float FLIP_DRIFT = -2.0f;      // the swing carries it this far to the side: the belly-flop aims short by as much

const float SHIP_BURN_ALT = 90.0f;  // upright and this close to the arms the ship lights its engines

const float SHIP_LANDING_RESERVE = 20.0f;   // % fuel auto re-entry keeps for the landing burn

const float SHIP_TARGET_APOGEE = 12000.0f;  // auto flight plan coasts up to this altitude (units)
const float SHIP_AIR_APOGEE = 8500.0f;      // over thick air: from there it falls long enough

const float BOOSTER_STAGING_FUEL = 77.0f;   // % fuel at which the booster autopilot hot-stages
// Weak gravity leaves the stack faster, and all of that has to be braked again.
inline float StagingFuel(float g) { return (g < 5.0f) ? 77.0f : BOOSTER_STAGING_FUEL; }

const float BOOSTER_MIN_RETURN_TIME = 14.0f; // s of fall needed for the full flip + boostback

// ---------------- booster return ----------------
const float ASCENT_TILT = 0.30f;        // gravity turn reached at staging (rad)

const float BOOSTBACK_ACCEL = 13.0f;    // 13 engines at full throttle

const float BOOSTBACK_TILT = 1.40f;     // hull angle for the boostback (rad), a little above level

const float BOOSTER_BRAKE = 0.76f;      // share of what the engines can do that the landing burn is planned with

// In thick air it comes home on a slant: the boostback leaves it short of the tower, over the
// sea. It flies a straight sloping line on its fins, and the landing burn bends that into an
// upright drop between the arms.
const float SHORT_MAX = 185.0f;         // how far short the boostback ends at most (units)
const float PATH_SHORT = 0.10f;         // and for each unit of height it has left to glide in


// Hot-staging: the ship's exhaust beats down on the booster's nose and drives it straight
// back along the hull. The push fades as the gap opens; the turn waits until it is clear.
const float STAGING_BLAST = 34.0f;      // units/s2 with the engine bells still at the ring
const float STAGING_REACH = 9.0f;       // gap over which it dies away (units)
const float STAGING_CLEAR = 15.0f;      // gap at which the booster may start its flip
const float SHIP_HOLD_TIME = 1.8f;      // the ship keeps its heading this long after separation

// ---------------- catch arms as solid bodies ----------------
const float BOOSTER_RADIUS = 1.06f;

const float ARM_THICK = 1.0f;           // width of one arm

const float ARM_READY = 0.80f;          // opening while they wait for a vehicle

const float ARM_HIT_SPEED = 5.0f;       // sideways contact harder than this destroys the booster

const float ARM_CLOSED = -0.074f, ARM_OPEN = 0.66f;     // swing angles (rad)

// Distance from the centreline to the bumper of each arm, where the hull passes it.
inline float ArmInner(float open)
{
    const float a = ARM_CLOSED + (ARM_OPEN - ARM_CLOSED) * open;
    return 2.0f + 4.7f * tanf(a) - 0.48f / cosf(a);
}

const float BOOSTER_CLEAR_TIME = 25.0f; // the ship arrives at least this long after the booster (s)

const float FLAP_STOWED = 0.16f, FLAP_BELLY = 0.64f, FLAP_TUCKED = 1.10f;     // how far the flaps are folded back (rad): on the way up, falling, landing
const float BELLY_PITCH = 1.50f;    // belly-flop angle (rad), ~86 degrees

const float ENTRY_END_ALT = 160.0f; // by here it falls at a steady speed (units)

// Starship comes home on a slant as well: from the land side, nose first, gliding on its belly.
const float GLIDE_REACH = 200.0f;   // left to glide when the landing autopilot takes over from an orbit (units)

const float SWOOP_FAR = 150.0f;     // unless it goes round over the sea to get there: then this far short of the tower
const float SWOOP_BEND = 1.5f;      // the way left shrinks with this power of the height left
const float SWOOP_LOW = 190.0f;     // below this height it is the same way in as straight from the land
const float SWOOP_SPEED = 34.0f;    // and never faster than this along the ground
const float GLIDE_FAR = 250.0f;     // on the short hop it waits this far out until it falls

const float GLIDE_TOP = 1500.0f;    // and starts moving in here, once the air has braked it
