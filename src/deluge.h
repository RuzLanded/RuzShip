#pragma once
#include "config.h"
#include "particles.h"

// Launch-pad water deluge state. Flow is normalized 0..1.
struct DelugeState
{
    float flow = 0.0f;
    float elapsed = 0.0f;
    float soaked = 0.0f;            // how wet it has left the pad, dries slowly
    bool started = false;
    bool shutdown = false;
};

void ResetDeluge(DelugeState &d);
void UpdateDeluge(DelugeState &d, bool counting, float countdown,
                  bool launched, float missionTime, float boosterY, float dt);
void DrawDelugeJets(const DelugeState &d, float time);
void EmitDelugeSteam(std::vector<Particle> &P, const DelugeState &d, float engine,
                     float boosterY, float dt);
