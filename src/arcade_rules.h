#pragma once

// What the rules of the minigames (arcade.cpp) and their pictures (arcade_draw.cpp) share.

#include "arcade.h"

float ArcadeTiming(const Arcade &a, const Simulation &s);      // real seconds since the right moment, negative = still to come
float ArcadeSweep(const Arcade &a, const Simulation &s);       // ignition: how far the hand has gone round, 0..1
float ArcadeImpact(const Simulation &s);                       // boostback: how far beyond the aim point (the tower, or a little short of it) it would come down
float ArcadeBand(const Arcade &a, float t);                    // max-Q: middle of the band, and half its width
float ArcadeBandHalf(const Arcade &a, float t);
float ArcadeCorridor(const Arcade &a, float t);                // re-entry
float ArcadeCorridorHalf(const Arcade &a, float t);
float ArcadeShield(const Arcade &a);                           // seconds outside it that the heat shield takes
const char *ArcadeFault(const Arcade &a);
float ArcadeTempo(const Arcade &a);                            // how fast everything goes: difficulty and heat
float ArcadeMaxQTime(const Arcade &a);
float ArcadeGust(const Arcade &a, float t);                    // max-Q: a blow that hit within the last moment, -1..1
const char *ArcadeQuickName(const Arcade &a);                  // what the quick call is about
