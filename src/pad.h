#pragma once

// How directly the rockets follow the stick.
enum Steering { STEER_SOFT, STEER_NORMAL, STEER_SHARP, STEERINGS };
const char *SteerName(int how);
float SteerCurve(float x, int how);

// What the triggers do to a throttle somebody flies by hand.
// Direct: the right trigger is the lever, the throttle is as far up as the trigger is down. The left one keeps it there.
// Gradual: the longer they are pressed, the more it changes.
enum LeverKind { LEVER_DIRECT, LEVER_GRADUAL, LEVERS };
const char *LeverName(int kind);
float LeverPull(float trigger);         // 0..1 with a little rest at both ends, so that nothing is nothing and full is full
struct Lever
{
    bool on = false;                    // the throttle follows the trigger
    bool ready = true;                  // the trigger may take it: not again before it was let go
    bool kept = false;                  // the left trigger has just been used to leave the throttle where it is
    float touched = 0.0f;
};
void TurnLever(Lever &l, float &throttle, float right, float left, bool other, float dt);       // other: keys or something else have changed the throttle

// Game controller (Xbox, PlayStation and anything else Windows knows): the one that was
// touched last. Can be connected and pulled out at any time.

#include "config.h"

namespace pad
{
enum Button { A, B, X, Y, LB, RB, BACK, START, L3, R3, UP, DOWN, LEFT, RIGHT, LT, RT, BUTTONS,
              LS = BUTTONS, RS, LS_X, LS_Y, DPAD, DPAD_X, DPAD_Y, SIGNS };      // from LS on only pictures: a whole stick, left and right with it, ...

void Update(float dt);          // once a frame, before anything reads it
bool Here();
bool Used();                    // show its buttons, not the keys: it is plugged in, and nobody has reached for the keyboard since
int Change();                   // this frame: 1 = connected, -1 = gone

bool Pressed(Button b);
bool Down(Button b);
bool Step(Button b);            // for menus: pressed, then again and again while held. The left stick counts as well.
int Flick();                    // the left stick was pushed just now: 1 up, 2 right, 3 down, 4 left, 0 = no

Vector2 LeftStick();            // -1..1, y up, dead zone taken off
Vector2 RightStick();
float LeftTrigger();            // 0..1
float RightTrigger();
bool Away();                    // another window is in front and has the controller
void SetLever(int kind);        // LeverKind, for the texts
bool DirectLever();

// ---------- the buttons in texts ----------
const char *Name(Button b);     // its picture. UiText and BoldText draw it, wherever it stands in a text (see pad_draw.cpp).
// "{<A>|SPACE}: STAGE": the first half for the controller, the second for the keyboard. <A> becomes the picture.
const char *Say(const char *text);
enum { SIGNS_AUTO, SIGNS_XBOX, SIGNS_SONY, SIGNS_KEYS, SIGN_SETS };       // what the player wants to see
void SetSigns(int set);
int Signs();
bool Sony();                    // the pictures are those of a PlayStation controller

void Rumble(float low, float high, const unsigned char light[3]);       // 0..1, holds until the next call

bool TestPicture();             // STARSHIP_TEST_PAD, see pad.cpp
}

// rumble.cpp. light: colour of the light bar of a PlayStation controller.
void RumbleHardware(float low, float high, bool sony, const unsigned char light[3]);
void RumbleClose();                     // everything off, at the end
