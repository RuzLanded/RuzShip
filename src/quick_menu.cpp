// The quick menu (see quick_menu.h).

#include "quick_menu.h"
#include "anomaly.h"
#include "environment.h"
#include "feel.h"
#include "mars.h"
#include "moon.h"
#include "music.h"
#include "pad_draw.h"
#include "renderer.h"
#include "ui.h"
#include "util.h"
#include "weather.h"
#include "landing_help.h"

namespace
{
const Color INK = {8, 12, 18, 255}, DIM = {160, 174, 190, 255}, ACCENT = {130, 200, 255, 255}, HILITE = {255, 200, 96, 255};
enum Tab { T_FLIGHT, T_CAMERA, T_WORLD, T_PAD, TABS };
const char *TITLE[TABS] = {"FLIGHT", "CAMERA", "WORLD AND SOUND", "CONTROLLER"};

struct Row { const char *name; std::string value; int key; const char *what; bool stays; };      // stays: the menu stays open

bool g_open = false;
int g_tab = T_FLIGHT, g_sel[TABS] = {};
float g_shown = 0.0f;

const char *OnOff(bool on) { return on ? "ON" : "OFF"; }

std::vector<Row> Rows(int tab, const Simulation &s, const FlightSetup &f, const MissionAudio &a, const quick::Facts &w)
{
    std::vector<Row> r;
    auto add = [&](const char *name, const std::string &value, int key, const char *what, bool stays) { r.push_back({name, value, key, what, stays}); };
    const bool shipDone = s.shipCaught || s.shipCrashed || s.shipSplashed, boosterDone = s.boosterCaught || s.boosterCrashed || s.boosterSplashed;
    const bool whole = !w.gaming && !s.challengeOn && !w.replaying;
    if (tab == T_FLIGHT)
    {
        if (w.replaying) add("STOP THE REPLAY", "", KEY_Y, "Back to where the flight is now.", false);
        if (w.program && !w.replaying) add("RUN THE EXPERIMENTS", "", quick::PROGRAM_RUN, "Everything aboard that has something new to measure here.", false);
        if (w.program && !w.hard && w.inFlight && !w.replaying) { add("QUICKSAVE", "", quick::PROGRAM_SAVE, "Keeps this moment of the flight.", false); add("QUICKLOAD", "", quick::PROGRAM_LOAD, "Back to the moment that was kept.", false); }
        if (whole && w.inFlight && w.byHand)
        {
            add("LANDING HELP", HelpName(s.separated ? (!s.help ? HELP_NONE : s.helpLight ? HELP_LIGHT : HELP_FULL) : f.help), quick::HELPING, "Full: the computer keeps the balance and knows when to flip and burn, you steer. Light: it keeps the balance, the flip and the burn are yours. Off: nobody helps.", true);
            add("FULL THRUST", "", KEY_Z, "All engines as strong as they go.", false);
            add("CUT THE ENGINES", "", KEY_X, "Everything off.", false);
        }
        if (whole && w.inFlight && !w.byHand && !shipDone && !OnMars(s)) add("RUZSHIP", s.autoEntry ? "AUTOPILOT" : "YOU FLY", KEY_V, "Who lands RuzShip, docks it and picks the moment for every burn: the autopilot or you.", true);
        if (whole && w.inFlight && !w.byHand && !boosterDone) add("BIG RUZ", s.boosterManual ? "YOU FLY" : "AUTOPILOT", KEY_B, "Who flies Big Ruz. By hand: left stick and triggers, while the camera is on it.", true);
        if (whole && w.inFlight && s.separated && s.boosterManual && !boosterDone) add("BIG RUZ ENGINES", OnOff(!s.boosterEngineCutoff), KEY_Z, "Off means off, whatever the triggers say.", true);
        if (whole && w.inFlight && !w.byHand && s.separated && !s.autoEntry && !shipDone && !MoonFlight(s) && !MarsFlight(s))
        {
            add("RUZSHIP ENGINES", OnOff(!s.shipEngineCutoff), KEY_X, "Off means off, whatever the triggers say.", true);
            add("LANDING BURN", s.shipAutoland ? "AUTOPILOT" : "YOU FLY", KEY_L, "The autopilot can do just the last burn for you.", true);
        }
        if (whole && w.inFlight && !w.byHand && (!s.autoEntry || s.boosterManual)) add("HELP WITH STEERING", OnOff(s.lateralAssist), KEY_H, "Keeps you over the tower while you look after the engines.", true);
        if (whole) add("LANDING", LandingName(s.landing), KEY_F9, "Where both come down: the tower, always the sea, or force the catch and see what happens.", true);
        if (whole && !w.career) add("FAILURES", AnomalyModeName(s.anomalyMode), KEY_F4, "Off, by chance, or on every flight. What is broken already stays broken.", true);
        if (w.inFlight && !w.replaying) add(s.paused ? "GO ON" : "PAUSE", "", KEY_P, "Everything stops, and you can still look around.", false);
        if (w.canReplay && !w.replaying && !w.gaming) add("REPLAY", "", KEY_Y, "The whole flight again, from every camera.", false);
        if (s.launched && !w.replaying && !w.gaming) add("HIGHLIGHTS", "", KEY_F8, "The best moments of this flight so far.", false);
        if (w.canReplay && s.launched && !w.replaying) add("SAVE AS VIDEO", "", quick::MOVIE, "The highlights as a film to send around: an MP4 file in the folder videos.", false);
        if (!w.replaying && w.inFlight && !w.program) add("START AGAIN", "", KEY_R, "Back to the pad with a new flight.", false);
        if (w.canReplay && !w.gaming) add("SAVE THE FLIGHT DATA", "", KEY_O, "Everything that was measured, as a table: flight_telemetry.csv, next to the game.", false);
    }
    if (tab == T_CAMERA)
    {
        add("CAMERA", ViewName(w.view), quick::NEXT_VIEW, "Left and right go through all of them.", true);
        if (s.separated && !w.gaming) add("LOOK AT", w.followBooster ? "BIG RUZ" : "RUZSHIP", KEY_TAB, "Which one the camera follows.", true);
        if (!w.gaming) add("CHOOSES BY ITSELF", OnOff(w.autoFrame), KEY_F, "On: the camera follows whatever is happening. Off: only what you picked.", true);
        add("COCKPIT", "", KEY_C, "In the seat, with the screens in front of you. Again to get out.", false);
        add("FREE CAMERA", "", KEY_ZERO, "Fly around while the flight goes on.", false);
        add("PHOTO MODE", "", KEY_F10, "Time stands still: pick lens, light and frame, and take the picture.", false);
        if (s.launched && !w.replaying) add("BIG MAP", OnOff(w.map), KEY_M, "The path round the planet.", false);
        add("AIR AND FORCES", w.aero ? "AERODYNAMICS" : (w.details ? "ENGINEERING" : "OFF"), KEY_F3, "What the air does to the rocket, or the engineering panel.", true);
        if (w.program) add("NAVBALL", OnOff(w.ball), quick::PROGRAM_BALL, "Which way is up, and which way it goes. Yellow is where it flies, pink is home.", true);
        add("STREAM VIEW", OnOff(w.stream), KEY_F7, "Looks like the broadcast of a real launch.", false);
        add("TAKE A PICTURE", "", KEY_F12, "Goes to the folder screenshots.", false);
    }
    if (tab == T_WORLD)
    {
        static const char *TIME[4] = {"DAWN", "NOON", "SUNSET", "NIGHT"}, *GFX[3] = {"FAST", "HIGH", "ULTRA"};
        add("TIME OF DAY", TIME[GetTimeOfDay()], quick::TIME_OF_DAY, "In orbit the sun rises and sets as you go round.", true);
        add("WEATHER", WeatherName(), quick::WEATHER, WeatherWhat(), true);
        if (!w.inFlight && !w.career && !LongMission(s)) add("WORLD", PLANETS[s.planet].name, KEY_G, "Each world has its own gravity, air and sea.", true);
        add("MUSIC", OnOff(a.musicOn), KEY_F5, "Background music.", true);
        if (a.musicOn) add("SOUNDTRACK", ScoreName(f.score), quick::SCORE, "Hope, a church organ, both by turns, or the calm one.", true);
        add("MISSION CONTROL", OnOff(a.voiceOn), KEY_F6, "Spoken call-outs over the radio.", true);
        add("VOLUME", a.muted ? "MUTED" : TextFormat("%.0f%%", a.volume * 100.0f), quick::VOLUME, "Everything together.", true);
        add("GRAPHICS", GFX[render::Quality()], KEY_F2, "Fast is for weak graphics cards, ultra draws everything larger and scales it down.", true);
        add("UPSCALING", render::UpscaleName(f.upscale), quick::UPSCALE, "Like DLSS: fewer pixels, put together to a sharp large picture. Automatic picks what the frame rate allows.", true);
        add("FULL SCREEN", OnOff(f.full), KEY_F11, "The whole screen, or a window. The game starts the way you left it.", true);
    }
    if (tab == T_PAD)
    {
        add("WHAT DOES WHAT", "", quick::BUTTONS, "The whole controller with everything it does.", false);
        add("BUTTON BAR", OnOff(f.bar), quick::BAR, "The line above the readouts that says what the buttons do right now.", true);
        add("BUTTON PICTURES", SignsName(f.signs), quick::SIGNS, "Automatic looks at the controller. Some call themselves Xbox although they are something else: pick yours here.", true);
        add("THROTTLE TRIGGER", LeverName(f.lever), quick::LEVER, "Direct: the throttle is as far up as the right trigger is down, and the left one keeps it there. Gradual: right for more, left for less.", true);
        add("SHAKING", ShakeName(f.shake), quick::SHAKING, "Controller and camera shake with the engines.", true);
    }
    return r;
}
} // namespace

namespace quick
{
void Open(bool on) { if (on && !g_open) g_shown = 0.0f; g_open = on; }
bool IsOpen() { return g_open; }
void Show(int tab, int line) { g_open = true; g_tab = tab % TABS; g_sel[g_tab] = line; g_shown = 1.0f; }

Ask Update(const Simulation &s, const FlightSetup &f, const MissionAudio &a, const Facts &w)
{
    Ask ask;
    g_shown += GetFrameTime();
    if (pad::Pressed(pad::B) || pad::Pressed(pad::BACK) || pad::Pressed(pad::START) || IsKeyPressed(KEY_ESCAPE)) { g_open = false; return ask; }
    if (pad::Pressed(pad::RB)) g_tab = (g_tab + 1) % TABS;
    if (pad::Pressed(pad::LB)) g_tab = (g_tab + TABS - 1) % TABS;
    const std::vector<Row> r = Rows(g_tab, s, f, a, w);
    int &sel = g_sel[g_tab];
    const int n = (int)r.size();
    sel = std::min(sel, n - 1);
    if (pad::Step(pad::DOWN) || IsKeyPressed(KEY_DOWN)) sel = (sel + 1) % n;
    if (pad::Step(pad::UP) || IsKeyPressed(KEY_UP)) sel = (sel + n - 1) % n;
    const Row &on = r[sel];
    const bool go = pad::Pressed(pad::A) || (IsKeyPressed(KEY_ENTER) && !IsKeyDown(KEY_LEFT_ALT) && !IsKeyDown(KEY_RIGHT_ALT));       // with Alt it is the whole screen
    const int by = (int)(pad::Step(pad::RIGHT) || IsKeyPressed(KEY_RIGHT)) - (int)(pad::Step(pad::LEFT) || IsKeyPressed(KEY_LEFT));
    if (go || (by && on.stays)) { ask.key = on.key; ask.by = by ? by : 1; if (!on.stays) g_open = false; }
    return ask;
}

void Draw(const Simulation &s, const FlightSetup &f, const MissionAudio &a, const Facts &w, int sw, int sh)
{
    const std::vector<Row> r = Rows(g_tab, s, f, a, w);
    const float k = ClampF(std::min((sh - 170) / 560.0f, sw / 1250.0f), 0.72f, 1.7f), in = Smooth01(g_shown / 0.18f);
    const int W = (int)(640 * k), step = (int)(33 * k), H = (int)(188 * k) + (int)r.size() * step, x = (sw - W) / 2, y = std::max(8, (int)((sh - 130 * k - H) * 0.5f)), size = (int)(17 * k), pad = (int)(22 * k);
    DrawRectangle(0, 0, sw, sh, Fade(INK, 0.35f * in));
    DrawRectangle(x, y, W, H, Fade(INK, 0.90f * in));
    DrawRectangle(x, y, W, 3, Fade(ACCENT, in));

    // The four lists.
    int tw = 0;
    const int gap = (int)(26 * k), ty = y + (int)(20 * k);
    for (const char *t : TITLE) tw += UiMeasure(t, size) + gap;
    int tx = x + (W - tw + gap) / 2;
    DrawSign(pad::LB, {tx - 32 * k, ty + size * 0.5f}, 23 * k, in);
    for (int i = 0; i < TABS; ++i)
    {
        const int l = UiMeasure(TITLE[i], size);
        UiText(TITLE[i], tx, ty, size, Fade(i == g_tab ? WHITE : DIM, in));
        if (i == g_tab) DrawRectangle(tx, ty + (int)(25 * k), l, 3, Fade(ACCENT, in));
        tx += l + gap;
    }
    DrawSign(pad::RB, {tx - gap + 32 * k, ty + size * 0.5f}, 23 * k, in);

    const int sel = std::min(g_sel[g_tab], (int)r.size() - 1), top = y + (int)(64 * k);
    for (int i = 0; i < (int)r.size(); ++i)
    {
        const int ry = top + i * step, cy = ry + (step - size) / 2;
        const bool on = i == sel;
        if (on) { DrawRectangle(x + pad / 2, ry, W - pad, step - 2, Fade(ACCENT, 0.20f * in)); DrawRectangle(x + pad / 2, ry, 4, step - 2, Fade(ACCENT, in)); }
        UiText(r[i].name, x + pad + 4, cy, size, Fade(on ? WHITE : DIM, in));
        const int right = x + W - pad - 4;
        if (!r[i].value.empty())
        {
            const int mid = right - (int)(118 * k);
            UiTextCentered(r[i].value.c_str(), mid, cy, size, Fade(on ? HILITE : WHITE, in));
            if (on) { UiText("<", mid - (int)(124 * k), cy, size, Fade(HILITE, in)); UiTextRight(">", mid + (int)(124 * k), cy, size, Fade(HILITE, in)); }
        }
        else if (on) DrawSign(pad::A, {right - 14 * k, ry + step * 0.5f - 1}, 24 * k, in);
    }
    int below = top + (int)r.size() * step + (int)(12 * k);
    UiParagraph(r[sel].what, x + pad + 4, below, W - 2 * pad - 8, (int)(15 * k), Fade(DIM, in));
    const char *line = TextFormat("%s  CHOOSE      %s  CHANGE      %s  GO      %s  BACK", pad::Name(pad::DPAD_Y), pad::Name(pad::DPAD_X), pad::Name(pad::A), pad::Name(pad::B));
    UiTextCentered(line, x + W / 2, y + H - (int)(32 * k), (int)(15 * k), Fade(WHITE, in));
}
}
