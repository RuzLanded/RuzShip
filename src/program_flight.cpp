// What happens in the air, for a space program: experiments, contracts, records, and the books after the landing (see program.h).

#include "program.h"
#include "anomaly.h"
#include "fleet.h"
#include "free_flight.h"
#include "mars.h"
#include "mars_base.h"
#include "missions.h"
#include "moon.h"
#include "orbit.h"
#include "upgrades.h"
#include "util.h"
#include <cstdint>
#include <cstring>
#include <deque>
#include <filesystem>
#include <fstream>
#include <type_traits>

namespace program
{
namespace
{
Flight g_flight;
Report g_report;
std::deque<News> g_news;

const float LOW_AIR = 600.0f, SPACE = 6000.0f, RECORD = 8000.0f;       // six, sixty and eighty kilometres
const int EARTH = 2;

void Tell(const std::string &head, const std::string &line, int kind) { g_news.push_back({head, line, kind}); }
bool Has(unsigned bits, int i) { return bits >> i & 1u; }
bool Ran(const Flight &f, int e, int p) { for (int i = 0; i < f.reports; ++i) if (f.tool[i] == e && f.place[i] == p) return true; return false; }

int BoosterFate(const Simulation &s)
{
    if (TestHop(s)) return NOT_THERE;
    if (StaticFire(s)) return STAYED;
    return s.boosterCaught ? CAUGHT_IT : s.boosterSplashed ? WET : LOST_IT;         // it tips over in the water afterwards, that is no crash
}
int ShipFate(const Simulation &s, const Flight &f)
{
    if (StaticFire(s)) return NOT_THERE;
    if (OnMars(s)) return STAYED;
    if (s.shipCaught) return CAUGHT_IT;
    if (f.shipHome) return TestHop(s) || !OverSea(s.planet, s.shipSplashX) ? CAUGHT_IT : WET;
    return LOST_IT;
}
int StarsOf(const Design &d, int job)
{
    int n = 0;
    for (int c : d.crew) if (c >= 0 && c < (int)Get().people.size() && Get().people[(size_t)c].job == job) n += Stars(Get().people[(size_t)c]);
    return n;
}
float ScienceBonus(const Design &d) { static const float DISH[3] = {1.0f, 1.1f, 1.2f}; return DISH[Get().level[F_DISH] - 1] * (1.0f + 0.08f * StarsOf(d, SCIENTIST)); }

// ---------------------------------------------------------------- flights on the disk
const uint32_t MAGIC = 0x47525053u, VERSION = 1u;
struct Head { uint32_t magic, version, sim, flight, number; int32_t time, weather; uint32_t sum; };
static_assert(std::is_trivially_copyable<Simulation>::value && std::is_trivially_copyable<Flight>::value, "they are written as they are");

uint32_t Sum(uint32_t h, const void *data, size_t n)
{
    const unsigned char *p = (const unsigned char *)data;
    for (size_t i = 0; i < n; ++i) h = (h ^ p[i]) * 16777619u;
    return h;
}
std::string FlightFile(int slot) { return books::Folder() + (slot ? "/flight.bin" : "/quicksave.bin"); }
struct Kept { bool there = false; Simulation s; Flight f; int time = 1, weather = 0; } g_kept;       // when nothing may be written: tests
} // namespace

Flight &Now() { return g_flight; }
const Report &LastReport() { return g_report; }

void Prepare(Simulation &s)
{
    State &g = Edit();
    Fits(g.design);
    Flight f;
    f.on = true;
    f.design = g.design;
    f.price = PriceOf(g.design);
    f.number = g.flights + 1;
    f.dished = Knows(T_ANTENNA);
    g_flight = f;
    g_news.clear();

    const Design &d = f.design;
    s.mission = d.mission; s.challenge = CHALLENGE_NONE;
    s.planet = EARTH; s.gravity = PLANETS[EARTH].g;
    s.vehicle = VehicleOf(d);
    s.landing = d.landing;
    s.anomalyMode = d.mission == MISSION_FIRE ? ANOMALIES_OFF : ANOMALIES_RANDOM;
    s.boosterPick = s.shipPick = -1; s.severityPick = -1.0f;
    s.boosterChance = BoosterChance(d); s.shipChance = ShipChance(d);
}
void Ignite(Simulation &) { g_flight.started = true; }
void Drop() { g_flight = Flight{}; g_news.clear(); ForgetFlight(0); ForgetFlight(1); }
void AskAgain()
{
    Flight f;
    f.on = true; f.design = g_flight.design; f.price = g_flight.price; f.number = g_flight.number; f.dished = g_flight.dished;
    g_flight = f;
    g_news.clear();
}

// ---------------------------------------------------------------- where it is
int Where(const Simulation &s)
{
    if (!s.launched) return P_PAD;
    if (OnMars(s)) return P_MARS;
    if (s.shipCaught) return P_HOME;
    if (s.shipSplashed) return OverSea(s.planet, s.shipSplashX) ? P_SEA : P_HOME;
    if (s.orbit == ORB_STATION) return P_STATION;
    if (s.orbit == ORB_SURFACE) return P_MOON;
    if (s.luna) return P_MOON_ORBIT;
    if (s.orbit == ORB_OUTBOUND || s.orbit == ORB_HOMEBOUND) return P_AWAY;
    if (s.realm == REALM_SUN) return P_SUN;
    if (s.realm == REALM_MARS) return s.orbit == ORB_ENTRY || s.orbit == ORB_NONE ? P_MARS_AIR : P_SUN;
    const float y = s.separated ? s.shipY : s.stackY;
    if (s.separated && s.shipVelocity < 0.0f && s.shipHeat > 0.25f && y > LOW_AIR) return P_ENTRY;
    if (y < LOW_AIR) return P_LOW;
    if (y < SPACE) return P_HIGH;
    const bool round = s.orbit == ORB_FREE ? s.orbitLow > EntryTop(s.planet) : s.orbitReached && s.orbit != ORB_NONE && s.orbit != ORB_ENTRY;
    return round ? P_ORBIT : P_SPACE;
}
float WorthOf(int tool, int place, int before)
{
    static const float LESS[4] = {1.0f, 0.35f, 0.12f, 0.05f};
    return ExperimentOf(tool).worth * PlaceOf(place).times * LESS[std::min(std::max(before, 0), 3)];
}
static bool Possible(const Flight &f, const Simulation &s, int e, int p)
{
    if (!Has(f.design.kit, e) || !NoteOf(e, p) || Ran(f, e, p) || s.shipCrashed) return false;
    return e != E_CREW || CrewOf(f.design) > 0;
}
int NewHere(const Simulation &s, float *worth)
{
    if (worth) *worth = 0.0f;
    if (!g_flight.on) return 0;
    const int p = Where(s);
    int n = 0;
    for (int e = 0; e < EXPERIMENTS; ++e)
        if (Possible(g_flight, s, e, p)) { ++n; if (worth) *worth += WorthOf(e, p, Get().seen[e][p]) * ScienceBonus(g_flight.design); }
    return n;
}
std::vector<Finding> Run(const Simulation &s)
{
    std::vector<Finding> found;
    if (!g_flight.on) return found;
    const int p = Where(s);
    float all = 0.0f;
    size_t best = 0;
    for (int e = 0; e < EXPERIMENTS; ++e)
    {
        if (!Possible(g_flight, s, e, p) || g_flight.reports >= EXPERIMENTS * PLACES) continue;
        const float w = WorthOf(e, p, Get().seen[e][p]) * ScienceBonus(g_flight.design);
        g_flight.tool[g_flight.reports] = (unsigned char)e; g_flight.place[g_flight.reports] = (unsigned char)p;
        ++g_flight.reports;
        found.push_back({e, p, w});
        all += w;
        if (w > found[best].worth) best = found.size() - 1;
    }
    if (!found.empty())
        Tell(Free() ? std::string(TextFormat("%s: %s", found.size() > 1 ? TextFormat("%d EXPERIMENTS", (int)found.size()) : ExperimentOf(found[0].tool).name, PlaceOf(p).name))
                    : std::string(TextFormat("%s   +%.1f SCIENCE", PlaceOf(p).name, all)), std::string(ExperimentOf(found[best].tool).name) + ": " + NoteOf(found[best].tool, p), 2);
    return found;
}

// ---------------------------------------------------------------- contracts and records
bool Meets(const Contract &c, const Flight &f, const Simulation &s, bool)
{
    const Design &d = f.design;
    if (c.when == AT_NIGHT && d.time != 3) return false;
    if (c.when == IN_A_STORM && d.weather != 3) return false;
    const bool landed = TestHop(s) && f.shipHome && fabsf(s.shipSplashX - HOP_PAD_X) < HOP_PAD_R + 1.0f;
    switch (c.kind)
    {
        case K_FIRE: return StaticFire(s) && f.fire >= c.need;
        case K_HOP: return landed && d.cargo >= c.need;
        case K_LAUNCH: return InfoOf(s.mission).stack && f.top >= RECORD && d.cargo >= c.need;
        case K_BOOSTER: return s.boosterCaught && !TestHop(s);
        case K_SHIP: return s.shipCaught && s.shipScore >= (float)c.need;
        case K_BOTH: return s.boosterCaught && s.shipCaught;
        case K_REUSE: return s.boosterCaught && s.boosterFlights >= c.need;
        case K_SCIENCE: return Ran(f, c.tool, c.place) && (f.shipHome || OnMars(s) || (f.dished && Get().level[F_DISH] >= 2) || StaticFire(s));
        case K_SATS: return s.mission == MISSION_STARLINK && f.sats >= SATELLITES && d.cargo >= c.need;
        case K_HAND_ORBIT: return f.handOrbit;
        case K_HAND_LAND: return f.handLand;
        case K_DOCK: return s.refuelled && (!c.need || f.handDock);
        case K_SCOPE: return ScopeMission(s) && ScopeAge(s) > SCOPE_OPEN;
        case K_CREW: return f.orbit && f.shipHome && CrewOf(d) >= c.need;
        case K_STATION: return StationMission(s) && s.undocked && d.cargo >= c.need;
        case K_JOBS: return StationMission(s) && f.jobs >= c.need;
        case K_MOON: return s.moonLanded && f.shipHome && d.cargo >= c.need;
        case K_MARS: return OnMars(s) && d.cargo >= c.need;
        default: return false;
    }
}
bool Over(const Simulation &s)
{
    if (StaticFire(s)) return s.fireDone;
    if (TestHop(s)) return s.shipSplashed || s.shipCrashed;
    const bool booster = s.boosterCaught || s.boosterCrashed || s.boosterSplashed;
    if (OnMars(s)) return booster && SinceMars(s) > 4.0f;
    return booster && (s.shipCaught || s.shipCrashed || s.shipSplashed);
}
std::string Next(const Simulation &s)
{
    float worth = 0.0f;
    const int n = NewHere(s, &worth);
    return n ? std::string(TextFormat("%d %s FOR %s", n, n == 1 ? "EXPERIMENT" : "EXPERIMENTS", PlaceOf(Where(s)).name)) : std::string();
}

bool Watch(const Simulation &s, float dt, bool byHand, News &news)
{
    Flight &f = g_flight;
    if (!f.on) return false;
    if (f.started)
    {
        const bool stack = InfoOf(s.mission).stack && !StaticFire(s);
        f.lifted |= s.launched; f.parted |= s.separated;
        if (s.launched) f.top = std::max(f.top, s.separated ? s.shipY : s.stackY);
        const bool freeRound = FreeMission(s) && s.orbit == ORB_FREE && s.orbitLow > EntryTop(s.planet) && s.orbitHigh > s.orbitLow - 1.0f;
        f.orbit |= s.orbitReached || freeRound;
        f.handOrbit |= freeRound && byHand;
        if (byHand && s.launched && !s.paused) f.handT += dt;
        // Whoever holds the stick when it happens has done it.
        if (s.orbit == ORB_RENDEZVOUS) f.phaseWas = s.autoEntry ? 0 : 1;
        else if (s.orbit == ORB_TOUCHDOWN) f.phaseWas = s.autoEntry ? 0 : 2;
        if (s.orbit == ORB_DOCKED || s.orbit == ORB_STATION) f.handDock |= f.phaseWas == 1;
        if (s.orbit == ORB_SURFACE) f.handMoon |= f.phaseWas == 2;
        if (s.shipCaught && !f.shipHome) f.handLand = FreeMission(s) && byHand;
        f.shipHome |= s.shipCaught || (s.shipSplashed && !s.shipCrashed);
        f.sats = std::max(f.sats, s.mission == MISSION_STARLINK ? SatellitesOut(s) : 0);
        if (StationMission(s)) f.jobs = std::max(f.jobs, s.stationJobs);
        if (StaticFire(s) && s.fireDone && !s.fireStopped) f.fire = FirePoints(s);

        auto first = [&](int w, bool now)
        {
            if (!now || Has(f.firsts, w) || Has(Get().firsts, w)) return;
            f.firsts |= 1u << w;
            if (!Free()) Tell(FirstOf(w).name, FirstOf(w).what, 0);
        };
        first(W_FIRE, f.fire >= 0);
        first(W_HOP, TestHop(s) && f.shipHome);
        first(W_LAUNCH, stack && s.launched && (s.separated || s.stackY > 60.0f));
        first(W_SPACE, stack && f.top >= RECORD);
        first(W_BOOSTER, stack && s.boosterCaught);
        first(W_AGAIN, stack && s.boosterCaught && s.boosterFlights > 0);
        first(W_ORBIT, f.orbit);
        first(W_CARGO, f.sats >= SATELLITES);
        first(W_HAND, f.handOrbit);
        first(W_DOCK, s.refuelled);
        first(W_SCOPE, ScopeMission(s) && ScopeAge(s) > SCOPE_OPEN);
        first(W_STATION, StationMission(s) && s.orbit == ORB_STATION);
        first(W_MOON, s.moonLanded);
        first(W_MARS, OnMars(s));
        first(W_SHIP, s.shipCaught);
        first(W_PEOPLE, CrewOf(f.design) > 0 && f.top >= RECORD && f.shipHome);
        first(W_MOON_HOME, s.moonLanded && f.shipHome);

        const auto &active = Get().active;
        for (size_t i = 0; i < active.size() && i < 32; ++i)
            if (!Has(f.told, (int)i) && Meets(active[i], f, s, false))
            {
                f.told |= 1u << i;
                Tell(std::string("CONTRACT DONE: ") + ContractName(active[i]), std::string(ClientOf(active[i])) + TextFormat(" PAYS %d M", active[i].pay), 1);
            }
        if (Knows(T_LAB) && s.launched && NewHere(s) > 0) Run(s);
    }
    if (g_news.empty()) return false;
    news = g_news.front();
    g_news.pop_front();
    return true;
}

// ---------------------------------------------------------------- the books
const Report &Close(const Simulation &s)
{
    State &g = Edit();
    Flight f = g_flight;
    Report r;
    if (!f.on) { g_report = r; return g_report; }
    News rest;
    for (int i = 0; i < 40 && Watch(s, 0.0f, false, rest); ++i) {}         // whatever happened in the last moment
    f = g_flight;
    const bool career = Career(), earns = !Free();
    const Design &d = f.design;
    r.ready = true; r.number = f.number; r.mission = s.mission;
    r.booster = BoosterFate(s); r.ship = ShipFate(s, f);
    float science = 0.0f;
    auto line = [&](const std::string &text, int money, float know, int fame, int tone)
    {
        ReportLine l; l.text = text; l.money = career ? money : 0; l.science = earns ? know : 0.0f; l.fame = career ? fame : 0; l.tone = tone;
        r.lines.push_back(l);
        r.money += l.money; science += l.science; r.fame += l.fame;
    };
    static const char *const HOW[] = {"", "CAUGHT", "SPLASHED DOWN", "LOST", "STAYED THERE"};
    const bool stack = InfoOf(s.mission).stack;

    if (career) line("BUILDING IT AND FILLING IT UP", -f.price.All(), 0, 0, 0);
    if (stack) line(std::string("BIG RUZ ") + HOW[r.booster], r.booster == CAUGHT_IT ? (int)(0.92f * f.price.booster + 0.5f) : r.booster == WET ? f.price.booster / 4 : 0, 0, r.booster == CAUGHT_IT ? 1 : r.booster == LOST_IT ? -1 : 0, r.booster == LOST_IT ? 2 : r.booster == CAUGHT_IT ? 1 : 0);
    if (r.ship != NOT_THERE)
        line(std::string("RUZSHIP ") + (TestHop(s) && r.ship == CAUGHT_IT ? "LANDED" : HOW[r.ship]), r.ship == CAUGHT_IT ? (int)(0.92f * (f.price.ship + f.price.kit) + 0.5f) : r.ship == WET ? (f.price.ship + f.price.kit) / 4 : 0, 0, r.ship == CAUGHT_IT ? 1 : r.ship == LOST_IT ? -2 : 0, r.ship == LOST_IT ? 2 : r.ship == LOST_IT ? 2 : r.ship == WET ? 0 : 1);
    else if (s.fireDone && !s.fireStopped) line(TextFormat("%d%% OF THE FIRE ON THE GREEN LINE", f.fire), 0, 0, 0, 1);
    else if (StaticFire(s)) line("THE FIRE WAS STOPPED BY THE COMPUTER", 0, 0, 0, 2);

    // What somebody else pays for.
    int done = 0;
    const float byHand = f.handT > 20.0f ? 1.0f + 0.08f * StarsOf(d, PILOT) : 1.0f;
    for (size_t i = 0; i < g.active.size();)
    {
        const Contract c = g.active[i];
        if (!Meets(c, f, s, true)) { ++i; continue; }
        line(std::string("CONTRACT: ") + ContractName(c) + ", " + ClientOf(c), (int)(c.pay * byHand + 0.5f), (float)c.science, c.fame, 1);
        g.active.erase(g.active.begin() + (long)i);
        ++done;
    }
    // What nobody had done before.
    static const float PRIZE[SKILLS] = {0.9f, 0.7f, 0.6f};
    if (earns)
        for (int w = 0; w < FIRSTS; ++w)
            if (Has(f.firsts, w)) line(std::string("FOR THE FIRST TIME: ") + FirstOf(w).name, (int)(FirstOf(w).money * PRIZE[g.skill] + 0.5f), (float)FirstOf(w).science, FirstOf(w).fame, 3);
    g.firsts |= f.firsts;

    // The data that has come home, or was sent.
    static const float SENT[3] = {0.40f, 0.75f, 1.0f};
    const bool home = f.shipHome || r.ship == STAYED || StaticFire(s);
    const float share = home ? 1.0f : f.dished ? SENT[g.level[F_DISH] - 1] : 0.0f, more = ScienceBonus(d);
    float data = 0.0f;
    for (int i = 0; i < f.reports; ++i)
    {
        const int e = f.tool[i], p = f.place[i];
        const float w = WorthOf(e, p, g.seen[e][p]) * more * share;
        if (share <= 0.0f) continue;
        ++g.seen[e][p];
        data += w;
        r.found.push_back({e, p, w});
    }
    if (f.reports > 0 && earns)
    {
        if (share <= 0.0f) line(TextFormat("%d %s OF DATA LOST WITH THE SHIP", f.reports, f.reports == 1 ? "PIECE" : "PIECES"), 0, 0, 0, 2);
        else line(home ? TextFormat("DATA FROM %d %s", f.reports, f.reports == 1 ? "EXPERIMENT" : "EXPERIMENTS") : TextFormat("SENT HOME BEFORE IT WAS LOST: %.0f%% OF THE DATA", share * 100.0f), 0, data, 0, 1);
    }

    // The people.
    const bool lost = r.ship == LOST_IT;
    int aboard = 0;
    for (int c : d.crew)
    {
        if (c < 0 || c >= (int)g.people.size()) continue;
        ++aboard;
        Person &p = g.people[(size_t)c];
        if (!lost) { const int was = Stars(p); ++p.flights; if (Stars(p) > was) line(p.name + TextFormat(" NOW HAS %d %s", Stars(p), Stars(p) == 1 ? "STAR" : "STARS"), 0, 0, 0, 1); }
        else if (g.skill == HARD) p.lost = true;
        else if (g.skill == NORMAL) p.flights = p.flights / 2;
    }
    if (aboard && lost) line(g.skill == HARD ? "THE CREW DID NOT MAKE IT" : "THE ESCAPE SYSTEM BROUGHT THE CREW HOME, SHAKEN", 0, 0, g.skill == HARD ? -15 : -5, 2);

    std::vector<Contract> gone;
    books::Age(gone);
    for (const Contract &c : gone) line(std::string("TOO LATE: ") + ContractName(c) + ", " + ClientOf(c), -c.advance, 0, -c.fame, 2);

    // Written down.
    g.flights = f.number;
    if (career) { books::Spend(r.money); g.fame = std::min(std::max(g.fame + r.fame, 0), 9999); }
    r.science = (int)(science + 0.5f);
    if (earns) g.science += r.science;
    g.best[0] = std::max(g.best[0], done); g.best[1] = std::max(g.best[1], r.science); if (f.orbit) g.best[2] = std::max(g.best[2], (int)s.vehicle.cargo); g.best[3] = std::max(g.best[3], r.money);
    LogLine l; l.number = f.number; l.mission = s.mission; l.booster = r.booster; l.ship = r.ship; l.money = r.money; l.science = r.science; l.contracts = done;
    books::Log(l);
    if (books::OnDisk())
    {
        if (stack) BoosterReturned(FleetBooster{s.boosterSerial, s.boosterFlights}, r.booster == CAUGHT_IT);
        if (r.ship == STAYED) CountMarsLanding();
    }
    books::Renew(&r);
    Fits(g.design);
    g_flight = Flight{};
    g_news.clear();
    ForgetFlight(0); ForgetFlight(1);
    Save();
    g_report = r;
    return g_report;
}

// ---------------------------------------------------------------- quicksaves
bool KeepFlight(const Simulation &s, int time, int weather, int slot)
{
    if (!On() || !g_flight.on || (slot == 0 && Get().skill == HARD)) return false;
    if (!books::OnDisk()) { g_kept.there = true; g_kept.s = s; g_kept.f = g_flight; g_kept.time = time; g_kept.weather = weather; return true; }
    Head h{};
    h.magic = MAGIC; h.version = VERSION; h.sim = (uint32_t)sizeof(Simulation); h.flight = (uint32_t)sizeof(Flight); h.number = (uint32_t)g_flight.number; h.time = time; h.weather = weather;
    h.sum = Sum(Sum(Sum(2166136261u, &h, offsetof(Head, sum)), &s, sizeof s), &g_flight, sizeof g_flight);
    const std::string file = FlightFile(slot), fresh = file + ".new";
    {
        std::ofstream out(fresh, std::ios::binary | std::ios::trunc);
        out.write((const char *)&h, sizeof h); out.write((const char *)&s, sizeof s); out.write((const char *)&g_flight, sizeof g_flight);
        if (!out.flush()) return false;
    }
    std::error_code e;
    std::filesystem::rename(fresh, file, e);
    return !e;
}
static bool ReadFlight(int slot, Simulation &s, Flight &f, int &time, int &weather)
{
    if (!On()) return false;
    if (!books::OnDisk()) { if (g_kept.there) { s = g_kept.s; f = g_kept.f; time = g_kept.time; weather = g_kept.weather; } return g_kept.there; }
    std::ifstream in(FlightFile(slot), std::ios::binary);
    Head h{};
    Simulation a; Flight b;
    if (!in.read((char *)&h, sizeof h) || h.magic != MAGIC || h.version != VERSION || (h.sim != sizeof(Simulation) && h.sim != offsetof(Simulation, shipOut)) || h.flight != sizeof(Flight)) return false;      // made by another version of the game
    if (!in.read((char *)&a, h.sim) || !in.read((char *)&b, sizeof b)) return false;        // one from before V50 ends where the third dimension begins
    if (Sum(Sum(Sum(2166136261u, &h, offsetof(Head, sum)), &a, h.sim), &b, sizeof b) != h.sum) return false;
    if ((int)h.number != Get().flights + 1 || !b.on) return false;                      // of a flight that is in the books already
    s = a; f = b; time = std::min(std::max((int)h.time, 0), 3); weather = std::min(std::max((int)h.weather, 0), 3);
    return true;
}
bool HasFlight(int slot) { Simulation s; Flight f; int t, w; return ReadFlight(slot, s, f, t, w); }
bool TakeFlight(Simulation &s, int &time, int &weather, int slot)
{
    Flight f;
    if (!ReadFlight(slot, s, f, time, weather)) return false;
    g_flight = f;
    g_news.clear();
    return true;
}
void ForgetFlight(int slot)
{
    if (!books::OnDisk()) { g_kept.there = false; return; }
    std::error_code e;
    std::filesystem::remove(FlightFile(slot), e);
}
}
