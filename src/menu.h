#pragma once

// Main menu: choose a flight, set it up, look at the high scores.

#include "simulation.h"
#include "audio.h"
#include "pad.h"

// What the next flight will be. Applied when it starts.
struct FlightSetup
{
    int planet = DEFAULT_PLANET;
    int mission = MISSION_HOP, challenge = CHALLENGE_NONE;
    int failures = 1;                          // AnomalyMode
    int boosterPick = -1, shipPick = -1;
    float severityPick = -1.0f;
    float boosterChance = -1.0f, shipChance = -1.0f;    // of a failure, 0..1; -1 = the usual
    int landing = LANDING_AUTO;
    bool action = true;                        // slow motion and camera kicks (punch.h)
    int shake = 2;                             // SHAKE_LEVELS, see feel.h
    int signs = 0;                             // which buttons the hints show: pad::SIGNS_AUTO and so on
    bool bar = true;                           // the line that says what the buttons of the controller do right now
    int upscale = 1, rate = 0;                 // render::UPSCALE_..., frametime::RATE_...
    int score = 0;                             // the soundtrack: SCORE_MIX and so on, see music.h
    int movie = 0;                             // movie::BIG or SMALL
    bool ghost = true;                         // your best run flies along
    int help = 1;                              // free flight: the landing help that takes hold when Starship comes down, see HelpLevel
    int steer = 1;                             // how directly the ship follows the stick: STEERINGS
    int lever = LEVER_DIRECT;                  // what the triggers do to the throttle: LeverKind, see pad.h
    bool full = false;                         // the whole screen instead of a window
    bool discord = true;                       // friends see in Discord what is being flown
    int drillFrom = 0, drill = -1;             // landing practice: which start is chosen; what the next flight will be, -1 = from the pad
    bool daily = false;                        // it is today's flight, see daily.h
    int race = -1;                             // it is a race with a friend: which one of the list, see race.h
    int career = -1;                           // the flight of the career that starts, -1 = none
    int practice = 5, only = -1;               // the minigame to practise; what the next flight will be, -1 = all of them
};

enum MenuPage { PAGE_MAIN, PAGE_SETUP, PAGE_SCORES, PAGE_MISSIONS, PAGE_CHALLENGES, PAGE_HANGAR, PAGE_ACHIEVED, PAGE_CAREER, PAGE_BASE, PAGE_SETTINGS, PAGE_FREE, PAGE_TOUR, PAGE_RACE };
enum MenuResult { MENU_NOTHING, MENU_START, MENU_RESUME, MENU_CONTROLS, MENU_TUNNEL, MENU_MOVIE, MENU_PROGRAM, MENU_QUIT };

void LoadSetup(FlightSetup &f);                // settings.txt, next to the game
void SaveSetup(const FlightSetup &f);

struct Menu
{
    bool open = false;
    MenuPage page = PAGE_MAIN;
    int sel = 0;
    float shown = 0.0f;                        // seconds since it opened
    float built = 99.0f;                       // seconds since something was bought
    int paintB = -1, paintS = -1;              // paint jobs being tried on in the hangar, -1 = the usual one
    int place = 0;                             // of the tour round Starbase, see ops::Place
    // For the eye only.
    float turned = 0.0f, fresh = 0.0f, bar = -1.0f;     // seconds since the page and the line changed; where the bar behind the line is
    MenuPage lastPage = PAGE_MAIN;
    int lastSel = -1;
};

void OpenMenu(Menu &m);
void OpenRaces(Menu &m);                       // at the newest race that came in
int UpgradeAt(const Menu &m);                  // the one that is chosen on the page of Starbase, -1 = none of them
bool LooksAtShip(const Menu &m);               // in the hangar: the line about Starship is chosen
void AnimateMenu(Menu &m, bool inFlight, int sw, int sh, float dt);       // once a frame while it is open
MenuResult UpdateMenu(Menu &m, FlightSetup &f, MissionAudio &audio, bool inFlight, float dt);
void DrawMenu(const Menu &m, const FlightSetup &f, const MissionAudio &audio, bool inFlight, int sw, int sh);

const char *FlightName(int mission, int challenge);
const char *SignsName(int signs);

// ---------- challenge scores ----------
struct ScoreEntry { int challenge, points, planet; };

int ChallengePoints(const Simulation &s);      // 0 = lost it
int AddScore(int challenge, int points, int planet);        // returns the rank, 1 = best, 0 = not in the list
void DrawScoreList(int challenge, int x, int y, int w, int mark);
void DrawChallengeResult(const Simulation &s, int points, int rank, float t, int sw, int sh);
