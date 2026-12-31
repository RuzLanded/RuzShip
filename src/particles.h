#pragma once

// Particle system: smoke, fire, sparks, plasma, vented propellant, debris, explosions.

#include "config.h"

enum ParticleKind { P_SMOKE, P_FIRE, P_DEBRIS, P_CLOUD, P_SPARK, P_PLASMA, P_VENT, P_DIVERTER, P_SPRAY, P_SOOT };

struct Particle
{
    Vector3 pos;
    Vector3 vel;
    float life;
    float maxLife;
    float size;
    ParticleKind kind;
    float warm;   // 0..1 orange tint that fades as the particle ages
    unsigned seed;  // picks the puff shape
};

const size_t MAX_PARTICLES = 6500;

void SpawnParticle(std::vector<Particle> &P, Vector3 pos, Vector3 vel,
                   float life, float size, ParticleKind kind, float warm = 0.0f);

void UpdateParticles(std::vector<Particle> &P, float dt, float g, bool sea, int planet, Vector3 wind);   // sea = water beyond the coast
float AirHold(int planet, float y);         // how much the air at this height brakes smoke and vapour: 1 low down, 0 in space

struct Mover { Vector3 at, vel; };        // fire close to one of these is drawn out along the way it leaves it
void DrawParticles(const std::vector<Particle> &P, const Mover *movers = nullptr, int count = 0);
void DrawDebris(const std::vector<Particle> &P);   // solid pieces, inside geo::BeginFrame

void Explode(std::vector<Particle> &P, Vector3 pos, float scale);

// Ground shockwave for vehicle failures; directional launch wash through the flame diverter.
void Shockwave(std::vector<Particle> &P, Vector3 center, float power);
// Water thrown up: a ring of spray with a column in the middle. len = length of the
// hull that hits the water, along X.
void Splash(std::vector<Particle> &P, Vector3 center, float power, float len = 0.0f);
void DiverterBlast(std::vector<Particle> &P, Vector3 center, float power);
