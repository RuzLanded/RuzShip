#pragma once

// What has been achieved so far, and the paint jobs that come with it. Kept in progress.txt.

#include "arcade.h"
#include "simulation.h"

enum Achievement
{
    DID_FIRST_CATCH, DID_BOTH, DID_STARLINK, DID_TANKER, DID_MOON, DID_RETURN, DID_FREE, DID_STORM, DID_FLIP,
    DID_GAMES, DID_TOP, DID_FLAWLESS, DID_HARD, DID_VETERAN, DID_BROKEN, DID_NIGHT, DID_MARS, DID_SEA,
    DID_MARS_LANDING, DID_MARS_TOWN, DID_CAREER, DID_ALL_STARS, DID_STATION, DID_GHOST, DID_STREAK, DID_BASE, DID_HOP, DID_FIRE, DID_SCOPE, DID_RACE,          // new ones go at the end: the file keeps them by number
    ACHIEVEMENTS
};
struct AchievementInfo { const char *name, *what; };

enum { PAINT_STEEL, PAINT_WHITE, PAINT_BLACK, PAINT_RED, PAINT_BLUE, PAINT_ORANGE, PAINT_CHECKER, PAINT_HAZARD, PAINT_SUNSET, PAINT_GOLD, PAINT_DUST, PAINT_AXOLOTL, PAINTS };
struct PaintInfo { const char *name; int needs; };              // needs = the achievement it comes with, -1 = always there

const AchievementInfo &AchievementOf(int i);
const PaintInfo &PaintOf(int paint);

void LoadProgress(bool onDisk);         // false: test pictures, nothing is read or written
bool Achieved(int i);
int AchievedCount();
void Achieve(int i);                    // once; shows up on screen
bool PaintFree(int paint);
int BoosterPaint();
int ShipPaint();
void SetPaint(bool ship, int paint);    // only what is unlocked is kept
int GameLevel();
void SetGameLevel(int level);

// Looks at a flight once a frame. counts = it is a real one, not a replay or practice.
void WatchFlight(const Simulation &s, const Arcade &a, bool counts, bool night);
bool DrawAchieved(float dt, int sw, int y);     // the pop-up; true in the moment a new one appears
