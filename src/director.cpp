// The live director: which camera is on air, and how its operator holds it.

#include "director.h"
#include "util.h"
#include "raymath.h"

namespace
{
enum Shot
{
    NONE,
    STACK, ENGINES, LIFTOFF, LENS, HULL_DOWN, SIDE, BELLS,          // the way up
    STAGING, LOOK_BACK, CHASE, FINS, COMING, HOME, GRAB,            // the booster
    PLASMA, FLAP, HULL, BELLY, SHIP_COMING, SHIP_HOME, SHIP_GRAB,   // the ship
    SWOOSH, OUTSIDE,                                                // round over the sea
    ABOVE,                                                          // the static fire, from a drone
    SHOTS
};
const char *NAMES[SHOTS] = {"DIRECTOR", "PAD CAMERA", "LAUNCH MOUNT CAMERA", "BEACH CAMERA", "TRACKING CAMERA", "ON BOARD BIG RUZ", "CHASE CAMERA", "ENGINE CAMERA",
                            "CHASE CAMERA", "ON BOARD RUZSHIP", "CHASE CAMERA", "ON BOARD BIG RUZ", "TRACKING CAMERA", "FIELD CAMERA", "TOWER BASE CAMERA",
                            "CHASE CAMERA", "RUZSHIP FLAP CAMERA", "ON BOARD RUZSHIP", "CHASE CAMERA", "TRACKING CAMERA", "FIELD CAMERA", "TOWER BASE CAMERA", "CHASE CAMERA", "CHASE CAMERA", "DRONE CAMERA"};

struct State
{
    Shot shot = NONE;
    float t = 0.0f;             // since the cut
    int cuts = 0;
    float boosterHold = 0.0f, shipHold = 0.0f;      // how long a catch has been in the picture
    float fall = 0.0f;          // since the air began to glow round the ship
    float last = -1.0f;         // mission time of the last picture
} st;

const float HOLD = 4.0f;        // seconds the picture stays on a catch

Shot WantBooster(const ViewSubject &s, float since)
{
    if (since < 4.6f && s.shipY - s.boosterY < 50.0f) return STAGING;
    if (since < 8.4f && !s.shipGone) return LOOK_BACK;
    if (s.boosterVelocity > -4.0f && s.boosterY > 300.0f) return CHASE;
    const float y = s.boosterY;
    if (y > 330.0f) return fmodf(since, 17.0f) < 9.0f ? FINS : CHASE;
    if (y > 62.0f) return COMING;
    return y > 19.0f ? HOME : GRAB;
}

Shot WantShip(const ViewSubject &s)
{
    const float y = s.shipY;
    if (s.shipVelocity > -8.0f && y > 300.0f) return NONE;
    const float k = fmodf(st.fall, 24.0f);
    if (s.shipHeat > 0.10f) return k < 8.0f ? PLASMA : (k < 14.0f ? FLAP : (k < 19.0f ? PLASMA : HULL));
    if (y > 2500.0f) return NONE;
    if (s.swoop && y > 125.0f && y < 1050.0f)
    {
        const float left = -s.way.from / SwoopLength(1.0f);          // past the tower, round, and straight back in
        if (left > 1.60f) return BELLY;
        return left < 0.88f && left > 0.62f ? OUTSIDE : SWOOSH;
    }
    // Now it falls like a skydiver, for almost a minute.
    if (y > 235.0f) return k < 6.0f ? FLAP : (k < 15.0f ? BELLY : (k < 19.0f ? HULL : BELLY));
    if (y > 78.0f) return SHIP_COMING;
    return y > 27.0f ? SHIP_HOME : SHIP_GRAB;
}

Shot Want(const ViewSubject &s)
{
    if (s.fire > 0.0f)          // the static fire: round the pad while it burns
    {
        if (s.fired) return st.shot;
        return s.fire < 3.8f ? ENGINES : s.fire < 7.0f ? ABOVE : s.fire < 9.6f ? LENS : s.fire < 12.2f ? ENGINES : LIFTOFF;
    }
    if (!s.launched)
    {
        if (!s.counting || s.countdown > 4.6f) return NONE;     // the people on the ground come first
        return s.countdown > 3.0f ? STACK : ENGINES;
    }
    if (!s.separated)
    {
        if (s.missionTime < 0.9f) return ENGINES;
        if (s.boosterY < 48.0f) return LIFTOFF;
        if (s.boosterY < 190.0f) return LENS;
        if (s.stagingIn < 1.6f) return STAGING;
        if (s.missionTime < 14.5f) return HULL_DOWN;
        if (s.missionTime < 20.0f) return SIDE;
        if (s.missionTime < 24.0f) return BELLS;
        return s.boosterY < 1300.0f && s.missionTime < 30.0f ? LENS : SIDE;
    }
    if (s.boosterCaught && st.boosterHold < HOLD && st.shot >= COMING) return GRAB;
    if (!s.boosterGone && !s.divert && !s.followShip) return WantBooster(s, s.missionTime - s.stagingTime);
    if (s.shipCaught && st.shipHold < HOLD + 1.5f && st.shot >= SHIP_COMING) return SHIP_GRAB;
    if (s.shipGone || s.shipCaught || s.shipDivert) return NONE;
    return WantShip(s);
}

// Around a vehicle, moving with it.
Vector3 Round(Vector3 at, float yaw, float up, float dist)
{
    return {at.x + dist * cosf(up) * sinf(yaw), at.y + dist * sinf(up), at.z + dist * cosf(up) * cosf(yaw)};
}

// Aims at something of this size. The operator needs a moment to find it after a cut, and the hand is never still.
void Aim(Camera3D &c, Vector3 at, float size, float least, float most, float hand, float time, float lift = 0.15f)
{
    const Vector3 way = Vector3Subtract(at, c.position);
    const float dist = std::max(Vector3Length(way), 1.0f);
    c.fovy = ClampF(2.0f * atanf(size / dist) * RAD2DEG, least, most);
    const float half = dist * tanf(c.fovy * 0.5f * DEG2RAD);
    const Vector3 ahead = Vector3Scale(way, 1.0f / dist), side = Vector3Normalize(Vector3CrossProduct(ahead, {0, 1, 0})), up = Vector3CrossProduct(side, ahead);
    const float find = 0.16f * hand * expf(-2.4f * st.t) * cosf(4.6f * st.t), sg = (st.cuts & 1) ? 1.0f : -1.0f;
    const float x = 0.020f * hand * (sinf(time * 0.83f) + 0.6f * sinf(time * 1.91f + 1.0f) + 0.25f * sinf(time * 5.3f + 2.0f)) + 0.7f * sg * find;
    const float y = 0.022f * hand * (sinf(time * 0.71f + 2.0f) + 0.6f * sinf(time * 2.13f) + 0.25f * sinf(time * 6.1f)) - find - lift;      // lift: above the readouts
    c.target = Vector3Add(at, Vector3Add(Vector3Scale(side, x * half), Vector3Scale(up, y * half)));
    c.up = {0, 1, 0};
}

// The tower and what is coming down to it in one picture. It comes in fast: the picture has to keep up with it.
void Both(Camera3D &c, Vector3 at, float room, float tower, float time, Vector3 pad = {0, 0, 0})
{
    const float high = std::max(at.y + room, tower), low = LerpF(-5.0f, 0.42f * at.y, ClampF((at.y - 25.0f) / 45.0f, 0.0f, 1.0f));
    Aim(c, {pad.x + 0.55f * (at.x - pad.x), 0.5f * (high + low), pad.z}, 0.56f * (high - low), 16.0f, 66.0f, 0.9f, time, 0.12f);
}
} // namespace

namespace director
{
void Reset() { st = State{}; }
const char *ShotName() { return NAMES[st.shot]; }
bool Standing() { return st.shot == STACK || st.shot == ENGINES || st.shot == LIFTOFF || st.shot == LENS || st.shot == COMING || st.shot == HOME || st.shot == GRAB || st.shot == SHIP_COMING || st.shot == SHIP_HOME || st.shot == SHIP_GRAB; }
bool Close() { return st.shot == STACK || st.shot == ENGINES || st.shot == GRAB || st.shot == SHIP_GRAB; }
bool Long() { return st.shot == LENS || st.shot == COMING || st.shot == SHIP_COMING; }

CameraView Shoot(Camera3D &c, const ViewSubject &s, float dt, float time)
{
    if (s.missionTime < st.last - 0.5f) Reset();        // a new flight, or the replay went back
    st.last = s.missionTime;
    st.t += dt;
    if (s.boosterCaught) st.boosterHold += dt;
    if (s.shipCaught) st.shipHold += dt;
    if (s.shipHeat > 0.10f || st.fall > 0.0f) st.fall += dt;

    const Shot want = Want(s);
    // No nervous cutting: a shot stays on air for a moment, unless it is a big one that must not be missed.
    const bool now = st.shot == NONE || want == NONE || want == ENGINES || want == GRAB || want == SHIP_GRAB || want == STAGING;
    if (want != st.shot && (now || st.t > 1.9f)) { st.shot = want; st.t = 0.0f; ++st.cuts; }

    const float t = st.t, sg = (st.cuts & 1) ? 1.0f : -1.0f;
    const float stackY = s.boosterY + (SHIP_HEIGHT + BOOSTER_HEIGHT) * 0.5f;
    const Vector3 stack = {s.boosterX, stackY, s.low.z}, booster = {s.boosterX, s.boosterY + BOOSTER_HEIGHT * 0.5f, s.low.z}, ship = {s.shipX, s.shipY + SHIP_HEIGHT * 0.5f, s.shipZ};
    c.projection = CAMERA_PERSPECTIVE;

    switch (st.shot)
    {
        case STACK:             // low at the edge of the apron, looking up at all of it
            c.position = {-24.0f + 0.9f * t, GROUND_Y + 1.1f, 25.0f - 0.6f * t};
            Aim(c, {0.0f, 13.5f, 0.0f}, 21.0f, 30.0f, 68.0f, 0.5f, time);
            break;
        case ENGINES:           // next to the mount, until the steam swallows it
            c.position = {8.6f, 1.2f, 11.0f};
            Aim(c, {0.0f, 1.9f + std::max(s.boosterY, 0.0f) * 0.75f, 0.0f}, 5.4f, 20.0f, 56.0f, 0.6f, time, s.fire > -99.0f ? 0.40f : 0.10f);       // above the gauge
            break;
        case ABOVE:
            c.position = {-46.0f + 1.6f * t, 40.0f - 0.8f * t, 52.0f};
            Aim(c, {0.0f, 9.0f, 0.0f}, 27.0f, 30.0f, 60.0f, 0.6f, time, 0.22f);
            break;
        case LIFTOFF:           // from the grass, far enough away to see how big it is
            c.position = {-34.0f, GROUND_Y + 0.9f, 80.0f};
            Aim(c, {s.boosterX * 0.8f, 12.0f + std::max(s.boosterY - 3.0f, 0.0f) * 0.92f, 0.0f}, 24.0f, 18.0f, 40.0f, 0.8f, time);
            break;
        case LENS:              // a long lens on a tripod: the picture gets flatter the higher it climbs
            c.position = {-58.0f, 5.0f, 66.0f};
            Aim(c, {stack.x, stack.y - 6.0f, stack.z}, 27.0f, 2.6f, 50.0f, 1.0f, time, 0.05f);
            break;
        case SIDE:
            c.position = Round(stack, sg * (0.70f - 0.05f * t), -0.10f + 0.03f * t, 50.0f - 0.8f * t);
            Aim(c, stack, 24.0f, 30.0f, 60.0f, 0.4f, time);
            break;
        case STAGING:
        {
            const Vector3 mid = s.separated ? Vector3Scale(Vector3Add(booster, ship), 0.5f) : stack;
            const float apart = s.separated ? Vector3Distance(booster, ship) : 14.5f, d = 38.0f + 0.95f * std::max(apart - 14.5f, 0.0f);
            c.position = Round(mid, 0.55f - 0.05f * t, -0.12f, d);
            Aim(c, mid, 0.50f * d, 40.0f, 58.0f, 0.5f, time);
            break;
        }
        case CHASE:             // slowly round the booster, from a little behind
            c.position = Round(booster, sg * (0.95f - 0.07f * t), 0.10f - 0.02f * t, 36.0f - std::min(0.7f * t, 8.0f));
            Aim(c, booster, 16.5f, 30.0f, 60.0f, 0.4f, time);
            break;
        case COMING:            // out of the clouds, leaning, from the right
            c.position = {-44.0f, GROUND_Y + 1.4f, 62.0f};
            Aim(c, booster, 15.0f + 0.035f * s.boosterY, 3.2f, 46.0f, 1.1f, time, 0.05f);
            break;
        case HOME:              // the tower and what is coming down to it in one picture
        {
            c.position = {-42.0f, GROUND_Y + 1.0f, 60.0f};
            Both(c, booster, 14.0f, 40.0f, time);
            break;
        }
        case GRAB:              // at the foot of the tower, straight up at the arms
            c.position = {-12.5f + 0.25f * t, 0.4f, 17.5f};
            Aim(c, {0.6f * booster.x, ClampF(booster.y + 1.0f, 12.0f, 40.0f), 0.0f}, 12.5f, 40.0f, 66.0f, 0.7f, time);
            break;
        case PLASMA:            // from below, at the glowing side
            c.position = Round(ship, -0.55f + 0.06f * t, -0.20f, 25.0f - 0.35f * std::min(t, 12.0f));
            Aim(c, ship, 11.0f, 30.0f, 60.0f, 0.6f, time);
            break;
        case BELLY:             // falling next to it
            c.position = Round(ship, sg * 0.55f + 0.05f * t, -0.34f, 27.0f);
            Aim(c, ship, 11.5f, 30.0f, 60.0f, 0.6f, time);
            break;
        case SWOOSH:            // behind it, over its shoulder: the coast and the tower come round into the picture
        {
            const float high = Smooth01((s.way.heading - 1.7f) / 1.3f);     // coming straight in it looks down on where it is going
            const Vector3 back = s.way.Turn({-25.0f + 12.0f * high, 0.0f, -9.0f + 5.0f * high});
            c.position = {ship.x + back.x, ship.y + 8.5f + 15.0f * high, ship.z + back.z};
            Aim(c, ship, 15.0f, 30.0f, 62.0f, 0.5f, time, -0.12f);
            break;
        }
        case OUTSIDE:           // from the outside of the turn, at the belly
        {
            const Vector3 at = s.way.Turn({7.0f - 1.6f * t, 0.0f, -23.0f});
            c.position = {ship.x + at.x, ship.y + 1.5f, ship.z + at.z};
            Aim(c, ship, 12.0f, 30.0f, 60.0f, 0.6f, time);
            break;
        }
        case SHIP_COMING:
            c.position = {-44.0f, GROUND_Y + 1.4f, 62.0f};
            Aim(c, ship, 13.0f + 0.035f * s.shipY, 3.2f, 46.0f, 1.1f, time, 0.05f);
            break;
        case SHIP_HOME:         // the flip, with the tower next to it
        {
            c.position = {-40.0f + 0.62f * s.pad.x, GROUND_Y + 1.0f, 61.0f + 0.62f * s.pad.z};
            Both(c, ship, 12.0f, 46.0f, time, s.pad);
            break;
        }
        case SHIP_GRAB:
            c.position = {s.pad.x + 13.5f - 0.25f * t, 3.0f, s.pad.z + 19.0f};
            Aim(c, {s.pad.x + 0.6f * (ship.x - s.pad.x), ClampF(ship.y, 16.0f, 48.0f), s.pad.z}, 13.0f, 36.0f, 66.0f, 0.7f, time);
            break;
        case HULL_DOWN: case FINS: return VIEW_BOOSTER;
        case BELLS: return VIEW_ENGINES;
        case LOOK_BACK: case HULL: return VIEW_SHIP;
        case FLAP: return VIEW_FLAP;
        default: return VIEW_ORBIT;
    }
    c.position.y = std::max(c.position.y, GROUND_Y + 0.6f);
    return VIEW_DIRECTOR;
}
}
