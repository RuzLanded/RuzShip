#pragma once

// How long a frame takes, on the processor and on the graphics card, stage by stage. The renderer uses
// it to choose how many pixels it can afford (see upscale in renderer.h); tests print it.

namespace frametime
{
enum Stage { START, WORLD_UPDATED, SHADOWS, SOLIDS, SHADED, SPRITES, PRESENTED, PANELS, STAGES };     // each one ends the part before it

void Mark(Stage s);
void EndFrame();                    // after the last one, before the picture is shown
float Card();                       // milliseconds the graphics card worked on a recent frame, 0 = not known
float Processor();                  // and the game itself, without waiting
int Screen();                       // how often the screen shows a new picture, per second
void SetRate(int rate);             // RATE_...; what the game aims for
float Budget();                     // milliseconds for a frame, at that rate
enum { RATE_SCREEN, RATE_60, RATE_FREE, RATES };
const char *RateName(int rate);
void Report(const char *what);      // to the log: what a frame has taken since the last report while nothing else got in the way
}
