// GLSL for the clouds: a layer of real density that light is marched through.
//
// CLOUD_SHADOW_FS  how much sunlight gets through the layer, seen from above
// CLOUD_FS         the clouds themselves, in two layers: before and behind the vehicle
// CLOUD_MIX_FS     lays one of the layers over the full-size picture

#include "shaders.h"

// The density field. Positions are real: y = altitude in world units (10 m).
#define CLOUD_GLSL CLOUD_MAP_GLSL R"GLSL(
uniform sampler3D detailTex;
uniform float storm;
uniform float flown;         // ground that has gone by below while the camera stood still

const float BASE = 320.0, TOP = 620.0;

// Where clouds stand and how high they reach. x = body 0..1, y = height inside the layer.
vec2 cloudBody(vec3 p)
{
    float h = (p.y - BASE) / (TOP - BASE);
    if (h <= 0.0 || h >= 1.0) return vec2(0.0, h);
    vec2 w = cloudMap(p.xz + vec2(flown, 0.0), 0.0);
    float c = w.x;
    if (c <= 0.0) return vec2(0.0, h);
    float top = mix(0.16, mix(0.62, 1.0, max(storm, w.y * w.y)), c * (0.35 + 0.65 * w.y));
    float side = smoothstep(0.0, 0.07, h) * (1.0 - smoothstep(top * 0.45, top, h));
    return vec2(c * (2.0 - c) * side, h);
}
float cloudDensity(vec3 p, vec2 body, float lod, bool fine)
{
    vec3 q = p - vec3(drift * 1.15 - flown, 0.0, 0.0);
    float n = textureLod(shapeTex, q / vec3(270.0, 230.0, 270.0), lod).r;
    float d = body.x * 1.40 - (1.0 - n) * 1.02;
    if (d <= 0.0) return 0.0;
    if (fine)
    {
        float e = textureLod(detailTex, (q + vec3(0.0, drift * 0.12, 0.0)) / 62.0, lod).r;
        e = mix(1.0 - e, e, clamp(body.y * 5.0, 0.0, 1.0));      // wisps below, billows above
        d -= (1.0 - e) * 0.30 * (1.0 - 0.7 * clamp(d, 0.0, 1.0));
    }
    return clamp(d * 1.9, 0.0, 1.0) * mix(0.75, 1.0, body.y);
}
)GLSL"

const char *CLOUD_SHADOW_FS = R"GLSL(
#version 330
in vec2 fragTexCoord;
uniform vec3 sunDir;
uniform vec3 area;           // xy = centre of the map (world x, z), z = its half size
out vec4 finalColor;
)GLSL" CLOUD_GLSL R"GLSL(
void main()
{
    vec2 at = area.xy + (gl_FragCoord.xy / 512.0 * 2.0 - 1.0) * area.z;
    vec3 L = normalize(vec3(sunDir.x, max(sunDir.y, 0.12), sunDir.z));
    float len = min((TOP - BASE) / L.y, 1100.0), ds = len / 12.0, sum = 0.0;
    for (int i = 0; i < 12; i++)
    {
        vec3 p = vec3(at.x, BASE, at.y) + L * ds * (float(i) + 0.5);
        vec2 b = cloudBody(p);
        if (b.x > 0.0) sum += cloudDensity(p, b, 1.0, false) * ds;
    }
    finalColor = vec4(exp(-sum * 0.045), 0.0, 0.0, 1.0);
}
)GLSL";

const char *CLOUD_FS = R"GLSL(
#version 330
uniform float dice;           // a different pattern of noise every frame, when frames are put together
uniform sampler2D depthTex;
uniform sampler2D shadeTex;  // result of CLOUD_SHADOW_FS
uniform vec4 shadeArea;      // xy centre, z half size, w = 1 when it is valid
uniform vec2 size;           // of this buffer
uniform vec2 clip;           // near, far
uniform vec3 camF;
uniform vec3 camR;
uniform vec3 camU;
uniform float tanF;
uniform float aspect;
uniform vec3 eye;            // real position of the camera
uniform float split;         // distance of the vehicle along the view
uniform float reach;         // clouds fade out towards here
uniform float presence;      // fades the whole layer from high up
uniform int steps;
uniform int sunSteps;
uniform vec3 sunDir;
uniform vec3 sunCol;         // as bright as above the clouds
uniform vec3 ambUp;
uniform vec3 fogCol;
uniform float fogK;
uniform float beams;         // strength of the light shafts under the layer
uniform vec4 bolt;           // xyz = lightning inside the cloud, w = strength
uniform vec4 lightPos[4];
uniform vec3 lightCol[4];
layout(location = 0) out vec4 outBack;     // behind the vehicle
layout(location = 1) out vec4 outFront;    // between it and the camera
layout(location = 2) out vec4 outDepth;
)GLSL" HAZE_GLSL CLOUD_GLSL R"GLSL(
const float SIGMA = 0.085;   // light lost per unit in the thickest cloud
const float BEND = 1.0 / (2.0 * 637100.0);

float phase(float mu, float g) { return (1.0 - g * g) / pow(1.0 + g * g - 2.0 * g * mu, 1.5); }

float shade(vec3 p)          // share of sunlight below the layer
{
    if (shadeArea.w < 0.5) return 1.0;
    vec2 at = p.xz + sunDir.xz / max(sunDir.y, 0.12) * max(BASE - p.y, 0.0);
    vec2 uv = (at - shadeArea.xy) / shadeArea.z * 0.5 + 0.5;
    vec2 e = abs(uv - 0.5);
    return mix(textureLod(shadeTex, uv, 0.0).r, 1.0, smoothstep(0.42, 0.5, max(e.x, e.y)));
}

// Entry and exit of a ray at a height, over the curved ground.
vec2 crossing(float y, float k, float H)
{
    float c = eye.y - H, disc = y * y - 4.0 * k * c;
    if (disc < 0.0) return vec2(1e9, -1e9);
    float s = sqrt(disc), q = -0.5 * (y + (y < 0.0 ? -s : s));
    float a = q / k, b = abs(q) > 1e-9 ? c / q : 0.0;
    return vec2(min(a, b), max(a, b));
}

vec4 finish(vec3 sum, float T, float away, float slope)
{
    float a = 1.0 - T;
    if (a < 0.002) return vec4(0.0);
    vec3 c = mix(fogCol, sum / a, exp(-away / a * fogK * (1.0 - haze.z)));
    vec3 shown = pow(max(c, 0.0), vec3(1.0 / 2.2));
    if (haze.z > 0.0) shown = throughAir(shown, slope, away / a);
    return vec4(shown * a, a);
}

void main()
{
    vec2 uv = gl_FragCoord.xy / size;
    float z = textureLod(depthTex, uv, 0.0).r;
    float far = 2.0 * clip.x * clip.y / (clip.y + clip.x - (z * 2.0 - 1.0) * (clip.y - clip.x));
    vec2 q = (uv * 2.0 - 1.0) * tanF * vec2(aspect, 1.0);
    vec3 ray = camF + camR * q.x + camU * q.y;
    float len = length(ray), solid = (z > 0.99999) ? 1e9 : far * len;
    vec3 d = ray / len;
    float cut = split * len;
    outBack = outFront = vec4(0.0);
    outDepth = vec4(far, 0.0, 0.0, 1.0);

    // The part of the ray that runs through the layer.
    float k = max((1.0 - d.y * d.y) * BEND, 1e-9);
    vec2 up = crossing(d.y, k, TOP), lo = crossing(d.y, k, BASE);
    float a = 0.0, b = 0.0;
    if (eye.y > TOP) { a = up.x > 0.0 ? up.x : 1e9; b = min(up.y, lo.x > 0.0 ? lo.x : 1e9); }
    else if (eye.y < BASE) { a = max(lo.y, 0.0); b = up.y; }
    else { a = 0.0; b = min(up.y, lo.x > 0.0 ? lo.x : 1e9); }
    b = min(min(b, reach), solid);

    float spin = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))) + dice);
    float mu = dot(d, sunDir);
    // Mostly forwards: that is what lights up the rim against the sun.
    float ph1 = mix(phase(mu, 0.72), phase(mu, -0.18), 0.55), ph2 = mix(phase(mu, 0.36), 1.0, 0.5);
    vec3 fsum = vec3(0.0), bsum = vec3(0.0);
    float Tf = 1.0, Tb = 1.0, fway = 0.0, bway = 0.0;

    if (b > a && presence > 0.0)
    {
        const float NEAR = 7.0, GROW = 0.022;
        float n = float(steps), from = NEAR + GROW * a, L = log((NEAR + GROW * b) / from);
        for (int i = 0; i < steps; i++)
        {
            // Short steps close by, longer ones further out.
            float u = (float(i) + spin) / n;
            float g_ = from * exp(L * u), t = (g_ - NEAR) / GROW, ds = g_ * L / (GROW * n);
            vec3 p = eye + d * t;
            p.y += k * t * t;
            vec2 body = cloudBody(p);
            if (body.x <= 0.01) continue;
            float lod = clamp(log2(ds / 9.0), 0.0, 3.0);
            float den = cloudDensity(p, body, lod, t < 2600.0);
            if (den <= 0.002) continue;
            den *= presence * (1.0 - smoothstep(reach * 0.55, reach, t)) * mix(0.32, 1.0, smoothstep(15.0, 150.0, t));

            // Light on its way in from the sun.
            float od = 0.0, l = 5.0, at = 0.0;
            for (int j = 0; j < sunSteps; j++)
            {
                vec3 s = p + sunDir * (at + l * 0.5);
                vec2 sb = cloudBody(s);
                if (sb.x > 0.01) od += cloudDensity(s, sb, lod + 0.5 * float(j), j < 2 && t < 900.0) * l;
                at += l; l *= 1.9;
            }
            od *= SIGMA;
            // Direct light, plus light that has bounced around inside and lost its direction.
            float direct = exp(-od) * ph1 + 0.55 * exp(-od * 0.32) * ph2 + 0.16 * exp(-od * 0.09);
            float powder = mix(1.0, 1.0 - exp(-den * 7.0), 0.45 * clamp(0.6 - 0.6 * mu, 0.0, 1.0));
            vec3 light = sunCol * direct * powder * 0.37 + ambUp * mix(0.40, 1.05, body.y) + fogCol * 0.16 * (1.0 - body.y);
            for (int j = 0; j < 4; j++)
            {
                if (lightPos[j].w <= 0.0) continue;
                vec3 v = lightPos[j].xyz - p;
                light += lightCol[j] * 0.45 / (1.0 + 12.0 * dot(v, v) / (lightPos[j].w * lightPos[j].w));
            }
            if (bolt.w > 0.0) { vec3 v = bolt.xyz - p; light += vec3(0.75, 0.85, 1.25) * bolt.w * 5.0 / (1.0 + dot(v, v) / 9000.0); }

            float keep = exp(-den * SIGMA * ds);
            if (t < cut) { float g = Tf * (1.0 - keep); fsum += light * g; fway += t * g; Tf *= keep; }
            else         { float g = Tb * (1.0 - keep); bsum += light * g; bway += t * g; Tb *= keep; }
            if (Tf * Tb < 0.015) { if (t < cut) Tf = 0.0; else Tb = 0.0; break; }
        }
    }
    outFront = finish(fsum, Tf, fway, -d.y);
    outBack = finish(bsum, Tb, bway, -d.y);

    // Sunbeams: hazy air under the layer, lit only where the light gets through.
    if (beams > 0.0 && eye.y < TOP)
    {
        float ground = d.y < -1e-4 ? max(eye.y + 2.84, 0.05) / -d.y : 1e9;      // the ground lies a little below height 0
        float e = min(min(solid, ground), eye.y < BASE ? max(a, 1.0) : 1200.0);
        e = min(e, 2600.0);
        float fs = 0.0, bs = 0.0;
        for (int i = 0; i < 12; i++)
        {
            float t = e * (float(i) + spin) / 12.0;
            vec3 p = eye + d * t;
            float s = shade(p) * (1.0 - smoothstep(BASE * 0.85, TOP, p.y)) * exp(-t / 1600.0);
            if (t < cut) fs += s; else bs += s;
        }
        vec3 c = sunCol * beams * e / 12.0 * (0.35 + 0.65 * phase(mu, 0.55) * 0.5);
        outFront.rgb += c * fs;
        outBack.rgb += c * bs * Tf;
    }
}
)GLSL";

const char *CLOUD_MIX_FS = R"GLSL(
#version 330
uniform sampler2D layer;     // premultiplied
uniform sampler2D layerDepth;
uniform sampler2D depthTex;  // full size
uniform vec2 clip;
uniform vec2 size;           // of the full picture
out vec4 finalColor;
void main()
{
    vec2 uv = gl_FragCoord.xy / size;
    float z = textureLod(depthTex, uv, 0.0).r;
    float here = 2.0 * clip.x * clip.y / (clip.y + clip.x - (z * 2.0 - 1.0) * (clip.y - clip.x));
    vec2 t = 1.0 / vec2(textureSize(layer, 0));
    vec4 sum = vec4(0.0);
    float w = 0.0;
    // Average the grain away, but never across the outline of something solid.
    for (int y = -1; y <= 1; y++)
        for (int x = -1; x <= 1; x++)
        {
            vec2 at = uv + vec2(x, y) * t;
            float g = textureLod(layerDepth, at, 0.0).r;
            float k = (x == 0 ? 2.0 : 1.0) * (y == 0 ? 2.0 : 1.0) * (0.0005 + exp(-abs(g - here) * 12.0 / (min(g, here) + 1.0)));
            sum += textureLod(layer, at, 0.0) * k; w += k;
        }
    finalColor = sum / w;
}
)GLSL";
