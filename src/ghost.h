#pragma once

// Your best run, flying along: the landings by hand and the minigame flight are recorded, and the one
// with the most points on each world and difficulty is kept in the folder "ghosts". The next time it
// flies next to you, see-through. The clock of both starts at the moment the landing is handed over,
// or in the minigames at the separation.

#include "simulation.h"
#include <vector>

struct GhostFrame               // where a rocket was; everything in world units and radians
{
    float t = 0.0f;
    float x = 0.0f, y = 0.0f, z = 0.0f;     // of its lower end, as if it stood upright
    float pitch = 0.0f, roll = 0.0f, heading = 0.0f;
    float burn = 0.0f;                      // throttle
};
enum { GHOST_BOOSTER, GHOST_SHIP, GHOST_BOTH };

struct GhostRun
{
    int points = 0;
    std::vector<GhostFrame> path[GHOST_BOTH];
};

namespace ghost
{
void Keep(bool onDisk);                 // false: nothing is read or written
// At the start of the countdown. key = what is flown: runs with the same key are compared. "" = nothing.
void Begin(const std::string &key);
std::string KeyOf(int challenge, int planet, int level, int day);     // day = of today's flight, 0 = it is not
void Stop();
void Feed(const Simulation &s);         // after every step of the flight
bool Finish(int points);                // both are down: true = better than the old one, and kept
// A race with somebody else's run instead of your own best one, see race.h. Nothing is kept of it.
void Against(const GhostRun &run, const std::string &name);
const char *Name();                     // whose it is: "YOUR BEST" or that one
GhostRun Mine();                        // the flight so far, as if there were only one tower
int Best();                             // its points, 0 = there is none yet
float Clock(const Simulation &s);       // seconds of the race, -1 = has not begun
// Where the best run was at this moment. left = seconds since its end, 0 = still flying.
bool At(const Simulation &s, int which, GhostFrame &f, float &left);
GhostFrame Now(const Simulation &s, int which);
void Pretend(float dx, float dy);       // for test pictures: one that flies this far away

bool Save(const GhostRun &r, const std::string &file);
bool Read(GhostRun &r, const std::string &file);
bool Sound(const std::vector<GhostFrame> &path);       // nothing in it that could throw the picture off
GhostFrame Between(const std::vector<GhostFrame> &path, float t);
}
