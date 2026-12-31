// Time stamps on both sides of the graphics driver.

#include "frame_time.h"
#include "raylib.h"
#include "rlgl.h"
#include <algorithm>
#include <cstdlib>
#include <cstdio>
#include <vector>

#define GLCALL __stdcall
extern "C" void *GLCALL wglGetProcAddress(const char *name);

namespace
{
using namespace frametime;
const unsigned TIMESTAMP = 0x8E28, RESULT = 0x8866, AVAILABLE = 0x8867;
const int RING = 5;                 // frames whose answers may still be on their way

void (GLCALL *gen)(int, unsigned *) = nullptr;
void (GLCALL *counter)(unsigned, unsigned) = nullptr;
void (GLCALL *state)(unsigned, unsigned, int *) = nullptr;
void (GLCALL *read)(unsigned, unsigned, unsigned long long *) = nullptr;

struct Slot { unsigned id[STAGES] = {}; bool set[STAGES] = {}, waiting = false; } ring[RING];
int at = 0;
bool tried = false, works = false;
double cpuAt[STAGES] = {};
bool cpuSet[STAGES] = {};
float card = 0.0f, processor = 0.0f;
std::vector<float> cards[STAGES], cpus[STAGES];        // since the last report

void Load()
{
    tried = true;
    gen = (decltype(gen))wglGetProcAddress("glGenQueries");
    counter = (decltype(counter))wglGetProcAddress("glQueryCounter");
    state = (decltype(state))wglGetProcAddress("glGetQueryObjectiv");
    read = (decltype(read))wglGetProcAddress("glGetQueryObjectui64v");
    works = gen && counter && state && read;
    if (works) for (Slot &s : ring) gen(STAGES, s.id);
}

// The tenth shortest of a hundred: what it takes when no other program is using the graphics card at that moment.
float Quiet(std::vector<float> &v)
{
    if (v.empty()) return 0.0f;
    const size_t at = v.size() / 10;
    std::nth_element(v.begin(), v.begin() + at, v.end());
    return v[at];
}
void Keep(std::vector<float> &v, float ms) { if (v.size() < 20000) v.push_back(ms); }

void Collect(Slot &s)
{
    if (!s.waiting) return;
    int last = -1;
    for (int i = 0; i < STAGES; ++i) if (s.set[i]) last = i;
    int done = 0;
    if (last >= 0) state(s.id[last], AVAILABLE, &done);
    if (!done) return;
    s.waiting = false;
    unsigned long long before = 0, first = 0, t = 0;
    for (int i = 0; i < STAGES; ++i)
    {
        if (!s.set[i]) continue;
        read(s.id[i], RESULT, &t);
        if (!first) first = t; else Keep(cards[i], (t - before) * 1e-6f);
        before = t;
    }
    const float all = (before - first) * 1e-6f;
    if (all > 0.0f && all < 1000.0f) card = card <= 0.0f ? all : card + (all - card) * 0.12f;
}
} // namespace

namespace frametime
{
void Mark(Stage s)
{
    if (!tried) Load();
    rlDrawRenderBatchActive();                      // what is still being collected belongs to the part before
    cpuAt[s] = GetTime(); cpuSet[s] = true;
    Slot &now = ring[at];
    if (!works || now.waiting) return;
    counter(now.id[s], TIMESTAMP);
    now.set[s] = true;
}
void EndFrame()
{
    double before = 0.0, first = 0.0;
    for (int i = 0; i < STAGES; ++i)
    {
        if (!cpuSet[i]) continue;
        if (first <= 0.0) first = cpuAt[i]; else Keep(cpus[i], (float)(cpuAt[i] - before) * 1000.0f);
        static const bool tell = getenv("STARSHIP_TEST_STAGES") != nullptr;
        if (tell && before > 0.0 && cpuAt[i] - before > 0.1) printf("FRAME stood still for %.0f ms in part %d\n", (cpuAt[i] - before) * 1000.0, i);
        before = cpuAt[i];
        cpuSet[i] = false;
    }
    const float all = (float)(before - first) * 1000.0f;
    processor = processor <= 0.0f ? all : processor + (all - processor) * 0.12f;
    if (!works) return;
    if (ring[at].set[START]) ring[at].waiting = true;
    for (Slot &s : ring) Collect(s);
    at = (at + 1) % RING;
    if (!ring[at].waiting) for (bool &b : ring[at].set) b = false;
}
int Screen()
{
    const int hz = GetMonitorRefreshRate(GetCurrentMonitor());
    return hz >= 30 && hz <= 1000 ? hz : 60;
}
static int g_rate = RATE_SCREEN;
void SetRate(int rate)
{
    // In step with the screen where that is possible (a late picture is shown at once instead of waiting for the
    // next turn); the limit of raylib a little above it catches the cases where the driver does not wait.
    g_rate = rate;
    static int (GLCALL *swap)(int) = (decltype(swap))wglGetProcAddress("wglSwapIntervalEXT");
    if (swap) { if (rate != RATE_SCREEN) swap(0); else if (!swap(-1)) swap(1); }
    SetTargetFPS(rate == RATE_60 ? 60 : rate == RATE_FREE ? 0 : (int)(Screen() * 1.04f + 0.5f));
}
float Budget() { return 1000.0f / (g_rate == RATE_60 ? 60.0f : (float)Screen()); }
const char *RateName(int rate) { return rate == RATE_60 ? "60" : rate == RATE_FREE ? "NO LIMIT" : TextFormat("%d, LIKE THE SCREEN", Screen()); }
float Card() { return card; }
float Processor() { return processor; }
void Report(const char *what)
{
    static const char *NAMES[STAGES] = {"", "game", "shadows", "solids", "shading+clouds", "sprites", "picture", "panels"};
    float a = 0.0f, b = 0.0f;
    printf("FRAME %s:", what);
    for (int i = 1; i < STAGES; ++i)
    {
        const float c = Quiet(cpus[i]), g = Quiet(cards[i]);
        a += c; b += g;
        printf("  %s %.2f/%.2f", NAMES[i], c, g);
        cpus[i].clear(); cards[i].clear();
    }
    printf("  all %.2f/%.2f ms (processor/card)\n", a, b);
}
}
