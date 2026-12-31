#pragma once

// The mission to the Moon: burn for the Moon, coast, orbit it, land, take off and fly home.
//
// Real proportions, ten times smaller like everything else here: the Moon is as far away and
// as big as it should be next to this Earth, so all speeds are the real ones and a trip takes
// about half a day instead of four. Near the Earth only the Earth pulls, near the Moon only
// the Moon ("patched conics"), and without power the path is exact, so time can run at any speed.

#include "simulation.h"

const double MOON_RADIUS = 17374.0, MOON_AWAY = 3844000.0;
const float MOON_ORBIT = 3000.0f;           // height of the orbit round the Moon
const float MOON_SITE_X = 12000.0f;         // where the landing site lies in the scenery: well away from the pad

const float BOARDING = 22.0f;               // seconds from calling the crew back to liftoff

inline bool MoonMission(const Simulation &s) { return s.mission == MISSION_MOON && s.challenge == CHALLENGE_NONE; }
inline bool MoonFlight(const Simulation &s) { return s.orbit >= ORB_MOON_WAIT && s.orbit <= ORB_HOMEBOUND; }      // one of the phases above
// The mission flies in a lander without heat shield and flaps. Back in lunar orbit an ordinary
// Starship comes alongside, the crew moves over, and the lander stays up there.
const float MEET_DOCK = 16.0f, MEET_END = 31.0f, DOCK_GAP = 2.75f;     // seconds; distance between the two hulls
inline bool InLander(const Simulation &s) { return MoonMission(s) && !s.crewMoved; }
// Close to the ground it hangs on the small engines high up on the hull.
inline bool HighThrusters(const Simulation &s) { return InLander(s) && (s.orbit == ORB_TOUCHDOWN || (s.orbit == ORB_MOON_LIFTOFF && s.orbitT < 3.2f)); }
// While the crew moves over the picture does too: how far the lander has been left behind.
inline float MeetShift(const Simulation &s)
{
    const float u = s.orbit == ORB_MOON_MEET ? (s.orbitT - MEET_DOCK - 6.0f) / 6.0f : 0.0f, k = u < 0.0f ? 0.0f : (u > 1.0f ? 1.0f : u);
    return DOCK_GAP * k * k * (3.0f - 2.0f * k);
}
inline bool OnMoon(const Simulation &s) { return s.orbit == ORB_SURFACE; }
inline bool NearMoonGround(const Simulation &s) { return s.luna && s.orbit >= ORB_DESCENT && s.orbit <= ORB_MOON_LIFTOFF; }

void BeginMoonFlight(Simulation &s);        // refuelled, in orbit round the Earth
void UpdateMoonFlight(Simulation &s, float dt);
void MoonAction(Simulation &s);             // T: go now, call the crew back, or let time run to the next burn

bool CanRush(const Simulation &s);          // coasting: time may jump
double ToNextEvent(const Simulation &s);    // seconds until something has to be done
double Rush(Simulation &s, double dt);      // coasts at most dt seconds, stops short of the next event
double RushPace(const Simulation &s, float dt);     // how much of it in one picture, after T

const char *MoonPhaseName(const Simulation &s);
const char *MoonNextName(const Simulation &s);      // what happens in ToNextEvent seconds

// For the sky and the map. Angles in the plane of the flight, clockwise, 0 = over the tower.
double MoonAngle(double clock);
double SiteAngle(double clock);             // of the landing site, seen from the centre of the Moon
double ShipAngle(const Simulation &s);      // seen from the centre of the world it is at
struct Heavenly { double zenith, away, radius; };       // angle from straight up (towards the direction of flight), distance, size
Heavenly SeeEarth(const Simulation &s);
Heavenly SeeMoon(const Simulation &s);
double EarthDistance(const Simulation &s);  // from the centre of the Earth
struct MoonPoint { double t, x, y; bool luna; };        // position from the Earth's centre, or from the Moon's
void MoonPath(const Simulation &s, std::vector<MoonPoint> &out);        // the way ahead without power
