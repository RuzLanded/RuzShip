// The working day of Starbase, without a picture: nothing may jump, nothing may run into anything else, and
// whenever a countdown starts everything has to come to a safe place and stay there.

#include "../src/site_ops.h"
#include "../src/site.h"
#include "../src/upgrades.h"
#include <cstdio>
#include <cstdlib>

static int bad = 0;
static void Check(bool ok, const char *what, float a = 0.0f, float b = 0.0f)
{
    static int shown = 0;
    if (ok) return;
    ++bad;
    if (++shown < 25) printf("  WRONG: %s (%.2f, %.2f) step %d\n", what, a, b, (int)ops::Now().step);
}
static float Away(Vector3 a, Vector3 b) { return hypotf(a.x - b.x, a.z - b.z); }
static float Turned(float a, float b) { float d = fmodf(a - b, 360.0f); if (d > 180.0f) d -= 360.0f; if (d < -180.0f) d += 360.0f; return fabsf(d); }

int main()
{
    const float dt = 1.0f / 60.0f;
    // ---------- six hours of work, with somebody who presses buttons at random ----------
    for (int run = 0; run < 3; ++run)
    {
        const bool towers = run == 2, presses = run >= 1;
        srand(7 + run);
        ops::Restart();
        for (int i = 0; i < 60; ++i) ops::Update(dt, -1.0f, towers);
        ops::Day was = ops::Now();
        float nearest = 1e9f, crane = 1e9f, time = 0.0f;
        int rollouts = 0, stacked = 0, burns = 0, tankers = 0, moves = 0;
        for (int i = 0; i < (int)(2.0f * 3600.0f / dt); ++i)
        {
            time += dt;
            if (presses && rand() % 900 == 0) ops::Do((ops::Place)(rand() % ops::PLACES));
            ops::Update(dt, -1.0f, towers);
            const ops::Day &d = ops::Now();
            const float fast = 5.0f;            // the most a press of the button speeds things up
            const float jump = sqrtf(powf(d.ship.pos.x - was.ship.pos.x, 2) + powf(d.ship.pos.y - was.ship.pos.y, 2) + powf(d.ship.pos.z - was.ship.pos.z, 2));
            Check(jump < 2.6f * fast * dt, "ship jumps", jump, d.ship.pos.y);
            Check(Turned(d.ship.yaw, was.ship.yaw) < 24.0f * fast * dt, "ship turns at once", d.ship.yaw, was.ship.yaw);
            Check(Away(d.mover.pos, was.mover.pos) < 2.0f * fast * dt, "transporter jumps", Away(d.mover.pos, was.mover.pos));
            Check(fabsf(d.arms.carriage - was.arms.carriage) < 3.0f * fast * dt, "arms jump up or down", d.arms.carriage, was.arms.carriage);
            for (int k = 0; k < 2; ++k) Check(fabsf(d.arms.angle[k] - was.arms.angle[k]) < 0.6f * fast * dt, "arm swings at once", d.arms.angle[k], was.arms.angle[k]);
            Check(fabsf(d.hook - was.hook) < 4.0f * 3.0f * dt, "hook jumps", d.hook, was.hook);
            Check(fabsf(d.craneYaw - was.craneYaw) < 25.0f * 3.0f * dt, "crane jumps", d.craneYaw, was.craneYaw);
            Check(fabsf(d.fill - was.fill) < 0.6f * dt * fast, "tanks jump", d.fill, was.fill);
            if (d.tanker && was.tanker) Check(Away(d.truck.pos, was.truck.pos) < 7.0f * dt, "truck jumps", Away(d.truck.pos, was.truck.pos));
            Check(d.rings[0] >= 0 && d.rings[1] >= 0 && d.rings[0] + d.rings[1] + (d.craneLoad ? 1 : 0) == 4, "a ring is lost", (float)d.rings[0], (float)d.rings[1]);
            // Nobody in anybody's way.
            if (d.tanker) nearest = std::min(nearest, Away(d.truck.pos, d.mover.pos));
            if (d.tanker && !d.held && !d.stacked) Check(Away(d.truck.pos, d.mover.pos) > 3.3f, "truck and transporter meet", d.truck.pos.x, d.truck.pos.z);
            const Vector2 h = ops::CraneSpot(d.craneYaw);
            if (d.craneLoad && !d.held && !d.stacked)
            {
                const float r = hypotf(h.x - d.ship.pos.x, h.y - d.ship.pos.z);
                crane = std::min(crane, r);
                if (d.hook - 3.0f < 13.5f) Check(r > 3.2f, "a ring swings into the ship", r, d.craneYaw);
            }
            if (towers) Check(!d.held && !d.stacked && Away(d.ship.pos, {site::PAD1_X, 0, site::PAD1_Z}) > 14.0f, "the pad of the second tower is not clear", d.ship.pos.x, d.ship.pos.z);
            rollouts += d.step == ops::DRIVE_OUT && was.step == ops::DOOR_UP; stacked += d.stacked && !was.stacked && was.step == ops::SET_DOWN; burns += d.burn > 0.1f && was.burn <= 0.1f;
            tankers += d.hose > 0.5f && was.hose <= 0.5f; moves += d.rings[0] + d.rings[1] == 4 && was.craneLoad;
            Check(d.door[1] > 0.95f || (d.mover.pos.z > -78.0f || d.mover.pos.z < -86.5f), "through a shut door", d.door[1], d.mover.pos.z);
            was = d;
        }
        printf("day %d%s%s: %d rollouts, %d times stacked, %d engine tests, %d tankers, %d rings; truck and transporter never closer than %.1f, ring and ship %.1f\n",
               run + 1, towers ? " (second tower)" : "", presses ? " (buttons pressed)" : "", rollouts, stacked, burns, tankers, moves, nearest, crane);
        Check(rollouts >= 10 && burns >= 40 && tankers >= 8 && moves >= 80, "not much of a working day");
        Check(towers ? stacked == 0 : stacked >= 10, "stacking", (float)stacked);
    }

    // ---------- a countdown at any moment ----------
    float worst = 0.0f, road = 0.0f;
    int still = 0;
    for (int n = 0; n < 240; ++n)
    {
        ops::Restart();
        const float before = n * 1.7f;
        for (float t = 0.0f; t < before; t += 0.05f) ops::Update(0.05f, -1.0f, n % 5 == 4);
        ops::Day was = ops::Now();
        float quiet = 0.0f;
        for (float t = 0.0f; t < 240.0f; t += 0.05f)
        {
            ops::Update(0.05f, t, n % 5 == 4);
            const ops::Day &d = ops::Now();
            const float moved = Away(d.ship.pos, was.ship.pos) + fabsf(d.ship.pos.y - was.ship.pos.y) + fabsf(d.hook - was.hook) + fabsf(d.craneYaw - was.craneYaw) + fabsf(d.arms.carriage - was.arms.carriage);
            if (moved > 1e-4f) quiet = t;
            if (t > 1.5f) Check(d.burn < 0.02f, "an engine test during a countdown", t, d.burn);
            if (d.tanker) road = std::max(road, t);
            if (t > 6.0f) Check(d.gate[1] < 0.02f && d.gate[2] < 0.02f, "a road is open", t);
            was = d;
        }
        const ops::Day &d = ops::Now();
        Check(!d.held && !d.craneLoad, "something still hangs in the air", before);
        Check(d.stacked || Away(d.ship.pos, {0, 0, 0}) > 59.0f, "the ship waits too close to the rocket", d.ship.pos.x, d.ship.pos.z);
        worst = std::max(worst, quiet);
        still += quiet < 10.0f;
        // And afterwards the work goes on.
        const ops::Step s = d.step;
        const float at = Away(d.ship.pos, {0, 0, 0});
        bool on = false;
        for (float t = 0.0f; t < 90.0f && !on; t += 0.05f) { ops::Update(0.05f, -1.0f, n % 5 == 4); on = ops::Now().step != s || fabsf(Away(ops::Now().ship.pos, {0, 0, 0}) - at) > 0.5f; }
        Check(on, "after the flight nobody goes back to work", before, (float)s);
    }
    printf("240 countdowns: %d times all is still at liftoff, the last thing comes to rest after %.0f s, the last tanker is gone after %.0f s\n", still, worst, road);
    printf(bad ? "FAILED: %d\n" : "ALL GOOD\n", bad);
    return bad ? 1 : 0;
}
