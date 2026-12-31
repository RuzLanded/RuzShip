#pragma once

// Films a flight like a live broadcast: cameras on the ground, on the pad, in the air and on the hull,
// and somebody who cuts between them at the right moment.

#include "camera.h"

namespace director
{
void Reset();
// Picks a shot and places the camera for it. Returns VIEW_DIRECTOR for a shot of its own, or the
// fixed view it wants. VIEW_ORBIT = nothing to film here, the usual camera stays.
CameraView Shoot(Camera3D &camera, const ViewSubject &s, float dt, float time);
const char *ShotName();
bool Standing();        // on the ground: only shaking that reaches the ground is felt
bool Close();           // something stands right in front of the lens
bool Long();            // a long lens far away
}
