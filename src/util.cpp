// Small math helpers, thrust, the suicide-burn controller and a custom 3D camera mode.

#include "config.h"
#include "util.h"
#include "raymath.h"

float ClampF(float x, float a, float b)
{
    return std::max(a, std::min(x, b));
}

float SmoothAlpha(float speed, float dt)
{
    return 1.0f - expf(-speed * dt);
}

float LerpF(float a, float b, float t)
{
    return a + (b - a) * t;
}

float Smooth01(float p)
{
    p = ClampF(p, 0.0f, 1.0f);
    return p * p * (3.0f - 2.0f * p);
}

float HandThrust(float key, float hold)
{
    if (key >= 1.0f) return 1.0f;
    if (key <= -1.0f) return 0.0f;
    const float k = ClampF((fabsf(key) - 0.1f) / 0.9f, 0.0f, 1.0f);
    return key > 0.0f ? hold + (1.0f - hold) * k : hold * (1.0f - k);
}

float RandF(float a, float b)
{
    return a + (b - a) * ((float)GetRandomValue(0, 10000) / 10000.0f);
}

Vector3 VAdd(Vector3 a, Vector3 b)
{
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}

Vector3 VLerp(Vector3 a, Vector3 b, float t)
{
    return {LerpF(a.x, b.x, t), LerpF(a.y, b.y, t), LerpF(a.z, b.z, t)};
}

Vector3 RotatePoint(Vector3 p, float centerY, float angle)
{
    float dy = p.y - centerY;
    float c = cosf(angle);
    float s = sinf(angle);

    return {
        p.x * c + dy * s,
        centerY - p.x * s + dy * c,
        p.z
    };
}

// BeginMode3D with our own near/far planes. raylib's default near plane (0.01)
// causes heavy z-fighting on the hull details; near = 1.0 fixes it.
static float g_shiftX = 0.0f, g_shiftY = 0.0f;
void ShiftPicture(float x, float y) { g_shiftX = x; g_shiftY = y; }

void BeginMode3DEx(Camera3D cam, float nearP, float farP)
{
    rlDrawRenderBatchActive();

    rlMatrixMode(RL_PROJECTION);
    rlPushMatrix();
    rlLoadIdentity();

    float aspect = (float)GetScreenWidth() / (float)GetScreenHeight();
    Matrix proj = MatrixPerspective(cam.fovy * DEG2RAD, aspect, nearP, farP);
    proj.m8 -= g_shiftX; proj.m9 -= g_shiftY;
    float16 pm = MatrixToFloatV(proj);
    rlMultMatrixf(pm.v);

    rlMatrixMode(RL_MODELVIEW);
    rlLoadIdentity();
    Matrix view = MatrixLookAt(cam.position, cam.target, cam.up);
    float16 vm = MatrixToFloatV(view);
    rlMultMatrixf(vm.v);

    rlEnableDepthTest();
}

float ShipMaxAccel(float fuel)
{
    // Ship gets lighter as it burns fuel.
    return SHIP_THRUST * (1.0f + 0.5f * (1.0f - fuel / 100.0f));
}

Color LerpColor(Color a, Color b, float t)
{
    t = ClampF(t, 0.0f, 1.0f);
    return {(unsigned char)LerpF((float)a.r, (float)b.r, t),
            (unsigned char)LerpF((float)a.g, (float)b.g, t),
            (unsigned char)LerpF((float)a.b, (float)b.b, t), 255};
}

float Hash01(unsigned int n)
{
    n = n * 747796405u + 2891336453u;
    n = ((n >> ((n >> 28) + 4)) ^ n) * 277803737u;
    n = (n >> 22) ^ n;
    return (float)(n & 0xFFFFFF) / 16777216.0f;
}

static double g_scene = 0.0;
double SceneTime() { return g_scene; }
void AdvanceSceneTime(float dt) { g_scene += dt; }
