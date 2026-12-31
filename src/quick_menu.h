#pragma once

// The quick menu of the controller: everything that has a key on the keyboard but no button
// of its own. The flight waits while it is open.

#include "audio.h"
#include "camera.h"
#include "menu.h"
#include "simulation.h"

namespace quick
{
struct Facts
{
    bool inFlight = false, replaying = false, canReplay = false, gaming = false, byHand = false, career = false;
    bool program = false, hard = false, ball = true;         // a flight of a space program; without quicksaves
    bool map = false, autoFrame = true, followBooster = true, aero = false, details = false, stream = false;
    CameraView view = VIEW_DIRECTOR;
};

// What a line does: the key of the keyboard that does it, or one of these. by = left or right.
enum Extra { NEXT_VIEW = 2000, TIME_OF_DAY, WEATHER, VOLUME, BAR, SIGNS, LEVER, SHAKING, BUTTONS, MOVIE, UPSCALE, SCORE, HELPING, PROGRAM_SAVE, PROGRAM_LOAD, PROGRAM_RUN, PROGRAM_BALL };
struct Ask { int key = 0, by = 1; };

void Open(bool on);
bool IsOpen();
void Show(int tab, int line);       // test pictures
Ask Update(const Simulation &s, const FlightSetup &f, const MissionAudio &a, const Facts &w);
void Draw(const Simulation &s, const FlightSetup &f, const MissionAudio &a, const Facts &w, int sw, int sh);
}
