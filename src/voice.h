#pragma once

// Mission control call-outs: real recordings from launch nets (assets/voice/SOURCES.md).
// Nobody ever recorded a call for some events; without a file they stay silent.

enum VoiceCue
{
    V_IGNITION, V_LIFTOFF, V_PITCH, V_TELEMETRY, V_SUPERSONIC, V_MAXQ, V_MECO, V_STAGING, V_TRAJECTORY, V_BOOSTBACK, V_GO_CATCH, V_LANDING_BURN, V_BOOSTER_CAUGHT,
    V_BOOSTER_DIVERT, V_BOOSTER_SPLASH, V_BOOSTER_LOST, V_ENGINE_OUT, V_LEAK, V_FIRE, V_FAULT,
    V_SECO, V_ORBIT, V_DOOR, V_DOOR_STUCK, V_DEPLOYED, V_TANKER, V_DOCKED, V_REFUELLED, V_DEORBIT, V_ENTRY, V_HEATING,
    V_SHIP_DAMAGE, V_SHIP_DIVERT, V_FLIP, V_SHIP_CAUGHT, V_SHIP_SPLASH, V_SHIP_LOST, V_CONTROL, V_NO_ORBIT, V_MOON_LANDED, V_MOON_STEP, V_MARS_LANDED,
    V_COUNT
};

void InitVoice();                       // after the audio device
void CloseVoice();
void Say(VoiceCue cue);                 // waits its turn; dropped if it would come too late
void UpdateVoice(float dt, bool on);
void HushVoice();                       // reset, replay
bool VoiceSpeaking();
const char *VoiceFile(VoiceCue cue);
