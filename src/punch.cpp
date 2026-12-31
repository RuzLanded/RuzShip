// Camera kicks, slow motion and shock rings, see punch.h.

#include "punch.h"
#include "util.h"
#include "raymath.h"

void Hit(Punch &p, float power, float side)
{
    if (!p.on) return;
    p.zoomV -= 62.0f * power;            // a short jump towards it
    p.tiltV += 0.95f * power * side;
}

void SlowDown(Punch &p, float rate, float seconds)
{
    if (!p.on) return;
    p.slow = rate; p.slowT = p.slowFor = seconds;
}

void Ring(Punch &p, Vector3 at, float power)
{
    if (!p.on) return;
    p.ringAt = at; p.ringPower = power; p.ringT = 0.0f;
}

void Calm(Punch &p)
{
    const bool on = p.on;
    p = Punch{};
    p.on = on;
}

float PunchTime(Punch &p, float dt)
{
    if (p.freeze > 0.0f) { p.freeze -= dt; return 0.0f; }
    if (p.slowT <= 0.0f) return 1.0f;
    p.slowT -= dt;
    // Down at once, back gently over the last part.
    return LerpF(1.0f, p.slow, Smooth01(p.slowT / (0.45f * p.slowFor)));
}

void UpdatePunch(Punch &p, float dt, float hull, float g)
{
    // Steps small enough for the springs, whatever the frame rate.
    const int n = std::max(1, (int)ceilf(dt / 0.008f));
    const float h = std::min(dt, 0.1f) / n;
    auto spring = [&](float &x, float &v, float to, float stiff, float damp) { v += (stiff * stiff * (to - x) - 2.0f * damp * stiff * v) * h; x += v * h; };
    for (int i = 0; i < n; ++i)
    {
        spring(p.zoom, p.zoomV, 0.0f, 11.0f, 0.42f);
        spring(p.tilt, p.tiltV, 0.0f, 9.0f, 0.34f);
        spring(p.drop, p.dropV, p.on ? ClampF(g - 1.0f, -0.6f, 2.5f) : 0.0f, 6.0f, 0.55f);
        spring(p.swing, p.swingV, p.on ? hull : 0.0f, 3.4f, 0.62f);
    }
    p.zoom = ClampF(p.zoom, -11.0f, 8.0f);
    p.tilt = ClampF(p.tilt, -0.12f, 0.12f);
    p.flash *= expf(-7.0f * dt);
    p.ringT += dt;
}

void PunchCamera(const Punch &p, Camera3D &camera)
{
    if (!p.on) return;
    camera.fovy *= 1.0f + 0.0125f * p.zoom;
    const float roll = p.tilt;
    if (fabsf(roll) < 0.0002f) return;
    const Vector3 ahead = Vector3Normalize(Vector3Subtract(camera.target, camera.position)), side = Vector3Normalize(Vector3CrossProduct(ahead, camera.up)), up = Vector3CrossProduct(side, ahead);
    camera.up = Vector3Add(Vector3Scale(up, cosf(roll)), Vector3Scale(side, sinf(roll)));
}

Vector4 PunchRing(const Punch &p, const Camera3D &camera, float originY, float aspect)
{
    if (p.ringT > 0.9f || p.ringPower <= 0.0f) return {0, 0, 0, 0};
    const Vector3 F = Vector3Normalize(Vector3Subtract(camera.target, camera.position)), S = Vector3Normalize(Vector3CrossProduct(F, camera.up)), U = Vector3CrossProduct(S, F);
    const Vector3 d = {p.ringAt.x - camera.position.x, p.ringAt.y - originY - camera.position.y, p.ringAt.z - camera.position.z};
    const float z = Vector3DotProduct(d, F), t = tanf(camera.fovy * 0.5f * DEG2RAD), reach = 70.0f * powf(p.ringT, 0.75f);
    if (z < 1.0f || reach > z * 0.96f) return {0, 0, 0, 0};
    return {0.5f + 0.5f * Vector3DotProduct(d, S) / (z * t * aspect), 0.5f + 0.5f * Vector3DotProduct(d, U) / (z * t), 0.5f * reach / (z * t), 0.55f * p.ringPower * expf(-p.ringT * 4.2f)};
}
