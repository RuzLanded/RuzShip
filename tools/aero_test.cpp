// Headless check of the aerodynamics: the air against the tables of the standard atmosphere, and the
// coefficients of the three hulls.
//   g++ -std=c++17 -O2 -Isrc tools/aero_test.cpp src/aero.cpp src/simulation.cpp src/surfaces.cpp src/stack_flight.cpp src/free_flight.cpp src/landing_help.cpp src/booster_flight.cpp src/ship_flight.cpp src/approach.cpp src/anomaly.cpp src/orbit.cpp src/moon.cpp src/mars.cpp src/util.cpp src/nozzle.cpp -o aero_test.exe -lraylib -lopengl32 -lgdi32 -lwinmm
//   ./aero_test.exe
#include "aero.h"
#include <cstdio>

int main()
{
    // Height (m), temperature (K), pressure (Pa), density (kg/m3) of the ISA (ISO 2533 / US Standard Atmosphere 1976).
    const float ISA[][4] = {{0, 288.15f, 101325, 1.2250f}, {5000, 255.65f, 54019.9f, 0.73612f}, {11000, 216.65f, 22632.1f, 0.36392f}, {20000, 216.65f, 5474.89f, 0.088035f},
                            {32000, 228.65f, 868.02f, 0.013225f}, {47000, 270.65f, 110.91f, 0.0014275f}, {71000, 214.65f, 3.9564f, 6.4211e-5f}};
    int wrong = 0;
    for (auto &r : ISA)
    {
        const aero::Air a = aero::At(2, r[0] / 10.0f / aero::AIR_SQUEEZE);
        const float off = std::max(std::max(fabsf(a.temp / r[1] - 1), fabsf(a.press / r[2] - 1)), fabsf(a.rho / r[3] - 1));
        wrong += off > 0.01f;
        printf("ISA %6.0f m: T %.2f K (%.2f)  p %.2f Pa (%.2f)  rho %.6f (%.6f)  sound %.1f m/s  %s\n", r[0], a.temp, r[1], a.press, r[2], a.rho, r[3], a.sound, off > 0.01f ? "WRONG" : "ok");
    }
    for (int p = 1; p < 4; ++p)
    {
        printf("%s\n", PLANETS[p].name);
        for (float y : {0.0f, 100.0f, 200.0f, 400.0f, 700.0f, 1000.0f, 1500.0f, 2000.0f, 3000.0f, 5000.0f})
        {
            const aero::Air a = aero::At(p, y);
            printf("  y %5.0f  rho/rho0 %.3e  T %.0f  sound %.0f | terminal: booster %.1f  ship %.1f units/s | heat at 300: %.0f kW/m2 %.0f C glow %.2f, at 790: %.0f kW/m2 glow %.2f\n", y, a.rho / aero::RHO0, a.temp, a.sound,
                   aero::Terminal(aero::BOOSTER, p, PLANETS[p].g, aero::BOOSTER_MASS, y), aero::Terminal(aero::SHIP, p, PLANETS[p].g, aero::ShipMass(75), y),
                   aero::HeatFlux(p, y, 300) / 1000, aero::WallTemp(p, y, aero::HeatFlux(p, y, 300)) - 273, aero::Glow(p, y, 300), aero::HeatFlux(p, y, 790) / 1000, aero::Glow(p, y, 790));
        }
    }
    const char *NAME[] = {"STACK", "BOOSTER", "SHIP"};
    for (int h = 0; h < 3; ++h) for (float m : {0.3f, 0.95f, 2.5f, 12.0f})
    {
        printf("%s at mach %.2f (centre of mass %.0f m)\n   alpha:", NAME[h], m, aero::BodyOf((aero::Hull)h).cg);
        for (int a = 0; a <= 180; a += 15) printf("%7d", a);
        for (int k = 0; k < 4; ++k)
        {
            printf("\n   %s", k == 0 ? "   CD:" : (k == 1 ? "   CL:" : (k == 2 ? "  L/D:" : "  CoP:")));
            for (int a = 0; a <= 180; a += 15) { const aero::Load l = aero::Shape((aero::Hull)h, a * DEG2RAD, m, 0.8f, 0.8f); printf("%7.2f", k == 0 ? l.cd : (k == 1 ? l.cl : (k == 2 ? l.cl / l.cd : l.cop))); }
        }
        printf("\n");
    }
    // The force must always brake, whatever the attitude, and the lift must not depend on which way is called left.
    for (int h = 0; h < 3; ++h) for (int a = -180; a <= 180; a += 5) for (float v : {5.0f, 40.0f, 200.0f})
    {
        const aero::Load l = aero::On((aero::Hull)h, 2, 300000, 100, v * 0.6f, -v * 0.8f, a * DEG2RAD), n = aero::On((aero::Hull)h, 2, 300000, 100, -v * 0.6f, -v * 0.8f, -a * DEG2RAD);
        if (!(l.drag > 0.0f) || fabsf(l.drag - n.drag) > 0.01f * l.drag || fabsf(l.lift + n.lift) > 0.01f * l.drag + 0.001f || fabsf(l.spin + n.spin) > 0.01f * fabsf(l.spin) + 0.001f) { ++wrong; printf("asymmetric: hull %d alpha %d v %.0f: %f %f | %f %f | %f %f\n", h, a, v, l.drag, n.drag, l.lift, n.lift, l.spin, n.spin); }
    }
    printf("%d wrong\n", wrong);
    return wrong != 0;
}