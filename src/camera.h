#pragma once

// Orbit / follow camera.

#include "config.h"
#include "approach.h"

struct CameraControl
{
    float yaw = -0.62f;         // from the front and to the left: that shows how deep the scene is
    float pitch = 0.25f;

    float distance = 52.0f;
    float zoom = 0.0f;
    float swing = 0.0f, lower = 0.0f;        // looks from this much lower than pitch says
    float above = 0.0f;         // looks from this much higher
    float round = 0.0f;         // goes round with Starship in its turn over the sea

    Vector3 smoothTarget = {0, 15, 0};

    bool initialized = false;
    float drift = 0.0f;         // slowly to and fro while the computer flies
    bool steers = false;        // W and S lean the rocket now, Q and E still tilt the camera
    float pace = 1.0f;          // how fast time runs: the camera has to keep up with it
    float speed = 0.0f;         // of what it follows, without jumps
};

void ResetCamera(CameraControl &c);

void UpdateCamera(Camera3D &camera, CameraControl &c, Vector3 desiredTarget,
                  float gap, float targetSpeed, float dt, bool input);

enum CameraView { VIEW_ORBIT, VIEW_PAD, VIEW_BOOSTER, VIEW_SHIP, VIEW_ENGINES, VIEW_DIRECTOR, VIEW_TOWER, VIEW_FLAP, VIEW_BAY, VIEW_COCKPIT, VIEW_COUNT };

// What the camera views need to know about the vehicles (real world positions).
struct ViewSubject
{
    Vector3 focus;                    // what the orbit camera looks at
    float shipX, shipY, shipPitch, shipRoll;   // roll about the hull axis, radians
    ShipPlace way;                    // where the plane of its flight lies: cameras on the hull turn with it
    ShipPlace low;                    // the same for Super Heavy
    Vector3 pad = {0, 0, 0};          // the foot of the tower that catches Starship
    float shipZ = 0.0f, shipVX = 0.0f, shipBank = 0.0f;
    bool swoop = false;               // going round over the sea on its way home
    float boosterX, boosterY, boosterRotation;
    bool separated, onShip;           // onShip = the followed vehicle is Starship
    bool shipGone, boosterGone;
    float missionTime, stagingTime, shipVelocity, boosterVelocity;
    bool shipBurning = false;
    bool launched;
    bool divert;                      // the booster comes down offshore instead of at the tower
    bool wet;                         // and is lying in the water
    bool shipDivert, shipWet;         // the same for Starship
    bool inOrbit;                     // Starship is on its way round the planet
    bool counting = false, boosterCaught = false, shipCaught = false;
    bool followShip = false;          // the player looks at Starship while the booster is still up
    bool live = true;                 // the director may use cameras of its own
    float countdown = 0.0f, stagingIn = 99.0f, shipHeat = 0.0f, step = 0.0f;     // step = real time since the last picture
    bool hop = false, fired = false;  // the high-altitude test: up and down next to the tower; fired = the static fire is over
    float fire = -99.0f;              // seconds since the engines of the static fire lit, -99 = there is none
    bool mars = false;                // at Mars, or on the way there
    bool moon = false, moonSite = false, moonStands = false;       // on the trip to the Moon, near the ground there, landed
    float moonX = 0.0f, moonY = 1.0f, phaseTime = 0.0f;            // the landing site, height of the ground camera, seconds in this phase
};

// Moves the camera for every view except the orbit one. Returns the view really
// shown: the director picks one, and views without a subject fall back to orbit.
CameraView ApplyView(Camera3D &camera, CameraView view, const ViewSubject &s, float time);

const char *ViewName(CameraView v);

// Right on the stick is to the right in the picture, whatever side the camera looks from: in quarter
// turns, 0 = looking north, with east on the right.
int &SteerQuarter();
// What a way along x (east) and z (south) is called in that picture, and an arrow for it: 1 right, -1 left, 2 away, -2 closer.
const char *WayName(float x, float z = 0.0f);
int WayArrow(float x, float z = 0.0f);
