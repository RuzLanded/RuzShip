#pragma once

// Vehicles and buildings made outside the game (assets/models/*.bin, see tools/models/pack.py).
//
// The file holds three levels of detail. Every part has a paint, moves with one joint or stays where it is, and every
// corner has a colour and, in the alpha channel, how much light of the sky reaches it.

#include "raylib.h"
#include <vector>

enum PackedPaint { PP_STEEL, PP_SHIELD, PP_TILE, PP_FELT, PP_TRIM, PP_BRIGHT, PP_DARK, PP_BELL, PP_PIPE, PP_FIN, PP_BOOSTER, PP_ARM, PP_TOWER, PP_DECK, PP_YELLOW, PP_CONCRETE, PP_LAMP, PP_COUNT };

struct PackedPart
{
    int lod = 0, paint = 0, joint = -1, engines = 0, band = 0;
    Mesh mesh{};                        // on the graphics card only; the indices stay, raylib asks for them
    Vector3 low{}, high{};
};
struct PackedJoint { Vector3 at, axis; };
struct PackedGroup                      // what moves together, or one slice of what does not: it is drawn in one level of detail
{
    int joint = -1, band = 0;
    Vector3 low{}, high{};
    std::vector<int> parts[3];
};
struct PackedModel
{
    std::vector<PackedJoint> joints;
    std::vector<PackedPart> parts;
    std::vector<PackedGroup> groups;
};

// joints: how many matrices the caller hands to DrawPacked. It can be more than the file has hinges: the payload door and the
// engines move without one. false: not there, or damaged.
bool LoadPacked(const char *file, PackedModel &out, int joints);
void UnloadPacked(PackedModel &m);

struct SurfaceLook;
// Draws every slice in the detail its distance asks for, and leaves out what is not in the picture. joints: one matrix each.
// dress: fills in how a paint looks right now. kind: see SolidKind. finer > 1: more detail than usual.
void DrawPacked(const PackedModel &m, const Matrix &place, const Matrix *joints, int kind, float fade, void (*dress)(const PackedPart &, SurfaceLook &, const void *), const void *with, float finer = 1.0f);