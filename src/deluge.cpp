// V22 launch mount deluge: visible water manifold, high-flow jets and steam plume.
#include "config.h"
#include "util.h"
#include "deluge.h"
#include "renderer.h"

void ResetDeluge(DelugeState &d)
{
    d = DelugeState{};
}

void UpdateDeluge(DelugeState &d, bool counting, float countdown,
                  bool launched, float missionTime, float boosterY, float dt)
{
    if (dt <= 0.0f) return;

    // Start water before ignition (T-4) and latch through the initial launch plume.
    if (!d.started && counting && countdown <= 4.0f)
    {
        d.started = true;
        d.elapsed = 0.0f;
    }
    if (!d.started && launched && missionTime < 1.0f)
    {
        d.started = true;
        d.elapsed = 0.0f;
    }

    if (!d.started) return;

    d.elapsed += dt;
    float target = 1.0f;

    // Hold full flow through the first seconds of liftoff, then ramp down.
    if (launched && (missionTime > 26.0f || boosterY > 180.0f))
    {
        d.shutdown = true;
    }

    if (d.shutdown)
        target = 0.0f;

    float rate = (target > d.flow) ? 1.7f : 0.22f;
    float delta = rate * dt;
    if (fabsf(target - d.flow) <= delta) d.flow = target;
    else d.flow += (target > d.flow ? delta : -delta);

    if (d.shutdown && d.flow <= 0.002f)
        d.flow = 0.0f;
    d.soaked = ClampF(d.soaked + (d.flow > 0.15f ? 0.55f * d.flow : -1.0f / 80.0f) * dt, 0.0f, 1.0f);
}

// Water jets that converge on the engine section.
void DrawDelugeJets(const DelugeState &d, float time)
{
    const float flow = ClampF(d.flow, 0.0f, 1.0f);
    if (flow <= 0.01f) return;

    for (int i = 0; i < 16; ++i)
    {
        const float a = 2.0f * MY_PI * i / 16.0f + 0.12f;
        for (int k = 0; k < 9; ++k)
        {
            const float u = fmodf(k / 9.0f + time * 2.4f + i * 0.13f, 1.0f);
            const float r = LerpF(2.25f, 1.15f, u);
            const float y = DECK_TOP + 0.05f + 1.5f * u * (1.0f - 0.45f * u);
            render::Smoke({r * cosf(a), y, r * sinf(a)}, (0.12f + 0.26f * u) * (0.6f + 0.4f * flow),
                          {214, 232, 244, 255}, flow * (0.75f - 0.45f * u), (unsigned)(i * 37 + k * 11));
        }
    }
}

// Steam leaves the mount through the two flame trenches (+X and -X), then
// billows up. Water alone gives a little mist; the engines turn it into a bank
// of cloud.
void EmitDelugeSteam(std::vector<Particle> &P, const DelugeState &d, float engine,
                     float boosterY, float dt)
{
    const float flow = ClampF(d.flow, 0.0f, 1.0f);
    if (flow <= 0.01f || dt <= 0.0f) return;

    const float power = flow * (0.10f + 0.90f * engine * expf(-std::max(boosterY, 0.0f) / 60.0f));
    const int n = (int)(120.0f * power * dt + RandF(0, 1));
    for (int i = 0; i < n; ++i)
    {
        const float dir = (i + GetRandomValue(0, 1)) % 2 ? 1.0f : -1.0f;
        const float speed = RandF(13.0f, 27.0f) * (0.35f + 0.65f * power);
        SpawnParticle(P, {dir * RandF(6.5f, 15.0f), GROUND_Y + RandF(0.4f, 1.5f), RandF(-1.8f, 1.8f)},
                      {dir * speed, RandF(0.8f, 4.5f), RandF(-4.2f, 4.2f)},
                      RandF(4.0f, 8.5f), RandF(1.2f, 2.5f), P_CLOUD, 0.12f * engine);
    }
    // Tonnes of water turn to steam: from both trenches it boils up and rolls out to all sides, higher than the
    // launch mount and far across the apron, and stays there long after the rocket has gone.
    const float boil = flow * engine * expf(-std::max(boosterY, 0.0f) / 45.0f);
    const int big = (int)(74.0f * boil * dt + RandF(0, 1));
    for (int i = 0; i < big && boil > 0.05f; ++i)
    {
        const float dir = GetRandomValue(0, 1) ? 1.0f : -1.0f, a = RandF(-1.25f, 1.25f), out = RandF(4.0f, 17.0f);
        SpawnParticle(P, {dir * RandF(8.0f, 15.0f), GROUND_Y + RandF(0.8f, 2.4f), RandF(-2.5f, 2.5f)},
                      {dir * out * cosf(a), RandF(1.5f, 9.5f), out * sinf(a)},
                      RandF(9.0f, 18.0f), RandF(1.7f, 3.2f), P_CLOUD, 0.05f * engine);
    }
}
