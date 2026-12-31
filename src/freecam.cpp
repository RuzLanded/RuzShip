// Free camera and photo mode (see freecam.h).

#include "freecam.h"
#include "util.h"
#include "pad.h"
#include "ui.h"
#include "renderer.h"
#include "terrain.h"
#include "environment.h"
#include "weather.h"
#include "raymath.h"
#include <ctime>

namespace
{
const Color INK = {8, 12, 18, 255}, DIM = {160, 174, 190, 255}, ACCENT = {130, 200, 255, 255}, HILITE = {255, 200, 96, 255};

enum Line { L_LENS, L_ROLL, L_EXPOSURE, L_FILTER, L_BLUR, L_VIGNETTE, L_FRAME, L_TIME, L_WEATHER, LINES };
const char *NAMES[LINES] = {"LENS", "ROLL", "BRIGHTNESS", "FILTER", "FOCUS BLUR", "DARK CORNERS", "FRAME", "TIME OF DAY", "WEATHER"};
const char *FILTER_NAMES[FILTERS] = {"NONE", "WARM FILM", "COLD FILM", "CINEMA", "BLACK AND WHITE", "OLD SLIDE", "VIVID"};
const char *FRAME_NAMES[FRAMES] = {"FULL PICTURE", "CINEMA BARS", "SQUARE", "PORTRAIT"};

float Millimetres(float fov) { return 12.0f / tanf(fov * 0.5f * DEG2RAD); }      // on a 24 mm high sensor

Vector3 Forward(const FreeCam &f) { return {sinf(f.yaw) * cosf(f.pitch), sinf(f.pitch), -cosf(f.yaw) * cosf(f.pitch)}; }

const char *Text(const FreeCam &f, int line)
{
    static const char *TIME[4] = {"DAWN", "NOON", "SUNSET", "NIGHT"};
    switch (line)
    {
        case L_LENS: return TextFormat("%.0f MM", Millimetres(f.fovGoal));
        case L_ROLL: return TextFormat("%+.0f DEG", f.roll * RAD2DEG);
        case L_EXPOSURE: return TextFormat("%+.1f", f.exposure);
        case L_FILTER: return FILTER_NAMES[f.filter];
        case L_BLUR: return f.blur < 0.01f ? "OFF" : TextFormat("%.0f%%", f.blur * 100.0f);
        case L_VIGNETTE: return f.vignette < 0.01f ? "OFF" : TextFormat("%.0f%%", f.vignette * 100.0f);
        case L_FRAME: return FRAME_NAMES[f.frame];
        case L_TIME: return TIME[GetTimeOfDay()];
        case L_WEATHER: return WeatherName();
        default: return "";
    }
}

// step = one press, slide = held down, -1 .. 1.
void Turn(FreeCam &f, int step, float slide, float dt)
{
    switch (f.row)
    {
        case L_LENS: f.fovGoal = ClampF(f.fovGoal * expf(-(0.07f * step + 0.9f * slide * dt)), 4.0f, 100.0f); break;
        case L_ROLL:
            f.roll = ClampF(f.roll + (2.0f * step + 40.0f * slide * dt) * DEG2RAD, -MY_PI * 0.5f, MY_PI * 0.5f);
            if (step && fabsf(f.roll) < 1.2f * DEG2RAD) f.roll = 0.0f;
            break;
        case L_EXPOSURE: f.exposure = ClampF(f.exposure + 0.1f * step + 1.6f * slide * dt, -3.0f, 3.0f); break;
        case L_FILTER: f.filter = (f.filter + step + FILTERS) % FILTERS; break;
        case L_BLUR: f.blur = ClampF(f.blur + 0.1f * step + 0.8f * slide * dt, 0.0f, 1.0f); break;
        case L_VIGNETTE: f.vignette = ClampF(f.vignette + 0.1f * step + 0.8f * slide * dt, 0.0f, 1.0f); break;
        case L_FRAME: f.frame = (f.frame + step + FRAMES) % FRAMES; break;
        case L_TIME: for (int i = 0; i < (step > 0 ? 1 : (step < 0 ? 3 : 0)); ++i) CycleTimeOfDay(); break;
        case L_WEATHER: for (int i = 0; i < (step > 0 ? 1 : (step < 0 ? 3 : 0)); ++i) CycleWeather(); break;
        default: break;
    }
}
} // namespace

const char *FilterName(int i) { return FILTER_NAMES[i]; }

void OpenFreeCam(FreeCam &f, const Camera3D &from, Vector3 subject, bool photo, bool flying)
{
    if (!f.on)
    {
        const Vector3 d = Vector3Normalize(Vector3Subtract(from.target, from.position));
        f.pos = from.position;
        f.vel = {0, 0, 0};
        f.pitch = asinf(ClampF(d.y, -0.999f, 0.999f));
        f.yaw = atan2f(d.x, -d.z);
        f.roll = 0.0f;
        f.fov = f.fovGoal = ClampF(from.fovy, 4.0f, 100.0f);
        f.ride = flying;
        f.last = subject;
        DisableCursor();
    }
    f.on = true;
    f.photo = f.frozen = photo;
    f.panel = true;
    f.age = 0.0f;
    if (!photo) { f.exposure = f.blur = f.vignette = 0.0f; f.filter = f.frame = 0; }
}

void CloseFreeCam(FreeCam &f)
{
    if (f.on) EnableCursor();
    f.on = f.photo = f.frozen = f.shoot = false;
    f.exposure = f.blur = f.vignette = 0.0f;
    f.filter = f.frame = 0;
}

bool UpdateFreeCam(FreeCam &f, Vector3 subject, int planet, float dt)
{
    f.age += dt;
    f.flash = std::max(0.0f, f.flash - dt);
    f.shoot = false;
    if (IsKeyPressed(KEY_ESCAPE) || pad::Pressed(pad::B)) return false;

    // ---- looking around
    // The first mouse movements after the cursor was caught are the jump to the middle.
    if (f.age > 0.10f)
    {
        const Vector2 m = GetMouseDelta();
        const float k = 0.0024f * std::min(f.fov / 50.0f, 1.3f);
        f.yaw += m.x * k;
        f.pitch -= m.y * k;
    }
    const Vector2 look = pad::RightStick();
    f.yaw += look.x * 2.1f * std::min(f.fov / 50.0f, 1.3f) * dt;
    f.pitch += look.y * 1.7f * std::min(f.fov / 50.0f, 1.3f) * dt;
    f.pitch = ClampF(f.pitch, -1.55f, 1.55f);
    if (f.yaw > MY_PI) f.yaw -= 2.0f * MY_PI;
    if (f.yaw < -MY_PI) f.yaw += 2.0f * MY_PI;

    // ---- moving: quick to start and to stop, faster when it is high up
    const Vector3 ahead = Forward(f), side = {cosf(f.yaw), 0.0f, sinf(f.yaw)};
    Vector2 go = pad::LeftStick();
    go.x += (float)IsKeyDown(KEY_D) - (float)IsKeyDown(KEY_A);
    go.y += (float)IsKeyDown(KEY_W) - (float)IsKeyDown(KEY_S);
    const float up = ClampF((float)IsKeyDown(KEY_E) - (float)IsKeyDown(KEY_Q) + pad::RightTrigger() - pad::LeftTrigger(), -1.0f, 1.0f);
    const float ground = planet >= 0 ? TerrainHeight(planet, f.pos.x, f.pos.z) : GROUND_Y;
    float speed = ClampF(9.0f + 0.55f * (f.ride ? Vector3Distance(f.pos, subject) : std::max(f.pos.y - ground, 0.0f)), 9.0f, 320.0f);
    if (IsKeyDown(KEY_LEFT_SHIFT) || pad::Down(pad::RB)) speed *= 4.0f;
    if (IsKeyDown(KEY_LEFT_CONTROL) || pad::Down(pad::LB)) speed *= 0.15f;
    Vector3 want = VAdd(VAdd(Vector3Scale(ahead, go.y), Vector3Scale(side, go.x)), {0.0f, up, 0.0f});
    if (Vector3Length(want) > 1.0f) want = Vector3Normalize(want);
    f.vel = VLerp(f.vel, Vector3Scale(want, speed), SmoothAlpha(9.0f, dt));
    f.pos = VAdd(f.pos, Vector3Scale(f.vel, dt));
    if (f.ride) f.pos = VAdd(f.pos, Vector3Subtract(subject, f.last));
    f.last = subject;
    // Never under the ground, or under the sea.
    float floor = planet >= 0 ? TerrainHeight(planet, f.pos.x, f.pos.z) : GROUND_Y;
    if (planet >= 0 && HasSea(planet) && f.pos.x > Coast(f.pos.z) - 6.0f) floor = std::max(floor, SEA_Y);
    f.pos.y = std::max(f.pos.y, floor + 0.22f);

    const float wheel = GetMouseWheelMove() + (f.photo ? 0.0f : ((float)pad::Down(pad::RIGHT) - (float)pad::Down(pad::LEFT)) * 9.0f * dt);
    if (wheel != 0.0f) f.fovGoal = ClampF(f.fovGoal * expf(-0.10f * wheel), 4.0f, 100.0f);
    f.fov = LerpF(f.fov, f.fovGoal, SmoothAlpha(12.0f, dt));

    if (IsKeyPressed(KEY_F) || pad::Pressed(pad::L3)) f.ride = !f.ride;
    if (IsKeyPressed(KEY_TAB) || pad::Pressed(pad::R3)) f.panel = !f.panel;
    if (f.photo && (IsKeyPressed(KEY_SPACE) || pad::Pressed(pad::X))) f.frozen = !f.frozen;

    // ---- the panel
    if (f.photo && f.panel)
    {
        const bool down = IsKeyPressed(KEY_DOWN) || pad::Pressed(pad::DOWN), upKey = IsKeyPressed(KEY_UP) || pad::Pressed(pad::UP);
        if (down) f.row = (f.row + 1) % LINES;
        if (upKey) f.row = (f.row + LINES - 1) % LINES;
        const int step = (int)(IsKeyPressed(KEY_RIGHT) || pad::Pressed(pad::RIGHT)) - (int)(IsKeyPressed(KEY_LEFT) || pad::Pressed(pad::LEFT));
        const float held = (float)(IsKeyDown(KEY_RIGHT) || pad::Down(pad::RIGHT)) - (float)(IsKeyDown(KEY_LEFT) || pad::Down(pad::LEFT));
        f.hold = held != 0.0f ? f.hold + dt : 0.0f;
        if (step || f.hold > 0.35f) Turn(f, step, f.hold > 0.35f ? held : 0.0f, dt);
        if (IsKeyPressed(KEY_BACKSPACE)) { f.exposure = f.blur = f.vignette = f.roll = 0.0f; f.filter = f.frame = 0; f.fovGoal = 50.0f; }
    }
    if (IsKeyPressed(KEY_F12) || pad::Pressed(pad::Y) || (f.photo && (IsKeyPressed(KEY_ENTER) || (f.age > 0.3f && IsMouseButtonPressed(MOUSE_BUTTON_LEFT))))) f.shoot = true;
    return true;
}

void ApplyFreeCam(const FreeCam &f, Camera3D &camera)
{
    const Vector3 d = Forward(f), side = {cosf(f.yaw), 0.0f, sinf(f.yaw)};
    camera.position = f.pos;
    camera.target = VAdd(f.pos, Vector3Scale(d, 10.0f));
    const Vector3 up = Vector3CrossProduct(side, d);
    camera.up = VAdd(Vector3Scale(up, cosf(f.roll)), Vector3Scale(side, sinf(f.roll)));
    camera.fovy = f.fov;
    camera.projection = CAMERA_PERSPECTIVE;
}

void FreeCamLook(const FreeCam &f)
{
    render::PhotoLook k;
    if (f.on)
    {
        k.exposure = powf(2.0f, f.exposure);
        k.filter = f.filter; k.frame = f.frame;
        k.blur = f.blur; k.vignette = f.vignette;
    }
    render::Photo(k);
}

void SavePicture(FreeCam &f)
{
    f.shoot = false;
    rlDrawRenderBatchActive();
    Image img = LoadImageFromScreen();
    if (!DirectoryExists("screenshots")) MakeDirectory("screenshots");
    // Without the black bars, so the picture has the shape that was chosen.
    if (f.frame > 0)
    {
        const float shape = f.frame == 1 ? 2.39f : (f.frame == 2 ? 1.0f : 0.8f), w = (float)img.width, h = (float)img.height;
        const float cw = std::min(w, h * shape), ch = std::min(h, w / shape);
        ImageCrop(&img, {(w - cw) * 0.5f, (h - ch) * 0.5f, cw, ch});
    }
    char stamp[40];
    const std::time_t t = std::time(nullptr);
    std::strftime(stamp, sizeof stamp, "%Y-%m-%d_%H%M%S", std::localtime(&t));
    std::string name = std::string("screenshots/ruzship_") + stamp;
    std::string file = name + ".png";
    for (int i = 2; FileExists(file.c_str()); ++i) file = name + "_" + std::to_string(i) + ".png";
    const bool ok = ExportImage(img, file.c_str());
    UnloadImage(img);
    f.saved = ok ? "SAVED: " + file : "THE PICTURE COULD NOT BE SAVED";
    f.flash = 3.0f;
}

void DrawFreeCam(const FreeCam &f, int sw, int sh)
{
    if (!f.on) return;
    if (f.flash > 2.82f) DrawRectangle(0, 0, sw, sh, Fade(WHITE, 0.75f * (f.flash - 2.82f) / 0.18f));
    if (f.flash > 0.0f) UiTextCentered(f.saved.c_str(), sw / 2, 34, 18, Fade(WHITE, ClampF(f.flash, 0.0f, 1.0f)));

    const bool p = pad::Used();
    if (!f.photo)
    {
        const float a = ClampF((p ? 20.0f : 9.0f) - f.age, 0.0f, 1.0f);
        if (a <= 0.0f || !f.panel) return;
        if (p) DrawRectangleGradientV(0, sh - 110, sw, 110, Fade(BLACK, 0.0f), Fade(BLACK, 0.62f * a));       // white buttons in front of white clouds
        UiText("FREE CAMERA", 22, sh - 74, 18, Fade(ACCENT, a));
        UiText(TextFormat(pad::Say("{<LS> FLY     <RS> LOOK     <LT><RT> DOWN, UP     <RB> FAST     <LB> SLOW     <DPADX> LENS     <L3> RIDE ALONG (%s)     <VIEW> PHOTO MODE     <Y> PICTURE     <B> LEAVE"
                                   "|W A S D  Q E  FLY     MOUSE LOOK     WHEEL LENS     SHIFT FAST     CTRL SLOW     F RIDE ALONG (%s)     F10 PHOTO MODE     F12 PICTURE     ESC LEAVE}"), f.ride ? "ON" : "OFF"),
               22, sh - 46, p ? 17 : 15, Fade(WHITE, 0.85f * a));
        return;
    }
    if (!f.panel) return;
    if (p) DrawRectangleGradientV(0, sh - 90, sw, 90, Fade(BLACK, 0.0f), Fade(BLACK, 0.62f));

    const int w = 330, x = sw - w - 22, h = 84 + LINES * 27, y = std::max(22, (sh - h) / 2 - 20);
    DrawRectangle(x, y, w, h, Fade(INK, 0.72f));
    UiText("PHOTO MODE", x + 16, y + 14, 22, WHITE);
    UiTextRight(f.frozen ? "TIME STANDS STILL" : "TIME RUNS", x + w - 16, y + 20, 13, f.frozen ? ACCENT : HILITE);
    for (int i = 0; i < LINES; ++i)
    {
        const int ry = y + 52 + i * 27;
        const bool on = i == f.row;
        if (on) { DrawRectangle(x + 6, ry - 3, w - 12, 25, Fade(ACCENT, 0.20f)); DrawRectangle(x + 6, ry - 3, 3, 25, ACCENT); }
        UiText(NAMES[i], x + 18, ry + 1, 15, on ? WHITE : DIM);
        UiTextRight(Text(f, i), x + w - (on ? 34 : 18), ry + 1, 15, on ? HILITE : WHITE);
        if (on) { UiText("<", x + 146, ry + 1, 15, HILITE); UiTextRight(">", x + w - 16, ry + 1, 15, HILITE); }
    }
    UiText(pad::Say("{<X> TIME ON, OFF     <R3> HIDE THIS|ENTER PICTURE   SPACE FREEZE   TAB HIDE}"), x + 16, y + h - (p ? 27 : 24), p ? 15 : 13, DIM);
    UiText(pad::Say("{<Y> TAKE THE PICTURE     <DPAD> PANEL     <LS> FLY     <RS> LOOK     <LT><RT> DOWN, UP     <RB> FAST     <LB> SLOW     <VIEW> FREE CAMERA     <B> LEAVE"
                    "|W A S D  Q E  FLY     MOUSE LOOK     WHEEL LENS     SHIFT FAST     CTRL SLOW     ARROWS PANEL     BACKSPACE RESET     ESC LEAVE}"),
           22, sh - (p ? 40 : 34), p ? 17 : 14, Fade(WHITE, 0.85f));
}
