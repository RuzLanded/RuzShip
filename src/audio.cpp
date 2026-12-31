#include "audio.h"
#include "music.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <mutex>
#include <vector>

namespace
{
const int RATE = 44100;
const float DT = 1.0f / RATE, TAU = 6.2831853f;

// Written by the game, read by the audio thread.
struct Shared
{
    std::atomic<float> thrust[2], engines[2], pan[2], far[2];       // 0 = Super Heavy, 1 = Starship
    std::atomic<float> launch{0.0f}, air{1.0f}, wind{0.0f}, buffet{0.0f}, plasma{0.0f}, thrusters{0.0f}, flaps{0.0f},
                       water{0.0f}, vent{0.0f}, siren{0.0f}, board{0.0f}, echo{0.0f};
    std::atomic<float> boom{0.0f}, sonic{0.0f}, clang{0.0f}, shutter{0.0f}, whoosh{0.0f}, start[2], stop[2], burp[2];      // things that happen once
    std::atomic<int> chime{0};
} g;

struct Noise
{
    unsigned s;
    float operator()() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float)(s & 0xFFFFFF) / 8388608.0f - 1.0f; }
    float Half() { return 0.5f + 0.5f * (*this)(); }        // 0..1
};
Noise noise{0x1234567u};

// One-pole low-pass. k = cutoff as a share of the way per sample.
struct Low { float y = 0.0f; float operator()(float x, float k) { return y += (x - y) * k; } };
struct Low2 { Low a, b; float operator()(float x, float k) { return b(a(x, k), k); } };
// What is left between two cutoffs.
struct Band { Low hi, lo; float operator()(float x, float kHi, float kLo) { const float m = hi(x, kHi); return m - lo(m, kLo); } };

float K(float hz) { return 1.0f - expf(-TAU * hz / RATE); }
float Mix(float a, float b, float t) { return a + (b - a) * t; }
float Clamp(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

// Engine recordings from a microphone at the launch pad (see assets/sounds/SOURCES.md):
// the full roar close by, and the crackle of a rocket on its way up. Both loop.
std::vector<float> g_roar, g_crackle;

void LoadLoop(std::vector<float> &out, const char *path)
{
    Wave w = LoadWave(path);
    if (!IsWaveValid(w)) return;
    WaveFormat(&w, RATE, 32, 1);
    const float *v = (const float *)w.data;
    out.assign(v, v + w.frameCount);
    UnloadWave(w);
}

// Plays a loop at any speed, from two places at once for left and right.
struct Player
{
    double at = 0.0;
    float operator()(const std::vector<float> &w, int c) const
    {
        const size_t n = w.size();
        double p = at + c * n * 0.43;
        if (p >= n) p -= n;
        const size_t i = (size_t)p, j = i + 1 < n ? i + 1 : 0;
        const float f = (float)(p - i);
        return w[i] + (w[j] - w[i]) * f;
    }
    void Step(const std::vector<float> &w, double speed) { at += speed; if (at >= w.size()) at -= w.size(); }
};

// Sound needs time to arrive. Flying towards the camera or away from it changes the delay,
// and with it the pitch, all by itself.
struct Travel
{
    static const int N = 1 << 16;
    std::vector<float> b = std::vector<float>(N * 2, 0.0f);
    int w = 0;
    float d = 0.0f, old = 0.0f, fade = 1.0f;
    float At(float back, int c) const
    {
        const int i = (int)back;
        const float f = back - i;
        return Mix(b[((w - i) & (N - 1)) * 2 + c], b[((w - i - 1) & (N - 1)) * 2 + c], f);
    }
    void operator()(float v[2], float seconds)
    {
        static const float k = K(1.5f), step = 1.0f / (0.06f * RATE);
        w = (w + 1) & (N - 1);
        b[w * 2] = v[0]; b[w * 2 + 1] = v[1];
        const float goal = Clamp(seconds * RATE, 0.0f, N - 4.0f);
        if (fabsf(goal - d) > 0.14f * RATE && fade >= 1.0f) { old = d; d = goal; fade = 0.0f; }     // the camera jumped
        else d += Clamp((goal - d) * k, -0.16f, 0.16f);
        for (int c = 0; c < 2; ++c) v[c] = fade < 1.0f ? Mix(At(old, c), At(d, c), fade) : At(d, c);
        fade = std::min(fade + step, 1.0f);
    }
};

// One vehicle's engines: from the turbines spinning up to the last cough.
struct Engines
{
    explicit Engines(bool s) : ship(s) {}
    const bool ship;
    float thrust = 0, power = 0, throb = 0, pop[2] = {0, 0}, whine[2] = {0, 0}, pan = 0.5f;
    Low2 deep[2], veil[2];
    Band body[2], chuff;
    Low shiver, popLow[2], popEdge[2], thudLow;
    Player playRoar, playCrackle;
    Travel travel;
    struct Thud { float t = 9.0f, amp = 0.0f, phase = 0.0f, f = 1.0f; } thuds[10];
    float startT = 9.0f, startAmp = 0.0f, stopT = 9.0f, stopAmp = 0.0f, startPhase = 0.0f, stopPhase = 0.0f;

    // Super Heavy lights three engines, then ten, then twenty. Few engines: one thud each.
    void Start(float amp, float n)
    {
        startT = 0.0f; startAmp = amp;
        const bool all = n > 25.0f;
        const int rings = all ? 9 : std::max(1, std::min((int)(n + 0.5f), 6));
        for (int i = 0; i < 10; ++i)
        {
            thuds[i].t = i < rings ? -(0.20f + (all ? 0.33f * (i / 3) + 0.05f * (i % 3) : 0.085f * i) + 0.03f * noise.Half()) : 9.0f;
            thuds[i].amp = amp * (all ? 0.50f + 0.16f * (i / 3) : 0.62f) * (0.8f + 0.4f * noise.Half());
            thuds[i].phase = 0.0f;
            thuds[i].f = (ship ? 1.25f : 0.95f) + 0.2f * noise();
        }
    }
    void Stop(float amp) { stopT = 0.0f; stopAmp = amp; }
    // Leftover gas goes off in a bell: a short, soft thump with a tail of flame behind it.
    Thud burps[5];
    Low burpLow, burpHigh;
    void Burp(float amp) { Thud *old = burps; for (Thud &b : burps) if (b.t > old->t) old = &b; old->t = 0.0f; old->amp = amp; old->phase = 0.0f; old->f = (ship ? 1.2f : 0.9f) + 0.25f * noise(); }

    void Run(float out[2], float tThrust, float tEngines, float tPan, float far, float launch, float air, float board)
    {
        static const float kUp = K(4), kDown = K(1.1f), kParam = K(4), kFlutter = K(7), kPopLow = K(70), kPopEdge = K(4200), kThud = K(620), kPan = K(3);
        thrust += (tThrust - thrust) * (tThrust > thrust ? kUp : kDown);
        const float cluster = sqrtf(tEngines / 33.0f);
        if (tEngines > 0.0f) power += (cluster - power) * kParam;       // keeps its colour while fading out
        pan += (0.5f + 0.40f * tPan - pan) * kPan;

        // The roar shivers; a few engines on a slow descent breathe instead.
        throb += DT * (ship ? 2.3f : 1.6f); if (throb > 1.0f) throb -= 1.0f;
        const float small = 1.0f - power;
        const float flutter = std::max(1.0f + 20.0f * power * shiver(noise(), kFlutter) + (ship ? 0.10f : 0.22f) * small * sinf(TAU * throb), 0.25f);
        const float amp = thrust * (0.42f + 0.58f * power) * (0.62f + 0.60f * launch) * flutter * (ship ? 1.12f : 1.0f);
        const float tear = (1.0f - std::min(launch * 1.4f, 1.0f)) * (0.25f + 0.75f * power);

        // Crackle: little shock waves, a few of them much stronger than the rest.
        if (noise() > 1.0f - 0.0040f * power * power)
        {
            const float u = noise.Half(), a = 0.35f + 2.2f * u * u * u * u, side = 0.5f + 0.4f * noise();
            pop[0] += a * (1.0f - side); pop[1] += a * side;
        }
        // A big cluster sits lower than a small one, and Starship's six higher still.
        const float kDeep = lowK, kVeil = veilK, kHi = bodyHi, kLo = bodyLo;
        const bool real = !g_roar.empty() && !g_crackle.empty();

        // Turbines: only close by, or through the hull.
        const float spin = 0.55f + 0.45f * thrust, f0 = (ship ? 590.0f : 430.0f) * spin;
        for (int k = 0; k < 2; ++k) { whine[k] += DT * f0 * (k ? 1.503f : 1.0f) * (1.0f + 0.004f * sinf(TAU * throb * (k + 1))); if (whine[k] > 1.0f) whine[k] -= 1.0f; }
        const float close = std::max(expf(-far * 9.0f), board), turbine = (sinf(TAU * whine[0]) + 0.6f * sinf(TAU * whine[1])) * 0.030f * thrust * close * (ship ? 1.0f : 0.6f);

        // Lighting up: a hiss that rises, then a thud for every group.
        float once = 0.0f;
        if (startT < 3.0f)
        {
            startT += DT;
            const float rise = Clamp(startT / 0.30f, 0.0f, 1.0f), gone = expf(-std::max(startT - 0.30f, 0.0f) * 5.0f);
            startPhase += DT * (240.0f + 900.0f * rise * rise); if (startPhase > 1.0f) startPhase -= 1.0f;
            once += startAmp * rise * gone * (0.05f * sinf(TAU * startPhase) + 0.16f * chuff(noise(), kHi, kLo));
        }
        for (Thud &h : thuds)
        {
            if (h.t > 1.2f) continue;
            h.t += DT;
            if (h.t < 0.0f) continue;
            const float e = expf(-h.t * 8.5f) * std::min(h.t * 700.0f, 1.0f);
            h.phase += DT * h.f * (46.0f + 70.0f * expf(-h.t * 22.0f));
            once += h.amp * e * tanhf(1.7f * (sinf(TAU * h.phase) + 1.5f * thudLow(noise(), kThud)));
        }
        // Shutting down: the pressure lets go, a falling whistle, a few last coughs.
        if (stopT < 2.5f)
        {
            stopT += DT;
            stopPhase += DT * (170.0f + 720.0f * expf(-stopT * 2.6f)); if (stopPhase > 1.0f) stopPhase -= 1.0f;
            const float cough = 0.55f + 0.45f * sinf(TAU * 13.0f * stopT * (1.0f - 0.18f * stopT));
            once += stopAmp * (0.80f * expf(-stopT * 13.0f) * std::min(stopT * 900.0f, 1.0f) * tanhf(3.0f * thudLow(noise(), kThud)) +
                               0.030f * sinf(TAU * stopPhase) * expf(-stopT * 2.4f) + 0.42f * chuff(noise(), kHi, kLo) * cough * expf(-stopT * 3.2f));
        }

        float gust = 0.0f;
        for (Thud &b : burps)
        {
            if (b.t > 0.9f) continue;
            b.t += DT;
            b.phase += DT * b.f * (58.0f + 120.0f * expf(-b.t * 30.0f));
            once += b.amp * std::min(b.t * 260.0f, 1.0f) * expf(-b.t * 17.0f) * 0.75f * sinf(TAU * b.phase);
            gust += b.amp * std::min(b.t * 90.0f, 1.0f) * expf(-b.t * 7.5f);
        }
        if (gust > 0.001f) { static const float kTop = K(950), kFloor = K(140); const float n = burpHigh(noise(), kTop); once += 1.5f * gust * tanhf(2.2f * (n - burpLow(n, kFloor))); }

        for (int c = 0; c < 2; ++c)
        {
            const float w = noise(), lo = deep[c](w, kDeep) * 9.0f, mid = body[c](w, kHi, kLo) * 2.4f;
            pop[c] *= 0.9950f;
            const float p = popEdge[c](pop[c], kPopEdge), pops = p - popLow[c](p, kPopLow);
            // Overdriving the deep part adds overtones, so small speakers carry it too.
            float v = amp * (ship ? 0.72f : 0.85f) * tanhf(lo * 2.6f);
            if (real)
            {
                const float rec = playRoar(g_roar, c) * (1.0f - tear) + playCrackle(g_crackle, c) * 1.15f * tear;
                v += amp * (veil[c](rec, kVeil) * (1.5f + 2.6f * air) + mid * (ship ? 0.42f : 0.25f) + pops * 0.7f * air * power);
            }
            else v += amp * (mid * (0.35f + (0.90f + 0.75f * power) * air) + pops * 2.0f * air);
            out[c] = v + turbine + once;
        }
        if (real)
        {
            const double speed = (ship ? 1.34 : 1.10) - 0.16 * power;       // the big cluster sits lower
            playRoar.Step(g_roar, speed); playCrackle.Step(g_crackle, speed);
        }
        travel(out, far * (1.0f - board));
        out[0] *= 1.41f * cosf(0.25f * TAU * pan); out[1] *= 1.41f * sinf(0.25f * TAU * pan);
    }

    // Filter settings, once per block. Thin air and distance swallow the high notes.
    float lowK = 0.01f, veilK = 0.1f, bodyHi = 0.1f, bodyLo = 0.01f;
    void Tune(float air, float far)
    {
        lowK = K((ship ? 128.0f : 95.0f) - 30.0f * power);
        veilK = K((420.0f + 9500.0f * air * air * (0.45f + 0.55f * power)) / (1.0f + 1.6f * far));
        bodyHi = K(ship ? 860.0f : 480.0f); bodyLo = K(ship ? 170.0f : 95.0f);
    }
};

// Struck metal: partials that do not belong together, each with its own decay.
struct Metal
{
    float t = 9.0f, amp = 0.0f, tune = 1.0f, phase[7] = {};
    void Hit(float a, float pitch) { t = 0.0f; amp = a; tune = pitch; }
    float operator()()
    {
        if (t > 3.5f) return 0.0f;
        static const float F[7] = {87.0f, 146.0f, 229.0f, 341.0f, 497.0f, 743.0f, 1130.0f}, A[7] = {1.0f, 0.75f, 0.60f, 0.42f, 0.30f, 0.20f, 0.12f}, D[7] = {1.5f, 1.9f, 2.6f, 3.4f, 4.6f, 7.0f, 11.0f};
        t += DT;
        float v = 0.0f;
        for (int i = 0; i < 7; ++i)
        {
            phase[i] += DT * F[i] * tune; if (phase[i] > 1.0f) phase[i] -= 1.0f;
            v += A[i] * expf(-t * D[i]) * sinf(TAU * phase[i]);
        }
        return amp * (0.34f * v + 0.7f * noise() * expf(-t * 160.0f)) * std::min(t * 2000.0f, 1.0f);
    }
};

// An explosion or a heavy thump: a falling low tone, a rolling blast behind it, a hard edge in front.
struct Boom
{
    float amp = 0.0f, t = 99.0f, phase = 0.0f, tone = 0.0f, roll = 0.0f, edge = 0.0f, late = 0.0f;
    float Left() const { return amp * expf(-t * 1.5f); }
    void Hit(float a) { amp = a; t = phase = 0.0f; }
    void Step()
    {
        t += DT;
        const float len = 0.55f + 0.75f * amp;                       // bigger = longer
        tone = sinf(phase) * expf(-t * 2.0f / len);
        phase += TAU * DT * (40.0f + 95.0f * expf(-t * 7.0f));
        roll = expf(-t * 1.15f / len); edge = expf(-t * 55.0f); late = expf(-t * 2.6f / len);
    }
    float operator()(float rumble, float body, float hard) const { return amp * 1.5f * (0.75f * tanhf(2.4f * (tone + rumble * roll * 0.9f + hard * edge * 0.5f)) + body * 3.6f * late) * roll; }
};

// The minigames answer with a few notes: up when it went well, down when it did not.
struct Chime
{
    struct Note { float at, freq, len, loud; };
    Note notes[6] = {};
    int n = 0;
    float t = 99.0f, phase[6] = {};
    void Play(int kind, int steps)
    {
        // Single keys climb a scale, whole chords only a half tone at a time, and never into the shrill.
        static const float CLIMB[] = {0, 2, 4, 7, 9, 12, 14, 16};
        const float up = powf(2.0f, (kind == 2 ? CLIMB[std::max(0, std::min(steps, 7))] : (float)std::max(0, std::min(steps, 8))) / 12.0f);
        auto set = [&](std::initializer_list<Note> l) { n = 0; for (const Note &k : l) { notes[n] = k; notes[n++].freq *= up; } t = 0.0f; for (float &p : phase) p = 0.0f; };
        switch (kind)
        {
            case 1: set({{0.0f, 659.3f, 0.10f, 0.5f}, {0.11f, 880.0f, 0.16f, 0.6f}}); break;                                   // something to do
            case 2: set({{0.0f, 1046.5f, 0.07f, 0.6f}}); break;                                                               // key
            case 3: set({{0.0f, 1046.5f, 0.20f, 0.8f}, {0.07f, 1318.5f, 0.22f, 0.8f}, {0.14f, 1568.0f, 0.28f, 0.8f}, {0.21f, 2093.0f, 0.50f, 0.9f}}); break;  // perfect
            case 4: set({{0.0f, 1046.5f, 0.16f, 0.8f}, {0.09f, 1568.0f, 0.34f, 0.8f}}); break;                                 // good
            case 5: set({{0.0f, 784.0f, 0.24f, 0.7f}}); break;                                                                // so-so
            case 6: set({{0.0f, 311.1f, 0.22f, 1.1f}, {0.16f, 233.1f, 0.50f, 1.2f}}); break;                                   // missed
            case 9: set({{0.0f, 1174.7f, 0.05f, 0.42f}}); break;                                                             // the menu: another line, a page further in, back again
            case 10: set({{0.0f, 587.3f, 0.10f, 0.52f}, {0.055f, 880.0f, 0.18f, 0.52f}}); break;
            case 11: set({{0.0f, 880.0f, 0.10f, 0.44f}, {0.055f, 587.3f, 0.18f, 0.44f}}); break;
            case 12: set({{0.0f, 293.7f, 0.50f, 0.42f}, {0.06f, 440.0f, 0.55f, 0.38f}, {0.12f, 587.3f, 0.80f, 0.40f}, {0.20f, 880.0f, 1.10f, 0.26f}}); break;       // here we go
            case 7: set({{0.0f, 174.6f, 0.16f, 1.2f}}); break;                                                                // wrong key
            case 8: set({{0.0f, 523.3f, 0.30f, 0.7f}, {0.13f, 659.3f, 0.30f, 0.7f}, {0.26f, 784.0f, 0.34f, 0.7f}, {0.42f, 1046.5f, 1.30f, 0.8f}, {0.42f, 1318.5f, 1.30f, 0.6f}, {0.42f, 1568.0f, 1.30f, 0.6f}}); break;
            // Pip talks in chords, four words of them.
            case 20: set({{0.0f, 587.3f, 0.26f, 0.42f}, {0.0f, 740.0f, 0.26f, 0.36f}, {0.0f, 880.0f, 0.26f, 0.34f}, {0.17f, 659.3f, 0.42f, 0.42f}, {0.17f, 880.0f, 0.42f, 0.36f}, {0.17f, 1108.7f, 0.42f, 0.32f}}); break;
            case 21: set({{0.0f, 659.3f, 0.20f, 0.42f}, {0.0f, 987.8f, 0.20f, 0.36f}, {0.12f, 587.3f, 0.20f, 0.42f}, {0.12f, 880.0f, 0.20f, 0.36f}, {0.27f, 740.0f, 0.46f, 0.42f}, {0.27f, 1174.7f, 0.46f, 0.32f}}); break;
            case 22: set({{0.0f, 440.0f, 0.24f, 0.46f}, {0.0f, 659.3f, 0.24f, 0.38f}, {0.15f, 493.9f, 0.24f, 0.46f}, {0.15f, 740.0f, 0.24f, 0.38f}, {0.32f, 587.3f, 0.50f, 0.42f}, {0.32f, 880.0f, 0.50f, 0.36f}}); break;
            case 23: set({{0.0f, 880.0f, 0.16f, 0.40f}, {0.0f, 1108.7f, 0.16f, 0.34f}, {0.10f, 740.0f, 0.16f, 0.40f}, {0.10f, 987.8f, 0.16f, 0.34f}, {0.24f, 587.3f, 0.52f, 0.44f}, {0.24f, 987.8f, 0.52f, 0.34f}}); break;
            default: break;
        }
    }
    float operator()()
    {
        if (t > 3.0f) return 0.0f;
        t += DT;
        float sum = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            const float age = t - notes[i].at;
            if (age <= 0.0f) continue;
            phase[i] += DT * notes[i].freq; if (phase[i] > 1.0f) phase[i] -= 1.0f;
            const float env = std::min(age / 0.004f, 1.0f) * expf(-age * 3.6f / notes[i].len);
            sum += notes[i].loud * env * (sinf(TAU * phase[i]) + 0.28f * sinf(2.0f * TAU * phase[i]) * expf(-age * 9.0f) + 0.12f * sinf(3.0f * TAU * phase[i]) * expf(-age * 14.0f));
        }
        return 0.32f * sum;
    }
};

// What comes back from the hills, the halls and the tower.
struct Echo
{
    std::vector<float> b = std::vector<float>(1 << 16, 0.0f);
    int w = 0;
    Low damp[4];
    void operator()(float in, float out[2])
    {
        static const float TIME[4] = {0.173f, 0.287f, 0.431f, 0.673f}, k = K(1100);
        const int mask = (1 << 16) - 1;
        w = (w + 1) & mask;
        float sum = 0.0f;
        out[0] = out[1] = 0.0f;
        for (int i = 0; i < 4; ++i)
        {
            const float v = damp[i](b[(w - (int)(TIME[i] * RATE)) & mask], k);
            sum += v;
            out[i & 1] += v; out[1 - (i & 1)] += 0.35f * v;
        }
        b[w] = in + 0.175f * sum;
    }
};

void FlightSound(void *buffer, unsigned int frames)
{
    static Engines eng[2] = {Engines(false), Engines(true)};
    static Metal clang, creak;
    static Echo echo;
    static float launch = 0, air = 1, wind = 0, buffet = 0, plasma = 0, puff = 0, flaps = 0, water = 0, vent = 0, siren = 0, board = 0, wet = 0;
    static Boom booms[4];
    static Chime chime;
    static float sonic = 0, sonicT = 99, crack = 0, flapPhase = 0, sirenT = 0, sirenPhase[2] = {0, 0}, shutT = 9.0f, swish = 0.0f, swishT = 9.0f, peak = 0, spit[2] = {0, 0};
    static Low2 blast[2], muffled[2], rush[2], shake, horn;
    static Band blow[2], fizz[2], hiss[2], spray[2], thump[2], sweep[2];
    static Low crackLow, sway, swell, tremble, spitLow[2];
    static const float kSlow = K(3), kParam = K(4), kQuick = K(26), kCrackLow = K(28), kBlast = K(170), kBlow = K(700), kBlowLo = K(220), kRush = K(210), kFizz = K(3600), kFizzLo = K(420),
                       kHissHi = K(9000), kHissLo = K(2100), kSprayHi = K(5200), kSprayLo = K(600), kMuffle = K(300), kShake = K(46), kSwell = K(0.9f), kHorn = K(1500), kBody = K(480), kBodyLo = K(95), kTremble = K(5), kSpit = K(2400);

    float *out = (float *)buffer;
    const float tLaunch = g.launch, tAir = g.air, tWind = g.wind, tBuffet = g.buffet, tPlasma = g.plasma, tPuff = g.thrusters, tFlaps = g.flaps, tWater = g.water, tVent = g.vent, tSiren = g.siren, tBoard = g.board, tEcho = g.echo;
    float tThrust[2], tEngines[2], tPan[2], tFar[2];
    for (int k = 0; k < 2; ++k)
    {
        tThrust[k] = g.thrust[k]; tEngines[k] = g.engines[k]; tPan[k] = g.pan[k]; tFar[k] = g.far[k];
        const float start = g.start[k].exchange(0.0f), stop = g.stop[k].exchange(0.0f);
        if (start > 0.0f) eng[k].Start(start, tEngines[k]);
        if (stop > 0.0f) eng[k].Stop(stop);
        if (const float pop = g.burp[k].exchange(0.0f); pop > 0.0f) eng[k].Burp(pop);
        eng[k].Tune(air, tFar[k]);
    }
    const float hit = g.boom.exchange(0.0f), snap = g.sonic.exchange(0.0f), bang = g.clang.exchange(0.0f);
    if (hit > 0.0f) std::min_element(booms, booms + 4, [](const Boom &a, const Boom &b) { return a.Left() < b.Left(); })->Hit(hit);
    if (snap > 0.0f) { sonic = snap; sonicT = 0; }
    if (bang > 0.0f) clang.Hit(bang, 0.94f + 0.12f * noise.Half());
    if (g.shutter.exchange(0.0f) > 0.0f) shutT = 0.0f;
    if (const int tune = g.chime.exchange(0)) chime.Play(tune & 255, tune >> 8);
    if (const float w = g.whoosh.exchange(0.0f); w > 0.0f) { swish = w; swishT = 0.0f; }
    const float swell01 = swishT < 1.5f ? sinf(3.14159f * powf(swishT / 1.5f, 0.62f)) : 0.0f, kSwish = K(150.0f + 900.0f * swell01 * swell01), kSwishLo = K(60.0f + 260.0f * swell01);

    for (unsigned i = 0; i < frames; ++i)
    {
        launch += (tLaunch - launch) * kParam; air += (tAir - air) * kParam; wind += (tWind - wind) * kParam; buffet += (tBuffet - buffet) * kParam;
        plasma += (tPlasma - plasma) * kParam; puff += (tPuff - puff) * kQuick; flaps += (tFlaps - flaps) * kQuick; water += (tWater - water) * kParam;
        vent += (tVent - vent) * kParam; siren += (tSiren - siren) * kParam; board += (tBoard - board) * kQuick; wet += (tEcho - wet) * kParam;

        float v[2] = {0, 0}, e[2];
        for (Engines &n : eng)
        {
            if (n.thrust < 0.0005f && tThrust[n.ship] <= 0.0f && n.startT > 2.9f && n.stopT > 2.4f && n.thuds[0].t > 1.2f && std::all_of(std::begin(n.burps), std::end(n.burps), [](const Engines::Thud &b) { return b.t > 0.9f; })) { e[0] = e[1] = 0.0f; n.travel(e, tFar[n.ship]); }
            else n.Run(e, tThrust[n.ship], tEngines[n.ship], tPan[n.ship], tFar[n.ship], launch, air, board);
            v[0] += e[0]; v[1] += e[1];
        }

        // Air over the hull. Belly first it shakes the whole ship.
        const float gust = std::max(0.6f + 9.0f * sway(noise(), kSlow), 0.2f), rattle = 0.5f + 10.0f * fabsf(tremble(noise(), kTremble));
        const float shudder = buffet * rattle * tanhf(16.0f * shake(noise(), kShake));

        // Plasma: a deep rush that swells, with a fire in front of it and a hull that groans.
        const float heave = Clamp(0.75f + 26.0f * swell(noise(), kSwell), 0.35f, 1.4f);
        if (plasma > 0.02f)
        {
            if (noise() > 1.0f - 0.0022f * plasma) { const float u = noise.Half(); spit[noise() > 0.0f] += 0.25f + 1.4f * u * u * u; }
            if (creak.t > 1.0f && noise.Half() > 1.0f - 0.55f * plasma * DT) creak.Hit((0.12f + 0.25f * board) * plasma, 0.55f + 0.6f * noise.Half());
        }
        const float groan = creak();

        flapPhase += DT * (145.0f + 150.0f * std::min(flaps, 1.0f)); if (flapPhase > 1.0f) flapPhase -= 1.0f;
        const float whirr = 0.055f * std::min(flaps * 2.0f, 1.0f) * (sinf(TAU * flapPhase) + 0.5f * sinf(2.0f * TAU * flapPhase) + 0.35f * sinf(3.0f * TAU * flapPhase));

        for (int c = 0; c < 2; ++c)
        {
            const float w = noise();
            v[c] += wind * blow[c](noise(), kBlow, kBlowLo) * 2.6f * gust * 0.55f + 0.42f * shudder;
            spit[c] *= 0.990f;
            if (plasma > 0.002f) v[c] += plasma * (0.95f * heave * tanhf(7.5f * rush[c](w, kRush)) + 0.55f * fizz[c](w, kFizz, kFizzLo) * (0.4f + 0.6f * heave) + 0.45f * spitLow[c](spit[c], kSpit)) + groan;
            v[c] += puff * 0.42f * hiss[c](noise(), kHissHi, kHissLo) + whirr;
        }
        // A microphone inside the hull hears everything through the steel.
        if (board > 0.002f)
            for (int c = 0; c < 2; ++c) v[c] = Mix(v[c], muffled[c](v[c], kMuffle) * 1.7f + 0.10f * v[c], board);
        else for (int c = 0; c < 2; ++c) muffled[c](v[c], kMuffle);

        float room = 0.0f;
        for (Boom &b : booms) if (b.t < 9.0f) { b.Step(); room = std::max(room, std::min(b.amp, 1.0f) * expf(-b.t * 5.0f)); }

        // Two shock waves an eighth of a second apart.
        const float before = sonicT;
        sonicT += DT;
        if ((before <= 0.0f && sonicT > 0.0f) || (before < 0.13f && sonicT >= 0.13f)) crack = sonic * 1.7f;
        crack *= 0.9990f;
        const float shock = crack - crackLow(crack, kCrackLow), tail = sonicT < 4.0f ? sonic * expf(-sonicT * 2.4f) : 0.0f;

        const float metal = clang();

        // The siren winds up and down; a second horn stands further away.
        float wail = 0.0f;
        if (siren > 0.001f)
        {
            sirenT += DT;
            const float f = 415.0f + 330.0f * (0.5f - 0.5f * cosf(TAU * sirenT / 3.4f));
            for (int k = 0; k < 2; ++k)
            {
                sirenPhase[k] += DT * f * (k ? 0.994f : 1.0f); if (sirenPhase[k] > 1.0f) sirenPhase[k] -= 1.0f;
                wail += (k ? 0.5f : 1.0f) * tanhf(2.4f * sinf(TAU * sirenPhase[k]));
            }
            wail = 0.105f * siren * horn(wail, kHorn);
        }
        else sirenT = 0.0f;

        const float duck = 1.0f - 0.55f * room;      // the engines make room for the hit
        float x[2], send = 0.0f;
        for (int c = 0; c < 2; ++c)
        {
            const float rumble = blast[c](noise(), kBlast) * 7.0f;
            const float body = thump[c](noise(), kBody, kBodyLo), hard = noise();
            float bangs = 0.0f;
            for (const Boom &b : booms) if (b.t < 9.0f) bangs += b(rumble, body, hard);
            const float jets = (water * 0.62f + vent * 0.10f) * spray[c](noise(), kSprayHi, kSprayLo);
            x[c] = v[c] * duck + bangs + shock * 1.2f + tail * rumble * 0.9f + metal + jets + wail;
            send += 0.5f * (0.10f * v[c] + 0.34f * bangs + 0.55f * shock + 0.55f * metal + 0.55f * wail);
        }
        // A hull that swings round pushes the air aside: it swells, passes from left to right, and is gone.
        if (swishT < 1.5f)
        {
            swishT += DT;
            const float env = powf(std::max(sinf(3.14159f * powf(std::min(swishT / 1.5f, 1.0f), 0.62f)), 0.0f), 1.6f) * swish, pan = Clamp(swishT / 1.1f, 0.0f, 1.0f);
            for (int c = 0; c < 2; ++c) { const float s = sweep[c](noise(), kSwish, kSwishLo) * env * (c ? 0.45f + 0.75f * pan : 1.2f - 0.75f * pan) * 3.4f; x[c] += s; send += 0.2f * s; }
        }
        float back[2];
        echo(send * wet, back);

        // The shutter of a camera: two clicks.
        float click = 0.0f;
        if (shutT < 0.3f) { shutT += DT; click = 0.5f * noise() * (expf(-shutT * 420.0f) + (shutT > 0.075f ? 0.7f * expf(-(shutT - 0.075f) * 300.0f) : 0.0f)); }

        click += chime();

        // Everything together may not get louder than the speakers can take: turn it down
        // smoothly first, only then round off what is left.
        peak = std::max(std::max(fabsf(x[0] + back[0]), fabsf(x[1] + back[1])), peak * 0.99996f);
        const float gain = 1.0f / std::max(1.0f, 0.55f + 0.45f * peak);
        for (int c = 0; c < 2; ++c) out[i * 2 + c] = tanhf((x[c] + back[c]) * 1.05f * gain + click) * 0.92f;
    }
}
}

void RenderFlightSound(float *stereo, unsigned frames) { FlightSound(stereo, frames); }

// ---- Speakers, or a video ------------------------------------------------------------------------
// Both synthesisers remember where they are, so only one side may ask them at a time.
static std::mutex g_synth, g_tune;
static std::atomic<bool> g_taken{false};
static std::vector<float> g_staging;            // the recording of the separation, stereo
static size_t g_stagingAt = (size_t)-1;
static void Speakers(std::mutex &m, void *buffer, unsigned int frames, void (*from)(void *, unsigned int))
{
    if (!g_taken && m.try_lock()) { from(buffer, frames); m.unlock(); }
    else memset(buffer, 0, (size_t)frames * 2 * sizeof(float));
}
static void FlightSpeakers(void *buffer, unsigned int frames) { Speakers(g_synth, buffer, frames, FlightSound); }
static void MusicSpeakers(void *buffer, unsigned int frames) { Speakers(g_tune, buffer, frames, MusicStream); }
void TakeOverSound(bool on)
{
    g_taken = on;
    g_synth.lock(); g_synth.unlock();           // whoever is still at it has finished now
    g_tune.lock(); g_tune.unlock();
    g_stagingAt = (size_t)-1;
    if (on && g_roar.empty()) LoadEngineSounds();
}
void RenderAllSound(float *stereo, unsigned frames, bool withMusic)
{
    std::lock_guard<std::mutex> a(g_synth), b(g_tune);
    FlightSound(stereo, frames);
    static std::vector<float> tune;
    tune.assign((size_t)frames * 2, 0.0f);
    if (withMusic) MusicStream(tune.data(), frames);
    for (size_t i = 0; i < (size_t)frames * 2; ++i)
    {
        float v = stereo[i] + tune[i];
        if (g_stagingAt < g_staging.size()) v += 0.85f * g_staging[g_stagingAt++];
        const float l = fabsf(v);
        stereo[i] = l < 0.75f ? v : copysignf(0.75f + 0.24f * tanhf((l - 0.75f) / 0.24f), v);      // several at once: rounded off
    }
}
void LoadEngineSounds()
{
    LoadLoop(g_roar, "assets/sounds/engine_roar.wav");
    LoadLoop(g_crackle, "assets/sounds/engine_crackle.wav");
}
// Several of the recordings start or stop at full loudness, which pops. Ramp
// both ends (5 ms in, a quarter of a second out) while loading.
static Sound LoadFaded(const char *path)
{
    Wave w = LoadWave(path);
    if (!IsWaveValid(w)) return LoadSound(path);
    WaveFormat(&w, w.sampleRate, 32, w.channels);
    float *v = (float *)w.data;
    const int n = (int)w.frameCount, ch = (int)w.channels;
    const int in = std::max(1, (int)(w.sampleRate * 0.005f)), out = std::max(1, std::min((int)(w.sampleRate * 0.25f), n / 2));
    for (int i = 0; i < n; ++i)
    {
        float k = std::min(1.0f, (float)i / in);
        if (n - 1 - i < out) { const float t = (float)(n - 1 - i) / out; k *= t * t * (3.0f - 2.0f * t); }
        for (int c = 0; c < ch; ++c) v[i * ch + c] *= k;
    }
    Sound s = LoadSoundFromWave(w);
    WaveFormat(&w, RATE, 32, 2);                // the same for a video
    g_staging.assign((float *)w.data, (float *)w.data + (size_t)w.frameCount * 2);
    UnloadWave(w);
    return s;
}

void InitMissionAudio(MissionAudio& a)
{
    InitAudioDevice();
    if (!IsAudioDeviceReady()) return;
    a.separation = LoadFaded("assets/sounds/stage_separation.wav");
    a.ready = true;
    SetSoundVolume(a.separation, 0.85f);

    LoadEngineSounds();
    a.engine = LoadAudioStream(RATE, 32, 2);
    SetAudioStreamCallback(a.engine, FlightSpeakers);
    PlayAudioStream(a.engine);
    a.music = LoadAudioStream(RATE, 32, 2);
    SetAudioStreamCallback(a.music, MusicSpeakers);
    PlayAudioStream(a.music);
    SetMissionVolume(a, a.volume, a.muted);
}

void PlayMissionAudioEvents(MissionAudio& a, bool separation)
{
    if (separation && g_taken) { g_stagingAt = 0; PlayClang(0.6f); return; }
    if (!a.ready) return;
    if (separation) { PlaySound(a.separation); PlayClang(0.6f); }
}

void StopMissionSounds(MissionAudio& a)
{
    if (!a.ready) return;
    StopSound(a.separation);
}

void PauseMissionSounds(MissionAudio& a, bool paused)
{
    if (!a.ready) return;
    if (paused) PauseSound(a.separation); else ResumeSound(a.separation);
}

void SetFlightSound(const FlightMix &m)
{
    for (int k = 0; k < 2; ++k)
    {
        g.thrust[k] = m.vehicle[k].thrust; g.engines[k] = m.vehicle[k].engines;
        g.pan[k] = m.vehicle[k].pan; g.far[k] = m.vehicle[k].delay;
    }
    g.launch = m.launch; g.air = m.air; g.wind = m.wind; g.buffet = m.buffet; g.plasma = m.plasma; g.thrusters = m.thrusters; g.flaps = m.flaps;
    g.water = m.water; g.vent = m.vent; g.siren = m.siren; g.board = m.board; g.echo = m.echo;
}

void PlayBoom(float strength) { g.boom = std::max(g.boom.load(), strength); }
void PlaySonicBoom(float strength) { g.sonic = strength; }
void PlayClang(float strength) { g.clang = std::max(g.clang.load(), strength); }
void PlayEngineStart(bool ship, float strength) { g.start[ship] = strength; }
void PlayEngineStop(bool ship, float strength) { g.stop[ship] = strength; }
void PlayAfterfire(bool ship, float strength) { g.burp[ship] = strength; }
void PlayShutter() { g.shutter = 1.0f; }
void PlayChime(int kind, int steps) { if (kind) g.chime = kind | steps << 8; }
void PlayWhoosh(float strength) { g.whoosh = strength; }
void SetMissionVolume(MissionAudio& a, float volume, bool muted)
{
    a.volume = std::max(0.0f, std::min(volume, 1.0f));
    a.muted = muted;
    if (a.ready) SetMasterVolume(muted ? 0.0f : a.volume);
}

void CloseMissionAudio(MissionAudio& a)
{
    if (a.ready)
    {
        StopAudioStream(a.music);
        UnloadAudioStream(a.music);
        StopAudioStream(a.engine);
        UnloadAudioStream(a.engine);
        UnloadSound(a.separation);
        CloseAudioDevice();
    }
    a.ready = false;
}
