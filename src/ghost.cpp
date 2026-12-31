// Recording a run, keeping the best one, and finding it again at the same moment.

#include "ghost.h"
#include "approach.h"
#include "util.h"
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>

namespace
{
const char *FOLDER = "ghosts";
const uint32_t MAGIC = 0x54534847u, VERSION = 1u;       // "GHST"
const float STEP = 0.05f, STEP_HIGH = 0.5f, HIGH = 1200.0f;
const size_t MOST = 40000;

bool disk = false, on = false, pretend = false;
float offX = 0.0f, offY = 0.0f;
std::string key;
GhostRun best, mine;
std::string rival;                      // whose run it is, in a race
std::vector<float> aside;               // how far Starship was on its way over to its own tower, see SlideOver()
double zero = -1.0;

bool Racing(const Simulation &s) { return s.challenge == CHALLENGE_GAMES ? s.separated : s.challengeOn; }
bool Flown(const Simulation &s, int which)          // the one that is raced with
{
    return s.challenge == CHALLENGE_GAMES || (which == GHOST_BOOSTER) == (s.challenge == CHALLENGE_BOOSTER);
}
bool Down(const Simulation &s, int which)
{
    return which == GHOST_BOOSTER ? s.boosterCaught || s.boosterCrashed || s.boosterSplashed : s.shipCaught || s.shipCrashed || s.shipSplashed;
}
std::string FileOf(const std::string &k) { return std::string(FOLDER) + "/" + k + ".ghost"; }
} // namespace

namespace ghost
{
void Keep(bool onDisk) { disk = onDisk; }

std::string KeyOf(int challenge, int planet, int level, int day)
{
    if (challenge == CHALLENGE_NONE) return "";
    if (day > 0) return "today_" + std::to_string(day);
    std::string k = challenge == CHALLENGE_GAMES ? "minigames" : (challenge == CHALLENGE_BOOSTER ? "booster" : "starship");
    k += "_world" + std::to_string(planet);
    if (challenge == CHALLENGE_GAMES) k += "_level" + std::to_string(level);
    return k;
}

bool Save(const GhostRun &r, const std::string &file)
{
    std::error_code e;
    std::filesystem::create_directories(std::filesystem::path(file).parent_path(), e);
    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    const uint32_t head[5] = {MAGIC, VERSION, (uint32_t)r.points, (uint32_t)r.path[0].size(), (uint32_t)r.path[1].size()};
    out.write((const char *)head, sizeof head);
    for (const auto &p : r.path) if (!p.empty()) out.write((const char *)p.data(), (std::streamsize)(p.size() * sizeof(GhostFrame)));
    return (bool)out;
}
bool Sound(const std::vector<GhostFrame> &path)
{
    float last = -1.0f;
    for (const GhostFrame &f : path)
    {
        float v[8];
        std::memcpy(v, &f, sizeof v);
        for (float q : v) if (!std::isfinite(q) || fabsf(q) > 1.0e6f) return false;
        if (f.t < last) return false;
        last = f.t;
    }
    return true;
}
bool Read(GhostRun &r, const std::string &file)
{
    r = GhostRun{};
    std::ifstream in(file, std::ios::binary);
    uint32_t head[5];
    if (!in.read((char *)head, sizeof head) || head[0] != MAGIC || head[1] != VERSION || head[2] > 10000000u || head[3] > MOST || head[4] > MOST) return false;
    GhostRun g;
    g.points = (int)head[2];
    for (int i = 0; i < GHOST_BOTH; ++i)
    {
        g.path[i].resize(head[3 + i]);
        if (!g.path[i].empty() && !in.read((char *)g.path[i].data(), (std::streamsize)(g.path[i].size() * sizeof(GhostFrame)))) return false;
        if (!Sound(g.path[i])) return false;
    }
    r = g;
    return true;
}

void Begin(const std::string &what)
{
    Stop();
    if (what.empty()) return;
    on = true;
    key = what;
    if (!disk) return;
    Read(best, FileOf(key));
    // Those of today's flight are of no use tomorrow.
    if (key.rfind("today_", 0) != 0) return;
    std::error_code e;
    for (const auto &f : std::filesystem::directory_iterator(FOLDER, e))
    {
        const std::string name = f.path().filename().string();
        if (name.rfind("today_", 0) == 0 && f.path().extension() == ".ghost" && name != key + ".ghost") std::filesystem::remove(f.path(), e);
    }
}
void Against(const GhostRun &run, const std::string &name) { Stop(); on = true; best = run; rival = name; }
const char *Name() { return rival.empty() ? "YOUR BEST" : rival.c_str(); }
GhostRun Mine()
{
    GhostRun r = mine;
    for (size_t i = 0; i < r.path[GHOST_SHIP].size() && i < aside.size(); ++i) { r.path[GHOST_SHIP][i].x -= aside[i] * site::PAD1_X; r.path[GHOST_SHIP][i].z -= aside[i] * site::PAD1_Z; }
    return r;
}
void Stop() { on = false; key.clear(); rival.clear(); aside.clear(); best = mine = GhostRun{}; zero = -1.0; }

GhostFrame Now(const Simulation &s, int which)
{
    GhostFrame f;
    f.t = std::max(Clock(s), 0.0f);
    if (which == GHOST_BOOSTER) { f.x = s.boosterX; f.y = s.boosterY; f.z = s.boosterOut.z; f.pitch = s.boosterRotation; f.burn = s.boosterThrottle; return f; }
    const ShipPlace p = PlaceOf(s);
    f.x = p.x; f.y = s.shipY; f.z = p.z; f.pitch = s.shipPitch; f.roll = RollOf(s); f.heading = p.heading; f.burn = s.shipThrottleActual;
    return f;
}

float Clock(const Simulation &s) { return zero < 0.0 ? -1.0f : (float)(s.missionTime - zero); }

void Feed(const Simulation &s)
{
    if (!on || !Racing(s)) return;
    if (zero < 0.0) zero = s.challenge == CHALLENGE_GAMES ? s.stagingTime : s.missionTime;
    for (int i = 0; i < GHOST_BOTH; ++i)
    {
        std::vector<GhostFrame> &p = mine.path[i];
        if (!Flown(s, i) || p.size() >= MOST) continue;
        const float t = Clock(s), y = i == GHOST_BOOSTER ? s.boosterY : s.shipY;
        const bool down = Down(s, i);
        if (!p.empty() && (t - p.back().t < (y > HIGH ? STEP_HIGH : STEP) || (down && p.back().burn < 0.0f))) continue;
        p.push_back(Now(s, i));
        if (i == GHOST_SHIP) aside.push_back(s.padShift);
        if (down) p.back().burn = -1.0f;                // the last one
    }
}

bool Finish(int points)
{
    if (!on || !rival.empty() || points <= 0 || points <= best.points) return false;
    mine.points = points;
    if (mine.path[0].size() + mine.path[1].size() < 20) return false;
    best = mine;                                        // the next try is against this one
    if (disk) Save(best, FileOf(key));
    return true;
}
int Best() { return best.points; }

GhostFrame Between(const std::vector<GhostFrame> &p, float t)
{
    if (p.empty()) return GhostFrame{};
    if (t <= p.front().t) return p.front();
    if (t >= p.back().t) return p.back();
    const auto hi = std::upper_bound(p.begin(), p.end(), t, [](float v, const GhostFrame &f) { return v < f.t; });
    const GhostFrame &a = *(hi - 1), &b = *hi;
    const float k = b.t > a.t ? (t - a.t) / (b.t - a.t) : 0.0f;
    GhostFrame f;
    f.t = t;
    f.x = LerpF(a.x, b.x, k); f.y = LerpF(a.y, b.y, k); f.z = LerpF(a.z, b.z, k);
    f.pitch = LerpF(a.pitch, b.pitch, k); f.roll = LerpF(a.roll, b.roll, k); f.heading = LerpF(a.heading, b.heading, k);
    f.burn = std::max(LerpF(a.burn, b.burn, k), 0.0f);
    return f;
}

bool At(const Simulation &s, int which, GhostFrame &f, float &left)
{
    left = 0.0f;
    if (pretend) { f = Now(s, which); f.x += offX; f.y += offY; f.burn = std::max(f.burn, 0.0f); return s.separated; }
    if (!on || zero < 0.0 || best.points <= 0 || !Flown(s, which) || best.path[which].empty()) return false;
    const float t = Clock(s);
    f = Between(best.path[which], t);
    f.burn = std::max(f.burn, 0.0f);
    if (!rival.empty() && which == GHOST_SHIP) { f.x += s.padShift * site::PAD1_X; f.z += s.padShift * site::PAD1_Z; }        // to the tower that is yours
    left = std::max(t - best.path[which].back().t, 0.0f);
    return true;
}
void Pretend(float dx, float dy) { pretend = true; offX = dx; offY = dy; }
}
