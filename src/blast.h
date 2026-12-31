#pragma once

// Explosions: a rolling fireball that turns into a column of soot, tanks that go off one
// after the other, a shock wave, burning ground and the black mark that stays behind.

#include "config.h"
#include "renderer.h"
#include "particles.h"

struct Blasts
{
    struct Ball { Vector3 pos, vel; float power, air, age, wind; bool low, small; unsigned seed; };
    struct Later { float in; Vector3 pos, vel; float power; };          // tanks that have not gone off yet
    struct Thump { Vector3 pos; float strength, age; };                 // sound on its way to the camera
    struct Fire { Vector3 pos; float size, left, total; unsigned seed; };
    struct Mark { float x, z, reach, strength; };

    std::vector<Ball> balls;
    std::vector<Later> later;
    std::vector<Thump> thumps;
    std::vector<Fire> fires;
    std::vector<Mark> marks;        // until the next flight
    float embers = 0.0f, embersFor = 0.0f;
};

void ClearBlasts(Blasts &b);

// power: 1 = a Super Heavy with a third of its propellant left. vel = what the wreck was doing.
void Detonate(Blasts &b, std::vector<Particle> &P, Vector3 pos, Vector3 vel, float power, int planet);

// eye = the camera (real position): how long the bang takes to get there. Returns the shaking it brings.
float UpdateBlasts(Blasts &b, std::vector<Particle> &P, float dt, Vector3 eye, float wind, int planet);

void DrawBlasts(const Blasts &b, float time);                                      // before render::FlushSmoke
void BlastLights(const Blasts &b, float time, std::vector<PointLight> &lights);    // the brightest first
void BlastMarks(const Blasts &b);                                                  // hands the scorched ground to the renderer
Vector4 BlastRing(const Blasts &b, const Camera3D &camera, float originY, float aspect);     // for render::Shock
