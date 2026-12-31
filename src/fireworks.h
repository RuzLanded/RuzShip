#pragma once

// Fireworks behind the tower after both vehicles were caught.

#include "config.h"
#include "renderer.h"

struct Fireworks
{
    struct Star { Vector3 pos, vel; float life, maxLife, size; Color color, late; bool willow, crackle; };
    struct Shell { Vector3 pos, vel; float fuse; int kind; Color color, late; };
    struct Flash { Vector3 pos; Color color; float left; };
    std::vector<Star> stars;
    std::vector<Shell> shells;
    std::vector<Flash> flashes;
    float next = 0.0f;
};

void ClearFireworks(Fireworks &f);
// launch 0 = none, 1 = steady, 2 = finale.
void UpdateFireworks(Fireworks &f, float dt, int launch);
void DrawFireworks(const Fireworks &f);                                // before render::FlushGlow
void FireworkLights(const Fireworks &f, std::vector<PointLight> &lights);   // on the pad and the tower