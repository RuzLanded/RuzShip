// The music, note by note. Runs on the audio thread.

#include "music.h"
#include <algorithm>
#include <atomic>
#include <cmath>

namespace
{
const int RATE = 44100;
const float TWO_PI = 6.2831853f, DT = 1.0f / RATE;
std::atomic<float> g_level{0.0f}, g_space{0.0f}, g_drive{0.0f};
std::atomic<int> g_score{SCORE_MIX};

float Hz(float note) { return 440.0f * powf(2.0f, (note - 69.0f) / 12.0f); }
float Mix(float a, float b, float t) { return a + (b - a) * t; }
float Clamp01(float v) { return std::max(0.0f, std::min(v, 1.0f)); }

unsigned g_dice = 0x5EED1234u;
float Dice() { g_dice ^= g_dice << 13; g_dice ^= g_dice >> 17; g_dice ^= g_dice << 5; return (g_dice & 0xFFFFFF) / 16777216.0f; }

// ---------- one period of a sound, ready to be read at any pitch ----------
const int TABLE = 2048;
struct Wave
{
    float v[TABLE + 1] = {};
    void Add(int harmonic, float amount, float phase) { for (int i = 0; i <= TABLE; ++i) v[i] += amount * sinf(TWO_PI * (harmonic * (float)i / TABLE + phase)); }
    void Level(float most) { float p = 1e-6f; for (float x : v) p = std::max(p, fabsf(x)); for (float &x : v) x *= most / p; }
    float operator()(float ph) const { const float x = ph * TABLE; const int i = (int)x; return v[i] + (v[i + 1] - v[i]) * (x - i); }
};
struct Waves
{
    Wave sine, flute, principal, mixture, voice, reed;        // the three of the organ start an octave below the note: that is its sixteen-foot pipe
    Waves()
    {
        sine.Add(1, 1.0f, 0.0f);
        auto pipes = [](Wave &w, std::initializer_list<std::pair<int, float>> list) { for (const auto &p : list) w.Add(p.first, p.second, 0.37f * p.first * p.first); w.Level(1.0f); };
        pipes(flute, {{2, 1.0f}, {4, 0.26f}, {6, 0.07f}, {8, 0.06f}});
        pipes(principal, {{1, 0.32f}, {2, 1.0f}, {3, 0.10f}, {4, 0.62f}, {6, 0.30f}, {8, 0.38f}, {10, 0.08f}, {12, 0.14f}, {16, 0.12f}});
        pipes(mixture, {{1, 0.42f}, {2, 1.0f}, {4, 0.80f}, {5, 0.10f}, {6, 0.52f}, {8, 0.66f}, {12, 0.40f}, {16, 0.40f}, {24, 0.18f}, {32, 0.10f}});
        for (int k = 1; k <= 26; ++k) voice.Add(k, 1.0f / powf((float)k, 1.15f), 0.21f * k * k);
        voice.Level(1.0f);
        reed.Add(1, 1.0f, 0.0f); reed.Add(2, 0.22f, 0.0f); reed.Add(3, 0.12f, 0.0f); reed.Add(4, 0.03f, 0.0f); reed.Level(1.0f);
    }
};
const Waves &W() { static const Waves w; return w; }
void Turn(float &ph, float hz) { ph += hz * DT; if (ph >= 1.0f) ph -= (int)ph; }

struct Stereo
{
    float l = 0.0f, r = 0.0f;
    void Add(float s, float pan) { l += s * (1.0f - pan); r += s * pan; }
    void Add(const Stereo &s, float k) { l += s.l * k; r += s.r * k; }
};
// A resonance: what makes a mouth out of a buzz.
struct Formant
{
    float x1 = 0, x2 = 0, y1 = 0, y2 = 0;
    float operator()(float x, float hz, float q)
    {
        const float w = TWO_PI * hz * DT, a = sinf(w) / (2.0f * q), k = 1.0f / (1.0f + a);
        const float y = k * (a * (x - x2) + 2.0f * cosf(w) * y1 - (1.0f - a) * y2);
        x2 = x1; x1 = x; y2 = y1; y1 = y;
        return y;
    }
};

// ---------- the room ----------
template <int N> struct Comb        // echo with a dull tail; four of them per side make the room
{
    float buf[N] = {}, low = 0.0f;
    int i = 0;
    float operator()(float x, float back, float dull = 0.28f)
    {
        const float y = buf[i];
        low += (y - low) * dull;
        buf[i] = x + low * back;
        if (++i >= N) i = 0;
        return y;
    }
};
template <int N> struct Allpass
{
    float buf[N] = {};
    int i = 0;
    float operator()(float x)
    {
        const float y = buf[i], v = x + y * 0.6f;
        buf[i] = v;
        if (++i >= N) i = 0;
        return y - v * 0.6f;
    }
};
struct Room
{
    Comb<4801> l1; Comb<5563> l2; Comb<6203> l3; Comb<7331> l4;
    Comb<4909> r1; Comb<5657> r2; Comb<6337> r3; Comb<7477> r4;
    Allpass<557> la; Allpass<1201> lb; Allpass<601> ra; Allpass<1279> rb;
    Stereo operator()(const Stereo &in, float back, float dull)
    {
        Stereo o;
        o.l = lb(la(l1(in.l, back, dull) + l2(in.l, back, dull) + l3(in.l, back, dull) + l4(in.l, back, dull)));
        o.r = rb(ra(r1(in.r, back, dull) + r2(in.r, back, dull) + r3(in.r, back, dull) + r4(in.r, back, dull)));
        return o;
    }
};
template <int NL, int NR> struct Echo
{
    Comb<NL> l; Comb<NR> r;
    void operator()(Stereo &s, float back, float amount) { const float a = l(s.l, back), b = r(s.r, back); s.l += b * amount; s.r += a * amount; }
};

// What a score puts out: played dry, and sent into the room.
struct Sound { Stereo dry, wet; };

// ================================================================== hope
// 92 beats a minute, four to the bar. D major with a bright fourth; a chord lasts two bars.
class Hope
{
    static constexpr float STEP = 60.0f / 92.0f / 4.0f;
    struct Pluck { int kind = 0; float hz = 0, ph[3] = {0, 0, 0}, t = 99.0f, amp = 0, pan = 0.5f; } plucks[14];     // 0 steel pan, 1 glass, 2 low string
    struct Hit { int kind = 0; float hz = 0, ph = 0, t = 99.0f, amp = 0, pan = 0.5f; } hits[8];                      // 0 wood, 1 water, 2 hands, 3 heart beat
    struct Singer { float hz = 0, ph[3] = {0, 0.3f, 0.7f}, amp = 0, want = 0, pan = 0.5f; } choir[8];
    Formant mouthL[3], mouthR[3];
    struct Talker { float hz = 0, goal = 0, ph = 0; } talk[3];
    float talkAmp = 0, talkWant = 0, talkT = 0, talkPan = 0.75f;
    float soloHz = 0, soloGoal = 0, soloPh = 0, soloAmp = 0, soloWant = 0, bassHz = 0, bassPh = 0, bassAmp = 0, clock = 0, slow = 0, drive = 0;
    int step = -1, nextPluck = 0, nextHit = 0, bank = 0;
    Echo<21557, 28742> echo;            // three and four sixteenths

    static int Chord(int bar, int i)    // bass, then four voices from low to high
    {
        static const int C[8][5] = {{38, 57, 62, 64, 66}, {37, 57, 61, 64, 69}, {35, 54, 59, 62, 69}, {43, 55, 59, 62, 69},
                                    {42, 57, 62, 66, 69}, {43, 55, 59, 64, 66}, {40, 55, 59, 62, 66}, {33, 57, 59, 62, 64}};
        return C[(bar / 2) % 8][i];
    }
    void Strike(int kind, float note, float amp, float pan)
    {
        Pluck &p = plucks[nextPluck]; nextPluck = (nextPluck + 1) % 14;
        p.kind = kind; p.hz = Hz(note); p.t = 0; p.amp = amp; p.pan = pan;
        p.ph[0] = p.ph[1] = p.ph[2] = 0.0f;
    }
    void Knock(int kind, float hz, float amp, float pan)
    {
        Hit &h = hits[nextHit]; nextHit = (nextHit + 1) % 8;
        h.kind = kind; h.hz = hz; h.t = 0; h.ph = 0; h.amp = amp; h.pan = pan;
    }
    // Which instruments play in this part of eight bars.
    struct Part { float wood, pans, choir, solo, talk, bass; };
    static const Part &Now(int bar)
    {
        static const Part P[8] = {{0.80f, 0.35f, 0.85f, 0.0f, 0.0f, 0.5f}, {0.85f, 0.85f, 0.70f, 0.0f, 0.0f, 0.8f}, {0.90f, 0.90f, 0.75f, 0.0f, 0.0f, 0.9f}, {0.90f, 0.75f, 0.80f, 1.0f, 0.0f, 1.0f},
                                  {0.40f, 0.20f, 0.75f, 0.0f, 1.0f, 0.5f}, {0.75f, 0.70f, 0.75f, 0.0f, 0.8f, 0.8f}, {1.00f, 1.00f, 1.00f, 1.0f, 0.0f, 1.0f}, {0.50f, 0.45f, 0.70f, 0.6f, 0.4f, 0.6f}};
        return P[(bar / 8) % 8];
    }
    void Beat()
    {
        step = (step + 1) % (16 * 64);
        const int s = step % 16, bar = step / 16;
        const Part &p = Now(bar);
        const float more = 0.85f + 0.35f * drive;

        if (step % 32 == 0)             // a new chord: the old singers fade under the new ones
        {
            for (int v = 0; v < 4; ++v) choir[bank * 4 + v].want = 0.0f;
            bank ^= 1;
            for (int v = 0; v < 4; ++v) { Singer &c = choir[bank * 4 + v]; c.hz = Hz((float)Chord(bar, v + 1)); c.want = (v == 3 ? 0.8f : 1.0f) * std::max(p.choir, 0.7f * drive); c.pan = 0.2f + 0.2f * v; }
            Strike(1, (float)Chord(bar, 4) + 12.0f, 0.55f, 0.5f);
        }
        // Wood: three, three, two, answered by a higher one.
        static const char WOOD[] = "x..x..x...x.x...", HIGH[] = "....o..o.....o.o";
        if (WOOD[s] == 'x') Knock(0, 620.0f + (s == 0 ? -90.0f : 0.0f), p.wood * more * (s == 0 ? 1.0f : 0.72f), 0.34f);
        if (HIGH[s] == 'o' && (bar % 2 || Dice() < 0.5f)) Knock(0, 1040.0f + 60.0f * (bar % 3), 0.55f * p.wood * more, 0.68f);
        if (Dice() < 0.10f * p.wood) Knock(1, 420.0f + 500.0f * Dice(), 0.55f, 0.15f + 0.7f * Dice());
        if ((s == 4 || s == 12) && p.pans > 0.8f) Knock(2, 1.0f, 0.55f * more, 0.5f);
        if ((s == 0 || s == 7 || (s == 10 && bar % 2)) && p.bass > 0.55f) Knock(3, 58.0f, 0.9f * p.bass * more, 0.5f);
        // Pans run up and down the chord.
        static const int RUN[2][16] = {{1, -1, 3, 2, -1, 4, -1, 3, 5, -1, 4, -1, 2, 3, -1, 6}, {1, -1, 3, -1, 5, 4, -1, 2, -1, 6, -1, 5, 3, -1, 4, -1}};
        const int n = RUN[bar % 2][s];
        if (n > 0 && p.pans > 0.05f && Dice() < 0.55f + 0.5f * p.pans)
            Strike(0, (float)Chord(bar, n > 4 ? n - 4 : n) + (n > 4 ? 24.0f : 12.0f), p.pans * more * (0.55f + 0.3f * Dice()) * (s % 4 == 0 ? 1.15f : 0.9f), 0.25f + 0.5f * ((n * 3) % 5) / 4.0f);
        if (s % 8 == 0) { bassHz = Hz((float)Chord(bar, 0)); if (p.bass > 0.2f) Strike(2, (float)Chord(bar, 0) + 12.0f, 0.55f * p.bass, 0.45f); }

        // The tune, in beats: note and length, over eight bars.
        static const int TUNE[][2] = {{78, 2}, {81, 1}, {83, 1}, {81, 3}, {76, 1}, {74, 2}, {78, 2}, {76, 4}, {74, 2}, {76, 1}, {78, 1}, {71, 3}, {74, 1}, {76, 2}, {79, 2}, {78, 1}, {76, 3}};
        if (s % 4 == 0)
        {
            const int beat = (bar % 8) * 4 + s / 4;
            int at = 0;
            for (const auto &t : TUNE)
            {
                if (at == beat) { soloGoal = Hz((float)t[0] - (bar / 8 == 7 ? 12.0f : 0.0f)); if (soloHz < 1.0f) soloHz = soloGoal; soloWant = p.solo; }
                else if (at + t[1] - 1 == beat && t[1] > 2) soloWant = 0.55f * p.solo;            // breathes at the end of a long note
                at += t[1];
            }
            if (p.solo <= 0.0f) soloWant = 0.0f;
        }
        // Two who learn to talk to each other: a low phrase on the left, a chord of three on the right that answers.
        if (p.talk > 0.0f)
        {
            const int q = step % 64;
            static const char ASK[] = "a..b..c.........................", SAY[] = "................a.bb..c.d.......";
            const char a = q < 32 ? ASK[q] : (q < 56 ? ASK[(q - 32) % 32] : '.'), b = SAY[q % 32];
            if (a != '.') Strike(2, (float)Chord(bar, 1) + (a == 'a' ? 0.0f : a == 'b' ? 7.0f : 12.0f), 0.8f * p.talk, 0.22f);
            if (b != '.')
            {
                static const int WORD[4][3] = {{0, 4, 9}, {2, 7, 11}, {-1, 4, 7}, {4, 9, 14}};
                const int *w = WORD[(b - 'a' + bar / 2) % 4];
                for (int i = 0; i < 3; ++i) { talk[i].goal = Hz(74.0f + w[i]); talk[i].hz = talk[i].goal * (Dice() < 0.5f ? 0.90f : 1.09f); }
                talkWant = 0.75f * p.talk; talkT = 0.11f + 0.13f * Dice() + (b == 'd' ? 0.35f : 0.0f);
            }
        }
    }

public:
    void Restart() { step = -1; clock = STEP; for (Singer &c : choir) c.want = c.amp = 0.0f; soloWant = soloAmp = talkWant = talkAmp = 0.0f; }
    void Play(Sound &out, float want)
    {
        const Waves &w = W();
        drive += (want - drive) * 0.00002f;
        clock += DT; slow += DT; if (slow > 1000.0f) slow -= 1000.0f;
        if (clock >= STEP) { clock -= STEP; Beat(); }

        Stereo tuned, drums, voices;
        for (Pluck &p : plucks)
        {
            if (p.t > 4.0f) continue;
            p.t += DT;
            const float t = p.t, in = std::min(t * 500.0f, 1.0f), end = std::min((4.0f - t) * 6.0f, 1.0f);
            float s;
            if (p.kind == 0)            // a hammered steel plate: the octave rings nearly as loud as the note and slides into tune
            {
                Turn(p.ph[0], p.hz * (1.0f + 0.006f * expf(-t * 30.0f))); Turn(p.ph[1], p.hz * 2.003f); Turn(p.ph[2], p.hz * 3.01f);
                s = w.sine(p.ph[0]) * expf(-t * 3.2f) + 0.62f * w.sine(p.ph[1]) * expf(-t * 4.6f) + 0.24f * w.sine(p.ph[2]) * expf(-t * 9.0f);
                s *= 0.50f;
            }
            else if (p.kind == 1)       // a glass rod, rubbed: it swells
            {
                Turn(p.ph[0], p.hz); Turn(p.ph[1], p.hz * 1.004f); Turn(p.ph[2], p.hz * 2.756f);
                s = (w.sine(p.ph[0]) + 0.8f * w.sine(p.ph[1]) + 0.12f * w.sine(p.ph[2])) * std::min(t * 1.6f, 1.0f) * expf(-t * 0.9f) * 0.42f;
            }
            else                        // a low plucked string
            {
                Turn(p.ph[0], p.hz); Turn(p.ph[1], p.hz * 2.0f); Turn(p.ph[2], p.hz * 3.0f);
                s = (w.sine(p.ph[0]) * expf(-t * 1.9f) + 0.45f * w.sine(p.ph[1]) * expf(-t * 3.4f) + 0.25f * w.sine(p.ph[2]) * expf(-t * 6.0f)) * 0.55f;
            }
            tuned.Add(s * in * end * p.amp, p.pan);
        }
        for (Hit &h : hits)
        {
            if (h.t > 0.6f) continue;
            h.t += DT;
            const float t = h.t;
            float s;
            if (h.kind == 0) { Turn(h.ph, h.hz); s = (w.sine(h.ph) + 0.5f * w.sine(fmodf(h.ph * 2.63f, 1.0f)) * expf(-t * 160.0f)) * expf(-t * 62.0f) + 0.25f * (Dice() - 0.5f) * expf(-t * 420.0f); }
            else if (h.kind == 1) { Turn(h.ph, h.hz * (1.0f + 2.2f * std::min(t * 11.0f, 1.0f))); s = w.sine(h.ph) * std::min(t * 200.0f, 1.0f) * expf(-t * 26.0f) * 0.7f; }
            else if (h.kind == 2) { const float late = std::max(t - 0.012f, 0.0f); s = (Dice() - 0.5f) * (expf(-t * 190.0f) + (t > 0.012f ? expf(-late * 60.0f) : 0.0f)) * 0.8f; }
            else { Turn(h.ph, h.hz * (1.0f + 1.4f * expf(-t * 38.0f))); s = w.sine(h.ph) * std::min(t * 300.0f, 1.0f) * expf(-t * 9.0f) * 1.1f; }
            drums.Add(s * h.amp * std::min((0.6f - t) * 20.0f, 1.0f), h.pan);
        }
        // The choir: a buzz through three resonances that move between "oo" and "ah", and a little too loud for the microphone.
        for (int k = 0; k < 8; ++k)
        {
            Singer &c = choir[k];
            c.amp += (c.want - c.amp) * (c.want > c.amp ? 0.000016f : 0.000012f);
            if (c.amp < 0.0005f) continue;
            const float shake = 1.0f + 0.0045f * sinf(slow * (4.7f + 0.21f * k) * TWO_PI * 0.16f * 6.0f + k * 2.1f);
            const float detune[3] = {1.0f, 1.0052f, 0.9951f};
            float s = 0.0f;
            for (int o = 0; o < 3; ++o) { Turn(c.ph[o], c.hz * detune[o] * shake); s += w.voice(c.ph[o]); }
            voices.Add(s * c.amp * 0.33f, c.pan);
        }
        {
            const float open = Clamp01(0.35f + 0.35f * sinf(slow * 0.37f) + 0.5f * drive);
            const float f[3] = {Mix(340.0f, 690.0f, open), Mix(760.0f, 1150.0f, open), Mix(2350.0f, 2650.0f, open)}, g[3] = {1.0f, 0.62f, 0.20f};
            float l = 0.0f, r = 0.0f;
            for (int i = 0; i < 3; ++i) { l += g[i] * mouthL[i](voices.l, f[i], 5.0f); r += g[i] * mouthR[i](voices.r, f[i], 5.0f); }
            voices = Stereo{tanhf(l * 2.6f) * 0.42f, tanhf(r * 2.6f) * 0.42f};
        }
        // The one that sings alone: nearly a pure sine that slides from note to note.
        soloHz += (soloGoal - soloHz) * 0.00016f;
        soloAmp += (soloWant - soloAmp) * (soloWant > soloAmp ? 0.00010f : 0.00005f);
        Turn(soloPh, soloHz * (1.0f + 0.0065f * sinf(slow * 5.4f * TWO_PI) * soloAmp));
        const float solo = w.reed(soloPh) * soloAmp * 0.17f;
        // The one that talks in chords.
        talkT -= DT; if (talkT < 0.0f) talkWant = 0.0f;
        talkAmp += (talkWant - talkAmp) * (talkWant > talkAmp ? 0.004f : 0.0007f);
        float said = 0.0f;
        for (Talker &t : talk) { t.hz += (t.goal - t.hz) * 0.0006f; Turn(t.ph, t.hz); said += tanhf(1.8f * w.sine(t.ph)) * 0.33f; }
        said *= talkAmp * 0.24f;

        bassAmp += ((step >= 0 ? Now(step / 16).bass : 0.0f) - bassAmp) * 0.00004f;
        Turn(bassPh, bassHz * 0.5f + bassHz * 0.5f);
        const float bass = (w.sine(bassPh) + 0.25f * w.reed(bassPh)) * bassAmp * 0.11f;

        Stereo ring = tuned; ring.l *= 0.17f; ring.r *= 0.17f;
        ring.Add(said, talkPan); ring.Add(solo, 0.45f);
        echo(ring, 0.36f, 0.34f);
        out.dry.Add(ring, 1.0f); out.dry.Add(drums, 0.17f); out.dry.Add(voices, 0.30f); out.dry.Add(bass, 0.5f);
        out.wet.Add(ring, 0.85f); out.wet.Add(drums, 0.10f); out.wet.Add(voices, 0.55f);
    }
};

// ================================================================== the organ
// Three beats to the bar, 90 a minute: a bar is two seconds long, and the clock ticks once a second, so
// that it falls on every beat and a half. D minor; a chord lasts two bars.
class Organ
{
    static constexpr float STEP = 1.0f / 3.0f;                          // an eighth
    struct Pipe { float hz = 0, a = 0, b = 0.4f, amp = 0, want = 0, pan = 0.5f, t = 9.0f, quick = 1.0f; } run[6], chord[10], tune, pedal;
    float clock = 0, slow = 0, stops = 0, drive = 0, tick = 9.0f, tickHz = 2300.0f, breath = 0;
    int step = -1, nextRun = 0, bank = 0;

    static int Chord(int bar, int i)    // pedal, then five voices
    {
        static const int C[8][6] = {{26, 50, 57, 60, 64, 65}, {34, 50, 53, 57, 62, 65}, {33, 53, 57, 60, 65, 67}, {36, 52, 55, 60, 62, 67},
                                    {31, 50, 55, 58, 62, 69}, {29, 53, 57, 62, 64, 69}, {34, 53, 58, 62, 65, 70}, {33, 52, 57, 62, 64, 69}};
        return C[(bar / 2) % 8][i];
    }
    static void Press(Pipe &p, float note, float want, float pan, float quick) { p.hz = Hz(note); p.want = want; p.pan = pan; p.t = 0.0f; p.quick = quick; }
    void Beat()
    {
        step = (step + 1) % (6 * 64);                                   // 64 bars: a little over two minutes
        const int s = step % 6, bar = step / 6;
        if (step % 3 == 0) { tick = 0.0f; tickHz = step % 6 ? 1900.0f : 2450.0f; }
        if (step % 12 == 0)
        {
            for (int v = 0; v < 5; ++v) chord[bank * 5 + v].want = 0.0f;
            bank ^= 1;
            for (int v = 0; v < 5; ++v) Press(chord[bank * 5 + v], (float)Chord(bar, v + 1), 0.62f - 0.05f * v, 0.2f + 0.15f * v, 0.35f);
            Press(pedal, (float)Chord(bar, 0) + 12.0f, 1.0f, 0.5f, 0.3f);
        }
        // The run: up through the chord and back, always one note from it that rubs.
        static const int RUN[2][6] = {{1, 3, 5, 4, 5, 3}, {2, 4, 5, 3, 5, 4}};
        for (Pipe &p : run) p.want = 0.0f;
        Pipe &r = run[nextRun]; nextRun = (nextRun + 1) % 6;
        const int n = RUN[bar % 2][s];
        Press(r, (float)Chord(bar, n) + 12.0f + (bar / 16 >= 2 && s == 2 ? 12.0f : 0.0f), 0.60f, 0.30f + 0.08f * n, 1.6f);
        // Long notes on top from the second quarter on.
        static const int TOP[16] = {69, 69, 74, 74, 72, 77, 76, 74, 74, 70, 77, 76, 77, 79, 76, 73};
        if (s == 0) { if (bar / 16 > 0 || drive > 0.4f) Press(tune, (float)TOP[bar % 16] + (bar / 16 == 3 ? 12.0f : 0.0f), 0.85f, 0.55f, 0.5f); else tune.want = 0.0f; }
    }
    float Blow(Pipe &p, float stop)
    {
        p.t += DT;
        const float up = 0.0011f * p.quick, down = 0.00020f * std::min(p.quick * 2.0f, 1.5f);
        p.amp += (p.want - p.amp) * (p.want > p.amp ? up : down);
        if (p.amp < 0.0004f) return 0.0f;
        // Two pipes that are never quite in tune.
        Turn(p.a, p.hz * 0.5f); Turn(p.b, p.hz * 0.5f * 1.0021f);
        const Waves &w = W();
        const float x = stop * 2.0f;
        auto tone = [&](float ph) { return x < 1.0f ? Mix(w.flute(ph), w.principal(ph), x) : Mix(w.principal(ph), w.mixture(ph), x - 1.0f); };
        return (0.6f * tone(p.a) + 0.4f * tone(p.b) + 0.10f * breath * expf(-p.t * 42.0f)) * p.amp;
    }

public:
    void Restart() { step = -1; clock = STEP; stops = 0.0f; for (Pipe &p : chord) p.want = p.amp = 0.0f; for (Pipe &p : run) p.want = p.amp = 0.0f; tune.want = tune.amp = pedal.want = pedal.amp = 0.0f; }
    void Play(Sound &out, float want)
    {
        drive += (want - drive) * 0.00003f;
        clock += DT; slow += DT; if (slow > 1000.0f) slow -= 1000.0f;
        if (clock >= STEP) { clock -= STEP; Beat(); }
        // It grows over the whole piece, and at once when things get serious.
        const float along = std::max(step, 0) / (6.0f * 64.0f), grown = along < 0.80f ? powf(along / 0.80f, 1.4f) : 1.0f - 0.75f * Clamp01((along - 0.88f) / 0.12f);
        stops += (std::max(0.10f + 0.72f * grown, 0.95f * drive) - stops) * 0.00002f;
        breath += (2.0f * (Dice() - 0.5f) - breath) * 0.30f;

        const float loud = 0.42f + 0.58f * stops;
        Stereo pipes;
        for (Pipe &p : run) pipes.Add(Blow(p, 0.7f * stops) * 0.62f, p.pan);
        for (Pipe &p : chord) pipes.Add(Blow(p, stops) * (0.24f + 0.30f * stops), p.pan);
        pipes.Add(Blow(tune, std::min(stops * 1.1f, 1.0f)) * 0.80f, tune.pan);
        const float low = Blow(pedal, 0.75f * stops) * (0.55f + 0.55f * stops);
        pipes.Add(low, 0.5f);
        // The swell box moves a little, like the lungs behind it.
        const float swell = loud * (0.94f + 0.06f * sinf(slow * 0.9f));
        pipes.l = tanhf(pipes.l * 0.52f * swell); pipes.r = tanhf(pipes.r * 0.52f * swell);

        tick += DT;
        const float t = tick < 0.2f ? (sinf(TWO_PI * tickHz * tick) * expf(-tick * 210.0f) + 0.35f * sinf(TWO_PI * 640.0f * tick) * expf(-tick * 90.0f)) * std::min(tick * 4000.0f, 1.0f) : 0.0f;
        out.dry.Add(pipes, 0.40f); out.dry.Add(t * 0.13f, 0.5f);
        out.wet.Add(pipes, 0.62f); out.wet.Add(t * 0.10f, 0.5f);
    }
};

// ================================================================== calm
class Calm
{
    struct Pad { float hz = 0.0f, ph[3] = {0, 0, 0}, amp = 0.0f, want = 0.0f, pan = 0.5f; } pads[10];
    struct Bell { float hz = 0.0f, ph = 0.0f, t = 99.0f, amp = 0.0f, pan = 0.5f; } bells[6];
    static constexpr float CHORD_TIME = 10.5f, STEP = CHORD_TIME / 16.0f;
    int chord = -1, step = 0, bank = 0, nextBell = 0;
    float clock = 0.0f, bassHz = 0.0f, bassPh = 0.0f, slow = 0.0f, lowL = 0.0f, lowR = 0.0f;
    Echo<27783, 34728> echo;

public:
    void Play(Sound &out, float space)
    {
        // D minor, eight slow chords: bass note, then five voices.
        static const int CHORDS[8][6] = {
            {38, 50, 57, 60, 64, 65}, {34, 53, 57, 58, 62, 69}, {41, 53, 57, 60, 64, 67}, {36, 52, 55, 60, 62, 67},
            {38, 53, 57, 60, 64, 69}, {31, 50, 55, 58, 62, 65}, {34, 50, 57, 58, 65, 69}, {33, 52, 57, 59, 62, 64}};
        const Waves &w = W();
        clock += DT;
        if (chord < 0 || clock >= STEP)
        {
            if (chord >= 0) { clock -= STEP; step = (step + 1) % 16; }
            if (chord < 0 || step == 0)
            {
                chord = (chord + 1) % 8;
                for (int v = 0; v < 5; ++v) pads[bank * 5 + v].want = 0.0f;       // the old chord fades under the new one
                bank ^= 1;
                for (int v = 0; v < 5; ++v) { Pad &p = pads[bank * 5 + v]; p.hz = Hz((float)CHORDS[chord][v + 1]); p.want = 0.9f - 0.09f * v; p.pan = 0.18f + 0.16f * v; }
            }
            // Bells: more of them, and higher, the further up we are.
            if (Dice() < 0.24f + 0.34f * space)
            {
                Bell &b = bells[nextBell];
                nextBell = (nextBell + 1) % 6;
                b.hz = Hz((float)CHORDS[chord][1 + (int)(Dice() * 4.99f)] + (Dice() < 0.35f + 0.4f * space ? 24.0f : 12.0f));
                b.t = 0.0f; b.ph = 0.0f; b.amp = 0.35f + 0.65f * Dice(); b.pan = 0.15f + 0.7f * Dice();
            }
        }
        slow += DT; if (slow > 1000.0f) slow -= 1000.0f;
        Stereo s;
        for (int k = 0; k < 10; ++k)
        {
            Pad &p = pads[k];
            p.amp += (p.want - p.amp) * (p.want > p.amp ? 0.0000095f : 0.0000075f);     // seconds to swell and to die away
            if (p.amp < 0.0005f) continue;
            const float detune[3] = {1.0f, 1.0031f, 0.4985f};
            float v = 0.0f;
            for (int o = 0; o < 3; ++o) { Turn(p.ph[o], p.hz * detune[o]); const float a = w.sine(p.ph[o]); v += o < 2 ? a + 0.22f * a * a * a : 0.7f * a; }
            s.Add(v * p.amp * (0.80f + 0.20f * sinf(slow * (0.31f + 0.07f * k) + k * 1.7f)), p.pan);
        }
        const float cut = 0.045f + 0.05f * space + 0.025f * sinf(slow * 0.19f);         // breathing filter
        lowL += (s.l - lowL) * cut; lowR += (s.r - lowR) * cut;
        const Stereo pad = {lowL * 0.085f, lowR * 0.085f};
        const float wantBass = Hz((float)CHORDS[chord][0]);
        bassHz += (wantBass - bassHz) * (bassHz < 1.0f ? 1.0f : 0.00008f);
        Turn(bassPh, bassHz);
        const float bass = (w.sine(bassPh) + 0.30f * w.sine(fmodf(2.0f * bassPh, 1.0f))) * 0.075f * (0.75f + 0.25f * sinf(slow * 0.6f));
        Stereo ring;
        for (Bell &b : bells)
        {
            if (b.t > 7.0f) continue;
            b.t += DT;
            Turn(b.ph, b.hz);
            const float env = std::min(b.t * 160.0f, 1.0f) * expf(-b.t * 1.15f) * b.amp * std::min((7.0f - b.t) * 4.0f, 1.0f);
            ring.Add(sinf(TWO_PI * b.ph + 1.4f * expf(-b.t * 5.0f) * sinf(TWO_PI * 2.0f * b.ph)) * env * 0.075f, b.pan);
        }
        echo(ring, 0.52f, 0.5f);
        out.dry.Add(pad, 1.5f); out.dry.Add(ring, 1.5f); out.dry.Add(Stereo{bass, bass}, 1.5f);
        out.wet.Add(pad, 1.45f); out.wet.Add(ring, 1.9f);
    }
};
} // namespace

const char *ScoreName(int score)
{
    static const char *NAMES[SCORES] = {"HOPE + ORGAN", "HOPE", "ORGAN", "CALM"};
    return NAMES[std::max(0, std::min(score, (int)SCORES - 1))];
}
void SetScore(int score) { g_score = score; }
void SetMusic(float level, float space, float drive) { g_level = level; g_space = space; g_drive = drive; }

void MusicStream(void *buffer, unsigned int frames)
{
    static Hope hope;
    static Organ organ;
    static Calm calm;
    static Room room;
    static float level = 0.0f, space = 0.0f, part[SCORES] = {}, back = 0.86f;
    static int playing = -1;            // SCORE_HOPE and so on
    float *out = (float *)buffer;
    const float wantLevel = g_level.load(), wantSpace = g_space.load(), drive = Clamp01(g_drive.load());
    const int score = g_score.load();

    // In the mix the organ takes over well above the clouds, and gives way again further down.
    int want = score;
    if (score == SCORE_MIX) want = wantSpace > (playing == SCORE_ORGAN ? 0.18f : 0.55f) ? SCORE_ORGAN : SCORE_HOPE;
    if (want != playing)
    {
        if (want == SCORE_HOPE && part[SCORE_HOPE] < 0.02f) hope.Restart();
        if (want == SCORE_ORGAN && part[SCORE_ORGAN] < 0.02f) organ.Restart();
        playing = want;
    }

    for (unsigned i = 0; i < frames; ++i)
    {
        level += (wantLevel - level) * 0.00003f;
        space += (wantSpace - space) * 0.00001f;
        if (level < 0.0004f && wantLevel <= 0.0f) { out[i * 2] = out[i * 2 + 1] = 0.0f; continue; }
        for (int k = SCORE_HOPE; k < SCORES; ++k) part[k] += ((k == playing ? 1.0f : 0.0f) - part[k]) * (k == playing ? 0.000012f : 0.000009f);       // some seconds

        Sound all;
        auto lay = [&](int k, auto &&play)
        {
            if (part[k] < 0.003f && k != playing) return;
            Sound s;
            play(s);
            all.dry.Add(s.dry, part[k]); all.wet.Add(s.wet, part[k]);
        };
        auto louder = [](Sound &s, float k) { s.dry.l *= k; s.dry.r *= k; s.wet.l *= k; s.wet.r *= k; };        // so that all of them are about as loud
        lay(SCORE_HOPE, [&](Sound &s) { hope.Play(s, drive); louder(s, 2.5f); });
        lay(SCORE_ORGAN, [&](Sound &s) { organ.Play(s, drive); louder(s, 3.3f); });
        lay(SCORE_CALM, [&](Sound &s) { calm.Play(s, space); });

        const float size = playing == SCORE_ORGAN ? 0.905f : playing == SCORE_HOPE ? 0.80f : 0.86f + 0.05f * space;     // a church, a studio, open space
        back += (size - back) * 0.00002f;
        const Stereo in = {all.wet.l * 0.32f, all.wet.r * 0.32f}, tail = room(in, back, 0.28f);
        out[i * 2] = tanhf((all.dry.l + tail.l * 0.55f) * level);
        out[i * 2 + 1] = tanhf((all.dry.r + tail.r * 0.55f) * level);
    }
}
