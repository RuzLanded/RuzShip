// Plays the music into files and measures it: loudness, clipping, clicks, and how much of a processor it needs.
//
// Build and run from the project root (MSYS2 UCRT64):
//   g++ -std=c++17 -O2 -Isrc tools/music_test.cpp src/music.cpp -o music_test.exe
//   ./music_test.exe [seconds] [folder for the .wav files]
#include "music.h"
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

static void WriteWav(const std::string &name, const std::vector<float> &v)
{
    FILE *f = fopen(name.c_str(), "wb");
    if (!f) return;
    const unsigned rate = 44100, bytes = (unsigned)v.size() * 2;
    auto u32 = [&](unsigned x) { fwrite(&x, 4, 1, f); };
    auto u16 = [&](unsigned short x) { fwrite(&x, 2, 1, f); };
    fwrite("RIFF", 1, 4, f); u32(36 + bytes); fwrite("WAVEfmt ", 1, 8, f); u32(16); u16(1); u16(2); u32(rate); u32(rate * 4); u16(4); u16(16); fwrite("data", 1, 4, f); u32(bytes);
    for (float x : v) u16((unsigned short)(short)(x * 32000.0f));
    fclose(f);
}

int main(int argc, char **argv)
{
    const int seconds = argc > 1 ? atoi(argv[1]) : 130;
    int bad = 0;
    for (int score = SCORE_HOPE; score < SCORES; ++score)
    {
        std::vector<float> v((size_t)seconds * 44100 * 2);
        SetScore(score);
        SetMusic(0.55f, score == SCORE_HOPE ? 0.0f : 0.9f, 0.0f);
        const auto start = std::chrono::steady_clock::now();
        for (size_t at = 0; at < v.size(); at += 1024) MusicStream(&v[at], (unsigned)std::min<size_t>(512, (v.size() - at) / 2));
        const double took = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        float peak = 0.0f, jump = 0.0f;
        double sum = 0.0;
        bool broken = false;
        printf("%-6s", ScoreName(score));
        for (size_t i = 0; i < v.size(); ++i)
        {
            if (!std::isfinite(v[i])) broken = true;
            peak = std::max(peak, fabsf(v[i]));
            if (i >= 2) jump = std::max(jump, fabsf(v[i] - v[i - 2]));
            sum += v[i] * v[i];
            if (i % (44100 * 20) == 44100 * 20 - 1) { printf(" %5.1f", 10.0 * log10(sum / (44100 * 20) + 1e-12)); sum = 0.0; }          // every ten seconds
        }
        const bool ok = !broken && peak < 0.97f && jump < 0.35f && took < 0.12 * seconds;
        printf(" dB | peak %.2f, largest step %.2f, %.1f%% of one processor %s\n", peak, jump, 100.0 * took / seconds, ok ? "ok" : "WRONG");
        if (!ok) ++bad;
        if (argc > 2) WriteWav(std::string(argv[2]) + "/" + (score == SCORE_HOPE ? "hope" : score == SCORE_ORGAN ? "organ" : "calm") + ".wav", v);
        SetMusic(0.0f, 0.0f);
        std::vector<float> rest(44100 * 2 * 4);
        MusicStream(rest.data(), 44100 * 4);
    }
    printf(bad ? "%d WRONG\n" : "all good\n", bad);
    return bad != 0;
}
