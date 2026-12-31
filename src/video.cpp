// Writes an MP4 file with Media Foundation (see video.h). No raylib in here: its names and those of
// windows.h do not get along.

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <mferror.h>
#include "video.h"
#include <algorithm>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <deque>
#include <mutex>
#include <thread>
#include <vector>

namespace
{
struct Job { std::vector<unsigned char> data; int w = 0, h = 0; bool sound = false; };

video::Want want;
std::thread worker;
std::mutex lock;
std::condition_variable wake;           // something changed, on either side
std::deque<Job> jobs;
int waiting = 0;                        // pictures in the queue
bool running = false, ready = false, ending = false, broken = false;
std::string error;
const int ROOM = 5;

void Fail(const char *what, HRESULT hr)
{
    char text[160];
    snprintf(text, sizeof text, "%s (%08lx)", what, (unsigned long)hr);
    std::lock_guard<std::mutex> hold(lock);
    if (!broken) error = text;
    broken = true;
    wake.notify_all();
}

// Any size to the one of the file: every pixel is the average of what it covers.
struct Scale
{
    int from = 0, to = 0;
    std::vector<int> first, count;
    std::vector<float> weight;
    int most = 0;
    void Set(int a, int b)
    {
        if (a == from && b == to) return;
        from = a; to = b;
        const double k = (double)a / b;
        most = (int)k + 3;
        first.assign(b, 0); count.assign(b, 0); weight.assign((size_t)b * most, 0.0f);
        for (int i = 0; i < b; ++i)
        {
            double lo = i * k, hi = (i + 1) * k;
            if (k < 1.0) { const double mid = 0.5 * (lo + hi); lo = mid - 0.5; hi = mid + 0.5; }        // enlarged: between two of them
            const int f = std::max((int)std::floor(lo), 0);
            first[i] = f;
            double all = 0.0;
            for (int j = 0; j < most && f + j < a; ++j)
            {
                const double w = std::min(hi, f + j + 1.0) - std::max(lo, (double)(f + j));
                if (w <= 1e-6) { if (j) break; continue; }
                weight[(size_t)i * most + j] = (float)w; count[i] = j + 1; all += w;
            }
            for (int j = 0; j < count[i]; ++j) weight[(size_t)i * most + j] /= (float)std::max(all, 1e-6);
        }
    }
};
Scale across, down;
std::vector<float> lines;
std::vector<unsigned char> fitted;

template <class F> void Split(int n, F each)         // rows, shared out to four threads
{
    std::thread t[3];
    for (int k = 0; k < 3; ++k) t[k] = std::thread([=, &each] { for (int i = n * k / 4; i < n * (k + 1) / 4; ++i) each(i); });
    for (int i = n * 3 / 4; i < n; ++i) each(i);
    for (std::thread &k : t) k.join();
}
const unsigned char *Fit(const Job &j)          // top line first, in the size of the file
{
    const int W = want.width, H = want.height;
    fitted.resize((size_t)W * H * 4);
    if (j.w == W && j.h == H)
    {
        for (int y = 0; y < H; ++y) std::copy_n(&j.data[(size_t)(H - 1 - y) * W * 4], (size_t)W * 4, &fitted[(size_t)y * W * 4]);
        return fitted.data();
    }
    across.Set(j.w, W); down.Set(j.h, H);
    lines.assign((size_t)W * j.h * 3, 0.0f);
    Split(j.h, [&](int y)
    {
        const unsigned char *in = &j.data[(size_t)(j.h - 1 - y) * j.w * 4];
        float *out = &lines[(size_t)y * W * 3];
        for (int x = 0; x < W; ++x, out += 3)
        {
            const float *w = &across.weight[(size_t)x * across.most];
            const unsigned char *p = in + (size_t)across.first[x] * 4;
            for (int i = 0; i < across.count[x]; ++i, p += 4) { out[0] += w[i] * p[0]; out[1] += w[i] * p[1]; out[2] += w[i] * p[2]; }
        }
    });
    Split(H, [&](int y)
    {
        static thread_local std::vector<float> sum;
        sum.assign((size_t)W * 3, 0.0f);
        const float *w = &down.weight[(size_t)y * down.most];
        for (int i = 0; i < down.count[y]; ++i)
        {
            const float *in = &lines[(size_t)(down.first[y] + i) * W * 3];
            for (int x = 0; x < W * 3; ++x) sum[x] += w[i] * in[x];
        }
        unsigned char *out = &fitted[(size_t)y * W * 4];
        for (int x = 0; x < W; ++x) for (int c = 0; c < 3; ++c) out[x * 4 + c] = (unsigned char)std::min(sum[x * 3 + c] + 0.5f, 255.0f);
    });
    return fitted.data();
}

// To brightness and two colour differences of a quarter of the size (NV12, BT.709).
void ToNV12(const unsigned char *p, unsigned char *out)
{
    const int W = want.width, H = want.height;
    for (int y = 0; y < H; ++y)
    {
        const unsigned char *q = p + (size_t)y * W * 4;
        unsigned char *o = out + (size_t)y * W;
        for (int x = 0; x < W; ++x, q += 4) o[x] = (unsigned char)((47 * q[0] + 157 * q[1] + 16 * q[2] + 128 + (16 << 8)) >> 8);
    }
    unsigned char *o = out + (size_t)W * H;
    for (int y = 0; y < H; y += 2)
    {
        const unsigned char *a = p + (size_t)y * W * 4, *b = a + (size_t)W * 4;
        for (int x = 0; x < W; x += 2, a += 8, b += 8, o += 2)
        {
            const int r = a[0] + a[4] + b[0] + b[4], g = a[1] + a[5] + b[1] + b[5], u = a[2] + a[6] + b[2] + b[6];
            o[0] = (unsigned char)std::clamp(((-26 * r - 87 * g + 112 * u + 512) >> 10) + 128, 16, 240);
            o[1] = (unsigned char)std::clamp(((112 * r - 102 * g - 10 * u + 512) >> 10) + 128, 16, 240);
        }
    }
}

template <class T> void Drop(T *&p) { if (p) p->Release(); p = nullptr; }

struct Writer
{
    IMFSinkWriter *to = nullptr;
    DWORD picture = 0, sound = 0;
    long long shown = 0, heard = 0;         // pictures and sound frames so far

    bool Start()
    {
        wchar_t path[1024];
        MultiByteToWideChar(CP_UTF8, 0, want.path.c_str(), -1, path, 1024);
        IMFMediaType *out = nullptr, *in = nullptr;
        HRESULT hr = MFCreateSinkWriterFromURL(path, nullptr, nullptr, &to);
        if (FAILED(hr)) { Fail("The file could not be created", hr); return false; }

        auto picture_ = [&](IMFMediaType *t, const GUID &kind)
        {
            t->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);
            t->SetGUID(MF_MT_SUBTYPE, kind);
            t->SetUINT32(MF_MT_INTERLACE_MODE, MFVideoInterlace_Progressive);
            MFSetAttributeSize(t, MF_MT_FRAME_SIZE, want.width, want.height);
            MFSetAttributeRatio(t, MF_MT_FRAME_RATE, want.fps, 1);
            MFSetAttributeRatio(t, MF_MT_PIXEL_ASPECT_RATIO, 1, 1);
            t->SetUINT32(MF_MT_YUV_MATRIX, MFVideoTransferMatrix_BT709);
            t->SetUINT32(MF_MT_VIDEO_PRIMARIES, MFVideoPrimaries_BT709);
            t->SetUINT32(MF_MT_TRANSFER_FUNCTION, MFVideoTransFunc_709);
            t->SetUINT32(MF_MT_VIDEO_NOMINAL_RANGE, MFNominalRange_16_235);
        };
        MFCreateMediaType(&out);
        picture_(out, MFVideoFormat_H264);
        out->SetUINT32(MF_MT_AVG_BITRATE, want.bits);
        out->SetUINT32(MF_MT_MPEG2_PROFILE, 100);            // High
        hr = to->AddStream(out, &picture);
        Drop(out);
        if (FAILED(hr)) { Fail("Windows has no H.264 encoder", hr); return false; }
        MFCreateMediaType(&in);
        picture_(in, MFVideoFormat_NV12);
        in->SetUINT32(MF_MT_DEFAULT_STRIDE, want.width);
        hr = to->SetInputMediaType(picture, in, nullptr);
        Drop(in);
        if (FAILED(hr)) { Fail("The encoder does not take this picture size", hr); return false; }

        auto sound_ = [&](IMFMediaType *t, const GUID &kind)
        {
            t->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
            t->SetGUID(MF_MT_SUBTYPE, kind);
            t->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 16);
            t->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, want.rate);
            t->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, 2);
        };
        MFCreateMediaType(&out);
        sound_(out, MFAudioFormat_AAC);
        out->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, want.bits > 4000000 ? 24000 : 16000);
        hr = to->AddStream(out, &sound);
        Drop(out);
        if (FAILED(hr)) { Fail("Windows has no AAC encoder", hr); return false; }
        MFCreateMediaType(&in);
        sound_(in, MFAudioFormat_PCM);
        in->SetUINT32(MF_MT_AUDIO_BLOCK_ALIGNMENT, 4);
        in->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, want.rate * 4);
        hr = to->SetInputMediaType(sound, in, nullptr);
        Drop(in);
        if (SUCCEEDED(hr)) hr = to->BeginWriting();
        if (FAILED(hr)) { Fail("The encoder did not start", hr); return false; }
        return true;
    }
    template <class F> bool Put(DWORD stream, DWORD size, long long at, long long length, F fill)
    {
        IMFMediaBuffer *buffer = nullptr;
        IMFSample *sample = nullptr;
        HRESULT hr = MFCreateMemoryBuffer(size, &buffer);
        BYTE *to_ = nullptr;
        if (SUCCEEDED(hr)) hr = buffer->Lock(&to_, nullptr, nullptr);
        if (SUCCEEDED(hr)) { fill(to_); buffer->Unlock(); buffer->SetCurrentLength(size); hr = MFCreateSample(&sample); }
        if (SUCCEEDED(hr)) hr = sample->AddBuffer(buffer);
        if (SUCCEEDED(hr)) { sample->SetSampleTime(at); sample->SetSampleDuration(length); hr = to->WriteSample(stream, sample); }
        Drop(sample); Drop(buffer);
        if (FAILED(hr)) Fail("Writing the video failed", hr);
        return SUCCEEDED(hr);
    }
    bool Write(const Job &j)
    {
        if (j.sound)
        {
            const long long n = (long long)(j.data.size() / 4), at = heard * 10000000ll / want.rate, end = (heard + n) * 10000000ll / want.rate;
            heard += n;
            return Put(sound, (DWORD)j.data.size(), at, end - at, [&](BYTE *b) { std::copy(j.data.begin(), j.data.end(), b); });
        }
        const long long at = shown * 10000000ll / want.fps, end = (shown + 1) * 10000000ll / want.fps;
        ++shown;
        const unsigned char *p = Fit(j);
        return Put(picture, (DWORD)(want.width * want.height * 3 / 2), at, end - at, [&](BYTE *b) { ToNV12(p, b); });
    }
};

void Work()
{
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    HRESULT hr = MFStartup(MF_VERSION, MFSTARTUP_LITE);
    if (FAILED(hr)) Fail("Media Foundation is missing", hr);
    else
    {
        Writer w;
        const bool on = w.Start();
        { std::lock_guard<std::mutex> hold(lock); ready = true; }
        wake.notify_all();
        while (on)
        {
            Job j;
            {
                std::unique_lock<std::mutex> hold(lock);
                wake.wait(hold, [] { return !jobs.empty() || ending || broken; });
                if (broken || jobs.empty()) break;
                j = std::move(jobs.front()); jobs.pop_front();
            }
            const bool fine = w.Write(j);
            if (!j.sound) { std::lock_guard<std::mutex> hold(lock); --waiting; }
            wake.notify_all();
            if (!fine) break;
        }
        if (on && !broken) { hr = w.to->Finalize(); if (FAILED(hr)) Fail("The video could not be finished", hr); }
        Drop(w.to);
        MFShutdown();
    }
    CoUninitialize();
    { std::lock_guard<std::mutex> hold(lock); ready = true; }
    wake.notify_all();
}

bool Queue(Job &&j)
{
    std::unique_lock<std::mutex> hold(lock);
    wake.wait(hold, [&] { return broken || j.sound || waiting < ROOM; });
    if (broken) return false;
    waiting += !j.sound;
    jobs.push_back(std::move(j));
    wake.notify_all();
    return true;
}
}

namespace video
{
bool Open(const Want &w)
{
    if (running) return false;
    want = w; want.width &= ~1; want.height &= ~1;
    jobs.clear(); waiting = 0; ready = ending = broken = false; error.clear();
    worker = std::thread(Work);
    std::unique_lock<std::mutex> hold(lock);
    wake.wait(hold, [] { return ready; });
    if (!broken) { running = true; return true; }
    hold.unlock();
    worker.join();
    remove(want.path.c_str());
    return false;
}
void Picture(const unsigned char *rgba, int w, int h)
{
    if (!running || w < 2 || h < 2) return;
    Job j;
    j.w = w; j.h = h; j.data.assign(rgba, rgba + (size_t)w * h * 4);
    Queue(std::move(j));
}
void Sound(const float *stereo, unsigned frames)
{
    if (!running || !frames) return;
    Job j;
    j.sound = true; j.data.resize((size_t)frames * 4);
    short *to = (short *)j.data.data();
    for (unsigned i = 0; i < frames * 2; ++i) to[i] = (short)(std::clamp(stereo[i], -1.0f, 1.0f) * 32767.0f);
    Queue(std::move(j));
}
bool Close(bool keep)
{
    if (!running) return false;
    {
        std::lock_guard<std::mutex> hold(lock);
        if (!keep) { jobs.clear(); }
        ending = true;
    }
    wake.notify_all();
    worker.join();
    running = false;
    if (!broken && keep) return true;
    remove(want.path.c_str());
    return false;
}
const std::string &Error() { return error; }
}
