// Text drawing with a proper typeface (see ui.h).

#include "ui.h"
#include "pad_draw.h"
#include "util.h"
#include <cctype>
#include <cstring>
#include <map>

namespace
{
// The readout font is rasterised at exactly the size it is drawn at, so it stays crisp in
// every window size.
struct Sheet { Font font{}; bool ok = false; };
std::map<int, Sheet> g_bold;
const char *g_boldFile = nullptr;
float g_boldCap = 0.70f, g_boldMid = 0.52f;       // height of a capital, and its middle, as a share of the font size

const Sheet &BoldAt(int size)
{
    auto it = g_bold.find(size);
    if (it != g_bold.end()) return it->second;
    Sheet s;
    if (g_boldFile)
    {
        s.font = LoadFontEx(g_boldFile, size, nullptr, 0);
        s.ok = s.font.texture.id != 0 && s.font.texture.id != GetFontDefault().texture.id;
        if (s.ok) SetTextureFilter(s.font.texture, TEXTURE_FILTER_BILINEAR);
    }
    return g_bold[size] = s;
}
int BoldSize(float cap) { return (int)ClampF(roundf(cap / g_boldCap), 8.0f, 160.0f); }

// Everything between here and the end of the function goes to the graphics card as one piece.
struct Shape { Shape() { rlBegin(RL_TRIANGLES); } ~Shape() { rlEnd(); } };

// A triangle with a colour in every corner, wound the way raylib wants it.
void Tri(Vector2 a, Color ca, Vector2 b, Color cb, Vector2 c, Color cc)
{
    if ((b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x) > 0.0f) { std::swap(b, c); std::swap(cb, cc); }
    rlColor4ub(ca.r, ca.g, ca.b, ca.a); rlVertex2f(a.x, a.y);
    rlColor4ub(cb.r, cb.g, cb.b, cb.a); rlVertex2f(b.x, b.y);
    rlColor4ub(cc.r, cc.g, cc.b, cc.a); rlVertex2f(c.x, c.y);
}
void Quad(Vector2 a, Color ca, Vector2 b, Color cb, Vector2 c, Color cc, Vector2 d, Color cd) { Tri(a, ca, b, cb, c, cc); Tri(a, ca, c, cc, d, cd); }
int Steps(float r) { return (int)ClampF(8.0f + r * 1.1f, 12.0f, 72.0f); }

// Rasterised at a few sizes; each text picks the closest one so it stays sharp.
const int SIZES[] = {14, 20, 30, 56};
Font g_fonts[4]{};
bool g_ok = false;

const Font &Pick(int size)
{
    int i = 0;
    while (i < 3 && SIZES[i] < size) ++i;
    return g_fonts[i];
}

// A text with pictures of buttons in it (\1 and a letter, see pad::Name) is drawn piece by piece.
bool HasSigns(const char *text) { return strchr(text, 1) != nullptr; }
template <class Words, class Sign> void Pieces(const char *text, Words words, Sign sign)
{
    std::string run;
    for (const char *p = text; *p; ++p)
    {
        if (*p != 1 || !p[1]) { run += *p; continue; }
        if (!run.empty()) words(run.c_str());
        run.clear();
        sign(*++p - 'A');
    }
    if (!run.empty()) words(run.c_str());
}
const float SIGN = 1.42f, SIGN_GAP = 0.10f;         // height of a button in a line of text, and the room on both sides of it
float SignRoom(int button, float size) { return SignWidth(button, size * SIGN) + 2.0f * SIGN_GAP * size; }
}

void UiLoadFont()
{
    for (const char *p : {"assets/fonts/D-DIN-Bold.ttf", "C:/Windows/Fonts/bahnschrift.ttf", "C:/Windows/Fonts/segoeuib.ttf"})
    {
        if (!FileExists(p)) continue;
        g_boldFile = p;
        const Sheet &s = BoldAt(64);
        if (!s.ok) { g_bold.clear(); g_boldFile = nullptr; continue; }
        const GlyphInfo h = GetGlyphInfo(s.font, 'H');
        const Rectangle r = GetGlyphAtlasRec(s.font, 'H');
        if (r.height > 8.0f) { g_boldCap = r.height / 64.0f; g_boldMid = (h.offsetY + r.height * 0.5f) / 64.0f; }
        break;
    }
    const char *paths[] = {"assets/fonts/ui.ttf", "C:/Windows/Fonts/bahnschrift.ttf", "C:/Windows/Fonts/segoeui.ttf"};
    for (const char *p : paths)
    {
        if (!FileExists(p)) continue;
        g_ok = true;
        for (int i = 0; i < 4; ++i)
        {
            g_fonts[i] = LoadFontEx(p, SIZES[i], nullptr, 0);
            SetTextureFilter(g_fonts[i].texture, TEXTURE_FILTER_BILINEAR);
            if (g_fonts[i].texture.id == 0 || g_fonts[i].texture.id == GetFontDefault().texture.id) g_ok = false;
        }
        if (g_ok) return;
    }
}

void UiUnloadFont()
{
    if (g_ok) for (Font &f : g_fonts) UnloadFont(f);
    g_ok = false;
    for (auto &s : g_bold) if (s.second.ok) UnloadFont(s.second.font);
    g_bold.clear();
}

void UiText(const char *text, int x, int y, int size, Color c)
{
    if (HasSigns(text))
    {
        float at = (float)x;
        Pieces(text, [&](const char *t) { UiText(t, (int)roundf(at), y, size, c); at += UiMeasure(t, size); },
               [&](int b) { const float w = SignRoom(b, (float)size); DrawSign(b, {at + w * 0.5f, y + size * 0.50f}, size * SIGN, c.a / 255.0f); at += w; });
        return;
    }
    if (!g_ok) { DrawText(text, x, y, size, c); return; }
    DrawTextEx(Pick(size), text, {(float)x, (float)y}, (float)size, size * 0.02f, c);
}

int UiMeasure(const char *text, int size)
{
    if (HasSigns(text))
    {
        float w = 0.0f;
        Pieces(text, [&](const char *t) { w += UiMeasure(t, size); }, [&](int b) { w += SignRoom(b, (float)size); });
        return (int)ceilf(w);
    }
    if (!g_ok) return MeasureText(text, size);
    return (int)ceilf(MeasureTextEx(Pick(size), text, (float)size, size * 0.02f).x);
}

void UiTextCentered(const char *text, int cx, int y, int size, Color c) { UiText(text, cx - UiMeasure(text, size) / 2, y, size, c); }
void UiTextRight(const char *text, int rx, int y, int size, Color c) { UiText(text, rx - UiMeasure(text, size), y, size, c); }
int UiParagraph(const char *text, int x, int y, int w, int size, Color c)
{
    std::string line, word;
    for (const char *p = text;; ++p)
    {
        if (*p && *p != ' ') { word += *p; continue; }
        if (UiMeasure((line + " " + word).c_str(), size) > w && !line.empty()) { UiText(line.c_str(), x, y, size, c); y += size + 8; line = word; }
        else line = line.empty() ? word : line + " " + word;
        word.clear();
        if (!*p) break;
    }
    UiText(line.c_str(), x, y, size, c);
    return y + size + 8;
}

void BoldText(const char *text, float x, float cy, float cap, Color c, TextAlign align)
{
    const int size = BoldSize(cap);
    const Sheet &s = BoldAt(size);
    if (align != ALIGN_LEFT) x -= BoldWidth(text, cap) * (align == ALIGN_CENTER ? 0.5f : 1.0f);
    if (HasSigns(text))
    {
        Pieces(text, [&](const char *t) { BoldText(t, x, cy, cap, c); x += BoldWidth(t, cap); },
               [&](int b) { const float w = SignRoom(b, cap * 1.35f); DrawSign(b, {x + w * 0.5f, cy}, cap * 1.35f * SIGN, c.a / 255.0f); x += w; });
        return;
    }
    const Vector2 at = {roundf(x), roundf(cy - size * g_boldMid)};
    if (s.ok) DrawTextEx(s.font, text, at, (float)size, size * 0.03f, c);
    else DrawText(text, (int)at.x, (int)at.y, size, c);
}

float BoldWidth(const char *text, float cap)
{
    if (HasSigns(text))
    {
        float w = 0.0f;
        Pieces(text, [&](const char *t) { w += BoldWidth(t, cap); }, [&](int b) { w += SignRoom(b, cap * 1.35f); });
        return w;
    }
    const int size = BoldSize(cap);
    const Sheet &s = BoldAt(size);
    return s.ok ? MeasureTextEx(s.font, text, (float)size, size * 0.03f).x : (float)MeasureText(text, size);
}

void BoldNumber(const char *text, float x, float cy, float cap, Color c, TextAlign align)
{
    const float cell = BoldWidth("0", cap), gap = BoldSize(cap) * 0.03f;
    auto wide = [&](char ch) { const char t[2] = {ch, 0}; return isdigit((unsigned char)ch) ? cell : BoldWidth(t, cap); };
    float w = -gap;
    for (const char *p = text; *p; ++p) w += wide(*p) + gap;
    if (align != ALIGN_LEFT) x -= w * (align == ALIGN_CENTER ? 0.5f : 1.0f);
    for (const char *p = text; *p; ++p)
    {
        const char t[2] = {*p, 0};
        BoldText(t, x + (wide(*p) - BoldWidth(t, cap)) * 0.5f, cy, cap, c);
        x += wide(*p) + gap;
    }
}

void SoftLine(Vector2 a, Vector2 b, float width, Color c)
{
    const float dx = b.x - a.x, dy = b.y - a.y, l = sqrtf(dx * dx + dy * dy);
    if (l < 0.01f) return;
    const Shape shape;
    if (width < 1.0f) { c = Fade(c, c.a / 255.0f * width); width = 1.0f; }
    const Vector2 n = {-dy / l, dx / l};
    const float in = width * 0.5f - 0.5f, out = in + 1.0f;
    const Color none = {c.r, c.g, c.b, 0};
    auto at = [&](Vector2 p, float d) { return Vector2{p.x + n.x * d, p.y + n.y * d}; };
    if (in > 0.0f) Quad(at(a, -in), c, at(b, -in), c, at(b, in), c, at(a, in), c);
    Quad(at(a, in), c, at(b, in), c, at(b, out), none, at(a, out), none);
    Quad(at(a, -in), c, at(b, -in), c, at(b, -out), none, at(a, -out), none);
}

void SoftRing(Vector2 c, float r, float width, Color col)
{
    const Shape shape;
    if (width < 1.0f) { col = Fade(col, col.a / 255.0f * width); width = 1.0f; }
    const float in = width * 0.5f - 0.5f, out = in + 1.0f;
    const Color none = {col.r, col.g, col.b, 0};
    const int n = Steps(r);
    auto at = [&](int i, float d) { const float a = 2.0f * MY_PI * i / n; return Vector2{c.x + d * cosf(a), c.y + d * sinf(a)}; };
    for (int i = 0; i < n; ++i)
    {
        if (in > 0.0f) Quad(at(i, r - in), col, at(i + 1, r - in), col, at(i + 1, r + in), col, at(i, r + in), col);
        Quad(at(i, r + in), col, at(i + 1, r + in), col, at(i + 1, r + out), none, at(i, r + out), none);
        Quad(at(i, r - in), col, at(i + 1, r - in), col, at(i + 1, r - out), none, at(i, r - out), none);
    }
}

void SoftDisc(Vector2 c, float r, Color col)
{
    const Shape shape;
    const Color none = {col.r, col.g, col.b, 0};
    const int n = Steps(r);
    auto at = [&](int i, float d) { const float a = 2.0f * MY_PI * i / n; return Vector2{c.x + d * cosf(a), c.y + d * sinf(a)}; };
    for (int i = 0; i < n; ++i)
    {
        Tri(c, col, at(i, r - 0.5f), col, at(i + 1, r - 0.5f), col);
        Quad(at(i, r - 0.5f), col, at(i + 1, r - 0.5f), col, at(i + 1, r + 0.5f), none, at(i, r + 0.5f), none);
    }
}

void SoftBar(float x, float cy, float w, float h, Color left, Color right)
{
    if (w <= 0.5f) return;
    const Shape shape;
    const float r = std::min(h, w) * 0.5f;
    std::vector<Vector2> in, out;
    for (int side = 0; side < 2; ++side)
        for (int i = 0; i <= 10; ++i)
        {
            const float a = (side ? 90.0f : -90.0f) * DEG2RAD + MY_PI * i / 10.0f, mx = side ? x + r : x + w - r;
            const float dx = cosf(a), dy = sinf(a) * (h * 0.5f) / r;
            in.push_back({mx + dx * (r - 0.5f), cy + dy * (r - 0.5f)});
            out.push_back({mx + dx * (r + 0.5f), cy + dy * (r + 0.5f)});
        }
    auto tone = [&](Vector2 p, float a) { const float t = ClampF((p.x - x) / w, 0.0f, 1.0f); Color c = LerpColor(left, right, t); c.a = (unsigned char)(LerpF(left.a, right.a, t) * a); return c; };
    const Vector2 mid = {x + w * 0.5f, cy};
    const int n = (int)in.size();
    for (int i = 0; i < n; ++i)
    {
        const int k = (i + 1) % n;
        Tri(mid, tone(mid, 1.0f), in[i], tone(in[i], 1.0f), in[k], tone(in[k], 1.0f));
        Quad(in[i], tone(in[i], 1.0f), in[k], tone(in[k], 1.0f), out[k], tone(out[k], 0.0f), out[i], tone(out[i], 0.0f));
    }
}

void SoftTriangle(Vector2 a, Vector2 b, Vector2 c, Color col)
{
    { const Shape shape; Tri(a, col, b, col, c, col); }
    SoftLine(a, b, 1.0f, col); SoftLine(b, c, 1.0f, col); SoftLine(c, a, 1.0f, col);
}

void SoftQuad(Vector2 a, Vector2 b, Vector2 c, Vector2 d, Color col)
{
    { const Shape shape; Quad(a, col, b, col, c, col, d, col); }
    SoftLine(a, b, 1.0f, col); SoftLine(b, c, 1.0f, col); SoftLine(c, d, 1.0f, col); SoftLine(d, a, 1.0f, col);
}

namespace
{
struct Turn { Vector2 at; float cs, sn, k; Vector2 operator()(float x, float y) const { return {at.x + (x * cs - y * sn) * k, at.y + (x * sn + y * cs) * k}; } };
}
void ShipIcon(Vector2 at, float angle, float k, Color c)
{
    const Turn t = {at, cosf(angle), sinf(angle), k};
    Vector2 nose[7];
    for (int i = 0; i < 7; ++i) { const float u = i / 6.0f; nose[i] = t(-4.0f * sqrtf(1.0f - u * u), -10.0f - 12.0f * u); }
    for (int i = 0; i < 6; ++i)
    {
        const float u = i / 6.0f, v = (i + 1) / 6.0f;
        SoftQuad(nose[i], t(4.0f * sqrtf(1.0f - u * u), -10.0f - 12.0f * u), t(4.0f * sqrtf(1.0f - v * v), -10.0f - 12.0f * v), nose[i + 1], c);
    }
    SoftQuad(t(-4, -10), t(4, -10), t(4, 20), t(-4, 20), c);
    for (float s : {-1.0f, 1.0f})
    {
        SoftQuad(t(s * 4, 9), t(s * 8.6f, 16), t(s * 8.6f, 20), t(s * 4, 20), c);
        SoftQuad(t(s * 3.2f, -13), t(s * 6.8f, -7), t(s * 6.8f, -4), t(s * 4, -4), c);
    }
}
void BoosterIcon(Vector2 at, float angle, float k, Color c)
{
    const Turn t = {at, cosf(angle), sinf(angle), k};
    SoftQuad(t(-4, -26), t(4, -26), t(4, 26), t(-4, 26), c);
    for (float s : {-1.0f, 1.0f}) SoftQuad(t(s * 5, -22), t(s * 10, -22), t(s * 10, -18), t(s * 5, -18), c);
}