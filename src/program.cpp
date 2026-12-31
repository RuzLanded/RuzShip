// The books of a space program: money, science, research, buildings, people, contracts, and the files (see program.h).

#include "program.h"
#include "anomaly.h"
#include "fleet.h"
#include "mars.h"
#include "mars_base.h"
#include "moon.h"
#include "orbit.h"
#include "missions.h"
#include "save_path.h"
#include "upgrades.h"
#include "util.h"
#include <chrono>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace fs = std::filesystem;

namespace program
{
namespace
{
const char *ROOT = "saves", *FILE_NAME = "program.txt", *AWAY = "put away";
const int MOST_MONEY = 999999, MOST_LOG = 200;
const char *NAMES[] = {"VEE SPARKS", "ODO BRANDT", "MIRA QUILL", "TOBI LANTERN", "JUNE HOLLOW", "PAX RIVER", "ILSE MOTH", "KIT BARLOW", "ROOK TANAKA", "SUNNY OKAFOR", "BEA PEPPER", "FINN DOVE",
    "NOOR CASTLE", "GUS WINTER", "LIV THISTLE", "ZED MARLOW", "ADA FERN", "OTTO KITE", "RAY PEBBLE", "TESS HARBOR", "MILO GRANT", "IDA STORM", "PIM WALNUT", "CLEO DUNE"};
const int NAME_COUNT = (int)(sizeof(NAMES) / sizeof(NAMES[0]));

State g;
bool g_on = false, g_disk = false;
std::string g_folder;

float Dice() { g.dice = g.dice * 1664525u + 1013904223u; return Hash01(g.dice >> 3); }
int Between(int a, int b) { return a + std::min((int)(Dice() * (float)(b - a + 1)), b - a); }
int Round5(float v) { return std::max(5, 5 * (int)(v / 5.0f + 0.5f)); }

std::string FolderName(const std::string &name)
{
    std::string f;
    for (char c : name) f += (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ? c : '_';
    return f;
}
std::string CleanName(const std::string &name)
{
    std::string n;
    for (char c : name)
    {
        if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
        if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || (c == ' ' && !n.empty() && n.back() != ' ')) n += c;
        if (n.size() >= 18) break;
    }
    while (!n.empty() && n.back() == ' ') n.pop_back();
    return n;
}

// ---------------------------------------------------------------- the file
void WriteContract(std::ostream &out, const char *key, const Contract &c)
{
    out << key << ' ' << c.kind << ' ' << c.need << ' ' << c.tool << ' ' << c.place << ' ' << c.when << ' ' << c.advance << ' ' << c.pay << ' ' << c.science << ' ' << c.fame << ' ' << c.client << ' ' << c.left << '\n';
}
bool Within(int v, int lo, int hi) { return v >= lo && v <= hi; }
bool ReadContract(std::istream &in, Contract &c)
{
    return in >> c.kind >> c.need >> c.tool >> c.place >> c.when >> c.advance >> c.pay >> c.science >> c.fame >> c.client >> c.left && Within(c.kind, 0, KINDS - 1) && Within(c.need, 0, 1000) &&
        Within(c.tool, 0, EXPERIMENTS - 1) && Within(c.place, 0, PLACES - 1) && Within(c.when, 0, 2) && Within(c.advance, 0, MOST_MONEY) && Within(c.pay, 0, MOST_MONEY) && Within(c.science, 0, 9999) &&
        Within(c.fame, 0, 9999) && Within(c.client, 0, 999) && Within(c.left, -1, 999);
}
std::string Written(const State &s)
{
    std::ostringstream out;
    out << "STARPROGRAM 1\nname " << s.name << "\nrules " << s.mode << ' ' << s.skill << "\nbooks " << s.money << ' ' << s.science << ' ' << s.fame << ' ' << s.flights << ' ' << s.firsts << ' ' << s.dice << ' ' << s.paidOut << ' ' << s.loans;
    out << "\ntech"; for (bool t : s.tech) out << ' ' << (t ? 1 : 0);
    out << "\nbuildings"; for (int l : s.level) out << ' ' << l;
    out << "\nbest"; for (int b : s.best) out << ' ' << b;
    out << '\n';
    for (int e = 0; e < EXPERIMENTS; ++e) { out << "seen " << e; for (int n : s.seen[e]) out << ' ' << n; out << '\n'; }
    for (const Person &p : s.people) out << "person " << p.job << ' ' << p.flights << ' ' << (p.lost ? 1 : 0) << ' ' << p.name << '\n';
    for (const Contract &c : s.offers) WriteContract(out, "offer", c);
    for (const Contract &c : s.active) WriteContract(out, "active", c);
    for (const LogLine &l : s.log) out << "log " << l.number << ' ' << l.mission << ' ' << l.booster << ' ' << l.ship << ' ' << l.money << ' ' << l.science << ' ' << l.contracts << '\n';
    const Design &d = s.design;
    out << "design " << d.mission << ' ' << d.engines << ' ' << d.tanks << ' ' << d.tiles << ' ' << d.cargo << ' ' << d.kit;
    for (int c : d.crew) out << ' ' << c;
    out << ' ' << d.landing << ' ' << d.time << ' ' << d.weather << "\nend\n";
    return out.str();
}
// Only a whole file with sensible numbers is taken.
bool ReadFrom(std::istream &in, State &s)
{
    std::string line, key;
    if (!std::getline(in, line) || line.compare(0, 13, "STARPROGRAM 1") != 0) return false;
    State n;
    bool ended = false, named = false, books = false, rules = false;
    while (std::getline(in, line))
    {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        std::istringstream l(line);
        if (!(l >> key)) continue;
        if (key == "end") { ended = true; break; }
        if (key == "name") { std::string rest; std::getline(l, rest); n.name = CleanName(rest); named = !n.name.empty(); }
        else if (key == "rules") rules = l >> n.mode >> n.skill && Within(n.mode, 0, MODES - 1) && Within(n.skill, 0, SKILLS - 1);
        else if (key == "books") books = l >> n.money >> n.science >> n.fame >> n.flights >> n.firsts >> n.dice >> n.paidOut >> n.loans && Within(n.money, 0, MOST_MONEY) && Within(n.science, 0, MOST_MONEY) && Within(n.fame, 0, 99999) && Within(n.flights, 0, 99999);
        else if (key == "tech") { int v; for (int i = 0; i < TECHS && l >> v; ++i) n.tech[i] = v != 0; }
        else if (key == "buildings") { int v; for (int i = 0; i < FACILITIES && l >> v; ++i) n.level[i] = std::min(std::max(v, 1), 3); }
        else if (key == "best") { int v; for (int i = 0; i < 4 && l >> v; ++i) n.best[i] = std::max(v, 0); }
        else if (key == "seen") { int e = -1, v; if (l >> e && Within(e, 0, EXPERIMENTS - 1)) for (int i = 0; i < PLACES && l >> v; ++i) n.seen[e][i] = std::min(std::max(v, 0), 9999); }
        else if (key == "person")
        {
            Person p; int lost = 0;
            if (l >> p.job >> p.flights >> lost && Within(p.job, 0, JOBS - 1) && Within(p.flights, 0, 9999)) { std::string rest; std::getline(l, rest); p.name = CleanName(rest); p.lost = lost != 0; if (!p.name.empty() && n.people.size() < 200) n.people.push_back(p); }
        }
        else if (key == "offer" || key == "active") { Contract c; auto &list = key == "offer" ? n.offers : n.active; if (ReadContract(l, c) && list.size() < 20) list.push_back(c); }
        else if (key == "log") { LogLine p; if (l >> p.number >> p.mission >> p.booster >> p.ship >> p.money >> p.science >> p.contracts && Within(p.mission, 0, MISSION_COUNT - 1) && Within(p.booster, 0, STAYED) && Within(p.ship, 0, STAYED) && n.log.size() < (size_t)MOST_LOG) n.log.push_back(p); }
        else if (key == "design")
        {
            Design d;
            if (l >> d.mission >> d.engines >> d.tanks >> d.tiles >> d.cargo >> d.kit >> d.crew[0] >> d.crew[1] >> d.crew[2] >> d.landing >> d.time >> d.weather && Within(d.mission, 0, MISSION_COUNT - 1) && Within(d.engines, 0, GRADES - 1) &&
                Within(d.tanks, 0, GRADES - 1) && Within(d.tiles, 0, GRADES - 1) && Within(d.cargo, 0, 1000) && Within(d.landing, 0, LANDING_PLANS - 1) && Within(d.time, 0, 3) && Within(d.weather, 0, 3)) n.design = d;
        }
    }
    if (!ended || !named || !books || !rules) return false;
    n.tech[T_PROTOTYPE] = true;
    n.loans = std::min(std::max(n.loans, 0), 9999);
    for (int &c : n.design.crew) if (!Within(c, -1, (int)n.people.size() - 1)) c = -1;       // nobody of that number
    s = n;
    return true;
}
bool ReadFolder(const std::string &folder, State &s)
{
    for (const char *file : {"program.txt", "program.old"})        // the second one is how it was one step before
    {
        std::ifstream in(folder + "/" + file);
        if (in && ReadFrom(in, s)) return true;
    }
    return false;
}

void Everything(State &s)       // for the modes without money: it all stands there from the first day
{
    for (int &l : s.level) l = 3;
    if (s.mode == SANDBOX) for (bool &t : s.tech) t = true;
    s.money = 0;
}
int SiteLevel(int up) { static const int FULL[UPGRADES] = {1, 3, 3, 2, 3}; return FULL[up]; }

// ---------------------------------------------------------------- contracts
bool Reached(int w) { return g.firsts >> w & 1u; }
bool PlaceOpen(int p)
{
    switch (p)
    {
        case P_PAD: case P_LOW: case P_HIGH: case P_HOME: return true;
        case P_SPACE: case P_SEA: case P_ENTRY: return g.tech[T_STACK];
        case P_ORBIT: return g.tech[T_DOOR];
        case P_STATION: return g.tech[T_LIFE];
        case P_AWAY: case P_MOON_ORBIT: case P_MOON: return g.tech[T_LANDER];
        default: return g.tech[T_MARS];
    }
}
bool KindOpen(int k)
{
    const bool *t = g.tech;
    switch (k)
    {
        case K_FIRE: return g.flights < 7 || g.money < 130;        // small things for whoever has nothing left
        case K_HOP: return g.flights < 14 || g.money < 130;
        case K_LAUNCH: return t[T_STACK] && !Reached(W_ORBIT);
        case K_BOOSTER: case K_SHIP: return t[T_ARMS] && t[T_STACK];
        case K_BOTH: return t[T_ARMS] && Reached(W_BOOSTER);
        case K_REUSE: return t[T_ARMS] && Reached(W_BOOSTER);
        case K_SCIENCE: return true;
        case K_SATS: return t[T_DOOR];
        case K_HAND_ORBIT: return t[T_DOOR] && Reached(W_ORBIT);
        case K_HAND_LAND: return t[T_ARMS] && Reached(W_SHIP);
        case K_DOCK: return t[T_DOCK];
        case K_SCOPE: return t[T_CARGO];
        case K_CREW: return t[T_CABIN] && t[T_DOOR] && Reached(W_ORBIT);
        case K_STATION: case K_JOBS: return t[T_LIFE];
        case K_MOON: return t[T_LANDER];
        case K_MARS: return t[T_MARS];
        default: return false;
    }
}
// What the best rocket that can be built now takes into orbit, t. Measured with the flight itself, with something to spare.
int LiftNow()
{
    static const int LIFT[GRADES][GRADES] = {{70, 160, 170}, {90, 200, 250}, {110, 240, 250}};
    int e = 0, t = 0;
    for (int i = 0; i < GRADES; ++i) { if (g.tech[ENGINES[i].tech]) e = i; if (g.tech[TANKS[i].tech] && g.level[F_PAD] >= TANKS[i].pad) t = i; }
    return std::min(LIFT[e][t], CargoMost());
}
Contract Make(int k)
{
    Contract c;
    c.kind = k;
    c.client = Between(0, 13);
    c.left = Between(3, 5);
    const int lift = LiftNow();
    auto tons = [&](float lo, float hi) { return std::max(5, 5 * (int)(lift * (lo + (hi - lo) * Dice()) / 5.0f)); };
    float pay = 0.0f, know = 0.0f, fame = 0.0f;
    switch (k)
    {
        case K_FIRE: c.need = 5 * Between(8, 15); pay = 12.0f + 0.12f * c.need; know = 1; fame = 1; break;
        case K_HOP: c.need = Dice() < 0.5f ? 0 : 10 * Between(1, std::max(1, std::min(CargoMost(), 40) / 10)); pay = 32.0f + 0.4f * c.need; know = 2; fame = 2; break;
        case K_LAUNCH: c.need = 5 * Between(1, std::max(1, CargoMost() / 5)); pay = 78.0f + 0.5f * c.need; know = 4; fame = 3; break;
        case K_BOOSTER: pay = 62; know = 3; fame = 4; break;
        case K_SHIP: c.need = Dice() < 0.45f ? 0 : 5 * Between(8, 14); pay = 66.0f + 0.3f * c.need; know = 3; fame = 4; break;
        case K_BOTH: pay = 92; know = 4; fame = 5; break;
        case K_REUSE: c.need = Between(1, 3); pay = 55.0f + 12.0f * c.need; know = 3; fame = 4; break;
        case K_SCIENCE:
        {
            std::vector<std::pair<int, int>> can;
            for (int e = 0; e < EXPERIMENTS; ++e) for (int p = 0; p < PLACES; ++p) if (g.tech[ExperimentOf(e).tech] && PlaceOpen(p) && NoteOf(e, p) && p != P_PAD && p != P_HOME) can.push_back({e, p});
            if (can.empty()) { can.push_back({E_THERMO, P_LOW}); }
            // Rather something new, and rather far away.
            std::pair<int, int> best = can[0];
            float most = -1.0f;
            for (int i = 0; i < 4; ++i) { const auto &q = can[(size_t)Between(0, (int)can.size() - 1)]; const float v = PlaceOf(q.second).times / (1.0f + g.seen[q.first][q.second]) * (0.6f + 0.8f * Dice()); if (v > most) { most = v; best = q; } }
            c.tool = best.first; c.place = best.second;
            pay = 16.0f + 8.0f * PlaceOf(c.place).times; know = 2.0f + PlaceOf(c.place).times; fame = 1.0f + 0.3f * PlaceOf(c.place).times;
            break;
        }
        case K_SATS: c.need = tons(0.35f, 0.95f); pay = 78.0f + 0.75f * c.need; know = 3; fame = 5; break;
        case K_HAND_ORBIT: pay = 105; know = 5; fame = 7; break;
        case K_HAND_LAND: pay = 120; know = 5; fame = 8; break;
        case K_DOCK: c.need = Dice() < 0.4f ? 1 : 0; pay = 125.0f + 40.0f * c.need; know = 6; fame = 6; break;
        case K_SCOPE: pay = 175; know = 12; fame = 8; break;
        case K_CREW: c.need = Between(1, SEATS); pay = 92.0f + 28.0f * c.need; know = 4; fame = 7; break;
        case K_STATION: c.need = tons(0.2f, 0.7f); pay = 135.0f + 0.7f * c.need; know = 6; fame = 7; break;
        case K_JOBS: c.need = Between(1, 4); pay = 95.0f + 22.0f * c.need; know = 5; fame = 6; break;
        case K_MOON: c.need = Dice() < 0.4f ? 0 : 10 * Between(1, 8); pay = 390.0f + 1.5f * c.need; know = 20; fame = 14; break;
        case K_MARS: c.need = Dice() < 0.4f ? 0 : 10 * Between(1, 10); pay = 640.0f + 2.0f * c.need; know = 35; fame = 22; break;
        default: break;
    }
    if (k != K_FIRE && k != K_SCIENCE && k != K_MARS && k != K_MOON && g.flights > 5 && Dice() < 0.28f) { c.when = Dice() < 0.65f ? AT_NIGHT : IN_A_STORM; pay *= c.when == AT_NIGHT ? 1.12f : 1.3f; fame += 1; }
    static const float SKILL[SKILLS] = {0.72f, 0.54f, 0.46f};
    pay *= SKILL[g.skill] * (0.88f + 0.24f * Dice()) * (1.0f + std::min(g.fame, 400) / 1600.0f) * (1.0f + 0.08f * (g.level[F_CONTROL] - 1));
    c.advance = Round5(pay * 0.25f); c.pay = Round5(pay * 0.75f);
    c.science = (int)(know + 0.5f); c.fame = (int)(fame + 0.5f);
    return c;
}
bool SameAs(const Contract &a, const Contract &b) { return a.kind == b.kind && (a.kind != K_SCIENCE || (a.tool == b.tool && a.place == b.place)); }
void Refill()
{
    if (g.mode != CAREER) { g.offers.clear(); return; }
    const size_t want = 3 + (size_t)g.level[F_CONTROL];
    for (int tries = 0; g.offers.size() < want && tries < 200; ++tries)
    {
        // What has just become possible is what people ask for.
        int k = -1;
        float most = -1.0f;
        for (int i = 0; i < KINDS; ++i)
        {
            if (!KindOpen(i)) continue;
            const float v = Dice() * (1.0f + 0.05f * i);
            if (v > most) { most = v; k = i; }
        }
        if (k < 0) break;
        const Contract c = Make(k);
        bool twice = false;
        for (const Contract &o : g.offers) twice |= SameAs(o, c);
        for (const Contract &o : g.active) twice |= SameAs(o, c);
        if (!twice) g.offers.push_back(c);
    }
}

// Helps nobody through the whole game, but nobody has to give up either.
void Rescue(Report *r)
{
    if (g.mode != CAREER || g.money >= 50) return;
    static const int HELP[SKILLS] = {120, 90, 60};
    const int m = HELP[g.skill];
    g.money += m; ++g.loans;
    g.fame = std::max(g.fame - 8, 0);
    if (r) { ReportLine l; l.text = "EMERGENCY FUNDING: SOMEBODY BELIEVES IN YOU"; l.money = m; l.fame = -8; l.tone = 2; r->lines.push_back(l); }
}
} // namespace

// ---------------------------------------------------------------- for program_flight.cpp
namespace books
{
void Spend(int millions) { g.money = std::min(std::max(g.money + millions, 0), MOST_MONEY); }
void Renew(Report *r) { Rescue(r); Refill(); }
void Age(std::vector<Contract> &gone)      // a flight has gone by
{
    for (size_t i = 0; i < g.offers.size();) { if (--g.offers[i].left <= 0) g.offers.erase(g.offers.begin() + (long)i); else ++i; }
    for (size_t i = 0; i < g.active.size();) { if (--g.active[i].left <= 0) { gone.push_back(g.active[i]); g.active.erase(g.active.begin() + (long)i); } else ++i; }
}
void Log(const LogLine &l) { g.log.push_back(l); if (g.log.size() > (size_t)MOST_LOG) g.log.erase(g.log.begin()); }
bool OnDisk() { return g_disk; }
std::string Folder() { return g_folder; }
}

// ---------------------------------------------------------------- the programs on the disk
std::vector<SaveInfo> Saves()
{
    std::vector<SaveInfo> all;
    std::error_code e;
    for (fs::directory_iterator it(ROOT, e), end; !e && it != end; it.increment(e))
    {
        std::error_code f;
        if (!it->is_directory(f) || it->path().filename() == AWAY) continue;
        const std::string folder = std::string(ROOT) + "/" + it->path().filename().string();
        State s;
        if (!ReadFolder(folder, s)) continue;
        SaveInfo i;
        i.folder = folder; i.name = s.name; i.mode = s.mode; i.skill = s.skill; i.money = s.money; i.science = s.science; i.fame = s.fame; i.flights = s.flights;
        i.techs = 0; for (bool t : s.tech) i.techs += t ? 1 : 0;
        i.flying = fs::exists(folder + "/flight.bin", f);
        const auto when = fs::last_write_time(folder + "/" + FILE_NAME, f);
        i.when = f ? 0 : (long long)std::chrono::duration_cast<std::chrono::seconds>(when.time_since_epoch()).count();
        all.push_back(i);
    }
    std::sort(all.begin(), all.end(), [](const SaveInfo &a, const SaveInfo &b) { return a.when != b.when ? a.when > b.when : a.name < b.name; });
    return all;
}

static void OpenModules()       // money for upgrades, boosters and Mars belong to whoever plays
{
    LoadBase(g_disk || !g_on, 40);
    if (g_on && g.mode != CAREER) for (int u = 0; u < UPGRADES; ++u) while (LevelOf(u) < SiteLevel(u)) Raise(u);
    ReloadFleet();
    LoadMarsBase(g_disk || !g_on);
}

static State Fresh(const std::string &name, int mode, int skill)
{
    State s;
    s.name = name; s.mode = mode; s.skill = skill;
    static const int START[SKILLS] = {250, 150, 110};
    s.money = START[skill];
    s.tech[T_PROTOTYPE] = true;
    s.dice = 1u + (unsigned)(Hash01((unsigned)std::chrono::system_clock::now().time_since_epoch().count()) * 1e6f);
    for (int j = 0; j < JOBS; ++j) { Person p; p.name = NAMES[j]; p.job = j; s.people.push_back(p); }
    if (mode != CAREER) Everything(s);
    if (mode == SANDBOX)            // the big one, ready to go
    {
        Design &d = s.design;
        d.mission = MISSION_STARLINK; d.engines = d.tanks = d.tiles = GRADES - 1; d.cargo = 100; d.kit = (1u << EXPERIMENTS) - 1u;
        for (int i = 0; i < SEATS; ++i) d.crew[i] = i;
    }
    return s;
}
static void FirstOffers()
{
    if (g.mode != CAREER) return;
    Contract fire = Make(K_FIRE), hop = Make(K_HOP), look = Make(K_SCIENCE);
    fire.need = 50; hop.need = 0; look.tool = E_THERMO; look.place = P_HIGH;
    fire.left = hop.left = look.left = 6;
    g.offers = {hop, fire, look};
    Refill();
}

bool Create(const std::string &wanted, int mode, int skill)
{
    const std::string name = CleanName(wanted);
    if (name.empty() || !Within(mode, 0, MODES - 1) || !Within(skill, 0, SKILLS - 1)) return false;
    const std::string folder = std::string(ROOT) + "/" + FolderName(name);
    std::error_code e;
    if (fs::exists(folder, e)) return false;
    fs::create_directories(folder, e);
    if (e) return false;
    { std::ofstream fleet(folder + "/fleet.txt", std::ios::trunc); fleet << "1 0 1 0\n"; if (!fleet) return false; }
    g = Fresh(name, mode, skill);
    g_on = g_disk = true; g_folder = folder;
    Now() = Flight{};
    Fits(g.design);
    FirstOffers();
    savepath::Use(folder);
    OpenModules();
    return Save();
}
bool Load(const std::string &folder)
{
    State s;
    if (!ReadFolder(folder, s)) return false;
    g = s;
    g_on = g_disk = true; g_folder = folder;
    Now() = Flight{};
    if (g.mode != CAREER) Everything(g);
    Fits(g.design);
    savepath::Use(folder);
    OpenModules();
    Refill();
    Fits(g.design);
    return true;
}
void Leave()
{
    if (!g_on) return;
    g_on = false;
    Now() = Flight{};
    savepath::Use("");
    OpenModules();
    g_folder.clear();
    g = State{};
}
void PutAway(const std::string &folder)
{
    if (g_on && folder == g_folder) Leave();
    std::error_code e;
    const std::string away = std::string(ROOT) + "/" + AWAY, name = fs::path(folder).filename().string();
    fs::create_directories(away, e);
    std::string to = away + "/" + name;
    for (int i = 2; fs::exists(to, e) && i < 1000; ++i) to = away + "/" + name + "_" + std::to_string(i);
    fs::rename(folder, to, e);
}
bool Save()
{
    if (!g_on || !g_disk) return g_on;
    const std::string file = g_folder + "/" + FILE_NAME, fresh = g_folder + "/program.new", old = g_folder + "/program.old";
    { std::ofstream out(fresh, std::ios::trunc | std::ios::binary); out << Written(g); if (!out.flush()) return false; }
    std::error_code e;
    if (fs::exists(file, e)) fs::rename(file, old, e);
    fs::rename(fresh, file, e);
    return !e;
}
void Pretend(int mode, int stage)
{
    g_on = true; g_disk = false; g_folder.clear();
    g = Fresh("TEST PROGRAM", mode, NORMAL);
    g.dice = 77 + (unsigned)stage;
    Now() = Flight{};
    static const int UPTO[4] = {T_PROTOTYPE, T_ARMS, T_DOCK, T_MARS}, CASH[4] = {150, 240, 610, 1480}, KNOW[4] = {0, 14, 52, 130};
    stage = std::min(std::max(stage, 0), 3);
    for (int t = 0; t <= UPTO[stage]; ++t) g.tech[t] = true;
    if (mode == CAREER) { g.money = CASH[stage]; for (int f = 0; f < FACILITIES; ++f) g.level[f] = std::min(1 + (stage + (f & 1)) / 2, 3); }
    g.science = KNOW[stage]; g.fame = 40 * stage; g.flights = 9 * stage;
    const int firsts[4] = {0, W_BOOSTER, W_DOCK, FIRSTS - 1};
    if (stage) for (int w = 0; w <= firsts[stage]; ++w) g.firsts |= 1u << w;
    for (int i = 0; i < 8 * stage; ++i) { LogLine l; l.number = i + 1; l.mission = MissionOf(std::min(i / 3, 3 + 2 * stage)).mission; l.booster = i < 2 ? NOT_THERE : (i % 5 == 4 ? WET : CAUGHT_IT); l.ship = i % 7 == 6 ? LOST_IT : CAUGHT_IT; l.money = 40 + 13 * (i % 6); l.science = 4 + i % 9; l.contracts = i % 3; Dice(); g.log.push_back(l); }
    for (int e = 0; e < 2 + 2 * stage && e < EXPERIMENTS; ++e) for (int p = 0; p < 3 + 4 * stage && p < PLACES; ++p) if (NoteOf(e, p)) g.seen[e][p] = 1 + (e + p) % 3;
    for (size_t i = 0; i < g.people.size(); ++i) g.people[i].flights = stage * (int)(i + 2);
    LoadBase(false, 0);
    if (stage) { const char *site[4] = {"00000", "01101", "12212", "13323"}; PretendLevels(site[stage]); }
    LoadMarsBase(false);
    FirstOffers();
    if (stage) { g.offers.clear(); Refill(); }
    if (g.offers.size() > 1 && mode == CAREER) { g.active.push_back(g.offers[0]); g.offers.erase(g.offers.begin()); }
    Refill();
    Fits(g.design);
}

bool On() { return g_on; }
const State &Get() { return g; }
State &Edit() { return g; }
bool Career() { return g_on && g.mode == CAREER; }
bool Free() { return g_on && g.mode == SANDBOX; }

// ---------------------------------------------------------------- research and buildings
bool Knows(int tech) { return tech < 0 || g.tech[tech]; }
int LabCols() { static const int COLS[3] = {3, 6, TECH_COLS}; return COLS[g.level[F_LAB] - 1]; }
bool CanLearn(int tech) { const TechInfo &t = TechOf(tech); return !g.tech[tech] && Knows(t.needs[0]) && Knows(t.needs[1]) && t.col < LabCols(); }
bool Learn(int tech)
{
    if (!CanLearn(tech) || g.science < TechOf(tech).cost) return false;
    g.science -= TechOf(tech).cost;
    g.tech[tech] = true;
    // The next flight takes the new instruments along if there is room.
    for (int e = 0; e < EXPERIMENTS; ++e) if (ExperimentOf(e).tech == tech) g.design.kit |= 1u << e;
    Fits(g.design);
    Refill();
    Save();
    return true;
}
int PriceOfLevel(int f) { return g.level[f] < 3 ? FacilityOf(f).price[g.level[f] - 1] : 0; }
bool Enlarge(int f)
{
    const int price = PriceOfLevel(f);
    if (!Career() || price <= 0 || g.money < price) return false;
    g.money -= price; g.paidOut += price; ++g.level[f];
    Refill();
    Save();
    return true;
}
int CargoMost() { static const int T[3] = {40, 120, 250}; return T[g.level[F_HALL] - 1]; }
int KitMost() { static const int N[3] = {2, 5, EXPERIMENTS}; return N[g.level[F_HALL] - 1]; }
int ActiveMost() { return 2 * g.level[F_CONTROL]; }
int PeopleMost() { static const int N[3] = {3, 6, 12}; return N[g.level[F_CREW] - 1]; }
bool BuyUpgrade(int up)
{
    const int price = ::PriceOf(up);
    if (!Career() || price <= 0 || g.money < price) return false;
    g.money -= price; g.paidOut += price;
    Raise(up);
    Save();
    return true;
}
bool Accept(int offer)
{
    if (!Career() || offer < 0 || offer >= (int)g.offers.size() || (int)g.active.size() >= ActiveMost()) return false;
    Contract c = g.offers[(size_t)offer];
    c.left = std::max(c.left, 1) + 3;
    g.money = std::min(g.money + c.advance, MOST_MONEY);
    g.active.push_back(c);
    g.offers.erase(g.offers.begin() + offer);
    Save();
    return true;
}
void GiveUp(int active)
{
    if (active < 0 || active >= (int)g.active.size()) return;
    const Contract c = g.active[(size_t)active];
    g.money = std::max(g.money - c.advance, 0);
    g.fame = std::max(g.fame - c.fame, 0);
    g.active.erase(g.active.begin() + active);
    Save();
}
static int Working() { int n = 0; for (const Person &p : g.people) n += p.lost ? 0 : 1; return n; }
int HirePrice() { return g.mode == CAREER ? 6 + 3 * (int)g.people.size() : 0; }
std::string NextHire()
{
    const int n = (int)g.people.size();
    return n < NAME_COUNT ? std::string(NAMES[n]) : std::string(NAMES[n % NAME_COUNT]) + " " + std::to_string(n / NAME_COUNT + 1);
}
bool Hire(int job)
{
    const int price = HirePrice();
    if (!Within(job, 0, JOBS - 1) || Working() >= PeopleMost() || g.money < price) return false;
    g.money -= price; g.paidOut += price;
    Person p; p.name = NextHire(); p.job = job;
    g.people.push_back(p);
    Save();
    return true;
}

// ---------------------------------------------------------------- the assembly hall
bool MissionOpen(int mission) { return Knows(InfoOf(mission).tech); }
const char *GradeWhy(int what, int grade)
{
    const int tech = what == 0 ? ENGINES[grade].tech : what == 1 ? TANKS[grade].tech : TILES[grade].tech;
    if (!Knows(tech)) return TextFormat("NEEDS RESEARCH: %s", TechOf(tech).name);
    if (what == 1 && g.level[F_PAD] < TANKS[grade].pad) return TextFormat("NEEDS LAUNCH PAD LEVEL %d", TANKS[grade].pad);
    return "";
}
bool GradeOpen(int what, int grade) { return grade >= 0 && grade < GRADES && !*GradeWhy(what, grade); }
int CrewOf(const Design &d) { int n = 0; for (int c : d.crew) n += c >= 0 ? 1 : 0; return n; }
bool Fits(Design &d)
{
    const Design was = d;
    auto best = [](int what, int grade) { while (grade > 0 && !GradeOpen(what, grade)) --grade; return std::max(grade, 0); };
    if (!MissionOpen(d.mission)) d.mission = MISSION_TEST_HOP;
    d.engines = best(0, d.engines); d.tanks = best(1, d.tanks); d.tiles = best(2, d.tiles);
    const MissionInfo &m = InfoOf(d.mission);
    d.cargo = m.cargo ? std::min(std::max(d.cargo, 0), CargoMost()) : 0;
    int kits = 0;
    for (int e = 0; e < EXPERIMENTS; ++e)
    {
        const unsigned bit = 1u << e;
        if (!(d.kit & bit)) continue;
        if (!Knows(ExperimentOf(e).tech) || kits >= KitMost()) d.kit &= ~bit; else ++kits;
    }
    d.kit &= (1u << EXPERIMENTS) - 1u;
    const bool seats = Knows(T_CABIN) && d.mission != MISSION_FIRE && d.mission != MISSION_TEST_HOP;
    for (int i = 0; i < SEATS; ++i)
    {
        int &c = d.crew[i];
        if (!seats || c >= (int)g.people.size() || (c >= 0 && g.people[(size_t)c].lost)) c = -1;
        for (int j = 0; j < i; ++j) if (c >= 0 && d.crew[j] == c) c = -1;
    }
    if (!Knows(T_ARMS)) d.landing = LANDING_SEA;
    else if (d.landing != LANDING_SEA && d.landing != LANDING_TOWER) d.landing = LANDING_AUTO;
    return std::memcmp(&was, &d, sizeof d) == 0;
}
Price PriceOf(const Design &d)
{
    Price p;
    if (!Career()) return p;
    const MissionInfo &m = InfoOf(d.mission);
    p.ops = m.ops + d.cargo / 20;
    if (m.stack) p.booster = ENGINES[d.engines].priceB + TANKS[d.tanks].priceB;
    if (d.mission != MISSION_FIRE) p.ship = ENGINES[d.engines].priceS + TANKS[d.tanks].priceS + TILES[d.tiles].price;
    for (int e = 0; e < EXPERIMENTS; ++e) if (d.kit >> e & 1u) p.kit += ExperimentOf(e).price;
    return p;
}
Vehicle VehicleOf(const Design &d)
{
    Vehicle v;
    const EngineInfo &e = ENGINES[d.engines];
    const TankInfo &t = TANKS[d.tanks];
    v.own = true;
    v.thrustB = v.thrustS = e.thrust; v.ispB = v.ispS = e.isp;
    v.tankB = t.tankB; v.tankS = t.tankS; v.dryB = t.dryB; v.dryS = t.dryS;
    v.cargo = d.mission == MISSION_SCOPE ? 60.0f : (float)d.cargo;
    v.heat = TILES[d.tiles].heat;
    return v;
}
static float Engineers(const Design &d) { int n = 0; for (int c : d.crew) if (c >= 0 && c < (int)g.people.size() && g.people[(size_t)c].job == ENGINEER) n += Stars(g.people[(size_t)c]); return 0.02f * std::min(n, 8); }
static float SkillRisk() { static const float K[SKILLS] = {0.5f, 1.0f, 1.4f}; return K[g.skill]; }
float BoosterChance(const Design &d)
{
    if (!InfoOf(d.mission).stack) return 0.0f;
    const int crew = LevelOf(UP_CREW), flown = CurrentBooster().flights;
    return ClampF((0.15f - 0.02f * crew + (0.045f - 0.011f * crew) * flown + ENGINES[d.engines].risk - Engineers(d)) * SkillRisk(), 0.02f, 0.85f);
}
float ShipChance(const Design &d)
{
    if (d.mission == MISSION_FIRE) return 0.0f;
    const bool hop = d.mission == MISSION_TEST_HOP;
    return ClampF((0.17f - 0.05f * LevelOf(UP_TILES) + 0.6f * ENGINES[d.engines].risk + (hop ? -0.05f : TILES[d.tiles].risk) - Engineers(d)) * SkillRisk(), 0.02f, 0.85f);
}
void SetDesign(const Design &d) { g.design = d; Fits(g.design); Save(); }
const char *NoGo(const Design &d)
{
    if (!MissionOpen(d.mission)) return TextFormat("NEEDS RESEARCH: %s", TechOf(InfoOf(d.mission).tech).name);
    Design q = d;
    if (!Fits(q)) return "SOMETHING ON IT IS NOT POSSIBLE YET";
    if ((d.mission == MISSION_MOON || d.mission == MISSION_MARS || d.mission == MISSION_STATION) && CrewOf(d) < 1) return "NEEDS SOMEBODY ABOARD";
    if (Career() && g.money < PriceOf(d).All()) return TextFormat("NOT ENOUGH MONEY: %d M MISSING", PriceOf(d).All() - g.money);
    return nullptr;
}

// ---------------------------------------------------------------- the flight ahead
const Forecast &Ahead(const Design &d, float ms)
{
    static Forecast f;
    static Design of;
    static Simulation s;
    static bool any = false;
    static float share = 0.0f;
    // Only what changes the way it flies.
    const bool same = any && of.mission == d.mission && of.engines == d.engines && of.tanks == d.tanks && of.tiles == d.tiles && of.cargo == d.cargo && of.landing == d.landing;
    if (!same)
    {
        any = true; of = d; f = Forecast{}; share = 0.0f;
        f.possible = d.mission != MISSION_FIRE;
        s = Simulation{};
        s.mission = d.mission == MISSION_FREE ? (Knows(T_DOOR) ? MISSION_STARLINK : MISSION_HOP) : d.mission;        // as if the computer flew it
        s.vehicle = VehicleOf(d);
        s.landing = d.landing;
        s.anomalyMode = ANOMALIES_OFF;
        ResetSimulation(s);
        PlanAnomaly(s, 77);
        s.counting = true; s.countdown = 1.0f;
    }
    if (!f.possible || f.done) return f;
    const auto from = std::chrono::steady_clock::now();
    while (!f.done)
    {
        for (int i = 0; i < 64 && !f.done; ++i)
        {
            UpdateSimulation(s, 0.01f);
            if (CanRush(s)) Rush(s, 50.0 + 0.02 * ToNextEvent(s));
            if (s.orbitReached && !f.orbit) { f.orbit = true; f.atOrbit = s.shipFuel; }
            if (Over(s) || FlightClock(s) > 1e8) f.done = true;
        }
        const float t = (float)FlightClock(s), all = s.mission == MISSION_TEST_HOP ? 100.0f : s.mission == MISSION_HOP ? 155.0f : 820.0f;
        share = std::max(share, LongMission(s) ? std::min(s.orbit / (float)ORB_MARS_CRUISE, 0.98f) : std::min(t / all, 0.99f));
        f.share = f.done ? 1.0f : share;
        if (std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - from).count() > ms) break;
    }
    if (f.done)
    {
        f.atEnd = s.shipFuel; f.takes = FlightClock(s);
        f.booster = TestHop(s) ? NOT_THERE : s.boosterCaught ? CAUGHT_IT : s.boosterSplashed ? WET : LOST_IT;
        f.ship = s.shipCaught ? CAUGHT_IT : OnMars(s) ? STAYED : s.shipSplashed ? (TestHop(s) ? CAUGHT_IT : WET) : LOST_IT;
    }
    return f;
}
}
