#pragma once

// Writes an MP4 file (H.264 and AAC) with what Windows brings along: Media Foundation.
// The work is done by a thread of its own; pictures wait in a short queue.

#include <string>

namespace video
{
struct Want
{
    std::string path;
    int width = 1280, height = 720, fps = 60;       // of the file. Even, and the width best a multiple of 16: not every player likes others
    int bits = 9000000;                             // per second, picture only
    int rate = 44100;                               // of the sound
};
bool Open(const Want &w);                           // false: see Error()
void Picture(const unsigned char *rgba, int width, int height);     // bottom line first, as OpenGL has it; any size. Waits while the queue is full
void Sound(const float *stereo, unsigned frames);
bool Close(bool keep);                              // waits until all is written; false: something went wrong, or it was not to be kept, and the file is gone
const std::string &Error();
}
