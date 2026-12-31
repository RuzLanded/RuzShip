#pragma once

// Textures the clouds are carved out of. All of them repeat without a seam.
struct CloudNoise
{
    unsigned shape = 0;      // 3D: billowing lumps
    unsigned detail = 0;     // 3D: small curls that eat into the edges
    unsigned map = 0;        // 2D: r = where clouds stand (evenly spread 0..1), g = how tall
    bool ok = false;
};

CloudNoise MakeCloudNoise();
void FreeCloudNoise(CloudNoise &n);
void BindTexture3D(unsigned id);     // to the active texture slot
void RemakeMipmaps(unsigned id);     // of a picture that was drawn into; every frame, without a word in the log
