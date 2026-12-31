#pragma once

// Text and flat shapes for everything drawn over the picture.
//
// Menus and notes use a font installed with Windows and fall back to raylib's built-in one.
// The flight readouts use D-DIN Bold (assets/fonts, SIL Open Font License).

#include "config.h"

// What a colour means, everywhere.
const Color UI_GOOD = {120, 220, 150, 255}, UI_WARN = {255, 190, 80, 255}, UI_BAD = {255, 96, 84, 255}, UI_INFO = {130, 200, 255, 255}, UI_TURN = {225, 165, 255, 255};

void UiLoadFont();
void UiUnloadFont();

// Pictures of controller buttons can stand anywhere in a text: see pad::Name and pad::Say.
void UiText(const char *text, int x, int y, int size, Color c);
int UiMeasure(const char *text, int size);
void UiTextCentered(const char *text, int cx, int y, int size, Color c);
void UiTextRight(const char *text, int rx, int y, int size, Color c);
int UiParagraph(const char *text, int x, int y, int w, int size, Color c);      // in lines of this width; returns where the next one would go

// The readout font. cap = height of a capital letter in pixels, cy = the middle of the letters.
enum TextAlign { ALIGN_LEFT, ALIGN_CENTER, ALIGN_RIGHT };
void BoldText(const char *text, float x, float cy, float cap, Color c, TextAlign align = ALIGN_LEFT);
float BoldWidth(const char *text, float cap);
void BoldNumber(const char *text, float x, float cy, float cap, Color c, TextAlign align = ALIGN_LEFT);     // every digit takes the same room, so it stands still while it counts

// Shapes with smooth edges: the window itself has no anti-aliasing.
void SoftLine(Vector2 a, Vector2 b, float width, Color c);
void SoftDisc(Vector2 c, float r, Color col);
void SoftRing(Vector2 c, float r, float width, Color col);
void SoftBar(float x, float cy, float w, float h, Color left, Color right);      // round ends, colour runs from left to right
void SoftTriangle(Vector2 a, Vector2 b, Vector2 c, Color col);
void SoftQuad(Vector2 a, Vector2 b, Vector2 c, Vector2 d, Color col);

// Little rockets. angle 0 = upright, clockwise.
void ShipIcon(Vector2 at, float angle, float k, Color c);
void BoosterIcon(Vector2 at, float angle, float k, Color c);
