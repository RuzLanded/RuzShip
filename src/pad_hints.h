#pragma once

// What the buttons of the controller do right now, for the bar over the readouts. It says
// the same as the input code in main.cpp: change one, change both.

#include "pad_draw.h"
#include "simulation.h"

struct PadState
{
    bool paused = false, replaying = false, replayPaused = false;
    bool gaming = false, practised = false;     // the minigames have the buttons
    bool landMore = false;                      // free flight: the same landing can be tried again
    bool map = false, byHand = false;           // byHand: free flight, and the player still flies
    bool books = false;                         // a flight of a space program is over
    bool over = false;                          // both are down, X flies again
    bool careerOver = false, nextFlight = false, challengeOver = false, sendable = false;     // sendable: A copies the flight for a friend
    bool followBooster = true, padBooster = false;      // padBooster: stick and triggers fly Super Heavy
    bool zoom = false;                          // the triggers have nothing else to do
    float timeScale = 1.0f;
};

bool PadHandsOffer(const Simulation &s);        // X hands Starship over: from the autopilot to the player or back
std::vector<PadHint> PadHints(const Simulation &s, const PadState &p);
