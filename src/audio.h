#pragma once
#include "raylib.h"

struct MissionAudio {
    Sound separation{};
    AudioStream engine{};      // continuous: engines, wind, plasma, explosions, siren
    AudioStream music{};
    bool musicOn = true, voiceOn = true;
    float volume = 0.8f;
    bool muted = false;
    bool ready = false;
};

void InitMissionAudio(MissionAudio& audio);
void PlayMissionAudioEvents(MissionAudio& audio, bool separation);

// What the microphone at the camera hears. Levels 0..1.
struct VehicleSound
{
    float thrust = 0.0f;        // loudness of its engines at the camera
    float engines = 0.0f;       // how many are lit
    float pan = 0.0f;           // -1 left .. 1 right
    float delay = 0.0f;         // seconds the sound is on its way
};
struct FlightMix
{
    VehicleSound vehicle[2];    // Super Heavy, Starship
    float launch = 0.0f;        // 1 at liftoff, fading as it climbs
    float air = 1.0f;           // how much atmosphere carries the high notes
    float wind = 0.0f;          // airflow over the vehicle
    float buffet = 0.0f;        // belly first through thick air
    float plasma = 0.0f;
    float thrusters = 0.0f, flaps = 0.0f;
    float water = 0.0f, vent = 0.0f, siren = 0.0f;       // on the pad
    float board = 0.0f;         // 1 = the camera is bolted to the hull
    float echo = 0.0f;          // hills and halls that throw it back
};
void SetFlightSound(const FlightMix &m);

void PlayBoom(float strength);         // liftoff and explosions above 1, thumps below 0.6
void PlaySonicBoom(float strength);    // the double crack of a returning stage
void PlayClang(float strength);        // steel on steel: the catch, clamps, docking
void PlayEngineStart(bool ship, float strength);
void PlayEngineStop(bool ship, float strength);
void PlayAfterfire(bool ship, float strength);  // leftover gas goes off in a bell
void PlayShutter();                    // the camera of photo mode
void PlayChime(int kind, int steps = 0);      // the minigames answer with a few notes, see ArcadeSound; steps = higher
void PlayWhoosh(float strength);              // something very big swings round

void RenderFlightSound(float *stereo, unsigned frames);     // what the audio thread calls, for tools/sound_test.cpp
void TakeOverSound(bool on);                                // the speakers fall silent, and RenderAllSound works out what they would play
void RenderAllSound(float *stereo, unsigned frames, bool withMusic);
void LoadEngineSounds();
void StopMissionSounds(MissionAudio& audio);              // reset / replay
void PauseMissionSounds(MissionAudio& audio, bool paused);
void SetMissionVolume(MissionAudio& audio, float volume, bool muted);
void CloseMissionAudio(MissionAudio& audio);
