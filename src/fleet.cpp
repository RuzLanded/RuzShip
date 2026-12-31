// Which booster flies next.

#include "fleet.h"
#include "save_path.h"
#include <algorithm>
#include <fstream>

namespace
{
const char *FLEET_FILE = "fleet.txt";

struct Fleet
{
    FleetBooster now;
    int last = 12;          // highest number built so far
    int record = 0;
    std::vector<FleetBooster> resting;
    int pick = 0;           // 0 = the one on the pad, then those in the hangar, then a new one
};
int room = 0;
bool g_loaded = false;

bool Fine(const FleetBooster &b) { return b.serial > 0 && b.serial < 100000 && b.flights >= 0 && b.flights < 100000; }

Fleet &Get()
{
    static Fleet f;
    if (!g_loaded)
    {
        g_loaded = true;
        f = Fleet{};
        std::ifstream in(savepath::Of(FLEET_FILE));
        Fleet g;
        if (in >> g.now.serial >> g.now.flights >> g.last >> g.record && Fine(g.now))
        {
            FleetBooster b;
            while (g.resting.size() < 8 && in >> b.serial >> b.flights && Fine(b)) g.resting.push_back(b);       // not there in files of older versions
            g.last = std::max(g.last, g.now.serial);
            g.record = std::max(g.record, g.now.flights);
            for (const FleetBooster &r : g.resting) g.last = std::max(g.last, r.serial);
            f = g;
        }
    }
    return f;
}
} // namespace

void ReloadFleet() { g_loaded = false; }

FleetBooster CurrentBooster()
{
    const Fleet &f = Get();
    const int n = (int)f.resting.size();
    return f.pick == 0 ? f.now : (f.pick <= n ? f.resting[f.pick - 1] : FleetBooster{f.last + 1, 0});
}

void SwapBooster(int by)
{
    Fleet &f = Get();
    const int n = (int)f.resting.size() + 2;
    f.pick = ((f.pick + by) % n + n) % n;
}

void FleetRoom(int boosters) { room = boosters; }
std::vector<FleetBooster> RestingBoosters()
{
    const Fleet &f = Get();
    std::vector<FleetBooster> all;
    const int n = (int)f.resting.size();
    for (int i = 0; i < n; ++i) if (f.pick != i + 1) all.push_back(f.resting[i]);
    if (f.pick > 0 && (f.pick <= n || n < room)) all.push_back(f.now);          // they have changed places
    return all;
}

FleetBooster BoosterReturned(FleetBooster b, bool caught)
{
    Fleet &f = Get();
    ++b.flights;
    f.last = std::max(f.last, b.serial);
    if (caught) f.record = std::max(f.record, b.flights);
    f.resting = RestingBoosters();
    f.pick = 0;
    if (caught) f.now = b;
    else if (!f.resting.empty())        // the one that has flown least steps in
    {
        const auto next = std::min_element(f.resting.begin(), f.resting.end(), [](const FleetBooster &p, const FleetBooster &q) { return p.flights < q.flights; });
        f.now = *next;
        f.resting.erase(next);
    }
    else f.now = FleetBooster{f.last + 1, 0};
    f.last = std::max(f.last, f.now.serial);
    std::ofstream out(savepath::Of(FLEET_FILE), std::ios::trunc);
    out << f.now.serial << ' ' << f.now.flights << ' ' << f.last << ' ' << f.record;
    for (const FleetBooster &r : f.resting) out << ' ' << r.serial << ' ' << r.flights;
    out << '\n';
    return f.now;
}

int FleetRecord() { return Get().record; }
