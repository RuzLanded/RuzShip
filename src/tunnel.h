#pragma once

// The wind tunnel: any of the hulls, in the air of any planet, at any speed, height and angle.
// The same equations as in flight (aero.h), with smoke, shock wave, colours for the pressure, and curves.

namespace tunnel
{
void Open(int planet);
bool IsOpen();
void Close();
void Try(int preset);                   // one of the examples (for test captures as well)
void Update(float dt, bool keys);       // keys: it may read keyboard, mouse and controller
void Draw(int sw, int sh);
float Roar();                           // how loud the wind is, 0..1
void Unload();
}
