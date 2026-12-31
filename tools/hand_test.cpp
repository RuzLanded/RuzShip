// Landing Starship by hand in free flight, without a window: people with slow, normal and quick reactions, who
// misjudge heights and speeds, fly hundreds of landings. Once with nothing but tilt and throttle, once with the
// cues on the screen (when to flip, how hard to brake, how far to the side), and once with the landing help.
//   g++ -std=c++17 -O2 -Isrc tools/hand_test.cpp src/aero.cpp src/simulation.cpp src/surfaces.cpp src/stack_flight.cpp src/free_flight.cpp src/landing_help.cpp src/booster_flight.cpp src/ship_flight.cpp src/approach.cpp src/anomaly.cpp src/orbit.cpp src/moon.cpp src/mars.cpp src/util.cpp src/nozzle.cpp -o hand_test.exe -lraylib -lopengl32 -lgdi32 -lwinmm
//   ./hand_test.exe <planet 0-3> [flights] [v = every lost one, or the number of one flight to follow]
#include "free_flight.h"
#include "landing_help.h"
#include "orbit.h"
#include "util.h"
#include <cstdio>
#include <cstdlib>
#include <deque>

namespace
{
struct Seen { float x, y, vx, vy, pitch, omega, fuel, share, stop; int step; };
struct Person { const char *name; float delay, blur, shake; };       // seconds; share by which speeds and heights are misjudged; how unsteady the thumb is
enum Way { BARE, CUES, HELPED, LIGHTLY, ASLEEP, WAYS };       // LIGHTLY: the light help, flip and burn by hand; ASLEEP: the same, but nobody touches anything after the way back
enum From { ABOVE, FAR_OUT, HOP, SPACE, FROMS };    // falling near the tower; thrown far past it; a whole flight from the pad; from 100 km up
const char *WAY[WAYS] = {"tilt and throttle only", "with the cues", "with the landing help", "with the light help", "light help, hands off"}, *FROM[FROMS] = {"falling near the tower", "thrown far out", "from the pad", "from 100 km up"};

float U() { return (float)rand() / RAND_MAX; }
float R(float a, float b) { return a + (b - a) * U(); }
float Gauss() { float s = 0; for (int i = 0; i < 6; ++i) s += U(); return (s - 3.0f) / 0.7071f; }
bool Over(const Simulation &s) { return s.shipCaught || s.shipCrashed || s.shipSplashed; }

Simulation Start(int planet, From from)
{
    Simulation s;
    s.planet = planet; s.gravity = PLANETS[planet].g; s.mission = MISSION_FREE; s.launched = true; s.boosterThrottleCmd = 1.0f;
    if (from == HOP) return s;
    s.separated = s.boosterCaught = true; s.boosterPhase = CAUGHT;
    const float slow = sqrtf(s.gravity / 9.81f);
    if (from == ABOVE) { s.shipY = R(400, 1200); s.shipVelocity = -10 * slow; s.shipX = R(-120, 120); s.shipVX = R(-6, 6) * slow; s.shipFuel = R(30, 60); }
    else if (from == SPACE) { s.shipY = R(8000, 11000); s.shipVelocity = -20 * slow; s.shipX = R(-500, 500); s.shipVX = R(-8, 8) * slow; s.shipFuel = R(40, 60); s.shipPitch = 1.5f; }
    else { s.shipY = R(900, 2500); s.shipVelocity = R(20, 90) * slow; s.shipX = R(100, 600); s.shipVX = R(20, 80) * slow; s.shipFuel = R(50, 80); s.shipPitch = 0.5f; }
    BeginFreeShip(s);
    s.orbitT = 5; s.shipThrottle = 0;
    return s;
}

struct Result { int caught = 0, down = 0, lost = 0, air = 0, stack = 0, flips = 0; float time = 0, fuel = 0; };

void Fly(int planet, const Person &p, Way way, From from, int f, Result &r, bool tell, bool follow)
{
    srand(1000 + f);
    Simulation s = Start(planet, from);
    std::deque<Seen> seen;
    // Without a cue nobody knows how high is high enough: that is a guess, and a different one every time.
    const float guess = way == BARE ? expf(0.45f * Gauss()) : 1.0f, eye = way == BARE ? 0.10f * Gauss() : 0.0f, high = 1.0f + 0.5f * p.blur * Gauss(), fast = 1.0f + 0.5f * p.blur * Gauss();
    const float stage = R(9, 26), leanTo = R(-0.05f, 0.35f), cut = R(1, 6);
    float stick = 0, trig = 0, next = 0, told = 0, began = -1;
    bool flipped = false;
    int i = 0, pressed = 0;
    for (; i < 60000 && !Over(s); ++i)
    {
        seen.push_back({s.shipX, s.shipY, s.shipVX, s.shipVelocity, s.shipPitch, s.shipOmega, s.shipFuel, BrakeShare(s), s.helpStop, s.helpStep});
        if (seen.size() > (size_t)(p.delay * 100)) seen.pop_front();
        const Seen e = seen.front();
        if (!s.separated)
        {
            const float d = WrapAngle((s.missionTime > 6 ? leanTo : 0.0f) - s.boosterRotation - 0.6f * s.boosterOmega);
            s.shipSteer = d > 0.03f ? 1.0f : d < -0.03f ? -1.0f : 0.0f;
            if (s.missionTime > stage && !s.hotStageActive) Separate(s);
        }
        else if (s.missionTime >= next)
        {
            next = s.missionTime + 0.10f;
            const float wobble = p.shake * Gauss() * 0.4f;
            if (from == HOP && s.orbitT < cut) { stick = 0; trig = 0; }
            else if (way == LIGHTLY || way == ASLEEP)
            {
                if (!s.help) HelpSwitch(s, true, true);
                if (e.step == HELP_BACK || e.step == HELP_SLOW) { stick = 0; trig = 1; flipped = false; }
                else if (way == ASLEEP) { stick = trig = 0; }
                else if (e.step == HELP_FALL || e.step == HELP_UP)
                {
                    stick = fabsf(e.x) > 1.0f ? ClampF(-0.35f * e.x, -1.0f, 1.0f) + wobble : 0.0f;
                    trig = 0;
                    if (e.stop - HelpGoal(s) < 26.0f && HelpFlipNow(s)) ++pressed;          // the cue on the screen
                }
                else
                {
                    // Follows the mark next to the throttle, and leans towards the tower.
                    const float h = (e.y - CATCH_HEIGHT) * high, v = e.vy * fast, a = ShipMaxAccel(e.fuel) - s.gravity;
                    float down = -ClampF(sqrtf(std::max(h, 0.0f) * 1.0f * a), 1.5f, 60.0f);
                    if (fabsf(e.x) > 1.2f && fabsf(e.x) < 60.0f && h < 7.0f && h > -2.0f) down = 0.5f * (4.0f - h);
                    trig = ClampF(0.5f + (s.gravity < 5.0f ? 0.25f : 0.125f) * (down - v) + 0.2f * wobble, -0.6f, 1.0f);
                    (void)a;
                    stick = fabsf(e.x) > 1.0f ? ClampF(-0.35f * e.x, -1.0f, 1.0f) + wobble : 0.0f;
                }
            }
            else if (way == HELPED)
            {
                if (!s.help) HelpSwitch(s, true);
                if (e.step == HELP_BACK || e.step == HELP_SLOW) { stick = 0; trig = 1; }
                else
                {
                    // Towards the tower as long as it is not there, that is all.
                    stick = fabsf(e.x) > 1.0f ? ClampF(-0.35f * e.x, -1.0f, 1.0f) + wobble : 0.0f;
                    trig = 0;
                }
            }
            else
            {
                const float a = ShipMaxAccel(e.fuel) - s.gravity, h = (e.y - CATCH_HEIGHT) * high, v = e.vy * fast, x = e.x + eye * std::max(h, 0.0f) + (way == BARE ? 0.8f * Gauss() : 0.0f), thr = s.shipThrottle * ShipMaxAccel(e.fuel);
                const bool air = AirOf(s) > 0.5f;
                float want;
                if (!flipped && v < 0 && h < guess * (-v * (air ? 3.0f : 0.5f) + v * v / a + 8.0f)) flipped = true;
                if (way == CUES && !flipped && v < 0 && e.stop < CATCH_HEIGHT + 12.0f) flipped = true;
                if (!flipped)
                {
                    want = air && v < 5 ? 1.5f + ClampF((-0.10f * x - 0.8f * e.vx) / 9.0f, -0.25f, 0.25f) : 0.0f;
                    trig = -1;
                }
                else
                {
                    want = ClampF((-0.30f * x - 1.0f * e.vx) / std::max(thr, 7.0f), -0.22f, 0.22f);
                    float down = -ClampF(sqrtf(std::max(h, 0.0f) * 0.9f * a / guess), 2.0f, 60.0f);
                    if (way == CUES && fabsf(x) > 1.2f && h < 6.0f) down = 0.5f * (4.0f - h);
                    const float ask = e.pitch > 0.9f ? 0.0f : ClampF((s.gravity + 1.2f * (down - v)) / ShipMaxAccel(e.fuel), 0.0f, 1.0f);
                    trig = ClampF(6.0f * (ask - s.shipThrottle), -1.0f, 1.0f);
                }
                stick = ClampF(3.0f * WrapAngle(want - e.pitch - e.omega * 0.45f) + wobble, -1.0f, 1.0f);
            }
            stick = ClampF(fabsf(stick) < 0.12f ? 0.0f : stick, -1.0f, 1.0f);
        }
        if (s.separated)
        {
            if (began < 0) began = s.missionTime;
            s.shipSteer = stick; s.helpPush = trig;
            if (!s.help && s.orbitT >= (from == HOP ? cut : 0)) s.shipThrottle = ClampF(s.shipThrottle + 0.8f * trig * 0.01f, 0.0f, 1.0f);
        }
        UpdateSimulation(s, 0.01f);
        s.shipExplodeEvent = s.boosterExplodeEvent = false;
        if (follow && s.separated && s.missionTime >= told)
        {
            told = s.missionTime + (s.shipY < 150.0f ? 0.25f : 2.0f);
            printf("t=%6.1f step=%d y=%8.1f x=%8.1f vy=%7.1f vx=%7.1f pitch=%5.2f thr=%.2f fuel=%4.1f impact=%8.0f stop=%7.1f heat=%.2f dmg=%.2f stick=%.2f trig=%.2f\n", s.missionTime, s.helpStep, s.shipY, s.orbS, s.shipVelocity, s.orbVt, s.shipPitch, s.shipThrottleActual, s.shipFuel, s.helpImpact, s.helpStop, s.shipHeat, s.hullDamage, stick, trig);
        }
    }
    r.caught += s.shipCaught; r.down += s.shipSplashed; r.lost += s.shipCrashed && s.orbitT > 0.0f; r.stack += s.shipCrashed && s.orbitT <= 0.0f; r.air += !Over(s);
    r.time += s.missionTime - std::max(began, 0.0f); r.fuel += s.shipFuel; r.flips += pressed > 0;
    if (tell && !s.shipCaught) printf("    flight %d: %s at x %.1f y %.1f, vy %.1f vx %.1f pitch %.2f, step %d, %.0f%% left, damage %.2f, %.0f s\n", f, s.shipCrashed ? "LOST" : s.shipSplashed ? "down on the ground" : "still flying", s.shipX, s.shipY, seen.back().vy, seen.back().vx, seen.back().pitch, s.helpStep, s.shipFuel, s.hullDamage, s.missionTime);
}
} // namespace

int main(int argc, char **argv)
{
    const int planet = argc > 1 ? atoi(argv[1]) : 2, flights = argc > 2 ? atoi(argv[2]) : 200;
    const bool verbose = argc > 3 && argv[3][0] == 'v';
    const bool only = argc > 3 && argv[3][0] == 'l';        // l: just the light help
    const bool full = argc > 3 && argv[3][0] == 'f';        // f: just the full help
    const int just = (verbose || only || full) && argv[3][1] ? atoi(argv[3] + 1) : -1;          // v0 .. v3, l0 .. l3, f0 .. f3: only this start
    const Person people[] = {{"new to it", 0.38f, 0.16f, 0.25f}, {"plays a lot", 0.24f, 0.08f, 0.10f}};
    if (argc > 4)       // <planet> <n> <from 0-2> <flight>: one of them, step by step
    {
        Result r;
        Fly(planet, people[0], argc > 5 ? (Way)atoi(argv[5]) : HELPED, (From)atoi(argv[3]), atoi(argv[4]), r, true, true);
        return 0;
    }
    setvbuf(stdout, nullptr, _IONBF, 0);        // what is done is there, whatever happens to the rest
    int bad = 0;
    for (int from = 0; from < FROMS; ++from)
        for (int way = 0; way < WAYS; ++way)
        {
            if ((only && way < LIGHTLY) || (full && way != HELPED)) continue;
            if ((just >= 0 && from != just) || (from != ABOVE && way != HELPED && way != LIGHTLY && way != ASLEEP)) continue;       // nobody finds the way back by guessing
            for (const Person &p : people)
            {
                Result r;
                for (int f = 0; f < flights; ++f) Fly(planet, p, (Way)way, (From)from, f, r, verbose && way >= HELPED, false);
                printf("planet %d  %-23s %-23s %-12s caught %3d%%  on the ground %3d%%  lost %3d%%  still up %d   (%.0f s, %.0f%% propellant left; %d broke up before staging)\n", planet, FROM[from], WAY[way], p.name, 100 * r.caught / flights, 100 * r.down / flights, 100 * r.lost / flights, r.air, r.time / flights, r.fuel / flights, r.stack);
                if (way == LIGHTLY) printf("           %d%% flipped by the player, the others by the computer at the last moment\n", 100 * r.flips / flights);
                if ((way == HELPED || way == LIGHTLY) && (r.lost * 100 > 2 * flights || r.air)) ++bad;
            }
        }
    printf(bad ? "NOT GOOD ENOUGH: %d\n" : "all good\n", bad);
    return bad != 0;
}
