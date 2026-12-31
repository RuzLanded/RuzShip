// The see-through rocket and its label.

#include "ghost_draw.h"
#include "renderer.h"
#include "ui.h"
#include "util.h"
#include "raymath.h"

namespace
{
const Color HOLO = {96, 214, 255, 255};
const float HEIGHT_OF[GHOST_BOTH] = {BOOSTER_HEIGHT, SHIP_HEIGHT};

Vector3 Middle(const GhostFrame &f, int which) { return {f.x, f.y + 0.5f * HEIGHT_OF[which], f.z}; }

// How clearly it is seen: not on top of the real one, and not for long after its flight.
float Strength(const Simulation &s, int which, const GhostFrame &g, float left)
{
    const GhostFrame me = ghost::Now(s, which);
    const float apart = Vector3Distance(Middle(g, which), Middle(me, which)) + 3.0f * fabsf(g.pitch - me.pitch);
    return Smooth01((apart - 0.7f) / 1.8f) * (1.0f - Smooth01((left - 2.5f) / 1.5f)) * (1.0f - Smooth01((apart - 500.0f) / 300.0f));
}
} // namespace

void DrawGhosts(const VehicleModels &models, const Simulation &s, float originY, float now)
{
    for (int i = 0; i < GHOST_BOTH; ++i)
    {
        GhostFrame g;
        float left;
        if (!ghost::At(s, i, g, left)) continue;
        const float k = Strength(s, i, g, left);
        if (k < 0.01f) continue;
        VehicleLook look;
        look.coarse = true;
        look.holo = k;
        const float base = g.y - originY, mid = base + 0.5f * HEIGHT_OF[i];
        const float spread[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        look.fins = spread;
        rlPushMatrix();
        rlTranslatef(g.x, mid, g.z);
        rlRotatef(-g.heading * RAD2DEG, 0.0f, 1.0f, 0.0f);
        rlRotatef(-g.pitch * RAD2DEG, 0.0f, 0.0f, 1.0f);
        rlRotatef(g.roll * RAD2DEG, 0.0f, 1.0f, 0.0f);
        rlTranslatef(0.0f, -mid, 0.0f);
        if (i == GHOST_BOOSTER) DrawBoosterModel(models, base, mid, 0.0f, look);
        else DrawStarshipModel(models, base, look);
        rlPopMatrix();
        if (g.burn > 0.05f)         // its engines
        {
            const float c = cosf(g.heading), sn = sinf(g.heading), dx = -sinf(g.pitch), dy = -cosf(g.pitch), half = 0.5f * HEIGHT_OF[i];
            for (int j = 0; j < 7; ++j)
            {
                const float d = half + 0.4f + 0.75f * j, w = (0.85f + 0.15f * sinf(now * 40.0f + j * 2.1f)) * (1.0f - 0.12f * j);
                render::Glow({g.x + dx * d * c, g.y + half + dy * d, g.z + dx * d * sn}, 1.5f - 0.08f * j, HOLO, 0.30f * k * g.burn * w);
            }
        }
    }
}

void DrawGhostNames(const Simulation &s, const Camera3D &cam, float originY, int watching, int sw, int sh, int bottom)
{
    const Vector3 ahead = Vector3Normalize(Vector3Subtract(cam.target, cam.position));
    auto seen = [&](Vector3 p, Vector2 &at)
    {
        p.y -= originY;
        if (Vector3DotProduct(Vector3Subtract(p, cam.position), ahead) < 1.0f) return false;
        at = GetWorldToScreenEx(p, cam, sw, sh);
        return at.x > 20.0f && at.x < sw - 20.0f && at.y > 30.0f && at.y < bottom - 10.0f;
    };
    for (int i = 0; i < GHOST_BOTH; ++i)
    {
        GhostFrame g;
        float left;
        if (watching == 2 - i || !ghost::At(s, i, g, left)) continue;       // the camera is with the other one
        const GhostFrame me = ghost::Now(s, i);
        const float k = Strength(s, i, g, left);
        if (k < 0.05f) continue;
        const float up = 10.0f * (g.y - me.y), side = 10.0f * sqrtf((g.x - me.x) * (g.x - me.x) + (g.z - me.z) * (g.z - me.z));
        const std::string where = left > 0.0f ? "ALREADY DOWN" : (fabsf(up) > side ? TextFormat("%.0f M %s", fabsf(up), up > 0.0f ? "ABOVE YOU" : "BELOW YOU") : TextFormat("%.0f M BESIDE YOU", side));
        const std::string name = ghost::Best() > 0 ? TextFormat("%s   %d", ghost::Name(), ghost::Best()) : ghost::Name();
        // A tag next to it, on the side away from the real one; at the top of the picture when it is out of sight.
        const int w = std::max(UiMeasure(name.c_str(), 15), UiMeasure(where.c_str(), 13)) + 24, h = 42;
        Vector2 at{}, own{sw * 0.5f, 0.0f};
        const bool there = seen(Middle(g, i), at);
        seen(Middle(me, i), own);
        const bool toLeft = at.x < own.x;
        int x = (sw - w) / 2, y = 112;
        if (there)
        {
            const float reach = 26.0f + 0.5f * HEIGHT_OF[i] * fabsf(sinf(g.pitch)) * sh / (2.0f * tanf(cam.fovy * 0.5f * DEG2RAD) * std::max(Vector3Distance(cam.position, {g.x, g.y - originY, g.z}), 1.0f));
            x = std::min(std::max((int)(toLeft ? at.x - reach - w : at.x + reach), 12), sw - w - 12);
            y = std::min(std::max((int)at.y - h / 2, 104), bottom - h - 12);
        }
        DrawRectangle(x, y, w, h, Fade(Color{8, 12, 18, 255}, 0.66f * k));
        DrawRectangle(there && toLeft ? x + w - 3 : x, y, 3, h, Fade(HOLO, k));
        UiText(name.c_str(), x + 12, y + 6, 15, Fade(HOLO, k));
        UiText(where.c_str(), x + 12, y + 24, 13, Fade(WHITE, 0.9f * k));
    }
}
