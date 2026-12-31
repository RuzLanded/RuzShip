// The people of Starbase (see crew.h).
//
// Nobody is simulated: where a worker is and what they do follows from the time since the
// alarm alone, so replays, resets and fast forward all just work.

#include "crew.h"
#include "simulation.h"
#include "moon.h"
#include "starbase.h"
#include "site.h"
#include "mechazilla.h"
#include "util.h"
#include "geo.h"
#include "renderer.h"
#include "raymath.h"

namespace
{
const float G = GROUND_Y;
const Color CONCRETE = {164, 161, 153, 255}, STEEL_C = {120, 126, 132, 255}, DARK = {40, 44, 50, 255}, WOOD = {150, 112, 68, 255};
const Color YELLOW_C = {222, 170, 30, 255}, SAFETY = {244, 112, 28, 255}, STRIPE = {238, 240, 214, 255};
const float RAD = DEG2RAD;

struct At
{
    At(float x, float y, float z, float yaw = 0.0f) { rlPushMatrix(); rlTranslatef(x, y, z); rlRotatef(yaw, 0, 1, 0); }
    ~At() { rlPopMatrix(); }
};

// ------------------------------------------------------------------ one person
enum Item { NOTHING, CLIPBOARD, TORCH, HAMMER_T, BROOM, WAND, PHONE_T, CUP, BOX };

// Angles in degrees. Index 0 = left, 1 = right. Forward is +z.
struct Pose
{
    float lean = 0, drop = 0, lift = 0, lie = 0;            // upper body forwards, hips down, off the ground, 1 = flat on the face
    float thigh[2] = {0, 0}, knee[2] = {0, 0};
    float arm[2] = {0, 0}, elbow[2] = {10, 10}, out[2] = {5, 5};
    float headYaw = 0, headPitch = 0;
    int left = NOTHING, right = NOTHING;
    bool mask = false, hat = true;
};

struct Outfit { Color vest, trousers, hat, skin; };

bool g_suits = false;       // no air to breathe here

Outfit Dress(unsigned id)
{
    if (g_suits)
    {
        const Color stripe[3] = {{214, 92, 40, 255}, {60, 110, 180, 255}, {206, 208, 212, 255}};
        return {stripe[(int)(Hash01(id * 5u + 1u) * 2.99f)], {204, 206, 210, 255}, {236, 238, 240, 255}, {204, 206, 210, 255}};
    }
    const Color vest[5] = {{250, 128, 30, 255}, {214, 232, 48, 255}, {250, 128, 30, 255}, {214, 232, 48, 255}, {70, 122, 196, 255}};
    const Color legs[4] = {{38, 46, 70, 255}, {58, 60, 64, 255}, {92, 78, 58, 255}, {30, 34, 44, 255}};
    const Color hat[4] = {{240, 240, 236, 255}, {244, 196, 40, 255}, {240, 240, 236, 255}, {50, 110, 190, 255}};
    const Color skin[5] = {{232, 190, 156, 255}, {206, 156, 118, 255}, {152, 104, 72, 255}, {98, 66, 46, 255}, {222, 176, 138, 255}};
    return {vest[(int)(Hash01(id * 5u + 1u) * 4.99f)], legs[(int)(Hash01(id * 5u + 2u) * 3.99f)], hat[(int)(Hash01(id * 5u + 3u) * 3.99f)], skin[(int)(Hash01(id * 5u + 4u) * 4.99f)]};
}

void Held(int item, float t)        // at the end of an arm that hangs down, hand at the origin
{
    switch (item)
    {
        case CLIPBOARD: geo::Cube({0, -0.01f, 0.045f}, 0.075f, 0.012f, 0.10f, {120, 84, 50, 255}); geo::Cube({0, -0.002f, 0.045f}, 0.064f, 0.008f, 0.085f, {240, 240, 236, 255}); break;
        case TORCH: geo::CylinderEx({0, 0.0f, 0.0f}, {0, -0.09f, 0.03f}, 0.007f, 0.005f, 5, STEEL_C); break;
        case HAMMER_T: geo::Cube({0, -0.01f, 0.055f}, 0.012f, 0.012f, 0.13f, WOOD); geo::Cube({0, -0.01f, 0.115f}, 0.022f, 0.060f, 0.024f, DARK); break;
        case BROOM: geo::CylinderEx({0, 0.16f, -0.10f}, {0, -0.20f, 0.13f}, 0.007f, 0.007f, 5, WOOD); geo::Cube({0, -0.215f, 0.14f}, 0.16f, 0.04f, 0.04f, {190, 60, 40, 255}); break;
        case WAND: { geo::Cube({0, -0.012f, 0.0f}, 0.016f, 0.03f, 0.016f, DARK); geo::Glowing on(0.55f); geo::Cube({0, -0.075f, 0.0f}, 0.020f, 0.10f, 0.020f, {255, 110, 30, 255}); break; }
        case PHONE_T: geo::Cube({0, -0.012f, 0.012f}, 0.028f, 0.050f, 0.010f, {20, 22, 26, 255}); break;
        case CUP: geo::Cylinder({0, -0.03f, 0.02f}, 0.014f, 0.011f, 0.04f, 6, {238, 238, 234, 255}); break;
        default: break;
    }
    (void)t;
}

void Limb(Vector3 at, float out, float pitch, float bend, float a, float b, float w, Color upper, Color lower, Color end, Vector3 endSize, int item, float t)
{
    rlPushMatrix();
    rlTranslatef(at.x, at.y, at.z);
    rlRotatef(out, 0, 0, 1);
    rlRotatef(-pitch, 1, 0, 0);
    geo::Cube({0, -a * 0.5f, 0}, w, a, w * 1.08f, upper);
    rlTranslatef(0, -a, 0);
    rlRotatef(bend, 1, 0, 0);
    geo::Cube({0, -b * 0.5f, 0}, w * 0.86f, b, w * 0.92f, lower);
    if (endSize.x > 0.0f) geo::Cube({0, -b, endSize.z * 0.22f}, endSize.x, endSize.y, endSize.z, end);
    if (item) { rlTranslatef(0, -b, 0); Held(item, t); }
    rlPopMatrix();
}

void Person(Vector3 at, float yaw, const Pose &p, unsigned id, float t, bool coarse)
{
    const Outfit o = Dress(id);
    At here(at.x, at.y + p.lift, at.z, yaw);
    const float s = 0.96f + 0.09f * Hash01(id * 5u);
    rlScalef(s, s, s);
    if (p.lie > 0.0f) { rlTranslatef(0, 0.055f * p.lie, 0); rlRotatef(88.0f * p.lie, 1, 0, 0); }
    const float hip = 0.212f - p.drop;
    const Color sleeve = {(unsigned char)(o.trousers.r + 22), (unsigned char)(o.trousers.g + 26), (unsigned char)(o.trousers.b + 34), 255}, boot = {44, 34, 26, 255};
    for (int k = 0; k < 2; ++k)
        Limb({k ? 0.036f : -0.036f, hip, 0}, 0.0f, p.thigh[k], p.knee[k], 0.104f, 0.100f, 0.054f, o.trousers, o.trousers, boot, coarse ? Vector3{0, 0, 0} : Vector3{0.050f, 0.030f, 0.088f}, NOTHING, t);

    rlPushMatrix();
    rlTranslatef(0, hip, 0);
    rlRotatef(p.lean, 1, 0, 0);
    geo::Cube({0, 0.080f, 0}, 0.132f, 0.166f, 0.080f, o.vest);
    if (!coarse)
    {
        for (float y : {0.040f, 0.092f}) geo::Cube({0, y, 0}, 0.1355f, 0.013f, 0.0835f, STRIPE);
        for (int k = -1; k <= 1; k += 2) geo::Cube({k * 0.040f, 0.128f, 0}, 0.013f, 0.072f, 0.0838f, STRIPE);
        geo::Cube({0, 0.002f, 0}, 0.128f, 0.020f, 0.082f, DARK);
        geo::Cube({0, 0.176f, 0}, 0.038f, 0.028f, 0.038f, o.skin);
    }
    if (g_suits) geo::Cube({0, 0.098f, -0.066f}, 0.104f, 0.150f, 0.062f, {226, 228, 230, 255});       // air to breathe
    for (int k = 0; k < 2; ++k)
        Limb({k ? 0.083f : -0.083f, 0.148f, 0}, k ? p.out[k] : -p.out[k], p.arm[k], -p.elbow[k], 0.078f, 0.074f, 0.040f, sleeve, coarse ? sleeve : o.skin, {60, 62, 66, 255},
             coarse ? Vector3{0, 0, 0} : Vector3{0.032f, 0.030f, 0.036f}, k ? p.right : p.left, t);
    if (p.left == BOX) geo::Cube({0, 0.055f, 0.125f}, 0.17f, 0.11f, 0.13f, {176, 132, 82, 255});

    rlTranslatef(0, 0.212f, 0);
    rlRotatef(p.headYaw, 0, 1, 0);
    rlRotatef(p.headPitch, 1, 0, 0);
    if (coarse) geo::Cube({0, 0.012f, 0}, 0.062f, 0.074f, 0.066f, o.skin);
    else geo::SphereEx({0, 0.010f, 0}, 0.039f, 6, 9, o.skin);
    if (g_suits)
    {
        geo::SphereEx({0, 0.014f, 0}, 0.058f, coarse ? 4 : 7, coarse ? 6 : 10, {234, 236, 238, 255});
        { geo::Surface pane(geo::GLASS); geo::Cube({0, 0.016f, 0.040f}, 0.070f, 0.052f, 0.034f, {150, 104, 34, 255}); }
        rlPopMatrix();
        return;
    }
    if (p.mask) { geo::Cube({0, 0.008f, 0.024f}, 0.072f, 0.082f, 0.042f, {32, 34, 38, 255}); geo::Surface pane(geo::GLASS); geo::Cube({0, 0.018f, 0.046f}, 0.046f, 0.022f, 0.004f, {20, 60, 40, 255}); }
    else if (!coarse) for (int k = -1; k <= 1; k += 2) geo::Cube({k * 0.014f, 0.013f, 0.0375f}, 0.008f, 0.009f, 0.004f, {24, 20, 18, 255});
    if (p.hat && !p.mask)
    {
        if (coarse) geo::Cube({0, 0.050f, 0}, 0.078f, 0.026f, 0.084f, o.hat);
        else
        {
            const Vector2 rim[4] = {{0.046f, 0.0f}, {0.044f, 0.018f}, {0.030f, 0.034f}, {0.004f, 0.040f}};
            geo::Lathe({0, 0.026f, 0}, rim, 4, 10, o.hat);
            geo::Cylinder({0, 0.022f, 0.006f}, 0.055f, 0.055f, 0.006f, 10, o.hat);
        }
    }
    rlPopMatrix();
}

// ------------------------------------------------------------------ movements
void Walk(Pose &p, float phase, float k = 1.0f)
{
    const float s = sinf(phase);
    p.thigh[0] = 26.0f * k * s; p.thigh[1] = -26.0f * k * s;
    p.knee[0] = 6.0f + 30.0f * k * std::max(0.0f, cosf(phase)); p.knee[1] = 6.0f + 30.0f * k * std::max(0.0f, -cosf(phase));
    p.arm[0] = -24.0f * k * s; p.arm[1] = 24.0f * k * s;
    p.elbow[0] = p.elbow[1] = 16.0f;
    p.lift = 0.006f * fabsf(cosf(phase));
}
void Run(Pose &p, float phase)
{
    const float s = sinf(phase), c = cosf(phase);
    p.lean = 15.0f;
    p.thigh[0] = 14.0f + 50.0f * s; p.thigh[1] = 14.0f - 50.0f * s;
    p.knee[0] = 18.0f + 78.0f * std::max(0.0f, c); p.knee[1] = 18.0f + 78.0f * std::max(0.0f, -c);
    p.arm[0] = -58.0f * s; p.arm[1] = 58.0f * s;
    p.elbow[0] = p.elbow[1] = 88.0f;
    p.lift = 0.034f * fabsf(c);
    p.headPitch = -10.0f;
}
void ArmsUp(Pose &p, float t, float seed)       // waving them about over the head
{
    for (int k = 0; k < 2; ++k)
    {
        p.arm[k] = 158.0f + 20.0f * sinf(t * 17.0f + seed + k * 2.3f);
        p.out[k] = 26.0f + 18.0f * sinf(t * 21.0f + seed * 2.0f + k * 1.7f);
        p.elbow[k] = 18.0f + 16.0f * sinf(t * 19.0f + seed + k);
    }
}
void Jump(Pose &p, float t, float seed)         // for joy
{
    const float u = fmodf(t * 1.9f + seed, 1.0f), h = std::max(0.0f, sinf(u * 6.2832f));
    p.lift = 0.13f * h;
    p.thigh[0] = p.thigh[1] = 24.0f * (1.0f - h); p.knee[0] = p.knee[1] = 46.0f * (1.0f - h) + 20.0f * h;
    p.drop = 0.022f * (1.0f - h);
    for (int k = 0; k < 2; ++k) { p.arm[k] = 166.0f + 10.0f * sinf(t * 13.0f + seed + k); p.out[k] = 18.0f; p.elbow[k] = 8.0f; }
    p.headPitch = -18.0f;
}
void Duck(Pose &p, float k)                     // hands over the head
{
    p.drop = 0.095f * k; p.lean = 38.0f * k;
    p.thigh[0] = p.thigh[1] = 92.0f * k; p.knee[0] = p.knee[1] = 128.0f * k;
    for (int i = 0; i < 2; ++i) { p.arm[i] = 158.0f * k; p.elbow[i] = 112.0f * k; p.out[i] = 14.0f; }
    p.headPitch = 24.0f * k;
}

// ------------------------------------------------------------------ who does what
enum Job { J_WELD, J_HAMMER, J_CLIP, J_TALK, J_SIGNAL, J_CARRY, J_SWEEP, J_CART, J_PHONE, J_SIT, J_WALK, J_LIFT, J_KNEEL, J_BOXES };
enum Panic { SPRINT, FLAIL, TRIP, CIRCLES, FREEZE, DROP_IT, LOOK_BACK, GUIDE, HAT, HIDE, TOILET, TRUCK, CHASE };
enum Way { TO_A, TO_B, TO_E, TO_O, TO_C, TO_D, TO_WC, TO_TRUCK, POLE, INSIDE };

struct Man { float x, z, yaw; Job job; Way way; Panic panic; float len, ax, az; float y; };

struct Shelter { float x, z; };
const Shelter SHELTERS[5] = {{-16.0f, 10.4f}, {16.4f, 10.6f}, {-17.0f, -8.4f}, {-37.0f, -8.0f}, {-66.0f, -10.8f}};      // A B E C D
const Vector2 WC = {-12.4f, 13.4f}, TRUCK_AT = {-10.4f, 13.1f}, LIFT_AT = {4.4f, 9.4f}, POLE_AT = {2.35f, -4.95f}, CRATE = {7.9f, 11.0f};

const Man MEN[] = {
    // In front of the launch mount.
    {-7.5f, 8.3f, 180, J_WELD, TO_A, SPRINT, 0, 0, 0, 0}, {-5.7f, 8.9f, 200, J_HAMMER, TO_A, FLAIL, 0, 0, 0, 0}, {-3.3f, 11.4f, 60, J_CLIP, TO_A, FREEZE, 0, 0, 0, 0},
    {-2.6f, 11.8f, 240, J_TALK, TO_A, LOOK_BACK, 0, 0, 0, 0}, {1.6f, 12.7f, 180, J_SIGNAL, TO_A, CIRCLES, 0, 0, 0, 0}, {-0.4f, 9.9f, 0, J_CARRY, TO_B, DROP_IT, 2.6f, 1, 0, 0},
    {-1.8f, 9.9f, 0, J_CARRY, TO_B, TRIP, 2.6f, 1, 0, 0}, {5.8f, 12.6f, 150, J_SWEEP, TO_B, FLAIL, 0, 0, 0, 0}, {8.4f, 8.6f, 0, J_CART, TO_B, SPRINT, 1.5f, 1, 0, 0},
    {10.4f, 12.8f, 200, J_PHONE, TO_B, FREEZE, 0.5f, 1, 0, 0}, {-9.4f, 11.0f, 150, J_SIT, TO_A, HAT, 0, 0, 0, 0}, {-11.6f, 8.2f, 0, J_WALK, TO_A, SPRINT, 1.6f, 1, 0, 0},
    {LIFT_AT.x, LIFT_AT.y, 180, J_LIFT, TO_B, FLAIL, 0, 0, 0, 0}, {11.6f, 7.8f, 250, J_KNEEL, TO_B, LOOK_BACK, 0, 0, 0, 0}, {-1.0f, 7.9f, 0, J_BOXES, TO_A, DROP_IT, 2.2f, 1, 0, 0},
    {-14.5f, 12.7f, 150, J_CLIP, TO_A, GUIDE, 0, 0, 0, 0}, {14.7f, 12.9f, 210, J_CLIP, TO_B, GUIDE, 0, 0, 0, 0}, {-10.9f, 9.7f, 170, J_HAMMER, TO_WC, TOILET, 0, 0, 0, 0},
    {7.1f, 10.1f, 300, J_KNEEL, TO_B, HIDE, 0, 0, 0, 0}, {-8.0f, 12.7f, 120, J_TALK, TO_TRUCK, TRUCK, 0, 0, 0, 0}, {-7.3f, 12.3f, 300, J_TALK, TO_TRUCK, TRUCK, 0, 0, 0, 0},
    {-6.2f, 10.8f, 90, J_WALK, TO_TRUCK, CHASE, 1.1f, 0, 1, 0}, {2.9f, 10.9f, 20, J_WALK, TO_B, TRIP, 1.4f, 0.8f, 0.6f, 0}, {-4.6f, 12.9f, 170, J_SWEEP, TO_A, SPRINT, 0, 0, 0, 0},
    // Behind it.
    {-11.8f, -9.6f, 160, J_CLIP, TO_E, SPRINT, 0, 0, 0, 0}, {-8.0f, -11.6f, 0, J_WALK, TO_E, FLAIL, 1.6f, 1, 0, 0}, {-12.6f, -12.4f, 200, J_WELD, TO_E, LOOK_BACK, 0, 0, 0, 0}, {-6.6f, -8.8f, 300, J_HAMMER, TO_E, TRIP, 0, 0, 0, 0},
    {8.4f, -5.0f, 90, J_SIGNAL, TO_O, FLAIL, 0, 0, 0, 0}, {7.2f, -12.4f, 30, J_HAMMER, TO_O, SPRINT, 0, 0, 0, 0}, {5.6f, -9.8f, 0, J_WALK, TO_O, LOOK_BACK, 1.3f, 0, 1, 0},
    // On the tower: the lower floors slide down the escape pole, the others take the lift.
    {-1.0f, -5.95f, 180, J_CLIP, POLE, SPRINT, 0, 0, 0, 1}, {0.2f, -6.2f, 180, J_WALK, POLE, FLAIL, 0.9f, 1, 0, 2}, {1.0f, -5.95f, 180, J_WELD, POLE, SPRINT, 0, 0, 0, 3}, {-0.4f, -6.2f, 180, J_WALK, INSIDE, FLAIL, 0.8f, 1, 0, 4},
    {0.9f, -6.0f, 180, J_CLIP, INSIDE, SPRINT, 0, 0, 0, 5}, {-0.9f, -5.95f, 180, J_WELD, INSIDE, SPRINT, 0, 0, 0, 6}, {0.0f, -6.2f, 180, J_WALK, INSIDE, SPRINT, 0.9f, 1, 0, 7}, {0.8f, -5.95f, 180, J_CLIP, INSIDE, FLAIL, 0, 0, 0, 8},
    // Tank farm and pad 1.
    {-43.0f, -11.2f, 0, J_CLIP, TO_C, SPRINT, 0, 0, 0, 0}, {-40.6f, -10.6f, 0, J_WALK, TO_C, FLAIL, 1.2f, 1, 0, 0}, {-34.0f, -11.0f, 150, J_HAMMER, TO_C, LOOK_BACK, 0, 0, 0, 0}, {-31.4f, -10.6f, 0, J_WALK, TO_C, SPRINT, 1.2f, 1, 0, 0},
    {-69.0f, -17.2f, 180, J_CLIP, TO_D, FLAIL, 0, 0, 0, 0}, {-65.9f, -16.4f, 180, J_WALK, TO_D, SPRINT, 1.4f, 1, 0, 0}, {-62.8f, -17.0f, 200, J_WELD, TO_D, SPRINT, 0, 0, 0, 0}, {-59.7f, -15.6f, 180, J_SIGNAL, TO_D, LOOK_BACK, 0, 0, 0, 0},
};
const int MEN_N = sizeof(MEN) / sizeof(MEN[0]);
const float DOOR_SHUT = COUNTDOWN - 0.75f;      // the shelter doors close

struct Spot { Vector3 p; float yaw; Pose pose; bool seen = true; };

// The working day.
Spot Work(const Man &m, int i, float t)
{
    const float seed = i * 1.73f;
    Spot s;
    s.p = {m.x, m.y > 0.0f ? tower::Floor((int)m.y) + 0.13f : G + 0.02f, m.z};
    s.yaw = m.yaw;
    Pose &p = s.pose;
    if (m.len > 0.0f)       // up and down a line
    {
        const float a = t * (m.job == J_CARRY || m.job == J_BOXES ? 0.42f : 0.55f) + (m.job == J_CARRY ? 2.0f : seed), pace = cosf(a);
        s.p.x += m.ax * m.len * sinf(a); s.p.z += m.az * m.len * sinf(a);
        s.yaw = atan2f(m.ax * pace, m.az * pace) * RAD2DEG;
        Walk(p, sinf(a) * m.len * 13.0f + seed, ClampF(fabsf(pace) * 1.6f, 0.0f, 1.0f));
    }
    switch (m.job)
    {
        case J_WELD:
            p.drop = 0.100f; p.lean = 24.0f; p.mask = true; p.right = TORCH;
            p.thigh[0] = 92.0f; p.knee[0] = 94.0f; p.thigh[1] = 4.0f; p.knee[1] = 88.0f;
            p.arm[1] = 62.0f + 3.0f * sinf(t * 1.7f + seed); p.elbow[1] = 26.0f; p.arm[0] = 48.0f; p.elbow[0] = 40.0f; p.headPitch = 18.0f;
            break;
        case J_HAMMER:
        {
            const float u = fmodf(t * 1.25f + seed, 1.0f), rest = Smooth01((sinf(t * 0.31f + seed) - 0.35f) / 0.2f), hit = u < 0.62f ? Smooth01(u / 0.62f) : 1.0f - Smooth01((u - 0.62f) / 0.16f);
            p.lean = 16.0f - 6.0f * hit * (1.0f - rest); p.thigh[0] = 16.0f; p.knee[0] = 18.0f; p.thigh[1] = -8.0f; p.knee[1] = 12.0f; p.drop = 0.008f;
            p.arm[1] = LerpF(38.0f + 104.0f * hit, 6.0f, rest); p.elbow[1] = LerpF(30.0f + 34.0f * hit, 12.0f, rest); p.right = HAMMER_T;
            p.arm[0] = LerpF(44.0f, 172.0f, rest); p.elbow[0] = LerpF(30.0f, 122.0f, rest);      // wipes the forehead now and then
            p.headPitch = 22.0f * (1.0f - rest);
            break;
        }
        case J_CLIP:
        {
            const float up = Smooth01((sinf(t * 0.45f + seed) - 0.2f) / 0.3f);      // looks up at the rocket, writes it down
            p.arm[0] = 46.0f; p.elbow[0] = 62.0f; p.left = CLIPBOARD;
            p.arm[1] = 40.0f + 2.0f * sinf(t * 11.0f) * (1.0f - up); p.elbow[1] = 74.0f + 3.0f * sinf(t * 14.0f + seed) * (1.0f - up);
            p.headPitch = LerpF(30.0f, -30.0f, up); p.headYaw = 16.0f * sinf(t * 0.23f + seed);
            break;
        }
        case J_TALK:
        {
            const float me = sinf(t * 0.5f + (i & 1) * MY_PI);
            p.arm[1] = me > 0.0f ? 42.0f + 24.0f * sinf(t * 4.1f + seed) : 4.0f; p.elbow[1] = me > 0.0f ? 62.0f + 26.0f * sinf(t * 5.3f + seed) : 12.0f;
            p.arm[0] = 26.0f; p.elbow[0] = 96.0f; p.out[0] = 20.0f; p.left = CUP;
            p.headPitch = me > 0.0f ? 5.0f * sinf(t * 6.0f) : 9.0f * std::max(0.0f, sinf(t * 2.2f)); p.headYaw = 8.0f * sinf(t * 0.7f + seed);
            break;
        }
        case J_SIGNAL:
            p.left = p.right = WAND;
            for (int k = 0; k < 2; ++k) { p.arm[k] = 118.0f + 42.0f * sinf(t * 2.6f); p.elbow[k] = 34.0f + 30.0f * sinf(t * 2.6f + 0.6f); p.out[k] = 24.0f; }
            p.headYaw = 22.0f * sinf(t * 0.6f);
            break;
        case J_CARRY:
            s.yaw = m.ax * cosf(t * 0.42f + 2.0f) > 0.0f ? 90.0f : -90.0f;
            for (int k = 0; k < 2; ++k) { p.arm[k] = 26.0f; p.elbow[k] = 70.0f; p.out[k] = 2.0f; }
            p.lean = 6.0f;
            break;
        case J_SWEEP:
        {
            const float w = sinf(t * 2.9f + seed);
            s.yaw += 24.0f * sinf(t * 0.21f + seed); s.p.x += 0.5f * sinf(t * 0.21f + seed);
            p.lean = 14.0f; p.arm[1] = 36.0f + 14.0f * w; p.elbow[1] = 30.0f; p.arm[0] = 54.0f + 14.0f * w; p.elbow[0] = 46.0f; p.out[0] = -18.0f; p.right = BROOM; p.headPitch = 24.0f;
            p.thigh[0] = 12.0f; p.thigh[1] = -10.0f; p.knee[1] = 10.0f;
            break;
        }
        case J_CART:
            for (int k = 0; k < 2; ++k) { p.arm[k] = 62.0f; p.elbow[k] = 30.0f; }
            p.lean = 12.0f;
            break;
        case J_PHONE: p.right = PHONE_T; p.arm[1] = 62.0f; p.elbow[1] = 136.0f; p.out[1] = 26.0f; p.arm[0] = 20.0f + 26.0f * std::max(0.0f, sinf(t * 1.9f)); p.elbow[0] = 60.0f; break;
        case J_SIT:
        {
            const float sip = Smooth01((sinf(t * 0.6f + seed) - 0.55f) / 0.25f);
            p.drop = 0.048f; p.thigh[0] = p.thigh[1] = 84.0f; p.knee[0] = p.knee[1] = 80.0f; p.right = CUP; p.lift = 0.0f;
            p.arm[1] = 34.0f + 34.0f * sip; p.elbow[1] = 58.0f + 66.0f * sip; p.arm[0] = 34.0f; p.elbow[0] = 40.0f; p.headPitch = -14.0f * sip; p.headYaw = 20.0f * sinf(t * 0.3f);
            break;
        }
        case J_LIFT: s.p.x += 2.6f + 0.16f; s.p.y = G + 4.36f; p.arm[1] = 74.0f + 10.0f * sinf(t * 7.0f); p.elbow[1] = 26.0f; p.arm[0] = 38.0f; p.elbow[0] = 30.0f; p.right = HAMMER_T; break;
        case J_KNEEL: p.drop = 0.100f; p.thigh[0] = 92.0f; p.knee[0] = 94.0f; p.thigh[1] = 4.0f; p.knee[1] = 88.0f; p.lean = 20.0f; p.arm[0] = 58.0f; p.arm[1] = 52.0f + 8.0f * sinf(t * 2.4f + seed); p.elbow[0] = p.elbow[1] = 24.0f; p.headPitch = 20.0f; break;
        case J_BOXES: p.left = p.right = BOX; for (int k = 0; k < 2; ++k) { p.arm[k] = 40.0f; p.elbow[k] = 52.0f; p.out[k] = -4.0f; } p.lean = -5.0f; break;
        default: break;
    }
    if (m.len <= 0.0f && m.job != J_SIT) p.lift += 0.0015f * sinf(t * 1.6f + seed);
    return s;
}

// ------------------------------------------------------------------ running
struct Route { Vector2 q[8]; int n = 0; void Add(float x, float z) { q[n++] = {x, z}; } };

Vector2 OnRoute(const Route &r, float s, float *yaw = nullptr)
{
    for (int i = 0; i + 1 < r.n; ++i)
    {
        const Vector2 d = {r.q[i + 1].x - r.q[i].x, r.q[i + 1].y - r.q[i].y};
        const float l = hypotf(d.x, d.y);
        if (s <= l || i + 2 == r.n)
        {
            if (yaw && l > 0.001f) *yaw = atan2f(d.x, d.y) * RAD2DEG;
            const float u = l > 0.001f ? std::min(s / l, 1.0f) : 1.0f;
            return {r.q[i].x + d.x * u, r.q[i].y + d.y * u};
        }
        s -= l;
    }
    return r.q[0];
}
float Length(const Route &r) { float l = 0.0f; for (int i = 0; i + 1 < r.n; ++i) l += hypotf(r.q[i + 1].x - r.q[i].x, r.q[i + 1].y - r.q[i].y); return l; }

// The pickup that does not wait: along the service road, out of the gate and away.
const float TRUCK_GOES = 3.3f;
bool TruckAt(float alarm, float &x, float &z, float &yaw)
{
    static Route road;
    if (!road.n) { road.Add(TRUCK_AT.x, TRUCK_AT.y); road.Add(-19.0f, 13.4f); road.Add(-24.0f, 19.0f); road.Add(-42.8f, 19.4f); road.Add(-42.8f, 34.8f); road.Add(-84.0f, 34.8f); road.Add(-84.8f, -140.0f); }
    const float t = std::max(alarm - TRUCK_GOES, 0.0f), most = 11.0f, acc = 3.6f, s = t < most / acc ? 0.5f * acc * t * t : most * (t - 0.5f * most / acc);
    if (s > Length(road)) return false;
    const Vector2 a = OnRoute(road, std::max(s - 0.9f, 0.0f)), b = OnRoute(road, s), c = OnRoute(road, s + 0.9f);
    x = (a.x + b.x + c.x) / 3.0f; z = (a.y + b.y + c.y) / 3.0f;
    if (s < 0.95f) { x = b.x; z = b.y; }
    yaw = atan2f(-(c.y - a.y), c.x - a.x) * RAD2DEG;
    return true;
}

const Shelter &Home(Way w) { return SHELTERS[w == TO_A ? 0 : w == TO_B ? 1 : w == TO_E ? 2 : w == TO_C ? 3 : 4]; }

float Hop(float x, float z, float ax)       // over the pipes that lie across the way
{
    float h = 0.0f;
    if (z > -14.0f && z < 6.0f) for (float px : {-9.6f, 10.5f}) h = std::max(h, 1.0f - fabsf(x - px) / 0.65f);
    return 0.30f * Smooth01(std::max(h, 0.0f)) * ClampF(fabsf(ax), 0.0f, 1.0f);
}

// a = seconds since the alarm. from = what they were doing at that moment.
Spot Flee(const Man &m, int i, float a, const Spot &from, float &dust)
{
    const float seed = i * 1.73f;
    Spot s = from;
    Pose &p = s.pose;
    dust = 0.0f;
    float react = 0.25f + 1.1f * Hash01(i * 13u + 3u);
    if (m.job == J_WELD || m.job == J_KNEEL) react += 0.35f;
    if (m.panic == FREEZE) react = 2.5f + 0.7f * Hash01(i * 13u + 4u);
    if (m.panic == GUIDE) react = 0.3f;

    if (a < react)          // the start: a jump, then looking about
    {
        const float jolt = expf(-a * 5.0f) * ClampF(a * 20.0f, 0.0f, 1.0f);
        const float w = Smooth01(a / 0.35f);
        Pose q;
        q.lift = 0.10f * jolt;
        q.headYaw = 62.0f * sinf(a * 5.2f + seed); q.headPitch = -6.0f;
        for (int k = 0; k < 2; ++k) { q.arm[k] = 40.0f + 90.0f * jolt; q.elbow[k] = 92.0f; q.out[k] = 24.0f; q.knee[k] = 14.0f; q.thigh[k] = 8.0f; }
        q.left = from.pose.left == CLIPBOARD ? CLIPBOARD : NOTHING;
        if (m.panic == FREEZE && a > 0.6f) { q.arm[0] = q.arm[1] = 128.0f; q.elbow[0] = q.elbow[1] = 118.0f; q.headYaw = 74.0f * sinf(a * 3.6f); }    // hands on the head
        if (w >= 1.0f || m.job != J_SIT) p = q;
        p.mask = false;
        return s;
    }

    // ---- the way
    Route r;
    float base = s.p.y, start = react, slide = 0.0f;
    r.Add(s.p.x, s.p.z);
    float home = 0.0f;                  // this much at the end is inside
    if (m.way == POLE || m.way == INSIDE)
    {
        if (m.way == INSIDE) { r.Add(0.0f, -6.9f); if (a - react > 1.1f) s.seen = false; }
        else
        {
            const float walk = hypotf(POLE_AT.x - s.p.x, POLE_AT.y - s.p.z) / 2.6f, fall = (s.p.y - G) / 8.5f;
            if (a - react < walk) r.Add(POLE_AT.x, POLE_AT.y);
            else if (a - react < walk + fall)
            {
                s.p = {POLE_AT.x, s.p.y - 8.5f * (a - react - walk), POLE_AT.y};
                Pose q; for (int k = 0; k < 2; ++k) { q.arm[k] = 120.0f; q.elbow[k] = 80.0f; q.out[k] = -14.0f; q.thigh[k] = 44.0f; q.knee[k] = 70.0f; }
                q.headPitch = 26.0f; p = q; s.yaw = 180.0f;
                return s;
            }
            else { r.n = 0; r.Add(POLE_AT.x, POLE_AT.y); start = react + walk + fall + 0.25f; base = G + 0.02f; slide = 1.0f; }
        }
    }
    const int door = i % 3;
    if (m.way == TO_O || slide > 0.0f) { const float x = 12.2f + 1.3f * door; r.Add(x - 1.2f, -4.8f); r.Add(x, -5.2f); r.Add(x, -6.30f); }
    else if (m.way <= TO_D)
    {
        const Shelter &h = Home(m.way);
        const float front = h.z + 1.22f;
        if (m.job == J_LIFT) { r.n = 0; r.Add(LIFT_AT.x + 2.3f, LIFT_AT.y + 0.6f); base = G + 0.02f; }
        // Around the corner, not through the wall.
        if (s.p.z < front + 0.4f) r.Add(h.x + (s.p.x > h.x ? 2.25f : -2.25f), front + 0.55f + 0.25f * Hash01(i * 3u));
        r.Add(h.x + 0.14f * (Hash01(i * 7u) - 0.5f), front + 0.55f); r.Add(h.x, h.z);
        home = 0.75f;
    }
    else if (m.way == TO_WC) { r.Add(WC.x + 0.2f, WC.y + 1.1f); r.Add(WC.x, WC.y + 0.75f); r.Add(WC.x, WC.y); home = 0.42f; }

    float len = Length(r);
    float v = 2.05f + 0.55f * Hash01(i * 13u + 5u);
    float t = a - start;
    float shiftX = 0.0f, shiftZ = 0.0f;

    if (m.panic == GUIDE)
    {
        // Stands next to the door and waves everybody in; the last one through it.
        const Shelter &h = Home(m.way);
        const float sx = m.x > h.x ? 1.0f : -1.0f;
        const Vector2 post = {h.x + sx * 1.15f, h.z + 1.75f};
        const float there = hypotf(post.x - s.p.x, post.y - s.p.z) / 2.2f, leave = DOOR_SHUT - 0.95f;
        if (t < there) { r.n = 1; r.Add(post.x, post.y); }
        else if (a < leave)
        {
            s.p.x = post.x; s.p.z = post.y;
            s.yaw = sx > 0 ? 60.0f : -60.0f;
            Pose q;
            const int w = sx > 0 ? 0 : 1;
            q.arm[w] = 150.0f; q.out[w] = 30.0f; q.elbow[w] = 40.0f + 44.0f * sinf(a * 11.0f);
            q.arm[1 - w] = 74.0f; q.out[1 - w] = 34.0f + 14.0f * sinf(a * 11.0f); q.elbow[1 - w] = 34.0f;
            q.knee[0] = q.knee[1] = 14.0f; q.thigh[0] = q.thigh[1] = 8.0f; q.lift = 0.018f * fabsf(sinf(a * 5.5f)); q.headYaw = 26.0f * sinf(a * 1.9f);
            p = q;
            return s;
        }
        else { r.n = 0; r.Add(post.x, post.y); r.Add(h.x, h.z + 1.6f); r.Add(h.x, h.z); start = leave; t = a - leave; v = 2.9f; }
        len = Length(r);
    }
    else if (m.panic == TRUCK)
    {
        // Into the back of the pickup.
        float x, z, yaw;
        const bool on = TruckAt(a, x, z, yaw);
        const float side = i & 1 ? 0.10f : -0.10f, back = i & 1 ? 0.50f : 0.32f;
        const float d = hypotf(TRUCK_AT.x + back - s.p.x, TRUCK_AT.y - s.p.z), get = d / 2.3f;
        if (t >= get + 0.35f || a > TRUCK_GOES)
        {
            if (!on) { s.seen = false; return s; }
            const float c = cosf(yaw * RAD), n = sinf(yaw * RAD);
            s.p = {x - back * c + side * n, G + 0.31f, z + back * n + side * c};
            s.yaw = yaw + 90.0f + (i & 1 ? 0.0f : 180.0f);
            Pose q; q.drop = 0.105f; q.thigh[0] = q.thigh[1] = 96.0f; q.knee[0] = q.knee[1] = 112.0f; q.arm[0] = 60.0f; q.arm[1] = 60.0f; q.elbow[0] = q.elbow[1] = 50.0f; q.headYaw = 30.0f * sinf(a * 2.0f + seed);
            if (i & 1) { q.arm[1] = 150.0f; q.elbow[1] = 24.0f + 30.0f * sinf(a * 13.0f); }        // waves the others to hurry up
            p = q;
            return s;
        }
        if (t > get) { const float u = (t - get) / 0.35f; s.p = {TRUCK_AT.x + back, G + 0.31f * u + 0.22f * sinf(u * MY_PI), TRUCK_AT.y}; Pose q; Run(q, 1.2f); p = q; s.yaw = -90.0f; return s; }
        r.Add(TRUCK_AT.x + back, TRUCK_AT.y); len = Length(r); v = 2.3f;
    }
    else if (m.panic == CHASE)
    {
        // Runs after it, gives up, shakes a fist and takes the shelter after all.
        const Shelter &h = SHELTERS[0];
        const Vector2 give = {-18.6f, 13.9f};
        r.n = 1; r.Add(TRUCK_AT.x + 1.1f, TRUCK_AT.y + 0.2f); r.Add(give.x, give.y);
        const float l = Length(r), gave = l / 2.9f + 0.02f;
        if (t > gave && t < gave + 0.9f)
        {
            s.p.x = give.x; s.p.z = give.y; s.yaw = -90.0f;
            Pose q; q.arm[1] = 148.0f; q.elbow[1] = 36.0f + 34.0f * sinf(a * 15.0f); q.arm[0] = 12.0f; q.lift = 0.05f * fabsf(sinf(a * 9.0f)); p = q;
            return s;
        }
        if (t >= gave) { r.n = 0; r.Add(give.x, give.y); r.Add(h.x - 0.4f, h.z + 1.8f); r.Add(h.x, h.z); t -= gave + 0.9f; home = 0.75f; v = 2.9f; }
        else v = 2.9f;
        len = Length(r);
        s.pose = Pose{};
        if (t < gave && home == 0.0f) p.arm[1] = 0.0f;
    }

    if (m.panic == CIRCLES)
    {
        // Round and round before the legs know where to go.
        const float spin = 2.7f;
        if (t < spin)
        {
            const float w = t * 4.6f, rr = 0.62f * Smooth01(t * 2.0f);
            s.p.x += rr * sinf(w); s.p.z += rr * (cosf(w) - 1.0f);
            s.yaw = w * RAD2DEG + 90.0f;
            Pose q; Run(q, t * 15.0f); ArmsUp(q, a, seed); p = q; dust = 0.3f;
            return s;
        }
        t -= spin;
    }
    if (m.panic == HIDE)
    {
        // Behind a crate, until it dawns on them what a crate is worth here.
        const Vector2 hide = {CRATE.x + 0.05f, CRATE.y + 0.62f};
        const float there = hypotf(hide.x - s.p.x, hide.y - s.p.z) / 2.4f + 0.25f, think = 2.7f;
        if (t < there) { r.n = 1; r.Add(CRATE.x - 0.7f, CRATE.y + 0.5f); r.Add(hide.x, hide.y); len = Length(r); home = 0.0f; t = std::min(t, there); }
        else if (t < there + think)
        {
            s.p.x = hide.x + 0.006f * sinf(a * 60.0f); s.p.z = hide.y; s.yaw = 180.0f;
            Pose q; Duck(q, 1.0f);
            const float peek = Smooth01((t - there - 1.5f) / 0.3f);
            q.drop *= 1.0f - 0.75f * peek; q.lean *= 1.0f - peek; q.headPitch = LerpF(q.headPitch, -8.0f, peek);
            for (int k = 0; k < 2; ++k) { q.thigh[k] *= 1.0f - 0.7f * peek; q.knee[k] *= 1.0f - 0.7f * peek; q.arm[k] = LerpF(q.arm[k], 60.0f, peek); }
            p = q;
            return s;
        }
        else { r.n = 0; r.Add(hide.x, hide.y); const Shelter &h = Home(m.way); r.Add(h.x, h.z + 1.8f); r.Add(h.x, h.z); t -= there + think; start = react + there + think; len = Length(r); }
    }

    // Everybody makes it, even if they have to run faster than they ever have.
    float pause = 0.0f, stumble = -1.0f, fallAt = len * (0.38f + 0.2f * Hash01(i * 13u + 7u)), extra = 0.0f;
    if (m.panic == TRIP) pause = 1.05f;
    if (m.panic == HAT) { pause = 0.5f; extra = 2.4f; }
    const float have = DOOR_SHUT - 0.35f - start - pause - (m.panic == CIRCLES ? 2.7f : 0.0f);
    if (m.panic != GUIDE && m.panic != TRUCK && m.panic != CHASE) v = std::max(v, (len + extra) / std::max(have, 1.5f));
    float d = v * std::max(t, 0.0f);
    bool hat = true, back = false;
    if (m.panic == TRIP && d > fallAt)
    {
        const float after = (d - fallAt) / v;
        if (after < pause) { stumble = after / pause; d = fallAt + 0.35f * std::min(after / 0.25f, 1.0f); }
        else d -= pause * v - 0.35f;
    }
    else if (m.panic == HAT)
    {
        // The hat flies off. Back for it.
        const float lost = len * 0.34f, turn = lost + 1.2f;
        if (d > lost) hat = false;
        if (d > turn) { const float b = d - turn; if (b < 1.2f) { d = turn - b; back = true; } else if (b < 1.2f + pause * v) { d = lost; stumble = -2.0f; } else { d = lost + b - 1.2f - pause * v; hat = true; } }
        if (!hat && geo::Collecting())
        {
            const Vector2 q = OnRoute(r, lost);
            const float f = ClampF((v * std::max(t, 0.0f) - lost) / v / 0.45f, 0.0f, 1.0f);
            geo::Cylinder({q.x, G + 0.02f + 0.55f * f * (1.0f - f) * 2.0f + 0.40f * (1.0f - f), q.y}, 0.035f, 0.055f, 0.034f, 9, Dress((unsigned)i).hat);
        }
    }
    if (d >= len - home) { s.seen = false; return s; }

    float yaw = s.yaw;
    const Vector2 q = OnRoute(r, d, &yaw);
    const float ax = sinf(yaw * RAD);
    s.p = {q.x + shiftX, base + Hop(q.x, q.y, ax), q.y + shiftZ};
    s.yaw = yaw + (back ? 180.0f : 0.0f);
    Pose g;
    Run(g, d * 6.6f + seed);
    if (m.panic == FLAIL || m.panic == TOILET || (m.panic == CIRCLES && d < len * 0.6f)) ArmsUp(g, a, seed);
    if (m.panic == LOOK_BACK && sinf(a * 2.1f + seed) > -0.2f) g.headYaw = 118.0f;
    if (m.panic == TOILET) g.headPitch = 6.0f;
    if (m.panic == CHASE) { g.arm[1] = 128.0f; g.elbow[1] = 30.0f + 20.0f * sinf(a * 14.0f); }
    g.hat = hat;
    dust = 0.35f;
    if (stumble >= 0.0f)
    {
        const float down = Smooth01(stumble / 0.20f) * (1.0f - Smooth01((stumble - 0.66f) / 0.34f));
        Pose f;
        f.lie = down;
        for (int k = 0; k < 2; ++k) { f.arm[k] = LerpF(20.0f, 165.0f, down); f.out[k] = 16.0f; f.elbow[k] = 24.0f; f.thigh[k] = 10.0f * sinf(a * 26.0f + k * 3.0f) * down; f.knee[k] = 26.0f + 24.0f * sinf(a * 22.0f + k * 3.0f) * down; }
        f.hat = hat;
        g = f;
        dust = stumble < 0.5f ? 1.0f - stumble : 0.0f;
    }
    else if (stumble < -1.0f) { Pose f; f.lean = 74.0f; f.drop = 0.03f; f.knee[0] = f.knee[1] = 30.0f; f.thigh[0] = f.thigh[1] = 26.0f; f.arm[1] = 70.0f; f.hat = false; g = f; }
    p = g;
    return s;
}

// The people who come out again when both are home.
Spot Party(int i, float t, bool &seen)
{
    Spot s;
    const Shelter &h = SHELTERS[i % 2];
    const float a = t - 0.8f - 0.16f * i, v = 2.1f;
    seen = a > 0.0f;
    Route r;
    r.Add(h.x, h.z + 0.9f); r.Add(h.x, h.z + 1.9f); r.Add((i % 2 ? 4.6f : -11.4f) + (i / 2 % 5) * 1.55f + 0.6f * Hash01(i * 9u), 9.0f + (i / 10) * 1.5f + 1.1f * Hash01(i * 9u + 1u));
    const float d = v * std::max(a, 0.0f), len = Length(r);
    float yaw = 0.0f;
    const Vector2 q = OnRoute(r, std::min(d, len), &yaw);
    s.p = {q.x, G + 0.02f, q.y};
    s.yaw = yaw;
    if (d < len) { Run(s.pose, d * 6.6f + i); if (i % 3 == 0) ArmsUp(s.pose, t, i * 1.1f); }
    else { s.yaw = atan2f(-q.x, -q.y) * RAD2DEG; Jump(s.pose, t * (0.8f + 0.4f * Hash01(i * 9u + 2u)), i * 0.37f); }
    return s;
}

// ------------------------------------------------------------------ things
void ShelterHouse(const Shelter &h, bool sign)
{
    At at(h.x, G, h.z);
    {
        geo::Surface skin(geo::CONCRETE_SKIN);
        geo::Cube({-1.18f, 0.44f, 0.0f}, 1.04f, 0.88f, 2.4f, CONCRETE);
        geo::Cube({1.18f, 0.44f, 0.0f}, 1.04f, 0.88f, 2.4f, CONCRETE);
        geo::Cube({0.0f, 0.44f, -0.95f}, 1.40f, 0.88f, 0.5f, CONCRETE);
        geo::Cube({0.0f, 0.94f, 0.0f}, 3.6f, 0.20f, 2.6f, {150, 147, 140, 255});
        for (int s = -1; s <= 1; s += 2)        // sloping earth at the sides
        {
            const Vector2 bank[3] = {{1.70f, 0.0f}, {2.35f, 0.0f}, {1.70f, 0.78f}};
            At turn(0, 0, 0, s > 0 ? 0.0f : 180.0f);
            geo::Prism(bank, 3, -1.2f, 1.2f, {112, 104, 82, 255});
        }
    }
    geo::Cube({0.0f, 0.44f, -0.68f}, 1.30f, 0.86f, 0.04f, {24, 25, 27, 255});
    for (int k = 0; k < 9; ++k) geo::Cube({-1.56f + k * 0.39f, 0.945f, 1.305f}, 0.195f, 0.12f, 0.012f, YELLOW_C);
    for (int s = -1; s <= 1; s += 2) geo::Cube({s * 0.69f, 0.42f, 1.21f}, 0.06f, 0.84f, 0.03f, YELLOW_C);
    geo::Cylinder({1.45f, 1.04f, 0.9f}, 0.05f, 0.05f, 0.10f, 8, DARK);
    { geo::Glowing on(0.3f); geo::Cylinder({1.45f, 1.14f, 0.9f}, 0.045f, 0.055f, 0.09f, 8, {220, 30, 24, 255}); }
    if (sign) starbase::Sign("SHELTER", {-1.60f, 0.60f, 1.205f}, 0.17f, 0.026f, 0.02f, {40, 110, 60, 255});
}

void Crate(float x, float z, float yaw, float s, Color c)
{
    At at(x, G, z, yaw);
    geo::Cube({0, s * 0.5f, 0}, s * 1.25f, s, s, c);
    for (int k = -1; k <= 1; k += 2) { geo::Cube({k * s * 0.56f, s * 0.5f, 0}, s * 0.10f, s * 1.02f, s * 1.04f, {(unsigned char)(c.r * 0.78f), (unsigned char)(c.g * 0.78f), (unsigned char)(c.b * 0.78f), 255}); }
}
void Cone(float x, float z)
{
    geo::Cube({x, G + 0.012f, z}, 0.13f, 0.02f, 0.13f, DARK);
    geo::Cylinder({x, G + 0.02f, z}, 0.010f, 0.045f, 0.17f, 8, SAFETY);
    geo::Cylinder({x, G + 0.085f, z}, 0.024f, 0.032f, 0.035f, 8, {240, 240, 236, 255});
}
void Toilet(float x, float z, Color c)
{
    At at(x, G, z);
    geo::Cube({-0.17f, 0.29f, 0}, 0.03f, 0.58f, 0.36f, c); geo::Cube({0.17f, 0.29f, 0}, 0.03f, 0.58f, 0.36f, c);
    geo::Cube({0, 0.29f, -0.17f}, 0.34f, 0.58f, 0.03f, c); geo::Cube({0, 0.60f, 0}, 0.40f, 0.05f, 0.42f, {232, 234, 236, 255});
    geo::Cube({0, 0.02f, 0}, 0.38f, 0.04f, 0.38f, DARK);
}
void ToiletDoor(float x, float z, Color c, float open)
{
    At at(x - 0.17f, G, z + 0.18f, -100.0f * open);
    geo::Cube({0.17f, 0.30f, 0}, 0.33f, 0.52f, 0.02f, {(unsigned char)(c.r * 0.85f), (unsigned char)(c.g * 0.85f), (unsigned char)(c.b * 0.85f), 255});
    geo::Cube({0.17f, 0.44f, 0.012f}, 0.07f, 0.07f, 0.006f, {238, 238, 236, 255});
}

Vector3 Beam(float t)        // middle of the steel the two carry
{
    const float a = t * 0.42f + 2.0f;
    return {-1.1f + 2.6f * sinf(a), G + 0.27f, 9.9f};
}

void WeldSpark(float x, float y, float z, float t, float seed)
{
    if (!geo::Collecting()) return;         // once a frame, together with the crew
    const float f = sinf(t * 23.0f + seed * 5.0f) + sinf(t * 37.0f + seed);
    if (f < 0.2f) return;
    render::Glow({x, y + 0.03f, z}, 0.20f, {255, 245, 220, 255}, 0.9f);
    render::Glow({x, y + 0.15f, z}, 0.75f, {120, 170, 255, 255}, 0.16f);
    for (int k = 0; k < 7; ++k)
    {
        const float u = fmodf(Hash01((unsigned)(seed * 91.0f) + k * 7u) + t * 2.3f, 1.0f), a = 6.28f * Hash01((unsigned)(seed * 57.0f) + k * 5u);
        render::Glow({x + 0.35f * u * cosf(a), std::max(y + 0.30f * u - 0.75f * u * u, G + 0.02f), z + 0.35f * u * sinf(a)}, 0.035f, {255, 190, 90, 255}, 0.9f * (1.0f - u));
    }
}

// People who work far enough away to stay: they stop and watch.
void Onlooker(float x, float y, float z, float yaw, bool weld, float len, float ax, float az, int id, const CrewScene &s, float work, float px, float pz)
{
    const float seed = id * 1.7f, t = s.time;
    Vector3 p = {x, y, z};
    Pose q;
    const float w = s.alarm < 0.0f ? t : work, a = w * 0.6f + seed;
    if (len > 0.0f) { p.x += ax * sinf(a) * len; p.z += az * sinf(a) * len; }
    const bool coarse = Vector3Distance(p, s.eye) > 34.0f;
    const float since = s.alarm - 0.5f - 3.0f * Hash01(id * 3u + 1u);
    if (since < 0.0f)
    {
        if (weld)
        {
            q.drop = 0.100f; q.lean = 24.0f; q.mask = true; q.right = TORCH; q.thigh[0] = 92.0f; q.knee[0] = 94.0f; q.thigh[1] = 4.0f; q.knee[1] = 88.0f;
            q.arm[1] = 62.0f; q.elbow[1] = 26.0f; q.arm[0] = 48.0f; q.elbow[0] = 40.0f; q.headPitch = 18.0f;
        }
        else if (len > 0.0f) { yaw = atan2f(ax * cosf(a), az * cosf(a)) * RAD2DEG; Walk(q, sinf(a) * len * 13.0f + seed, ClampF(fabsf(cosf(a)) * 1.6f, 0.0f, 1.0f)); }
        else { q.arm[0] = 40.0f; q.elbow[0] = 66.0f; q.left = CLIPBOARD; q.arm[1] = 36.0f; q.elbow[1] = 70.0f; q.headPitch = 14.0f + 16.0f * sinf(t * 0.4f + seed); }
    }
    else
    {
        yaw = LerpF(yaw, atan2f(px - p.x, pz - p.z) * RAD2DEG, Smooth01(since * 2.0f));
        const int kind = id % 4;
        q.headPitch = -8.0f - 22.0f * Smooth01((s.alarm - COUNTDOWN) / 12.0f);
        if (kind == 0) { q.arm[1] = q.arm[0] = 78.0f; q.elbow[0] = q.elbow[1] = 62.0f; q.out[0] = q.out[1] = -14.0f; q.right = PHONE_T; }         // films it
        else if (kind == 1) { q.arm[1] = 122.0f; q.elbow[1] = 112.0f; q.out[1] = 20.0f; }                                                    // hand over the eyes
        else if (kind == 2) { q.arm[0] = q.arm[1] = 18.0f; q.elbow[0] = q.elbow[1] = 100.0f; q.out[0] = q.out[1] = 22.0f; }
        else { q.arm[1] = 86.0f + 6.0f * sinf(t * 1.7f + seed); q.elbow[1] = 4.0f; }                                                         // points at it
        const float up = s.alarm - COUNTDOWN;
        const bool happy = (up > 1.5f && up < 11.0f) || (s.cheer >= 0.0f && s.cheer < 9.0f);
        if (happy && id % 3 != 1) Jump(q, t * (0.8f + 0.4f * Hash01(id * 5u)), seed * 0.21f);
        if (s.blast >= 0.0f && s.blast < 7.0f) { Pose d; Duck(d, Smooth01(s.blast * 5.0f) * (1.0f - Smooth01((s.blast - 4.0f - 2.0f * Hash01(id * 7u)) / 1.0f))); q = d; }
    }
    Person(p, yaw, q, (unsigned)id + 300u, t, coarse);
}
} // namespace

float AlarmStart(const CrewScene &s)
{
    static float start = 0.0f, last = -1.0f;
    if (s.alarm < 0.0f || last < 0.0f || s.alarm < last - 0.5f) start = s.time;
    last = s.alarm;
    return start;
}

// Low between the shelters, with the rocket behind the people who run from it.
void CrewCamera(Camera3D &camera, float alarm)
{
    const float u = ClampF((alarm - 0.9f) / 4.5f, 0.0f, 1.0f);
    camera.position = {-5.2f - 2.4f * u, G + 0.92f + 0.12f * u, 17.0f - 0.5f * u};
    camera.target = {-8.3f - 0.8f * u, G + 0.30f, 8.0f};
    camera.up = {0, 1, 0};
    camera.fovy = 56.0f;
}

void DrawCrewProps()
{
    if (!geo::Collecting()) return;
    for (int i = 0; i < 5; ++i) ShelterHouse(SHELTERS[i], true);
    // Steel on trestles, crates, drums, cable, cones.
    for (int k = 0; k < 3; ++k) geo::Beam({-8.6f, G + 0.24f, 7.55f + k * 0.12f}, {-4.9f, G + 0.24f, 7.55f + k * 0.12f}, 0.07f, 0.09f, k == 1 ? Color{136, 74, 40, 255} : STEEL_C);
    for (float x : {-8.2f, -6.7f, -5.3f}) for (int s = -1; s <= 1; s += 2) geo::Beam({x, G + 0.20f, 7.67f}, {x, G, 7.67f + s * 0.20f}, 0.03f, 0.03f, YELLOW_C);
    geo::Beam({-6.0f, G + 0.05f, 9.35f}, {-5.2f, G + 0.05f, 9.2f}, 0.14f, 0.10f, STEEL_C);
    geo::Cube({-10.95f, G + 0.16f, 9.35f}, 0.7f, 0.05f, 0.36f, WOOD);
    for (int s = -1; s <= 1; s += 2) geo::Cube({-10.95f + s * 0.28f, G + 0.07f, 9.35f}, 0.05f, 0.14f, 0.32f, DARK);
    Crate(CRATE.x, CRATE.y, 4.0f, 0.46f, WOOD); Crate(CRATE.x + 0.72f, CRATE.y - 0.1f, -12.0f, 0.34f, {120, 126, 96, 255});
    Crate(-9.4f, 10.93f, 60.0f, 0.165f, {176, 132, 82, 255});
    Crate(-3.2f, 7.3f, 8.0f, 0.36f, {176, 132, 82, 255}); Crate(-2.6f, 7.25f, -5.0f, 0.30f, {120, 126, 96, 255}); Crate(1.8f, 7.35f, 0.0f, 0.34f, WOOD); Crate(1.8f, 7.36f, 11.0f, 0.10f, {200, 60, 40, 255});
    for (int k = 0; k < 5; ++k) geo::Cylinder({9.9f + 0.24f * (k % 3), G, 10.3f + 0.24f * (k / 3)}, 0.10f, 0.10f, 0.30f, 12, k % 2 ? Color{40, 84, 150, 255} : Color{196, 60, 36, 255});
    {
        At at(-12.9f, G, 11.2f, 35.0f);          // cable drum
        geo::CylinderEx({0, 0.30f, -0.16f}, {0, 0.30f, -0.12f}, 0.30f, 0.30f, 16, WOOD); geo::CylinderEx({0, 0.30f, 0.12f}, {0, 0.30f, 0.16f}, 0.30f, 0.30f, 16, WOOD); geo::CylinderEx({0, 0.30f, -0.12f}, {0, 0.30f, 0.12f}, 0.21f, 0.21f, 14, {28, 30, 34, 255});
    }
    for (int k = 0; k < 7; ++k) Cone(-6.0f + k * 1.9f, 13.75f);
    for (int k = 0; k < 4; ++k) Cone(-13.6f, 7.0f + k * 1.2f);
    const Color wc[3] = {{40, 100, 170, 255}, {40, 100, 170, 255}, {60, 140, 90, 255}};
    for (int k = 0; k < 3; ++k) Toilet(WC.x - k * 0.52f, WC.y, wc[k]);
    // The surveyor's tripod, and the escape pole down the tower.
    for (int k = 0; k < 3; ++k) geo::CylinderEx({11.25f, G + 0.30f, 7.65f}, {11.25f + 0.14f * cosf(k * 2.1f), G, 7.65f + 0.14f * sinf(k * 2.1f)}, 0.008f, 0.008f, 5, YELLOW_C);
    geo::Cube({11.25f, G + 0.33f, 7.65f}, 0.06f, 0.06f, 0.09f, DARK);
    geo::CylinderEx({POLE_AT.x, G, POLE_AT.y}, {POLE_AT.x, tower::Floor(4) + 0.5f, POLE_AT.y}, 0.030f, 0.030f, 8, YELLOW_C);
    for (int l = 1; l <= 4; ++l) geo::Beam({POLE_AT.x, tower::Floor(l) + 0.05f, POLE_AT.y}, {1.6f, tower::Floor(l) + 0.05f, tower::Z + 1.6f}, 0.05f, 0.05f, YELLOW_C);
}

void DrawCrew(const CrewScene &s)
{
    geo::Moving moving;
    g_suits = s.planet < 2;
    if (!geo::Collecting()) return;
    const float start = AlarmStart(s), t = s.time;
    const bool alarm = s.alarm >= 0.0f, out = s.alarm > COUNTDOWN + 1.0f;
    auto dustAt = [&](Vector3 p, float k, unsigned id)
    {
        for (int n = 0; n < 3 && k > 0.05f; ++n)
        {
            const float u = fmodf(Hash01(id * 11u + n * 3u) + t * 1.9f, 1.0f);
            render::Smoke({p.x + 0.12f * (Hash01(id + n) - 0.5f), G + 0.06f + 0.16f * u, p.z + 0.12f * (Hash01(id + n + 5u) - 0.5f)}, 0.10f + 0.34f * u * (0.5f + k), {186, 170, 142, 255}, 0.34f * k * (1.0f - u), id * 7u + n);
        }
    };

    // ---- everybody near the pads
    const float near = std::min(Vector3Distance(s.eye, {0, G, 6.0f}), Vector3Distance(s.eye, {-50, G, -14.0f}));
    if (!out && near < 420.0f)
        for (int i = 0; i < MEN_N; ++i)
        {
            const Man &m = MEN[i];
            const Spot at = Work(m, i, alarm ? start : t);
            float dust = 0.0f;
            const Spot now = alarm ? Flee(m, i, s.alarm, at, dust) : at;
            if (!now.seen) continue;
            const float d = Vector3Distance(now.p, s.eye);
            Person(now.p, now.yaw, now.pose, (unsigned)i, t, d > 34.0f);
            if (dust > 0.0f && d < 90.0f) dustAt(now.p, dust, (unsigned)i);
            if (!alarm && m.job == J_WELD)
            {
                const float c = cosf(m.yaw * RAD), n = sinf(m.yaw * RAD);
                WeldSpark(now.p.x + 0.26f * n - 0.05f * c, now.p.y + 0.13f, now.p.z + 0.26f * c + 0.05f * n, t, i * 3.1f + 1.0f);
            }
        }

    // ---- what they were working with
    if (near < 200.0f)
    {
        const float a = std::max(s.alarm, 0.0f);
        Vector3 b = Beam(alarm ? start : t);
        if (alarm) b.y = std::max(G + 0.045f, b.y - 4.0f * std::max(a - 0.5f, 0.0f) * std::max(a - 0.5f, 0.0f));      // dropped where they stood
        geo::Beam({b.x - 1.0f, b.y, b.z + 0.13f}, {b.x + 1.0f, b.y, b.z + 0.13f}, 0.075f, 0.085f, {136, 74, 40, 255});
        // The trolley rolls on a little by itself.
        {
            const int i = 8;
            const Spot w = Work(MEN[i], i, alarm ? start : t);
            const float dir = w.yaw > 0.0f ? 1.0f : -1.0f, x = w.p.x + dir * (0.42f + (alarm ? 0.7f * (1.0f - expf(-a * 1.4f)) : 0.0f));
            geo::Cube({x, G + 0.12f, w.p.z}, 0.52f, 0.03f, 0.34f, SAFETY);
            for (int k = 0; k < 4; ++k) geo::CylinderEx({x + (k & 1 ? 0.2f : -0.2f), G + 0.05f, w.p.z + (k & 2 ? 0.15f : -0.17f)}, {x + (k & 1 ? 0.2f : -0.2f), G + 0.05f, w.p.z + (k & 2 ? 0.17f : -0.15f)}, 0.05f, 0.05f, 8, DARK);
            geo::Beam({x - dir * 0.26f, G + 0.12f, w.p.z}, {x - dir * 0.31f, G + 0.29f, w.p.z}, 0.26f, 0.02f, STEEL_C);
            geo::Cube({x + 0.02f, G + 0.22f, w.p.z}, 0.30f, 0.17f, 0.24f, WOOD);
        }
        // Boxes that fall when their owner runs.
        if (alarm)
        {
            const int i = 14;
            const Spot w = Work(MEN[i], i, start);
            const float f = std::max(a - 0.35f, 0.0f), dir = w.yaw > 0.0f ? 1.0f : -1.0f;
            At at(w.p.x + dir * 0.16f, std::max(G + 0.06f, G + 0.30f - 4.9f * f * f), w.p.z, 24.0f * std::min(f * 4.0f, 1.0f));
            geo::Cube({0, 0, 0}, 0.13f, 0.11f, 0.17f, {176, 132, 82, 255});
        }
        // The work platform comes down with its passenger.
        {
            At at(LIFT_AT.x, G, LIFT_AT.y, 0.0f);
            starbase::Lift(2.6f, alarm ? LerpF(4.4f, 0.55f, Smooth01((a - 0.2f) / 1.9f)) : 4.4f);
        }
        {
            const bool open = alarm && a > 1.2f && a < 5.0f;
            static float swing = 0.0f;
            swing += ClampF((open ? 1.0f : 0.0f) - swing, -0.09f, 0.09f);
            for (int k = 0; k < 3; ++k) ToiletDoor(WC.x - k * 0.52f, WC.y, k == 2 ? Color{60, 140, 90, 255} : Color{40, 100, 170, 255}, k ? 0.0f : swing);
        }
        // Shelter doors: sliding steel, shut a moment before liftoff.
        for (int i = 0; i < 3; ++i)
        {
            float shut = alarm ? Smooth01((s.alarm - DOOR_SHUT) / 0.55f) : 0.0f;
            if (s.party >= 0.0f) shut *= 1.0f - Smooth01(s.party / 0.6f);
            geo::Cube({SHELTERS[i].x - 1.30f + 1.30f * shut, G + 0.42f, SHELTERS[i].z + 1.24f}, 1.34f, 0.82f, 0.05f, {150, 40, 30, 255});
        }
    }
    {
        float x, z, yaw;
        if (TruckAt(s.alarm, x, z, yaw))
        {
            At at(x, G, z, yaw);
            starbase::Vehicle(0, {232, 233, 234, 255});
        }
        if (alarm && s.alarm > TRUCK_GOES && s.alarm < TRUCK_GOES + 9.0f)
            for (int k = 0; k < 14; ++k)        // dust, and rubber at the start
            {
                const float back = 0.12f * k + 0.05f;
                if (!TruckAt(s.alarm - back, x, z, yaw)) continue;
                const float u = back / 1.75f;
                if (s.alarm - back > TRUCK_GOES) render::Smoke({x + 0.6f * cosf(yaw * RAD), G + 0.12f + 0.4f * u, z - 0.6f * sinf(yaw * RAD)}, 0.30f + 1.1f * u, {190, 176, 150, 255}, 0.42f * (1.0f - u), (unsigned)k * 31u);
            }
    }

    // ---- red lamps on the shelters
    if (alarm && s.alarm < COUNTDOWN + 40.0f)
        for (int i = 0; i < 5; ++i)
        {
            const Vector3 p = {SHELTERS[i].x + 1.45f, G + 1.20f, SHELTERS[i].z + 0.9f};
            const float w = sinf(t * 9.0f + i), k = 0.35f + 0.65f * w * w;
            render::Lamp(p, 0.34f, {255, 48, 32, 255}, k, 2.0f);
            render::Glow(p, 2.6f, {255, 40, 28, 255}, 0.34f * k);
        }

    // ---- both are home: out of the shelters and dance
    if (s.party >= 0.0f)
        for (int i = 0; i < 24; ++i)
        {
            bool seen;
            const Spot q = Party(i, s.party, seen);
            if (seen) Person(q.p, q.yaw, q.pose, (unsigned)i, t, Vector3Distance(q.p, s.eye) > 34.0f);
        }

    // ---- the halls, the yard, the garden
    if (Vector3Distance(s.eye, {0, G, -75.0f}) > 420.0f) return;
    int n = 0;
    auto put = [&](float x, float y, float z, float yaw, bool weld, float len = 0.0f, float ax = 0.0f, float az = 0.0f) { Onlooker(x, y, z, yaw, weld, len, ax, az, n++, s, start, 0.0f, 0.0f); };
    for (int b = 0; b < 2; ++b)
        for (int i = 0; i < 5; ++i) put((b ? 10.0f : -10.0f) - 3.4f + i * 1.7f, G + 0.02f, -86.0f - (i % 2) * 2.2f, 180.0f, false, (i % 2) * 1.6f, 1, 0);
    for (int b = 0; b < 2; ++b)
        for (int k = 0; k < 4; ++k) put((b ? 10.0f : -10.0f) + (k & 1 ? 6.0f : -6.0f), G + 3.49f + k * 3.9f, -90.0f + k * 1.1f, k & 1 ? -90.0f : 90.0f, false, 2.4f, 0, 1);
    const float weld[][2] = {{-18.2f, -65.2f}, {-14.9f, -65.4f}, {-3.2f, -70.0f}, {15.2f, -60.2f}};
    for (int i = 0; i < 4; ++i)
    {
        put(weld[i][0] + 0.25f, G + 0.02f, weld[i][1] + 0.3f, 215.0f, true);
        if (s.alarm < 0.6f) WeldSpark(weld[i][0] - 0.05f, G + 0.14f, weld[i][1] + 0.05f, t, i * 3.1f + 40.0f);
    }
    for (int i = 0; i < 7; ++i) put(-9.0f + i * 5.6f, G + 0.02f, -73.5f + (i % 3) * 4.0f, 0.0f, false, 2.2f, (i % 2) ? 1.0f : 0.0f, (i % 2) ? 0.0f : 1.0f);
    for (int i = 0; i < 5; ++i) put(-72.0f + i * 4.6f, G + 0.02f, -64.4f, 0.0f, false, 1.8f, 1, 0);
    // A few visitors on the beach road, with their phones out.
    for (int i = 0; i < 9; ++i) put(-24.0f + i * 1.15f + 0.4f * Hash01(i * 3u + 40u), G + 0.05f, 36.6f + 0.7f * Hash01(i * 3u + 41u), 180.0f, false, (i % 3 == 0) ? 0.9f : 0.0f, 1, 0);
}

// ------------------------------------------------------------------ on the Moon
namespace
{
const float DOWN_FROM = 9.0f, DOWN_IN = 8.0f, OFF = DOWN_FROM + DOWN_IN, STRIDE = 0.46f, PLANTED = 37.0f;

Vector2 Towards(Vector2 a, Vector2 b, float d) { const float l = hypotf(b.x - a.x, b.y - a.y), u = l > 0.001f ? std::min(d / l, 1.0f) : 1.0f; return {a.x + (b.x - a.x) * u, a.y + (b.y - a.y) * u}; }
float Apart(Vector2 a, Vector2 b) { return hypotf(b.x - a.x, b.y - a.y); }

// In a sixth of the weight everybody hops from foot to foot.
void Lope(Pose &p, float phase, float k)
{
    const float s = sinf(phase), up = fabsf(cosf(phase));
    p.lean = 11.0f * k;
    p.thigh[0] = 8.0f + 30.0f * k * s; p.thigh[1] = 8.0f - 30.0f * k * s;
    p.knee[0] = 14.0f + 34.0f * k * std::max(0.0f, cosf(phase)); p.knee[1] = 14.0f + 34.0f * k * std::max(0.0f, -cosf(phase));
    for (int i = 0; i < 2; ++i) { p.arm[i] = 26.0f + (i ? 14.0f : -14.0f) * s * k; p.elbow[i] = 44.0f; p.out[i] = 16.0f; }
    p.lift = 0.085f * k * up;
}

struct Walker { Vector2 at; float yaw = 0.0f; Pose pose; };

// Outside, before they are called back: where somebody is and what they do. who = 0 plants the flag, 1 sets up the instruments.
Walker Outside(int who, float t)
{
    const Vector2 lift = {MOON_LIFT.x + (who ? 0.12f : -0.12f), MOON_LIFT.z + (who ? 0.10f : -0.05f)};
    const Vector2 work = who ? Vector2{MOON_GEAR.x + 0.34f, MOON_GEAR.z + 0.30f} : Vector2{MOON_FLAG.x + 0.30f, MOON_FLAG.z + 0.26f};
    Walker w;
    const float go = std::max(t - OFF - (who ? 1.6f : 0.0f), 0.0f) * STRIDE, way = Apart(lift, work), done = OFF + (who ? 1.6f : 0.0f) + way / STRIDE;
    if (go < way)
    {
        w.at = Towards(lift, work, go);
        w.yaw = atan2f(work.x - lift.x, work.y - lift.y) * RAD2DEG;
        if (go > 0.0f) Lope(w.pose, go * 7.4f, 1.0f); else { w.yaw = -30.0f + 60.0f * who; w.pose.arm[0] = 46.0f; w.pose.elbow[0] = 30.0f; }
        return w;
    }
    w.at = work;
    Pose &p = w.pose;
    const float busy = who ? done + 11.0f : PLANTED + 3.0f, free = t - busy;
    if (free < 0.0f)
    {
        w.yaw = who ? 228.0f : 229.0f;
        if (who) { p.drop = 0.085f; p.lean = 22.0f; p.thigh[0] = 80.0f; p.knee[0] = 84.0f; p.thigh[1] = 6.0f; p.knee[1] = 80.0f; p.arm[0] = 54.0f + 8.0f * sinf(t * 2.1f); p.arm[1] = 58.0f + 8.0f * sinf(t * 2.6f + 1.0f); p.elbow[0] = p.elbow[1] = 26.0f; }
        else { const float push = 6.0f * sinf(t * 3.1f); p.lean = 7.0f; p.arm[0] = 74.0f + push; p.arm[1] = 58.0f + push; p.elbow[0] = p.elbow[1] = 34.0f; p.thigh[0] = 14.0f; p.knee[0] = 16.0f; p.thigh[1] = -10.0f; p.knee[1] = 10.0f; }
        return w;
    }
    if (free < 8.0f)        // a salute, and jumping for joy
    {
        w.yaw = who ? 196.0f : 206.0f;
        if (!who && free < 4.2f) { p.arm[1] = 104.0f; p.out[1] = 34.0f; p.elbow[1] = 118.0f; }
        else
        {
            const float u = fmodf(free * 0.55f + 0.3f * who, 1.0f), h = std::max(0.0f, sinf(u * MY_PI * 1.25f));
            p.lift = 0.30f * h; p.thigh[0] = p.thigh[1] = 22.0f * (1.0f - h); p.knee[0] = p.knee[1] = 42.0f * (1.0f - h) + 14.0f * h; p.drop = 0.02f * (1.0f - h);
            for (int k = 0; k < 2; ++k) { p.arm[k] = 60.0f + 90.0f * h; p.out[k] = 24.0f; p.elbow[k] = 14.0f; }
        }
        return w;
    }
    // Then once round the place, again and again, with a stop to pick something up.
    const float loop = 30.0f, u = fmodf(free - 8.0f, loop), r = who ? 1.5f : 1.9f, turn = u < 22.0f ? Smooth01(u / 22.0f) * 2.0f * MY_PI : 0.0f, side = who ? 1.0f : -1.0f;
    const Vector2 mid = {work.x + side * r * 0.5f, work.y + r * 0.86f};
    const float a0 = atan2f(work.y - mid.y, work.x - mid.x), a = a0 + side * turn;
    w.at = {mid.x + r * cosf(a), mid.y + r * sinf(a)};
    if (u < 22.0f)
    {
        w.yaw = atan2f(-sinf(a) * side, cosf(a) * side) * RAD2DEG;
        const float pace = ClampF(sinf(u / 22.0f * MY_PI) * 2.5f, 0.0f, 1.0f);
        Lope(p, turn * r * 7.4f, pace);
    }
    else
    {
        w.yaw = 200.0f + 40.0f * who;
        const float k = Smooth01((u - 22.4f) / 1.2f) * (1.0f - Smooth01((u - 27.4f) / 1.4f));
        p.lean = 52.0f * k; p.drop = 0.05f * k; p.thigh[0] = p.thigh[1] = 40.0f * k; p.knee[0] = p.knee[1] = 62.0f * k; p.arm[1] = 58.0f * k; p.arm[0] = 24.0f * k; p.elbow[1] = 10.0f;
    }
    return w;
}
}

float MoonLiftAt(float since, float called)
{
    const float down = 1.0f - Smooth01((since - DOWN_FROM) / DOWN_IN);
    return called < 0.0f ? down : std::max(down, Smooth01((since - called - (BOARDING - 7.4f)) / 6.4f));
}

void DrawMarsPeople(int level, float since, float time, Vector3 eye)
{
    if (level < 1) return;
    g_suits = true;
    // At work around the houses. The first number: from which landing on.
    struct One { int from; Man man; };
    const One LIST[] = {
        {1, {-11.0f, -18.6f, 0, J_WALK, TO_A, SPRINT, 2.2f, 1.0f, 0.2f, 0}}, {1, {-9.4f, -20.4f, 200, J_KNEEL, TO_A, SPRINT, 0, 0, 0, 0}}, {2, {8.0f, -20.6f, 200, J_CLIP, TO_A, SPRINT, 0, 0, 0, 0}}, {2, {13.0f, -20.2f, 0, J_WALK, TO_A, SPRINT, 2.6f, 1, 0, 0}},
        {3, {24.6f, -31.6f, 210, J_HAMMER, TO_A, SPRINT, 0, 0, 0, 0}}, {4, {-28.0f, -24.4f, 190, J_WELD, TO_A, SPRINT, 0, 0, 0, 0}}, {4, {-32.0f, -23.6f, 0, J_WALK, TO_A, SPRINT, 2.4f, 1, 0, 0}}, {5, {-11.4f, -8.8f, 40, J_SIGNAL, TO_A, SPRINT, 0, 0, 0, 0}},
        {6, {2.0f, -26.6f, 0, J_WALK, TO_A, SPRINT, 2.4f, 1, 0, 0}}, {6, {-3.6f, -27.0f, 60, J_TALK, TO_A, SPRINT, 0, 0, 0, 0}}, {6, {-2.9f, -26.6f, 240, J_TALK, TO_A, SPRINT, 0, 0, 0, 0}}, {8, {-24.0f, -11.4f, 220, J_HAMMER, TO_A, SPRINT, 0, 0, 0, 0}},
        {8, {-28.8f, -10.6f, 100, J_CLIP, TO_A, SPRINT, 0, 0, 0, 0}}, {9, {29.0f, -16.2f, 0, J_WALK, TO_A, SPRINT, 2.8f, 1, 0, 0}}, {10, {2.6f, -42.6f, 0, J_WALK, TO_A, SPRINT, 2.0f, 1, 0, 0}}, {11, {-55.6f, -28.4f, 210, J_SIGNAL, TO_A, SPRINT, 0, 0, 0, 0}}, {12, {7.0f, -11.6f, 150, J_PHONE, TO_A, SPRINT, 0, 0, 0, 0}}};
    int i = 0;
    for (const One &o : LIST)
    {
        ++i;
        if (level < o.from) continue;
        const Spot s = Work(o.man, i, time);
        const float d = Vector3Distance(s.p, eye);
        if (d < 170.0f) Person(s.p, s.yaw, s.pose, 200u + i * 7u, time, d > 34.0f);
    }
    // And some of them come to see the ship: they look up, wave when it stands, and walk over to say hello.
    const int n = std::min(2 + level, 9);
    for (int k = 0; k < n; ++k)
    {
        const float seed = k * 1.7f, go = since > 14.0f ? std::min((since - 14.0f - 0.3f * k) * 0.42f, 7.6f) : 0.0f, z = -13.4f - 0.5f * (k % 3) + std::max(go, 0.0f), x = (k - 0.5f * (n - 1)) * 0.95f + 0.3f * sinf(seed * 5.0f);
        const bool walks = go > 0.0f && go < 7.6f;
        Pose p;
        if (walks) Walk(p, go * 11.0f + seed);
        else if (since >= 0.0f && since < 14.0f) { if (k % 3 == 1) Jump(p, time, seed); else ArmsUp(p, time * 0.7f, seed); }
        else if (since > 0.0f && since < 40.0f) { p.arm[1] = 150.0f + 18.0f * sinf(time * 7.0f + seed); p.out[1] = 20.0f; p.elbow[1] = 24.0f; }
        else { p.headPitch = -34.0f; p.arm[0] = 8.0f; p.arm[1] = k % 2 ? 128.0f : 6.0f; p.elbow[1] = k % 2 ? 108.0f : 8.0f; }
        const Vector3 at = {x * (1.0f + 0.06f * std::max(go, 0.0f)), G + 0.02f, z};
        const float d = Vector3Distance(at, eye);
        if (d < 170.0f) Person(at, 0.0f, p, 400u + k * 7u, time, d > 34.0f);
    }
    g_suits = false;
}

void DrawMoonCrew(Vector3 at, float since, float called, float gone, float time, Vector3 eye, bool mars)
{
    g_suits = true;
    const float lift = MoonLiftAt(since, called);
    for (int who = 0; who < 2; ++who)
    {
        if (since < DOWN_FROM - 1.0f || gone >= 0.0f) break;
        Walker w = Outside(who, called >= 0.0f ? std::min(since, called) : since);
        float y = 0.0f;
        if (since < OFF) y = lift * (HATCH_Y + 0.95f);
        if (called >= 0.0f && since > called)       // back, as fast as they can hop
        {
            const Vector2 from = w.at, to = {MOON_LIFT.x + (who ? 0.12f : -0.12f), MOON_LIFT.z + (who ? 0.10f : -0.05f)};
            const float back = BOARDING - 8.6f, way = Apart(from, to), v = std::max(way / back, STRIDE), go = (since - called) * v;
            w.at = Towards(from, to, go);
            w.yaw = go < way ? atan2f(to.x - from.x, to.y - from.y) * RAD2DEG : -40.0f + 60.0f * who;
            w.pose = Pose{};
            if (go < way) Lope(w.pose, go * 7.4f, 1.0f);
            y = lift * (HATCH_Y + 0.95f);
            if (since > called + BOARDING - 0.8f) break;
        }
        const Vector3 p = {at.x + w.at.x, at.y + y + (since < OFF || (called >= 0.0f && since > called) ? 0.05f * Smooth01(1.0f - fabsf(w.at.x - MOON_LIFT.x)) : 0.0f), at.z + w.at.y};
        const bool far = Vector3Distance(p, eye) > 34.0f;
        if (Vector3Distance(p, eye) < 160.0f) Person(p, w.yaw, w.pose, 71u + who * 6u, time, far);
    }
    g_suits = false;
    // Their footprints stay.
    const float seen = called >= 0.0f ? std::min(since, called) : since;
    if (since > OFF && Vector3Distance(at, eye) < 60.0f)
        for (int who = 0; who < 2; ++who)
        {
            Vector2 last = {MOON_LIFT.x, MOON_LIFT.z};
            const float until = std::min(seen, OFF + 78.0f);
            int n = 0;
            for (float t = OFF; t < until; t += 0.25f)
            {
                const Walker w = Outside(who, t);
                if (Apart(w.at, last) < 0.20f) continue;
                const float a = atan2f(w.at.x - last.x, w.at.y - last.y), side = (++n % 2) ? 0.045f : -0.045f;
                last = w.at;
                At step(at.x + w.at.x + side * cosf(a), at.y + 0.004f, at.z + w.at.y - side * sinf(a), a * RAD2DEG);
                geo::Cube({0, 0, 0}, 0.050f, 0.006f, 0.095f, mars ? Color{104, 62, 44, 255} : Color{74, 72, 68, 255});
            }
        }
}