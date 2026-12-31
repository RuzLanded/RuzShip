#pragma once

// Everything drawn over the picture during a flight. The bar at the bottom is in telemetry.h.

#include "config.h"
#include "simulation.h"
#include "telemetry.h"

struct HudInfo
{
    const char *cameraName = "";
    const char *targetName = "";
    float timeScale = 1.0f;
    bool showHelp = false;
    bool showAero = false;          // the panel of aero_view.h has the same place
    bool showDetails = false;     // F3: engineering panel + altitude plot
    int quality = 1;              // 0 fast, 1 high, 2 ultra
    bool muted = false;
    bool music = true;
    bool stream = false;          // F7: broadcast look
    bool noSignal = false;
    bool map = false;             // the big orbit map is open
    bool daily = false;           // it is today's flight
    bool race = false;            // it is a race with a friend
    bool career = false;          // the flight decides the world
    bool cockpit = false;         // the numbers are on the screens in there
    bool pad = false;             // show the buttons of the controller instead of the keys
    int lever = 0;                // the throttle: 1 = it follows the trigger, 2 = it stays where it is until the trigger takes it
    int hands = 0;                // flown by hand, apart from free flight: 1 the booster, 2 the ship
};


void DrawHelp(int sw, int sh);    // the list of keys, or the controller when one is in use
void DrawHUD(const Simulation &s, const HudInfo &info, int sw, int sh);
int HudNotesEnd();      // where the notes at the top left end
