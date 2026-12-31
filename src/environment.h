#pragma once

// Sky, launch pad and scenery.

#include "config.h"
#include "renderer.h"
#include <vector>

void DrawLaunchPad(float boosterQDOut = 1.0f);

void DrawScenery(int planet);

// Time of day.
struct SkyPreset
{
    Color horizon, zenith;
    float night;                        // 0 = day, 1 = full night (lights + stars)
    Vector3 sunDir, sunCol;
};
SkyPreset GetSkyPreset();               // smoothly animated towards the selected time
int GetTimeOfDay();                     // 0 dawn, 1 noon, 2 sunset, 3 night
void CycleTimeOfDay();
void ToTimeOfDay(int t);               // straight there, without a label
void DrawTimeOfDayLabel();
void DrawNightLights(int planet, float fade);        // fade: 1 near the ground, 0 out of sight

// Everything the renderer needs to know about light and air right now.
// travel = angle flown around the planet from the launch site: the sun moves with it.
// sun = where it stands instead, by day.
SceneEnv BuildSceneEnv(int planet, float altitude, float travel = 0.0f, const Vector3 *sun = nullptr);
