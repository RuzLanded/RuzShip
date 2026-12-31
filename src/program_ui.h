#pragma once

// The pages of a space program: the list of programs, the space centre with its buildings, and the report after
// a flight (program.h has the rules, program_hud.cpp what is shown in the air).

#include "program.h"

namespace progui
{
enum Page { SAVES, NEW_ONE, CENTRE, CONTROL, LAB, HALL, CREW, BUILDINGS, ARCHIVE, REPORT, PAUSE, PAGES };
enum Result
{
    NOTHING, CLOSE,             // back to the main menu
    TO_PAD,                     // the rocket of the assembly hall rolls out
    CONTINUE_FLIGHT,            // the one that was going on when the program was left
    RESUME, QUICK_SAVE, QUICK_LOAD, TO_LAUNCH, TO_HALL, FINISH, LEAVE_FLIGHT, SETTINGS, CONTROLS
};
void Open(Page p);
void Close();
bool IsOpen();
Page Now();
void Select(int id);            // for test pictures
Result Update(float dt, const Simulation &s, bool flying, bool still);       // still = something else has the keys
void Draw(const Simulation &s, int sw, int sh);
bool Camera(Camera3D &c, float dt);         // where the picture behind the page is taken; false = nothing special
bool ShowsRocket();             // the assembly hall: close to the rocket

// ---------- in the air (program_hud.cpp) ----------
void Say(const program::News &n);                               // the next message
void DrawFlight(const Simulation &s, float dt, int sw, int sh, int bottom, bool plain);     // plain = only the messages
void DrawBooksHint(const Simulation &s, int sw, int y);         // it is over: what to press
void ClearMessages();

// ---------- program_ball.cpp ----------
void DrawBall(const Simulation &s, bool booster, float dt, int sw, int sh, int bottom, bool hidden, bool dial);       // the navball and the crew; dial = free flight has its own
bool BallOn();
void ShowBall(bool on);
void UnloadBall();
void Portrait(float x, float y, float r, const program::Person &p, int who, int mood, float t);      // in pixels, who = place in the list; 0 calm, 1 happy, 2 afraid, 3 pressed into the seat
}