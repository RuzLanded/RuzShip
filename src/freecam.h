#pragma once

// Free camera and photo mode.
//
// Free camera: fly around while the flight goes on. Photo mode: the same camera, but time
// stands still, and there is a panel for the lens, the light and the look of the picture.

#include "config.h"

struct FreeCam
{
    bool on = false;
    bool photo = false;             // photo mode: the panel is there and time stands still
    bool frozen = false;
    bool ride = false;              // moves along with the vehicle
    bool panel = true;

    Vector3 pos = {0, 0, 0};        // real position
    Vector3 vel = {0, 0, 0};
    float yaw = 0.0f, pitch = 0.0f, roll = 0.0f;    // radians; yaw 0 looks along -z
    float fov = 50.0f, fovGoal = 50.0f;
    Vector3 last = {0, 0, 0};       // where the vehicle was

    int row = 0;                    // chosen line of the panel
    float exposure = 0.0f;          // stops
    float blur = 0.0f;              // 0 = everything sharp
    float vignette = 0.0f;
    int filter = 0, frame = 0;
    float age = 0.0f;               // since it was switched on
    float flash = 0.0f;             // after a picture
    float hold = 0.0f;              // how long an arrow key has been down
    bool shoot = false;             // take a picture of this frame
    std::string saved;
};

// from = the camera as it is now, real positions. subject = the vehicle being followed.
void OpenFreeCam(FreeCam &f, const Camera3D &from, Vector3 subject, bool photo, bool flying);
void CloseFreeCam(FreeCam &f);

// Input and movement. Returns false when the player leaves.
bool UpdateFreeCam(FreeCam &f, Vector3 subject, int planet, float dt);
void ApplyFreeCam(const FreeCam &f, Camera3D &camera);
void FreeCamLook(const FreeCam &f);                         // hands lens and filter to the renderer

void SavePicture(FreeCam &f);                               // the finished frame, before any text is drawn on it
void DrawFreeCam(const FreeCam &f, int sw, int sh);         // panel, hints, flash

const char *FilterName(int i);
const int FILTERS = 7, FRAMES = 4;
