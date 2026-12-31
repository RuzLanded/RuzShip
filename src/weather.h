#pragma once

// V24.3 weather: cloud layer, rain, fog, lightning, wind flags.
#include "config.h"
#include "renderer.h"

void CycleWeather();
void ToWeather(int w);                 // straight there, without a label
void WeatherWorld(int planet);          // where the camera is: Mars gets dust instead of clouds and rain
const char *WeatherName();              // of the current weather, there
const char *WeatherWhat();              // one line about it
float WeatherDust();                    // 0..1, how much of it hangs in the air on Mars
int GetWeather();                       // 0 clear, 1 cloudy, 2 rain, 3 storm                                  // CLEAR -> CLOUDY -> RAIN -> STORM
void UpdateWeather(float dt, float altitude, bool frozen = false);     // once per frame (real altitude); frozen: no lightning
float WeatherSkyOvercast();                           // 0..1, how grey the sky is right now
float WeatherFog();                                   // 0..1, ground-level murk
float WeatherStorm();                                 // 0..1
float WeatherWetness();                               // 0..1, humid air (stronger vapor cone)

// Inside BeginMode3D, after the solid scene. altitude = real altitude of the camera,
// originY = floating-origin shift (the world is drawn shifted by -originY).
CloudLook WeatherClouds(Camera3D cam, float time);    // for render::Clouds
void DrawWeather3D(Camera3D cam, float altitude, float originY, float windNow, float time);
void DrawWeatherVeil(float altitude);                 // 2D: darker in the rain
void DrawWeatherLabel();                              // 2D: its name after switching
void DrawWeatherFlash();                              // 2D additive lightning flash
void DrawWindFlags(float time, float windNow);        // world space, call inside the shifted matrix
