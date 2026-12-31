// What the three special missions put on the screen: the stand and the circle of the high-altitude
// test, the lever and the green line of the static fire, the first picture of the space telescope.

#include "missions_draw.h"
#include "missions.h"
#include "approach.h"
#include "geo.h"
#include "pad.h"
#include "starbase_parts.h"
#include "ui.h"

using namespace parts;

// ------------------------------------------------------------------ next to the beach
void DrawHopSite()
{
    {
        At at(HOP_PAD_X, G, 0.0f);
        geo::Surface skin(geo::CONCRETE_SKIN);
        const float top = HOP_PAD_TOP - G;
        auto flat = [top](float r0, float r1, float up, Color c)
        {
            const Vector2 rim[2] = {{r1, top + up}, {r0, top + up}};
            geo::Lathe({0, 0, 0}, rim, 2, 64, c);
        };
        const Vector2 edge[2] = {{HOP_PAD_R + 0.12f, 0.0f}, {HOP_PAD_R, top}};
        geo::Lathe({0, 0, 0}, edge, 2, 64, {136, 133, 126, 255});
        flat(0.01f, HOP_PAD_R, 0.0f, {150, 147, 140, 255});
        flat(0.01f, 2.6f, 0.006f, {96, 92, 88, 255});               // where others have stood
        flat(5.55f, 5.95f, 0.010f, {226, 228, 228, 255});
        flat(3.10f, 3.28f, 0.010f, {226, 228, 228, 255});
        for (int i = 0; i < 4; ++i)
        {
            const float a = 0.785f + 1.5708f * i;
            geo::Beam({3.4f * cosf(a), top + 0.006f, 3.4f * sinf(a)}, {5.4f * cosf(a), top + 0.006f, 5.4f * sinf(a)}, 0.26f, 0.012f, {226, 228, 228, 255});
        }
        geo::Surface plain(geo::PLAIN);
        for (int i = 0; i < 16; ++i)
        {
            const float a = 0.3927f * i;
            DrawCylinder({(HOP_PAD_R + 0.45f) * cosf(a), 0.0f, (HOP_PAD_R + 0.45f) * sinf(a)}, 0.05f, 0.07f, 0.16f, 8, STEEL_DK);
            geo::Glowing on(1.0f);
            DrawSphereEx({(HOP_PAD_R + 0.45f) * cosf(a), 0.19f, (HOP_PAD_R + 0.45f) * sinf(a)}, 0.055f, 4, 8, i & 1 ? Color{255, 176, 80, 255} : Color{255, 246, 224, 255});
        }
    }
    At at(HOP_STAND_X, G, 0.0f);
    {
        geo::Surface skin(geo::CONCRETE_SKIN);
        Slab(-2.6f, 2.6f, 0.0f, 0.08f, -2.6f, 2.6f, CONCRETE);
        Slab(-7.0f, -2.6f, 0.0f, 0.03f, -0.8f, 0.8f, {120, 118, 112, 255});
    }
    {
        rlPushMatrix(); rlTranslatef(0, 0.06f, 0);
        Stand(HOP_STAND_TOP - G - 0.06f, STEEL_MD);
        rlPopMatrix();
    }
    // A mast with the pipes that fill it, and what they come from.
    Lattice({-2.1f, 0.08f, -2.1f}, {-2.1f, 5.6f, -2.1f}, 0.5f, 9, 0.045f, STEEL_MD, 0.0f);
    Pipe({{-2.1f, 0.3f, -5.4f}, {-2.1f, 0.3f, -2.5f}, {-2.1f, 2.4f, -2.45f}, {-1.45f, 2.4f, -1.5f}}, 0.06f, LOX_BLUE);
    Pipe({{-1.8f, 0.3f, -5.4f}, {-1.8f, 0.3f, -2.5f}, {-1.8f, 2.9f, -2.45f}, {-1.3f, 2.9f, -1.5f}}, 0.06f, CH4_RED);
    for (int i = 0; i < 2; ++i)
    {
        geo::Surface skin(geo::TANK);
        const Vector2 rim[6] = {{0.02f, 0.0f}, {0.46f, 0.12f}, {0.52f, 0.34f}, {0.52f, 2.3f}, {0.44f, 2.52f}, {0.02f, 2.62f}};
        rlPushMatrix(); rlTranslatef(-3.2f, 0.62f, -5.8f - 1.35f * i); rlRotatef(-90.0f, 0, 0, 1);
        geo::Lathe({0, 0, 0}, rim, 6, 20, TANK_WHITE);
        rlPopMatrix();
    }
    for (int i = 0; i < 2; ++i) for (float x : {-2.6f, -1.2f}) DrawCube({x, 0.10f, -5.8f - 1.35f * i}, 0.20f, 0.20f, 0.8f, STEEL_DK);
    for (int s = -1; s <= 1; s += 2)        // two lamps look at the ship
    {
        Bar({2.3f, 0.08f, s * 2.3f}, {2.3f, 1.1f, s * 2.3f}, 0.06f, GALV);
        geo::Glowing on(1.2f);
        DrawCube({2.24f, 1.15f, s * 2.24f}, 0.10f, 0.16f, 0.22f, LAMP);
    }
}

void DrawHopLegs(const Simulation &s)
{
    if (!TestHop(s) || s.shipCrashed || fabsf(s.shipPitch) > 0.5f || s.shipY > 90.0f || s.hopStep < 2) return;
    const float k = s.shipSplashed ? 1.0f : Smooth01((60.0f - s.shipY) / 35.0f);
    if (k <= 0.01f) return;
    const ShipPlace p = PlaceOf(s);
    rlPushMatrix();
    rlTranslatef(p.x, s.shipY + SHIP_HEIGHT * 0.5f, p.z);
    rlRotatef(p.lean * RAD2DEG, p.kx, p.ky, 0);
    rlRotatef(-s.shipPitch * RAD2DEG, 0, 0, 1);
    rlTranslatef(0, -SHIP_HEIGHT * 0.5f, 0);
    for (int i = 0; i < 6; ++i)
    {
        const float a = MY_PI / 3.0f * i + 0.3f, r = LerpF(0.86f, 1.12f, k), y = LerpF(0.10f, -HOP_LEGS + 0.03f, k);
        const Vector3 hip = {0.96f * cosf(a), 0.10f, 0.96f * sinf(a)}, foot = {r * cosf(a), y, r * sinf(a)};
        Bar(hip, foot, 0.09f, STEEL_MD);
        DrawCylinder({foot.x, foot.y - 0.03f, foot.z}, 0.11f, 0.13f, 0.05f, 10, STEEL_DK);
    }
    rlPopMatrix();
}

// ------------------------------------------------------------------ the lever
void DrawFirePanel(const Simulation &s, int sw, int bottom)
{
    if (!StaticFire(s) || (!s.counting && !s.fireDone) || s.fireT < -4.5f) return;
    const float k = ClampF(std::min(sw / 1280.0f, bottom / 560.0f), 0.7f, 1.5f), w = 560.0f * k, h = 104.0f * k, x = 0.5f * (sw - w), hint = 25.0f * k * (1.0f - Smooth01((s.fireT - 4.0f) / 0.6f)), y = bottom - h - 14.0f * k - hint;
    const float in = Smooth01((s.fireT + 4.5f) / 0.8f), t = s.counting ? s.fireT : std::min(s.fireT, FIRE_TIME);
    DrawRectangleRounded({x - 12 * k, y - 26 * k, w + 24 * k, h + 36 * k + hint}, 0.06f, 6, Fade(Color{6, 9, 13, 255}, 0.66f * in));
    BoldText("THRUST", x, y - 13 * k, 9.5f * k, Fade(WHITE, 0.62f * in));
    const float now = s.boosterThrottle, off = now - FireGoal(std::max(t, 0.0f));
    const bool live = s.counting && t > 0.0f, good = fabsf(off) <= FIRE_BAND;
    const char *say = s.fireStopped ? "SHUT DOWN" : s.fireDone ? "ENGINES OFF" : t < 0.0f ? "ALL 33 ARE LIGHTING" : good ? "ON THE LINE" : off > 0.0f ? "TOO MUCH" : "MORE THRUST";
    BoldText(say, x + 0.5f * w, y - 13 * k, 11.0f * k, Fade(s.fireStopped ? UI_BAD : !live ? WHITE : good ? UI_GOOD : UI_WARN, in), ALIGN_CENTER);
    BoldText(TextFormat("%d%%", FirePoints(s)), x + w, y - 13 * k, 11.0f * k, Fade(WHITE, 0.85f * in), ALIGN_RIGHT);

    // The plan comes from the right; the line of now stands still.
    const float seen = 6.2f, line = x + 0.24f * w;
    auto X = [&](float when) { return line + (when - t) / seen * w; };
    auto Y = [&](float thrust) { return y + h * (1.0f - ClampF((thrust - 0.12f) / 0.98f, 0.0f, 1.0f)); };
    for (float g : {0.25f, 0.50f, 0.75f, 1.00f})
    {
        DrawRectangle((int)x, (int)Y(g), (int)w, 1, Fade(WHITE, 0.13f * in));
        BoldText(TextFormat("%.0f", g * 100.0f), x + 3 * k, Y(g) - 6 * k, 6.5f * k, Fade(WHITE, 0.40f * in));
    }
    BeginScissorMode((int)x, (int)(y - 4), (int)w, (int)(h + 8));
    const int N = 64;
    for (int i = 0; i < N; ++i)
    {
        const float a = t + seen * ((float)i / N - 0.24f), b = a + seen / N;
        if (b < 0.0f || a > FIRE_TIME) continue;
        const float ga = FireGoal(a), gb = FireGoal(b), dim = a < t ? 0.35f : 1.0f;
        SoftQuad({X(a), Y(ga + FIRE_BAND)}, {X(b) + 0.6f, Y(gb + FIRE_BAND)}, {X(b) + 0.6f, Y(gb - FIRE_BAND)}, {X(a), Y(ga - FIRE_BAND)}, Fade(UI_GOOD, 0.34f * dim * in));
        SoftLine({X(a), Y(ga)}, {X(b), Y(gb)}, 1.8f * k, Fade(UI_GOOD, 0.85f * dim * in));
    }
    // What the thrust was a moment ago.
    static float past[96] = {}, when[96] = {};
    static int at = 0;
    if (t < 0.0f) for (float &p : when) p = -99.0f;
    if (live && t - when[(at + 95) % 96] > 0.02f) { past[at] = now; when[at] = t; at = (at + 1) % 96; }
    if (live) for (int i = 0; i + 1 < 96; ++i)
    {
        const int p = (at + i) % 96, q = (at + i + 1) % 96;
        if (when[p] > -1.0f && when[q] > when[p] && when[q] - when[p] < 0.4f) SoftLine({X(when[p]), Y(past[p])}, {X(when[q]), Y(past[q])}, 2.0f * k, Fade(WHITE, 0.55f * in));
    }
    EndScissorMode();
    DrawRectangle((int)line, (int)y, std::max((int)k, 1), (int)h, Fade(WHITE, 0.35f * in));
    const Vector2 dot = {line, Y(now)};
    DrawCircleGradient(dot, 20 * k, Fade(good ? UI_GOOD : UI_WARN, 0.40f * in), Fade(good ? UI_GOOD : UI_WARN, 0.0f));
    SoftDisc(dot, 6.5f * k, Fade(WHITE, in));
    if (s.counting && hint > 20.0f * k)
        UiTextCentered(pad::Say("{HOLD <RT>: THE FURTHER, THE MORE THRUST|UP AND DOWN: THRUST}     KEEP THE DOT ON THE GREEN LINE"), sw / 2, (int)(y + h + 6 * k), (int)(16 * k), Fade(WHITE, 0.92f * in));
}

// ------------------------------------------------------------------ first light
void DrawFirstLight(const Simulation &s, int sw, int sh)
{
    const float age = ScopeAge(s) - SCOPE_OPEN;
    if (age < 0.0f || age > SCOPE_TIME - SCOPE_OPEN + 1.0f) return;
    const float in = Smooth01(age / 0.7f) * (1.0f - Smooth01((age - (SCOPE_TIME - SCOPE_OPEN)) / 1.0f)), size = std::min(0.44f * sh, 0.34f * sw), k = size / 320.0f;
    const Rectangle box = {26 * k, 0.5f * sh - 0.62f * size, size, size};
    const float seen = ClampF((age - 0.6f) / 3.2f, 0.0f, 1.0f) * size;       // it comes in line by line
    DrawRectangleRec({box.x - 8 * k, box.y - 34 * k, size + 16 * k, size + 66 * k}, Fade(Color{6, 9, 13, 255}, 0.80f * in));
    BoldText("FIRST LIGHT", box.x, box.y - 17 * k, 12 * k, Fade(UI_GOOD, in));
    BoldText("10 000 GALAXIES", box.x + size, box.y - 17 * k, 9 * k, Fade(WHITE, 0.55f * in), ALIGN_RIGHT);
    UiTextCentered("LIGHT THAT HAS TRAVELLED 13 BILLION YEARS", (int)(box.x + 0.5f * size), (int)(box.y + size + 9 * k), std::max((int)(13 * k), 10), Fade(WHITE, 0.72f * in));
    DrawRectangleRec(box, Fade(Color{2, 3, 7, 255}, in));
    BeginScissorMode((int)box.x, (int)box.y, (int)size, (int)seen);
    auto R = [&](int i, int n) { return Hash01(s.anomalySeed * 13u + (unsigned)i * 31u + (unsigned)n * 7919u); };
    const Color tint[5] = {{255, 214, 170, 255}, {255, 176, 120, 255}, {214, 226, 255, 255}, {255, 132, 96, 255}, {250, 240, 220, 255}};
    for (int i = 0; i < 300; ++i)           // far away: smudges of light, seen from every side
    {
        const Vector2 p = {box.x + size * R(i, 1), box.y + size * R(i, 2)};
        const float big = (0.7f + 3.6f * powf(R(i, 3), 6.0f)) * k, a = MY_PI * R(i, 4), flat = 0.25f + 0.7f * R(i, 5);
        const Color c = tint[(int)(R(i, 6) * 4.99f)];
        const Vector2 d = {cosf(a) * big * (1.0f - flat) * 2.2f, sinf(a) * big * (1.0f - flat) * 2.2f};
        SoftLine({p.x - d.x, p.y - d.y}, {p.x + d.x, p.y + d.y}, big * 1.3f, Fade(c, (0.30f + 0.45f * R(i, 7)) * in));
        if (big > 1.4f * k) SoftDisc(p, big * 0.55f, Fade(LerpColor(c, WHITE, 0.5f), 0.8f * in));
    }
    for (int g = 0; g < 5; ++g)             // a few near ones with arms
    {
        const Vector2 p = {box.x + size * (0.12f + 0.76f * R(g, 11)), box.y + size * (0.12f + 0.76f * R(g, 12))};
        const float r = (9.0f + 17.0f * R(g, 13)) * k, tilt = MY_PI * R(g, 14), flat = 0.35f + 0.6f * R(g, 15), turn = 6.28f * R(g, 16);
        DrawCircleGradient(p, r * 0.9f, Fade(Color{255, 214, 170, 255}, 0.34f * in), Fade(Color{255, 160, 110, 255}, 0.0f));
        for (int arm = 0; arm < 2; ++arm)
            for (int i = 0; i < 26; ++i)
            {
                const float u = i / 25.0f, a = turn + arm * MY_PI + 4.2f * u, q = r * (0.10f + 0.90f * u);
                const Vector2 e = {q * cosf(a), q * sinf(a) * flat}, at = {p.x + e.x * cosf(tilt) - e.y * sinf(tilt), p.y + e.x * sinf(tilt) + e.y * cosf(tilt)};
                SoftDisc(at, (1.7f - 0.9f * u) * k, Fade(LerpColor(Color{255, 206, 160, 255}, Color{150, 186, 255, 255}, u), (0.62f - 0.42f * u) * in));
            }
        SoftDisc(p, 1.9f * k, Fade(Color{255, 240, 214, 255}, in));
    }
    for (int i = 0; i < 7; ++i)             // stars of our own galaxy get six long spikes and two short ones from the mirrors
    {
        const Vector2 p = {box.x + size * R(i, 21), box.y + size * R(i, 22)};
        const float r = (6.0f + 26.0f * powf(R(i, 23), 2.0f)) * k;
        const Color c = i & 1 ? Color{255, 200, 150, 255} : Color{196, 216, 255, 255};
        DrawCircleGradient(p, r * 0.5f, Fade(c, 0.6f * in), Fade(c, 0.0f));
        for (int j = 0; j < 8; ++j)
        {
            const float a = j < 6 ? MY_PI / 6.0f + MY_PI / 3.0f * j : MY_PI * (j - 6), l = j < 6 ? r : 0.45f * r;
            SoftLine(p, {p.x + l * cosf(a), p.y + l * sinf(a)}, 1.2f * k, Fade(c, 0.60f * in));
        }
        SoftDisc(p, 1.8f * k, Fade(WHITE, in));
    }
    EndScissorMode();
    if (seen < size) DrawRectangleRec({box.x, box.y + seen, size, 2.0f * k}, Fade(UI_GOOD, 0.8f * in));
}
