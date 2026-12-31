#pragma once

// The background music, played live by a small synthesiser. Nothing is loaded from disk.
//   HOPE    wood blocks, steel pans, glass, drops of water, a choir, a singing sine, and chords that talk to each other
//   ORGAN   a pipe organ in a large room over the tick of a clock, that grows for two minutes and lets go
//   CALM    slow pads and scattered bells; never repeats
//   MIX     hope near the ground, the organ out in space

enum { SCORE_MIX, SCORE_HOPE, SCORE_ORGAN, SCORE_CALM, SCORES };
const char *ScoreName(int score);
void SetScore(int score);

// level 0..1 (0 = off, fades), space 0..1: 0 = on the ground, 1 = above the air.
// drive 0..1: how much is happening right now; the music grows with it.
void SetMusic(float level, float space, float drive = 0.0f);
void MusicStream(void *buffer, unsigned int frames);   // 32-bit float, stereo, 44.1 kHz
