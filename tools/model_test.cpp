// Do the three big models load? If one does not, the game quietly uses a simple one, and nobody notices for a while.
// Run it in the folder with assets. Needs a graphics card, opens no window.
#include "model_file.h"
#include "raylib.h"
#include <cstdio>

int main()
{
    SetTraceLogLevel(LOG_ERROR);
    SetConfigFlags(FLAG_WINDOW_HIDDEN);
    InitWindow(320, 200, "model test");
    const struct { const char *file; int joints, parts; } MODELS[3] = {{"assets/models/starship.bin", 6, 149}, {"assets/models/superheavy.bin", 6, 134}, {"assets/models/tower.bin", 4, 78}};
    int bad = 0;
    for (const auto &w : MODELS)
    {
        PackedModel m;
        const bool ok = LoadPacked(w.file, m, w.joints);
        int tris[3] = {0, 0, 0};
        for (const PackedPart &p : m.parts) tris[p.lod] += p.mesh.triangleCount;
        const bool good = ok && (int)m.parts.size() == w.parts && tris[0] > tris[1] && tris[1] > tris[2] && tris[2] > 0;
        printf("%-30s %3d parts, triangles near %d, middle %d, far %d   %s\n", w.file, (int)m.parts.size(), tris[0], tris[1], tris[2], good ? "ok" : "BAD");
        bad += !good;
        PackedModel none;
        if (LoadPacked(w.file, none, 1)) { printf("   a model with more joints than there is room for was let in: BAD\n"); ++bad; }
    }
    CloseWindow();
    printf("%s\n", bad ? "NOT GOOD" : "ALL GOOD");
    return bad ? 1 : 0;
}