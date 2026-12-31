// Who is where on a working day at Starbase (see site_ops.h).

#include "site_ops.h"
#include "site.h"
#include "util.h"

namespace
{
using namespace ops;

const float G = GROUND_Y;

// ------------------------------------------------------------------ roads
struct Road { std::vector<Vector2> p; std::vector<float> s; };

// Straight pieces with round corners: x, z and the radius of the turn there.
Road Pave(const std::vector<Vector3> &c)
{
    Road r;
    auto add = [&](Vector2 q)
    {
        const float d = r.p.empty() ? 0.0f : hypotf(q.x - r.p.back().x, q.y - r.p.back().y);
        if (!r.p.empty() && d < 0.02f) return;
        r.s.push_back(r.p.empty() ? 0.0f : r.s.back() + d);
        r.p.push_back(q);
    };
    for (size_t i = 0; i < c.size(); ++i)
    {
        const Vector2 at = {c[i].x, c[i].y};
        if (i == 0 || i + 1 == c.size() || c[i].z <= 0.0f) { add(at); continue; }
        const Vector2 a = {c[i - 1].x - at.x, c[i - 1].y - at.y}, b = {c[i + 1].x - at.x, c[i + 1].y - at.y};
        const float la = hypotf(a.x, a.y), lb = hypotf(b.x, b.y);
        const Vector2 u = {a.x / la, a.y / la}, v = {b.x / lb, b.y / lb};
        const float turn = acosf(ClampF(u.x * v.x + u.y * v.y, -1.0f, 1.0f));       // between the two arms
        const float back = std::min({c[i].z / tanf(0.5f * turn), 0.49f * la, 0.49f * lb});
        const Vector2 p0 = {at.x + u.x * back, at.y + u.y * back}, p1 = {at.x + v.x * back, at.y + v.y * back};
        for (int k = 0; k <= 12; ++k)       // a parabola is as good as an arc here
        {
            const float t = k / 12.0f, q = 1.0f - t;
            add({q * q * p0.x + 2.0f * q * t * at.x + t * t * p1.x, q * q * p0.y + 2.0f * q * t * at.y + t * t * p1.y});
        }
    }
    return r;
}
Vector2 Along(const Road &r, float s)
{
    s = ClampF(s, 0.0f, r.s.back());
    const size_t i = std::min((size_t)(std::upper_bound(r.s.begin(), r.s.end(), s) - r.s.begin()), r.s.size() - 1);
    const float k = (s - r.s[i - 1]) / std::max(r.s[i] - r.s[i - 1], 1e-4f);
    return {LerpF(r.p[i - 1].x, r.p[i].x, k), LerpF(r.p[i - 1].y, r.p[i].y, k)};
}
Pose PoseOn(const Road &r, float s, float axle)     // axle = half the distance between front and rear wheels
{
    const Vector2 a = Along(r, s), f = Along(r, s + axle), b = Along(r, s - axle);
    return {{a.x, G, a.y}, atan2f(-(f.y - b.y), f.x - b.x) * RAD2DEG};
}

// Where the arms take the ship: swung round to the side, further out than over the mount.
const float SWING = 42.0f * DEG2RAD, REACH = 7.0f, REACH_ON = 4.7f;
const Vector2 HINGE = {site::PAD1_X, site::PAD1_Z + tower::HINGE_Z};
Vector2 Reached(float swing, float reach) { return {HINGE.x - reach * sinf(swing), HINGE.y + reach * cosf(swing)}; }

const Road &Rollout()
{
    static const Road r = []() { const Vector2 at = Reached(SWING, REACH); return Pave({{8.2f, -90.0f, 0}, {8.2f, -79.0f, 5.0f}, {-0.6f, -64.0f, 6.0f}, {-0.6f, site::CROSS_Z, 6.0f}, {at.x, site::CROSS_Z, 6.0f}, {at.x, at.y, 0}}); }();
    return r;
}
// In from the north, once along the tanks, and out again past the road to pad 2.
const float FARM_X = -37.0f;
const Road &Errand()        // the forklift, from the factory to the yard
{
    static const Road r = Pave({{-38.6f, -83.4f, 0}, {-38.6f, -77.9f, 1.6f}, {-19.4f, -77.9f, 1.6f}, {-17.6f, -73.6f, 0}});
    return r;
}
const Road &Haul()
{
    static const Road r = Pave({{site::HIGHWAY_X + 0.8f, -146.0f, 0}, {site::HIGHWAY_X + 0.8f, site::CROSS_Z - 0.8f, 3.0f}, {-61.8f, site::CROSS_Z - 0.8f, 2.6f}, {-61.8f, -40.0f, 2.6f}, {-2.8f, -40.0f, 2.4f}, {-2.8f, site::CROSS_Z + 0.8f, 2.4f},
                                {site::HIGHWAY_X - 0.8f, site::CROSS_Z + 0.8f, 3.0f}, {site::HIGHWAY_X - 0.8f, -146.0f, 0}});
    return r;
}
float Total(const Road &r) { return r.s.back(); }
float FarmStop()        // where on that road it unloads
{
    static const float s = []() { const Road &r = Haul(); for (float q = 130.0f; q < 260.0f; q += 0.05f) { const Vector2 p = Along(r, q); if (p.y > -40.2f && p.x >= FARM_X) return q; } return 170.0f; }();
    return s;
}

// ------------------------------------------------------------------ the state
Day day;
float stepT = 0.0f, driven = 0.0f, rush = 0.0f, carriage = 23.5f, swing = 0.0f, reach = REACH, grip[2] = {0.55f, 0.55f};      // grip: angle each arm stands off from the middle line
float craneT = 0.0f, craneRush = 0.0f, truckS = 0.0f, truckWait = 12.0f, unload = 0.0f, truckV = 0.0f, testT = 0.0f, doorWish[2] = {1.0f, 0.0f};
int craneStep = 0, craneFrom = 0;
bool ready = false;

const float TOP_SPEED = 1.75f, PULL = 0.45f, IDLE_CARRIAGE = 23.5f, IDLE_GRIP = 0.55f;
const float ON_MOVER = G + 1.0f, ON_BOOSTER = site::PAD1_DECK + BOOSTER_HEIGHT, CLEAR = 1.6f, DOWN_AT = 18.0f;       // DOWN_AT: this long the tanks run empty before the arms come down for the ship
const float SHIP_TURN = -132.0f;        // of the ship on its transporter: after the swing its heat shield looks away from the tower, and the flaps lie over the arms

// How far an arm must stand off so that its bumper touches the hull (the same sum as ArmInner in config.h).
float Closed(float sw, float d) { return asinf(ClampF((1.65f - 2.0f * cosf(sw)) / d, -0.3f, 0.3f)); }

bool OnRoadNow() { return day.step == DRIVE_OUT || day.step == DRIVE_BACK || day.step == INSPECT; }
float Took(Step s)      // seconds; the drives take as long as they take
{
    switch (s)
    {
        case INSIDE: return 22.0f; case DOOR_UP: return 7.0f; case INSPECT: return 40.0f; case ARMS_DOWN: return 14.0f; case GRIP: return 3.0f; case LIFT: return 16.0f;
        case SWING_IN: return 10.0f; case SET_DOWN: return 4.0f; case LET_GO: return 5.0f; case FILL: return 50.0f; case EMPTY: return 28.0f; case TAKE: return 5.0f;
        case RAISE: return 4.0f; case SWING_OUT: return 10.0f; case LOWER: return 16.0f; case RELEASE: return 3.0f; case ARMS_UP: return 14.0f; default: return 1e9f;
    }
}
// Right of way. The crane swings its rings over the way out of the hall, the tankers use the same road as the
// transporter: whoever is there first goes on, the other one waits in front of it.
const float YARD_END = 31.0f, ROAD_AT = 36.0f, DOOR_AT = 17.0f;         // along the way of the transporter
bool CraneBusy() { return craneStep != 0 || craneT > 0.0f; }
bool TruckMoves() { return day.tanker && !(fabsf(truckS - FarmStop()) < 0.05f) && truckS < Total(Haul()) - 97.0f; }
bool ShipOnRoad() { return OnRoadNow() && driven > ROAD_AT + 0.01f && driven < Total(Rollout()) - 0.01f; }
float UntilRoad()       // seconds until the transporter needs the road
{
    const float there = ROAD_AT / TOP_SPEED;
    if (day.step == INSIDE) return Took(INSIDE) - stepT + Took(DOOR_UP) + there;
    if (day.step == DOOR_UP) return Took(DOOR_UP) - stepT + there;
    if (day.step == DRIVE_OUT && driven <= ROAD_AT) return (ROAD_AT - driven) / TOP_SPEED;
    if (day.step == DRIVE_BACK && driven <= ROAD_AT) return driven / TOP_SPEED + Took(INSIDE) + Took(DOOR_UP) + there;
    if (OnRoadNow()) return 0.0f;
    float t = Took(day.step) - stepT;
    for (int s = day.step + 1; s < DRIVE_BACK; ++s) t += Took((Step)s);
    return t;
}
// Nothing of the ship is in the way of the crane, and will not be for a while.
bool YardClear()
{
    const bool there = (day.step == DRIVE_OUT && driven < YARD_END) || (day.step == DRIVE_BACK && driven < 62.0f);
    return !there && day.step != DOOR_UP && !(day.step == INSIDE && stepT > 8.0f);
}

void Go(Step s) { day.step = s; stepT = 0.0f; }

void Drive(float goal, float dt)       // towards that place on the road, gently
{
    const float left = fabsf(goal - driven), way = goal > driven ? 1.0f : -1.0f;
    const float want = std::min(TOP_SPEED, sqrtf(2.0f * PULL * left) + 0.03f);
    day.speed = std::min(want, day.speed + PULL * dt);
    driven = left <= day.speed * dt ? goal : driven + way * day.speed * dt;
}

void MoveShip(float dt, bool closed)
{
    const float end = Total(Rollout()), stop = day.twoTowers ? end - 46.0f : end;       // where it turns back
    // Safe: in the hall, next to the pad, or standing on the booster.
    const bool safe = day.step == INSIDE || day.step == INSPECT || (day.step == ARMS_DOWN && stepT <= 0.0f) || day.step == FILL || day.step == EMPTY || (day.step == DRIVE_BACK && driven >= stop);
    day.waits = 0;
    if (closed && day.step == DOOR_UP) Go(INSIDE);          // it has not left yet: then it stays
    if (closed && safe) { day.speed = 0.0f; rush = 0.0f; return; }
    stepT += dt;
    if (day.step == DOOR_UP && (day.door[1] < 0.97f || CraneBusy())) { if (stepT >= Took(DOOR_UP)) { stepT = Took(DOOR_UP) - 0.01f; day.waits = CraneBusy() ? 1 : 3; } }
    if (stepT >= Took(day.step))
    {
        const Step next = (Step)((day.step + 1) % STEPS);
        Go(day.step == INSPECT ? DRIVE_BACK : next);
        if (day.step == DRIVE_BACK || day.step == FILL) rush = 0.0f;
        if (closed) return;
    }
    const float u = ClampF(stepT / Took(day.step), 0.0f, 1.0f);
    const float low = ON_MOVER + SHIP_RAIL, high = ON_BOOSTER + CLEAR + SHIP_RAIL, set = ON_BOOSTER + SHIP_RAIL;
    const float tight = Closed(SWING, REACH), tightOn = Closed(0.0f, REACH_ON);
    // Down beside the ship: the arm next to the booster is where it will be, the other one wide open.
    auto beside = [&](float k)      // 0 = parked, 1 = down there
    {
        const float a = Smooth01(k / 0.3f), b = Smooth01((k - 0.25f) / 0.75f);
        swing = SWING * a; reach = REACH;
        grip[0] = IDLE_GRIP; grip[1] = LerpF(IDLE_GRIP, tight, a);
        carriage = LerpF(IDLE_CARRIAGE, low, b);
    };
    auto lift = [&](float goal) { carriage = Slew(carriage, goal, std::min(1.5f * fabsf(goal - carriage) + 0.03f, 0.6f), dt); };
    auto across = [&](float k) { swing = SWING * (1.0f - k); reach = LerpF(REACH, REACH_ON, k); grip[0] = grip[1] = Closed(swing, reach); };
    day.held = day.stacked = false;
    switch (day.step)
    {
        case INSIDE: driven = 0.0f; day.speed = 0.0f; break;
        case DRIVE_OUT:
            if (driven <= ROAD_AT && TruckMoves()) { Drive(ROAD_AT, dt); if (driven >= ROAD_AT) { day.waits = 2; day.speed = 0.0f; } break; }
            Drive(stop, dt);
            if (driven >= stop) { day.speed = 0.0f; rush = 0.0f; Go(day.twoTowers ? INSPECT : ARMS_DOWN); }
            break;
        case ARMS_DOWN: beside(u); break;
        case GRIP: beside(1.0f); grip[0] = LerpF(IDLE_GRIP, tight, Smooth01(u)); break;
        case LIFT: day.held = true; across(0.0f); carriage = LerpF(low, high, Smooth01(u)); break;
        case SWING_IN: day.held = true; across(Smooth01(u)); carriage = high; break;
        case SET_DOWN: day.held = true; across(1.0f); carriage = LerpF(high, set, Smooth01(u)); break;
        case LET_GO: day.stacked = true; across(1.0f); carriage = set; grip[0] = grip[1] = LerpF(tightOn, IDLE_GRIP, Smooth01(u)); break;
        case FILL: day.stacked = true; day.fill = std::max(day.fill, Smooth01(stepT / 40.0f)); lift(IDLE_CARRIAGE); break;
        case EMPTY: day.stacked = true; day.fill = std::max(std::min(day.fill, 1.0f - Smooth01(u)), day.fill - 0.25f * dt); lift(stepT < DOWN_AT ? IDLE_CARRIAGE : set); break;
        case TAKE: day.stacked = true; day.fill = 0.0f; carriage = set; grip[0] = grip[1] = LerpF(IDLE_GRIP, tightOn, Smooth01((u - 0.3f) / 0.7f)); break;
        case RAISE: day.held = true; across(1.0f); carriage = LerpF(set, high, Smooth01(u)); break;
        case SWING_OUT: day.held = true; across(1.0f - Smooth01(u)); carriage = high; break;
        case LOWER: day.held = true; across(0.0f); carriage = LerpF(high, low, Smooth01(u)); break;
        case RELEASE: beside(1.0f); grip[0] = LerpF(tight, IDLE_GRIP, Smooth01(u)); break;
        case ARMS_UP: beside(1.0f - u); break;
        case DRIVE_BACK:
            if (driven >= stop && TruckMoves()) { day.waits = 2; day.speed = 0.0f; break; }
            if (driven >= YARD_END && CraneBusy()) { Drive(YARD_END, dt); if (driven <= YARD_END) { day.waits = 1; day.speed = 0.0f; } break; }
            if (driven >= DOOR_AT && day.door[1] < 0.97f) { Drive(DOOR_AT, dt); if (driven <= DOOR_AT) { day.waits = 3; day.speed = 0.0f; } break; }
            Drive(0.0f, dt);
            if (driven <= 0.0f) { rush = 0.0f; Go(INSIDE); }
            break;
        default: break;
    }
}

void MoveCrane(float dt, bool closed)
{
    // 0 down to the ring, 1 up with it, 2 round, 3 down, 4 up without it, 5 round again
    static const float TIME[6] = {5.0f, 5.0f, 11.0f, 5.0f, 4.0f, 9.0f};
    const float over = 7.6f;            // the hook this high above the ground clears everything
    const int to = 1 - craneFrom;
    const bool down = craneStep == 0 && craneT <= 0.0f;
    if (down && (closed || !YardClear())) return;
    craneT += dt;
    const float u = ClampF(craneT / TIME[craneStep], 0.0f, 1.0f), k = Smooth01(u);
    const float yaw[2] = {CRANE_A, CRANE_B};
    const float pick = 0.18f + RING_H * day.rings[craneFrom] + 1.35f, put = 0.18f + RING_H * (day.rings[to] + 1) + 1.35f;       // slings
    const float carry = over + RING_H + 1.0f;
    day.craneLoad = craneStep >= 1 && craneStep <= 3;
    switch (craneStep)
    {
        case 0: day.craneYaw = yaw[craneFrom]; day.hook = LerpF(carry, pick, k); break;
        case 1: day.hook = LerpF(pick + RING_H, carry, k); break;
        case 2: day.craneYaw = LerpF(yaw[craneFrom], yaw[to], k); day.hook = carry; break;
        case 3: day.craneYaw = yaw[to]; day.hook = LerpF(carry, put, k); break;
        case 4: day.hook = LerpF(put - RING_H, carry, k); break;
        default: day.craneYaw = LerpF(yaw[to], yaw[craneFrom], k); day.hook = carry; break;
    }
    if (craneT < TIME[craneStep]) return;
    craneT = 0.0f;
    if (craneStep == 0) --day.rings[craneFrom];
    if (craneStep == 3) ++day.rings[to];
    if (craneStep == 4 && !day.rings[craneFrom]) { craneFrom = to; craneStep = 0; }         // that stack is gone: now the other way
    else craneStep = (craneStep + 1) % 6;
    if (craneStep == 0) craneRush = 0.0f;
    day.craneLoad = craneStep >= 1 && craneStep <= 3;
}

void MoveTruck(float dt, bool closed)
{
    const float unloads = 34.0f, stop = FarmStop(), end = Total(Haul());
    day.hose = 0.0f;
    if (!day.tanker)
    {
        truckWait -= dt;
        if (!closed && truckWait <= 0.0f && UntilRoad() > 42.0f) { day.tanker = true; truckS = 0.0f; truckV = 4.0f; unload = 0.0f; }
        return;
    }
    const bool hurry = closed || day.waits == 2;
    const float most = hurry ? 6.5f : 4.0f;
    const bool arrived = fabsf(truckS - stop) < 0.05f && unload < unloads;
    if (arrived)
    {
        truckV = 0.0f;
        if (closed) unload = std::max(unload, unloads - 3.5f);
        if (unload < unloads - 0.5f || (!ShipOnRoad() && (closed || UntilRoad() > 30.0f))) unload += dt;       // it waits until the road is free
        day.hose = Smooth01(unload / 3.0f) * Smooth01((unloads - unload) / 3.0f);
    }
    else
    {
        const float left = truckS < stop ? stop - truckS : 1e9f;
        const bool lane = truckS > 97.0f && truckS < end - 97.0f;        // slowly between the fences
        const float want = std::min(lane ? std::min(most, hurry ? 5.0f : 3.0f) : most, sqrtf(2.0f * 0.9f * left) + 0.05f);
        truckV = std::min(want, truckV + 0.9f * dt);
        truckS = truckS < stop && stop - truckS <= truckV * dt ? stop : truckS + truckV * dt;
        if (truckS >= end) { day.tanker = false; truckWait = 25.0f; }
    }
}

void MoveTest(float dt, bool closed)
{
    // Cold, water, fire, and warm again.
    const float WATER = 34.0f, FIRE = 37.0f, OFF = 46.5f, AGAIN = 92.0f;
    day.sinceBurn += dt;
    if (closed)
    {
        if (day.burn > 0.05f) day.sinceBurn = 0.0f;
        testT = 0.0f; day.burn = std::max(day.burn - 3.0f * dt, 0.0f); day.water = std::max(day.water - 0.5f * dt, 0.0f);
        day.frost += (0.0f - day.frost) * SmoothAlpha(0.1f, dt);
        return;
    }
    testT += dt;
    if (testT > AGAIN) testT = 0.0f;
    day.frost += ((testT > 6.0f && testT < OFF ? 1.0f : 0.0f) - day.frost) * SmoothAlpha(testT < OFF ? 0.10f : 0.06f, dt);
    day.water = ClampF(day.water + ((testT > WATER && testT < OFF + 2.0f) ? 0.8f : -0.4f) * dt, 0.0f, 1.0f);
    const bool on = testT > FIRE && testT < OFF;
    const float level = testT < FIRE + 4.5f ? 1.0f : (testT < OFF - 2.0f ? 0.62f : 0.85f);      // it tries what the throttle can do
    day.burn = on ? day.burn + (level - day.burn) * SmoothAlpha(5.0f, dt) : std::max(day.burn - 4.0f * dt, 0.0f);
    day.burnT = on ? testT - FIRE : 0.0f;
    if (on) { day.sinceBurn = 0.0f; day.burnLen = day.burnT; }
}

void Follow()       // where everything ends up
{
    day.mover = PoseOn(Rollout(), driven, 1.5f);
    if (driven < 0.5f) day.mover.yaw = -90.0f;
    if (driven > Total(Rollout()) - 0.5f) day.mover.yaw = -90.0f;
    day.ship = {{day.mover.pos.x, ON_MOVER, day.mover.pos.z}, day.mover.yaw + SHIP_TURN + 90.0f};
    if (day.held || day.stacked)
    {
        const float w = day.stacked ? 0.0f : swing;
        const Vector2 at = Reached(w, day.stacked ? REACH_ON : reach);
        day.ship = {{at.x, day.stacked ? ON_BOOSTER : carriage - SHIP_RAIL, at.y}, SHIP_TURN + (SWING - w) * RAD2DEG};
    }
    day.arms.free = true;
    day.arms.carriage = carriage;
    day.arms.angle[0] = swing + grip[0];        // of the arm on the -x side, away from +z
    day.arms.angle[1] = -swing + grip[1];
    day.truck = PoseOn(Haul(), truckS, 1.4f);
}
} // namespace

namespace ops
{
Vector2 CraneSpot(float yaw)
{
    const float r = 0.9f + CRANE_BOOM * cosf(CRANE_ANGLE) + 0.2f;
    return {CRANE_AT.x + r * cosf(yaw * DEG2RAD), CRANE_AT.y - r * sinf(yaw * DEG2RAD)};
}

void Restart(unsigned)
{
    day = Day{};
    stepT = rush = craneT = craneRush = truckS = unload = truckV = 0.0f; craneStep = craneFrom = 0; truckWait = 30.0f; testT = 14.0f;
    swing = 0.0f; reach = REACH; carriage = IDLE_CARRIAGE; grip[0] = grip[1] = IDLE_GRIP; doorWish[0] = doorWish[1] = day.door[1] = 1.0f;
    // Somebody who opens the game sees the ship on the road, not a shut door.
    day.step = DRIVE_OUT; driven = 78.0f; day.speed = TOP_SPEED;
    ready = true;
    Follow();
}

void Update(float dt, float alarm, bool twoTowers)
{
    if (!ready) Restart();
    dt = ClampF(dt, 0.0f, 0.25f);
    const bool closed = alarm >= 0.0f;
    day.closed = closed;
    if (twoTowers != day.twoTowers)
    {
        day.twoTowers = twoTowers;
        // The other tower has just been put to work, or the pad is free again: the ship drives home from the road.
        if ((day.step >= ARMS_DOWN && day.step < DRIVE_BACK) || driven > Total(Rollout()) - 46.0f) { driven = Total(Rollout()) - 46.0f; Go(DRIVE_BACK); day.held = day.stacked = false; day.fill = 0.0f; }
        swing = 0.0f; carriage = IDLE_CARRIAGE; grip[0] = grip[1] = IDLE_GRIP;
    }
    // In small steps, however fast it is asked to go.
    for (float left = dt * (1.0f + rush) * (closed ? 1.5f : 1.0f); left > 1e-6f; left -= 0.05f) MoveShip(std::min(left, 0.05f), closed);
    for (float left = dt * (1.0f + craneRush); left > 1e-6f; left -= 0.05f) MoveCrane(std::min(left, 0.05f), closed);
    MoveTruck(dt, closed);
    MoveTest(dt, closed);
    if (!closed) { day.bridge += dt; day.lift += dt; }

    // Doors: the second one opens for the ship, whatever the player wants.
    const bool needs = day.step == DOOR_UP || (day.step == DRIVE_OUT && driven < 16.0f) || (day.step == DRIVE_BACK && driven < 34.0f);
    const float want[2] = {doorWish[0], needs ? 1.0f : day.step == INSIDE ? 0.0f : doorWish[1]};      // shut while they work on the ship
    for (int i = 0; i < 2; ++i) day.door[i] = Slew(day.door[i], want[i], 0.15f, dt * (1.0f + 0.5f * rush));
    // Barriers: the first one opens for whoever comes, the others are only shut when the road is closed.
    const Vector2 g = {-79.5f, site::CROSS_Z};
    const bool comes = day.tanker && hypotf(day.truck.pos.x - g.x, day.truck.pos.z - g.y) < 9.0f;
    const float up[3] = {comes ? 1.0f : 0.0f, closed ? 0.0f : 1.0f, closed ? 0.0f : 1.0f};
    for (int i = 0; i < 3; ++i) day.gate[i] = Slew(day.gate[i], up[i], 0.55f, dt);
    day.arms.shipQDOut = Slew(day.arms.shipQDOut, day.step == FILL || (day.step == EMPTY && stepT < 22.0f) ? 1.0f : 0.0f, 0.22f, dt * (1.0f + rush));
    Follow();
}
const Day &Now() { if (!ready) Restart(); return day; }

bool Do(Place p)
{
    if (day.closed) return false;
    switch (p)
    {
        case ROLLOUT:
            if (day.step == INSIDE) { Go(DOOR_UP); return true; }
            if (OnRoadNow()) { rush = rush > 0.0f ? 0.0f : 3.0f; return true; }
            if (day.step == FILL || (day.step == EMPTY && stepT < DOWN_AT)) { Go(EMPTY); stepT = DOWN_AT; rush = 1.0f; return true; }
            rush = rush > 0.0f ? 0.0f : 3.0f;
            return true;
        case PAD:
            if (day.twoTowers) return false;
            if (day.step == INSIDE) { Go(DOOR_UP); rush = 3.0f; return true; }
            if (day.step == FILL) { Go(EMPTY); return true; }
            if (day.step == EMPTY && stepT < DOWN_AT) { stepT = DOWN_AT; return true; }
            rush = rush > 0.0f ? 0.0f : (OnRoadNow() ? 3.0f : 2.0f);
            return true;
        case BAYS: doorWish[0] = doorWish[1] = doorWish[0] > 0.5f ? 0.0f : 1.0f; return true;
        case YARD: craneRush = craneRush > 0.0f ? 0.0f : 2.0f; return true;
        case TANKS:
            if (day.tanker || UntilRoad() < 25.0f) return false;
            day.tanker = true; truckS = 62.0f; truckV = 4.0f; unload = 0.0f;        // it was waiting round the corner
            return true;
        case TEST:
            if (testT > 33.9f && testT < 52.0f) return false;
            testT = 34.0f; day.frost = std::max(day.frost, 0.7f);
            return true;
        default: return false;
    }
}

const char *Name(Place p)
{
    static const char *N[PLACES] = {"ROLLOUT", "PAD 1", "MEGA BAYS", "THE YARD", "TANK FARM", "TEST SITE"};
    return N[p];
}
const char *Doing(Place p)
{
    if (day.closed) return "THE SITE IS CLEAR FOR THE LAUNCH: EVERYBODY WAITS";
    switch (p)
    {
        case ROLLOUT:
            if (day.waits) return day.waits == 1 ? "SHIP 43 WAITS UNTIL THE CRANE IS OUT OF THE WAY" : day.waits == 2 ? "SHIP 43 LETS A TANKER PASS" : "SHIP 43 WAITS FOR THE DOOR";
            switch (day.step)
            {
                case INSIDE: return "SHIP 43 IS IN MEGA BAY 2, ON ITS TRANSPORTER";
                case DOOR_UP: return "THE DOOR OPENS FOR SHIP 43";
                case DRIVE_OUT: return "SHIP 43 ROLLS OUT TO PAD 1";
                case INSPECT: return "A LAST LOOK AT SHIP 43 BEFORE IT GOES BACK";
                case DRIVE_BACK: return "SHIP 43 GOES BACK TO ITS HALL";
                default: return "THE TRANSPORTER WAITS NEXT TO PAD 1";
            }
        case PAD:
            if (day.twoTowers) return "THIS PAD IS KEPT CLEAR: RUZSHIP LANDS HERE";
            switch (day.step)
            {
                case ARMS_DOWN: return "THE ARMS COME DOWN NEXT TO THE SHIP";
                case GRIP: return "THE ARMS CLOSE UNDER THE FLAPS";
                case LIFT: return "150 TONS GO UP";
                case SWING_IN: return "ROUND TO THE BOOSTER";
                case SET_DOWN: case LET_GO: return "SHIP 43 STANDS ON BOOSTER 21";
                case FILL: return "FILLING TEST: METHANE AND OXYGEN GO IN";
                case EMPTY: return "TEST PASSED: THE TANKS ARE EMPTIED";
                case TAKE: case RAISE: return "THE ARMS TAKE THE SHIP OFF AGAIN";
                case SWING_OUT: case LOWER: return "BACK DOWN TO THE TRANSPORTER";
                case RELEASE: case ARMS_UP: return "THE ARMS LET GO";
                default: return "BOOSTER 21 WAITS FOR ITS SHIP";
            }
        case BAYS: return "BOOSTERS LEFT, SHIPS RIGHT. THE BRIDGE CRANES RUN ALL DAY";
        case YARD: return day.craneLoad ? "THREE RINGS OF STEEL HANG ON THE HOOK" : "THE CRANE STACKS RINGS: THIS WILL BE A TANK";
        case TANKS: return day.hose > 0.1f ? "A TANKER FILLS UP THE FARM" : day.tanker ? "A TANKER IS ON THE SITE" : "OXYGEN BLUE, METHANE RED, NITROGEN GREEN";
        case TEST: return day.burn > 0.05f ? "SIX ENGINES AT WORK" : testT < 33.9f ? "SHIP 44 IS BEING FILLED FOR ITS ENGINE TEST" : testT < 37.5f ? "WATER ON" : "ENGINES OFF. THE NUMBERS LOOK GOOD";
        default: return "";
    }
}
const char *Order(Place p)
{
    if (day.closed) return "";
    switch (p)
    {
        case ROLLOUT: return day.step == INSIDE ? "ROLL IT OUT" : OnRoadNow() ? (rush > 0.0f ? "NORMAL SPEED" : "FASTER") : "BRING IT BACK";
        case PAD: return day.twoTowers ? "" : day.step == FILL ? "STOP THE TEST" : day.step == EMPTY && stepT < DOWN_AT ? "TAKE THE SHIP OFF" : day.step == INSIDE ? "BRING THE SHIP" : (rush > 0.0f ? "NORMAL SPEED" : "FASTER");
        case BAYS: return doorWish[0] > 0.5f ? "SHUT THE DOORS" : "OPEN THE DOORS";
        case YARD: return craneRush > 0.0f ? "NORMAL SPEED" : "FASTER";
        case TANKS: return day.tanker || UntilRoad() < 25.0f ? "" : "CALL A TANKER";
        case TEST: return testT > 33.9f && testT < 52.0f ? "" : "FIRE THE ENGINES";
        default: return "";
    }
}

bool Camera(Camera3D &c, Place p, float t)
{
    Vector3 from = {0, 0, 0}, at = {0, 0, 0};
    float fov = 50.0f;
    const float sway = sinf(t * 0.16f), slow = sinf(t * 0.11f + 1.0f);
    switch (p)
    {
        case ROLLOUT:       // it goes ahead of the ship, looking back
        {
            const float end = Total(Rollout());
            if (driven < 14.0f) { from = {-3.0f + 1.5f * sway, G + 3.4f, -62.0f}; at = {7.4f, G + 6.4f, -88.0f}; fov = 54.0f; break; }
            const float s = std::min(driven + 17.0f, end + 40.0f);
            const Vector2 a = Along(Rollout(), std::min(s, end - 26.0f)), b = Along(Rollout(), std::min(s, end - 26.0f) - 1.0f);
            const float dx = a.x - b.x, dz = a.y - b.y, l = std::max(hypotf(dx, dz), 1e-3f), side = 5.5f + 1.5f * sway;
            from = {a.x + dz / l * side, G + 3.6f + 0.7f * slow, a.y - dx / l * side};
            if (from.z < a.y) from = {a.x - dz / l * side, from.y, a.y + dx / l * side};      // from the side of the pads
            at = {day.ship.pos.x, day.ship.pos.y + 5.4f, day.ship.pos.z};
            fov = 58.0f;
            break;
        }
        case PAD:
            from = {-82.0f + 2.0f * sway, G + 10.0f + 1.5f * slow, 6.0f};
            at = {-65.6f, day.twoTowers ? 14.0f : LerpF(9.0f, 17.0f, Smooth01((day.ship.pos.y - ON_MOVER) / 18.0f)), -24.0f};
            fov = 56.0f;
            break;
        case BAYS: from = {-1.0f + 2.5f * sway, G + 5.0f, -59.0f}; at = {1.0f + 1.5f * sway, G + 9.6f, -92.0f}; fov = 58.0f; break;
        case YARD: from = {-4.0f + 2.0f * sway, G + 7.0f + slow, -52.5f}; at = {12.0f, G + 6.6f, -70.0f}; fov = 56.0f; break;
        case TANKS: from = {-30.0f + 2.0f * sway, G + 6.4f + 0.8f * slow, -47.0f}; at = {-39.5f, G + 0.9f, -35.0f}; fov = 56.0f; break;
        default: from = {-84.0f + 1.5f * sway, G + 5.0f + 0.8f * slow, 21.0f}; at = {TEST_X, G + 7.4f, TEST_Z}; fov = 50.0f; break;
    }
    c.position = from; c.target = at; c.up = {0, 1, 0}; c.fovy = fov;
    return true;
}

float Length(int road) { return Total(road == 2 ? Errand() : road ? Haul() : Rollout()); }
Pose OnRoad(int road, float s) { return PoseOn(road == 2 ? Errand() : road ? Haul() : Rollout(), s, road == 2 ? 0.3f : road ? 1.4f : 1.5f); }
}
