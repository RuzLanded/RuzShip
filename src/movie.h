#pragma once

// The highlights as a video file. While it is made, the game does not run in real time: every
// picture gets exactly the same length, and the sound that goes with it is worked out alongside.

#include <string>

namespace movie
{
enum { BIG, SMALL, SIZES };                 // as large as the window, up to 1080p at 60 a second; or under 10 MB, for sending
const char *SizeName(int size);

bool Start(int w, int h, int size, float seconds, bool music);      // seconds = how long it is going to be
bool On();
float Step();                               // seconds from one picture to the next
float Shown();                              // length so far
void Take(int w, int h);                    // what is on the screen right now
void DrawProgress(int w, int h);            // over it, and not in the video
bool Stop(bool keep);                       // false: nothing was saved, see Error()
const std::string &File();
const std::string &Error();
float Megabytes();                          // of the finished file
int Saved();                                // how many videos there are in the folder
void OpenFolder();
}
