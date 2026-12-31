#pragma once

// "Road to Mars": twelve flights in a row, three goals each. One goal met opens the next flight.
// Kept in career.txt.

#include "arcade.h"
#include "simulation.h"

const int CAREER_FLIGHTS = 12, CAREER_GOALS = 3;

enum GoalKind
{
    GOAL_BOOSTER, GOAL_SHIP, GOAL_BOTH, GOAL_ORBIT, GOAL_SATELLITES, GOAL_DOCK, GOAL_DOCK_BY_HAND, GOAL_DOCK_SOFT,
    GOAL_POINTS, GOAL_GRADE, GOAL_NO_MISS, GOAL_MOON, GOAL_MOON_BY_HAND, GOAL_MOON_HOME, GOAL_LEAVE_EARTH, GOAL_MARS, GOAL_MARS_CENTRE
};
struct Goal { GoalKind kind; float need; const char *text; };
struct CareerFlight
{
    const char *name, *story;
    int mission, challenge, planet;
    int time, weather;              // see environment.h and weather.h
    int failures, boosterPick, shipPick;
    int level;                      // ArcadeLevel
    Goal goals[CAREER_GOALS];
};

const CareerFlight &CareerOf(int i);
void LoadCareer(bool onDisk);       // false: test pictures, everything is open and nothing is written
int CareerStars(int i);             // one bit per goal
int CareerTotal();                  // stars in all
bool CareerOpen(int i);
bool CareerDone();                  // a star on every flight

void BeginCareer(int i);            // the flight that starts now, -1 = none of them
int CareerNow();
int CareerEarned();                 // goals met on this flight so far
// Once a frame, only on the real thing. points = of a landing challenge.
void WatchCareer(const Simulation &s, const Arcade &a, int points, float dt);
bool CareerOver(const Simulation &s, const Arcade &a);      // nothing more can happen on this flight

void DrawStar(float x, float y, float r, bool on, float alpha = 1.0f);
void DrawCareerBrief(int sw, int sh, float alpha);          // before the countdown
void DrawCareerGoals(int x, int y, float alpha);            // small, during the flight; left edge at x
void DrawCareerResult(float t, int sw, int sh);