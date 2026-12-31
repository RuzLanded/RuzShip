// Achievements and paint jobs.

#include "progress.h"
#include "fleet.h"
#include "free_flight.h"
#include "moon.h"
#include "mars.h"
#include "mars_base.h"
#include "career.h"
#include "orbit.h"
#include "daily.h"
#include "upgrades.h"
#include "ui.h"
#include "util.h"
#include "missions.h"
#include <deque>
#include <fstream>

namespace
{
const char *FILE_NAME = "progress.txt";

const AchievementInfo LIST[ACHIEVEMENTS] = {
    {"CHOPSTICKS", "Catch Big Ruz with the tower."},
    {"FULL HOUSE", "Catch both of them on one flight."},
    {"INTERNET FOR ALL", "Deploy all twelve BintangNet satellites."},
    {"TOP IT UP", "Fill the tanks at the tanker."},
    {"ONE SMALL STEP", "Land the lander on the Moon."},
    {"THERE AND BACK", "Come home from the Moon and get caught."},
    {"LOOK, NO COMPUTER", "Fly a free flight and get RuzShip caught."},
    {"STORM CATCHER", "Win the booster challenge."},
    {"BELLY-FLOPPER", "Win the RuzShip challenge."},
    {"ONE-PERSON CREW", "Get both caught in the minigame flight."},
    {"TOP MARKS", "Grade S in the minigame flight."},
    {"TWELVE FOR TWELVE", "Play a whole minigame flight without a miss."},
    {"NERVES OF STEEL", "Get both caught on hard."},
    {"OLD FRIEND", "Fly the same booster five times."},
    {"BENT, NOT BROKEN", "Catch one that has something broken."},
    {"NIGHT SHIFT", "Catch both of them at night."},
    {"RED PLANET", "Catch both of them on Mars."},
    {"GONE SWIMMING", "Put a rocket down softly in the sea."},
    {"MULTIPLANETARY", "Land a RuzShip next to the base on Mars."},
    {"SMALL TOWN, BIG SKY", "Land twelve RuzShips on Mars."},
    {"ROAD TO MARS", "A star on every flight of the career."},
    {"ASTRONOMER", "All thirty-six stars of the career."},
    {"ROOM WITH A VIEW", "Go aboard the space station and come home."},
    {"GHOSTBUSTER", "Beat your own ghost."},
    {"REGULAR", "Fly today's flight five days in a row."},
    {"CITY BUILDER", "Build everything there is at RuzBase."},
    {"TEN KILOMETRES AND BACK", "Land the hop within ten metres of the middle."},
    {"THIRTY-THREE CANDLES", "Grade A or better in the static fire."},
    {"EYES OF GOLD", "See the first picture of the telescope."},
    {"PHOTO FINISH", "Win a race against a friend."},
};
const PaintInfo PAINT_LIST[PAINTS] = {
    {"STEEL", -1}, {"WHITE", DID_FIRST_CATCH}, {"BLACK", DID_NIGHT}, {"RACING RED", DID_STORM}, {"DEEP BLUE", DID_STARLINK},
    {"ORANGE FOAM", DID_TANKER}, {"MOON ROCKET", DID_MOON}, {"HAZARD", DID_BROKEN}, {"SUNSET", DID_GAMES}, {"GOLD", DID_TOP},
    {"MARS DUST", DID_MARS_LANDING}, {"AXOLOTL PINK", DID_MARS_TOWN},
};

struct State { unsigned done = 0; int booster = 0, ship = 0, level = ARCADE_NORMAL; bool disk = false; } st;
std::deque<int> waiting;
float shownT = -1.0f;

void Save()
{
    if (!st.disk) return;
    std::ofstream out(FILE_NAME, std::ios::trunc);
    out << st.done << ' ' << st.booster << ' ' << st.ship << ' ' << st.level << '\n';
}
} // namespace

const AchievementInfo &AchievementOf(int i) { return LIST[i]; }
const PaintInfo &PaintOf(int paint) { return PAINT_LIST[paint]; }

void LoadProgress(bool onDisk)
{
    st = State{};
    st.disk = onDisk;
    if (!onDisk) return;
    std::ifstream in(FILE_NAME);
    State r;
    if (!(in >> r.done >> r.booster >> r.ship >> r.level)) return;
    st.done = r.done & ((1u << ACHIEVEMENTS) - 1u);
    if (r.level >= 0 && r.level < ARCADE_LEVELS) st.level = r.level;
    if (r.booster >= 0 && r.booster < PAINTS && PaintFree(r.booster)) st.booster = r.booster;
    if (r.ship >= 0 && r.ship < PAINTS && PaintFree(r.ship)) st.ship = r.ship;
}

bool Achieved(int i) { return i >= 0 && ((st.done >> i) & 1u); }
int AchievedCount() { int n = 0; for (int i = 0; i < ACHIEVEMENTS; ++i) n += Achieved(i); return n; }
void Achieve(int i)
{
    if (Achieved(i)) return;
    st.done |= 1u << i;
    waiting.push_back(i);
    Save();
}

bool PaintFree(int paint) { return PAINT_LIST[paint].needs < 0 || Achieved(PAINT_LIST[paint].needs); }
int BoosterPaint() { return st.booster; }
int ShipPaint() { return st.ship; }
void SetPaint(bool ship, int paint)
{
    if (!PaintFree(paint)) return;
    (ship ? st.ship : st.booster) = paint;
    Save();
}
int GameLevel() { return st.level; }
void SetGameLevel(int level) { st.level = level; Save(); }

void WatchFlight(const Simulation &s, const Arcade &a, bool counts, bool night)
{
    if (counts && StaticFire(s) && s.fireDone && !s.fireStopped && (GradeFor((float)FirePoints(s))[0] == 'S' || GradeFor((float)FirePoints(s))[0] == 'A')) Achieve(DID_FIRE);
    if (!counts || !s.launched) return;
    if (TestHop(s) && s.shipSplashed && !s.shipCrashed && fabsf(s.shipX - HOP_PAD_X) < 1.0f) Achieve(DID_HOP);
    if (ScopeAge(s) > SCOPE_OPEN + 4.0f) Achieve(DID_SCOPE);
    const bool booster = s.boosterCaught && !s.boosterMissed, ship = s.shipCaught, both = booster && ship;
    if (booster) Achieve(DID_FIRST_CATCH);
    if (both) Achieve(DID_BOTH);
    if (s.mission == MISSION_STARLINK && SatellitesOut(s) >= SATELLITES) Achieve(DID_STARLINK);
    if (s.mission == MISSION_TANKER && s.refuelled) Achieve(DID_TANKER);
    if (s.mission == MISSION_STATION && s.beenAboard && ship) Achieve(DID_STATION);
    if (MoonMission(s) && s.orbit == ORB_SURFACE) Achieve(DID_MOON);
    if (MoonMission(s) && ship) Achieve(DID_RETURN);
    if (FreeMission(s) && ship) Achieve(DID_FREE);
    if (s.challenge == CHALLENGE_BOOSTER && booster) Achieve(DID_STORM);
    if (s.challenge == CHALLENGE_SHIP && ship) Achieve(DID_FLIP);
    if (s.challenge == CHALLENGE_GAMES && a.finished)
    {
        if (both) Achieve(DID_GAMES);
        if (both && a.level == ARCADE_HARD) Achieve(DID_HARD);
        if (ArcadeGrade(a, s)[0] == 'S') Achieve(DID_TOP);
        int played = 0, missed = 0;
        for (float k : a.score) { played += k >= 0.0f; missed += k >= 0.0f && k < 20.0f; }
        if (played == GAMES && missed == 0) Achieve(DID_FLAWLESS);
    }
    if (booster && s.boosterFlights >= 4) Achieve(DID_VETERAN);
    if ((booster && s.anomalyActive) || (ship && s.shipAnomalyActive)) Achieve(DID_BROKEN);
    if (both && night) Achieve(DID_NIGHT);
    if (both && s.planet == 1) Achieve(DID_MARS);
    if (OnMars(s) && !s.shipRemote) Achieve(DID_MARS_LANDING);
    if (OnMars(s) && SinceMars(s) > 1.0f && MarsLandings() >= MARS_PIECES) Achieve(DID_MARS_TOWN);
    if (CareerDone()) Achieve(DID_CAREER);
    if (DailyStreak() >= 5) Achieve(DID_STREAK);
    if (AllBuilt()) Achieve(DID_BASE);
    if (CareerTotal() >= CAREER_FLIGHTS * CAREER_GOALS) Achieve(DID_ALL_STARS);
    if ((s.boosterSplashed && OverSea(s.planet, s.boosterX)) || (s.shipSplashed && OverSea(s.planet, s.shipSplashX))) Achieve(DID_SEA);
}

bool DrawAchieved(float dt, int sw, int y)
{
    if (waiting.empty()) return false;
    const bool fresh = shownT < 0.0f;
    shownT = fresh ? 0.0f : shownT + dt;
    const float in = Smooth01(shownT / 0.35f) * (1.0f - Smooth01((shownT - 5.0f) / 0.4f));
    const int i = waiting.front();
    int paint = -1;
    for (int k = 0; k < PAINTS; ++k) if (PAINT_LIST[k].needs == i) paint = k;
    const char *what = paint >= 0 ? TextFormat("NEW PAINT JOB: %s", PAINT_LIST[paint].name) : LIST[i].what;
    const int w = std::max(330, UiMeasure(what, 15) + 84), h = 66, x = sw - (int)((w + 16) * in);
    DrawRectangle(x, y, w, h, Color{8, 12, 18, 225});
    DrawRectangle(x, y, 4, h, Color{255, 206, 92, 255});
    DrawPoly({x + 36.0f, y + 33.0f}, 5, 18.0f, -90.0f, Color{255, 206, 92, 255});
    DrawPoly({x + 36.0f, y + 33.0f}, 5, 9.0f, 90.0f, Color{8, 12, 18, 255});
    UiText(LIST[i].name, x + 66, y + 13, 20, WHITE);
    UiText(what, x + 66, y + 39, 15, paint >= 0 ? Color{255, 206, 92, 255} : Color{160, 174, 190, 255});
    if (shownT > 5.4f) { waiting.pop_front(); shownT = -1.0f; }
    return fresh;
}
