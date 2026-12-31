#pragma once

// Today's flight: one landing by hand or one minigame flight a day, with its own world, weather and
// trouble. All of it follows from the date, so it is the same for everybody. One try counts, from
// liftoff on; after that it can be flown for practice. Kept in daily.txt.

#include "simulation.h"

struct DailyFlight
{
    int day = 0;                        // since 1 January 1970, by the clock on the wall
    int challenge = CHALLENGE_BOOSTER;
    int planet = 2, time = 1, weather = 0;      // see environment.h and weather.h
    int level = 1;                      // ArcadeLevel, for the minigames
    int booster = 0, ship = 0;          // what breaks: Anomaly, ShipAnomaly
    float severity = 0.0f;
    float wind = 1.6f, fuel = 1.0f;     // for the landing by hand: strength of the gale, share of the usual propellant
    unsigned seed = 1;
};

int DailyToday();
int DailySecondsLeft();                 // until the next one
DailyFlight DailyOf(int day);
const char *DailyDate(int day);         // "27 DEC"
const char *DailyTask(const DailyFlight &d);
const char *DailyTrouble(const DailyFlight &d);

void LoadDaily(bool onDisk);            // false: test pictures, nothing is written
void SetDailyDay(int day);              // for test pictures: pretend it is that day
int DailyPoints(int day);               // -1 = not flown
bool DailyOpen();                       // today's try is still there
int DailyStreak();                      // days in a row
int DailyBest();

void BeginDaily(bool on);               // the flight that goes to the pad now is today's, or is not
bool DailyNow();
bool DailyCounts();                     // this is the one try
const DailyFlight &DailyFlying();
void ApplyDaily(Simulation &s);         // at the start of the countdown: the trouble of the day
void DailyLiftoff();                    // from here on the try is used up
void DailyAgain();                      // back on the pad
void DailyDone(int points);

// daily_draw.cpp
const char *DailyConditions(const DailyFlight &d);
const char *DailyNext();                // "NEXT ONE IN 5 H 12 MIN"
void DrawDailyBrief(int sw, int sh, float alpha);
void DrawDailyResult(int points, float t, int sw, int sh);      // after a landing by hand
void DrawDailyBand(int points, float t, int sw, int y);         // above the score board of the minigames
