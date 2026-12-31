#pragma once

// Landing help for free flight. The player keeps flying Starship: left and right is where it goes, more or
// less thrust is how fast it comes down. What the help does is what takes years to learn:
//   - it keeps the hull at the right angle: belly first through the air, upright on the engines
//   - it knows when to flip and how hard to brake, by flying the same physics ahead of the ship
//   - it stops at the tower instead of racing past it, and waits above the arms until it is over them
// It uses the same engines, thrusters and flaps as the player and nothing else.
//
// There is a light kind of it as well: the hull stays balanced, but the flip and the burn are the player's. Half
// the trigger is just enough to hover, whatever the ship weighs. Only when it is nearly too late the computer steps in.

#include "simulation.h"
#include <vector>

enum HelpStep
{
    HELP_OFF,
    HELP_ORBIT,     // it does not come down at all: engines against the flight
    HELP_UP,        // still climbing, or falling with nothing to do yet
    HELP_SLOW,      // climbing so fast that it would be gone for ages: engines against the flight
    HELP_BACK,      // turned to push it back to the tower: the player gives the thrust
    HELP_FALL,      // on its belly, gliding
    HELP_DOWN,      // upright on the engines
    HELP_ARMS       // above the arms, not over them yet
};

struct HelpOrder { float pitch = 0.0f, throttle = 0.0f; };

const float HELP_RATE = 0.95f;                          // how fast it may turn
const float HELP_REACH = 140.0f;                        // this close to the tower it stays above the arms

void HelpBegin(Simulation &s);                          // after staging
enum HelpLevel { HELP_NONE, HELP_FULL, HELP_LIGHT, HELP_LEVELS };       // as settings.txt has it
const char *HelpName(int level);
inline int NextHelp(int level, int by)                  // full, light, off
{
    const int ORDER[HELP_LEVELS] = {HELP_FULL, HELP_LIGHT, HELP_NONE};
    int i = 0;
    while (i < HELP_LEVELS - 1 && ORDER[i] != level) ++i;
    return ORDER[(i + HELP_LEVELS + (by < 0 ? -1 : 1)) % HELP_LEVELS];
}
bool HelpSwitch(Simulation &s, bool on, bool light = false);            // by hand; false: not possible now
bool HelpFlipNow(Simulation &s);                        // light help: the player says when; false: not now
HelpOrder HelpFly(Simulation &s, float dt);             // once a step while it is on
void HelpLook(Simulation &s, float dt);                 // looks ahead, for the help and for the cues on screen

// Share of the turning power for a turn by this angle that stops in time, and how much power there is.
float TurnShare(float angle, float omega, float power, float rate);
float TurnPower(const Simulation &s, float thrust, float q);

// How much of its thrust it needs from here to stop at the arms or on the ground: above 1 it is too late.
float BrakeShare(const Simulation &s);
float HelpGoal(const Simulation &s);                    // the height it is going down to
void HelpPath(const Simulation &s, std::vector<Vector2> &way);        // the way down if nobody does anything, for drawing
