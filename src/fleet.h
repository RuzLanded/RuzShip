#pragma once

#include <vector>

// The boosters that are flown again and again: their numbers and how often they have flown. One stands
// on the pad; with a hangar (upgrades.h) others wait next to it. Kept in fleet.txt next to the game.

struct FleetBooster
{
    int serial = 12, flights = 0;       // flights = completed ones
};

void ReloadFleet();                     // the file is another one now (save_path.h)
FleetBooster CurrentBooster();          // what stands on the pad for the next flight
void SwapBooster(int by = 1);           // the next one in the hangar, or a new one
FleetBooster BoosterReturned(FleetBooster b, bool caught);     // returns the one for the next flight
int FleetRecord();                      // most flights by one booster
void FleetRoom(int boosters);           // how many can wait in the hangar
std::vector<FleetBooster> RestingBoosters();       // those that wait there now
