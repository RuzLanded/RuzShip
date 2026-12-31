// Can every one of the daily flights be won, and is there enough variety in them?
// The same bot as in challenge_test.cpp: it only holds or releases keys, with a human reaction time.
// See the README for how to build it.
//   ./daily_test.exe [days, 365] [reaction time, 0.25] [first day, today]
#include "daily.h"
#include "anomaly.h"
#include "orbit.h"
#include "util.h"
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>

struct Try { bool won = false, handed = false; float score = 0.0f; const char *why = ""; };

static Try Fly(const DailyFlight &d, float react)
{
    const float dt = 0.01f;
    Simulation s;
    s.planet = d.planet; s.gravity = PLANETS[d.planet].g; s.challenge = d.challenge;
    ResetSimulation(s);
    PlanAnomaly(s, 1u);
    ApplyDaily(s);
    s.launched = true;
    const bool booster = d.challenge == CHALLENGE_BOOSTER;
    int up = 0, side = 0;
    float next = 0.0f;
    for (long i = 0; i < 400000; ++i)
    {
        if (s.challengeOn && s.missionTime >= next)
        {
            next = s.missionTime + react;
            const float h = booster ? s.boosterY - BOOSTER_CATCH_Y : s.shipY - CATCH_HEIGHT, vy = booster ? s.boosterVelocity : s.shipVelocity;
            const float x = booster ? s.boosterX : s.shipX, vx = booster ? s.boosterVX : s.shipVX;
            const float a = (booster ? BOOSTER_THRUST : ShipMaxAccel(s.shipFuel)) - s.gravity;
            const float want = -std::max(0.8f, sqrtf(2.0f * 0.38f * a * std::max(h + 0.3f * vy, 0.0f)));
            up = vy < want - 0.2f ? 1 : (vy > want + 2.0f ? -1 : 0);
            const float e = x + 1.0f * vx;
            side = e > 0.35f ? -1 : (e < -0.35f ? 1 : 0);
            if (!booster && (h < 85.0f || vy * vy / (2.0f * std::max(h, 1.0f)) > 0.32f * a) && s.shipPitchTarget > 0.1f) s.shipPitchTarget = 0.0f;
        }
        s.shipSteer = s.boosterSteer = s.shipLift = 0.0f;
        if (s.challengeOn) { (booster ? s.boosterSteer : s.shipSteer) = (float)side; s.thrustKey = (float)up; }
        UpdateSimulation(s, dt);
        if (booster ? (s.boosterCaught || s.boosterCrashed || s.boosterSplashed) : (s.shipCaught || s.shipCrashed || s.shipSplashed)) break;
    }
    Try t;
    t.handed = s.challengeOn;
    t.won = s.challengeOn && (booster ? s.boosterCaught : s.shipCaught);
    t.score = booster ? s.boosterScore : s.shipScore;
    t.why = !s.challengeOn ? "never handed over" : ((booster ? s.boosterFuel : s.shipFuel) <= 0.0f ? "out of propellant" : "crashed");
    return t;
}

int main(int argc, char **argv)
{
    const int days = argc > 1 ? atoi(argv[1]) : 365;
    const float react = argc > 2 ? (float)atof(argv[2]) : 0.25f;
    const int first = argc > 3 ? atoi(argv[3]) : DailyToday();
    std::map<std::string, std::pair<int, int>> by;          // won, flown
    int games = 0, won = 0, flown = 0, twice = 0, never = 0;
    for (int i = 0; i < days; ++i)
    {
        const DailyFlight d = DailyOf(first + i), y = DailyOf(first + i - 1);
        twice += d.challenge == y.challenge && d.planet == y.planet;
        if (i < 8) printf("  %-7s %-27s %-12s time %d sky %d wind %.1f propellant %.2f  %s\n", DailyDate(d.day), DailyTask(d), PLANETS[d.planet].name, d.time, d.weather, d.wind, d.fuel, DailyTrouble(d));
        if (d.challenge == CHALLENGE_GAMES) { ++games; ++by[std::string("MINIGAMES ") + PLANETS[d.planet].name].second; continue; }
        SetDailyDay(d.day);
        BeginDaily(true);
        const Try t = Fly(d, react);
        ++flown; won += t.won; never += !t.handed;
        auto &b = by[std::string(d.challenge == CHALLENGE_BOOSTER ? "BOOSTER   " : "STARSHIP  ") + PLANETS[d.planet].name];
        b.first += t.won; ++b.second;
        if (!t.won) printf("  LOST %-7s %-27s %-12s wind %.1f propellant %.2f  %s: %s\n", DailyDate(d.day), DailyTask(d), PLANETS[d.planet].name, d.wind, d.fuel, DailyTrouble(d), t.why);
    }
    for (const auto &b : by) printf("%-24s %d of %d\n", b.first.c_str(), b.second.first, b.second.second);
    const bool good = never == 0 && twice == 0 && won >= flown * 92 / 100 && (days < 100 || games > days / 8);
    printf("%d days: %d of %d landings won, %d minigame flights, %d never handed over, %d twice in a row   %s\n", days, won, flown, games, never, twice, good ? "all good" : "NOT GOOD");
    return good ? 0 : 1;
}
