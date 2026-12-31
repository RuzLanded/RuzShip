// The files of the races: writing, checking, keeping; and the race that is being flown.

#include "race.h"
#include "anomaly.h"
#include "arcade.h"
#include "clip_file.h"
#include "util.h"
#include "raylib.h"
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>

namespace fs = std::filesystem;

namespace
{
const char *FOLDER = "races", *MINE = "races/mine", *RESULTS = "races/results.txt", *NAME_FILE = "races/mine/name.txt", *ENDING = ".starrace";
const uint32_t MAGIC = 0x43525453u, VERSION = 1u;       // "STRC"
const uint32_t MOST = 40000;                            // pictures of the way of one rocket, as in ghost.cpp
const char *CALLS[] = {"PILOT", "COMET", "NOVA", "ORBIT", "PIONEER", "ASTRO", "VOYAGER", "ROCKET", "LUNA", "METEOR", "ZENITH", "AXOLOTL"};

// As it stands in the file, all of it four bytes wide.
struct Head
{
    uint32_t magic, version;
    char name[16];
    int32_t challenge, planet, time, weather, level, booster, ship;
    float severity, wind, fuel;
    uint32_t seed;
    int32_t points;
    uint32_t frames[GHOST_BOTH], sum;                   // sum = of everything else
};
static_assert(sizeof(Head) == 84 && sizeof(GhostFrame) == 32, "the file has to stay the same everywhere");

bool disk = false, on = false, typed = false, landed = false;
std::string me = CALLS[0], said;
std::vector<RaceFlight> list;
std::map<unsigned, int> results;
RaceFlight now, last;
int points = 0;

uint32_t Sum(uint32_t h, const void *data, size_t n)    // FNV-1a
{
    const unsigned char *p = (const unsigned char *)data;
    for (size_t i = 0; i < n; ++i) h = (h ^ p[i]) * 16777619u;
    return h;
}
uint32_t SumOf(Head h, const GhostRun &r)
{
    h.sum = 0;
    uint32_t s = Sum(2166136261u, &h, sizeof h);
    for (const auto &p : r.path) if (!p.empty()) s = Sum(s, p.data(), p.size() * sizeof(GhostFrame));
    return s;
}
bool Within(int v, int lo, int hi) { return v >= lo && v <= hi; }
bool Within(float v, float lo, float hi) { return v >= lo && v <= hi; }        // false for one that is no number
void SaveResults()
{
    if (!disk) return;
    std::ofstream out(RESULTS, std::ios::trunc);
    for (const auto &r : results) out << r.first << ' ' << r.second << '\n';
}
void SaveName()
{
    if (!disk) return;
    std::error_code e;
    fs::create_directories(MINE, e);
    std::ofstream(NAME_FILE, std::ios::trunc) << me << '\n';
}
} // namespace

namespace race
{
std::string CleanName(const std::string &name)
{
    std::string n;
    for (char c : name)
    {
        if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
        if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || (c == ' ' && !n.empty() && n.back() != ' ')) n += c;
        if (n.size() >= NAME_MOST) break;
    }
    while (!n.empty() && n.back() == ' ') n.pop_back();
    return n;
}

std::string FileName(const RaceFlight &r)
{
    std::string n = r.name + "_" + (r.flight.challenge == CHALLENGE_BOOSTER ? "BOOSTER" : r.flight.challenge == CHALLENGE_SHIP ? "RUZSHIP" : "MINIGAMES") + "_" + PLANETS[r.flight.planet].name + "_" + std::to_string(r.run.points);
    for (char &c : n) if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'))) c = '_';
    return n + ENDING;
}

bool Write(const RaceFlight &r, const std::string &file)
{
    Head h{};
    const DailyFlight &f = r.flight;
    const std::string name = CleanName(r.name);
    h.magic = MAGIC; h.version = VERSION;
    std::memcpy(h.name, name.data(), std::min(name.size(), sizeof h.name - 1));
    h.challenge = f.challenge; h.planet = f.planet; h.time = f.time; h.weather = f.weather; h.level = f.level; h.booster = f.booster; h.ship = f.ship;
    h.severity = f.severity; h.wind = f.wind; h.fuel = f.fuel; h.seed = f.seed; h.points = r.run.points;
    for (int i = 0; i < GHOST_BOTH; ++i) h.frames[i] = (uint32_t)r.run.path[i].size();
    h.sum = SumOf(h, r.run);
    std::error_code e;
    fs::create_directories(fs::path(file).parent_path(), e);
    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    out.write((const char *)&h, sizeof h);
    for (const auto &p : r.run.path) if (!p.empty()) out.write((const char *)p.data(), (std::streamsize)(p.size() * sizeof(GhostFrame)));
    out.close();
    return (bool)out;
}

bool Read(RaceFlight &out, const std::string &file)
{
    std::error_code e;
    const auto size = fs::file_size(fs::u8path(file), e);
    if (e || size < sizeof(Head) || size > sizeof(Head) + GHOST_BOTH * MOST * sizeof(GhostFrame)) return false;
    std::ifstream in(fs::u8path(file), std::ios::binary);
    Head h;
    if (!in.read((char *)&h, sizeof h) || h.magic != MAGIC || h.version != VERSION) return false;
    if (h.frames[0] > MOST || h.frames[1] > MOST || size != sizeof(Head) + ((uint64_t)h.frames[0] + h.frames[1]) * sizeof(GhostFrame)) return false;
    // What it says has to be something this game can fly.
    if (!Within(h.challenge, CHALLENGE_BOOSTER, CHALLENGE_COUNT - 1) || !Within(h.planet, 0, PLANET_COUNT - 1) || !Within(h.time, 0, 3) || !Within(h.weather, 0, 3) ||
        !Within(h.level, 0, ARCADE_LEVELS - 1) || !Within(h.booster, 0, ANOM_COUNT - 1) || !Within(h.ship, 0, SHIP_ANOM_COUNT - 1) ||
        !Within(h.severity, 0.0f, 1.0f) || !Within(h.wind, 0.0f, 4.0f) || !Within(h.fuel, 0.5f, 1.5f) || !Within(h.points, 1, 1000000)) return false;
    RaceFlight r;
    for (int i = 0; i < GHOST_BOTH; ++i)
    {
        r.run.path[i].resize(h.frames[i]);
        if (h.frames[i] && !in.read((char *)r.run.path[i].data(), (std::streamsize)(h.frames[i] * sizeof(GhostFrame)))) return false;
        if (!ghost::Sound(r.run.path[i])) return false;
    }
    if (h.frames[h.challenge == CHALLENGE_SHIP ? GHOST_SHIP : GHOST_BOOSTER] < 10 || SumOf(h, r.run) != h.sum) return false;
    h.name[sizeof h.name - 1] = 0;
    r.name = CleanName(h.name);
    if (r.name.empty()) r.name = "NOBODY";
    r.run.points = h.points;
    r.id = h.sum;
    DailyFlight &f = r.flight;
    f.day = 0;
    f.challenge = h.challenge; f.planet = h.planet; f.time = h.time; f.weather = h.weather; f.level = h.level; f.booster = h.booster; f.ship = h.ship;
    f.severity = h.severity; f.wind = h.wind; f.fuel = h.fuel; f.seed = h.seed;
    out = r;
    return true;
}

// ---------- the ones that came in ----------
void Open(bool onDisk)
{
    disk = onDisk;
    list.clear(); results.clear();
    if (!disk) return;
    std::string name;
    if (std::getline(std::ifstream(NAME_FILE), name) && !CleanName(name).empty()) me = CleanName(name);
    std::ifstream in(RESULTS);
    unsigned id; int p;
    while (in >> id >> p) if (p >= 0 && p <= 1000000) results[id] = p;
    Refresh();
}
void Refresh()
{
    if (!disk) return;
    list.clear();
    std::vector<std::pair<fs::file_time_type, std::string>> found;
    std::error_code e;
    for (const auto &f : fs::directory_iterator(FOLDER, e))
        if (f.path().extension() == ENDING) { std::error_code no; const auto t = fs::last_write_time(f.path(), no); if (!no) found.push_back({t, f.path().u8string()}); }
    std::sort(found.begin(), found.end(), [](const auto &a, const auto &b) { return a.first > b.first; });
    for (const auto &f : found)
    {
        RaceFlight r;
        if ((int)list.size() < SHOWN && Read(r, f.second)) list.push_back(std::move(r));
    }
}
int Count() { return (int)list.size(); }
const RaceFlight &Of(int i) { static const RaceFlight none; return i >= 0 && i < Count() ? list[i] : none; }
int BestAgainst(const RaceFlight &r) { const auto f = results.find(r.id); return f == results.end() ? -1 : f->second; }

int Take(const std::string &file)
{
    RaceFlight r;
    if (!Read(r, file)) return -1;
    // Written afresh: only what was understood gets into the folder. The same one again becomes the newest.
    const std::string plain = FileName(r), stem = plain.substr(0, plain.size() - std::strlen(ENDING));
    if (disk)
        for (int i = 1; i < 100; ++i)
        {
            const std::string to = std::string(FOLDER) + "/" + stem + (i > 1 ? "_" + std::to_string(i) : "") + ENDING;
            RaceFlight there;
            if (FileExists(to.c_str()) && (!Read(there, to) || there.id != r.id)) continue;
            if (!Write(r, to)) return -1;
            break;
        }
    list.erase(std::remove_if(list.begin(), list.end(), [&](const RaceFlight &o) { return o.id == r.id; }), list.end());
    list.insert(list.begin(), r);
    if (Count() > SHOWN) list.resize(SHOWN);
    return 0;
}

// ---------- your name on it ----------
const std::string &MyName() { return me; }
void NextName(int by)
{
    const int n = sizeof CALLS / sizeof CALLS[0];
    int at = by > 0 ? -1 : 0;
    for (int i = 0; i < n; ++i) if (me == CALLS[i]) at = i;
    me = CALLS[(at + by + n) % n];
    typed = false;
    SaveName();
}
void Type(int c)
{
    std::string n = typed ? me : "";                    // the first letter begins a new name
    if (c == 8) { n = me; if (!n.empty()) n.pop_back(); }
    else if (n.size() < NAME_MOST && c < 128) n += (char)c;
    if (c != 8 && CleanName(n).empty()) return;
    const bool space = c == ' ' && n.size() > 1 && n[n.size() - 2] != ' ';
    n = CleanName(n);
    if (space && n.size() < NAME_MOST) n += ' ';
    typed = true;
    me = n;
    if (!CleanName(me).empty()) SaveName();
}

// ---------- the flight ----------
void BeginWith(const RaceFlight &r) { now = r; on = true; points = 0; }
void Begin(int which)
{
    on = false; points = 0;
    if (which >= 0 && which < Count()) BeginWith(list[which]);
}
bool Now() { return on; }
const RaceFlight &Flying() { return now; }
void Apply(Simulation &s)
{
    if (!on) return;
    s.challengeWind = now.flight.wind;
    s.challengeFuel = now.flight.fuel;
    if (now.flight.challenge == CHALLENGE_GAMES) return;            // there it depends on how it is played
    s.anomalySeed = now.flight.seed;
    SetAnomaly(s, now.flight.booster, now.flight.severity);
    SetShipAnomaly(s, now.flight.ship, now.flight.severity);
}
void Note(const Simulation &s, int time, int weather, int level, unsigned seed)
{
    last = RaceFlight{};
    landed = false;
    said.clear();
    DailyFlight &f = last.flight;
    f.day = 0;
    f.challenge = s.challenge; f.planet = s.planet; f.time = time; f.weather = s.planet == 0 ? 0 : weather; f.level = level;
    f.booster = s.anomaly; f.ship = s.shipAnomaly; f.severity = s.anomaly ? s.anomalySeverity : s.shipAnomalySeverity;
    f.wind = s.challengeWind; f.fuel = s.challengeFuel; f.seed = s.challenge == CHALLENGE_GAMES ? seed : s.anomalySeed;
}
void Over(int p, bool down)
{
    points = p;
    last.run = ghost::Mine();
    last.run.points = p;
    landed = down && p > 0 && last.run.path[last.flight.challenge == CHALLENGE_SHIP ? GHOST_SHIP : GHOST_BOOSTER].size() >= 10;
    if (!on) return;
    int &best = results.emplace(now.id, 0).first->second;
    best = std::max(best, p);
    SaveResults();
}
int Points() { return points; }

// ---------- sending ----------
bool CanSend() { return landed; }
bool Send(bool clipboard)
{
    if (!landed) return false;
    last.name = CleanName(me).empty() ? CALLS[0] : CleanName(me);
    const std::string file = std::string(MINE) + "/" + FileName(last);
    if (!disk || !Write(last, file)) { said = "COULD NOT SAVE IT"; return false; }
    said = clipboard && ClipFile(fs::absolute(file).wstring()) ? "COPIED: PASTE IT INTO A CHAT WITH CTRL+V" : "SAVED IN THE FOLDER RACES / MINE";
    return true;
}
const std::string &Said() { return said; }
void OpenFolder()
{
    if (!disk) return;
    std::error_code e;
    fs::create_directories(MINE, e);
    OpenURL(TextFormat("file:///%s/%s", GetWorkingDirectory(), FOLDER));
}
}