#pragma once

// A vehicle that comes apart: torn hull panels, fins, flaps and engines that tumble,
// burn, bounce and splash.

#include "vehicle_models.h"
#include "particles.h"
#include "raymath.h"

struct WreckPiece
{
    const Fragment *bit;
    Vector3 pos, vel, axis;
    float spin, life, burn;      // burn = seconds it keeps trailing fire
    Matrix turn;
    bool down;
};

using Wreck = std::vector<WreckPiece>;

// centre = middle of the vehicle, height = its length, rotation as in the flight state.
void BreakUp(Wreck &w, const std::vector<Fragment> &bits, Vector3 centre, float height, float rotation, float roll, Vector3 vel, float force);
void UpdateWreck(Wreck &w, std::vector<Particle> &P, float dt, float gravity, float air, int planet);
void DrawWreck(const Wreck &w, float originY);
