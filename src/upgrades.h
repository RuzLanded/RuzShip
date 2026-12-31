#pragma once

// Starbase that grows: flights bring in money, and the money builds things that help. Nothing here is
// ever needed to fly. Everything is in millions of dollars and kept in starbase.txt.

#include "simulation.h"
#include <string>

enum Upgrade
{
    UP_TOWER,       // pad 1 gets arms that work: Starship comes down there
    UP_HANGAR,      // room for more boosters to choose from
    UP_CREW,        // boosters that have flown wear out more slowly
    UP_TILES,       // less often something breaks on Starship
    UP_STANDS,      // visitors
    UPGRADES
};
const int MOST_LEVELS = 3;
struct UpgradeInfo
{
    const char *name, *what;
    int levels, price[MOST_LEVELS];
    const char *gain[MOST_LEVELS + 1];      // what it does at this level, 0 = without it
};
const UpgradeInfo &UpgradeOf(int up);

void LoadBase(bool onDisk, int welcome);    // welcome = for somebody who has flown before there was any money
int Money();
int LevelOf(int up);
int PriceOf(int up);                        // of the next level, 0 = there is none left
bool Buy(int up);
void Raise(int up);                         // one level more, somebody else has paid
bool AllBuilt();
void PretendLevels(const char *digits);     // for test pictures: "13321"

// ---------- what a flight brings in ----------
struct Income { int millions; std::string what; };
void NewFlightPay();
// Once a frame, only on the real thing. What has been paid is not paid again.
void WatchPay(const Simulation &s);
void Earn(int millions, const std::string &what);
int EarnedNow();                            // on this flight
bool TakeIncome(Income &i);                 // the next one to show
