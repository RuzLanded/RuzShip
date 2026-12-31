// The highlights as a video file (see movie.h).

#include "movie.h"
#include "audio.h"
#include "pad.h"
#include "raylib.h"
#include "rlgl.h"
#include "ui.h"
#include "util.h"
#include "video.h"
#include <ctime>
#include <vector>

#ifdef _WIN32
#define GLCALL __stdcall
#else
#define GLCALL
#endif
extern "C" void GLCALL glReadPixels(int x, int y, int w, int h, unsigned format, unsigned type, void *to);
extern "C" void *GLCALL wglGetProcAddress(const char *name);

namespace
{
const char *FOLDER = getenv("STARSHIP_SHOT_MOVIE") ? getenv("STARSHIP_SHOT_MOVIE") : "videos";      // tests write somewhere else
const int RATE = 44100;
bool on = false, withMusic = true;
int fps = 60;
long long shown = 0;
float planned = 1.0f;
double began = 0.0;
std::string file, error;
std::vector<unsigned char> pixels;
std::vector<float> sound;
// The graphics card copies a picture into a buffer of its own while the next one is drawn already;
// waiting for each of them would take three times as long.
struct Copies
{
    static const int N = 3;
    void (GLCALL *gen)(int, unsigned *) = nullptr;
    void (GLCALL *kill)(int, const unsigned *) = nullptr;
    void (GLCALL *bind)(unsigned, unsigned) = nullptr;
    void (GLCALL *data)(unsigned, long long, const void *, unsigned) = nullptr;
    void *(GLCALL *map)(unsigned, unsigned) = nullptr;
    unsigned char (GLCALL *unmap)(unsigned) = nullptr;
    unsigned id[N] = {};
    int w[N] = {}, h[N] = {}, put = 0, got = 0;
    static const unsigned PACK = 0x88EB;

    void Open()
    {
        put = got = 0;
        gen = (decltype(gen))wglGetProcAddress("glGenBuffers"); kill = (decltype(kill))wglGetProcAddress("glDeleteBuffers"); bind = (decltype(bind))wglGetProcAddress("glBindBuffer");
        data = (decltype(data))wglGetProcAddress("glBufferData"); map = (decltype(map))wglGetProcAddress("glMapBuffer"); unmap = (decltype(unmap))wglGetProcAddress("glUnmapBuffer");
        if (Works()) gen(N, id);
    }
    bool Works() const { return gen && kill && bind && data && map && unmap; }
    void Close() { if (Works() && id[0]) kill(N, id); for (unsigned &i : id) i = 0; }
    void Fetch()                            // the oldest one goes to the encoder
    {
        const int k = got++ % N;
        bind(PACK, id[k]);
        if (const void *p = map(PACK, 0x88B8)) { video::Picture((const unsigned char *)p, w[k], h[k]); unmap(PACK); }
        bind(PACK, 0);
    }
    void Take(int W, int H)
    {
        if (put - got == N) Fetch();
        const int k = put++ % N;
        bind(PACK, id[k]);
        if (w[k] != W || h[k] != H || put <= N) { data(PACK, (long long)W * H * 4, nullptr, 0x88E1); w[k] = W; h[k] = H; }
        glReadPixels(0, 0, W, H, 0x1908, 0x1401, nullptr);
        bind(PACK, 0);
    }
    void Rest() { while (got < put) Fetch(); }
} copies;
double took[3] = {};                        // reading the picture, waiting for the encoder, sound
}

namespace movie
{
const char *SizeName(int size) { return size == SMALL ? "UNDER 10 MB" : "BEST QUALITY"; }

bool Start(int w, int h, int size, float seconds, bool music)
{
    if (on) return false;
    error.clear();
    if (!DirectoryExists(FOLDER)) MakeDirectory(FOLDER);
    char stamp[40];
    const std::time_t t = std::time(nullptr);
    std::strftime(stamp, sizeof stamp, "%Y-%m-%d_%H%M%S", std::localtime(&t));
    const std::string name = std::string(FOLDER) + "/ruzship_" + stamp;
    file = name + ".mp4";
    for (int i = 2; FileExists(file.c_str()); ++i) file = name + "_" + std::to_string(i) + ".mp4";

    const float k = std::min(1.0f, size == SMALL ? std::min(1280.0f / w, 720.0f / h) : std::min(1920.0f / w, 1080.0f / h));
    video::Want v;
    v.path = file;
    v.width = std::max((int)(w * k + 0.5f) / 16 * 16, 160); v.height = std::max((int)(h * k + 0.5f) / 2 * 2, 90);
    v.fps = fps = size == SMALL ? 30 : 60;
    v.rate = RATE;
    v.bits = (int)(0.16f * v.width * v.height * v.fps);
    // What the sound and the table of contents leave of ten megabytes.
    if (size == SMALL) v.bits = (int)ClampF(0.90f * (9.4e6f * 8.0f / std::max(seconds, 1.0f) - 140000.0f), 400000.0f, 6.0e6f);
    if (!video::Open(v)) { error = video::Error(); return false; }
    on = true; shown = 0; planned = std::max(seconds, 0.1f); withMusic = music; began = GetTime(); took[0] = took[1] = took[2] = 0.0;
    TakeOverSound(true);
    copies.Open();
    return true;
}
bool On() { return on; }
float Step() { return 1.0f / fps; }
float Shown() { return (float)shown / fps; }

void Take(int w, int h)
{
    if (!on) return;
    rlDrawRenderBatchActive();
    const double t0 = GetTime();
    double t1 = t0;
    if (copies.Works()) { copies.Take(w, h); t1 = GetTime(); }
    else
    {
        pixels.resize((size_t)w * h * 4);
        glReadPixels(0, 0, w, h, 0x1908, 0x1401, pixels.data());
        t1 = GetTime();
        video::Picture(pixels.data(), w, h);
    }
    const double t2 = GetTime();
    const unsigned n = (unsigned)(RATE / fps);
    sound.resize((size_t)n * 2);
    RenderAllSound(sound.data(), n, withMusic);
    video::Sound(sound.data(), n);
    ++shown;
    took[0] += t1 - t0; took[1] += t2 - t1; took[2] += GetTime() - t2;
}

void DrawProgress(int w, int h)
{
    const float k = ClampF(h / 720.0f, 0.9f, 2.0f), done = ClampF(Shown() / planned, 0.0f, 1.0f), gone = (float)(GetTime() - began);
    const int W = (int)(470 * k), H = (int)(86 * k), x = (w - W) / 2, y = (int)(18 * k);
    DrawRectangle(x, y, W, H, Fade({8, 12, 18, 255}, 0.90f));
    DrawRectangle(x, y, W, 3, UI_BAD);
    DrawCircle(x + (int)(24 * k), y + (int)(27 * k), 6 * k, fmodf((float)GetTime(), 1.0f) < 0.6f ? UI_BAD : Color{90, 34, 32, 255});
    UiText("SAVING YOUR VIDEO", x + (int)(42 * k), y + (int)(18 * k), (int)(18 * k), WHITE);
    const float left = done > 0.04f ? gone * (1.0f - done) / done : -1.0f;
    UiTextRight(left < 0.0f ? "" : TextFormat("%d S LEFT", (int)ceilf(left)), x + W - (int)(18 * k), y + (int)(20 * k), (int)(15 * k), {160, 174, 190, 255});
    SoftBar(x + 18 * k, y + 52 * k, W - 36 * k, 8 * k, {40, 50, 62, 255}, {40, 50, 62, 255});
    if (done > 0.01f) SoftBar(x + 18 * k, y + 52 * k, (W - 36 * k) * done, 8 * k, {130, 200, 255, 255}, WHITE);
    UiTextCentered(pad::Say("{<B>|ESC}: STOP AND THROW IT AWAY"), x + W / 2, y + (int)(63 * k), (int)(13 * k), {160, 174, 190, 255});
}

bool Stop(bool keep)
{
    if (!on) return false;
    on = false;
    TraceLog(LOG_INFO, "MOVIE: %lld pictures, %.1f ms each: %.1f reading, %.1f waiting for the encoder, %.1f sound", shown, 1000.0 * (GetTime() - began) / std::max(shown, 1ll), 1000.0 * took[0] / std::max(shown, 1ll), 1000.0 * took[1] / std::max(shown, 1ll), 1000.0 * took[2] / std::max(shown, 1ll));
    if (keep && copies.Works()) copies.Rest();
    copies.Close();
    const bool fine = video::Close(keep);
    TakeOverSound(false);
    if (!fine && keep) error = video::Error();
    return fine;
}
const std::string &File() { return file; }
const std::string &Error() { return error; }
float Megabytes() { return GetFileLength(file.c_str()) / 1.0e6f; }
int Saved()
{
    if (!DirectoryExists(FOLDER)) return 0;
    const FilePathList l = LoadDirectoryFilesEx(FOLDER, ".mp4", false);
    const int n = (int)l.count;
    UnloadDirectoryFiles(l);
    return n;
}
void OpenFolder()
{
    if (!DirectoryExists(FOLDER)) MakeDirectory(FOLDER);
    OpenURL(TextFormat("file:///%s/%s", GetWorkingDirectory(), FOLDER));
}
}
