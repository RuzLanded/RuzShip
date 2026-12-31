// Writes a short video with src/video.cpp and reads it back: length, size, colours, sound.
//   g++ -std=c++17 -O2 -Isrc tools/video_test.cpp src/video.cpp -o video_test.exe -lmfplat -lmfreadwrite -lmfuuid -lole32
//   video_test.exe            both kinds of its own
//   video_test.exe file.mp4   only look at that one
//   video_test.exe file.mp4 folder 1,5,9.5   and save the pictures at these seconds as BMP files

#define NOMINMAX
#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include "../src/video.h"
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

struct Seen { bool ok = false; int w = 0, h = 0; long long pictures = 0, sound = 0; double seconds = 0, loud = 0, peak = 0; unsigned char mid[3] = {}; double dark = 0; };

static void SaveBmp(const char *file, const BYTE *p, int w, int h)
{
    FILE *f = fopen(file, "wb");
    if (!f) return;
    BITMAPFILEHEADER a = {}; BITMAPINFOHEADER b = {};
    a.bfType = 0x4D42; a.bfOffBits = sizeof a + sizeof b; a.bfSize = a.bfOffBits + w * h * 4;
    b.biSize = sizeof b; b.biWidth = w; b.biHeight = -h; b.biPlanes = 1; b.biBitCount = 32;
    fwrite(&a, sizeof a, 1, f); fwrite(&b, sizeof b, 1, f); fwrite(p, 4, (size_t)w * h, f); fclose(f);
}

static Seen Look(const char *file, double when, const char *folder = nullptr, std::vector<double> times = {})
{
    Seen s;
    wchar_t path[1024];
    MultiByteToWideChar(CP_UTF8, 0, file, -1, path, 1024);
    IMFAttributes *a = nullptr;
    MFCreateAttributes(&a, 1); a->SetUINT32(MF_SOURCE_READER_ENABLE_VIDEO_PROCESSING, TRUE);
    IMFSourceReader *r = nullptr;
    if (FAILED(MFCreateSourceReaderFromURL(path, a, &r))) { printf("  cannot open %s\n", file); return s; }
    auto type = [&](DWORD stream, const GUID &major, const GUID &sub)
    {
        IMFMediaType *t = nullptr; MFCreateMediaType(&t); t->SetGUID(MF_MT_MAJOR_TYPE, major); t->SetGUID(MF_MT_SUBTYPE, sub);
        const HRESULT hr = r->SetCurrentMediaType(stream, nullptr, t); t->Release(); return SUCCEEDED(hr);
    };
    const DWORD V = MF_SOURCE_READER_FIRST_VIDEO_STREAM, A = MF_SOURCE_READER_FIRST_AUDIO_STREAM;
    if (!type(V, MFMediaType_Video, MFVideoFormat_RGB32) || !type(A, MFMediaType_Audio, MFAudioFormat_PCM)) { printf("  cannot decode\n"); return s; }
    IMFMediaType *t = nullptr; r->GetCurrentMediaType(V, &t); UINT32 w = 0, h = 0; MFGetAttributeSize(t, MF_MT_FRAME_SIZE, &w, &h); s.w = w; s.h = h; t->Release();
    double dark = 0;
    for (;;)
    {
        DWORD flags = 0; LONGLONG at = 0; IMFSample *p = nullptr;
        if (FAILED(r->ReadSample(V, 0, nullptr, &flags, &at, &p)) || (flags & MF_SOURCE_READERF_ENDOFSTREAM)) break;
        if (!p) continue;
        LONGLONG d = 0; p->GetSampleDuration(&d); s.seconds = std::max(s.seconds, (at + d) / 1e7); ++s.pictures;
        IMFMediaBuffer *b = nullptr; p->ConvertToContiguousBuffer(&b); BYTE *q = nullptr; DWORD n = 0; b->Lock(&q, nullptr, &n);
        double sum = 0; for (DWORD i = 1; i < n; i += 4 * 97) sum += q[i];
        dark += sum / (n / (4 * 97) + 1) < 3.0;
        if (folder && !times.empty() && at / 1e7 >= times.front()) { char name[600]; snprintf(name, sizeof name, "%s/at_%06.2f.bmp", folder, times.front()); SaveBmp(name, q, w, h); times.erase(times.begin()); }
        if (at / 1e7 <= when) { const BYTE *c = q + ((size_t)(h / 2) * w + w / 2) * 4; s.mid[0] = c[2]; s.mid[1] = c[1]; s.mid[2] = c[0]; }
        b->Unlock(); b->Release(); p->Release();
    }
    s.dark = s.pictures ? dark / s.pictures : 1;
    for (;;)
    {
        DWORD flags = 0; LONGLONG at = 0; IMFSample *p = nullptr;
        if (FAILED(r->ReadSample(A, 0, nullptr, &flags, &at, &p)) || (flags & MF_SOURCE_READERF_ENDOFSTREAM)) break;
        if (!p) continue;
        IMFMediaBuffer *b = nullptr; p->ConvertToContiguousBuffer(&b); BYTE *q = nullptr; DWORD n = 0; b->Lock(&q, nullptr, &n);
        const short *v = (const short *)q;
        for (DWORD i = 0; i < n / 2; ++i) { const double k = v[i] / 32768.0; s.loud += k * k; s.peak = std::max(s.peak, fabs(k)); }
        s.sound += n / 4; b->Unlock(); b->Release(); p->Release();
    }
    s.loud = s.sound ? sqrt(s.loud / (2.0 * s.sound)) : 0;
    r->Release(); a->Release(); s.ok = true;
    return s;
}

int main(int argc, char **argv)
{
    CoInitializeEx(nullptr, COINIT_MULTITHREADED); MFStartup(MF_VERSION, MFSTARTUP_LITE);
    if (argc > 1)
    {
        std::vector<double> times;
        if (argc > 3) for (char *t = strtok(argv[3], ","); t; t = strtok(nullptr, ",")) times.push_back(atof(t));
        const Seen s = Look(argv[1], 1e9, argc > 3 ? argv[2] : nullptr, times);
        printf("%d x %d, %lld pictures, %.2f s, sound %.2f s, loudness %.3f, peak %.3f, black pictures %.0f%%\n", s.w, s.h, s.pictures, s.seconds, s.sound / 44100.0, s.loud, s.peak, 100 * s.dark);
        return !s.ok;
    }
    int bad = 0;
    struct { int w, h, W, H, fps, bits; } kinds[] = {{1280, 720, 1280, 720, 60, 9000000}, {1920, 1080, 1280, 720, 30, 1800000}, {1181, 641, 1168, 640, 60, 6000000}};
    for (auto &k : kinds)
    {
        const char *file = "video_test.mp4";
        const auto t0 = std::chrono::steady_clock::now();
        if (!video::Open({file, k.W, k.H, k.fps, k.bits, 44100})) { printf("open failed: %s\n", video::Error().c_str()); return 1; }
        std::vector<unsigned char> p((size_t)k.w * k.h * 4);
        std::vector<float> s;
        const int N = k.fps * 3;
        double phase = 0;
        for (int i = 0; i < N; ++i)
        {
            for (int y = 0; y < k.h; ++y) for (int x = 0; x < k.w; ++x)
            {
                unsigned char *q = &p[((size_t)y * k.w + x) * 4];
                const bool mid = abs(x - k.w / 2) < 60 && abs(y - k.h / 2) < 60;
                q[0] = mid ? 210 : (unsigned char)(x + i * 3); q[1] = mid ? 90 : (unsigned char)(y > k.h / 2 ? 200 : 40); q[2] = mid ? 40 : (unsigned char)(i * 2); q[3] = 255;
            }
            video::Picture(p.data(), k.w, k.h);
            s.assign(44100 / k.fps * 2, 0.0f);
            for (size_t j = 0; j < s.size(); j += 2) { phase += 440.0 / 44100.0; s[j] = s[j + 1] = 0.5f * (float)sin(6.28318530718 * phase); }
            video::Sound(s.data(), (unsigned)s.size() / 2);
        }
        const bool kept = video::Close(true);
        const double took = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        const Seen v = Look(file, 1.5);
        FILE *f = fopen(file, "rb"); fseek(f, 0, SEEK_END); const long size = ftell(f); fclose(f);
        const bool good = kept && v.ok && v.w == k.W && v.h == k.H && llabs(v.pictures - N) <= 1 && fabs(v.seconds - 3.0) < 0.1 && fabs(v.sound / 44100.0 - 3.0) < 0.12 && fabs(v.loud - 0.3535) < 0.03 &&
                          abs(v.mid[0] - 210) < 9 && abs(v.mid[1] - 90) < 9 && abs(v.mid[2] - 40) < 9;
        bad += !good;
        printf("%s  %dx%d -> %dx%d at %d: %lld pictures, %.2f s, sound %.2f s at %.3f, middle %d %d %d (210 90 40), %.2f MB, written in %.1f s\n", good ? "ok   " : "WRONG", k.w, k.h, v.w, v.h, k.fps, v.pictures, v.seconds, v.sound / 44100.0, v.loud, v.mid[0], v.mid[1], v.mid[2], size / 1e6, took);
        remove(file);
    }
    // Given up half way: nothing may be left behind.
    video::Open({"video_test.mp4", 640, 360, 30, 1000000, 44100});
    std::vector<unsigned char> p(640 * 360 * 4, 99); for (int i = 0; i < 20; ++i) video::Picture(p.data(), 640, 360);
    const bool gone = !video::Close(false) && !fopen("video_test.mp4", "rb");
    printf("%s  given up: the file is gone\n", gone ? "ok   " : "WRONG"); bad += !gone;
    const bool refused = !video::Open({"no_such_folder/x.mp4", 640, 360, 30, 1000000, 44100});
    printf("%s  a folder that is not there: %s\n", refused ? "ok   " : "WRONG", video::Error().c_str()); bad += !refused;
    return bad;
}
