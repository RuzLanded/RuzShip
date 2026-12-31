#pragma once

// Solid scene geometry, collected into GPU buffers instead of being sent to the
// graphics card again every frame.
//
// The scenery code still reads like plain raylib drawing (cubes, cylinders,
// spheres). Between BeginStatic / EndStatic everything that never moves is baked
// into one mesh; between BeginFrame / EndFrame only the parts marked with a
// geo::Moving scope are collected. Both meshes carry normals, so the world shader
// can light them and the shadow pass can reuse them.

#include "config.h"

namespace geo
{
void BeginStatic();
void EndStatic();
void BeginFrame();
void EndFrame();
void Unload();

// Everything between these two becomes a mesh of its own, whether it moves or not. The caller unloads it.
void BeginOwn();
Mesh EndOwn();

// Everything drawn while one of these is alive moves (or changes) every frame.
struct Moving
{
    Moving();
    ~Moving();
    bool prev;
};

// Everything drawn while one of these is alive glows by itself (lamps).
struct Glowing
{
    explicit Glowing(float amount);
    ~Glowing();
    float prev;
};

// What a surface is made of; the world shader draws the detail (see WORLD_FS).
enum Skin { PLAIN = 0, CLADDING, GLASS, STEEL_SKIN, TANK, CONCRETE_SKIN, SOLAR, PAINT_SKIN, LIT, ROOFING };
struct Surface
{
    explicit Surface(int skin);
    ~Surface();
    int prev;
};

void Cube(Vector3 center, float w, float h, float l, Color c);
void Prism(const Vector2 *side, int n, float z0, float z1, Color c);   // convex outline (x, y), anticlockwise, drawn out along z
void Lathe(Vector3 base, const Vector2 *rim, int n, int sides, Color c, bool inside = false);     // rim = (radius, height), from the bottom up
void Cylinder(Vector3 base, float rTop, float rBottom, float h, int slices, Color c);
void CylinderEx(Vector3 a, Vector3 b, float ra, float rb, int sides, Color c);
void Beam(Vector3 a, Vector3 b, float w, float h, Color c);   // box from a to b, h = upright side
void SphereEx(Vector3 center, float r, int rings, int slices, Color c);
void Sphere(Vector3 center, float r, Color c);

void Triangle(const Vector3 p[3], const Vector3 n[3], const Color c[3]);
bool Collecting();      // false when shapes drawn now would be thrown away

bool OutOfView(const BoundingBox &b, const Matrix &m);      // m = place, view and projection in one
int StaticTriangles();
void DrawStaticMesh(Material &m, Matrix xf);     // only the parts in view
void DrawMovingMesh(Material &m, Matrix xf);
}
