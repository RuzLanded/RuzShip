// What the buttons do right now (see pad_hints.h).

#include "pad_hints.h"
#include "free_flight.h"
#include "mars.h"
#include "mars_base.h"
#include "moon.h"
#include "orbit.h"

namespace
{
bool ShipDone(const Simulation &s) { return s.shipCaught || s.shipCrashed || s.shipSplashed; }

// The next step in orbit, for A. Empty: nothing waits for the player.
std::string NextStep(const Simulation &s, bool &hot)
{
    hot = false;
    if (ShipDone(s) && !OnMars(s)) return "";
    if (OnMars(s)) return SinceMars(s) > 3.0f && SinceMars(s) < MARS_LATER - 1.0f ? "ON TO WHAT GETS BUILT" : "";
    if (CanRush(s) && s.orbit != ORB_SURFACE) { hot = s.rush; return s.rush ? "STOP SKIPPING" : "SKIP AHEAD"; }
    if (s.orbit == ORB_ARRIVED) return s.mission == MISSION_STARLINK ? "OPEN THE DOOR" : ScopeMission(s) ? "LET THE TELESCOPE GO" : StationMission(s) ? "FLY TO THE STATION" : "START THE RENDEZVOUS";
    if (s.orbit == ORB_STATION) { hot = !s.beenAboard; return s.beenAboard ? "UNDOCK" : "GO ABOARD"; }
    if (s.orbit == ORB_WAIT) { hot = !s.autoEntry && s.windowTime < 6.0f; if (!s.autoEntry) return "DEORBIT BURN"; if (!CanSkip(s)) return ""; hot = s.rush; return s.rush ? "STOP SKIPPING" : "SKIP AHEAD"; }
    if (s.orbit == ORB_ENTRY && CanSkip(s)) { hot = s.rush; return s.rush ? "STOP SKIPPING" : "SKIP AHEAD"; }
    if (s.orbit == ORB_SURFACE) return s.autoEntry ? "CALL THE CREW BACK" : "LEAVE";
    if ((s.orbit == ORB_MOON_WAIT || s.orbit == ORB_MOON_ORBIT || s.orbit == ORB_HOME_WAIT || s.orbit == ORB_MARS_WAIT) && !s.autoEntry && !s.deorbitNow && s.eventAt > 0.0)
    {
        hot = ToNextEvent(s) < 3.0;
        return std::string("GO FOR THE ") + NextName(s);
    }
    return "";
}
} // namespace

bool PadHandsOffer(const Simulation &s)
{
    if (!s.separated || s.challengeOn || ShipDone(s) || OnMars(s) || s.orbit == ORB_FREE || FreeMission(s)) return false;
    return !s.autoEntry || s.orbit == ORB_RENDEZVOUS || s.orbit == ORB_TOUCHDOWN;
}

std::vector<PadHint> PadHints(const Simulation &s, const PadState &p)
{
    using namespace pad;
    std::vector<PadHint> h;
    auto add = [&](std::initializer_list<Button> b, const std::string &what, int weight, bool hot = false)
    {
        PadHint n;
        for (Button k : b) n.signs += Name(k);
        n.what = what; n.weight = weight; n.hot = hot;
        h.push_back(n);
    };
    auto throttle = [&](int weight) { if (DirectLever()) { add({RT}, "THROTTLE", weight); add({LT}, "HOLD IT THERE", weight - 4); } else add({LT, RT}, "THRUST", weight); };
    auto rest = [&]() { add({BACK}, "QUICK MENU", 90); add({START}, "MENU", 85); };

    if (p.paused) { add({A}, "GO ON", 100, true); rest(); return h; }
    if (p.replaying)
    {
        add({A}, p.replayPaused ? "PLAY" : "PAUSE", 90); add({LB, RB}, "SPEED", 80); add({Y}, "CAMERA", 70);
        add({RS}, "LOOK", 50); add({LT, RT}, "ZOOM", 40); add({pad::B}, "STOP THE REPLAY", 100);
        return h;
    }
    bool hot = false;
    const std::string next = s.orbit != ORB_NONE || OnMars(s) ? NextStep(s, hot) : "";
    if (p.map)
    {
        add({RIGHT}, "CLOSE THE MAP", 100); add({RS}, "TURN", 80); add({LT, RT}, "ZOOM", 80); add({R3}, "RESET", 50);
        if (p.over) add({X}, "FLY AGAIN", 95, true);
        else if (!next.empty()) add({A}, next, 95, hot);
        add({LB, RB}, "TIME", 70);
        rest();
        return h;
    }
    if (!s.launched)
    {
        if (StaticFire(s) && s.counting) add({RT}, "THRUST", 100, true);
        if (!s.counting) add({A}, StaticFire(s) ? (s.fireDone ? "FIRE AGAIN" : "FIRE") : "LAUNCH", 100, true);
        add({Y}, "CAMERA", 70); add({RS}, "LOOK", 60); if (!(StaticFire(s) && s.counting)) add({LT, RT}, "ZOOM", 45); add({UP}, "FREE CAMERA", 50);
        rest();
        return h;
    }
    if (p.careerOver || p.challengeOver || p.practised)
    {
        if (p.nextFlight) add({A}, "NEXT FLIGHT", 100, true);
        if (p.sendable) add({A}, "SEND TO A FRIEND", 90);
        add({X}, "AGAIN", 95, !p.nextFlight); add({Y}, "CAMERA", 50);
        rest();
        return h;
    }
    if (p.gaming) { add({Y}, "CAMERA", 70); add({RS}, "LOOK", 50); rest(); return h; }

    if (p.books) { add({A}, "TO THE BOOKS", 100, true); add({Y}, "CAMERA", 50); rest(); return h; }
    const bool shipHand = s.separated && !s.autoEntry && !ShipDone(s);
    if (p.landMore) add({A}, "LAND IT AGAIN", 99, true);
    if (p.over) add({X}, "FLY AGAIN", 98, !p.landMore);
    else if (s.challengeOn)
    {
        add({LS}, "STEER", 98); add({RT}, DirectLever() ? "THRUST" : "FULL THRUST", 97); add({LT}, DirectLever() ? "LESS" : "CUT", 96);
        if (s.challenge == CHALLENGE_SHIP && s.shipPitch > 0.35f && s.shipPitchTarget > 0.1f) add({pad::B}, "FLIP", 99, true);
    }
    else if (p.byHand)
    {
        const bool helped = s.separated && s.help;
        if (helped && s.helpLight) { add({LS}, "LEAN", 98); add({RT}, "THRUST", 97); if (!s.helpFlip) add({pad::B}, "FLIP", 99, s.helpStop < 60.0f); }
        else if (helped) { add({LS}, "WHERE TO", 98); add({RT}, "MORE THRUST", 97); add({LT}, "FASTER DOWN", 96); }
        else { add({LS}, "TILT", 98); throttle(97); }
        if (!s.separated) add({A}, "STAGE", 99, s.boosterFuel <= StagingFuel(s));
        if (s.separated && !ShipDone(s)) add({A}, helped ? "HELP OFF" : "LANDING HELP", 95, !helped && s.orbVr < 0.0 && s.shipY < 3000.0f);
        if (!helped) add({pad::B}, "STABILITY", 80);
        if (s.separated) add({L3}, "LANDING COMPUTER", 75);
    }
    else if (!s.separated)
    {
        if (!s.hotStageActive && !(s.challenge == CHALLENGE_GAMES)) add({A}, "HOT-STAGE NOW", 95, s.boosterManual && s.boosterFuel <= StagingFuel(s));
        if (p.padBooster) { add({LS}, "STEER", 94); throttle(94); }
    }
    else
    {
        if (!next.empty()) add({A}, next, 99, hot);
        if (p.padBooster) { add({LS}, "STEER", 94); throttle(94); }
        else if (shipHand && s.orbit == ORB_RENDEZVOUS) add({LS}, "THRUSTERS", 98);
        else if (shipHand && s.orbit == ORB_TOUCHDOWN) { add({LS_X}, "STEER", 97); add({RT}, "MORE THRUST", 98); add({LT}, "LET IT FALL", 96); }
        else if (shipHand && s.orbit == ORB_NONE) { add({LS}, "STEER", 97); throttle(97); add({pad::B}, "FLIP", 98); }
        if (PadHandsOffer(s)) add({X}, !s.autoEntry ? "AUTOPILOT" : (s.orbit == ORB_RENDEZVOUS ? "DOCK BY HAND" : "LAND BY HAND"), 92);
        else if (!OnMars(s)) add({X}, p.followBooster ? "LOOK AT RUZSHIP" : "LOOK AT BIG RUZ", 65);
    }
    add({Y}, "CAMERA", 70);
    if (p.zoom) add({LT, RT}, "ZOOM", 30);
    add({LB, RB}, "TIME", 60);
    add({pad::RIGHT}, "MAP", 45);
    add({DOWN}, "AIR", 40);
    rest();
    return h;
}
