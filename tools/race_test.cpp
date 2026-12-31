// Races with friends: a flight goes into a file and comes back the same, on another "computer" with
// other upgrades; damaged and made-up files are refused; names are clean. Works in a folder of its own.

#include "../src/race.h"
#include "../src/anomaly.h"
#include "../src/arcade.h"
#include "../src/approach.h"
#include "../src/util.h"
#include "raylib.h"
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>
#include <random>

namespace fs = std::filesystem;
static int bad = 0;
static void Check(bool ok, const char *what) { if (!ok) { ++bad; printf("  FAILED: %s\n", what); } }

// Somebody who lands it, more or less well, or a player of the minigames.
static int Fly(Simulation &s, Arcade &a, float skill, bool look)
{
    unsigned dice = 7; float far = 0; int seen = 0;
    for (long k = 0; k < 200000; ++k)
    {
        const float dt = 0.01f;
        if (s.challenge == CHALLENGE_GAMES)
        {
            const ArcadeInput in = ArcadeBot(a, s, skill, dice);
            UpdateArcade(a, s, in, dt);
            if (a.finished) break;
        }
        else if (s.challengeOn)
        {
            if (s.challenge == CHALLENGE_SHIP) { s.autoEntry = true; s.shipAutoland = true; s.lateralAssist = true; }
            else { s.boosterManual = false; s.lateralAssist = true; }
            if (s.challenge == CHALLENGE_BOOSTER ? s.boosterCaught || s.boosterCrashed || s.boosterSplashed : s.shipCaught || s.shipCrashed || s.shipSplashed) break;
        }
        UpdateSimulation(s, dt);
        ghost::Feed(s);
        if (look) for (int i = 0; i < GHOST_BOTH; ++i) { GhostFrame g; float left; if (ghost::At(s, i, g, left) && left <= 0) { const GhostFrame me = ghost::Now(s, i); far = std::max(far, hypotf(hypotf(g.x - me.x, g.y - me.y), g.z - me.z)); ++seen; } }
    }
    // The robot that plays the minigames remembers things from its last flight: it does not play twice the same way.
    if (look) { printf("    next to its own ghost for %d steps, never more than %.2f apart\n", seen, far); Check(seen > 500, "the ghost is there"); Check(far < 3.0f || s.challenge == CHALLENGE_GAMES, "the same flight in the same place, whatever towers there are"); }
    return s.challenge == CHALLENGE_GAMES ? ArcadeTotal(a) : (int)(10.0f * (s.challenge == CHALLENGE_BOOSTER ? s.boosterScore : s.shipScore));
}
static void Start(Simulation &s, int challenge, int planet, bool towers)
{
    s = Simulation{};
    s.challenge = challenge; s.planet = planet; s.gravity = PLANETS[planet].g; s.twoTowers = towers;
    ResetSimulation(s);
    s.counting = true; s.countdown = COUNTDOWN;
}

// race_test [1 booster | 2 starship | 3 minigames]: without a number all of them, one after the other.
int main(int n, char **args)
{
    const int only = n > 1 ? atoi(args[1]) : 0;
    const fs::path place = fs::temp_directory_path() / ("starship_race_test" + std::to_string(only));
    std::error_code e;
    fs::remove_all(place, e); fs::create_directories(place, e); fs::current_path(place);
    race::Open(true); ghost::Keep(false);
    Check(race::Count() == 0 && race::MyName() == "PILOT", "nothing there at first");

    // ---------- names ----------
    Check(race::CleanName("  mi/lo..\\ 42  ") == "MILO 42", "a clean name");
    Check(race::CleanName("abcdefghijklmnopqrst").size() == race::NAME_MOST, "not too long");
    Check(race::CleanName("%s%n\x01\xff").size() == 2, "nothing strange in it");
    for (const char *c = "Axo 7"; *c; ++c) race::Type(*c);
    Check(race::MyName() == "AXO 7", "typed"); race::Type(8); Check(race::MyName() == "AXO", "one back"); race::NextName(1); race::NextName(-1);
    for (const char *c = "milo"; *c; ++c) race::Type(*c);
    Check(race::MyName() == "MILO", "typed over a call sign");

    // ---------- there and back ----------
    std::string some;
    std::set<std::string> had;
    for (int challenge = CHALLENGE_BOOSTER; challenge < CHALLENGE_COUNT; ++challenge)
        for (int planet = 0; planet < PLANET_COUNT && (!only || only == challenge); ++planet)
        {
            Simulation s; Arcade a;
            Start(s, challenge, planet, false);
            PlanAnomaly(s, 4242u + planet);
            race::Begin(-1); race::Apply(s);
            ghost::Begin("x");
            race::Note(s, 2, 3, ARCADE_NORMAL, 99u);
            if (challenge == CHALLENGE_GAMES) BeginArcade(a, s, ARCADE_NORMAL, -1, 99u);
            const int points = Fly(s, a, 0.8f, false);
            const bool caught = s.boosterCaught || s.shipCaught;
            race::Over(points, caught);
            printf("%s on %s: %d points, %s\n", race::Task({0, challenge}), PLANETS[planet].name, points, caught ? "caught" : "lost");
            if (!race::CanSend()) { Check(!caught, "a caught one can be sent"); continue; }
            Check(race::Send(false), "sent");
            fs::path file; for (const auto &f : fs::directory_iterator("races/mine")) if (f.path().extension() == ".starrace" && had.insert(f.path().filename().string()).second) file = f.path();      // the one that was not there before: several are written in the same tick of the clock
            RaceFlight r;
            Check(race::Read(r, file.string()), "it can be read");
            printf("    %s, %d kB\n", file.filename().string().c_str(), (int)(fs::file_size(file) / 1024));
            Check(r.name == "MILO" && r.run.points == points && r.flight.challenge == challenge && r.flight.planet == planet && r.flight.time == 2 && r.flight.weather == (planet ? 3 : 0), "all of it is there");
            some = file.string();

            // The friend: two towers, another day, and the same hands.
            Check(race::Take(file.string()) == 0 && race::Of(0).id == r.id, "it is the first of the list");
            race::Begin(0);
            Simulation f; Arcade b;
            Start(f, challenge, planet, true);
            PlanAnomaly(f, 777u); race::Apply(f);
            ghost::Against(race::Flying().run, race::Flying().name);
            Check(!strcmp(ghost::Name(), "MILO"), "its name is on it");
            race::Note(f, 2, 3, r.flight.level, r.flight.seed);
            if (challenge == CHALLENGE_GAMES) BeginArcade(b, f, r.flight.level, -1, r.flight.seed);
            const int again = Fly(f, b, 0.8f, true);
            race::Over(again, f.boosterCaught || f.shipCaught);
            Check(abs(again - points) <= (challenge == CHALLENGE_GAMES ? points / 5 : 12), "the same flight gives the same points");
            if (abs(again - points) > 0) printf("    %d and %d points\n", points, again);
            Check(race::BestAgainst(race::Flying()) == again, "the result is kept");
            Check(!ghost::Finish(again + 1000), "a race leaves the own ghost alone");
        }
    race::Begin(-1);
    const int shown = only ? 4 : race::SHOWN;
    Check(race::Count() == shown, "the list shows the newest ones");
    const unsigned first = race::Of(0).id; const int won = race::BestAgainst(race::Of(0));
    race::Open(true);
    int again = -1; for (int i = 0; i < race::Count(); ++i) if (race::Of(i).id == first) again = i;      // several came in the same second: any order
    Check(race::Count() == shown && again >= 0 && race::BestAgainst(race::Of(again)) == won && race::MyName() == "MILO", "still there the next time");
    const auto files = std::distance(fs::directory_iterator("races"), fs::directory_iterator{});
    race::Take(some); race::Take(some);
    Check(std::distance(fs::directory_iterator("races"), fs::directory_iterator{}) == files, "the same one twice is one file");

    // ---------- damaged and made up ----------
    std::ifstream in(some, std::ios::binary);
    const std::string good((std::istreambuf_iterator<char>(in)), {});
    std::mt19937 rng(3);
    auto tried = [&](const std::string &data) { std::ofstream("odd.starrace", std::ios::binary | std::ios::trunc).write(data.data(), (std::streamsize)data.size()); RaceFlight r; return race::Read(r, "odd.starrace"); };
    Check(tried(good), "the good one is good");
    int through = 0;
    for (int i = 0; i < 1500; ++i) { std::string d = good; d[i < 84 ? i : rng() % d.size()] ^= (char)(1 + rng() % 255); through += tried(d); }
    Check(through == 0, "one wrong byte is noticed");
    for (size_t cut : {size_t(0), size_t(3), size_t(83), size_t(84), good.size() / 2, good.size() - 1}) Check(!tried(good.substr(0, cut)), "a cut one is refused");
    Check(!tried(good + "x"), "a longer one too");
    Check(!race::Read(*new RaceFlight, "races") && race::Take("nothing.starrace") < 0, "a folder, or nothing at all");
    // With a check sum that is right, but contents that are not.
    auto forged = [&](size_t at, const void *v, size_t n)
    {
        std::string d = good; std::memcpy(&d[at], v, n); std::memset(&d[80], 0, 4);
        unsigned h = 2166136261u; for (unsigned char c : d) h = (h ^ c) * 16777619u;
        std::memcpy(&d[80], &h, 4); return tried(d);
    };
    const int i9 = 99, neg = -1, much = 2000000; const float nan = NAN, inf = INFINITY, big = 1e9f; const unsigned huge = 0xffffffffu;
    char same[4]; std::memcpy(same, &good[24], 4);
    Check(forged(24, same, 4), "forging itself works");
    for (int f = 0; f < 7; ++f) { Check(!forged(24 + 4 * f, &i9, 4) , "a number that does not exist"); Check(!forged(24 + 4 * f, &neg, 4), "a negative one"); }
    for (int f = 0; f < 3; ++f) { Check(!forged(52 + 4 * f, &nan, 4), "not a number"); Check(!forged(52 + 4 * f, &inf, 4), "endless"); }
    Check(!forged(68, &much, 4) && !forged(68, &neg, 4), "points out of range");
    Check(!forged(72, &huge, 4) && !forged(76, &huge, 4), "more pictures than there are");
    Check(!forged(84 + 32 * 5 + 4, &nan, 4) && !forged(84 + 32 * 5 + 4, &big, 4) && !forged(84 + 32 * 5, &neg, 4), "a way that leads nowhere");
    char evil[16] = "..\\..\\%s%n"; Check(forged(8, evil, 16), "a strange name is cleaned"); { RaceFlight r; race::Read(r, "odd.starrace"); Check(r.name == "SN", "and nothing of it is left"); Check(race::FileName(r).find_first_of("/\\.%") == race::FileName(r).rfind(".starrace"), "nor in the name of the file"); }
    char all[16]; std::memset(all, 'A', 16); Check(forged(8, all, 16), "a name without an end"); { RaceFlight r; race::Read(r, "odd.starrace"); Check(r.name.size() == race::NAME_MOST, "is cut"); }
    fs::current_path(fs::temp_directory_path()); fs::remove_all(place, e);
    printf(bad ? "%d CHECKS FAILED\n" : "ALL GOOD\n", bad);
    return bad > 0;
}