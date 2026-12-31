// The pages of a space program (see program_ui.h). Every page says where its fields are; keys, controller and
// mouse then work the same way on all of them. Laid out for 1280 x 720 and scaled, like the main menu.

#include "program_ui.h"
#include "arcade.h"
#include "audio.h"
#include "fleet.h"
#include "orbit.h"
#include "pad.h"
#include "starbase.h"
#include "ui.h"
#include "upgrades.h"
#include "util.h"
#include <cstring>

namespace progui
{
using namespace program;
namespace
{
const Color INK = {8, 12, 18, 255}, DIM = {160, 174, 190, 255}, FAINT = {96, 110, 126, 255}, ACCENT = {130, 200, 255, 255}, HILITE = {255, 200, 96, 255}, GOOD = {120, 220, 150, 255}, BAD = {255, 96, 84, 255}, PANEL = {14, 20, 29, 255};

struct Spot { int id; Rectangle r; bool valued; };      // valued: left and right change it
enum { BACK = 900, GO = 901 };

bool g_open = false;
Page g_page = SAVES;
int g_sel = 0, g_lastSel = -1;
float g_turned = 0.0f, g_fresh = 0.0f, g_time = 0.0f, g_bought = 99.0f;
int g_sure = -1; float g_sureT = 0.0f;          // asked once: the second press does it
std::string g_said; float g_saidT = 0.0f; bool g_saidBad = false;
std::vector<SaveInfo> g_saves;
bool g_waits = false;                           // a flight that goes on
std::string g_name; int g_mode = CAREER, g_skill = NORMAL, g_nameIdea = 0;
float g_money = 0.0f, g_know = 0.0f, g_fame = 0.0f;         // what the counters show: they run after the real thing
int g_lines = 0;                                // of the report, on the screen so far
float g_sw = 1280.0f, g_sh = 720.0f;
bool g_flying = false;

// ---------------------------------------------------------------- drawing
float K() { return std::max(std::min(g_sw / 1280.0f, g_sh / 720.0f), 0.5f); }
float W() { return g_sw / K(); }
float H() { return g_sh / K(); }
int Px(float v) { return (int)roundf(v * K()); }
void Txt(const char *t, float x, float y, float size, Color c) { UiText(t, Px(x), Px(y), Px(size), c); }
void Txt(const std::string &t, float x, float y, float size, Color c) { Txt(t.c_str(), x, y, size, c); }
void Right(const char *t, float x, float y, float size, Color c) { UiTextRight(t, Px(x), Px(y), Px(size), c); }
void Mid(const char *t, float x, float y, float size, Color c) { UiTextCentered(t, Px(x), Px(y), Px(size), c); }
void Bold(const char *t, float x, float cy, float cap, Color c, TextAlign al = ALIGN_LEFT) { BoldText(t, x * K(), cy * K(), cap * K(), c, al); }
void Num(const char *t, float x, float cy, float cap, Color c, TextAlign al = ALIGN_LEFT) { BoldNumber(t, x * K(), cy * K(), cap * K(), c, al); }
void Box(float x, float y, float w, float h, Color c) { DrawRectangle(Px(x), Px(y), Px(x + w) - Px(x), Px(y + h) - Px(y), c); }
void Edge(float x, float y, float w, float h, Color c) { DrawRectangleLinesEx({(float)Px(x), (float)Px(y), (float)(Px(x + w) - Px(x)), (float)(Px(y + h) - Px(y))}, std::max(1.0f, roundf(K())), c); }
float Story(const char *t, float x, float y, float w, float size, Color c) { return UiParagraph(t, Px(x), Px(y), Px(w), Px(size), c) / K(); }
float TextW(const char *t, float size) { return UiMeasure(t, Px(size)) / K(); }
float BoldW(const char *t, float cap) { return BoldWidth(t, cap * K()) / K(); }
void Line(float x0, float y0, float x1, float y1, float w, Color c) { SoftLine({x0 * K(), y0 * K()}, {x1 * K(), y1 * K()}, w * K(), c); }
void Disc(float x, float y, float r, Color c) { SoftDisc({x * K(), y * K()}, r * K(), c); }
void Ring(float x, float y, float r, float w, Color c) { SoftRing({x * K(), y * K()}, r * K(), w * K(), c); }
// Text that has to fit: smaller if need be.
void Fit(const char *t, float x, float cy, float cap, float w, Color c) { const float is = BoldW(t, cap); Bold(t, x, cy, is > w ? cap * w / is : cap, c); }

void Star(float x, float y, float r, Color c)
{
    Vector2 p[10];
    for (int i = 0; i < 10; ++i) { const float a = -MY_PI * 0.5f + i * MY_PI / 5.0f, d = i & 1 ? 0.44f * r : r; p[i] = {(x + d * cosf(a)) * K(), (y + d * sinf(a)) * K()}; }
    for (int i = 0; i < 10; i += 2) SoftQuad(p[(i + 9) % 10], p[i], p[i + 1], {x * K(), y * K()}, c);
}
void Flask(float x, float y, float r, Color c)          // science
{
    SoftQuad({(x - 0.30f * r) * K(), (y - 0.25f * r) * K()}, {(x + 0.30f * r) * K(), (y - 0.25f * r) * K()}, {(x + 0.85f * r) * K(), (y + r) * K()}, {(x - 0.85f * r) * K(), (y + r) * K()}, c);
    Line(x - 0.26f * r, y - r, x - 0.26f * r, y, 0.22f * r, c); Line(x + 0.26f * r, y - r, x + 0.26f * r, y, 0.22f * r, c); Line(x - 0.5f * r, y - r, x + 0.5f * r, y - r, 0.26f * r, c);
}
void Coin(float x, float y, float r, Color c) { Ring(x, y, r * 0.86f, r * 0.26f, c); Disc(x, y, r * 0.38f, c); }
void Head(float x, float y, float r, Color suit, bool gone)     // somebody in a helmet
{
    Disc(x, y, r, gone ? Fade(suit, 0.35f) : suit);
    Disc(x + 0.10f * r, y + 0.02f * r, r * 0.68f, {22, 28, 38, 255});
    if (!gone) { Disc(x + 0.36f * r, y - 0.26f * r, r * 0.16f, {200, 225, 255, 220}); SoftBar((x - 0.55f * r) * K(), (y + 1.12f * r) * K(), 1.2f * r * K(), 0.34f * r * K(), suit, suit); }
}
Color Suit(int job) { static const Color C[JOBS] = {{255, 150, 70, 255}, {120, 200, 255, 255}, {150, 225, 150, 255}}; return C[job]; }
void Stars5(float x, float y, float r, int n) { for (int i = 0; i < 5; ++i) Star(x + i * 2.4f * r, y, r, i < n ? HILITE : Fade(WHITE, 0.16f)); }

void Panel(float x, float y, float w, float h, float a = 0.86f) { Box(x, y, w, h, Fade(PANEL, a)); }
// A field that can be chosen. Returns whether it is.
bool Field(const Spot &s, bool can = true)
{
    const bool on = s.id == g_sel;
    const float pop = on ? 1.0f - Smooth01(g_fresh / 0.16f) : 0.0f;
    Box(s.r.x, s.r.y, s.r.width, s.r.height, Fade(on ? LerpColor(PANEL, ACCENT, 0.20f + 0.25f * pop) : PANEL, on ? 0.90f : 0.80f));
    if (on) { Box(s.r.x, s.r.y, 4.0f + 3.0f * pop, s.r.height, can ? HILITE : FAINT); Edge(s.r.x, s.r.y, s.r.width, s.r.height, Fade(can ? HILITE : FAINT, 0.55f)); }
    return on;
}
const Spot *Find(const std::vector<Spot> &v, int id) { for (const Spot &s : v) if (s.id == id) return &s; return nullptr; }
const char *Millions(int m) { return TextFormat("%s%d M", m < 0 ? "-" : "", abs(m)); }

void SayHere(const char *t, bool bad) { g_said = t; g_saidT = 3.2f; g_saidBad = bad; PlayChime(bad ? 8 : 12); }
bool Sure(int id) { if (g_sure == id && g_sureT > 0.0f) { g_sure = -1; return true; } g_sure = id; g_sureT = 3.0f; PlayChime(9); return false; }

// ---------------------------------------------------------------- what is on the pages
enum { C_FLIGHT, C_HALL, C_CONTROL, C_LAB, C_CREW, C_BUILD, C_ARCHIVE, C_LEAVE, C_ALL };
const char *const CENTRE_NAME[C_ALL] = {"CONTINUE THE FLIGHT", "ASSEMBLY HALL", "MISSION CONTROL", "RESEARCH LAB", "CREW QUARTERS", "BUILDINGS", "ARCHIVE", "SAVE AND LEAVE"};
enum { H_MISSION, H_ENGINES, H_TANKS, H_TILES, H_CARGO, H_LANDING, H_BOOSTER, H_TIME, H_SKY, H_ROWS, H_KIT = 20, H_CREW = 40 };
const char *const HALL_NAME[H_ROWS] = {"MISSION", "ENGINES", "TANKS", "HEAT SHIELD", "CARGO", "LANDING", "BIG RUZ", "TIME OF DAY", "WEATHER"};
enum { P_RESUME, P_BOOKS, P_SAVE, P_LOAD, P_LAUNCH, P_HALL, P_LEAVE, P_SETTINGS, P_KEYS, P_ALL };
const char *const PAUSE_NAME[P_ALL] = {"RESUME", "FINISH THE FLIGHT", "QUICKSAVE", "QUICKLOAD", "BACK TO THE LAUNCH PAD", "BACK TO THE ASSEMBLY HALL", "TO THE SPACE CENTRE", "SETTINGS", "CONTROLS"};
const char *const HOURS[4] = {"DAWN", "NOON", "SUNSET", "NIGHT"}, *const SKIES[4] = {"CLEAR", "CLOUDY", "RAIN", "STORM"};
const char *const SHORT[EXPERIMENTS] = {"THERM", "BARO", "CAM", "CREW", "RAD", "SPEC", "PLANT", "ROCK"};
const char *const IDEAS[] = {"PROGRAM 1", "ROAD TO MARS", "TWIN ROCKETS", "BIG STEEL TUBE", "AXOLOTL SPACE", "TO THE MOON", "PROGRAM 2", "PROGRAM 3"};

bool Has(int row)        // of the space centre
{
    if (row == C_FLIGHT) return g_waits;
    if (row == C_CONTROL || row == C_BUILD) return Career();
    return true;
}
bool PauseHas(int row, const Simulation &s)
{
    const bool hard = Get().skill == HARD;
    if (row == P_BOOKS) return program::Now().started;
    if (row == P_SAVE) return !hard && s.launched && !s.shipCrashed;
    if (row == P_LOAD) return !hard && HasFlight(0);
    if (row == P_LAUNCH) return !hard && s.launched;
    if (row == P_HALL) return !hard || !program::Now().started;
    if (row == P_LEAVE) return true;
    return true;
}
Rectangle Node(int t)
{
    const TechInfo &i = TechOf(t);
    const float w = 138.0f, step = (W() - 80.0f - w) / (TECH_COLS - 1);
    return {40.0f + i.col * step, 96.0f + i.row * 0.182f * (H() - 60.0f), w, 54.0f};
}
float HallRow(int i) { return 74.0f + i * 37.0f; }
const Simulation *g_sim = nullptr;

std::vector<Spot> Spots()
{
    std::vector<Spot> v;
    const float w = W(), h = H();
    auto add = [&](int id, float x, float y, float ww, float hh, bool valued = false) { v.push_back({id, {x, y, ww, hh}, valued}); };
    switch (g_page)
    {
        case SAVES:
            add(GO, 64, 170, 520, 58);
            for (size_t i = 0; i < g_saves.size() && i < 6; ++i) add((int)i, 64, 238.0f + 66.0f * i, 520, 58);
            break;
        case NEW_ONE:
            add(0, 64, 132, 560, 56, true);
            for (int i = 0; i < MODES; ++i) add(10 + i, 64.0f + i * 390.0f, 222, 372, 176);
            if (g_mode != SANDBOX) for (int i = 0; i < SKILLS; ++i) add(20 + i, 64.0f + i * 390.0f, 430, 372, 118);
            add(GO, 64, h - 132, 372, 58);
            break;
        case CENTRE:
        {
            float y = 92.0f + 0.35f * std::max(h - 720.0f, 0.0f);
            for (int i = 0; i < C_ALL; ++i) if (Has(i)) { add(i, 40, y, 372, 56); y += 62.0f; }
            break;
        }
        case CONTROL:
        {
            const float cw = 0.5f * (w - 100.0f);
            for (size_t i = 0; i < Get().offers.size() && i < 6; ++i) add((int)i, 40, 104.0f + 94.0f * i, cw, 88);
            for (size_t i = 0; i < Get().active.size() && i < 6; ++i) add(100 + (int)i, 60.0f + cw, 104.0f + 94.0f * i, cw, 88);
            break;
        }
        case LAB: for (int t = 0; t < TECHS; ++t) v.push_back({t, Node(t), false}); break;
        case HALL:
        {
            for (int i = 0; i <= H_CARGO; ++i) add(i, 40, HallRow(i), 500, 33, true);
            const float kit = HallRow(5);
            for (int e = 0; e < EXPERIMENTS; ++e) add(H_KIT + e, 172.0f + 46.0f * e, kit, 42, 33);
            for (int c = 0; c < SEATS; ++c) add(H_CREW + c, 172.0f + 123.0f * c, HallRow(6), 119, 33, true);
            for (int i = H_LANDING; i < H_ROWS; ++i) add(i, 40, HallRow(i + 2), 500, 33, true);
            add(GO, 40, HallRow(11) + 6.0f, 500, 54);
            break;
        }
        case CREW:
        {
            const auto &p = Get().people;
            const float cw = 0.5f * (w - 480.0f);
            const size_t from = p.size() > 14 ? p.size() - 14 : 0;
            for (size_t i = from; i < p.size(); ++i) add((int)i, 40.0f + (cw + 12.0f) * ((i - from) & 1), 104.0f + 74.0f * ((i - from) / 2), cw, 66);
            for (int j = 0; j < JOBS; ++j) add(100 + j, w - 380.0f, 150.0f + 100.0f * j, 340, 88);
            break;
        }
        case BUILDINGS:
            for (int f = 0; f < FACILITIES; ++f) add(f, 40, 84.0f + 38.0f * f, 500, 34);
            for (int u = 0; u < UPGRADES; ++u) add(100 + u, 40, 84.0f + 38.0f * FACILITIES + 26.0f + 38.0f * u, 500, 34);
            break;
        case ARCHIVE:
            for (int p = 0; p < PLACES; ++p) for (int e = 0; e < EXPERIMENTS; ++e) if (NoteOf(e, p)) add(p * 10 + e, 236.0f + 47.0f * e, 112.0f + 29.0f * p, 43, 25);
            break;
        case REPORT: add(GO, 0.5f * w - 160.0f, h - 96.0f, 320, 54); break;
        case PAUSE:
        {
            float y = 150.0f;
            for (int i = 0; i < P_ALL; ++i) if (g_sim && PauseHas(i, *g_sim)) { add(i, 64, y, 440, 46); y += 51.0f; }
            break;
        }
        default: break;
    }
    return v;
}

int FirstOf(Page p)
{
    switch (p)
    {
        case SAVES: return g_saves.empty() ? (int)GO : 0;
        case CENTRE: return g_waits ? C_FLIGHT : (Career() && Get().active.empty() && Get().flights < 3) ? C_CONTROL : C_HALL;
        case REPORT: return GO;
        case CREW: return 100;
        case ARCHIVE: return P_LOW * 10;
        case LAB: for (int t = 0; t < TECHS; ++t) if (CanLearn(t)) return t; return 0;
        case PAUSE: return P_RESUME;
        case NEW_ONE: return 10;
        default: return 0;
    }
}
void Turn(Page p, int sel = -1)
{
    if (g_open && p != g_page) PlayChime(p == CENTRE || p == SAVES ? 11 : 10);
    g_page = p; g_turned = g_fresh = 0.0f; g_sure = -1; g_saidT = 0.0f; g_lines = 0;
    if (p == SAVES) g_saves = Saves();
    if (p == CENTRE) g_waits = HasFlight(1);
    if (p == HALL) SetDesign(Get().design);         // somebody may have been lost since
    g_sel = sel >= 0 ? sel : FirstOf(p); g_lastSel = g_sel;
}
Page Up(Page p) { return p == NEW_ONE || p == CENTRE ? SAVES : CENTRE; }

// The nearest field in that direction.
int Neighbour(const std::vector<Spot> &v, int dx, int dy)
{
    const Spot *from = Find(v, g_sel);
    if (!from) return v.empty() ? -1 : v[0].id;
    const float x = from->r.x + 0.5f * from->r.width, y = from->r.y + 0.5f * from->r.height;
    int best = -1, around = -1;
    float least = 1e9f, far = -1e9f;
    for (const Spot &s : v)
    {
        if (s.id == g_sel) continue;
        const float sx = s.r.x + 0.5f * s.r.width - x, sy = s.r.y + 0.5f * s.r.height - y;
        // Room between the two along the way, and how far they are apart across it.
        const float along = dx ? sx * dx : sy * dy;
        const float gap = dx ? std::max(fabsf(sy) - 0.5f * (from->r.height + s.r.height), 0.0f) : std::max(fabsf(sx) - 0.5f * (from->r.width + s.r.width), 0.0f);
        const float off = dx ? fabsf(sy) : fabsf(sx);
        // What stands in line comes first, even if something beside it is nearer.
        if (along > 4.0f) { const float d = along + 3.0f * gap + 0.12f * off + (gap > 0.0f ? (dx ? 260.0f : 120.0f) : 0.0f); if (d < least) { least = d; best = s.id; } }
        else if (along < -4.0f && dy) { const float d = -along - 6.0f * gap - 0.2f * off; if (d > far) { far = d; around = s.id; } }       // from the last one to the first
    }
    return best >= 0 ? best : dy ? around : -1;
}

// ---------------------------------------------------------------- the assembly hall
Design Drawn() { return Get().design; }
int CycleOpen(int v, int by, int n, bool (*open)(int)) { for (int i = 0; i < n; ++i) { v = (v + by + n) % n; if (open(v)) return v; } return v; }
void ChangeHall(int id, int by)
{
    Design d = Drawn();
    const Design was = d;
    if (id == H_MISSION)
    {
        int at = 0;
        for (int i = 0; i < MISSIONS; ++i) if (MissionOf(i).mission == d.mission) at = i;
        at = CycleOpen(at, by, MISSIONS, [](int i) { return MissionOpen(MissionOf(i).mission); });
        d.mission = MissionOf(at).mission;
    }
    else if (id == H_ENGINES) d.engines = CycleOpen(d.engines, by, GRADES, [](int i) { return GradeOpen(0, i); });
    else if (id == H_TANKS) d.tanks = CycleOpen(d.tanks, by, GRADES, [](int i) { return GradeOpen(1, i); });
    else if (id == H_TILES) d.tiles = CycleOpen(d.tiles, by, GRADES, [](int i) { return GradeOpen(2, i); });
    else if (id == H_CARGO) d.cargo += 5 * by;
    else if (id == H_LANDING) d.landing = (d.landing + LANDING_PLANS + by) % LANDING_PLANS;
    else if (id == H_BOOSTER) { SwapBooster(by); PlayChime(9); return; }
    else if (id == H_TIME) d.time = (d.time + 4 + by) % 4;
    else if (id == H_SKY) d.weather = (d.weather + 4 + by) % 4;
    else if (id >= H_CREW && id < H_CREW + SEATS)
    {
        const auto &p = Get().people;
        int &c = d.crew[id - H_CREW];
        const int n = (int)p.size() + 1;
        for (int i = 0; i < n; ++i)
        {
            c = (c + 1 + by + n) % n - 1;
            bool taken = c >= 0 && p[(size_t)c].lost;
            for (int o = 0; o < SEATS; ++o) taken |= c >= 0 && o != id - H_CREW && d.crew[o] == c;
            if (!taken) break;
        }
    }
    SetDesign(d);
    const Design now = Drawn();
    if (std::memcmp(&now, &was, sizeof now) == 0)
    {
        const char *why = id == H_CARGO ? (InfoOf(d.mission).cargo ? (by > 0 ? "A BIGGER ASSEMBLY HALL LIFTS MORE" : "EMPTY") : "THIS MISSION HAS ITS OWN CARGO") : id == H_LANDING ? "THE TOWER NEEDS CATCH ARMS FIRST: SEE THE RESEARCH LAB"
            : id >= H_CREW && id < H_CREW + SEATS ? (Knows(T_CABIN) ? "NOBODY FLIES ALONG ON THIS ONE" : "PEOPLE NEED A CREW CABIN: SEE THE RESEARCH LAB") : id == H_TANKS ? "MORE IN THE RESEARCH LAB, AND ON A STRONGER LAUNCH PAD" : "MORE IN THE RESEARCH LAB";
        SayHere(why, true);
    }
    else PlayChime(9);
}
void ToggleKit(int e)
{
    Design d = Drawn();
    int n = 0;
    for (int i = 0; i < EXPERIMENTS; ++i) n += (int)(d.kit >> i & 1u);
    if (!Knows(ExperimentOf(e).tech)) { SayHere(TextFormat("NEEDS RESEARCH: %s", TechOf(ExperimentOf(e).tech).name), true); return; }
    if (!(d.kit >> e & 1u) && n >= KitMost()) { SayHere(TextFormat("ONLY %d FIT IN: A BIGGER ASSEMBLY HALL HAS ROOM FOR MORE", KitMost()), true); return; }
    d.kit ^= 1u << e;
    SetDesign(d);
    PlayChime(9);
}

// What would help somebody who looks at the space centre.
std::string Advice()
{
    const State &g = Get();
    if (g_waits) return "A flight is still going on. Continue it, or it is lost when a new one starts.";
    int can = 0;
    for (int t = 0; t < TECHS; ++t) can += CanLearn(t) && TechOf(t).cost <= g.science ? 1 : 0;
    if (Free()) return "Everything is open. Build something and see how far it gets.";
    if (g.flights == 0) return Career() && g.active.empty() ? std::string("Take a contract or two in mission control, then build your first rocket.") : std::string(pad::Say("Build your first rocket: the ten kilometre hop is a good start. {<L3>|E} runs the experiments in flight."));
    if (can) return can == 1 ? "The lab can research something new." : TextFormat("The lab can research %d new things.", can);
    if (Career() && g.active.empty()) return "No contracts: mission control has work for you.";
    for (int w = 0; w < FIRSTS; ++w)
        if (!(g.firsts >> w & 1u))
        {
            static const int NEEDS[FIRSTS] = {T_PROTOTYPE, T_PROTOTYPE, T_STACK, T_STACK, T_ARMS, T_ARMS, T_ARMS, T_DOOR, T_DOOR, T_DOOR, T_DOCK, T_CARGO, T_CABIN, T_LIFE, T_LANDER, T_LANDER, T_MARS};
            if (Knows(NEEDS[w])) return std::string("Nobody has done this yet: ") + program::FirstOf(w).what + ".";
        }
    return g.tech[T_MARS] ? "Mars is waiting." : "More science opens more of the tech tree. New places pay best.";
}
} // namespace

void Open(Page p)
{
    g_open = true; Turn(p); g_time = 0.0f;
    if (!On()) return;
    g_money = (float)Get().money; g_know = (float)Get().science; g_fame = (float)Get().fame;
    if (p == REPORT) { g_money -= (float)LastReport().money; g_know -= LastReport().science; g_fame -= (float)LastReport().fame; }      // as it was before the flight
}
void Close() { g_open = false; }
bool IsOpen() { return g_open; }
Page Now() { return g_page; }
void Select(int id) { g_sel = g_lastSel = id; g_fresh = 1.0f; g_turned = 1.0f; g_lines = 99; if (g_page == NEW_ONE) g_name = "ROAD TO MARS"; }
bool ShowsRocket() { return g_open && g_page == HALL; }

// ---------------------------------------------------------------- keys
Result Update(float dt, const Simulation &s, bool flying, bool still)
{
    g_sw = (float)std::max(GetScreenWidth(), 1); g_sh = (float)std::max(GetScreenHeight(), 1);
    g_time += dt; g_turned += dt; g_fresh += dt; g_bought += dt; g_saidT -= dt; g_sureT -= dt;
    g_sim = &s; g_flying = flying;
    if (On())
    {
        const float a = SmoothAlpha(6.0f, dt);
        auto run = [&](float &now, float to) { now += (to - now) * a; if (fabsf(to - now) < 0.5f) now = to; };
        if (g_page != REPORT || g_lines >= (int)LastReport().lines.size()) { run(g_money, (float)Get().money); run(g_know, (float)Get().science); run(g_fame, (float)Get().fame); }
    }
    if (still) return NOTHING;
    const std::vector<Spot> v = Spots();
    if (!Find(v, g_sel) && !v.empty()) g_sel = v[0].id;
    const bool naming = g_page == NEW_ONE && g_sel == 0;
    auto step = [](int key) { return IsKeyPressed(key) || IsKeyPressedRepeat(key); };
    int dy = (int)(step(KEY_DOWN) || pad::Step(pad::DOWN)) - (int)(step(KEY_UP) || pad::Step(pad::UP));
    int dx = (int)(step(KEY_RIGHT) || pad::Step(pad::RIGHT)) - (int)(step(KEY_LEFT) || pad::Step(pad::LEFT));
    int by = 0;
    const Spot *at = Find(v, g_sel);
    if (at && at->valued && dx) { by = dx; dx = 0; }
    // Three seats next to each other: left and right change who sits there, up and down go on.
    if (dx || dy) { const int to = Neighbour(v, dx, dy); if (to >= 0) g_sel = to; }
    bool go = (IsKeyPressed(KEY_ENTER) && !IsKeyDown(KEY_LEFT_ALT) && !IsKeyDown(KEY_RIGHT_ALT)) || (IsKeyPressed(KEY_SPACE) && !naming) || pad::Pressed(pad::A);
    const Vector2 m = GetMousePosition(), moved = GetMouseDelta(), mouse = {m.x / K(), m.y / K()};
    for (const Spot &p : v)
    {
        if (!CheckCollisionPointRec(mouse, p.r)) continue;
        if (moved.x != 0.0f || moved.y != 0.0f || IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) g_sel = p.id;
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) { if (p.valued && !(g_page == NEW_ONE)) by = mouse.x < p.r.x + (g_page == HALL && p.r.width > 200.0f ? 0.62f : 0.5f) * p.r.width ? -1 : 1; else go = true; }
        if (p.valued && GetMouseWheelMove() != 0.0f) by = GetMouseWheelMove() > 0.0f ? 1 : -1;
    }
    if (g_sel != g_lastSel) { g_fresh = 0.0f; g_lastSel = g_sel; g_sure = -1; PlayChime(9); }

    // The report comes line by line; a press brings all of it.
    if (g_page == REPORT)
    {
        const int all = (int)LastReport().lines.size();
        if (g_lines < all)
        {
            const int due = std::min(all, (int)((g_turned - 0.5f) / 0.34f) + 1);
            if (due > g_lines && g_turned > 0.5f) { const ReportLine &l = LastReport().lines[(size_t)g_lines]; ++g_lines; PlayChime(l.tone == 3 ? SOUND_FANFARE : l.tone == 2 ? 8 : l.tone == 1 ? 12 : 9); }
            if (go) { g_lines = all; return NOTHING; }
        }
    }

    const bool out = IsKeyPressed(KEY_ESCAPE) || pad::Pressed(pad::B) || pad::Pressed(pad::START) || (IsKeyPressed(KEY_BACKSPACE) && !naming);
    if (out)
    {
        if (g_page == PAUSE) return RESUME;
        if (g_page == SAVES) return CLOSE;
        if (g_page == CENTRE) { Leave(); Turn(SAVES); return NOTHING; }
        if (g_page == REPORT) { Turn(CENTRE); return NOTHING; }
        const Page was = g_page;
        Turn(Up(g_page));
        if (g_page == CENTRE) { static const int LINE[PAGES] = {0, 0, 0, C_CONTROL, C_LAB, C_HALL, C_CREW, C_BUILD, C_ARCHIVE, C_HALL, 0}; g_sel = g_lastSel = LINE[was]; }
        return NOTHING;
    }

    switch (g_page)
    {
        case SAVES:
            if (g_sel == GO) { if (go) { g_name.clear(); g_mode = CAREER; g_skill = NORMAL; g_nameIdea = -1; Turn(NEW_ONE); } break; }
            if (g_sel < (int)g_saves.size())
            {
                if (go) { if (Load(g_saves[(size_t)g_sel].folder)) { Turn(CENTRE); g_money = (float)Get().money; g_know = (float)Get().science; g_fame = (float)Get().fame; PlayChime(12); } else SayHere("THIS PROGRAM CANNOT BE READ", true); }
                else if ((IsKeyPressed(KEY_DELETE) || pad::Pressed(pad::X)) && Sure(g_sel)) { PutAway(g_saves[(size_t)g_sel].folder); g_saves = Saves(); g_sel = g_lastSel = g_saves.empty() ? (int)GO : 0; SayHere("PUT AWAY: IT IS IN THE FOLDER SAVES/PUT AWAY", false); }
            }
            break;
        case NEW_ONE:
        {
            if (naming)
            {
                for (int c = GetCharPressed(); c > 0; c = GetCharPressed())
                {
                    if (c >= 'a' && c <= 'z') c += 'A' - 'a';
                    if (g_name.size() < 18 && ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || (c == ' ' && !g_name.empty()))) { g_name += (char)c; g_nameIdea = -1; }
                }
                if (step(KEY_BACKSPACE) && !g_name.empty()) g_name.pop_back();
                const int n = (int)(sizeof(IDEAS) / sizeof(IDEAS[0]));
                if (by) { g_nameIdea = (g_nameIdea + by + n) % n; g_name = IDEAS[g_nameIdea]; PlayChime(9); }
                if (go) g_sel = 10 + g_mode;
                break;
            }
            while (GetCharPressed() > 0) {}
            if (!go) break;
            if (g_sel >= 10 && g_sel < 10 + MODES) { g_mode = g_sel - 10; PlayChime(12); g_sel = g_mode == SANDBOX ? (int)GO : 20 + g_skill; }
            else if (g_sel >= 20 && g_sel < 20 + SKILLS) { g_skill = g_sel - 20; PlayChime(12); g_sel = GO; }
            else if (g_sel == GO)
            {
                std::string name = g_name;
                if (name.empty()) for (const char *i : IDEAS) { name = i; bool there = false; for (const SaveInfo &q : g_saves) there |= q.name == name; if (!there) break; }
                if (Create(name, g_mode, g_skill)) { Turn(CENTRE); g_money = 0.0f; g_know = g_fame = 0.0f; PlayChime(SOUND_FANFARE); }
                else { g_sel = 0; SayHere("THERE IS A PROGRAM OF THAT NAME ALREADY", true); }
            }
            break;
        }
        case CENTRE:
            if (!go) break;
            switch (g_sel)
            {
                case C_FLIGHT: return CONTINUE_FLIGHT;
                case C_HALL: Turn(HALL, H_MISSION); break;
                case C_CONTROL: Turn(CONTROL); break;
                case C_LAB: Turn(LAB); break;
                case C_CREW: Turn(CREW); break;
                case C_BUILD: Turn(BUILDINGS); break;
                case C_ARCHIVE: Turn(ARCHIVE); break;
                default: Leave(); Turn(SAVES); break;
            }
            break;
        case CONTROL:
            if (g_sel >= 100) { if (go && g_sel - 100 < (int)Get().active.size() && Sure(g_sel)) { GiveUp(g_sel - 100); SayHere("GIVEN BACK, WITH THE ADVANCE", true); } }
            else if (go && g_sel < (int)Get().offers.size())
            {
                if (Accept(g_sel)) { g_bought = 0.0f; SayHere("SIGNED. THE ADVANCE IS ON ITS WAY", false); }
                else SayHere(TextFormat("%d CONTRACTS AT A TIME: MISSION CONTROL NEEDS MORE DESKS", ActiveMost()), true);
            }
            break;
        case LAB:
            if (!go) break;
            if (Get().tech[g_sel]) SayHere("KNOWN ALREADY", true);
            else if (Learn(g_sel)) { g_bought = 0.0f; SayHere(TextFormat("RESEARCHED: %s", TechOf(g_sel).name), false); PlayChime(SOUND_FANFARE); }
            else if (TechOf(g_sel).col >= LabCols()) SayHere("THE LAB IS TOO SMALL FOR THAT: SEE BUILDINGS", true);
            else if (!CanLearn(g_sel)) SayHere("SOMETHING BEFORE IT IS MISSING", true);
            else SayHere(TextFormat("%d MORE SCIENCE NEEDED", TechOf(g_sel).cost - Get().science), true);
            break;
        case HALL:
            if (g_sel == GO)
            {
                if (!go) break;
                if (const char *no = NoGo(Drawn())) { SayHere(no, true); break; }
                if (g_waits && !Sure(GO)) { SayHere("ANOTHER FLIGHT IS STILL GOING ON: PRESS AGAIN TO GIVE IT UP", true); g_sure = GO; g_sureT = 3.0f; break; }
                ForgetFlight(1); g_waits = false;
                return TO_PAD;
            }
            if (g_sel >= H_KIT && g_sel < H_KIT + EXPERIMENTS) { if (go) ToggleKit(g_sel - H_KIT); }
            else if (by || go) ChangeHall(g_sel, by ? by : 1);
            break;
        case CREW:
            if (go && g_sel >= 100)
            {
                const std::string who = NextHire();
                if (Hire(g_sel - 100)) { g_bought = 0.0f; SayHere(TextFormat("WELCOME ABOARD, %s", who.c_str()), false); }
                else { int n = 0; for (const Person &p : Get().people) n += p.lost ? 0 : 1; SayHere(n >= PeopleMost() ? "NO BED LEFT: THE CREW QUARTERS ARE FULL" : "NOT ENOUGH MONEY", true); }
            }
            break;
        case BUILDINGS:
            if (!go) break;
            if (g_sel < 100 ? Enlarge(g_sel) : BuyUpgrade(g_sel - 100)) { g_bought = 0.0f; SayHere("BUILT", false); PlayChime(SOUND_FANFARE); }
            else SayHere((g_sel < 100 ? PriceOfLevel(g_sel) : ::PriceOf(g_sel - 100)) == 0 ? "AS BIG AS IT GETS" : "NOT ENOUGH MONEY", true);
            break;
        case REPORT: if (go) Turn(CENTRE); break;
        case PAUSE:
            if (!go) break;
            switch (g_sel)
            {
                case P_RESUME: return RESUME;
                case P_BOOKS: if (Over(s) || Sure(P_BOOKS)) return FINISH; SayHere("IT IS STILL FLYING: PRESS AGAIN, AND WHAT IS UP THERE IS LOST", true); g_sure = P_BOOKS; g_sureT = 3.0f; break;
                case P_SAVE: return QUICK_SAVE;
                case P_LOAD: return QUICK_LOAD;
                case P_LAUNCH: return TO_LAUNCH;
                case P_HALL: return TO_HALL;
                case P_LEAVE: return LEAVE_FLIGHT;
                case P_SETTINGS: return SETTINGS;
                case P_KEYS: return CONTROLS;
                default: break;
            }
            break;
        default: break;
    }
    return NOTHING;
}

// ---------------------------------------------------------------- the picture behind
bool Camera(Camera3D &c, float dt)
{
    if (!g_open || g_page == HALL || g_page == PAUSE) return false;
    struct View { Vector3 from, at; float fov; };
    static const View WIDE = {{74.0f, 46.0f, 62.0f}, {-26.0f, 2.0f, -34.0f}, 50.0f};
    static const View PLACE[C_ALL] = {WIDE, {{-34.0f, 15.0f, -44.0f}, {2.0f, 9.0f, -92.0f}, 52.0f}, {{-38.0f, 7.0f, -51.0f}, {-60.0f, 1.0f, -70.0f}, 50.0f}, {{-46.0f, 6.0f, 36.5f}, {-61.0f, 0.4f, 24.0f}, 48.0f},
        {{-87.0f, 5.6f, 36.0f}, {-97.5f, 1.2f, 22.0f}, 50.0f}, {{30.0f, 40.0f, 46.0f}, {-30.0f, 0.0f, -20.0f}, 54.0f}, {{-31.0f, 6.5f, 62.0f}, {-57.0f, 3.6f, 47.0f}, 50.0f}, WIDE};
    static const View SITE[FACILITIES] = {PLACE[C_CONTROL], PLACE[C_LAB], PLACE[C_HALL], {{-26.0f, 9.0f, 24.0f}, {0.0f, 9.0f, 0.0f}, 56.0f}, PLACE[C_CREW], PLACE[C_ARCHIVE]};
    View v = WIDE;
    if (g_page == CENTRE) v = PLACE[std::min(std::max(g_sel, 0), (int)C_ALL - 1)];
    else if (g_page == CONTROL) v = PLACE[C_CONTROL];
    else if (g_page == LAB) v = PLACE[C_LAB];
    else if (g_page == CREW) v = PLACE[C_CREW];
    else if (g_page == ARCHIVE) v = PLACE[C_ARCHIVE];
    else if (g_page == BUILDINGS)
    {
        if (g_sel >= 0 && g_sel < FACILITIES) v = SITE[g_sel];
        else { Camera3D k = c; if (SiteCamera(k, g_sel - 100, g_time)) v = {k.position, k.target, k.fovy}; }
    }
    // It glides from one place to the next, on a bow over the roofs.
    static View now = WIDE, from = WIDE, to = WIDE;
    static float t = 9.0f;
    static bool was = false;
    if (!was || g_time < 0.05f) { now = from = to = v; t = 9.0f; }
    was = true;
    if (fabsf(v.at.x - to.at.x) + fabsf(v.at.z - to.at.z) > 0.5f) { from = now; t = 0.0f; }
    to = v;
    t += dt;
    const float u = Smooth01(std::min(t / 0.9f, 1.0f)), far = std::min(hypotf(to.at.x - from.at.x, to.at.z - from.at.z) / 90.0f, 1.0f);
    now.from = VLerp(from.from, to.from, u); now.from.y += 14.0f * far * sinf(MY_PI * u);
    now.at = VLerp(from.at, to.at, u); now.fov = LerpF(from.fov, to.fov, u);
    const float a = 0.05f * sinf(g_time * 0.17f), dx = now.from.x - now.at.x, dz = now.from.z - now.at.z;
    c.position = {now.at.x + dx * cosf(a) - dz * sinf(a), now.from.y + 0.35f * sinf(g_time * 0.29f), now.at.z + dx * sinf(a) + dz * cosf(a)};
    c.target = now.at;
    // The page covers the left side: what it is about stands to the right of it.
    if (g_page == CENTRE || g_page == BUILDINGS)
    {
        const float d = sqrtf(dx * dx + dz * dz), l = 0.20f * d;
        c.target.x -= l * dz / d; c.target.z += l * dx / d; c.position.x -= l * dz / d; c.position.z += l * dx / d;
    }
    c.up = {0, 1, 0};
    c.fovy = now.fov;
    return true;
}

// ---------------------------------------------------------------- pages
static void Counters()
{
    const float y = 28.0f;
    float x = W() - 40.0f;
    const float flash = 1.0f - Smooth01(g_bought / 0.7f);
    auto one = [&](float value, const char *unit, int what, Color c)
    {
        const char *t = TextFormat("%.0f%s", value, unit);
        Num(t, x, y, 13.0f, LerpColor(WHITE, c, 0.25f + 0.75f * flash), ALIGN_RIGHT);
        x -= BoldW(t, 13.0f) + 22.0f;
        if (what == 0) Coin(x, y, 9.0f, c); else if (what == 1) Flask(x, y, 9.0f, c); else Star(x, y, 10.0f, c);
        x -= 38.0f;
    };
    if (Free()) return;
    if (Career()) one(g_fame, "", 2, HILITE);
    one(g_know, "", 1, ACCENT);
    if (Career()) one(g_money, " M", 0, GOOD);
}
static void Top(const char *title)
{
    const float in = Smooth01(g_turned / 0.22f);
    Box(0, 0, W() + 2, 56, Fade(INK, 0.90f));
    Box(0, 56, W() + 2, 2, Fade(ACCENT, 0.45f));
    Bold(title, 40.0f + 10.0f * (1.0f - in), 28, 17, Fade(WHITE, in));
    if (On()) Txt(TextFormat("%s   -   %s", Get().name.c_str(), Free() ? MODE_NAME[SANDBOX] : TextFormat("%s, %s", MODE_NAME[Get().mode], SKILL_NAME[Get().skill])), 58.0f + BoldW(title, 17), 19, 15, Fade(DIM, in));
    if (On()) Counters();
}
static void Bottom(const char *hint)
{
    Box(0, H() - 40, W() + 2, 42, Fade(INK, 0.86f));
    if (g_saidT > 0.0f)
    {
        const float a = Smooth01(std::min(g_saidT / 0.4f, 1.0f));
        Bold(g_said.c_str(), W() - 40, H() - 20, 11, Fade(g_saidBad ? BAD : GOOD, a), ALIGN_RIGHT);
    }
    Txt(pad::Say(hint), 40, H() - (pad::Used() ? 31 : 29), pad::Used() ? 18 : 15, pad::Used() ? WHITE : DIM);
}
static void Shade(float a) { DrawRectangle(0, 0, (int)g_sw + 1, (int)g_sh + 1, Fade(INK, a)); }

static void DrawSaves(const std::vector<Spot> &v)
{
    DrawRectangleGradientH(0, 0, Px(760), (int)g_sh, Fade(INK, 0.92f), Fade(INK, 0.0f));
    Bold("SPACE PROGRAM", 64, 82, 34, WHITE);
    DrawRectangleGradientH(Px(64), Px(112), Px(520), std::max(Px(2), 1), Fade(ACCENT, 0.9f), Fade(ACCENT, 0.1f));
    Txt("Start with one engine and a stand in the sand. End on Mars.", 64, 124, 17, DIM);
    for (const Spot &s : v)
    {
        const bool on = Field(s);
        if (s.id == GO) { Bold("+   NEW PROGRAM", s.r.x + 22, s.r.y + 29, 14, on ? HILITE : WHITE); continue; }
        const SaveInfo &i = g_saves[(size_t)s.id];
        const bool ask = g_sure == s.id && g_sureT > 0.0f;
        Fit(ask ? "PRESS AGAIN TO PUT IT AWAY" : i.name.c_str(), s.r.x + 22, s.r.y + 20, 13, 300, ask ? BAD : on ? HILITE : WHITE);
        Txt(TextFormat("%s%s   -   %d %s%s", MODE_NAME[i.mode], i.mode == SANDBOX ? "" : TextFormat(", %s", SKILL_NAME[i.skill]), i.flights, i.flights == 1 ? "FLIGHT" : "FLIGHTS", i.flying ? "   -   ONE IN FLIGHT" : ""), s.r.x + 22, s.r.y + 33, 14, DIM);
        if (i.mode == CAREER) Right(Millions(i.money), s.r.x + s.r.width - 18, s.r.y + 10, 17, GOOD);
        if (i.mode != SANDBOX) Right(TextFormat("%d OF %d RESEARCHED", i.techs, (int)TECHS), s.r.x + s.r.width - 18, s.r.y + 33, 14, DIM);
    }
    if (g_saves.size() > 6) Txt(TextFormat("AND %d OLDER ONES IN THE FOLDER SAVES", (int)g_saves.size() - 6), 64, 238.0f + 66.0f * 6, 14, FAINT);
    Bottom(g_sel == GO || g_saves.empty() ? "{<A>|ENTER}  START      {<B>|ESC}  MAIN MENU" : "{<A>|ENTER}  PLAY      {<X>|DELETE}  PUT IT AWAY      {<B>|ESC}  MAIN MENU");
}

static void DrawNew(const std::vector<Spot> &v)
{
    Shade(0.62f);
    Top("NEW PROGRAM");
    Txt("NAME", 64, 108, 14, DIM); Txt("KIND", 64, 200, 14, DIM); if (g_mode != SANDBOX) Txt("DIFFICULTY", 64, 408, 14, DIM);
    for (const Spot &s : v)
    {
        const bool on = Field(s);
        if (s.id == 0)
        {
            const bool blink = on && fmodf(g_time, 1.0f) < 0.55f;
            if (g_name.empty()) Txt(on ? "Type a name, or left and right for an idea" : "No name yet: one will be found", s.r.x + 22, s.r.y + 18, 18, FAINT);
            else Bold(g_name.c_str(), s.r.x + 22, s.r.y + 28, 16, WHITE);
            if (blink) Box(s.r.x + 24 + (g_name.empty() ? -8.0f : BoldW(g_name.c_str(), 16) + 4.0f), s.r.y + 16, 3, 24, HILITE);
        }
        else if (s.id >= 10 && s.id < 10 + MODES)
        {
            const int i = s.id - 10; const bool is = i == g_mode;
            if (is) Edge(s.r.x, s.r.y, s.r.width, s.r.height, GOOD);
            const float cx = s.r.x + 38, cy = s.r.y + 36;
            if (i == CAREER) Coin(cx, cy, 15, GOOD); else if (i == SCIENCE) Flask(cx, cy, 15, ACCENT); else Star(cx, cy, 17, HILITE);
            Bold(MODE_NAME[i], s.r.x + 68, s.r.y + 36, 17, is ? GOOD : WHITE);
            Story(MODE_WHAT[i], s.r.x + 22, s.r.y + 68, s.r.width - 44, 16, on || is ? Color{214, 224, 234, 255} : DIM);
        }
        else if (s.id >= 20 && s.id < 20 + SKILLS)
        {
            const int i = s.id - 20; const bool is = i == g_skill;
            if (is) Edge(s.r.x, s.r.y, s.r.width, s.r.height, GOOD);
            Bold(SKILL_NAME[i], s.r.x + 22, s.r.y + 24, 13, is ? GOOD : WHITE);
            static const char *const PLAIN[SKILLS] = {"Things break half as often. A flight can be taken back at any time.", "Things break now and then. A flight can be taken back at any time.", "Things break more often. Nothing can be taken back, and people can be lost."};
            Story(g_mode == CAREER ? SKILL_WHAT[i] : PLAIN[i], s.r.x + 22, s.r.y + 42, s.r.width - 44, 15, on || is ? Color{214, 224, 234, 255} : DIM);
        }
        else Bold("START", s.r.x + 22, s.r.y + 29, 16, on ? HILITE : WHITE);
    }
    Bottom("{<A>|ENTER}  CHOOSE      {<B>|ESC}  BACK");
}

static void DrawCentre(const std::vector<Spot> &v)
{
    DrawRectangleGradientH(0, 0, Px(620), (int)g_sh, Fade(INK, 0.80f), Fade(INK, 0.0f));
    DrawRectangleGradientV(0, (int)g_sh - Px(200), (int)g_sw, Px(200), Fade(INK, 0.0f), Fade(INK, 0.75f));
    Top("SPACE CENTRE");
    const State &g = Get();
    int can = 0, crew = 0;
    for (int t = 0; t < TECHS; ++t) can += CanLearn(t) && TechOf(t).cost <= g.science ? 1 : 0;
    for (const Person &p : g.people) crew += p.lost ? 0 : 1;
    for (const Spot &s : v)
    {
        const bool on = Field(s);
        const char *what = "", *mark = "";
        switch (s.id)
        {
            case C_FLIGHT: what = "It waits where you left it"; break;
            case C_HALL: what = "Build a rocket and fly it"; break;
            case C_CONTROL: what = TextFormat("Contracts: %d signed, %d on the table", (int)g.active.size(), (int)g.offers.size()); mark = g.active.empty() ? "!" : ""; break;
            case C_LAB: what = TextFormat("%d of %d researched", (int)std::count(g.tech, g.tech + TECHS, true), (int)TECHS); mark = can ? TextFormat("%d", can) : ""; break;
            case C_CREW: what = TextFormat("%d %s", crew, crew == 1 ? "person" : "people"); break;
            case C_BUILD: what = "Everything that makes RuzBase bigger"; break;
            case C_ARCHIVE: what = TextFormat("%d %s, and all that was found out", g.flights, g.flights == 1 ? "flight" : "flights"); break;
            default: what = "It is saved all the time anyway"; break;
        }
        const std::string badge = mark;
        Bold(CENTRE_NAME[s.id], s.r.x + 20, s.r.y + 20, 13, on ? HILITE : s.id == C_FLIGHT ? GOOD : WHITE);
        Txt(what, s.r.x + 20, s.r.y + 33, 14, DIM);
        if (!badge.empty()) { const float r = 12.0f + 1.0f * sinf(g_time * 4.0f); Disc(s.r.x + s.r.width - 28, s.r.y + 28, r, HILITE); Bold(badge.c_str(), s.r.x + s.r.width - 28, s.r.y + 28, 10, INK, ALIGN_CENTER); }
    }
    Story(Advice().c_str(), 440, H() - 92, W() - 480, 19, WHITE);
    Bottom("{<A>|ENTER}  GO THERE      {<B>|ESC}  SAVE AND LEAVE");
}

static void ContractCard(const Spot &s, const Contract &c, bool mine)
{
    const bool on = Field(s), ask = mine && g_sure == s.id && g_sureT > 0.0f;
    const float x = s.r.x + 18, y = s.r.y, r = s.r.x + s.r.width - 16;
    Bold(ask ? "PRESS AGAIN TO GIVE IT BACK" : ContractName(c), x, y + 16, 12, ask ? BAD : on ? HILITE : WHITE);
    Right(ClientOf(c), r, y + 8, 14, DIM);
    Story(ContractTask(c).c_str(), x, y + 27, s.r.width - 34, 15, {214, 224, 234, 255});
    const float b = y + s.r.height - 14;
    float px = x;
    auto item = [&](const char *t, Color col) { Txt(t, px, b - 8, 15, col); px += TextW(t, 15) + 18.0f; };
    if (!mine) item(TextFormat("%d M NOW", c.advance), GOOD);
    item(TextFormat(mine ? "%d M" : "%d M LATER", c.pay), GOOD);
    if (c.science) item(TextFormat("+%d SCIENCE", c.science), ACCENT);
    if (c.fame) item(TextFormat("+%d FAME", c.fame), HILITE);
    const int left = mine ? c.left : c.left + 3;
    Right(mine ? TextFormat("%d %s LEFT", left, left == 1 ? "FLIGHT" : "FLIGHTS") : TextFormat("IN %d FLIGHTS", left), r, b - 8, 14, mine && left <= 1 ? BAD : FAINT);
}
static void DrawControl(const std::vector<Spot> &v)
{
    Shade(0.55f);
    Top("MISSION CONTROL");
    const float cw = 0.5f * (W() - 100.0f);
    Txt("ON THE TABLE", 40, 76, 16, ACCENT);
    Txt(TextFormat("SIGNED   %d OF %d", (int)Get().active.size(), ActiveMost()), 60 + cw, 76, 16, ACCENT);
    for (const Spot &s : v) if (s.id < 100) ContractCard(s, Get().offers[(size_t)s.id], false); else ContractCard(s, Get().active[(size_t)(s.id - 100)], true);
    if (Get().active.empty()) Story("Nothing signed yet. The advance is yours at once, the rest when it is done. Too late, and the advance goes back.", 60 + cw, 112, cw - 40, 17, DIM);
    Bottom(g_sel >= 100 ? "{<A>|ENTER}  GIVE IT BACK      {<B>|ESC}  BACK" : "{<A>|ENTER}  SIGN      {<B>|ESC}  BACK");
}

static void DrawLab(const std::vector<Spot> &v)
{
    Shade(0.72f);
    Top("RESEARCH LAB");
    const State &g = Get();
    auto state = [&](int t) { return g.tech[t] ? 3 : CanLearn(t) ? (TechOf(t).cost <= g.science ? 2 : 1) : 0; };
    // What the lab is too small for.
    if (LabCols() < TECH_COLS)
    {
        const float x = 40.0f + LabCols() * (W() - 80.0f - 138.0f) / (TECH_COLS - 1) - 9.0f;
        Box(x, 66, W() - x, 0.64f * H(), Fade(BLACK, 0.34f));
        Line(x, 66, x, 66 + 0.64f * H(), 1.5f, Fade(HILITE, 0.5f));
        Txt(TextFormat("LAB LEVEL %d", g.level[F_LAB] + 1), x + 10, 70, 14, Fade(HILITE, 0.8f));
    }
    for (int t = 0; t < TECHS; ++t)
        for (int n : TechOf(t).needs)
        {
            if (n < 0) continue;
            const Rectangle a = Node(n), b = Node(t);
            const bool lit = g.tech[n], both = lit && g.tech[t], on = g_sel == t || g_sel == n;
            const float x0 = a.x + a.width, y0 = a.y + 0.5f * a.height, x1 = b.x, y1 = b.y + 0.5f * b.height, xm = x1 - 8.0f;
            const Color c = both ? Fade(GOOD, 0.75f) : lit ? Fade(ACCENT, 0.75f) : Fade(WHITE, 0.16f);
            const float t2 = on ? 3.0f : 1.8f;
            if (TechOf(t).col - TechOf(n).col < 2) { Line(x0, y0, xm, y0, t2, c); Line(xm, y0, xm, y1, t2, c); Line(xm, y1, x1, y1, t2, c); }
            else        // past a column: through the gap next to the box it goes to, not behind the ones between
            {
                const float xo = x0 + 8.0f, lane = y1 + (y0 > y1 + 1.0f ? 1.0f : -1.0f) * (0.5f * b.height + 9.0f);
                Line(x0, y0, xo, y0, t2, c); Line(xo, y0, xo, lane, t2, c); Line(xo, lane, xm, lane, t2, c); Line(xm, lane, xm, y1, t2, c); Line(xm, y1, x1, y1, t2, c);
            }
        }
    for (const Spot &s : v)
    {
        const int st = state(s.id);
        const bool on = s.id == g_sel;
        const float glow = st == 2 ? 0.5f + 0.5f * sinf(g_time * 3.6f) : 0.0f, pop = on && g_bought < 0.6f ? 1.0f - g_bought / 0.6f : 0.0f;
        const float gx = 6.0f * pop;
        Box(s.r.x - gx, s.r.y - gx, s.r.width + 2 * gx, s.r.height + 2 * gx, st == 3 ? Color{24, 70, 52, 240} : st == 2 ? LerpColor({24, 52, 82, 245}, {44, 92, 140, 245}, glow) : st == 1 ? Color{24, 40, 60, 240} : Color{17, 22, 30, 235});
        Edge(s.r.x - gx, s.r.y - gx, s.r.width + 2 * gx, s.r.height + 2 * gx, on ? HILITE : st == 3 ? Fade(GOOD, 0.7f) : st ? Fade(ACCENT, 0.7f) : Fade(WHITE, 0.14f));
        if (on) Edge(s.r.x - 3, s.r.y - 3, s.r.width + 6, s.r.height + 6, Fade(HILITE, 0.6f));
        Fit(TechOf(s.id).name, s.r.x + 9, s.r.y + 18, 10.5f, s.r.width - 18, st ? WHITE : FAINT);
        if (st == 3) Txt("KNOWN", s.r.x + 9, s.r.y + 31, 13, GOOD);
        else { Flask(s.r.x + 15, s.r.y + 38, 6, st == 2 ? HILITE : st ? ACCENT : FAINT); Txt(TextFormat("%d", TechOf(s.id).cost), s.r.x + 26, s.r.y + 30, 15, st == 2 ? HILITE : st ? ACCENT : FAINT); }
    }
    const TechInfo &t = TechOf(g_sel < TECHS ? g_sel : 0);
    const float y = H() - 178.0f, in = Smooth01(g_fresh / 0.18f);
    Panel(40, y, W() - 80, 126, 0.92f);
    Bold(t.name, 60, y + 24, 15, Fade(HILITE, in));
    Txt(t.what, 60, y + 40, 17, Fade({214, 224, 234, 255}, in));
    Txt(TextFormat("BRINGS:  %s", t.gives), 60, y + 68, 16, Fade(GOOD, in));
    std::string need;
    for (int n : t.needs) if (n >= 0) need += (need.empty() ? "" : ",  ") + std::string(TechOf(n).name) + (g.tech[n] ? "" : " (MISSING)");
    if (!need.empty()) Txt(std::string("AFTER:  ") + need, 60, y + 94, 15, Fade(DIM, in));
    if (!g.tech[g_sel < TECHS ? g_sel : 0]) Bold(TextFormat("%d SCIENCE", t.cost), W() - 60, y + 24, 14, Fade(t.cost <= g.science ? GOOD : BAD, in), ALIGN_RIGHT);
    Bottom("{<A>|ENTER}  RESEARCH      {<B>|ESC}  BACK");
}

static const char *FateName(int f) { static const char *const N[] = {"", "CAUGHT", "IN THE SEA", "LOST", "STAYS THERE"}; return N[f]; }
static Color FateColor(int f) { return f == CAUGHT_IT || f == STAYED ? GOOD : f == WET ? HILITE : BAD; }
// The rocket as a drawing: longer tanks are longer, the cargo fills the nose.
static void Blueprint(const Design &d, float x, float top, float bottom)
{
    const bool stack = InfoOf(d.mission).stack || d.mission == MISSION_FIRE, ship = d.mission != MISSION_FIRE;
    const TankInfo &t = TANKS[d.tanks];
    const float unit = (bottom - top) / 132.0f, w = 9.0f * unit;
    float y = bottom;
    const Color line = {150, 205, 255, 255}, fill = {40, 74, 108, 220}, fuel = {80, 160, 220, 170};
    auto body = [&](float h, float full) { Box(x - 0.5f * w, y - h, w, h, fill); Box(x - 0.5f * w + 1.5f, y - h * full, w - 3.0f, h * full - 1.0f, fuel); Edge(x - 0.5f * w, y - h, w, h, line); y -= h; };
    auto bells = [&](int n, float r) { for (int i = 0; i < n; ++i) { const float bx = x + (i - 0.5f * (n - 1)) * w / n; SoftTriangle({bx * K(), (y - r) * K()}, {(bx - 0.5f * r) * K(), (y + r) * K()}, {(bx + 0.5f * r) * K(), (y + r) * K()}, line); } };
    if (stack)
    {
        bells(5, 1.9f * unit * (d.engines + 5) / 6.0f);
        const float from = y, h = 71.0f * (0.62f + 0.38f * t.tankB) * unit;
        body(h, 0.86f);
        for (int s = -1; s <= 1; s += 2) Box(x + (s < 0 ? -0.5f * w - 3.4f * unit : 0.5f * w), y + 3.0f * unit, 3.4f * unit, 1.6f * unit, line);
        (void)from;
    }
    if (ship)
    {
        y -= 1.2f * unit;
        bells(3, 1.7f * unit * (d.engines + 5) / 6.0f);
        const float base = y, h = (18.0f + 21.0f * t.tankS) * unit;
        body(h, 0.92f);
        const float bay = 9.0f * unit;
        const int most = d.mission == MISSION_SCOPE ? 60 : d.cargo;
        Box(x - 0.5f * w, y - bay, w, bay, fill);
        if (most > 0) Box(x - 0.5f * w + 2.0f, y - bay * std::min(0.15f + most / 220.0f, 1.0f), w - 4.0f, bay * std::min(0.15f + most / 220.0f, 1.0f), Fade(HILITE, 0.85f));
        Edge(x - 0.5f * w, y - bay, w, bay, line); y -= bay;
        const float nose = 8.5f * unit;
        SoftTriangle({x * K(), (y - nose) * K()}, {(x - 0.5f * w) * K(), y * K()}, {(x + 0.5f * w) * K(), y * K()}, line);
        for (int i = 0; i < CrewOf(d); ++i) Disc(x + (i - 0.5f * (CrewOf(d) - 1)) * 2.6f * unit, y - 1.8f * unit, 1.0f * unit, HILITE);
        for (int s = -1; s <= 1; s += 2)
        {
            SoftQuad({(x + s * 0.5f * w) * K(), base * K()}, {(x + s * (0.5f * w + 4.0f * unit)) * K(), base * K()}, {(x + s * (0.5f * w + 3.0f * unit)) * K(), (base - 8.0f * unit) * K()}, {(x + s * 0.5f * w) * K(), (base - 11.0f * unit) * K()}, line);
            SoftQuad({(x + s * 0.5f * w) * K(), (y + 0.5f * unit) * K()}, {(x + s * (0.5f * w + 2.6f * unit)) * K(), (y + 0.5f * unit) * K()}, {(x + s * (0.5f * w + 1.4f * unit)) * K(), (y - 5.0f * unit) * K()}, {(x + s * 0.36f * w) * K(), (y - 4.0f * unit) * K()}, line);
        }
    }
}
static const char *HallStory(const Design &d)
{
    switch (g_sel)
    {
        case H_MISSION: return InfoOf(d.mission).what;
        case H_ENGINES: return ENGINES[d.engines].what;
        case H_TANKS: return TANKS[d.tanks].what;
        case H_TILES: return TILES[d.tiles].what;
        case H_CARGO: return "What it carries, in tonnes. Contracts ask for it, and every tonne costs speed.";
        case H_LANDING: return d.mission == MISSION_TEST_HOP ? "Three engines, one circle of concrete. There is nothing to choose yet." : d.landing == LANDING_SEA ? "Both come down in the sea, softly, and then they are gone. A quarter of the price comes back." : d.landing == LANDING_TOWER ? "Always to the tower, whatever is broken. Brave." : "To the tower, unless something serious breaks. What is caught is paid back almost completely.";
        case H_BOOSTER: return "A booster that has flown pays more for some contracts, but every flight makes it a little less reliable.";
        case H_TIME: return "Some contracts want a night launch.";
        case H_SKY: return "Some contracts want a storm. The wind is real.";
        default: break;
    }
    if (g_sel >= H_KIT && g_sel < H_KIT + EXPERIMENTS) return ExperimentOf(g_sel - H_KIT).what;
    if (g_sel >= H_CREW && g_sel < H_CREW + SEATS) { const int c = d.crew[g_sel - H_CREW]; return c >= 0 ? JOB_WHAT[Get().people[(size_t)c].job] : "An empty seat. Somebody aboard writes reports, repairs things, or flies better."; }
    return "The rocket rolls out to the pad. Nothing is paid before the flight is over.";
}
static void DrawHall(const std::vector<Spot> &v)
{
    DrawRectangleGradientH(0, 0, Px(700), (int)g_sh, Fade(INK, 0.88f), Fade(INK, 0.0f));
    DrawRectangleGradientH((int)g_sw - Px(520), 0, Px(521), (int)g_sh, Fade(INK, 0.0f), Fade(INK, 0.88f));
    Top("ASSEMBLY HALL");
    const Design d = Drawn();
    const State &g = Get();
    Txt("INSTRUMENTS", 54, HallRow(5) + 8, 15, DIM); Txt("CREW", 54, HallRow(6) + 8, 15, DIM);
    const char *no = NoGo(d);
    const std::string why = no ? no : "";
    for (const Spot &s : v)
    {
        const bool on = Field(s, s.id != GO || !no);
        const float x = s.r.x, y = s.r.y, r = s.r.x + s.r.width;
        if (s.id == GO)
        {
            Bold(why.empty() ? "TO THE LAUNCH PAD" : why.c_str(), x + 22, y + 27, why.empty() ? 17 : 12, why.empty() ? (on ? HILITE : GOOD) : BAD);
            if (Career() && why.empty()) Right(TextFormat("%d M", program::PriceOf(d).All()), r - 20, y + 16, 21, WHITE);
            continue;
        }
        if (s.id >= H_KIT && s.id < H_KIT + EXPERIMENTS)
        {
            const int e = s.id - H_KIT;
            const bool in = d.kit >> e & 1u, known = Knows(ExperimentOf(e).tech);
            if (in) Box(x + 3, y + 3, s.r.width - 6, s.r.height - 6, Fade(GOOD, 0.30f));
            Mid(SHORT[e], x + 0.5f * s.r.width, y + 9, 12, in ? WHITE : known ? DIM : Fade(FAINT, 0.6f));
            continue;
        }
        if (s.id >= H_CREW && s.id < H_CREW + SEATS)
        {
            const int c = d.crew[s.id - H_CREW];
            if (c < 0) { Mid("EMPTY", x + 0.5f * s.r.width, y + 9, 14, FAINT); continue; }
            const Person &p = g.people[(size_t)c];
            Portrait((x + 18) * K(), (y + 15) * K(), 11 * K(), p, c, on ? 1 : 0, g_time);
            Fit(p.name.c_str(), x + 32, y + 17, 9, s.r.width - 40, WHITE);
            continue;
        }
        std::string value;
        switch (s.id)
        {
            case H_MISSION: value = InfoOf(d.mission).name; break;
            case H_ENGINES: value = ENGINES[d.engines].name; break;
            case H_TANKS: value = TANKS[d.tanks].name; break;
            case H_TILES: value = TILES[d.tiles].name; break;
            case H_CARGO: value = d.mission == MISSION_SCOPE ? "THE TELESCOPE, 60 T" : InfoOf(d.mission).cargo ? TextFormat("%d T", d.cargo) : "NONE"; break;
            case H_LANDING: value = d.mission == MISSION_FIRE ? "STAYS WHERE IT IS" : d.mission == MISSION_TEST_HOP ? "ON THE CIRCLE" : d.landing == LANDING_SEA ? "IN THE SEA" : d.landing == LANDING_TOWER ? "TOWER, NO MATTER WHAT" : "TOWER"; break;
            case H_BOOSTER: { const FleetBooster b = CurrentBooster(); value = d.mission == MISSION_TEST_HOP ? "STAYS IN THE HALL" : b.flights ? TextFormat("B%d, FLOWN %d %s", b.serial, b.flights, b.flights == 1 ? "TIME" : "TIMES") : TextFormat("B%d, BRAND NEW", b.serial); break; }
            case H_TIME: value = HOURS[d.time]; break;
            default: value = SKIES[d.weather]; break;
        }
        Txt(HALL_NAME[s.id], x + 14, y + 8, 15, DIM);
        const float mid = x + 0.62f * s.r.width + 6.0f;
        Bold(value.c_str(), mid, y + 17, 11.5f, on ? HILITE : WHITE, ALIGN_CENTER);
        if (on) { const float k = 2.0f * sinf(g_time * 5.0f); SoftTriangle({(x + 142 - k) * K(), (y + 17) * K()}, {(x + 150 - k) * K(), (y + 11) * K()}, {(x + 150 - k) * K(), (y + 23) * K()}, HILITE); SoftTriangle({(r - 12 + k) * K(), (y + 17) * K()}, {(r - 20 + k) * K(), (y + 11) * K()}, {(r - 20 + k) * K(), (y + 23) * K()}, HILITE); }
    }
    Panel(40, HallRow(11) + 68, 500, 72, 0.80f);
    const std::string story = HallStory(d);
    if (g_sel >= H_KIT && g_sel < H_KIT + EXPERIMENTS) { const int e = g_sel - H_KIT; Txt(ExperimentOf(e).name, 54, HallRow(11) + 74, 15, HILITE); Story(story.c_str(), 54, HallRow(11) + 94, 472, 16, {214, 224, 234, 255}); }
    else Story(story.c_str(), 54, HallRow(11) + 78, 472, 16, {214, 224, 234, 255});

    // What it can do.
    const float x = W() - 400.0f, w = 360.0f;
    Panel(x, 74, w, 316);
    Blueprint(d, x + 52, 88, 378);
    Simulation s;
    s.mission = d.mission; s.vehicle = VehicleOf(d);
    const float tx = x + 112, tr = x + w - 16;
    float y = 86;
    auto row = [&](const char *name, const char *value, Color c) { Txt(name, tx, y, 15, DIM); Right(value, tr, y - 1, 17, c); y += 27.0f; };
    if (InfoOf(d.mission).stack)
    {
        const float lift = STACK_LIFT * s.vehicle.thrustB / StackMass(s) / 9.81f;
        row("THRUST TO WEIGHT", TextFormat("%.2f", lift), lift > 1.25f ? GOOD : lift > 1.1f ? HILITE : BAD);
        row("SPEED IN THE TANKS", TextFormat("%.1f KM/S", ShipDeltaV(s, 100.0f) * 10.0f / 1000.0f), WHITE);
    }
    if (d.mission != MISSION_FIRE) row("ENGINES OF THE SHIP", "3 + 3", WHITE); else row("ENGINES", "33", WHITE);
    const float rb = BoosterChance(d), rs = ShipChance(d);
    if (InfoOf(d.mission).stack) row("RISK, BIG RUZ", TextFormat("%.0f %%", 100.0f * rb), rb < 0.12f ? GOOD : rb < 0.3f ? HILITE : BAD);
    if (d.mission != MISSION_FIRE) row("RISK, RUZSHIP", TextFormat("%.0f %%", 100.0f * rs), rs < 0.12f ? GOOD : rs < 0.3f ? HILITE : BAD);
    if (Career())
    {
        const Price p = program::PriceOf(d);
        y += 6; Box(tx, y - 5, tr - tx, 1, Fade(WHITE, 0.2f));
        if (p.booster) row("BIG RUZ", TextFormat("%d M", p.booster), WHITE);
        if (p.ship) row("RUZSHIP", TextFormat("%d M", p.ship + p.kit), WHITE);
        row("PROPELLANT AND PEOPLE", TextFormat("%d M", p.ops), WHITE);
        row("ALTOGETHER", TextFormat("%d M", p.All()), p.All() <= g.money ? GOOD : BAD);
    }

    // The computer flies it once before you do.
    const Forecast &f = Ahead(d, 3.0f);
    Panel(x, 398, w, 122);
    Txt(d.mission == MISSION_FREE ? "IF THE COMPUTER FLEW IT" : "THE FLIGHT, WORKED OUT", x + 16, 406, 14, ACCENT);
    if (!f.possible) Story("It stays on the pad. Keep the thrust on the green line with the lever.", x + 16, 432, w - 32, 16, WHITE);
    else if (!f.done)
    {
        Box(x + 16, 446, w - 32, 6, Fade(WHITE, 0.14f)); Box(x + 16, 446, (w - 32) * f.share, 6, ACCENT);
        Txt("WORKING IT OUT", x + 16, 460, 15, DIM);
    }
    else
    {
        const bool wants = InfoOf(d.mission).orbit || d.mission == MISSION_FREE;
        const bool dry = f.atEnd < 1.0f || f.ship == LOST_IT;
        const bool fails = (wants && !f.orbit && Knows(T_DOOR)) || f.ship == LOST_IT;
        Bold(fails ? (f.ship == LOST_IT ? "DOES NOT COME BACK" : "TOO HEAVY: NO ORBIT") : wants && f.orbit ? "REACHES ORBIT" : d.mission == MISSION_TEST_HOP ? "GOES UP AND COMES DOWN" : "EDGE OF SPACE AND BACK", x + 16, 436, 14, fails ? BAD : GOOD);
        Txt(f.orbit ? TextFormat("%.0f%% LEFT IN ORBIT, %.0f%% AT THE END", f.atOrbit, f.atEnd) : TextFormat("%.0f%% LEFT AT THE END", f.atEnd), x + 16, 452, 16, dry ? BAD : f.atEnd < 8.0f ? HILITE : WHITE);
        float px = x + 16;
        if (f.booster != NOT_THERE) { const char *t = TextFormat("BIG RUZ: %s", FateName(f.booster)); Txt(t, px, 476, 15, FateColor(f.booster)); }
        Txt(TextFormat("RUZSHIP: %s", d.mission == MISSION_TEST_HOP && f.ship == CAUGHT_IT ? "LANDS" : FateName(f.ship)), px, 496, 15, FateColor(f.ship));
    }

    // Who pays for a flight like this.
    if (Career())
    {
        Panel(x, 528, w, H() - 528 - 50);
        float cy = 536;
        Txt("SIGNED CONTRACTS", x + 16, cy, 14, ACCENT); cy += 22;
        if (g.active.empty()) Txt("None. Mission control has work.", x + 16, cy, 15, DIM);
        for (const Contract &c : g.active)
        {
            if (cy > H() - 72) break;
            const int m = MissionFor(c);
            const bool hall = c.kind != K_HAND_ORBIT && c.kind != K_HAND_LAND;
            bool fits = m == d.mission || (c.kind >= K_LAUNCH && c.kind <= K_REUSE && InfoOf(d.mission).stack) || (c.kind == K_CREW && InfoOf(d.mission).orbit) || (c.kind == K_SCIENCE && m != MISSION_FIRE && InfoOf(d.mission).stack && m == MISSION_HOP);
            const bool light = !(c.when == AT_NIGHT && d.time != 3) && !(c.when == IN_A_STORM && d.weather != 3);
            const bool load = !(c.kind == K_LAUNCH || c.kind == K_HOP || c.kind == K_SATS || c.kind == K_STATION || c.kind == K_MOON || c.kind == K_MARS) || d.cargo >= c.need;
            const bool folk = c.kind != K_CREW || CrewOf(d) >= c.need, tool = c.kind != K_SCIENCE || (d.kit >> c.tool & 1u);
            const bool ok = fits && light && load && folk && tool && hall;
            Disc(x + 22, cy + 9, 5, ok ? GOOD : fits ? HILITE : Fade(WHITE, 0.2f));
            const char *want = ok ? "" : !fits ? "" : !load ? TextFormat("NEEDS %d T", c.need) : !light ? (c.when == AT_NIGHT ? "AT NIGHT" : "IN A STORM") : !folk ? TextFormat("NEEDS %d ABOARD", c.need) : !tool ? TextFormat("NEEDS: %s", SHORT[c.tool]) : "BY HAND";
            const std::string wanted = want;
            Txt(ContractName(c), x + 34, cy, 15, fits ? WHITE : FAINT);
            Right(wanted.c_str(), tr, cy, 14, HILITE);
            cy += 21;
        }
    }
    Bottom(g_sel >= H_KIT && g_sel < H_KIT + EXPERIMENTS ? "{<A>|ENTER}  IN OR OUT      {<B>|ESC}  BACK" : g_sel == GO ? "{<A>|ENTER}  GO      {<B>|ESC}  BACK" : "{<DPADX>|LEFT / RIGHT}  CHANGE      {<B>|ESC}  BACK");
}

static void DrawCrew(const std::vector<Spot> &v)
{
    Shade(0.55f);
    Top("CREW QUARTERS");
    int n = 0;
    for (const Person &p : Get().people) n += p.lost ? 0 : 1;
    Txt(TextFormat("YOUR PEOPLE   %d OF %d", n, PeopleMost()), 40, 76, 16, ACCENT);
    Txt("SOMEBODY NEW", W() - 380, 76, 16, ACCENT);
    Txt(NextHire().c_str(), W() - 380, 98, 20, WHITE);
    if (Career()) Right(TextFormat("%d M", HirePrice()), W() - 40, 98, 20, HirePrice() <= Get().money ? GOOD : BAD);
    Txt("wants to be a", W() - 380, 124, 15, DIM);
    for (const Spot &s : v)
    {
        const bool on = Field(s);
        if (s.id >= 100)
        {
            const int j = s.id - 100;
            Head(s.r.x + 34, s.r.y + 38, 17, Suit(j), false);
            Bold(JOB_NAME[j], s.r.x + 66, s.r.y + 24, 13, on ? HILITE : WHITE);
            Story(JOB_WHAT[j], s.r.x + 66, s.r.y + 40, s.r.width - 80, 15, DIM);
            continue;
        }
        const Person &p = Get().people[(size_t)s.id];
        Portrait((s.r.x + 34) * K(), (s.r.y + 29) * K(), 21 * K(), p, s.id, on ? 1 : 0, g_time);
        Fit(p.name.c_str(), s.r.x + 62, s.r.y + 20, 12, s.r.width - 170, p.lost ? FAINT : WHITE);
        Txt(TextFormat("%s   -   %s", JOB_NAME[p.job], p.lost ? "LOST" : TextFormat("%d %s", p.flights, p.flights == 1 ? "FLIGHT" : "FLIGHTS")), s.r.x + 62, s.r.y + 35, 14, p.lost ? BAD : DIM);
        if (!p.lost) Stars5(s.r.x + s.r.width - 84, s.r.y + 33, 6.5f, Stars(p));
    }
    Story("Stars come with flights: 1, 2, 5, 9, 14. Seats are given out in the assembly hall.", W() - 380, 462, 340, 15, DIM);
    Bottom(g_sel >= 100 ? "{<A>|ENTER}  HIRE      {<B>|ESC}  BACK" : "{<B>|ESC}  BACK");
}

static void DrawBuildings(const std::vector<Spot> &v)
{
    DrawRectangleGradientH(0, 0, Px(760), (int)g_sh, Fade(INK, 0.86f), Fade(INK, 0.0f));
    Top("BUILDINGS");
    const State &g = Get();
    for (const Spot &s : v)
    {
        const bool on = Field(s), own = s.id >= 100;
        const int up = s.id - 100, level = own ? LevelOf(up) : g.level[s.id], most = own ? UpgradeOf(up).levels : 3, price = own ? ::PriceOf(up) : PriceOfLevel(s.id);
        Bold(own ? UpgradeOf(up).name : FacilityOf(s.id).name, s.r.x + 18, s.r.y + 17, 11.5f, on ? HILITE : WHITE);
        for (int i = 0; i < most; ++i) Box(s.r.x + 268 + 24.0f * i, s.r.y + 13, 19, 8, i < level ? GOOD : Fade(WHITE, 0.15f));
        Right(price ? TextFormat("%d M", price) : "DONE", s.r.x + s.r.width - 18, s.r.y + 8, 16, !price ? FAINT : price <= g.money ? GOOD : BAD);
    }
    const bool own = g_sel >= 100;
    const int up = own ? g_sel - 100 : g_sel;
    const float y = 84.0f + 38.0f * (FACILITIES + UPGRADES) + 36.0f, in = Smooth01(g_fresh / 0.18f);
    Panel(40, y, 500, H() - y - 50);
    const float next = Story(own ? UpgradeOf(up).what : FacilityOf(up).what, 58, y + 10, 464, 15, Fade({214, 224, 234, 255}, in));
    const int level = own ? LevelOf(up) : g.level[up], most = own ? UpgradeOf(up).levels : 3;
    Txt(TextFormat("NOW:  %s", own ? UpgradeOf(up).gain[level] : FacilityOf(up).gain[level - 1]), 58, next + 4, 14, Fade(DIM, in));
    if (level < most) Txt(TextFormat("THEN:  %s", own ? UpgradeOf(up).gain[level + 1] : FacilityOf(up).gain[level]), 58, next + 23, 14, Fade(GOOD, in));
    Bottom("{<A>|ENTER}  BUILD      {<B>|ESC}  BACK");
}

static void DrawArchive(const std::vector<Spot> &v)
{
    Shade(0.66f);
    Top("ARCHIVE");
    const State &g = Get();
    Panel(40, 72, 580, 484, 0.80f);
    int found = 0, all = 0;
    for (int e = 0; e < EXPERIMENTS; ++e) { Mid(SHORT[e], 257.5f + 47.0f * e, 92, 13, Knows(ExperimentOf(e).tech) ? ACCENT : FAINT); for (int p = 0; p < PLACES; ++p) if (NoteOf(e, p)) { ++all; found += g.seen[e][p] ? 1 : 0; } }
    Txt(TextFormat("%d OF %d", found, all), 54, 78, 18, HILITE);
    for (int p = 0; p < PLACES; ++p) Right(PlaceOf(p).name, 226, 117.0f + 29.0f * p, 14, DIM);
    for (const Spot &s : v)
    {
        const int e = s.id % 10, p = s.id / 10, n = g.seen[e][p];
        const bool on = s.id == g_sel;
        Box(s.r.x, s.r.y, s.r.width, s.r.height, n ? Fade(GOOD, 0.55f) : Fade(WHITE, 0.07f));
        if (n > 1) for (int i = 0; i < std::min(n, 4); ++i) Disc(s.r.x + 9 + 8.0f * i, s.r.y + 12.5f, 2.4f, INK);
        if (on) { Edge(s.r.x - 2, s.r.y - 2, s.r.width + 4, s.r.height + 4, HILITE); Edge(s.r.x - 3, s.r.y - 3, s.r.width + 6, s.r.height + 6, HILITE); }
    }
    const int e = g_sel % 10, p = std::min(g_sel / 10, (int)PLACES - 1);
    Panel(40, 562, W() - 80, H() - 562 - 48, 0.90f);
    if (e < EXPERIMENTS && NoteOf(e, p))
    {
        Txt(TextFormat("%s,  %s", ExperimentOf(e).name, PlaceOf(p).name), 58, 570, 16, HILITE);
        Story(g.seen[e][p] ? NoteOf(e, p) : Free() ? "Nobody has been there with it yet." : TextFormat("Nobody has been there with it yet. Worth %.1f science.", WorthOf(e, p, 0)), 58, 594, W() - 130, 18, g.seen[e][p] ? WHITE : DIM);
    }
    // The flights.
    const float x = 640.0f, w = W() - 40.0f - x;
    Panel(x, 72, w, 484, 0.80f);
    Txt("FLIGHTS", x + 16, 78, 16, ACCENT);
    if (Career()) Right(TextFormat("BEST: %d M, %d SCIENCE, %d T TO ORBIT", g.best[3], g.best[1], g.best[2]), x + w - 16, 80, 14, HILITE); else Right(TextFormat("%d T TO ORBIT IS THE RECORD", g.best[2]), x + w - 16, 80, 14, HILITE);
    const int n = (int)g.log.size(), show = std::min(n, 17);
    for (int i = 0; i < show; ++i)
    {
        const LogLine &l = g.log[(size_t)(n - 1 - i)];
        const float y = 104.0f + 26.0f * i;
        Txt(TextFormat("%d", l.number), x + 16, y, 15, FAINT);
        Txt(InfoOf(l.mission).name, x + 54, y, 15, WHITE);
        if (l.booster != NOT_THERE && l.booster != STAYED) BoosterIcon({(x + 264) * K(), (y + 9) * K()}, 0.0f, 0.24f * K(), FateColor(l.booster));
        if (l.ship != NOT_THERE) ShipIcon({(x + 288) * K(), (y + 9) * K()}, 0.0f, 0.24f * K(), FateColor(l.ship));
        if (Career()) Right(TextFormat("%+d M", l.money), x + w - 120, y, 15, l.money >= 0 ? GOOD : BAD);
        if (!Free()) Right(TextFormat("%+d", l.science), x + w - 40, y, 15, ACCENT);
        for (int k = 0; k < std::min(l.contracts, 3); ++k) Star(x + w - 26 + 7.0f * k, y + 9, 4.5f, HILITE);
    }
    if (!n) Txt("Nothing has flown yet.", x + 16, 108, 16, DIM);
    Bottom("{<DPAD>|ARROWS}  LOOK THROUGH IT      {<B>|ESC}  BACK");
}

static void DrawReport(const std::vector<Spot> &v)
{
    Shade(0.60f);
    const Report &r = LastReport();
    Top(TextFormat("FLIGHT %d:  %s", r.number, InfoOf(r.mission).name));
    const float w = 780.0f, x = 0.5f * (W() - w), room = H() - 96 - 74 - 96, step = std::min(34.0f, (room - 70.0f) / std::max((float)r.lines.size(), 1.0f));
    Panel(x, 74, w, H() - 74 - 110, 0.90f);
    int money = 0; float science = 0.0f; int fame = 0;
    for (int i = 0; i < (int)r.lines.size() && i < g_lines; ++i)
    {
        const ReportLine &l = r.lines[(size_t)i];
        const float y = 90.0f + step * i, in = i == g_lines - 1 ? Smooth01(std::min((g_turned - 0.5f - 0.34f * i) / 0.22f, 1.0f)) : 1.0f, a = g_lines >= 99 ? 1.0f : std::max(in, 0.0f);
        const Color c = l.tone == 1 ? WHITE : l.tone == 2 ? BAD : l.tone == 3 ? HILITE : DIM;
        if (l.tone == 3) Star(x + 26, y + 11, 8 + 6 * (1.0f - a), Fade(HILITE, a)); else Disc(x + 26, y + 11, 4, Fade(l.tone == 2 ? BAD : l.tone == 1 ? GOOD : FAINT, a));
        const float size = std::min(18.0f, step * 0.62f), slide = 16.0f * (1.0f - a);
        Txt(l.text, x + 46 + slide, y, size, Fade(c, a));
        if (l.money) Right(TextFormat("%+d M", l.money), x + w - 190, y, size, Fade(l.money > 0 ? GOOD : BAD, a));
        if (l.science > 0.0f) Right(TextFormat("+%.1f", l.science), x + w - 100, y, size, Fade(ACCENT, a));
        if (l.fame) Right(TextFormat("%+d", l.fame), x + w - 30, y, size, Fade(l.fame > 0 ? HILITE : BAD, a));
        money += l.money; science += l.science; fame += l.fame;
    }
    const float y = H() - 74 - 74;
    Box(x + 20, y - 8, w - 40, 1, Fade(WHITE, 0.25f));
    Bold("ALTOGETHER", x + 46, y + 14, 14, WHITE);
    if (Career()) { Num(TextFormat("%+d M", money), x + w - 190, y + 14, 14, money >= 0 ? GOOD : BAD, ALIGN_RIGHT); Num(TextFormat("%+d", fame), x + w - 30, y + 14, 14, HILITE, ALIGN_RIGHT); }
    if (!Free()) Num(TextFormat("+%.0f", science), x + w - 100, y + 14, 14, ACCENT, ALIGN_RIGHT);
    for (const Spot &s : v) { const bool on = Field(s); Bold("SPACE CENTRE", s.r.x + 0.5f * s.r.width, s.r.y + 27, 15, on ? HILITE : WHITE, ALIGN_CENTER); }
}

static void DrawPause(const std::vector<Spot> &v)
{
    Shade(0.45f);
    DrawRectangleGradientH(0, 0, Px(760), (int)g_sh, Fade(INK, 0.85f), Fade(INK, 0.0f));
    Top("PAUSED");
    const Flight &f = program::Now();
    Txt(TextFormat("FLIGHT %d:  %s", f.number, InfoOf(f.design.mission).name), 64, 84, 20, WHITE);
    Txt(f.started ? "Nothing is in the books before it is over." : "On the pad. Nothing has been paid yet.", 64, 112, 16, DIM);
    for (const Spot &s : v)
    {
        const bool on = Field(s);
        const char *name = s.id == P_BOOKS && !Over(*g_sim) ? "GIVE THE FLIGHT UP" : s.id == P_LEAVE ? (f.started ? "TO THE SPACE CENTRE" : "BACK TO THE SPACE CENTRE") : PAUSE_NAME[s.id];
        Bold(name, s.r.x + 20, s.r.y + 23, 13, on ? HILITE : s.id == P_BOOKS && Over(*g_sim) ? GOOD : WHITE);
        const char *mark = pad::Say(s.id == P_SAVE ? "{|F5}" : s.id == P_LOAD ? "{|F9}" : "");
        Right(mark, s.r.x + s.r.width - 18, s.r.y + 13, 16, DIM);
    }
    // What the flight is about.
    const float x = W() - 460.0f;
    if (Career() && !Get().active.empty())
    {
        Panel(x, 150, 420, 34.0f + 58.0f * (float)std::min(Get().active.size(), (size_t)6), 0.80f);
        Txt("SIGNED CONTRACTS", x + 16, 157, 14, ACCENT);
        for (size_t i = 0; i < Get().active.size() && i < 6; ++i)
        {
            const Contract &c = Get().active[i];
            const bool done = f.told >> i & 1u;
            const float y = 180.0f + 58.0f * i;
            Disc(x + 22, y + 9, 6, done ? GOOD : Fade(WHITE, 0.25f));
            Txt(ContractName(c), x + 38, y, 16, done ? GOOD : WHITE);
            Story(ContractTask(c).c_str(), x + 38, y + 18, 370, 13, DIM);
        }
    }
    static const char *const STORY[P_ALL] = {"Back to the flight.", "Everything is counted: rockets, contracts, data.", "Keeps this moment. It is there until the flight is over.", "Back to the moment that was kept.", "The same rocket, before the countdown. As if nothing had happened.",
        "Change something and try again. As if nothing had happened.", "The flight waits for you there, even if you close the game.", "Picture, sound and controls.", "Every key and button."};
    if (g_sel >= 0 && g_sel < P_ALL) Txt(g_sel == P_BOOKS && !Over(*g_sim) ? "Closes the books now. What is still flying counts as lost." : g_sel == P_LEAVE && !f.started ? "The rocket goes back into the hall." : STORY[g_sel], 64, H() - 78, 18, WHITE);
    Bottom("{<A>|ENTER}  CHOOSE      {<B>|ESC}  RESUME");
}

void Draw(const Simulation &s, int sw, int sh)
{
    if (!g_open) return;
    g_sw = (float)sw; g_sh = (float)sh; g_sim = &s;
    const std::vector<Spot> v = Spots();
    if (!Find(v, g_sel) && !v.empty()) g_sel = g_lastSel = v[0].id;
    if (g_page != SAVES && g_page != NEW_ONE && !On()) return;
    switch (g_page)
    {
        case SAVES: DrawSaves(v); break;
        case NEW_ONE: DrawNew(v); break;
        case CENTRE: DrawCentre(v); break;
        case CONTROL: DrawControl(v); break;
        case LAB: DrawLab(v); break;
        case HALL: DrawHall(v); break;
        case CREW: DrawCrew(v); break;
        case BUILDINGS: DrawBuildings(v); break;
        case ARCHIVE: DrawArchive(v); break;
        case REPORT: DrawReport(v); break;
        case PAUSE: DrawPause(v); break;
        default: break;
    }
}
}
