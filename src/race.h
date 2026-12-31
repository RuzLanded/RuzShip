#pragma once

// Racing a friend: a landing by hand or a minigame flight goes into one small file, together with
// the world, the weather and the trouble it was flown in. Whoever gets the file flies the same thing
// with the other one next to them, see-through, and can send their own run back. Files that came in
// are kept in the folder "races", your own ones in "races/mine".

#include "daily.h"
#include "ghost.h"
#include <string>

struct RaceFlight
{
    std::string name;           // who flew it: capitals, digits and spaces
    DailyFlight flight;         // the conditions, as those of today's flight
    GhostRun run;
    unsigned id = 0;            // the check sum: different for every run
};

namespace race
{
const int SHOWN = 6;            // the newest ones, on the page of the menu
const size_t NAME_MOST = 12;

// ---------- files ----------
bool Write(const RaceFlight &r, const std::string &file);
bool Read(RaceFlight &r, const std::string &file);      // false: something else, or damaged. Nothing in it is trusted.
std::string CleanName(const std::string &name);
std::string FileName(const RaceFlight &r);              // "MILO_BOOSTER_MARS_812.starrace"

// ---------- the ones that came in ----------
void Open(bool onDisk);         // false: test pictures, nothing is read or written
void Refresh();                 // looks into the folder again
int Count();
const RaceFlight &Of(int i);    // the newest first
int BestAgainst(const RaceFlight &r);                   // your points in it, -1 = not flown yet
int Take(const std::string &file);                      // dropped on the window: which one it is now, -1 = not a race

// ---------- your name on it ----------
const std::string &MyName();
void NextName(int by);
void Type(int c);               // a character, 8 = back

// ---------- the flight ----------
void Begin(int which);          // the one that goes to the pad now, -1 = none
void BeginWith(const RaceFlight &r);
bool Now();
const RaceFlight &Flying();
void Apply(Simulation &s);      // at the start of the countdown: the same trouble as there
void Note(const Simulation &s, int time, int weather, int level, unsigned seed);        // at the start of any countdown: what this flight is
void Over(int points, bool landed);                     // both are down
int Points();                   // yours, in the race that was just flown

// ---------- sending ----------
bool CanSend();                 // the last flight was one that can be raced with
bool Send(bool clipboard);
const std::string &Said();      // what came of it
void OpenFolder();

// ---------- race_draw.cpp ----------
const char *Task(const DailyFlight &d);
void DrawBrief(int sw, int sh, float alpha);
void DrawResult(float t, int sw, int sh);               // after a landing by hand
void DrawBand(float t, int sw, int y);                  // above the score board of the minigames
void DrawOffer(float t, int sw, int y);                 // "SEND IT TO A FRIEND"
}