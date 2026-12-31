// What today's flight is, and what has been flown so far.

#include "daily.h"
#include "anomaly.h"
#include "util.h"
#include <cstdio>
#include <ctime>
#include <fstream>
#include <map>

namespace
{
const char *FILE_NAME = "daily.txt";
const int KEEP_DAYS = 400;

std::map<int, int> flown;               // day -> points
bool disk = false;
int pretend = -1;
DailyFlight now;
bool on = false, counts = false, used = false;

// Days since 1970 of a date (Howard Hinnant's days_from_civil), and back.
int DayOf(int y, int m, int d)
{
    y -= m <= 2;
    const int era = (y >= 0 ? y : y - 399) / 400, yoe = y - era * 400;
    const int doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1, doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}
void DateOf(int day, int &m, int &d)
{
    const int z = day + 719468, era = (z >= 0 ? z : z - 146096) / 146097, doe = z - era * 146097;
    const int yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365, doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153;
    d = doy - (153 * mp + 2) / 5 + 1;
    m = mp < 10 ? mp + 3 : mp - 9;
}
std::tm Clock()
{
    const std::time_t t = std::time(nullptr);
    return *std::localtime(&t);
}
void Save()
{
    if (!disk) return;
    while ((int)flown.size() > KEEP_DAYS) flown.erase(flown.begin());
    std::ofstream out(FILE_NAME, std::ios::trunc);
    for (const auto &f : flown) out << f.first << ' ' << f.second << '\n';
}

// The world and the kind of flight. The first is what the dice say; the second is never the same thing two days in a row.
void Pick(int day, int &challenge, int &planet)
{
    const unsigned s = (unsigned)day * 2654435761u;
    const float k = Hash01(s ^ 0x51u), w = Hash01(s ^ 0x9e3u);
    challenge = k < 0.38f ? CHALLENGE_BOOSTER : (k < 0.76f ? CHALLENGE_SHIP : CHALLENGE_GAMES);
    planet = w < 0.40f ? 2 : (w < 0.66f ? 3 : (w < 0.86f ? 1 : 0));
}
void Settle(int day, int &challenge, int &planet)
{
    int c, p, from = day;
    for (Pick(day, challenge, planet); ; --from) { Pick(from - 1, c, p); if (c != challenge) break; }       // back to where this kind of flight began
    Pick(from, c, planet);
    for (int d = from + 1; d <= day; ++d) { Pick(d, c, p); planet = p == planet ? 1 + p % 3 : p; }
}
} // namespace

int DailyToday()
{
    if (pretend >= 0) return pretend;
    const std::tm t = Clock();
    return DayOf(t.tm_year + 1900, t.tm_mon + 1, t.tm_mday);
}
int DailySecondsLeft()
{
    const std::tm t = Clock();
    return std::max(86400 - (t.tm_hour * 3600 + t.tm_min * 60 + t.tm_sec), 0);
}
void SetDailyDay(int day) { pretend = day; }

DailyFlight DailyOf(int day)
{
    DailyFlight f;
    f.day = day;
    f.seed = ((unsigned)day * 2654435761u >> 12) + 1u;
    auto roll = [&](unsigned n) { return Hash01(f.seed * 13u + n * 101u); };
    Settle(day, f.challenge, f.planet);

    const bool air = PLANETS[f.planet].air >= 0.5f;
    f.time = std::min((int)(roll(1) * 4.0f), 3);
    f.weather = f.planet == 0 ? 0 : (f.planet == 1 ? (roll(2) < 0.6f ? 0 : 1) : std::min((int)(roll(2) * 4.0f), 3));
    // The sky says how hard it blows.
    static const float GALE[4] = {0.9f, 1.3f, 1.7f, 2.1f};
    f.wind = GALE[f.weather] + 0.2f * (roll(3) - 0.5f);
    f.fuel = 1.0f - 0.10f * roll(4) * (air ? 1.0f : 0.5f);
    f.level = roll(5) < 0.55f ? 1 : 2;
    f.severity = 0.15f + 0.8f * roll(6);
    if (f.challenge == CHALLENGE_BOOSTER) f.booster = roll(7) < 0.45f ? ANOM_ASCENT_ENGINE : ANOM_LANDING_ENGINE;
    if (f.challenge == CHALLENGE_SHIP && roll(7) < 0.7f) f.ship = SHIP_ANOM_ENGINE;
    return f;
}

const char *DailyDate(int day)
{
    static const char *MONTH[12] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN", "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};
    static char text[4][16];
    static int at = 0;
    int m, d;
    DateOf(day, m, d);
    char *t = text[at = (at + 1) % 4];
    snprintf(t, sizeof text[0], "%d %s", d, MONTH[m - 1]);
    return t;
}
const char *DailyTask(const DailyFlight &d)
{
    return d.challenge == CHALLENGE_BOOSTER ? "LAND BIG RUZ BY HAND" : (d.challenge == CHALLENGE_SHIP ? "LAND RUZSHIP BY HAND" : "THE WHOLE MINIGAME FLIGHT");
}
const char *DailyTrouble(const DailyFlight &d)
{
    if (d.challenge == CHALLENGE_GAMES) return d.level == 2 ? "HARD" : "NORMAL";
    if (d.booster) return AnomalyName(d.booster);
    if (d.ship) return ShipAnomalyName(d.ship);
    return d.fuel < 0.95f ? "SHORT OF PROPELLANT" : "NOTHING BROKEN";
}

void LoadDaily(bool onDisk)
{
    flown.clear();
    disk = onDisk;
    if (!onDisk) return;
    std::ifstream in(FILE_NAME);
    int day, points;
    while (in >> day >> points)
        if (day > 0 && day < 200000 && points >= 0 && points < 1000000) flown[day] = points;
}
int DailyPoints(int day) { const auto f = flown.find(day); return f == flown.end() ? -1 : f->second; }
bool DailyOpen() { return DailyPoints(DailyToday()) < 0; }
int DailyStreak()
{
    int day = DailyToday(), n = 0;
    if (DailyPoints(day) < 0) --day;            // there is still time today
    while (DailyPoints(day) >= 0) { ++n; --day; }
    return n;
}
int DailyBest() { int best = 0; for (const auto &f : flown) best = std::max(best, f.second); return best; }

void BeginDaily(bool start)
{
    on = start;
    used = false;
    counts = start && DailyOpen();
    if (start) now = DailyOf(DailyToday());
}
bool DailyNow() { return on; }
bool DailyCounts() { return on && counts; }
const DailyFlight &DailyFlying() { return now; }

void ApplyDaily(Simulation &s)
{
    if (!on) return;
    s.challengeWind = now.wind;
    s.challengeFuel = now.fuel;
    if (now.challenge == CHALLENGE_GAMES) return;           // there it depends on how it is played
    s.anomalySeed = now.seed;
    SetAnomaly(s, now.booster, now.severity);
    SetShipAnomaly(s, now.ship, now.severity);
}
void DailyLiftoff()
{
    if (!on || used) return;
    used = true;
    if (counts) { flown[now.day] = 0; Save(); }
}
void DailyAgain() { if (used) counts = false; used = false; }
void DailyDone(int points)
{
    if (!on || !counts || !used) return;
    flown[now.day] = std::max(points, 0);
    Save();
}
