// Renders the sound engine without a sound card: a few scenes, each as a WAV file and a
// spectrogram, with the loudness of every half second.
//
//   g++ -std=c++17 -O2 -Isrc tools/sound_test.cpp src/audio.cpp src/music.cpp -o sound_test.exe -lraylib -lopengl32 -lgdi32 -lwinmm
//   sound_test.exe <folder that exists>       (from the project folder)

#include "audio.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <complex>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

namespace
{
const int RATE = 44100, BLOCK = 735;        // one frame of the game
float Up(float t, float a, float b) { return std::max(0.0f, std::min((t - a) / (b - a), 1.0f)); }

void Fft(std::vector<std::complex<float>> &a)
{
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; ++i) { size_t bit = n >> 1; for (; j & bit; bit >>= 1) j ^= bit; j ^= bit; if (i < j) std::swap(a[i], a[j]); }
    for (size_t len = 2; len <= n; len <<= 1)
        for (size_t i = 0; i < n; i += len)
            for (size_t k = 0; k < len / 2; ++k)
            {
                const std::complex<float> w = std::polar(1.0f, -6.2831853f * k / len), u = a[i + k], v = a[i + k + len / 2] * w;
                a[i + k] = u + v; a[i + k + len / 2] = u - v;
            }
}

void Picture(const std::vector<float> &s, const std::string &file)
{
    const int N = 2048, W = 900, H = 300, frames = (int)s.size() / 2;
    Image img = GenImageColor(W, H, BLACK);
    for (int x = 0; x < W; ++x)
    {
        std::vector<std::complex<float>> a(N);
        const int at = (int)((double)x / W * (frames - N));
        for (int i = 0; i < N; ++i) a[i] = 0.5f * (s[(at + i) * 2] + s[(at + i) * 2 + 1]) * (0.5f - 0.5f * cosf(6.2831853f * i / N));
        Fft(a);
        for (int y = 0; y < H; ++y)         // 25 Hz at the bottom, 16 kHz at the top
        {
            const float hz = 25.0f * powf(640.0f, 1.0f - (float)y / H), db = 20.0f * log10f(std::abs(a[std::min((int)(hz * N / RATE + 0.5f), N / 2 - 1)]) / (N * 0.25f) + 1e-7f);
            const float v = Up(db, -85.0f, -20.0f);
            ImageDrawPixel(&img, x, y, {(unsigned char)(255 * std::min(v * 1.6f, 1.0f)), (unsigned char)(255 * Up(v, 0.35f, 0.95f)), (unsigned char)(255 * (v < 0.4f ? v : Up(v, 0.7f, 1.0f))), 255});
        }
    }
    ExportImage(img, file.c_str());
    UnloadImage(img);
}

void Scene(const std::string &dir, const char *name, float length, const std::function<void(float, float, FlightMix &)> &play)
{
    std::vector<float> s;
    const auto t0 = std::chrono::steady_clock::now();
    float last = -1.0f;
    for (float t = 0.0f; t < length; t += (float)BLOCK / RATE)
    {
        FlightMix m;
        play(t, last, m);
        last = t;
        SetFlightSound(m);
        const size_t at = s.size();
        s.resize(at + BLOCK * 2);
        RenderFlightSound(&s[at], BLOCK);
    }
    const double took = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    printf("%s: %.1f%% of one processor core\n  dB:", name, 100.0 * took / length);
    int bad = 0, loud = 0;
    float jump = 0.0f, dc = 0.0f;
    for (size_t i = 0; i < s.size(); ++i) { if (!std::isfinite(s[i])) ++bad; if (fabsf(s[i]) > 0.90f) ++loud; dc += s[i]; if (i > 1) jump = std::max(jump, fabsf(s[i] - s[i - 2])); }
    const size_t half = RATE;       // half a second, two channels
    for (size_t i = 0; i + half <= s.size(); i += half)
    {
        double e = 0.0;
        for (size_t k = 0; k < half; ++k) e += s[i + k] * s[i + k];
        printf(" %.0f", 10.0 * log10(e / half + 1e-9));
    }
    printf("\n  broken samples %d, near the limit %.2f%%, biggest step %.2f, offset %.4f\n", bad, 100.0 * loud / s.size(), jump, dc / s.size());
    Wave w = {(unsigned)(s.size() / 2), RATE, 32, 2, s.data()};
    ExportWave(w, (dir + "/" + name + ".wav").c_str());
    Picture(s, dir + "/" + name + ".png");
}
} // namespace

int main(int argc, char **argv)
{
    if (argc < 2) { printf("sound_test <folder>\n"); return 1; }
    SetTraceLogLevel(LOG_WARNING);
    LoadEngineSounds();
    const std::string dir = argv[1];
    auto at = [](float t, float last, float when) { return t >= when && last < when; };

    Scene(dir, "1_launch", 24.0f, [&](float t, float last, FlightMix &m)
    {
        const float fly = std::max(t - 10.0f, 0.0f), far = 65.0f + 6.0f * fly * fly;
        m.siren = Up(t, 0.0f, 0.3f) * (1.0f - Up(t, 6.5f, 9.0f)); m.vent = t < 10.0f ? 0.6f : 0.0f; m.water = 0.6f * Up(t, 6.0f, 7.0f) * (1.0f - Up(t, 18.0f, 22.0f));
        m.vehicle[0] = {t > 7.0f ? 0.9f * Up(t, 7.0f, 10.0f) / (1.0f + far / 140.0f) : 0.0f, t > 7.0f ? 33.0f : 0.0f, 0.0f, std::min(far / 260.0f, 0.8f)};
        m.launch = t > 10.0f ? expf(-fly / 9.0f) : 0.35f; m.echo = expf(-far / 700.0f); m.air = expf(-far / 2000.0f); m.wind = Up(t, 12.0f, 22.0f);
        if (at(t, last, 7.0f)) { PlayEngineStart(false, 0.7f); PlayBoom(0.30f); }
        if (at(t, last, 10.0f)) PlayBoom(1.3f);
    });
    Scene(dir, "2_starship", 14.0f, [&](float t, float last, FlightMix &m)
    {
        const bool on = t > 1.0f && t < 9.0f, board = t > 5.0f && t < 7.0f;
        m.vehicle[1] = {on ? (board ? 0.85f : 0.55f) : 0.0f, on ? 6.0f : 0.0f, 0.3f, 0.2f};
        m.air = 0.05f; m.launch = 0.0f; m.board = board ? 1.0f : 0.0f; m.thrusters = (t > 11.0f && t < 11.6f) || (t > 12.2f && t < 12.5f) ? 0.4f : 0.0f;
        if (at(t, last, 1.0f)) PlayEngineStart(true, 0.8f);
        if (at(t, last, 9.0f)) PlayEngineStop(true, 0.8f);
    });
    Scene(dir, "3_entry_and_catch", 26.0f, [&](float t, float last, FlightMix &m)
    {
        m.plasma = 0.8f * Up(t, 0.0f, 4.0f) * (1.0f - Up(t, 9.0f, 12.0f)); m.buffet = 0.8f * Up(t, 9.0f, 13.0f) * (1.0f - Up(t, 16.0f, 17.0f)); m.wind = 0.5f * Up(t, 8.0f, 13.0f) * (1.0f - Up(t, 19.0f, 22.0f));
        m.flaps = (t > 13.0f && t < 13.6f) || (t > 15.8f && t < 17.0f) ? 0.7f : 0.0f; m.air = Up(t, 6.0f, 12.0f); m.echo = Up(t, 14.0f, 20.0f);
        const float n = t < 16.0f ? 0.0f : (t < 19.0f ? 3.0f : (t < 22.5f ? 2.0f : 0.0f));
        m.vehicle[1] = {n > 0.0f ? 0.65f : 0.0f, n, 0.0f, 0.25f}; m.launch = 0.0f;
        if (at(t, last, 16.0f)) PlayEngineStart(true, 0.8f);
        if (at(t, last, 19.0f)) PlayEngineStop(true, 0.32f);
        if (at(t, last, 22.5f)) { PlayEngineStop(true, 0.8f); PlayClang(0.8f); PlayBoom(0.30f); }
    });
    Scene(dir, "4_explosion", 10.0f, [&](float t, float last, FlightMix &m)
    {
        m.echo = 0.9f; m.vehicle[0] = {t < 1.0f ? 0.5f : 0.0f, t < 1.0f ? 13.0f : 0.0f, -0.4f, 0.2f};
        if (at(t, last, 1.0f)) { PlayEngineStop(false, 0.6f); PlayBoom(1.4f); PlayClang(1.1f); }
        for (float w : {1.4f, 1.9f, 2.7f}) if (at(t, last, w)) PlayBoom(0.38f);
        if (at(t, last, 7.0f)) PlaySonicBoom(1.0f);
        if (at(t, last, 9.0f)) PlayShutter();
    });
    // The eight answers of the minigames, first alone, then over a landing burn.
    Scene(dir, "5_minigames", 26.0f, [&](float t, float last, FlightMix &m)
    {
        const bool burn = t > 13.0f;
        m.vehicle[0] = {burn ? 0.5f : 0.0f, burn ? 13.0f : 0.0f, 0.0f, 0.25f}; m.echo = burn ? 0.9f : 0.0f; m.air = burn ? 1.0f : 0.0f; m.launch = 0.0f;
        for (int k = 1; k <= 8; ++k) for (float from : {0.5f, 14.0f}) if (at(t, last, from + (k - 1) * 1.4f)) PlayChime(k);
    });
    // Climbing with the streak, then the flip: whoosh, the engines light, the hard braking.
    Scene(dir, "6_combo_and_flip", 22.0f, [&](float t, float last, FlightMix &m)
    {
        const bool burn = t > 18.7f;
        m.vehicle[1] = {burn ? 0.65f : 0.0f, burn ? 3.0f : 0.0f, 0.0f, 0.25f}; m.air = 1.0f; m.launch = 0.0f; m.echo = t > 15.0f ? 0.9f : 0.0f;
        for (int k = 0; k < 13; ++k) if (at(t, last, 0.5f + 0.3f * k)) PlayChime(2, k);
        for (int k = 0; k < 10; ++k) if (at(t, last, 5.0f + 0.9f * k)) PlayChime(3, k);
        if (at(t, last, 15.0f)) PlayWhoosh(1.0f);
        if (at(t, last, 18.0f)) PlayWhoosh(1.0f);
        if (at(t, last, 18.6f)) { PlayEngineStart(true, 0.8f); PlayBoom(0.75f); }
        if (at(t, last, 19.8f)) PlayBoom(0.60f);
    });
    // An engine that quits and spits, the way afterfire.cpp calls it; then the notes of the menu.
    Scene(dir, "7_cutoff_and_menu", 14.0f, [&](float t, float last, FlightMix &m)
    {
        m.vehicle[0] = {t < 2.0f ? 0.5f : 0.0f, t < 2.0f ? 3.0f : 0.0f, 0.0f, 0.25f}; m.echo = 0.6f; m.air = 1.0f; m.launch = 0.0f;
        if (at(t, last, 2.0f)) PlayEngineStop(false, 0.8f);
        for (float w : {2.2f, 2.75f, 3.4f}) if (at(t, last, w)) PlayAfterfire(false, 0.7f);
        for (int k = 0; k < 6; ++k) if (at(t, last, 7.0f + 0.25f * k)) PlayChime(9);
        if (at(t, last, 9.0f)) PlayChime(10);
        if (at(t, last, 10.0f)) PlayChime(11);
        if (at(t, last, 11.0f)) PlayChime(12);
    });
    return 0;
}