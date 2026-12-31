// Money and what it builds.

#include "upgrades.h"
#include "orbit.h"
#include "mars.h"
#include "moon.h"
#include "missions.h"
#include "save_path.h"
#include <deque>
#include <fstream>

namespace
{
const char *FILE_NAME = "starbase.txt";

const UpgradeInfo LIST[UPGRADES] = {
    {"SECOND TOWER", "Clears pad 1 and puts its tower to work: Big Ruz keeps this one, and RuzShip lands in the arms next door.",
     1, {350, 0, 0}, {"BOTH USE ONE TOWER", "RUZSHIP HAS ITS OWN TOWER, +15 M FOR BOTH", "", ""}},
    {"BOOSTER HANGAR", "Stands for more boosters. Choose in the flight setup which one flies. A new one no longer sends the old one to the scrapyard, and if one is lost the next is ready.",
     3, {90, 150, 220}, {"ONE BOOSTER", "TWO BOOSTERS", "THREE BOOSTERS", "FOUR BOOSTERS"}},
    {"TURNAROUND CREW", "Tents, lifts and people who look after a booster between two flights. It wears out more slowly, and every flight of a used one pays more.",
     3, {80, 150, 240}, {"+6% RISK PER FLIGHT", "+4.5% RISK PER FLIGHT", "+3% RISK PER FLIGHT", "+1.5% RISK PER FLIGHT"}},
    {"HEAT SHIELD SHOP", "Every tile is checked before RuzShip flies again: less often something breaks on it.",
     2, {120, 220, 0}, {"35% RISK ON RUZSHIP", "25% RISK ON RUZSHIP", "15% RISK ON RUZSHIP", ""}},
    {"VISITOR STANDS", "People come to watch, pay for it, and cheer when something is caught.",
     3, {60, 130, 220}, {"NOBODY THERE", "3 M PER FLIGHT, 3 M PER CATCH", "6 M PER FLIGHT, 6 M PER CATCH", "9 M PER FLIGHT, 9 M PER CATCH"}},
};

struct Base { int money = 0, level[UPGRADES] = {}; } base;
bool disk = false;
unsigned paid = 0;
int earned = 0;
std::deque<Income> shown;

enum Paid : unsigned { P_LIFTOFF = 1, P_BOOSTER = 2, P_SHIP = 4, P_BOTH = 8, P_SATELLITES = 16, P_DOCKED = 32, P_MOON = 64, P_MARS = 128, P_SEA_B = 256, P_SEA_S = 512, P_STATION = 1024, P_JOBS = 2048, P_HOP = 4096, P_FIRE = 8192, P_SCOPE = 16384 };

void Save()
{
    if (!disk) return;
    std::ofstream out(savepath::Of(FILE_NAME), std::ios::trunc);
    out << base.money;
    for (int l : base.level) out << ' ' << l;
    out << '\n';
}
} // namespace

const UpgradeInfo &UpgradeOf(int up) { return LIST[up]; }

void LoadBase(bool onDisk, int welcome)
{
    base = Base{};
    disk = onDisk;
    if (!onDisk) return;
    std::ifstream in(savepath::Of(FILE_NAME));
    Base b;
    if (!(in >> b.money) || b.money < 0) { base.money = welcome; Save(); return; }
    for (int i = 0; i < UPGRADES; ++i)
    {
        int l;
        if (in >> l) b.level[i] = std::min(std::max(l, 0), LIST[i].levels);         // a file of an older version has fewer
        else break;
    }
    base = b;
}
int Money() { return base.money; }
int LevelOf(int up) { return base.level[up]; }
int PriceOf(int up) { return base.level[up] < LIST[up].levels ? LIST[up].price[base.level[up]] : 0; }
bool Buy(int up)
{
    const int price = PriceOf(up);
    if (price <= 0 || base.money < price) return false;
    base.money -= price;
    ++base.level[up];
    Save();
    return true;
}
void Raise(int up)
{
    if (up < 0 || up >= UPGRADES || base.level[up] >= LIST[up].levels) return;
    ++base.level[up];
    Save();
}
bool AllBuilt()
{
    for (int i = 0; i < UPGRADES; ++i) if (base.level[i] < LIST[i].levels) return false;
    return true;
}
void PretendLevels(const char *digits)
{
    for (int i = 0; i < UPGRADES && digits[i] >= '0' && digits[i] <= '9'; ++i) base.level[i] = std::min(digits[i] - '0', LIST[i].levels);
    base.money = 240;
}

void NewFlightPay() { paid = 0; earned = 0; }
int EarnedNow() { return earned; }
bool TakeIncome(Income &i)
{
    if (shown.empty()) return false;
    i = shown.front();
    shown.pop_front();
    return true;
}
void Earn(int millions, const std::string &what)
{
    if (millions <= 0) return;
    base.money = std::min(base.money + millions, 999999);
    earned += millions;
    shown.push_back({millions, what});
    Save();
}

void WatchPay(const Simulation &s)
{
    auto once = [&](Paid what, bool now) { if (!now || (paid & what)) return false; paid |= what; return true; };
    if (once(P_FIRE, StaticFire(s) && s.fireDone && !s.fireStopped)) Earn(2 + FirePoints(s) / 12, "33 ENGINES TESTED");
    if (!s.launched) return;
    if (once(P_HOP, TestHop(s) && s.shipSplashed && !s.shipCrashed)) Earn(10 + (int)(0.12f * s.shipScore + 0.5f), "LANDED IN ONE PIECE");
    if (once(P_SCOPE, ScopeAge(s) > SCOPE_FREE)) Earn(30, "A TELESCOPE IN ORBIT");
    const int stands = LevelOf(UP_STANDS);
    if (once(P_LIFTOFF, s.missionTime > 4.0f && stands > 0)) Earn(3 * stands, "TICKETS SOLD");
    if (once(P_BOOSTER, s.boosterCaught && !s.boosterMissed))
    {
        Earn(12 + (int)(0.16f * s.boosterScore + 0.5f), "BIG RUZ CAUGHT");
        if (s.anomalyActive) Earn(8, "BROKEN, AND STILL CAUGHT");
        if (s.boosterFlights > 0) Earn(std::min(s.boosterFlights, 10) * (1 + LevelOf(UP_CREW)), "FLOWN BEFORE, FLIES AGAIN");
        Earn(3 * stands, "THE CROWD GOES WILD");
    }
    if (once(P_SHIP, s.shipCaught))
    {
        Earn(14 + (int)(0.18f * s.shipScore + 0.5f), "RUZSHIP CAUGHT");
        if (s.shipAnomalyActive) Earn(8, "BROKEN, AND STILL CAUGHT");
        Earn(3 * stands, "THE CROWD GOES WILD");
    }
    if (once(P_BOTH, s.twoTowers && s.boosterCaught && !s.boosterMissed && s.shipCaught)) Earn(15, "ONE AT EACH TOWER");
    if (once(P_SATELLITES, s.mission == MISSION_STARLINK && SatellitesOut(s) >= SATELLITES)) Earn(20, "TWELVE SATELLITES DELIVERED");
    if (once(P_DOCKED, s.refuelled)) Earn(15, "TANKS FILLED IN ORBIT");
    if (once(P_STATION, s.mission == MISSION_STATION && s.undocked)) Earn(25, "SUPPLIES FOR THE STATION");
    if (once(P_JOBS, s.mission == MISSION_STATION && s.undocked && s.stationJobs > 0)) Earn(5 * s.stationJobs, s.stationJobs == 4 ? "ALL FOUR JOBS ABOARD" : "JOBS DONE ABOARD");
    if (once(P_MOON, MoonMission(s) && s.orbit == ORB_SURFACE)) Earn(40, "ON THE MOON");
    if (once(P_MARS, OnMars(s) && !s.shipRemote)) Earn(60, "ON MARS");
    if (once(P_SEA_B, s.boosterSplashed && !s.boosterCrashed && OverSea(s.planet, s.boosterX))) Earn(5, "SOFT SPLASHDOWN");
    if (once(P_SEA_S, s.shipSplashed && !s.shipCrashed && OverSea(s.planet, s.shipSplashX))) Earn(5, "SOFT SPLASHDOWN");
}
