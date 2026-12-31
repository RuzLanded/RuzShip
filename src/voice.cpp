#include "voice.h"
#include "raylib.h"
#include <algorithm>
#include <vector>

namespace
{
const char *FILES[V_COUNT] = {
    "ignition", "liftoff", "pitch", "telemetry", "supersonic", "maxq", "meco", "staging", "trajectory", "boostback", "go_catch", "landing_burn", "booster_caught",
    "booster_divert", "booster_splash", "booster_lost", "problem", "problem", "problem", "problem",
    "seco", "orbit", "door", "problem", "deployed", "tanker", "docked", "refuelled", "deorbit", "entry", "heating",
    "problem", "ship_divert", "flip", "ship_caught", "ship_splash", "ship_lost", "control", "no_orbit", "moon_landed", "moon_step", "mars_landed"};

struct Waiting { VoiceCue cue; float age; };
Sound sounds[V_COUNT]{};
std::vector<Waiting> line;
int current = -1;
float rest = 0.0f;
}

const char *VoiceFile(VoiceCue cue) { return FILES[cue]; }

void InitVoice()
{
    if (!IsAudioDeviceReady()) return;
    int found = 0;
    for (int i = 0; i < V_COUNT; ++i)
    {
        const char *path = TextFormat("assets/voice/%s.wav", FILES[i]);
        if (FileExists(path)) sounds[i] = LoadSound(path);
        found += sounds[i].frameCount > 0;
    }
    TraceLog(LOG_INFO, "VOICE: %d of %d call-outs have a recording", found, (int)V_COUNT);
}

void CloseVoice()
{
    for (Sound &s : sounds) { if (s.frameCount > 0) UnloadSound(s); s = Sound{}; }
}

void Say(VoiceCue cue)
{
    for (const Waiting &w : line) if (w.cue == cue) return;
    if (line.size() < 3) line.push_back({cue, 0.0f});
}

void HushVoice()
{
    line.clear();
    if (current >= 0 && sounds[current].frameCount > 0) StopSound(sounds[current]);
    current = -1;
}

bool VoiceSpeaking() { return current >= 0; }

void UpdateVoice(float dt, bool on)
{
    for (Waiting &w : line) w.age += dt;
    line.erase(std::remove_if(line.begin(), line.end(), [](const Waiting &w) { return w.age > 5.5f; }), line.end());
    rest -= dt;
    if (!on) { if (current >= 0) HushVoice(); line.clear(); return; }
    if (current >= 0)
    {
        if (IsSoundPlaying(sounds[current])) return;
        current = -1;
        rest = 0.15f;
    }
    if (rest > 0.0f || line.empty()) return;
    const VoiceCue c = line.front().cue;
    line.erase(line.begin());
    if (sounds[c].frameCount == 0) return;
    SetSoundVolume(sounds[c], 0.95f);
    PlaySound(sounds[c]);
    current = c;
    TraceLog(LOG_INFO, "VOICE: %.1f %s", GetTime(), FILES[c]);
}
