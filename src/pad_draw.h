#pragma once

// Everything on the screen that shows a controller: pictures of its buttons, the bar that says
// what they do right now, and the page with the whole controller.

#include "pad.h"

// ---------- one button ----------
float SignWidth(int button, float h);
void DrawSign(int button, Vector2 centre, float h, float alpha = 1.0f);

// ---------- the bar over the readouts ----------
struct PadHint
{
    std::string signs, what;
    int weight = 50;                // when the window is narrow the lowest go first
    bool hot = false;               // this is the one to press now
};
int PadBarHeight(int sh);
void DrawPadBar(std::vector<PadHint> hints, int sw, int bottom);
void PadBarShown(bool on);          // is it there in this picture?
int PadBarRoom(int sh);             // pixels that everything standing on the readouts has to move up, 0 without the bar

// ---------- the whole controller ----------
enum PadPageTab { PADS_FLIGHT, PADS_BY_HAND, PADS_GAMES, PADS_CAMERA, PAD_TABS };
void OpenPadPage(int tab);
void TurnPadPage();                 // LB and RB: call once a frame while the page is open
void DrawPadPage(int sw, int sh);
