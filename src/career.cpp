// "Road to Mars" (see career.h).

#include "career.h"
#include "anomaly.h"
#include "menu.h"
#include "mars.h"
#include "mars_base.h"
#include "orbit.h"
#include "pad.h"
#include "ui.h"
#include "util.h"
#include <fstream>

namespace
{
const char *FILE_NAME = "career.txt";
const Color INK = {8, 12, 18, 255}, DIM = {160, 174, 190, 255}, ACCENT = {130, 200, 255, 255}, HILITE = {255, 206, 92, 255}, OKAY = {120, 235, 150, 255};

enum { DAWN, NOON, SUNSET, NIGHT };
enum { CLEAR, CLOUDY, RAIN, STORM };
const int OFF = ANOMALIES_OFF, NO = -1;

const CareerFlight LIST[CAREER_FLIGHTS] = {
    {"FIRST CATCH", "Welcome to RuzBase. The flight computer does this one: watch how it is done, look around, try the cameras.",
     MISSION_HOP, CHALLENGE_NONE, 2, NOON, CLEAR, OFF, NO, NO, 0,
     {{GOAL_BOOSTER, 0, "BIG RUZ CAUGHT"}, {GOAL_SHIP, 0, "RUZSHIP CAUGHT"}, {GOAL_BOTH, 0, "BOTH ON ONE FLIGHT"}}},
    {"YOUR TURN", "Now you. Twelve small games from ignition to the catch, on easy. What you press is what the rockets do.",
     MISSION_HOP, CHALLENGE_GAMES, 2, NOON, CLEAR, OFF, NO, NO, ARCADE_EASY,
     {{GOAL_BOOSTER, 0, "BIG RUZ CAUGHT"}, {GOAL_BOTH, 0, "BOTH CAUGHT"}, {GOAL_GRADE, 'B', "GRADE B OR BETTER"}}},
    {"SATELLITES FOR EVERYONE", "The first job that pays: twelve satellites into a real orbit, and both rockets back in one piece.",
     MISSION_STARLINK, CHALLENGE_NONE, 2, DAWN, CLEAR, OFF, NO, NO, 0,
     {{GOAL_ORBIT, 0, "REACH ORBIT"}, {GOAL_SATELLITES, 0, "TWELVE SATELLITES OUT"}, {GOAL_BOTH, 0, "BOTH CAUGHT"}}},
    {"HANDS ON", "The landing computer has the day off, the storm does not. Bring Big Ruz home yourself.",
     MISSION_HOP, CHALLENGE_BOOSTER, 2, SUNSET, STORM, OFF, NO, NO, 0,
     {{GOAL_BOOSTER, 0, "BIG RUZ IN THE ARMS"}, {GOAL_POINTS, 650, "650 POINTS"}, {GOAL_POINTS, 850, "850 POINTS"}}},
    {"GAS STATION", "Nobody gets to Mars without filling up in orbit. The tanker is waiting. Press {<X>|V} and fly the docking yourself.",
     MISSION_TANKER, CHALLENGE_NONE, 2, NOON, CLOUDY, OFF, NO, NO, 0,
     {{GOAL_DOCK, 0, "DOCK AND FILL UP"}, {GOAL_DOCK_BY_HAND, 8, "DOCK BY HAND (V)"}, {GOAL_BOTH, 0, "BOTH CAUGHT"}}},
    {"BELLY FLOP", "Fifty metres of steel, falling flat. Flip it, light it, and put it between the arms.",
     MISSION_HOP, CHALLENGE_SHIP, 2, NOON, STORM, OFF, NO, NO, 0,
     {{GOAL_SHIP, 0, "RUZSHIP IN THE ARMS"}, {GOAL_POINTS, 650, "650 POINTS"}, {GOAL_POINTS, 850, "850 POINTS"}}},
    {"NIGHT SHIFT", "The whole flight again, at night and at full speed. The crew is watching now.",
     MISSION_HOP, CHALLENGE_GAMES, 2, NIGHT, CLOUDY, OFF, NO, NO, ARCADE_NORMAL,
     {{GOAL_BOOSTER, 0, "BIG RUZ CAUGHT"}, {GOAL_BOTH, 0, "BOTH CAUGHT"}, {GOAL_GRADE, 'A', "GRADE A OR BETTER"}}},
    {"ONE ENGINE SHORT", "Something is going to break today, on both of them. A spare engine has to stand in: watch the computer earn its money.",
     MISSION_HOP, CHALLENGE_NONE, 2, SUNSET, RAIN, ANOMALIES_ALWAYS, ANOM_LANDING_ENGINE, SHIP_ANOM_ENGINE, 0,
     {{GOAL_BOOSTER, 0, "BIG RUZ CAUGHT"}, {GOAL_SHIP, 0, "RUZSHIP CAUGHT"}, {GOAL_BOTH, 0, "BOTH ON ONE FLIGHT"}}},
    {"THE MOON", "The dress rehearsal: two people, one lander, and a long way home. Press {<X>|V} for the last metres if you dare.",
     MISSION_MOON, CHALLENGE_NONE, 2, DAWN, CLEAR, OFF, NO, NO, 0,
     {{GOAL_MOON, 0, "LAND ON THE MOON"}, {GOAL_MOON_BY_HAND, 6, "LAND BY HAND (V)"}, {GOAL_MOON_HOME, 0, "HOME AND CAUGHT"}}},
    {"NO COMPUTER", "Free flight. Tilt it, stage it, find an orbit and find the way back. This is what they sing songs about.",
     MISSION_FREE, CHALLENGE_NONE, 2, NOON, CLEAR, OFF, NO, NO, 0,
     {{GOAL_BOOSTER, 0, "BIG RUZ CAUGHT"}, {GOAL_ORBIT, 0, "REACH ORBIT BY HAND"}, {GOAL_SHIP, 0, "RUZSHIP CAUGHT"}}},
    {"THE LAST TEST", "Everything they can throw at you: hard, fast, and nobody helps. Pass this and the crew boards.",
     MISSION_HOP, CHALLENGE_GAMES, 2, SUNSET, STORM, OFF, NO, NO, ARCADE_HARD,
     {{GOAL_BOOSTER, 0, "BIG RUZ CAUGHT"}, {GOAL_BOTH, 0, "BOTH CAUGHT"}, {GOAL_GRADE, 'A', "GRADE A OR BETTER"}}},
    {"MARS", "Twelve people, two hundred days, one landing. The base has swept the pad. Go.",
     MISSION_MARS, CHALLENGE_NONE, 2, DAWN, CLEAR, OFF, NO, NO, 0,
     {{GOAL_LEAVE_EARTH, 0, "LEAVE THE EARTH"}, {GOAL_MARS, 0, "LAND ON MARS"}, {GOAL_MARS_CENTRE, 1.0f, "IN THE MIDDLE OF THE PAD"}}},
};

int stars[CAREER_FLIGHTS] = {};
bool disk = false;
int now = -1, earned = 0;
float byHand = 0.0f;
OrbitPhase wasOrbit = ORB_NONE;

void Save()
{
    if (!disk) return;
    std::ofstream out(FILE_NAME, std::ios::trunc);
    for (int s : stars) out << s << ' ';
    out << '\n';
}
int Bits(int n) { int k = 0; for (; n; n &= n - 1) ++k; return k; }
int Rank(char g) { return g == 'S' ? 4 : (g == 'A' ? 3 : (g == 'B' ? 2 : (g == 'C' ? 1 : 0))); }

bool Met(const Goal &g, const Simulation &s, const Arcade &a, int points)
{
    const bool booster = s.boosterCaught, ship = s.shipCaught, both = booster && ship;
    switch (g.kind)
    {
        case GOAL_BOOSTER: return booster;
        case GOAL_SHIP: return ship;
        case GOAL_BOTH: return both;
        case GOAL_ORBIT: return s.orbitReached || (s.orbit == ORB_FREE && s.orbitLow > 10500.0f);
        case GOAL_SATELLITES: return SatellitesOut(s) >= SATELLITES;
        case GOAL_DOCK: return s.refuelled;
        case GOAL_DOCK_BY_HAND: return s.orbit == ORB_DOCKED && byHand >= g.need;
        case GOAL_DOCK_SOFT: return s.orbit == ORB_DOCKED && s.dockSpeed <= g.need;
        case GOAL_POINTS: return points >= (int)g.need;
        case GOAL_GRADE: return a.finished && both && Rank(ArcadeGrade(a, s)[0]) >= Rank((char)g.need);
        case GOAL_NO_MISS: { int missed = 0; for (float k : a.score) missed += k >= 0.0f && k < 20.0f; return a.finished && both && missed == 0; }
        case GOAL_MOON: return s.moonLanded;
        case GOAL_MOON_BY_HAND: return s.orbit == ORB_SURFACE && s.moonLanded && byHand >= g.need;
        case GOAL_MOON_HOME: return s.moonLanded && ship;
        case GOAL_LEAVE_EARTH: return s.leftEarth >= 0.0;
        case GOAL_MARS: return s.marsLanded;
        case GOAL_MARS_CENTRE: return s.marsLanded && !s.shipRemote && fabsf(s.shipX) <= g.need;
    }
    return false;
}
} // namespace

const CareerFlight &CareerOf(int i) { return LIST[i]; }
void LoadCareer(bool onDisk)
{
    disk = onDisk;
    for (int &s : stars) s = 0;
    if (!onDisk) return;
    std::ifstream in(FILE_NAME);
    for (int &s : stars) { int v; if (!(in >> v)) break; s = v & 7; }
}
int CareerStars(int i) { return stars[i]; }
int CareerTotal() { int n = 0; for (int s : stars) n += Bits(s); return n; }
bool CareerOpen(int i) { return !disk || i <= 0 || stars[i - 1] || stars[i]; }
bool CareerDone() { for (int s : stars) if (!s) return false; return true; }

void BeginCareer(int i) { now = i; earned = 0; byHand = 0.0f; wasOrbit = ORB_NONE; }
int CareerNow() { return now; }
int CareerEarned() { return earned; }

void WatchCareer(const Simulation &s, const Arcade &a, int points, float dt)
{
    if (now < 0) return;
    if (!s.launched) { earned = 0; byHand = 0.0f; wasOrbit = ORB_NONE; return; }
    // Only what was flown by hand without a break counts.
    if (s.orbit == ORB_RENDEZVOUS || s.orbit == ORB_TOUCHDOWN) byHand = s.autoEntry || s.orbit != wasOrbit ? 0.0f : byHand + dt;
    wasOrbit = s.orbit;
    for (int g = 0; g < CAREER_GOALS; ++g)
        if (!((earned >> g) & 1) && Met(LIST[now].goals[g], s, a, points))
        {
            earned |= 1 << g;
            if (!((stars[now] >> g) & 1)) { stars[now] |= 1 << g; Save(); }
        }
}

bool CareerOver(const Simulation &s, const Arcade &a)
{
    if (now < 0 || !s.launched) return false;
    const bool booster = s.boosterCaught || s.boosterCrashed || s.boosterSplashed, ship = s.shipCaught || s.shipCrashed || (s.shipSplashed && (s.shipSplashT > 4.0f || s.marsLanded));
    switch (LIST[now].challenge)
    {
        case CHALLENGE_BOOSTER: return booster;
        case CHALLENGE_SHIP: return ship;
        case CHALLENGE_GAMES: return a.finished;
        default: return ship && booster && !(s.marsLanded && SinceMars(s) < MARS_DONE);        // first a look round
    }
}

void DrawStar(float x, float y, float r, bool on, float alpha)
{
    const Color c = on ? HILITE : Color{58, 70, 84, 255};
    if (on) DrawCircleGradient({x, y}, r * 2.1f, Fade(HILITE, 0.22f * alpha), Fade(HILITE, 0.0f));
    Vector2 p[12];
    p[0] = {x, y};
    for (int i = 0; i <= 10; ++i)       // anticlockwise, as raylib wants it
    {
        const float a = -MY_PI * 0.5f - i * MY_PI / 5.0f, k = i % 2 ? 0.45f * r : r;
        p[i + 1] = {x + k * cosf(a), y + k * sinf(a)};
    }
    DrawTriangleFan(p, 12, Fade(c, alpha));
}

static void Lines(int x, int y, int step, int size, float alpha, int bits, bool marks)
{
    for (int g = 0; g < CAREER_GOALS; ++g)
    {
        const bool on = (bits >> g) & 1;
        DrawStar(x + 9.0f, y + g * step + size * 0.55f, size * 0.62f, on, alpha);
        UiText(LIST[now].goals[g].text, x + 28, y + g * step, size, Fade(on ? WHITE : (marks ? DIM : WHITE), alpha));
    }
}

void DrawCareerBrief(int sw, int sh, float alpha)
{
    if (now < 0 || alpha <= 0.01f) return;
    const CareerFlight &f = LIST[now];
    const int w = 430, h = 236, x = 28, y = std::max(70, sh / 2 - h / 2 - 40);
    (void)sw;
    DrawRectangle(x, y, w, h, Fade(INK, 0.80f * alpha));
    DrawRectangle(x, y, w, 3, Fade(ACCENT, alpha));
    UiText(TextFormat("ROAD TO MARS   %d / %d", now + 1, CAREER_FLIGHTS), x + 20, y + 16, 14, Fade(ACCENT, alpha));
    UiText(f.name, x + 20, y + 36, 28, Fade(WHITE, alpha));
    const int ty = UiParagraph(pad::Say(f.story), x + 20, y + 74, w - 40, 15, Fade(DIM, alpha));
    (void)ty;
    Lines(x + 20, y + 156, 25, 16, alpha, stars[now], false);
}

void DrawCareerGoals(int x, int y, float alpha)
{
    if (now < 0 || alpha <= 0.01f) return;
    int w = 0;
    for (const Goal &g : LIST[now].goals) w = std::max(w, UiMeasure(g.text, 14));
    w += 46;
    DrawRectangle(x, y, w, 74, Fade(INK, 0.55f * alpha));
    Lines(x + 8, y + 9, 21, 14, alpha, earned, true);
}

void DrawCareerResult(float t, int sw, int sh)
{
    const float in = Smooth01((t - 1.0f) / 0.5f);
    if (now < 0 || in <= 0.0f) return;
    const CareerFlight &f = LIST[now];
    const bool passed = earned != 0, last = now == CAREER_FLIGHTS - 1;
    const int w = 470, h = 286, x = (sw - w) / 2, y = std::max(40, (sh - 138 - h) / 2);
    DrawRectangle(x, y, w, h, Fade(INK, 0.90f * in));
    DrawRectangle(x, y, w, 3, Fade(passed ? HILITE : Color{255, 96, 84, 255}, in));
    if (in < 0.6f) return;
    UiTextCentered(f.name, x + w / 2, y + 18, 26, WHITE);
    UiTextCentered(passed ? (last ? "YOU MADE IT ALL THE WAY" : "FLIGHT COMPLETE") : "NOT THIS TIME", x + w / 2, y + 50, 15, passed ? OKAY : Color{255, 96, 84, 255});
    for (int g = 0; g < CAREER_GOALS; ++g)          // the stars drop in one after the other
    {
        const bool on = (earned >> g) & 1;
        const float k = on ? Smooth01((t - 1.7f - 0.45f * g) / 0.3f) : 1.0f;
        DrawStar(x + w / 2.0f + (g - 1) * 74.0f, y + 104.0f, 26.0f, false);
        if (on && k > 0.0f) DrawStar(x + w / 2.0f + (g - 1) * 74.0f, y + 104.0f, 26.0f * (1.7f - 0.7f * k), true, k);
    }
    Lines(x + 118, y + 148, 25, 16, 1.0f, earned, true);
    const bool next = passed && !last;
    UiTextCentered(pad::Say(next ? "{<A>|ENTER}  NEXT FLIGHT      {<X>|R}  AGAIN      {<MENU>|ESC}  MENU" : "{<X>|R}  AGAIN      {<MENU>|ESC}  MENU"), x + w / 2, y + h - 32, pad::Used() ? 17 : 15, DIM);
}