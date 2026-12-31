// Life without weight (see station.h).

#include "station.h"
#include "util.h"
#include "raymath.h"
#include <cmath>

namespace station
{
const Room ROOMS[PLACES] = {
    {{-0.62f, -3.40f, -0.62f}, {0.62f, -0.30f, 0.62f}},      // tunnel down to Starship. Rooms reach into each other by more than a person is wide
    {{-1.25f, -1.20f, -1.45f}, {1.25f, 1.20f, 1.45f}},
    {{-0.80f, -0.80f, -2.80f}, {0.80f, 0.80f, -0.60f}},
    {{-1.12f, -1.08f, -10.20f}, {1.12f, 1.08f, -2.00f}},
    {{0.40f, -0.80f, -7.40f}, {2.60f, 0.80f, -5.80f}},       // out of the right wall of the laboratory
    {{-0.80f, -0.80f, -11.90f}, {0.80f, 0.80f, -9.40f}},
    {{-1.15f, -1.20f, -16.60f}, {1.15f, 1.20f, -11.10f}},     // the shelves are behind that
    {{-0.80f, -0.80f, 0.60f}, {0.80f, 0.80f, 2.90f}},
    {{-1.12f, -1.08f, 2.10f}, {1.12f, 1.08f, 8.80f}},
};
const Vector3 BOX_PLACE = {-0.84f, 0.05f, -9.20f}, PUMP = {-1.00f, -0.25f, -13.90f};
const char *JOB_NAME[JOBS] = {"BRING THE ORANGE CASE TO THE LAB", "WATER THE GARDEN", "FIND THE AXOLOTL", "LOOK OUT OF THE CUPOLA"};

namespace
{
const float MY_SIZE = 0.32f;

bool In(const Room &q, Vector3 p, float r)
{
    return p.x >= q.lo.x + r && p.x <= q.hi.x - r && p.y >= q.lo.y + r && p.y <= q.hi.y - r && p.z >= q.lo.z + r && p.z <= q.hi.z - r;
}
float &Axis(Vector3 &p, int k) { return k == 0 ? p.x : (k == 1 ? p.y : p.z); }

// Moves it, one direction after the other; walls throw it back. Whoever hits the frame of a door is led into it.
float Move(Body &b, float dt, float back, float lead)
{
    float hit = 0.0f;
    for (int k = 0; k < 3; ++k)
    {
        Vector3 to = b.at;
        Axis(to, k) += Axis(b.v, k) * dt;
        if (Fits(to, b.r)) { b.at = to; continue; }
        const float speed = Axis(b.v, k);
        if (lead > 0.0f && fabsf(speed) > 0.05f)
            for (const Room &q : ROOMS)
            {
                Vector3 best = {ClampF(to.x, q.lo.x + b.r, q.hi.x - b.r), ClampF(to.y, q.lo.y + b.r, q.hi.y - b.r), ClampF(to.z, q.lo.z + b.r, q.hi.z - b.r)};
                if (Axis(best, k) != Axis(to, k)) continue;                 // this room does not go on that way
                const Vector3 aside = Vector3Subtract(best, to);
                const float far = Vector3Length(aside);
                if (far > 0.001f && far < 0.75f) b.v = Vector3Add(b.v, Vector3Scale(aside, lead * dt * fabsf(speed) / far));
            }
        hit = std::max(hit, fabsf(speed));
        Axis(b.v, k) = -back * speed;
    }
    return hit;
}

void Tumble(Body &b, float dt)
{
    const float w = Vector3Length(b.spin);
    if (w < 1e-4f) return;
    const Quaternion q = {b.turn[0], b.turn[1], b.turn[2], b.turn[3]}, by = QuaternionFromAxisAngle(Vector3Scale(b.spin, 1.0f / w), w * dt), n = QuaternionNormalize(QuaternionMultiply(by, q));
    b.turn[0] = n.x; b.turn[1] = n.y; b.turn[2] = n.z; b.turn[3] = n.w;
}

void Talk(Visit &v, const char *what) { v.say = what; v.sayT = 0.0f; v.quiet = 0.0f; v.noises |= 1u << NOISE_TALK; ++v.lines; }
void Finish(Visit &v, int job, const char *what)
{
    if (v.done[job]) return;
    v.done[job] = true; v.doneT[job] = 0.0f;
    const bool all = JobsDone(v) == JOBS;
    v.noises |= 1u << (all ? NOISE_ALL : NOISE_DONE);
    Talk(v, what);
}
} // namespace

bool Fits(Vector3 at, float r) { for (const Room &q : ROOMS) if (In(q, at, r)) return true; return false; }
int Where(Vector3 at)
{
    for (int k : {(int)CUPOLA, (int)LAB, (int)GARDEN, (int)HOME, (int)NODE, (int)TUNNEL, (int)DOOR_LAB, (int)DOOR_GARDEN, (int)DOOR_HOME})
        if (In(ROOMS[k], at, 0.0f) && !(k == CUPOLA && at.x < 1.12f)) return k;
    return -1;
}
int JobsDone(const Visit &v) { int n = 0; for (bool d : v.done) n += d; return n; }
Vector3 Ahead(const Visit &v) { return {sinf(v.yaw) * cosf(v.pitch), sinf(v.pitch), -cosf(v.yaw) * cosf(v.pitch)}; }

void Enter(Visit &v, bool home)
{
    v = Visit{};
    v.home = home;
    v.me.at = {0.0f, -2.70f, 0.0f}; v.me.r = MY_SIZE; v.me.v = {0.0f, 1.15f, 0.0f};
    v.pitch = 0.35f;
    struct { Vector3 at; float r; } from[THINGS] = {{{0.70f, -0.35f, -0.75f}, 0.24f}, {{-0.45f, 0.55f, 7.70f}, 0.13f}, {{0.40f, 0.45f, -4.60f}, 0.10f}, {{0.30f, -0.20f, -14.60f}, 0.05f},
                                                    {{0.35f, 0.30f, 5.20f}, 0.12f}, {{-0.30f, -0.25f, 3.90f}, 0.08f}, {{-0.50f, 0.40f, -7.90f}, 0.16f}, {{-0.20f, 0.35f, -12.70f}, 0.07f}};
    for (int i = 0; i < THINGS; ++i)
    {
        Body &b = v.thing[i];
        b.at = from[i].at; b.r = from[i].r;
        auto roll = [&](int k) { return Hash01((unsigned)(i * 13 + k)) * 2.0f - 1.0f; };
        b.v = {0.05f * roll(1), 0.04f * roll(2), 0.05f * roll(3)};
        b.spin = {0.35f * roll(4), 0.35f * roll(5), 0.35f * roll(6)};
    }
    v.pip.at = {0.55f, 0.35f, -0.70f}; v.pip.r = 0.15f;
}

void Step(Visit &v, const Hands &h, float dt)
{
    dt = std::min(dt, 0.05f);
    if (dt <= 0.0f) return;
    v.t += dt; v.sayT += dt; v.quiet += dt;
    for (float &t : v.doneT) t += dt;
    v.bump = std::max(v.bump - 3.0f * dt, 0.0f);

    // The head, and a push off whatever is in reach.
    v.yaw = atan2f(sinf(v.yaw + h.look.x), cosf(v.yaw + h.look.x));
    v.pitch = ClampF(v.pitch + h.look.y, -1.45f, 1.45f);
    const Vector3 ahead = Ahead(v), right = {cosf(v.yaw), 0.0f, sinf(v.yaw)};
    Vector3 push = Vector3Add(Vector3Add(Vector3Scale(right, h.push.x), Vector3Scale({0, 1, 0}, h.push.y)), Vector3Scale(ahead, h.push.z));
    if (const float l = Vector3Length(push); l > 1.0f) push = Vector3Scale(push, 1.0f / l);
    v.me.v = Vector3Add(v.me.v, Vector3Scale(push, 2.3f * dt));
    v.me.v = Vector3Scale(v.me.v, expf(-(Vector3Length(push) > 0.05f ? 0.95f : 0.60f) * dt));
    if (const float hit = Move(v.me, dt, 0.22f, 9.0f); hit > 0.55f && v.bump <= 0.0f) { v.bump = 1.0f; v.noises |= 1u << NOISE_BUMP; }

    // Within reach, and looked at.
    const Vector3 eye = v.me.at;
    v.near_ = -1;
    float best = 0.90f;
    for (int i = 0; i < THINGS; ++i)
    {
        if (i == v.held || (i == BOX && v.boxIn)) continue;
        const Vector3 to = Vector3Subtract(v.thing[i].at, eye);
        const float far = std::max(Vector3Length(to), 0.01f), c = Vector3DotProduct(to, ahead) / far + 0.10f * v.thing[i].r / far;
        if (far < 1.7f && c > best) { best = c; v.near_ = i; }
    }
    const int where = Where(eye);
    const Vector3 toPump = Vector3Subtract(PUMP, eye);
    v.atHatch = where == TUNNEL && eye.y < -1.75f && v.t > 4.0f;
    v.atPump = !v.done[JOB_GARDEN] && Vector3Length(toPump) < 1.7f && Vector3DotProduct(Vector3Normalize(toPump), ahead) > 0.75f;

    if (h.use)
    {
        if (v.held >= 0) { Body &b = v.thing[v.held]; b.v = Vector3Add(v.me.v, Vector3Scale(ahead, 1.1f)); b.spin = {0.8f, 0.5f, -0.3f}; v.held = -1; v.noises |= 1u << NOISE_GRAB; }
        else if (v.atHatch) v.leave = true;
        else if (v.near_ >= 0)
        {
            v.held = v.near_; v.noises |= 1u << NOISE_GRAB;
            if (v.held == TOY) Finish(v, JOB_TOY, "THERE YOU ARE, AXEL! ALWAYS FLOATING OFF ON ADVENTURES.");
            else if (v.held == BOX && !v.done[JOB_BOX]) Talk(v, "THAT IS THE ONE. ITS PLACE IS IN THE LAB, AT THE FAR END ON THE LEFT.");
        }
    }

    // Jobs that take a moment.
    if (v.atPump && h.holds && v.held < 0) v.water = std::min(v.water + dt / 2.6f, 1.0f);
    if (v.water >= 1.0f) Finish(v, JOB_GARDEN, "THE TOMATOES SAY THANK YOU. TAKE ONE, THEY ARE RIPE.");
    if (where == CUPOLA && eye.x > 1.35f) v.view = std::min(v.view + dt / 3.0f, 1.0f);
    if (v.view >= 1.0f) Finish(v, JOB_VIEW, v.home ? "EVERYBODY YOU KNOW IS DOWN THERE. I NEVER GET TIRED OF IT." : "A WHOLE WORLD, AND NOBODY ELSE IS LOOKING. I NEVER GET TIRED OF IT.");
    if (!v.boxIn && Vector3Distance(v.thing[BOX].at, BOX_PLACE) < 0.62f)
    {
        v.boxIn = true;
        if (v.held == BOX) v.held = -1;
        Finish(v, JOB_BOX, "CLICK! SAFE AND SOUND. THE SCIENTISTS WILL BE HAPPY.");
    }

    // Everything that floats. The ventilation keeps it moving a little.
    for (int i = 0; i < THINGS; ++i)
    {
        Body &b = v.thing[i];
        if (i == BOX && v.boxIn)
        {
            const float k = SmoothAlpha(6.0f, dt);
            b.at = Vector3Lerp(b.at, BOX_PLACE, k); b.v = b.spin = {0, 0, 0};
            const Quaternion q = QuaternionSlerp({b.turn[0], b.turn[1], b.turn[2], b.turn[3]}, {0, 0, 0, 1}, k);
            b.turn[0] = q.x; b.turn[1] = q.y; b.turn[2] = q.z; b.turn[3] = q.w;
            continue;
        }
        if (i == v.held)
        {
            const Vector3 want = Vector3Add(Vector3Add(eye, Vector3Scale(ahead, 0.62f + 1.1f * b.r)), Vector3Add(Vector3Scale(right, 0.20f), {0.0f, -0.20f, 0.0f}));
            b.v = Vector3Add(v.me.v, Vector3Scale(Vector3Subtract(want, b.at), 9.0f));
            if (const float s = Vector3Length(b.v); s > 6.0f) b.v = Vector3Scale(b.v, 6.0f / s);
            b.spin = Vector3Scale(b.spin, expf(-3.0f * dt));
            // It does not pass through walls: around a corner it lets go of its place for a moment.
            const Vector3 to = Vector3Add(b.at, Vector3Scale(b.v, dt));
            if (Vector3Distance(b.at, eye) > 1.6f) b.at = Fits(eye, b.r) ? eye : b.at; else if (Fits(to, b.r)) b.at = to; else Move(b, dt, 0.0f, 9.0f);
            Tumble(b, dt);
            continue;
        }
        const float t = v.t * 0.4f + i * 2.1f;
        b.v = Vector3Add(b.v, Vector3Scale({sinf(t), sinf(t * 1.3f + 1.0f), sinf(t * 0.8f + 2.0f)}, 0.020f * dt));
        b.v = Vector3Scale(b.v, expf(-0.25f * dt));
        if (i == TOY && !v.done[JOB_TOY]) b.at.z = std::max(b.at.z, 6.6f);          // stays in the quarters until it is found
        if (i == BOX) { b.at.z = ClampF(b.at.z, -20.0f, 1.0f); }
        Move(b, dt, 0.55f, 0.0f);
        const Vector3 away = Vector3Subtract(b.at, eye);
        const float far = Vector3Length(away), room = b.r + 0.22f;
        if (far < room && far > 0.001f) { b.v = Vector3Add(b.v, Vector3Scale(away, 5.0f * (room - far) * dt / far * 6.0f)); b.spin = Vector3Add(b.spin, Vector3Scale({away.z, away.x, away.y}, 2.0f * dt)); }
        Tumble(b, dt);
    }

    // Pip keeps close, a little to the side, and looks at whoever it talks to.
    {
        const Vector3 aside = Vector3Add(Vector3Add(eye, Vector3Scale({sinf(v.yaw), 0.0f, -cosf(v.yaw)}, 1.45f)), Vector3Add(Vector3Scale(right, -0.62f), {0.0f, 0.24f + 0.05f * sinf(v.t * 1.1f), 0.0f}));
        Vector3 to = aside;
        if (!Fits(to, v.pip.r)) to = Vector3Add(eye, Vector3Scale(Vector3Subtract(aside, eye), 0.62f));
        if (!Fits(to, v.pip.r)) to = Vector3Add(eye, {0.0f, 0.10f, 0.0f});
        const Vector3 way = Vector3Subtract(to, v.pip.at);
        Vector3 want = Vector3Scale(way, 2.2f);
        if (const float s = Vector3Length(want); s > 3.0f) want = Vector3Scale(want, 3.0f / s);
        if (Vector3Distance(v.pip.at, eye) < 0.62f) want = Vector3Add(want, Vector3Scale(Vector3Normalize(Vector3Subtract(v.pip.at, Vector3Add(eye, {0.001f, 0.0f, 0.0f}))), 1.6f));
        v.pip.v = Vector3Lerp(v.pip.v, want, SmoothAlpha(4.0f, dt));
        Move(v.pip, dt, 0.1f, 9.0f);
        if (Vector3Distance(v.pip.at, eye) > 5.0f) v.pip.at = Fits(to, v.pip.r) ? to : eye;           // got lost
    }

    // What it has to say.
    if (v.lines == 0 && v.t > 1.0f) Talk(v, "WELCOME ABOARD! I AM PIP. PUSH GENTLY, AND LET YOURSELF DRIFT.");
    else if (v.lines == 1 && v.quiet > 5.5f) Talk(v, "FOUR THINGS TO DO UP HERE. THE LIST IS ON THE LEFT. NO HURRY.");
    else if (v.quiet > 20.0f)
    {
        static const char *HINT[JOBS] = {"THE ORANGE CASE IS FLOATING AROUND IN THE NODE. IT BELONGS IN THE LAB.", "THE GARDEN IS BEHIND THE LAB. THE PUMP IS THE BLUE THING ON THE LEFT.",
                                         "AXEL THE AXOLOTL WAS LAST SEEN IN THE QUARTERS, THE OTHER WAY.", "THE CUPOLA IS IN THE RIGHT WALL OF THE LAB. BEST SEAT IN THE HOUSE."};
        int next = -1;
        for (int k = 0; k < JOBS && next < 0; ++k) if (!v.done[(k + v.lines) % JOBS]) next = (k + v.lines) % JOBS;
        Talk(v, next >= 0 ? HINT[next] : "THAT WAS EVERYTHING. STAY AS LONG AS YOU LIKE. THE HATCH IS AT THE BOTTOM OF THE NODE.");
    }
}

void Eyes(const Visit &v, Vector3 origin, Camera3D &c)
{
    c.position = Vector3Add(origin, Vector3Scale(ToWorld(v.me.at), METRE));
    c.target = Vector3Add(c.position, Vector3Scale(ToWorld(Ahead(v)), 10.0f));
    c.up = {0, 1, 0};
    c.fovy = 72.0f;
    c.projection = CAMERA_PERSPECTIVE;
}
} // namespace station
