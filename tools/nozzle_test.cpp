// Checks the engine jet (src/nozzle.cpp) against what is known about Raptor and about gas dynamics.
// See the README for how to build it.

#include "../src/nozzle.h"
#include "../src/aero.h"
#include <cstdio>
#include <cmath>
#include <string>

static int bad = 0;
static void Check(const char *what, float is, float from, float to)
{
    const bool ok = is >= from && is <= to;
    bad += !ok;
    printf("  %-46s %9.3f   (%.3f .. %.3f)  %s\n", what, is, from, to, ok ? "ok" : "WRONG");
}

int main()
{
    using namespace nozzle;
    const float D = 57.29578f;
    printf("Tables for air (gamma 1.4)\n");
    Check("Prandtl-Meyer angle at Mach 2 (26.38)", PrandtlMeyer(2.0f, 1.4f) * D, 26.3f, 26.45f);
    Check("Prandtl-Meyer angle at Mach 5 (76.92)", PrandtlMeyer(5.0f, 1.4f) * D, 76.8f, 77.0f);
    Check("area ratio at Mach 3 (4.235)", AreaRatio(3.0f, 1.4f), 4.22f, 4.25f);
    printf("Raptor\n");
    const Jet sea = Behind(Raptor(false), 1.0f, 101325.0f), high = Behind(Raptor(false), 1.0f, 0.0f), vac = Behind(Raptor(true), 1.0f, 0.0f);
    Check("thrust at sea level (t), real one about 230", sea.thrust / 9806.65f, 210.0f, 245.0f);
    Check("specific impulse at sea level, about 327 s", sea.isp, 315.0f, 340.0f);
    Check("specific impulse in a vacuum, about 350 s", high.isp, 338.0f, 362.0f);
    Check("vacuum engine, about 370 s", vac.isp, 355.0f, 382.0f);
    Check("gain from sea level to space", Gain(0.0f), 1.04f, 1.09f);
    Check("sea level: pressure ratio below 1", sea.ratio, 0.35f, 0.99f);
    Check("sea level: the edge turns inward (deg)", sea.turn * D, -14.0f, 3.0f);
    Check("throttled down it is pinched harder (deg)", (Behind(Raptor(false), 0.5f, 101325.0f).turn - sea.turn) * D, -14.0f, -0.5f);
    Check("vacuum: widest angle (deg)", high.limit * D, 90.0f, 180.0f);
    printf("Climbing on every world\n");
    const char *names[] = {"MOON", "MARS", "EARTH", "SUPER-EARTH"};
    for (int p = 0; p < PLANET_COUNT; ++p)
    {
        float before = -1e9f;
        bool steady = true, matched = false;
        for (float y = 0; y <= 6000; y += 5)
        {
            const Jet j = Behind(Raptor(false), 1.0f, aero::At(p, y).press);
            steady = steady && j.turn >= before - 1e-3f && std::isfinite(j.turn) && std::isfinite(j.grow) && std::isfinite(j.cell) && j.grow > 0.0f;
            before = j.turn; matched = matched || fabsf(j.ratio - 1.0f) < 0.05f;
        }
        Check((std::string(names[p]) + ": opens further all the way up").c_str(), steady, 1, 1);
        if (p >= 2) Check((std::string(names[p]) + ": passes the height it is built for").c_str(), matched, 1, 1);
    }
    printf("\n  Earth: height (m), air (kPa), ratio, edge (deg), radius, cell, core, shocks, thrust (t), isp\n");
    for (float y : {0.0f, 50.0f, 100.0f, 200.0f, 400.0f, 600.0f, 800.0f, 1000.0f, 1500.0f, 2500.0f, 5000.0f})
    {
        const float air = aero::At(2, y).press;
        const Jet j = Behind(Raptor(false), 1.0f, air);
        printf("  %6.0f %9.4f %9.2f %7.1f %7.2f %7.1f %8.1f %6.2f %7.1f %6.1f\n", y * 10, air / 1000, j.ratio, j.turn * D, j.grow, j.cell, j.core, j.shocks, j.thrust / 9806.65f, j.isp);
    }
    printf(bad ? "\n%d WRONG\n" : "\nall good\n", bad);
    return bad;
}
