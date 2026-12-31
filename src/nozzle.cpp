// The gas behind a rocket engine (see nozzle.h).

#include "nozzle.h"
#include "util.h"

namespace
{
const float GAS = 8.314f, G0 = 9.80665f, SEA_LEVEL = 101325.0f, LEAST = 0.5f;      // LEAST: below this pressure it makes no difference any more

const nozzle::Engine SEA = {"KOMODO", 30.0e6f, 0.2325f, 1.3625f, 1.165f, 3650.0f, 0.0225f, 0.07f, 0.985f};
const nozzle::Engine VAC = {"KOMODO VACUUM", 30.0e6f, 0.2325f, 2.1467f, 1.165f, 3650.0f, 0.0225f, 0.06f, 0.985f};

// Mach number behind the throat for this area ratio.
float MachAt(float area, float g)
{
    float lo = 1.0f, hi = 30.0f;
    for (int i = 0; i < 40; ++i)
    {
        const float m = 0.5f * (lo + hi);
        (nozzle::AreaRatio(m, g) < area ? lo : hi) = m;
    }
    return 0.5f * (lo + hi);
}
float Drop(float m, float g) { return powf(1.0f + 0.5f * (g - 1.0f) * m * m, -g / (g - 1.0f)); }       // pressure against that in the chamber

// How far a shock that raises the pressure this much bends the flow.
float ShockTurn(float m, float rise, float g)
{
    const float s2 = ClampF(((rise - 1.0f) * (g + 1.0f) / (2.0f * g) + 1.0f) / (m * m), 1.0f / (m * m), 0.98f);
    const float beta = asinf(sqrtf(s2));
    return atanf(2.0f / tanf(beta) * (m * m * s2 - 1.0f) / (m * m * (g + cosf(2.0f * beta)) + 2.0f));
}
}

namespace nozzle
{
const Engine &Raptor(bool vacuum) { return vacuum ? VAC : SEA; }

float PrandtlMeyer(float m, float g)
{
    if (m <= 1.0f) return 0.0f;
    const float k = sqrtf((g + 1.0f) / (g - 1.0f)), r = sqrtf(m * m - 1.0f);
    return k * atanf(r / k) - atanf(r);
}
float AreaRatio(float m, float g)
{
    return powf(2.0f / (g + 1.0f) * (1.0f + 0.5f * (g - 1.0f) * m * m), (g + 1.0f) / (2.0f * (g - 1.0f))) / m;
}

Jet Behind(const Engine &e, float throttle, float air)
{
    Jet j;
    const float g = e.gamma, chamber = e.chamber * ClampF(throttle, 0.2f, 1.2f), area = e.exit * e.exit / (e.throat * e.throat);
    static float mach[2] = {}, of[2] = {};              // the bell never changes: worked out once for each engine
    const int which = &e == &VAC;
    if (of[which] != area) { mach[which] = MachAt(area, g); of[which] = area; }
    j.exitMach = mach[which];
    j.exitPress = chamber * Drop(j.exitMach, g);
    const float out = std::max(air, LEAST);
    j.ratio = j.exitPress / out;
    j.torn = j.ratio < 0.35f;

    // As thin as the air.
    j.jetMach = sqrtf(2.0f / (g - 1.0f) * (powf(chamber / out, (g - 1.0f) / g) - 1.0f));
    j.grow = sqrtf(AreaRatio(j.jetMach, g) / area);
    j.turn = e.wall + (j.ratio >= 1.0f ? PrandtlMeyer(j.jetMach, g) - PrandtlMeyer(j.exitMach, g) : -ShockTurn(j.exitMach, 1.0f / std::max(j.ratio, 0.35f), g));
    j.limit = e.wall + 0.5f * MY_PI * (sqrtf((g + 1.0f) / (g - 1.0f)) - 1.0f) - PrandtlMeyer(j.exitMach, g);
    j.cell = 2.0f * j.grow * 1.306f * sqrtf(std::max(j.jetMach * j.jetMach - 1.0f, 0.0f));
    j.shocks = ClampF(0.9f * sqrtf(fabsf(j.jetMach * j.jetMach - j.exitMach * j.exitMach)) / j.exitMach, 0.0f, 1.0f);
    j.core = 2.0f * j.grow * (4.2f + 1.1f * j.jetMach * j.jetMach);

    // Thrust: the push of the gas, and that of the pressure in the exit plane.
    const float gas = GAS / e.molar, throat = 0.25f * MY_PI * e.throat * e.throat, exit = throat * area;
    const float flow = chamber * throat * sqrtf(g / (gas * e.temp)) * powf(2.0f / (g + 1.0f), (g + 1.0f) / (2.0f * (g - 1.0f)));
    const float speed = sqrtf(2.0f * g / (g - 1.0f) * gas * e.temp * (1.0f - powf(j.exitPress / chamber, (g - 1.0f) / g)));
    j.thrust = e.share * (flow * speed + j.exitPress * exit) - air * exit;
    j.isp = j.thrust / (flow * G0);
    return j;
}

float Gain(float air)
{
    static const float sea = Behind(SEA, 1.0f, SEA_LEVEL).thrust;
    return Behind(SEA, 1.0f, air).thrust / sea;
}

float Reach(float thrust, float ram)
{
    // The jet widens by about a tenth of the way it has gone. Where its push, spread over that
    // circle, is down to the pressure of the wind, it goes no further.
    return ram < 1.0f ? 1.0e6f : sqrtf(thrust / (MY_PI * ram)) / 0.11f;
}
}
