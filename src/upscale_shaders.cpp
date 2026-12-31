// A large picture out of small ones. Every frame is drawn with fewer pixels and moved by a part of a pixel, so
// that over a few frames each spot of the large picture gets a sample of its own. What was there before is
// carried along with everything that moves, and thrown away where it no longer fits.

#include "shaders.h"

const char *UPSCALE_FS = R"GLSL(
#version 330
in vec2 fragTexCoord;
uniform sampler2D texture0;     // this frame, small
uniform sampler2D depthTex;     // its distances
uniform sampler2D before;       // the large picture so far; a = how much light has been collected there
uniform vec2 small;
uniform vec2 big;
uniform vec2 jitter;            // how far this frame was moved, in small pixels
uniform vec2 clip;              // near and far plane
uniform vec3 nowF;              // the camera: along a ray z * (nowF + nowR * x + nowU * y), x and y -1..1
uniform vec3 nowR;
uniform vec3 nowU;
uniform vec3 wasF;              // and the one before, turned round: x = dot(p, wasR) / dot(p, wasF)
uniform vec3 wasR;
uniform vec3 wasU;
uniform vec3 moved;             // where the camera is now, seen from where it was
uniform vec4 hullA[2];          // the rockets, from end to end, seen from the camera; w = radius, 0 = not there
uniform vec4 hullB[2];
uniform vec3 wasA[2];           // and one frame earlier
uniform vec3 wasB[2];
uniform float cabin;            // 1 on board: what is near is a room, seen with a camera of its own
uniform vec3 inF, inR, inU;     // that one now
uniform vec3 inWasF, inWasR, inWasU;
uniform vec3 inMoved;           // how far the head moved, and the planes the room is drawn with
uniform vec2 inClip;
uniform float fresh;            // a new view: nothing to go by
uniform float most;             // how much is remembered, in samples
out vec4 finalColor;

vec3 coded(vec3 c) { return vec3(dot(c, vec3(0.25, 0.5, 0.25)), dot(c, vec3(0.5, 0.0, -0.5)), dot(c, vec3(-0.25, 0.5, -0.25))); }
vec3 colour(vec3 c) { float t = c.x - c.z; return vec3(t + c.y, c.x + c.z, t - c.y); }

// Sharper than the usual blend of four pixels: Catmull-Rom, in five looks.
vec4 past(vec2 uv)
{
    vec2 p = uv * big, c = floor(p - 0.5) + 0.5, f = p - c;
    vec2 w0 = f * (-0.5 + f * (1.0 - 0.5 * f)), w1 = 1.0 + f * f * (-2.5 + 1.5 * f), w2 = f * (0.5 + f * (2.0 - 1.5 * f)), w3 = f * f * (-0.5 + 0.5 * f);
    vec2 w12 = w1 + w2, a = (c - 1.0) / big, b = (c + w2 / w12) / big, d = (c + 2.0) / big;
    vec4 s = texture(before, vec2(b.x, a.y)) * w12.x * w0.y + texture(before, vec2(a.x, b.y)) * w0.x * w12.y + texture(before, b) * w12.x * w12.y +
             texture(before, vec2(d.x, b.y)) * w3.x * w12.y + texture(before, vec2(b.x, d.y)) * w12.x * w3.y;
    float w = w12.x * w0.y + w0.x * w12.y + w12.x * w12.y + w3.x * w12.y + w12.x * w3.y;
    return vec4(max(s.rgb / w, 0.0), texture(before, uv).a);
}

void main()
{
    vec2 q = fragTexCoord * small + jitter, r = big / small;
    ivec2 k = ivec2(floor(q)), top = ivec2(small) - 1, nearest = k;
    vec3 sum = vec3(0.0), wide = vec3(0.0), m = vec3(0.0), mm = vec3(0.0), lo = vec3(9.0), hi = vec3(-9.0);
    float n = 0.0, w = 0.0, z = 2.0;
    for (int y = -1; y <= 1; y++)
        for (int x = -1; x <= 1; x++)
        {
            ivec2 at = k + ivec2(x, y), p = clamp(at, ivec2(0), top);
            vec3 c = coded(texelFetch(texture0, p, 0).rgb);
            vec2 d = vec2(at) + 0.5 - q;
            float a = exp(-2.3 * dot(d * r, d * r)), b = exp(-1.8 * dot(d, d));
            sum += c * a; n += a; wide += c * b; w += b;
            m += c; mm += c * c; lo = min(lo, c); hi = max(hi, c);
            float dz = texelFetch(depthTex, p, 0).r;
            if (dz < z) { z = dz; nearest = p; }
        }
    wide /= w;

    // Where was this a frame ago? What lies in front decides for the pixels around it.
    vec2 here = (vec2(nearest) + 0.5 - jitter) / small, old = here;
    if (cabin > 0.5 && z < 0.999999)
    {
        vec2 s = here * 2.0 - 1.0;
        vec3 p = (inF + inR * s.x + inU * s.y) * (inClip.x * inClip.y / (inClip.y - z * (inClip.y - inClip.x))) + inMoved;
        float ahead = dot(p, inWasF);
        old = ahead > 0.0 ? vec2(dot(p, inWasR), dot(p, inWasU)) / ahead * 0.5 + 0.5 : vec2(-1.0);
    }
    else
    {
        vec2 s = here * 2.0 - 1.0;
        vec3 p = nowF + nowR * s.x + nowU * s.y;
        if (z < 0.999999)
        {
            p *= clip.x * clip.y / (clip.y - z * (clip.y - clip.x));
            vec3 v = p + moved;
            for (int i = 0; i < 2; i++)
            {
                if (hullA[i].w <= 0.0) continue;
                vec3 axis = hullB[i].xyz - hullA[i].xyz, off = p - hullA[i].xyz;
                float len = dot(axis, axis), t = dot(off, axis) / len;
                off -= axis * t;
                if (t < -0.06 || t > 1.06 || dot(off, off) > hullA[i].w * hullA[i].w) continue;
                vec3 was = wasB[i] - wasA[i];
                v = wasA[i] + was * t + off + cross(cross(axis, was) / len, off);
                break;
            }
            p = v;
        }
        float ahead = dot(p, wasF);
        old = ahead > 0.0 ? vec2(dot(p, wasR), dot(p, wasU)) / ahead * 0.5 + 0.5 : vec2(-1.0);
    }
    vec2 uv = fragTexCoord + old - here;
    if (fresh > 0.5 || uv != clamp(uv, vec2(0.0), vec2(1.0))) { finalColor = vec4(colour(wide), min(n, 1.0) / 32.0); return; }

    vec4 h = past(uv);
    vec3 was = coded(h.rgb);
    float have = h.a * 32.0;
    // What was there may not be brighter, darker or of another colour than what is around it now.
    m /= 9.0;
    vec3 spread = sqrt(max(mm / 9.0 - m * m, 0.0)) * 1.35 + 0.004;
    vec3 a = max(m - spread, lo), b = min(m + spread, hi), mid = 0.5 * (a + b), half_ = 0.5 * (b - a) + 0.002, e = abs((was - mid) / half_);
    float out_ = max(e.x, max(e.y, e.z));
    float doubt = clamp(out_ - 0.9, 0.0, 1.0);
    if (out_ > 1.0) { was = mid + (was - mid) / out_; have *= mix(1.0, 0.35, clamp((out_ - 1.0) * 0.6, 0.0, 1.0)); }
    // Every time it is carried along it loses a little sharpness; fast things are remembered for a shorter time.
    float speed = length((uv - fragTexCoord) * big);
    have = min(have, mix(most, 5.0, clamp(speed / 28.0, 0.0, 1.0)));

    // A pixel without a sample close to it waits for one. Where the past is no help it takes a soft mix of its
    // neighbours instead, or the pattern of the samples would show in smoke and everything else that changes.
    float soft_ = max(0.02, max(0.7 * doubt, 1.0 / (1.0 + have)));
    vec3 now = (sum + wide * soft_) / (n + soft_);
    n = max(n, soft_);
    finalColor = vec4(max(colour(mix(was, now, n / (have + n))), 0.0), min(have + n, 31.0) / 32.0);
}
)GLSL";

// The last step: brings out the edges, most where there is room for it.
const char *SHARPEN_FS = R"GLSL(
#version 330
in vec2 fragTexCoord;
uniform sampler2D texture0;
uniform float amount;       // 0..1
out vec4 finalColor;
void main()
{
    ivec2 p = ivec2(fragTexCoord * vec2(textureSize(texture0, 0))), top = textureSize(texture0, 0) - 1;
    vec3 c = texelFetch(texture0, p, 0).rgb;
    vec3 a = texelFetch(texture0, clamp(p + ivec2(0, -1), ivec2(0), top), 0).rgb, b = texelFetch(texture0, clamp(p + ivec2(-1, 0), ivec2(0), top), 0).rgb;
    vec3 d = texelFetch(texture0, clamp(p + ivec2(1, 0), ivec2(0), top), 0).rgb, e = texelFetch(texture0, clamp(p + ivec2(0, 1), ivec2(0), top), 0).rgb;
    vec3 lo = min(c, min(min(a, b), min(d, e))), hi = max(c, max(max(a, b), max(d, e)));
    vec3 k = -sqrt(clamp(min(lo, 1.0 - hi) / max(hi, 1e-4), 0.0, 1.0)) / mix(9.0, 5.0, amount) * step(0.001, amount);
    finalColor = vec4(clamp((c + (a + b + d + e) * k) / (1.0 + 4.0 * k), 0.0, 1.0), 1.0);
}
)GLSL";
