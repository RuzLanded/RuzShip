// Game controller (see pad.h).

#include "pad.h"
#include "util.h"
#include <cstdlib>
#include <cstring>

namespace
{
int g_id = -1;
bool g_now[pad::BUTTONS] = {}, g_was[pad::BUTTONS] = {};
float g_held[pad::BUTTONS] = {};
bool g_step[pad::BUTTONS] = {};
Vector2 g_left = {0, 0}, g_right = {0, 0};
float g_lt = 0.0f, g_rt = 0.0f, g_idle = 0.0f;
int g_flick = 0, g_change = 0, g_signs = pad::SIGNS_AUTO, g_lever = LEVER_DIRECT;
bool g_rested[2] = {};                                              // the triggers were seen let go: before that some controllers report half
bool g_armed = true, g_used = false, g_sony = false, g_away = false;
const bool g_shown = getenv("STARSHIP_SHOT_PAD") != nullptr;       // pictures of the controller hints without one

const int CODE[14] = {GAMEPAD_BUTTON_RIGHT_FACE_DOWN, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT, GAMEPAD_BUTTON_RIGHT_FACE_LEFT, GAMEPAD_BUTTON_RIGHT_FACE_UP,
                      GAMEPAD_BUTTON_LEFT_TRIGGER_1, GAMEPAD_BUTTON_RIGHT_TRIGGER_1, GAMEPAD_BUTTON_MIDDLE_LEFT, GAMEPAD_BUTTON_MIDDLE_RIGHT,
                      GAMEPAD_BUTTON_LEFT_THUMB, GAMEPAD_BUTTON_RIGHT_THUMB,
                      GAMEPAD_BUTTON_LEFT_FACE_UP, GAMEPAD_BUTTON_LEFT_FACE_DOWN, GAMEPAD_BUTTON_LEFT_FACE_LEFT, GAMEPAD_BUTTON_LEFT_FACE_RIGHT};
const char *NAMES[pad::SIGNS] = {"A", "B", "X", "Y", "LB", "RB", "VIEW", "MENU", "L3", "R3", "UP", "DOWN", "LEFT", "RIGHT", "LT", "RT", "LS", "RS", "LSX", "LSY", "DPAD", "DPADX", "DPADY"};

// ---------- a controller that presses its own buttons, for tests ----------
// STARSHIP_TEST_PAD="14:A,0.5:RT+,2:RT-,0:LX=0.6,1:RT=0.45,1:PIC": seconds to wait, then a button (+ holds, - lets go), an axis, a trigger pressed that far, or a picture.
struct Script
{
    bool on = false, picture = false, gone = false, down[pad::BUTTONS] = {};
    float tap[pad::BUTTONS] = {}, wait = 0.0f, axis[4] = {}, pull[2] = {};
    std::string rest, next;

    Script() { if (const char *t = getenv("STARSHIP_TEST_PAD")) { on = true; rest = t; Fetch(); } }
    void Fetch()
    {
        const size_t comma = rest.find(',');
        std::string word = rest.substr(0, comma);
        rest = comma == std::string::npos ? "" : rest.substr(comma + 1);
        const size_t colon = word.find(':');
        next = colon == std::string::npos ? "" : word.substr(colon + 1);
        wait = next.empty() ? 1e9f : (float)atof(word.c_str());
    }
    void Run(float dt)
    {
        picture = false;
        for (float &t : tap) t = std::max(t - dt, 0.0f);
        wait -= dt;
        while (wait <= 0.0f)
        {
            const char end = next.back();
            const std::string name = end == '+' || end == '-' ? next.substr(0, next.size() - 1) : next;
            if (next == "PIC") picture = true;
            if (next == "OUT" || next == "IN") gone = next == "OUT";         // the plug
            for (int i = 0; i < 4; ++i) if (next.size() > 3 && next[2] == '=' && next.substr(0, 2) == std::string(i < 2 ? "L" : "R") + (i % 2 ? "Y" : "X")) axis[i] = (float)atof(next.c_str() + 3);
            for (int i = 0; i < 2; ++i) if (next.size() > 3 && next.substr(0, 3) == (i ? "RT=" : "LT=")) pull[i] = ClampF((float)atof(next.c_str() + 3), 0.0f, 1.0f);
            for (int i = 0; i < pad::BUTTONS; ++i) if (name == NAMES[i]) { if (end == '+' || end == '-') down[i] = end == '+'; else tap[i] = 0.10f; }
            bool known = next == "PIC" || next == "OUT" || next == "IN" || next[2 % next.size()] == '=';
            for (int i = 0; i < pad::BUTTONS; ++i) known = known || name == NAMES[i];
            TraceLog(known ? LOG_INFO : LOG_WARNING, "TEST PAD: %s", next.c_str());
            Fetch();
        }
    }
    bool Held(int i) const { return down[i] || tap[i] > 0.0f; }
} g_script;

Vector2 Stick(float x, float y)     // SteerCurve comes on top of this for the rockets
{
    const Vector2 v = {x, y};
    const float l = sqrtf(v.x * v.x + v.y * v.y), dead = 0.16f;
    if (l < dead) return {0, 0};
    const float k = std::min((l - dead) / (0.96f - dead), 1.0f);
    return {v.x / l * k * (0.35f + 0.65f * k), v.y / l * k * (0.35f + 0.65f * k)};     // fine near the middle
}

float Trigger(int axis) { return ClampF((GetGamepadAxisMovement(g_id, axis) + 1.0f) * 0.5f, 0.0f, 1.0f); }

void LetGo()
{
    memset(g_now, 0, sizeof(g_now));
    memset(g_step, 0, sizeof(g_step));
    memset(g_held, 0, sizeof(g_held));
    g_left = g_right = {0, 0};
    g_lt = g_rt = 0.0f;
    g_flick = 0;
}

// Which one: the first that is there, and after that whichever has a button pressed while the current one lies still.
void Choose()
{
    const int before = g_id;
    if (g_id >= 0 && !IsGamepadAvailable(g_id)) g_id = -1;
    for (int i = 0; i < 4 && g_id < 0; ++i) if (IsGamepadAvailable(i)) g_id = i;
    if (g_id >= 0 && g_idle > 1.0f)
        for (int i = 0; i < 4; ++i)
            if (i != g_id && IsGamepadAvailable(i))
                for (int code : CODE) if (IsGamepadButtonDown(i, code)) g_id = i;
    if (g_id == before) return;
    g_rested[0] = g_rested[1] = false;
    if (before < 0) g_change = 1;
    if (g_id < 0) { g_change = -1; return; }
    const char *n = GetGamepadName(g_id);
    const std::string name = n ? n : "";
    g_sony = false;
    for (const char *s : {"Sony", "DualSense", "DualShock", "PS3", "PS4", "PS5", "PLAYSTATION", "Wireless Controller"}) if (name.find(s) != std::string::npos) g_sony = true;
    g_used = true;          // somebody plugged it in to play with it
    g_idle = 0.0f;
    TraceLog(LOG_INFO, "CONTROLLER: %s", name.c_str());
}

// Somebody has gone back to keyboard and mouse. A bump against the desk is not enough.
bool KeysTouched(float dt)
{
    static float moved = 0.0f, settle = 0.0f;
    static bool hidden = false;
    bool key = false;
    for (int k = GetKeyPressed(); k; k = GetKeyPressed())
        if (k != KEY_F12 && k != KEY_PRINT_SCREEN && k != KEY_LEFT_SUPER && k != KEY_RIGHT_SUPER && k != KEY_LEFT_ALT && k != KEY_RIGHT_ALT && k != KEY_VOLUME_UP && k != KEY_VOLUME_DOWN) key = true;
    const Vector2 m = GetMouseDelta();
    if (IsCursorHidden() != hidden) { hidden = !hidden; settle = 0.4f; }        // the jump when the free camera catches the pointer
    settle = std::max(settle - dt, 0.0f);
    moved = settle > 0.0f ? 0.0f : std::max(moved - 220.0f * dt, 0.0f) + fabsf(m.x) + fabsf(m.y);
    const bool mouse = moved > 260.0f || IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || IsMouseButtonPressed(MOUSE_BUTTON_RIGHT);
    if (key || mouse) moved = 0.0f;
    return key || mouse;
}
} // namespace

namespace pad
{
void Update(float dt)
{
    memcpy(g_was, g_now, sizeof(g_was));
    g_change = 0;
    bool raw[14];
    if (g_script.on)
    {
        g_script.Run(dt);
        if (g_script.gone) { if (g_id >= 0) g_change = -1; g_id = -1; LetGo(); g_used = false; return; }
        if (g_id < 0) { g_id = 0; g_change = 1; g_used = true; }
        for (int i = 0; i < 14; ++i) raw[i] = g_script.Held(i);
        g_left = Stick(g_script.axis[0], g_script.axis[1]); g_right = Stick(g_script.axis[2], g_script.axis[3]);
        g_lt = std::max((float)g_script.Held(LT), g_script.pull[0]); g_rt = std::max((float)g_script.Held(RT), g_script.pull[1]);
    }
    else
    {
        Choose();
        if (g_id < 0) { LetGo(); g_used = false; return; }
        // With another window in front the controller belongs to that one.
        if (!IsWindowFocused() || IsWindowHidden()) { LetGo(); g_away = true; return; }
        for (int i = 0; i < 14; ++i) raw[i] = IsGamepadButtonDown(g_id, CODE[i]);
        g_left = Stick(GetGamepadAxisMovement(g_id, GAMEPAD_AXIS_LEFT_X), -GetGamepadAxisMovement(g_id, GAMEPAD_AXIS_LEFT_Y));
        g_right = Stick(GetGamepadAxisMovement(g_id, GAMEPAD_AXIS_RIGHT_X), -GetGamepadAxisMovement(g_id, GAMEPAD_AXIS_RIGHT_Y));
        g_lt = Trigger(GAMEPAD_AXIS_LEFT_TRIGGER); g_rt = Trigger(GAMEPAD_AXIS_RIGHT_TRIGGER);
        g_rested[0] = g_rested[0] || g_lt < 0.15f; g_rested[1] = g_rested[1] || g_rt < 0.15f;
        if (!g_rested[0]) g_lt = 0.0f;
        if (!g_rested[1]) g_rt = 0.0f;
    }

    memcpy(g_now, raw, sizeof(raw));
    g_now[LT] = g_lt > (g_was[LT] ? 0.25f : 0.4f); g_now[RT] = g_rt > (g_was[RT] ? 0.25f : 0.4f);
    bool touched = fabsf(g_left.x) + fabsf(g_left.y) > 0.3f || fabsf(g_right.x) + fabsf(g_right.y) > 0.3f;

    const bool stick[4] = {g_left.y > 0.45f, g_left.y < -0.45f, g_left.x < -0.45f, g_left.x > 0.45f};
    for (int i = 0; i < BUTTONS; ++i)
    {
        const bool on = g_now[i] || (i >= UP && i <= RIGHT && stick[i - UP]);
        const float before = g_held[i];
        g_held[i] = on ? before + dt : 0.0f;
        // At once, again after 0.42 s, then nine times a second.
        g_step[i] = on && (before <= 0.0f || (g_held[i] > 0.42f && floorf((g_held[i] - 0.42f) * 9.0f) > floorf((before - 0.42f) * 9.0f)));
        touched = touched || on;
    }
    const float ax = fabsf(g_left.x), ay = fabsf(g_left.y);
    g_flick = 0;
    if (g_armed && std::max(ax, ay) > 0.5f) { g_flick = ay > ax ? (g_left.y > 0.0f ? 1 : 3) : (g_left.x > 0.0f ? 2 : 4); g_armed = false; }
    if (std::max(ax, ay) < 0.25f) g_armed = true;

    g_idle = touched ? 0.0f : g_idle + dt;
    if (touched) g_used = true;
    if (g_away) { memcpy(g_was, g_now, sizeof(g_was)); memset(g_step, 0, sizeof(g_step)); g_flick = 0; g_away = false; }      // held down since before: not a press
    if (KeysTouched(dt)) g_used = false;
}

bool Here() { return g_id >= 0; }
bool Used() { return g_shown || (g_id >= 0 && (g_signs == SIGNS_AUTO ? g_used : g_signs != SIGNS_KEYS)); }
int Change() { return g_change; }
bool Pressed(Button b) { return g_now[b] && !g_was[b]; }
bool Down(Button b) { return g_now[b]; }
bool Step(Button b) { return g_step[b]; }
int Flick() { return g_flick; }
Vector2 LeftStick() { return g_left; }
Vector2 RightStick() { return g_right; }
float LeftTrigger() { return g_lt; }
float RightTrigger() { return g_rt; }
bool Away() { return !g_script.on && g_away; }
void SetLever(int kind) { g_lever = kind; }
bool DirectLever() { return g_lever == LEVER_DIRECT; }
bool TestPicture() { return g_script.picture; }

void SetSigns(int set) { g_signs = set; }
int Signs() { return g_signs; }
bool Sony()
{
    static const char *shown = getenv("STARSHIP_SHOT_PAD");
    return g_signs == SIGNS_SONY || (g_signs != SIGNS_XBOX && (g_sony || (shown && shown[0] == '2')));
}

const char *Name(Button b)
{
    static char text[SIGNS][3];
    text[b][0] = 1; text[b][1] = (char)('A' + b); text[b][2] = 0;
    return text[b];
}

const char *Say(const char *text)
{
    static std::string kept[16];            // several of them in one line
    static int at = 0;
    std::string &out = kept[at = (at + 1) % 16];
    out.clear();
    const bool p = Used();
    int part = 0;                           // 1 = for the controller, 2 = for the keyboard
    for (const char *c = text; *c; ++c)
    {
        if (*c == '{') { part = 1; continue; }
        if (*c == '|' && part == 1) { part = 2; continue; }
        if (*c == '}') { part = 0; continue; }
        if ((part == 1 && !p) || (part == 2 && p)) continue;
        const char *end = *c == '<' ? strchr(c, '>') : nullptr;
        int sign = -1;
        for (int i = 0; end && i < SIGNS; ++i) if (std::string(c + 1, end) == NAMES[i]) sign = i;
        if (sign >= 0) { out += Name((Button)sign); c = end; } else out += *c;
    }
    return out.c_str();
}

void Rumble(float low, float high, const unsigned char light[3])
{
    static bool touched = false;
    if (g_script.on) return;
    if (g_id >= 0) touched = true;
    if (!touched) return;
    const bool on = g_id >= 0 && !g_away;
    // Weak motors do not start at all: below a certain level there is nothing in between.
    auto felt = [&](float x) { x = on ? ClampF(x, 0.0f, 1.0f) : 0.0f; return x < 0.02f ? 0.0f : 0.05f + 0.95f * x; };
    RumbleHardware(felt(low), felt(high), g_sony, light);
}
}

const char *LeverName(int kind)
{
    static const char *N[LEVERS] = {"DIRECT", "GRADUAL"};
    return N[kind];
}
float LeverPull(float trigger) { return ClampF((trigger - 0.05f) / 0.91f, 0.0f, 1.0f); }
void TurnLever(Lever &l, float &throttle, float right, float left, bool other, float dt)
{
    const float pull = LeverPull(right), less = LeverPull(left);
    if (pull <= 0.0f && !l.on) l.ready = true;
    if (less <= 0.0f) l.kept = false;
    if (other) { l.on = l.ready = false; }
    if (l.on && pull > 0.0f && less > 0.0f) { l.on = l.ready = false; l.kept = true; }       // stay where you are; the trigger can go up now
    if (!l.on && l.ready && pull > 0.0f && less <= 0.0f)
    {
        // It takes the throttle on its way past it, so that taking it again is not a hole in the thrust. Or after a moment.
        l.touched += dt;
        if (pull >= throttle - 0.02f || l.touched > 0.25f) l.on = true;
    }
    else l.touched = 0.0f;
    if (l.on)
    {
        throttle += (pull - throttle) * std::min(22.0f * dt, 1.0f);                         // a few hundredths of a second: takes the trembling out
        if (fabsf(pull - throttle) < 0.002f) throttle = pull;
    }
    else if (!l.kept) throttle -= 0.9f * less * dt;
    throttle = ClampF(throttle, 0.0f, 1.0f);
}

const char *SteerName(int how)
{
    static const char *N[STEERINGS] = {"SOFT", "NORMAL", "SHARP"};
    return N[how];
}
float SteerCurve(float x, int how)
{
    const float a = fabsf(x);
    return how == STEER_SOFT ? x * (0.45f + 0.55f * a) : how == STEER_SHARP && a > 0.0f ? x * powf(a, -0.35f) : x;
}
