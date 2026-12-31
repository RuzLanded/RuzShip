#pragma once

// The gas behind a rocket engine: how fast and at what pressure it leaves the bell, and what
// the air around it makes of that.
//
//   - Inside the bell: isentropic flow through the area ratio of the nozzle (Mach number and
//     pressure in the exit plane), and from those the thrust F = m' v + (pe - pa) A.
//   - Outside: with less pressure than the air the jet is pinched by an oblique shock at the lip.
//     With more it fans out by the difference of two Prandtl-Meyer angles, until it is as thin as
//     the air around it. In between are the shock diamonds, spaced after Prandtl and Pack.
//   - In a vacuum nothing holds it: a cloud that thins out with the square of the distance, dense
//     along the axis (Simons' model of a rocket plume).
// Pressures in Pa, lengths of a jet in radii of the bell it comes out of.

namespace nozzle
{
struct Engine
{
    const char *name;
    float chamber;              // Pa at full thrust
    float throat, exit;         // diameters (m)
    float gamma, temp, molar;   // of the hot gas: ratio of specific heats, K, kg/mol
    float wall;                 // angle of the bell at its end (rad)
    float share;                // of the ideal thrust that a real one reaches
};
const Engine &Raptor(bool vacuum);

struct Jet
{
    float exitMach = 0, exitPress = 0;      // in the exit plane
    float ratio = 1;                        // exit pressure to that of the air
    float jetMach = 0;                      // once it is as thin as the air
    float turn = 0;                         // of the edge against the axis (rad): > 0 spreads, < 0 pinched
    float grow = 1;                         // radius it would settle at
    float cell = 0;                         // from one shock diamond to the next
    float shocks = 0;                       // how strong those are, 0..1: none when both pressures match
    float core = 0;                         // where the air has mixed in as far as the axis
    float limit = 0;                        // the widest angle any gas gets to (rad)
    float thrust = 0, isp = 0;              // N, s
    bool torn = false;                      // so little pressure left that it comes off the wall of the bell
};
Jet Behind(const Engine &e, float throttle, float air);

float Gain(float air);                      // thrust of a sea level engine against that at sea level on Earth
float PrandtlMeyer(float mach, float gamma);
float AreaRatio(float mach, float gamma);   // of a cross section to that of the throat

// How far a flame gets that burns into the wind (m): as far as its push is stronger.
float Reach(float thrust, float ram);
}
