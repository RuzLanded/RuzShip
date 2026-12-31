// The words for Discord (see presence.h).

#include "presence.h"
#include "career.h"
#include "config.h"
#include "daily.h"
#include "mars.h"
#include "menu.h"
#include "missions.h"
#include "orbit.h"
#include "program.h"
#include "race.h"
#include <cctype>

namespace
{
// "BINTANGNET MISSION" -> "BintangNet mission"
std::string Soft(const char *loud)
{
    std::string t = loud;
    for (char &c : t) c = (char)tolower((unsigned char)c);
    static const char *NAMES[][2] = {{"ruzship", "RuzShip"}, {"big ruz", "Big Ruz"}, {"bintangnet", "BintangNet"}, {"ruzbase", "RuzBase"}, {"the moon", "the Moon"}, {"mars", "Mars"}, {"the earth", "the Earth"}};
    for (const auto &n : NAMES)
        for (size_t at = t.find(n[0]); at != std::string::npos; at = t.find(n[0], at + 1)) t.replace(at, strlen(n[0]), n[1]);
    if (!t.empty()) t[0] = (char)toupper((unsigned char)t[0]);
    return t;
}

std::string High(const char *what, float y)
{
    const int km = (int)(std::max(y, 0.0f) / 100.0f);           // one unit is ten metres
    return std::string(what) + (km > 0 ? ", " + std::to_string(km) + " km" : "");
}
} // namespace

namespace presence
{
void Words(const Simulation &s, const Where &w, std::string &details, std::string &state)
{
    if (w.tunnel) { details = "In the wind tunnel"; state = "Looking at the air"; return; }
    if (w.books) { details = "Space program"; state = "Planning the next flight"; return; }
    if (w.menu && !w.inFlight) { details = "In the menu"; state = "Choosing a flight"; return; }

    if (program::On()) details = "Space program: " + Soft(FlightName(s.mission, s.challenge));
    else if (race::Now()) details = "Racing a friend";
    else if (DailyNow()) details = "Today's flight";
    else if (CareerNow() >= 0) details = "Road to Mars, flight " + std::to_string(CareerNow() + 1);
    else details = Soft(FlightName(s.mission, s.challenge));
    if (s.planet != DEFAULT_PLANET && !LongMission(s)) details += ", " + Soft(PLANETS[s.planet].name);

    if (w.replaying) { state = "Watching the replay"; return; }
    if (w.menu || s.paused) { state = "Taking a break"; return; }
    if (!s.launched)
    {
        state = !s.counting ? "On the pad" : StaticFire(s) ? "Lighting all 33 engines" : "Counting down";
        return;
    }
    const bool shipDone = s.shipCaught || s.shipCrashed || s.shipSplashed, boosterDone = s.boosterCaught || s.boosterCrashed || s.boosterSplashed;
    if (s.challenge == CHALLENGE_BOOSTER && boosterDone) state = s.boosterCaught ? "Caught Big Ruz!" : "Lost Big Ruz";
    else if (s.challenge == CHALLENGE_BOOSTER) state = High("Bringing Big Ruz home", s.boosterY);
    else if (OnMars(s)) state = "On Mars";
    else if (shipDone && s.shipCaught) state = s.boosterCaught ? "Caught both rockets!" : "Caught RuzShip!";
    else if (shipDone && s.shipCrashed) state = s.boosterCaught ? "Caught Big Ruz, lost RuzShip" : "Lost RuzShip";
    else if (shipDone) state = "RuzShip is down";
    else if (!s.separated) state = s.hotStageActive ? "Hot-staging" : High("Climbing", s.shipY);
    else if (s.orbit == ORB_NONE) state = High(s.shipVelocity < 0.0f ? "RuzShip coming home" : "Climbing", s.shipY);
    else
    {
        state = Soft(OrbitPhaseName(s));
        if (s.orbit == ORB_FREE || s.orbit == ORB_ENTRY || s.orbit == ORB_ASCENT || s.orbit == ORB_COAST_UP) state = High(state.empty() ? "Flying" : state.c_str(), s.shipY);
        if (state.empty()) state = "In flight";
    }
}
}
