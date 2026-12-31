// The space program without a window: its files, its rules, and somebody who plays whole careers with the real
// flight physics. Run it in an empty folder: it writes saves/ there.
//
//   program_test files              saving, damaged files, quicksaves, the classic game stays as it is
//   program_test rules              tech tree, contracts, texts, assembly hall
//   program_test lift N             the table of what can be lifted (engines N)
//   program_test career MODE SKILL SEED [FLIGHTS] [v]

#include "program.h"
#include "anomaly.h"
#include "fleet.h"
#include "mars.h"
#include "mars_base.h"
#include "missions.h"
#include "moon.h"
#include "orbit.h"
#include "save_path.h"
#include "upgrades.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace fs = std::filesystem;
using namespace program;

static int bad = 0, checks = 0;
static void Check(bool ok, const char *what) { ++checks; if (!ok) { ++bad; printf("WRONG: %s\n", what); } }
static std::string All(const std::string &file) { std::ifstream in(file, std::ios::binary); std::stringstream s; s << in.rdbuf(); return s.str(); }
static void Put(const std::string &file, const std::string &text) { std::ofstream(file, std::ios::binary | std::ios::trunc) << text; }

struct Flown { float top = 0.0f; double time = 0.0; bool over = false; int news = 0; };
static void Step(Simulation &s)
{
    if (StaticFire(s) && s.counting) s.boosterThrottleCmd = FireGoal(s.fireT + 0.05f);
    UpdateSimulation(s, 0.01f);
    if (CanRush(s)) Rush(s, 50.0 + 0.02 * ToNextEvent(s));
}
static Flown Fly(Simulation &s, unsigned seed, bool science = true)
{
    Flown f;
    News n;
    Ignite(s);
    PlanAnomaly(s, seed);
    s.counting = true; s.countdown = 1.0f;
    for (long i = 0; i < 3000000 && !Over(s); ++i)
    {
        Step(s);
        if (i % 5 == 0) { if (science && s.launched && NewHere(s)) Run(s); while (Watch(s, 0.05f, false, n)) ++f.news; }
    }
    f.over = Over(s); f.time = FlightClock(s);
    for (int i = 0; i < 100; ++i) { UpdateSimulation(s, 0.01f); if (science && NewHere(s)) Run(s); }
    while (Watch(s, 0.05f, false, n)) ++f.news;
    return f;
}
static void OnPad(Simulation &s)
{
    s = Simulation{};
    Prepare(s);
    ResetSimulation(s);
    const FleetBooster b = CurrentBooster();
    s.boosterSerial = b.serial; s.boosterFlights = b.flights;
    s.marsBase = MarsLandings();
    s.twoTowers = LevelOf(UP_TOWER) > 0; s.crewLevel = LevelOf(UP_CREW); s.tileLevel = LevelOf(UP_TILES);
}

// ---------------------------------------------------------------- the files
static int Files()
{
    fs::remove_all("saves");
    Put("starbase.txt", "777 1 2 3 1 2\n"); Put("fleet.txt", "44 9 44 9 41 3\n"); Put("mars.txt", "5\n");
    const std::string a = All("starbase.txt"), b = All("fleet.txt"), c = All("mars.txt");
    LoadBase(true, 40); LoadMarsBase(true);
    Check(Money() == 777 && CurrentBooster().serial == 44 && MarsLandings() == 5, "the classic files are read");
    Check(Saves().empty(), "no programs yet");
    Check(!Create("   ", CAREER, NORMAL) && !On(), "a name is needed");
    Check(!Load("saves/NOBODY") && !On(), "what is not there cannot be loaded");
    Check(Create("My First! program", CAREER, NORMAL), "a new program");
    Check(Get().name == "MY FIRST PROGRAM" && savepath::Folder() == "saves/MY_FIRST_PROGRAM", "its name and folder");
    Check(!Create("my first program", SANDBOX, EASY), "no two of the same name");
    Check(Get().name == "MY FIRST PROGRAM" && Get().mode == CAREER, "and the old one stays");
    Check(LevelOf(UP_TOWER) == 0 && CurrentBooster().serial == 1 && MarsLandings() == 0, "it starts with nothing");

    // Everything in it goes through the file and back.
    State &g = Edit();
    g.money = 4321; g.science = 87; g.fame = 55; g.flights = 12; g.firsts = 0x1a5u; g.tech[T_STACK] = g.tech[T_ARMS] = g.tech[T_WEATHER] = g.tech[T_CABIN] = true; g.level[F_LAB] = 3; g.level[F_HALL] = 2; g.seen[E_CAMERA][P_SEA] = 7;
    g.best[2] = 90; g.people[0].flights = 6; g.people[1].lost = true; g.loans = 2;
    LogLine l; l.number = 12; l.mission = MISSION_HOP; l.booster = CAUGHT_IT; l.ship = WET; l.money = -14; l.science = 9; l.contracts = 1; g.log.push_back(l);
    Design d; d.mission = MISSION_HOP; d.cargo = 65; d.kit = 7; d.crew[0] = 2; d.landing = LANDING_TOWER; d.time = 3; d.weather = 2;
    SetDesign(d);
    Check(Accept(0) && Get().active.size() == 1, "a contract");
    Check(BuyUpgrade(UP_STANDS) && LevelOf(UP_STANDS) == 1 && Get().money < 4321, "an upgrade out of its own money");
    Check(Hire(SCIENTIST), "somebody new");
    const State was = Get();
    const std::string text = All("saves/MY_FIRST_PROGRAM/program.txt");
    Leave();
    Check(!On() && savepath::Folder().empty() && Money() == 777 && LevelOf(UP_STANDS) == 2 && CurrentBooster().serial == 44 && MarsLandings() == 5, "leaving brings the classic game back");
    Check(Load("saves/MY_FIRST_PROGRAM"), "loading");
    const State &n = Get();
    Check(n.name == was.name && n.money == was.money && n.science == 87 && n.fame == was.fame && n.flights == 12 && n.firsts == 0x1a5u && !memcmp(n.tech, was.tech, sizeof n.tech) && !memcmp(n.level, was.level, sizeof n.level) && !memcmp(n.seen, was.seen, sizeof n.seen), "books");
    Check(n.people.size() == 4 && n.people[1].lost && n.people[0].flights == 6 && n.people[3].job == SCIENTIST && n.people[3].name == was.people[3].name, "people");
    Check(n.active.size() == 1 && !memcmp(&n.active[0], &was.active[0], sizeof(Contract)) && n.offers.size() >= was.offers.size(), "contracts");
    Check(n.log.size() == 1 && n.log[0].money == -14 && n.log[0].ship == WET && n.best[2] == 90 && n.loans == 2, "the log");
    Check(n.design.mission == MISSION_HOP && n.design.cargo == 65 && n.design.kit == 7 && n.design.crew[0] == 2 && n.design.landing == LANDING_TOWER && n.design.time == 3 && n.design.weather == 2, "the design");
    Check(LevelOf(UP_STANDS) == 1, "its own upgrades");

    // Damaged files: the one before steps in, and if both are gone it is not loaded.
    Leave();
    Put("saves/MY_FIRST_PROGRAM/program.txt", text.substr(0, text.size() / 2));
    Check(Load("saves/MY_FIRST_PROGRAM"), "half a file: the older one is taken");
    Leave();
    int refused = 0, taken = 0;
    const std::string old = All("saves/MY_FIRST_PROGRAM/program.old");
    fs::create_directories("saves/BROKEN");
    for (int i = 0; i < 3000; ++i)
    {
        std::string t = text;
        if (i < 100) t = t.substr(0, t.size() * (size_t)i / 100);
        else for (int k = 0; k < 1 + i % 3; ++k) t[(size_t)(i * 7919 + k * 104729) % t.size()] = i & 1 ? (char)(48 + (i / 2 + k) % 10) : (char)(33 + (i + k) % 90);        // every other one with a digit: that still looks like a number
        Put("saves/BROKEN/program.txt", t);
        if (!Load("saves/BROKEN")) { ++refused; continue; }
        ++taken;
        const State &q = Get();
        bool fine = q.money >= 0 && q.science >= 0 && q.mode >= 0 && q.mode < MODES && q.skill >= 0 && q.skill < SKILLS && !q.name.empty();
        for (int v : q.level) fine &= v >= 1 && v <= 3;
        for (const Contract &k : q.active) fine &= k.kind >= 0 && k.kind < KINDS && !ContractTask(k).empty();
        fine &= q.design.engines >= 0 && q.design.engines < GRADES && q.design.cargo >= 0 && q.design.cargo <= CargoMost();
        for (int v : q.design.crew) fine &= v >= -1 && v < (int)q.people.size();
        for (const LogLine &k : q.log) fine &= k.mission >= 0 && k.mission < MISSION_COUNT;
        if (!fine) { ++bad; printf("WRONG: damaged file %d taken with nonsense in it\n", i); }
        Leave();
        fs::remove("saves/BROKEN/program.old");
    }
    printf("damaged files: %d refused, %d usable\n", refused, taken);
    Check(refused >= 99, "cut off files are refused");
    fs::remove_all("saves/BROKEN");
    Put("saves/MY_FIRST_PROGRAM/program.txt", text); Put("saves/MY_FIRST_PROGRAM/program.old", old);

    // Quicksaves: the flight goes on exactly as it would have.
    Check(Load("saves/MY_FIRST_PROGRAM"), "loading again");
    d = Get().design; d.crew[0] = -1; SetDesign(d);
    Simulation s; OnPad(s);
    Ignite(s); PlanAnomaly(s, 5); s.counting = true; s.countdown = 1.0f;
    for (int i = 0; i < 6000; ++i) Step(s);
    Run(s);
    Check(KeepFlight(s, 3, 2, 0) && HasFlight(0) && !HasFlight(1), "a quicksave");
    const Flight mid = Now();
    Simulation on = s;
    for (int i = 0; i < 9000; ++i) Step(on);
    Leave();
    Check(Load("saves/MY_FIRST_PROGRAM") && !Now().on, "the program again");
    Simulation t; int hour = 0, sky = 0;
    Check(TakeFlight(t, hour, sky, 0) && hour == 3 && sky == 2 && Now().on && Now().reports == mid.reports && Now().price.All() == mid.price.All(), "the quicksave again");
    for (int i = 0; i < 9000; ++i) Step(t);
    Check(t.shipY == on.shipY && t.shipFuel == on.shipFuel && t.boosterX == on.boosterX && t.missionTime == on.missionTime && t.shipVelocity == on.shipVelocity, "it goes on exactly the same");
    std::string q = All("saves/MY_FIRST_PROGRAM/quicksave.bin");
    int wrong = 0;
    for (int i = 0; i < 200; ++i) { std::string x = q; if (i < 60) x = x.substr(0, x.size() * (size_t)i / 60); else x[(size_t)(i * 7919) % x.size()] ^= (char)(1 + i % 250); Put("saves/MY_FIRST_PROGRAM/quicksave.bin", x); wrong += HasFlight(0) ? 1 : 0; }
    Check(wrong == 0, "a damaged quicksave is refused");
    Put("saves/MY_FIRST_PROGRAM/quicksave.bin", q);
    const int before = Get().money, cost = Now().price.All(), flew = Get().flights;
    Check(Saves().size() == 1 && Saves()[0].money == before, "nothing is in the books while it flies");
    Drop();
    Check(Get().money == before && !HasFlight(0) && !Now().on && Get().flights == flew, "taken back: as if nothing had happened");
    OnPad(s); Fly(s, 5);
    const Report &r = Close(s);
    Check(r.ready && Get().flights == flew + 1 && !Now().on && cost > 0 && r.lines[0].money == -cost, "a flight goes into the books");
    int sum = 0; float know = 0; for (const ReportLine &x : r.lines) { sum += x.money; know += x.science; }
    Check(sum == r.money && fabsf(know - r.science) <= 0.51f, "the sums are right");
    Check(CurrentBooster().flights == (r.booster == CAUGHT_IT ? 1 : 0) && fs::exists("saves/MY_FIRST_PROGRAM/fleet.txt"), "its booster");
    PutAway("saves/MY_FIRST_PROGRAM");
    Check(!On() && Saves().empty() && fs::exists("saves/put away/MY_FIRST_PROGRAM/program.txt"), "put away, not deleted");
    for (int m = 0; m < MODES; ++m) Check(Create(MODE_NAME[m], m, EASY), "one of every kind");
    Check(Saves().size() == 3, "three programs");
    Check(Free() == false || Get().mode == SANDBOX, "sandbox");
    Leave();
    Pretend(CAREER, 2); OnPad(s); Fly(s, 9); Close(s); Raise(UP_STANDS); Leave();
    Check(All("starbase.txt") == a && All("fleet.txt") == b && All("mars.txt") == c, "the classic files were never touched");
    return 0;
}

// ---------------------------------------------------------------- the rules
static int Rules()
{
    int sum = 0;
    for (int t = 0; t < TECHS; ++t)
    {
        const TechInfo &i = TechOf(t);
        sum += i.cost;
        Check(i.col >= 0 && i.col < TECH_COLS, "a column of the tree");
        for (int n : i.needs) Check(n < t && (n < 0 || TechOf(n).col < i.col), "what is needed stands further left");
        for (int o = 0; o < t; ++o) Check(TechOf(o).col != i.col || fabsf(TechOf(o).row - i.row) > 0.65f, "no two in the same place");
    }
    printf("the whole tree: %d science\n", sum);
    int notes = 0;
    float worth = 0.0f, near_ = 0.0f;
    for (int e = 0; e < EXPERIMENTS; ++e) for (int p = 0; p < PLACES; ++p) if (NoteOf(e, p)) { ++notes; worth += WorthOf(e, p, 0); if (p <= P_ORBIT || p == P_HOME || p == P_SEA) near_ += WorthOf(e, p, 0); Check(strlen(NoteOf(e, p)) < 150, "a note is short"); }
    printf("%d notes, all of them together %.0f science, %.0f of it round the Earth\n", notes, worth, near_);
    Check(WorthOf(0, 3, 1) < WorthOf(0, 3, 0) && WorthOf(0, 3, 9) > 0.0f, "less and less");
    for (int stage = 0; stage < 4; ++stage)
    {
        Pretend(CAREER, stage);
        bool kinds[KINDS] = {};
        int least = 9999, most = 0;
        for (int round = 0; round < 400; ++round)
        {
            Edit().offers.clear(); Edit().active.clear();
            Report r; books::Renew(&r);
            Check(Get().offers.size() >= 3, "there is always something to do");
            for (const Contract &c : Get().offers)
            {
                kinds[c.kind] = true; least = std::min(least, c.pay + c.advance); most = std::max(most, c.pay + c.advance);
                Check(c.pay > 0 && c.advance > 0 && c.left > 0 && !ContractTask(c).empty() && *ContractName(c) && *ClientOf(c) && ContractTask(c).size() < 110, "a contract makes sense");
                const int m = MissionFor(c);
                Check(m >= 0 && MissionOpen(m), "it can be flown now");
                Check(c.kind == K_SCIENCE ? NoteOf(c.tool, c.place) != nullptr && Knows(ExperimentOf(c.tool).tech) : c.need <= std::max(100, CargoMost()), "with what is there");
            }
        }
        printf("stage %d: contracts from %d to %d M:", stage, least, most);
        for (int k = 0; k < KINDS; ++k) if (kinds[k]) { Contract c; c.kind = k; printf(" %s,", ContractName(c)); }
        printf("\n");
        // Whatever is asked for in the assembly hall, it is put right.
        for (int i = 0; i < 4000; ++i)
        {
            Design d;
            d.mission = rand() % MISSION_COUNT; d.engines = rand() % GRADES; d.tanks = rand() % GRADES; d.tiles = rand() % GRADES; d.cargo = rand() % 400 - 50; d.kit = (unsigned)rand(); d.landing = rand() % 3;
            for (int &c : d.crew) c = rand() % 7 - 2;
            Fits(d);
            Design e = d;
            Check(Fits(e), "put right once is enough");
            Check(d.cargo >= 0 && d.cargo <= CargoMost() && MissionOpen(d.mission) && GradeOpen(0, d.engines) && GradeOpen(1, d.tanks) && GradeOpen(2, d.tiles), "only what there is");
            Check(BoosterChance(d) >= 0.0f && BoosterChance(d) <= 1.0f && ShipChance(d) >= 0.0f && ShipChance(d) <= 1.0f && PriceOf(d).All() > 0, "chances and prices");
        }
        Leave();
    }
    return 0;
}

// The computer in the assembly hall and the flight have to agree.
static int Lift(int e)
{
    Pretend(SANDBOX, 3);
    for (int f = 0; f < FACILITIES; ++f) Edit().level[f] = 3;
    static const int LIFT[GRADES][GRADES] = {{70, 160, 170}, {90, 200, 250}, {110, 240, 250}};
    for (int t = 0; t < GRADES; ++t) for (int ship = 0; ship < 2; ++ship)
    {
        Design d; d.mission = ship ? MISSION_STATION : MISSION_STARLINK; d.engines = e; d.tanks = t; d.tiles = 1; d.cargo = LIFT[e][t]; d.crew[0] = 0; d.landing = LANDING_AUTO;
        SetDesign(d);
        const Forecast *f = &Ahead(d, 4.0f);
        for (int i = 0; i < 4000 && !f->done; ++i) f = &Ahead(d, 4.0f);
        Simulation s; OnPad(s); s.anomalyMode = ANOMALIES_OFF;
        Fly(s, 3);
        printf("engines %d tanks %d with %d t, mission %d: %.0f%% in orbit, %.0f%% at the end, Super Heavy %d Starship %d, %.0f s\n", e, t, d.cargo, d.mission, f->atOrbit, f->atEnd, f->booster, f->ship, f->takes);
        Check(f->done && f->orbit && f->ship != LOST_IT && f->booster != LOST_IT, "what contracts ask for can be lifted");
        Check(fabsf(s.shipFuel - f->atEnd) < 3.0f, "the forecast is the flight");
        Drop();
    }
    return 0;
}

// ---------------------------------------------------------------- a whole career
static int Career_(int mode, int skill, unsigned seed, int flights, bool loud)
{
    srand(seed);
    char name[32]; snprintf(name, sizeof name, "BOT %d %d %u", mode, skill, seed);
    fs::remove_all(std::string("saves/BOT_") + std::to_string(mode) + "_" + std::to_string(skill) + "_" + std::to_string(seed));
    Check(Create(name, mode, skill), "a new program");
    Edit().dice = seed * 977u + 13u; Edit().offers.clear(); { Report r; books::Renew(&r); }       // the same every time
    int least = 999999, lost = 0, marsAt = -1, doneAt = -1, contracts = 0, stuck = 0;
    int when[TECHS] = {};
    for (int i = 0; i < flights; ++i)
    {
        State &g = Edit();
        // Research: the cheapest first.
        for (bool more = true; more;)
        {
            more = false;
            int best = -1;
            for (int t = 0; t < TECHS; ++t) if (CanLearn(t) && TechOf(t).cost <= g.science && (best < 0 || TechOf(t).cost < TechOf(best).cost)) best = t;
            if (best >= 0) { more = Learn(best); when[best] = i; }
        }
        if (doneAt < 0) { bool all = true; for (bool t : g.tech) all &= t; if (all) doneAt = i; }
        // Buildings: the lab when it is in the way, the pad and the hall when there is a better rocket, the rest when there is plenty.
        if (Career())
        {
            bool open = false; for (int t = 0; t < TECHS; ++t) open |= CanLearn(t);
            const int spare = 90;
            auto build = [&](int f, int keep) { if (PriceOfLevel(f) > 0 && g.money >= PriceOfLevel(f) + keep) Enlarge(f); };
            if (!open) build(F_LAB, 60);
            if (g.tech[T_BLOCK2] && g.level[F_PAD] < 2) build(F_PAD, spare);
            if (g.tech[T_BLOCK3] && g.level[F_PAD] < 3) build(F_PAD, spare);
            if (g.tech[T_WEATHER] && g.level[F_HALL] < 2) build(F_HALL, spare);
            build(F_CONTROL, 200); build(F_DISH, 200); build(F_HALL, 300); build(F_CREW, 350);
            for (int u = 0; u < UPGRADES; ++u) if (::PriceOf(u) > 0 && g.money > ::PriceOf(u) + 300) BuyUpgrade(u);
        }
        // Contracts: the best paid one that the autopilot can do.
        while ((int)g.active.size() < ActiveMost())
        {
            int best = -1;
            for (int o = 0; o < (int)g.offers.size(); ++o)
            {
                const Contract &c = g.offers[(size_t)o];
                if (c.kind == K_HAND_ORBIT || c.kind == K_HAND_LAND || c.kind == K_JOBS || (c.kind == K_DOCK && c.need) || (c.kind == K_REUSE && CurrentBooster().flights < c.need)) continue;
                if (best < 0 || c.pay > g.offers[(size_t)best].pay) best = o;
            }
            if (best < 0 || !Accept(best)) break;
        }
        // The rocket.
        Design d = g.design;
        d.engines = d.tanks = d.tiles = GRADES - 1; d.kit = 0; d.cargo = 0; d.landing = LANDING_AUTO; d.time = 1; d.weather = 0; d.crew[0] = d.crew[1] = d.crew[2] = -1;
        for (int e = EXPERIMENTS - 1, n = 0; e >= 0 && n < KitMost(); --e) if (Knows(ExperimentOf(e).tech)) { d.kit |= 1u << e; ++n; }
        int mission = -1, pick = -1;
        for (int a = 0; a < (int)g.active.size(); ++a) if (pick < 0 || g.active[(size_t)a].left < g.active[(size_t)pick].left) pick = a;
        if (pick >= 0) mission = MissionFor(g.active[(size_t)pick]);
        if (mission < 0 || !MissionOpen(mission))          // whatever brings the most that is new
        {
            for (int m = MISSIONS - 1; m >= 0; --m) { const MissionInfo &x = MissionOf(m); if (MissionOpen(x.mission) && x.mission != MISSION_FREE && x.mission != MISSION_FIRE) { mission = x.mission; if (rand() % 2) break; } }
        }
        d.mission = mission;
        if (Knows(T_CABIN)) d.crew[0] = i % 3;
        for (const Contract &c : g.active)
        {
            if (MissionFor(c) != mission) continue;
            if (c.kind == K_LAUNCH || c.kind == K_HOP || c.kind == K_SATS || c.kind == K_STATION || c.kind == K_MOON || c.kind == K_MARS) d.cargo = std::max(d.cargo, c.need);
            if (c.kind == K_CREW) for (int k = 0; k < c.need; ++k) d.crew[k] = k;
            if (c.when == AT_NIGHT) d.time = 3;
            if (c.when == IN_A_STORM) d.weather = 3;
            if (c.kind == K_SCIENCE && !(d.kit >> c.tool & 1u)) { d.kit = 1u << c.tool; }
        }
        Fits(d);
        // What is too expensive is flown smaller.
        if (NoGo(d) && Career()) { d.engines = d.tanks = d.tiles = 0; Fits(d); }
        if (NoGo(d)) { d.mission = MISSION_TEST_HOP; Fits(d); }
        if (NoGo(d)) { d.mission = MISSION_FIRE; Fits(d); }
        if (const char *no = NoGo(d)) { ++stuck; printf("STUCK at flight %d: %s (money %d)\n", i, no, g.money); break; }
        SetDesign(d);
        Simulation s; OnPad(s);
        const Flown f = Fly(s, seed * 1000u + (unsigned)i);
        if (!f.over) { ++bad; printf("WRONG: flight %d, mission %d never ended\n", i, d.mission); }
        const Report &r = Close(s);
        least = std::min(least, Get().money);
        lost += r.booster == LOST_IT || r.ship == LOST_IT ? 1 : 0;
        contracts += Get().log.back().contracts;
        if (d.mission == MISSION_MARS && r.ship == STAYED && marsAt < 0) marsAt = i;
        if (loud)
        {
            int n = 0; for (bool t : Get().tech) n += t;
            printf("%3d %-17s %s/%s/%s %3d t  B%d S%d  %+4d M %+3d sci %+3d fame | %5d M %4d sci %3d fame  %d techs, %d contracts\n", r.number, InfoOf(r.mission).name, ENGINES[d.engines].name + 7, TANKS[d.tanks].name + 6, TILES[d.tiles].name, d.cargo, r.booster, r.ship, r.money, r.science, r.fame, Get().money, Get().science, Get().fame, n, (int)Get().active.size());
        }
        if (marsAt >= 0 && doneAt >= 0 && !loud) break;
    }
    int n = 0; for (bool t : Get().tech) n += t;
    printf("%s %s seed %u: Mars on flight %d, all research by flight %d (%d of %d), %d flights, %d contracts, %d with a loss, least money %d M, now %d M, %d loans\n", MODE_NAME[mode], SKILL_NAME[skill], seed, marsAt + 1, doneAt, n, TECHS, Get().flights, contracts, lost, least, Get().money, Get().loans);
    printf("   learned before flight:"); for (int t = 1; t < TECHS; ++t) printf(" %s %d,", TechOf(t).name, Get().tech[t] ? when[t] + 1 : -1); printf("\n");
    Check(stuck == 0, "nobody gets stuck");
    if (mode != SANDBOX) Check(marsAt >= 0 && doneAt >= 0, "Mars can be reached");
    const State was = Get();
    Leave();
    Check(Load(std::string("saves/BOT_") + std::to_string(mode) + "_" + std::to_string(skill) + "_" + std::to_string(seed)) && Get().money == was.money && Get().flights == was.flights && Get().log.size() == was.log.size(), "it can be loaded again");
    Leave();
    return 0;
}

int main(int argc, char **argv)
{
    const std::string what = argc > 1 ? argv[1] : "rules";
    auto num = [&](int i, int d) { return argc > i ? atoi(argv[i]) : d; };
    if (what == "files") Files();
    else if (what == "rules") Rules();
    else if (what == "lift") Lift(num(2, 0));
    else if (what == "career") Career_(num(2, 0), num(3, 1), (unsigned)num(4, 1), num(5, 90), argc > 6);
    printf("%s: %d checks, %s\n", what.c_str(), checks, bad ? TextFormat("%d WRONG", bad) : "ALL GOOD");
    return bad ? 1 : 0;
}
