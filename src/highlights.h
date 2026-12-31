#pragma once

// Highlight reel: picks the best moments out of the recorded flight and films them
// from its own camera positions, partly in slow motion.

#include "config.h"
#include "simulation.h"

enum ReelCam { REEL_LIFTOFF, REEL_STAGING, REEL_BOOSTER_CATCH, REEL_ORBIT, REEL_ENTRY, REEL_FLIP, REEL_SHIP_CATCH, REEL_BOOSTER_AWAY, REEL_SHIP_AWAY, REEL_MOON, REEL_MOONWALK, REEL_MARS, REEL_BASE, REEL_TURN };

struct ReelShot
{
    size_t from, to;         // recorded frames
    float speed;             // of time
    ReelCam cam;
    const char *title;
};

struct Reel
{
    std::vector<ReelShot> shots;
    size_t at = 0;
    bool on = false;
    float t = 0.0f;          // seconds into this shot, as watched
    float left = 0.0f;       // seconds until the cut, as watched
    bool film = false;       // it goes into a video: no hints, and a title at the start
    std::string title, line;
};
float ReelSeconds(const Reel &reel, float frameTime);

struct FlightStats { float topSpeed = 0, highest = 0, peakG = 0, time = 0; };

std::vector<ReelShot> FindHighlights(const std::vector<Simulation> &frames, float frameTime);
FlightStats StatsOf(const std::vector<Simulation> &frames);

void ReelCamera(Camera3D &camera, const Reel &reel, const Simulation &s);
void CheerCamera(Camera3D &camera, float k);      // k 0..1: from the usual camera to the tower and the sky
void DrawReel(const Reel &reel, int sw, int sh);
void DrawMissionCard(const Simulation &s, const FlightStats &st, float t, float left, int sw, int sh);