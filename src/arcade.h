#pragma once

// The minigame flight: a whole launch and catch where every big moment is a small game.
// How well it is played decides what the rockets really do: engines that stay dark, a booster
// that comes down in the sea, a damaged heat shield. Time slows down while something is to be
// done and runs ahead in between, where quick calls keep the hands busy. Playing well builds up
// heat: everything gets faster, and worth more.

#include "simulation.h"
#include <string>

enum ArcadeGame
{
    G_IGNITION,     // the 33 engines, ring by ring
    G_MAXQ,         // hold the throttle in the band
    G_STAGING,      // three beats: ship engines, booster off, release
    G_BOOSTBACK,    // engines off when the impact point is on the tower
    G_FAULT,        // something breaks: a row of arrow keys fixes it
    G_BURN,         // light the landing burn at the right height
    G_ARMS,         // close the arms on Super Heavy
    G_ENTRY,        // stay in the corridor
    G_FLIP,         // from the belly-flop to upright
    G_LIGHT,        // and the engines when it gets there
    G_GUIDE,        // centre Starship over the arms in gusts
    G_CATCH,        // close the arms on it
    GAMES
};
enum ArcadeLevel { ARCADE_EASY, ARCADE_NORMAL, ARCADE_HARD, ARCADE_LEVELS };
enum ArcadeSound { SOUND_NONE, SOUND_START, SOUND_KEY, SOUND_PERFECT, SOUND_GOOD, SOUND_OKAY, SOUND_MISS, SOUND_WRONG, SOUND_FANFARE };

struct ArcadeInput
{
    bool press = false, held = false;       // SPACE
    float x = 0.0f, y = 0.0f;               // arrow keys or stick, -1..1
    int arrow = 0;                          // pressed just now: 1 up, 2 right, 3 down, 4 left
};

struct Arcade
{
    bool on = false;
    int level = ARCADE_NORMAL;
    int only = -1;                  // practising just this one
    unsigned seed = 1;

    int game = -1;                  // being played, -1 = none
    float t = 0.0f;                 // real seconds since it started
    float rate = 1.0f;              // pace of time
    float score[GAMES] = {};        // 0..100, -1 = still to come, -2 = left out
    int points = 0, bonus = 0, combo = 0, bestCombo = 0;
    bool finished = false;          // both are down, the sum is made
    float finishedT = 0.0f;         // real seconds since
    bool practised = false;         // the one to practise is over

    // What the last game brought, for the screen.
    std::string verdict, detail;
    int gained = 0;
    float verdictScore = 0.0f, verdictT = 99.0f;
    ArcadeSound sound = SOUND_NONE;     // to be played this frame
    int pitch = 0;                      // of that sound, in steps up
    float impact = 0.0f;                // how hard this frame hits: shakes the picture
    float hitT = 99.0f, hitScore = 0.0f;    // since the last press that was judged

    // Between the games: an arrow comes up and has to be pressed in time.
    float heat = 0.0f;                  // 0..1
    int quick = 0, quickCount = 0, quickHits = 0, quickRun = 0, quickBest = 0;      // quick = the arrow, 0 = none
    bool quickRed = false;              // the other way round
    float quickT = 0.0f, quickLimit = 1.0f, quickWait = 1.0f, quickDoneT = 99.0f;
    bool quickGood = false;
    int quickWas = 0, quickGain = 0;

    // The game that is running.
    int step = 0;
    float part[3] = {-1, -1, -1};
    float zone[3] = {0, 0, 0};
    double from = 0.0;              // mission time it started
    float ideal = 0.0f, last = 0.0f;    // seconds of flight from there: the right moment, and the latest one that still works
    float mark = 0.5f, markV = 0.0f;    // needle, or Starship in the corridor
    float sum = 0.0f, all = 0.0f, out = 0.0f;
    float limit = 0.0f, probe = 0.0f, faultAt = -1.0f, impactSpeed = 0.0f, impactWas = 0.0f, heldFrom = 0.0f;
    int keys[8] = {}, keyCount = 0, keyAt = 0, wrong = 0, fault = 0;
    bool red[8] = {};               // these ask for the opposite
};

const char *ArcadeName(int game);
const char *ArcadeLevelName(int level);
bool ArcadePossible(int game, int planet);      // no max-Q and no belly-flop without air

void BeginArcade(Arcade &a, Simulation &s, int level, int only, unsigned seed);
// Once a frame, before the flight code. dt = real time. Sets a.rate.
void UpdateArcade(Arcade &a, Simulation &s, const ArcadeInput &in, float dt);
bool ArcadeAlmost(Arcade &a, const Simulation &s);      // practice: the wanted game is about to begin

int ArcadeTotal(const Arcade &a);
float ArcadeMultiplier(const Arcade &a);        // grows with the combo
float ArcadeAverage(const Arcade &a);
const char *ArcadeGrade(const Arcade &a, const Simulation &s);

ArcadeInput ArcadeBot(const Arcade &a, const Simulation &s, float skill, unsigned &dice);    // plays by itself, for tests

void DrawArcade(const Arcade &a, const Simulation &s, int sw, int sh);
void DrawArcadeResult(const Arcade &a, const Simulation &s, int rank, float t, int sw, int sh);
