// Orbit / follow camera.

#include "config.h"
#include "util.h"
#include "cockpit.h"
#include "camera.h"
#include "director.h"
#include "pad.h"
#include "raymath.h"

void ResetCamera(CameraControl &c)
{
    c.yaw = -0.62f;
    c.pitch = 0.25f;
    c.distance = 60.0f;
    c.zoom = 0.0f;
    c.lower = c.swing = 0.0f;
    c.smoothTarget = {0, 15, 0};
    c.initialized = false;
}

void UpdateCamera(Camera3D &camera, CameraControl &c, Vector3 desiredTarget,
                  float gap, float targetSpeed, float dt, bool input)
{
    const float orbitSpeed = 1.5f;
    if (input)
    {
        if (IsKeyDown(KEY_A)) c.yaw -= orbitSpeed * dt;
        if (IsKeyDown(KEY_D)) c.yaw += orbitSpeed * dt;
        if ((IsKeyDown(KEY_W) && !c.steers) || IsKeyDown(KEY_Q)) c.pitch += orbitSpeed * dt;
        if ((IsKeyDown(KEY_S) && !c.steers) || IsKeyDown(KEY_E)) c.pitch -= orbitSpeed * dt;

        if (IsMouseButtonDown(MOUSE_BUTTON_RIGHT))
        {
            Vector2 mouse = GetMouseDelta();
            c.yaw -= mouse.x * 0.005f;
            c.pitch += mouse.y * 0.005f;
        }
        // Right stick: around, and nearer or further away.
        const Vector2 stick = pad::RightStick();
        c.yaw -= stick.x * 2.0f * dt;
        c.pitch += stick.y * 1.3f * dt;
        c.zoom -= GetMouseWheelMove() * 3.0f;
    }
    c.pitch = ClampF(c.pitch, -1.15f, 1.15f);
    c.zoom = ClampF(c.zoom, -25.0f, 90.0f);

    // Far out in space there is no "up" and "down", so the speed begins and ends all at once there.
    c.speed = c.initialized ? LerpF(c.speed, ClampF(targetSpeed, -240.0f, 240.0f), SmoothAlpha(4.0f, dt)) : ClampF(targetSpeed, -240.0f, 240.0f);
    desiredTarget.y += ClampF(c.speed, -80.0f, 80.0f) * 0.012f;

    if (!c.initialized)
    {
        c.smoothTarget = desiredTarget;
        c.initialized = true;
    }
    else
    {
        float response = 24.0f + ClampF(fabsf(c.speed) * 0.08f, 0.0f, 18.0f);
        c.smoothTarget = VLerp(c.smoothTarget, desiredTarget,
                               SmoothAlpha(response * c.pace, dt));
    }

    float speedZoom = ClampF(fabsf(c.speed) * 0.045f, 0.0f, 10.0f);
    float separationZoom = ClampF(gap * 0.28f, 0.0f, 28.0f);
    float desiredDistance = ClampF(
        c.distance + c.zoom + speedZoom + separationZoom, 12.0f, 140.0f);

    const float pitch = std::min(c.pitch - c.lower + c.above, 1.35f);
    const float yaw = c.yaw + c.swing + c.round + c.drift;
    Vector3 offset = {
        desiredDistance * cosf(pitch) * sinf(yaw),
        desiredDistance * sinf(pitch),
        desiredDistance * cosf(pitch) * cosf(yaw)
    };

    camera.target = c.smoothTarget;
    camera.position = VAdd(c.smoothTarget, offset);
    camera.up = {0.0f, 1.0f, 0.0f};
    camera.fovy = ClampF(55.0f + gap * 0.02f, 55.0f, 65.0f);
    camera.projection = CAMERA_PERSPECTIVE;
}

const char *ViewName(CameraView v)
{
    const char *names[VIEW_COUNT] = {"ORBIT CAMERA", "PAD TRACKING CAMERA", "ON BOARD BIG RUZ",
                                     "ON BOARD RUZSHIP", "ENGINE CAMERA", "DIRECTOR", "TOWER CAMERA", "RUZSHIP FLAP CAMERA", "RUZSHIP ENGINE BAY", "COCKPIT"};
    return names[v];
}

int &SteerQuarter() { static int quarter = 0; return quarter; }
int WayArrow(float x, float z)
{
    const float a = SteerQuarter() * MY_PI * 0.5f, right = x * cosf(a) - z * sinf(a), closer = x * sinf(a) + z * cosf(a);
    return fabsf(right) >= fabsf(closer) ? (right < 0.0f ? -1 : 1) : (closer < 0.0f ? 2 : -2);
}
const char *WayName(float x, float z) { switch (WayArrow(x, z)) { case -1: return "LEFT"; case 1: return "RIGHT"; case 2: return "AWAY"; default: return "CLOSER"; } }

// Which shot tells the story best right now.
static CameraView Direct(const ViewSubject &s)
{
    if (!s.launched) return VIEW_ORBIT;
    if (s.hop)              // up on three engines, down on its belly
    {
        if (s.shipWet) return s.shipGone ? VIEW_ORBIT : VIEW_PAD;
        if (s.missionTime < 7.0f) return VIEW_PAD;
        if (s.shipVelocity > 2.0f) return s.missionTime < 13.0f ? VIEW_ENGINES : (fmodf(s.missionTime, 24.0f) < 8.0f ? VIEW_SHIP : VIEW_ORBIT);
        if (s.shipY < 230.0f) return VIEW_PAD;
        return s.shipPitch > 1.0f && fmodf(s.missionTime, 20.0f) < 8.0f ? VIEW_FLAP : VIEW_ORBIT;
    }
    if (s.moon)
    {
        if (!s.moonSite && s.mars && s.shipVelocity < -12.0f && s.shipHeat > 0.12f) return fmodf(s.missionTime, 24.0f) < 8.0f ? VIEW_FLAP : (fmodf(s.missionTime, 24.0f) < 15.0f ? VIEW_SHIP : VIEW_ORBIT);
        if (!s.moonSite) return (s.shipBurning && fmodf(s.missionTime, 30.0f) > 21.0f) ? VIEW_BAY : VIEW_ORBIT;
        if (s.moonStands) return s.phaseTime < 9.0f ? VIEW_PAD : VIEW_ORBIT;
        if (s.shipY < 90.0f) return VIEW_PAD;
        return s.shipY < 260.0f && s.shipVelocity < 0.0f ? VIEW_SHIP : VIEW_ORBIT;
    }
    if (!s.separated)
    {
        if (s.missionTime < 9.0f) return VIEW_PAD;
        if (s.missionTime < 15.0f) return VIEW_BOOSTER;
        if (s.missionTime < 20.0f) return VIEW_ENGINES;
        return VIEW_ORBIT;
    }
    const float since = s.missionTime - s.stagingTime;
    if (since < 14.0f) return VIEW_ORBIT;
    if (!s.boosterGone)
    {
        if (s.divert)
        {
            if (s.boosterVelocity <= 0.0f && s.boosterY < 190.0f) return VIEW_PAD;      // the beach
            return (s.boosterVelocity < 0.0f && s.boosterY < 900.0f) ? VIEW_BOOSTER : VIEW_ORBIT;
        }
        if (s.boosterVelocity <= 0.0f && s.boosterY < 16.0f) return VIEW_TOWER;
        if (s.boosterVelocity <= 0.0f && s.boosterY < 45.0f) return VIEW_PAD;
        if (s.boosterVelocity < 0.0f && s.boosterY < 900.0f) return VIEW_BOOSTER;
        return VIEW_ORBIT;
    }
    // On the way in it cuts between the two cameras on the hull.
    const CameraView hull = fmodf(s.missionTime, 16.0f) < 9.0f ? VIEW_FLAP : VIEW_SHIP;
    if (s.inOrbit)
    {
        if (s.shipVelocity < -20.0f && s.shipHeat > 0.12f) return hull;
        return (s.shipBurning && fmodf(s.missionTime, 30.0f) > 21.0f) ? VIEW_BAY : VIEW_ORBIT;
    }
    if (s.shipDivert) return s.shipY < 190.0f ? VIEW_PAD : (s.shipHeat > 0.12f ? hull : VIEW_ORBIT);
    if (s.shipVelocity <= 0.0f && s.shipY < 32.0f) return VIEW_TOWER;
    if (s.shipVelocity < 0.0f && s.shipY < 170.0f) return VIEW_PAD;
    if (s.shipVelocity < 0.0f && s.shipHeat > 0.12f) return hull;
    return VIEW_ORBIT;
}

CameraView ApplyView(Camera3D &camera, CameraView view, const ViewSubject &s, float time)
{
    if (view == VIEW_DIRECTOR)
    {
        // Trips to other worlds and round the planet have their own rules; so has a landing at sea.
        const bool away = s.moon || (s.separated && s.boosterGone && s.inOrbit && !(s.shipVelocity < -8.0f && (s.shipHeat > 0.10f || s.shipY < 2500.0f))) ||
                          (s.separated && ((s.divert && !s.boosterGone) || (s.shipDivert && s.boosterGone)));
        if (!s.live) view = VIEW_ORBIT;
        else if (away) view = Direct(s);
        else
        {
            view = director::Shoot(camera, s, s.step, time);
            if (view == VIEW_DIRECTOR) return view;
        }
    }

    // Mount a camera on a vehicle: 'at' and 'look' are in its own frame
    // (y up along the hull, origin at the base).
    auto mount = [&](float x, float y, float rot, float height, Vector3 at, Vector3 look, Vector3 up, float fov, float roll = 0.0f)
    {
        auto spin = [&](Vector3 p) { return Vector3{p.x * cosf(roll) + p.z * sinf(roll), p.y, -p.x * sinf(roll) + p.z * cosf(roll)}; };
        at = spin(at); look = spin(look); up = spin(up);
        const float cy = height * 0.5f;
        auto place = [&](Vector3 p) { p = RotatePoint(p, cy, rot); return Vector3{x + p.x, y + p.y, p.z}; };
        auto turn = [&](Vector3 d) { return RotatePoint(d, 0.0f, rot); };
        camera.position = place(at);
        camera.target = VAdd(camera.position, turn(look));
        camera.up = turn(up);
        camera.fovy = fov;
    };
    auto with = [&](const ShipPlace &way)       // cameras on a hull are set up in the plane of its flight
    {
        camera.position = way.At(camera.position); camera.target = way.At(camera.target); camera.up = way.Aim(camera.up);
    };
    auto withShip = [&]() { with(s.way); };

    switch (view)
    {
        case VIEW_PAD:
        {
            if (s.moon)
            {
                if (!s.moonSite) return VIEW_ORBIT;
                camera.position = {s.moonX - 20.0f, s.moonY, 22.0f};
                camera.target = s.focus;
                camera.target.y += 1.0f - 3.0f * ClampF(1.0f - (s.focus.y - 8.0f) / 40.0f, 0.0f, 1.0f);
                camera.up = {0, 1, 0};
                camera.fovy = ClampF(2.0f * atanf(15.0f / Vector3Distance(s.focus, camera.position)) * RAD2DEG, 4.0f, 60.0f);
                return view;
            }
            if (s.focus.y > 1000.0f) return VIEW_ORBIT;       // out of sight from the ground
            if (s.hop && s.onShip)      // from the grass next to the circle
            {
                camera.position = {35.0f, GROUND_Y + 1.5f, 27.0f};
                camera.target = s.focus;
                camera.target.y -= 4.0f * ClampF(1.0f - (s.focus.y - 8.0f) / 50.0f, 0.0f, 1.0f);
                camera.up = {0, 1, 0};
                camera.fovy = ClampF(2.0f * atanf(16.0f / Vector3Distance(s.focus, camera.position)) * RAD2DEG, 3.5f, 60.0f);
                return view;
            }
            camera.position = {-58.0f, 5.0f, 66.0f};
            camera.target = s.focus;
            const bool ship = s.shipDivert && s.onShip && (!s.shipGone || s.shipWet);
            if ((ship || (s.divert && !s.onShip && (!s.boosterGone || s.wet))) && s.focus.x > 105.0f && s.focus.y < 700.0f)
            {
                // From the beach, across the surf. Far from the pad: from a boat.
                const float x = s.focus.x > 600.0f ? s.focus.x - 120.0f : 70.0f;
                camera.position = {x, 1.6f, 62.0f};
                camera.up = {0, 1, 0};
                const float d = sqrtf((s.focus.x - x) * (s.focus.x - x) + (s.focus.y - 1.6f) * (s.focus.y - 1.6f) + 62.0f * 62.0f);
                camera.target.y = std::max(s.focus.y - 1.5f, 3.0f);
                camera.fovy = ClampF(2.0f * atanf(19.0f / d) * RAD2DEG, 3.5f, 60.0f);
                return view;
            }
            camera.target.y -= 5.0f * ClampF(1.0f - (s.focus.y - 15.0f) / 60.0f, 0.0f, 1.0f);   // keep the pad above the readouts
            camera.up = {0, 1, 0};
            const float dx = s.focus.x + 58.0f, dy = s.focus.y - 5.0f, dz = s.focus.z - 66.0f;
            const float dist = sqrtf(dx * dx + dy * dy + dz * dz);
            camera.fovy = ClampF(2.0f * atanf(29.0f / dist) * RAD2DEG, 3.5f, 60.0f);
            return view;
        }
        case VIEW_TOWER:
        {
            if (s.moon)         // from the other side, up on a mast
            {
                if (!s.moonSite) return VIEW_ORBIT;
                camera.position = {s.moonX + 24.0f, s.moonY + 7.0f, 21.0f};
                camera.target = s.focus;
                camera.up = {0, 1, 0};
                camera.fovy = ClampF(2.0f * atanf(17.0f / Vector3Distance(s.focus, camera.position)) * RAD2DEG, 5.0f, 58.0f);
                return view;
            }
            // Off the front right of the tower, looking down on the arms. Follows the vehicle a
            // little, so both catches stay in frame.
            if (s.focus.y > 260.0f && !s.hop) return VIEW_ORBIT;
            camera.position = {15.0f, 34.0f, 15.0f};
            camera.target = {0.0f, ClampF(12.0f + s.focus.y * 0.5f, 19.0f, 60.0f), -2.0f};
            if (s.onShip && s.separated && !s.shipDivert) { camera.position = VAdd(camera.position, s.pad); camera.target = VAdd(camera.target, s.pad); }
            camera.up = {0, 1, 0};
            camera.fovy = 58.0f;
            // Higher up than the arms can be in the same picture: it looks up at what is coming, closer and closer in the further that is.
            if (s.focus.y > 24.0f)
            {
                const float t = Smooth01((s.focus.y - 24.0f) / 26.0f), far = Vector3Distance(s.focus, camera.position);
                camera.target = {LerpF(camera.target.x, s.focus.x, t), LerpF(camera.target.y, s.focus.y, t), LerpF(camera.target.z, s.focus.z, t)};
                camera.fovy = LerpF(58.0f, ClampF(2.0f * atanf(((s.separated ? 14.0f : 26.0f) + 0.06f * far) / far) * RAD2DEG, 9.0f, 58.0f), t);
            }
            if ((s.divert && !s.onShip && !s.boosterGone) || (s.shipDivert && s.onShip && !s.shipGone))      // turned out to sea
            {
                camera.position = {6.0f, 40.0f, 9.0f};
                camera.target = s.focus;
                camera.fovy = 17.0f;
            }
            return view;
        }
        case VIEW_BOOSTER:
            if (s.boosterGone || s.wet) return VIEW_ORBIT;
            mount(s.boosterX, s.boosterY, s.boosterRotation, BOOSTER_HEIGHT,
                  {-1.75f, 17.7f, 2.75f}, {0.24f, -1.0f, -0.36f}, {0.55f, 0.0f, -0.83f}, 80.0f);      // above two of the grid fins
            with(s.low);
            return view;
        case VIEW_SHIP:
            if (s.shipGone || s.shipWet) return VIEW_ORBIT;
            mount(s.way.from, s.shipY, s.shipPitch, SHIP_HEIGHT,
                  {-1.55f, 11.9f, 1.75f}, {0.20f, -1.0f, 0.02f}, {0.80f, 0.0f, -0.60f}, 74.0f, s.shipRoll);      // the nose flap close by, the tail flap below it
            withShip();
            return view;
        case VIEW_FLAP:         // the tail flap, from the steel side
            if (s.shipGone || s.shipWet) return VIEW_ORBIT;
            mount(s.way.from, s.shipY, s.shipPitch, SHIP_HEIGHT,
                  {-1.65f, 5.0f, 1.75f}, {0.36f, -1.0f, -0.06f}, {0.90f, 0.0f, -0.44f}, 72.0f, s.shipRoll);
            withShip();
            return view;
        case VIEW_BAY:          // inside the skirt, looking at the bells
            if (s.shipGone || s.shipWet || !s.separated) return VIEW_ORBIT;
            mount(s.way.from, s.shipY, s.shipPitch, SHIP_HEIGHT,
                  {0.17f, 0.30f, 0.97f}, {-0.15f, -0.62f, -1.0f}, {0.0f, 1.0f, 0.0f}, 88.0f, s.shipRoll);
            withShip();
            return view;
        case VIEW_COCKPIT:
            if (s.shipGone) return VIEW_ORBIT;
            cockpit::Eyes(camera, s.way.from, s.shipY, s.shipPitch, s.shipBank);
            withShip();
            return view;
        case VIEW_ENGINES:
        {
            const bool ship = s.separated && s.onShip;
            if (ship ? s.shipGone : (s.boosterGone || s.wet)) return VIEW_ORBIT;
            const float a = 0.6f + time * 0.05f;
            const float x = ship ? s.way.from : s.boosterX, y = ship ? s.shipY : s.boosterY;
            const Vector3 look = {-9.0f * sinf(a), 6.0f, -9.0f * cosf(a)};
            mount(x, y, ship ? s.shipPitch : s.boosterRotation, ship ? SHIP_HEIGHT : BOOSTER_HEIGHT,
                  {9.0f * sinf(a), -5.0f, 9.0f * cosf(a)}, look, {0, 1, 0}, 55.0f);
            if (camera.position.y < 1.6f)
            {
                camera.position.y = 1.6f;
                camera.target = {x, y + 1.5f, 0.0f};
            }
            with(ship ? s.way : s.low);
            return view;
        }
        default: return VIEW_ORBIT;
    }
}
