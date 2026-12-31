// Whole flights with crosswind and dogleg next to the same ones without: do they still get home, and how far out do they go?
#include "daily.h"
#include "orbit.h"
#include "anomaly.h"
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <algorithm>
float g_sep = 0; float g_step = 10;
struct Result { bool ship = false, booster = false, shipSea = false, boosterSea = false; float zs = 0, zb = 0, maxZs = 0, maxZb = 0, ls = 0, lb = 0, bank = 0, T = 0, sv = 0, bv = 0; bool bad = false; };
Result Fly(int planet, int mission, unsigned seed, float cross, float dogleg, bool say)
{
    static Simulation s; s = Simulation{};
    s.planet = planet; s.gravity = PLANETS[planet].g; s.mission = mission; s.anomalyMode = 0; s.cross = cross; s.dogleg = dogleg; s.windScale = 1.0f; s.anomalySeed = seed;
    ResetSimulation(s);
    s.counting = true; s.countdown = 1.0f + 0.37f * (seed % 23);
    s.missionTime = 0;
    Result r; float next = 0, step = 0.01f;
    const long most = mission == 0 ? 180000 : 400000;
    bool bdone = false, sdone = false;
    for (long i = 0; i < most; ++i)
    {
        if (!s.launched) { s.missionTime = 0; }
        if (g_sep > 0 && s.launched && !s.separated && !s.hotStageActive && s.missionTime >= g_sep) Separate(s);
        UpdateSimulation(s, step);
        if (std::isnan(s.shipOut.z) || std::isnan(s.boosterOut.z) || std::isnan(s.shipOut.lean)) { r.bad = true; break; }
        r.maxZs = std::max(r.maxZs, fabsf(s.shipOut.z)); r.maxZb = std::max(r.maxZb, fabsf(s.boosterOut.z)); r.ls = std::max(r.ls, fabsf(s.shipOut.lean)); r.lb = std::max(r.lb, fabsf(s.boosterOut.lean)); r.bank = std::max(r.bank, fabsf(s.shipOut.bank));
        if (!bdone && (s.boosterCatching || s.boosterCrashed || s.boosterSplashed)) { bdone = true; r.zb = s.boosterOut.z; r.bv = s.boosterOut.vz; }
        if (!sdone && (s.shipCatching || s.shipCrashed || s.shipSplashed)) { sdone = true; r.zs = s.shipOut.z; r.sv = s.shipOut.vz; }
        if (say && s.launched && s.missionTime >= next) { next += g_step; printf("T %5.0f ship y %7.0f z %7.2f vz %6.2f lean %5.2f bank %5.2f e%d o%d | booster y %7.0f z %7.2f vz %6.2f lean %5.2f turn %5.2f push %5.1f rot %5.2f vy %6.1f %s\n", s.missionTime, s.shipY, s.shipOut.z, s.shipOut.vz, s.shipOut.lean, s.shipOut.bank, s.shipEntry, (int)s.orbit, s.boosterY, s.boosterOut.z, s.boosterOut.vz, s.boosterOut.lean, s.boosterOut.turn, s.boosterOut.push, s.boosterRotation, s.boosterVelocity, PhaseName(s.boosterPhase)); }
        if ((s.boosterCaught || s.boosterCrashed || s.boosterSplashed) && (s.shipCaught || s.shipCrashed || s.shipSplashed)) break;
    }
    r.ship = s.shipCaught; r.booster = s.boosterCaught; r.shipSea = s.shipSplashed; r.boosterSea = s.boosterSplashed; r.T = s.missionTime;
    return r;
}
int main(int n, char **a)
{
    const int planet = n > 1 ? atoi(a[1]) : 2, mission = n > 2 ? atoi(a[2]) : 0, count = n > 3 ? atoi(a[3]) : 8; const bool say = n > 4;
    if (getenv("SEP")) g_sep = (float)atof(getenv("SEP")); if (getenv("STEP")) g_step = (float)atof(getenv("STEP"));
    int lostS = 0, lostB = 0, was = 0; float worstS = 0, worstB = 0, mzs = 0, mzb = 0, ls = 0, lb = 0, bank = 0;
    for (int i = 0; i < count; ++i)
    {
        const Result c = say ? Result{} : Fly(planet, mission, i, 0, 0, false), r = Fly(planet, mission, i, (i % 2 ? -1.0f : 1.0f) * (0.5f + 0.13f * (i % 7)), say ? 0.08f : (i % 5 - 2) * 0.055f, say);
        const bool cs = c.ship || c.shipSea, cb = c.booster || c.boosterSea, rs = r.ship || r.shipSea, rb = r.booster || r.boosterSea;
        was += !cs + !cb; lostS += cs && !rs; lostB += cb && !rb;
        if (r.bad) printf("NAN in %d\n", i);
        if ((cs && !rs) || (cb && !rb) || say) printf("#%d: classic %s/%s -> 3D ship %s z %.2f (v %.2f), booster %s z %.2f (v %.2f), T %.0f\n", i, cs ? "ok" : "lost", cb ? "ok" : "lost", rs ? "ok" : "LOST", r.zs, r.sv, rb ? "ok" : "LOST", r.zb, r.bv, r.T);
        worstS = std::max(worstS, fabsf(r.zs)); worstB = std::max(worstB, fabsf(r.zb)); mzs = std::max(mzs, r.maxZs); mzb = std::max(mzb, r.maxZb); ls = std::max(ls, r.ls); lb = std::max(lb, r.lb); bank = std::max(bank, r.bank);
    }
    printf("%-11s mission %d: %d flights, lost more than classic: ship %d booster %d (classic lost %d)  off at the catch: ship %.2f booster %.2f  widest: ship %.0f booster %.0f  lean ship %.2f booster %.2f bank %.2f\n", PLANETS[planet].name, mission, count, lostS, lostB, was, worstS, worstB, mzs, mzb, ls, lb, bank);
}