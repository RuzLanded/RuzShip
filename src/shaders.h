#pragma once

// GLSL sources used by renderer.cpp.

// The air between the eye and the ground, the same as over the planet in SKY_FS.
#define HAZE_GLSL R"GLSL(
uniform vec4 haze;           // seen from higher up: by slope, by distance, share of this, share of space
uniform vec3 hazeNear;       // display colours, like the sky
uniform vec3 hazeFar;
uniform vec3 hazeLimb;
vec3 throughAir(vec3 shown, float slope, float dist)
{
    float od = haze.x / (max(slope, 0.02) + 0.05) + haze.y * dist, a = 1.0 - exp(-od);
    vec3 air = mix(mix(hazeNear, hazeFar, smoothstep(1.2, 13.0, od)), hazeLimb * (0.75 + 0.5 * a), haze.w * 0.85);
    return mix(shown, air, a * mix(1.0, 0.86, haze.w) * haze.z);
}
)GLSL"

// What the ground looks like, in display colours: for the real ground (WORLD_FS) and for the picture of it from above
// (relief.cpp). p = place, y = height, ny = how level it is, wide = the slopes further around, wood and cut from
// relief.h, px = size of a pixel on the ground. Needs hash() and noise().
#define GROUND_GLSL R"GLSL(
vec3 shades(vec3 a, vec3 b, float t) { return mix(a, b, clamp(t, 0.0, 1.0)); }

// Fields in strips, bent a little, with hedges and tracks between them. This one finds the field: q = place in the
// strips; back comes where the middle of that field is.
vec2 fieldOf(vec2 p, out vec2 q)
{
    q = mat2(0.94, 0.342, -0.342, 0.94) * p + 26.0 * (vec2(noise(p / 190.0), noise(p / 190.0 + 7.0)) - 0.5);
    float row = floor(q.y / 50.0), shift = 41.0 * hash(vec2(row, 1.0));
    q.x += shift;
    vec2 mid = vec2((floor(q.x / 78.0) + 0.5) * 78.0 - shift, (row + 0.5) * 50.0);
    return mat2(0.94, -0.342, 0.342, 0.94) * mid;
}
vec4 farmland(int planet, vec2 p, vec2 q, float px)
{
    vec2 cell = vec2(78.0, 50.0);
    float row = floor(q.y / cell.y);
    vec2 id = floor(q / cell), f = fract(q / cell) * cell;
    float h = hash(id + 0.5);
    if (h > 0.42)                     // cut lengthwise into two or three
    {
        float n = h > 0.75 ? 3.0 : 2.0, w = cell.x / n;
        id.x += 0.13 * floor(f.x / w); cell.x = w; f.x = mod(f.x, w);
    }
    float kind = hash(id * 1.7 + 3.0), tone = hash(id * 2.3 + 9.0);
    vec3 c = kind < 0.24 ? vec3(0.64, 0.56, 0.32) : kind < 0.44 ? vec3(0.36, 0.46, 0.20) : kind < 0.60 ? vec3(0.25, 0.36, 0.17) :
             kind < 0.74 ? vec3(0.44, 0.36, 0.27) : kind < 0.84 ? vec3(0.70, 0.66, 0.24) : vec3(0.42, 0.47, 0.27);
    if (planet == 3) c = kind < 0.4 ? c.bgr * vec3(0.9, 1.0, 0.9) : mix(c, vec3(0.22, 0.42, 0.40), 0.6);
    c *= 0.86 + 0.26 * tone;
    // Rows and tramlines.
    float along = tone > 0.5 ? f.x : f.y, fine = 1.0 - smoothstep(0.25, 0.9, px), wide = 1.0 - smoothstep(0.8, 2.6, px);
    c *= 1.0 + 0.10 * fine * sin(along * 6.2832 / 0.9);
    c *= 1.0 - 0.16 * wide * smoothstep(0.62, 0.95, abs(fract(along / 6.0) * 2.0 - 1.0));
    c *= 0.90 + 0.20 * noise(p / 9.0);
    vec2 e = min(f, cell - f);
    float d = min(e.x, e.y), hedge = 1.0 - smoothstep(0.9, 1.5 + px, d + 0.7 * (noise(p / 2.3) - 0.5));
    bool lane = hash(vec2(row, 5.0)) < 0.4 && e.y < e.x;
    c = mix(c, lane ? vec3(0.52, 0.47, 0.38) : vec3(0.15, 0.22, 0.11), hedge * (lane ? 0.85 : step(0.30, hash(floor(p / 17.0))) * 0.9));
    return vec4(c, 1.0);
}

vec3 groundTone(int planet, vec2 p, float y, float ny, vec2 wide, float wood, float cut, float px)
{
    float a = noise(p / 95.0 + 30.0), b = noise(p / 37.0 + 11.0), c = mix(noise(p / 11.0 + 5.0), 0.5, smoothstep(3.0, 9.0, px));
    float n = a * 0.52 + b * 0.30 + c * 0.18;
    if (planet == 0)
    {
        // Dust, paler where an impact has dug up fresh rock.
        vec3 g = vec3(0.525, 0.514, 0.494) * (0.80 + 0.36 * n);
        return g * (1.0 + 0.22 * smoothstep(0.80, 0.55, ny)) * (1.06 - 0.16 * cut);
    }
    if (planet == 1)
    {
        vec3 sand = vec3(0.690, 0.470, 0.330) * (0.80 + 0.36 * n), dust = vec3(0.560, 0.340, 0.225) * (0.85 + 0.25 * b);
        vec3 g = mix(sand, dust, smoothstep(0.50, 0.70, noise(p / 260.0 + 3.0) * 0.7 + b * 0.3));
        // Layers in the cliffs, one on top of the other.
        float s = y + 5.0 * (a - 0.5), layer = noise(vec2(s * 0.42, 3.0)) * 0.6 + noise(vec2(s * 1.35, 9.0)) * 0.4;
        vec3 rock = mix(vec3(0.330, 0.200, 0.150), vec3(0.640, 0.430, 0.310), smoothstep(0.25, 0.75, layer)) * (0.88 + 0.24 * c);
        vec2 lean = (wide * 255.0 - 128.0) / 127.0;           // a wall of rock, not every narrow gully
        g = mix(rock, g, smoothstep(0.66, 0.90, mix(ny, sqrt(max(1.0 - dot(lean, lean), 0.0)), 0.45)));
        return g * (1.05 - 0.20 * cut);
    }
    vec3 grass = planet == 3 ? vec3(0.170, 0.350, 0.300) : vec3(0.262, 0.350, 0.172), dry = planet == 3 ? vec3(0.361, 0.408, 0.290) : vec3(0.462, 0.442, 0.262);
    vec3 g = mix(grass, dry, smoothstep(0.34, 0.68, n + 0.10 * (0.5 - cut)));
    g = mix(g, grass * 0.80, 0.55 * smoothstep(0.55, 0.85, cut));                 // greener where the water runs
    // Farms on level ground, inland and not too close to the pads.
    float level = (1.0 - smoothstep(0.02, 0.075, length((wide * 255.0 - 128.0) / 127.0))) * (1.0 - smoothstep(30.0, 42.0, y)) * (1.0 - smoothstep(0.10, 0.45, wood));
    if (level > 0.02)
    {
        // A field is there as a whole or not at all, so that they end at a hedge.
        vec2 q, m = fieldOf(p, q);
        bool there = m.x - (73.5 + 40.0 * sin(m.y * 0.0021)) < -95.0 && length(m) > 200.0 && length(m - vec2(-195.0, -740.0)) > 250.0 &&
                     noise(m / 520.0 + 3.0) * 0.62 + noise(m / 170.0 + 9.0) * 0.38 > 0.482;
        if (there) g = mix(g, farmland(planet, p, q, px).rgb, smoothstep(0.35, 0.60, level));
    }
    // The floor of the woods, and crowns from far away.
    vec3 leaf = planet == 3 ? vec3(0.090, 0.200, 0.205) : vec3(0.128, 0.190, 0.092);
    g = mix(g, leaf * (0.82 + 0.40 * b), smoothstep(0.15, 0.75, wood + 0.35 * (c - 0.5)));
    // Rock where it is steep, in layers; rubble higher up; snow, longest in the gullies.
    float s = y * 0.33 + 3.0 * a + 0.02 * p.x, band = noise(vec2(s, 2.0)) * 0.6 + noise(vec2(s * 3.1, 7.0)) * 0.4;
    vec3 rock = mix(vec3(0.300, 0.285, 0.265), vec3(0.500, 0.475, 0.435), smoothstep(0.2, 0.8, band)) * (0.84 + 0.32 * c);
    // A whole slope of it, not every narrow gully: those keep their grass and trees, most of all in the woods.
    vec2 lean = (wide * 255.0 - 128.0) / 127.0;
    float stands = sqrt(max(1.0 - dot(lean, lean), 0.0)), broad = mix(0.45, 0.70, smoothstep(0.3, 2.0, px));
    float steep = 1.0 - mix(ny, stands, broad) + 0.10 * (c - 0.5) - 0.12 * (1.0 - smoothstep(35.0, 95.0, y)) - 0.10 * wood;
    g = mix(g, rock, smoothstep(0.13, 0.28, steep));
    g = mix(g, vec3(0.420, 0.405, 0.375) * (0.82 + 0.36 * c), smoothstep(84.0, 150.0, y + 24.0 * (b - 0.5)));
    // Snow fills the small creases and only slides off the big walls.
    float snow = smoothstep(0.0, 26.0, y - 146.0 - 46.0 * (b - 0.5) + 44.0 * (cut - 0.5)) * smoothstep(0.50, 0.72, mix(ny, stands, max(broad, 0.55)) + 0.14 * (cut - 0.5));
    return mix(g, vec3(0.920, 0.940, 0.965), snow);
}

// Tree tops seen from above: brightness and the way they bulge. px as above.
vec3 crowns(vec2 p)
{
    vec2 q = p / 2.3, i = floor(q), f = fract(q);
    float best = 9.0, id = 0.0;
    vec2 way = vec2(0.0);
    for (int a = -1; a <= 1; a++)
        for (int b = -1; b <= 1; b++)
        {
            vec2 o = vec2(a, b), d = f - o - 0.15 - 0.7 * vec2(hash(i + o + 3.0), hash(i + o + 8.0));
            float l = dot(d, d) * (0.8 + 0.6 * hash(i + o + 21.0));
            if (l < best) { best = l; way = d; id = hash(i + o + 13.0); }
        }
    return vec3((1.25 - 1.1 * best) * (0.72 + 0.56 * id), way);
}
)GLSL"
// Which places have a cloud: the same answer for the real layer (cloud_shaders.cpp) and for the
// one painted on the planet seen from high up (SKY_FS), so that one can turn into the other.
// The small clouds stand around the launch site, further out there are only the big weather
// systems of the painted planet. From low down there are small ones everywhere.
#define CLOUD_MAP_GLSL R"GLSL(
uniform sampler3D shapeTex;
uniform sampler2D mapTex;
uniform float cover;         // share of the sky with clouds; above 1 = no gaps left
uniform float drift;         // how far the wind has carried them
uniform float lowDown;       // 1 = the camera is low

float cloudHere(vec2 w) { return max(1.0 - smoothstep(9000.0, 21000.0, length(w)), lowDown); }

// w = real place. x = how much of a cloud, y = how high it reaches.
vec2 cloudMap(vec2 w, float lod)
{
    float away = dot(w, w), much = cover;
    if (away > 4.0e6)        // more here, less there, so that the pattern does not repeat
    {
        float wide = textureLod(mapTex, w / 31000.0 + 0.37, max(lod - 2.6, 0.0)).g - 0.5;
        much += (cover < 0.9 ? 0.5 : 0.0) * wide * smoothstep(2000.0, 7000.0, sqrt(away)) - 1.2 * (1.0 - cloudHere(w));
    }
    vec2 m = textureLod(mapTex, (w - vec2(drift, 0.0)) / 5200.0, lod).rg;
    return vec2(clamp((m.r - 1.0 + much) / 0.34, 0.0, 1.0), m.g);
}
)GLSL"

extern const char *WORLD_VS;     // solid geometry: terrain, scenery, vehicles
extern const char *WORLD_FS;
extern const char *DEPTH_FS;     // shadow map pass
extern const char *EARLY_FS;     // distance of the solid ground, before the colours
extern const char *WATER_FS;     // the sea

extern const char *SKY_FS;       // atmosphere, sun, stars and the planet below
extern const char *SPRITE_VS;    // smoke / glows
extern const char *SMOKE_FS;
extern const char *GLOW_FS;
extern const char *PLUME_FS;     // engine exhaust
extern const char *HOLO_FS;      // the ghost of the best run
extern const char *PLASMA_FS;    // re-entry sheath

extern const char *CLOUD_SHADOW_FS;  // cloud_shaders.cpp
extern const char *CLOUD_FS;
extern const char *CLOUD_MIX_FS;

extern const char *AO_FS;
extern const char *AO_BLUR_FS;
extern const char *BLOOM_DOWN_FS;
extern const char *BLOOM_UP_FS;
extern const char *METER_FS;     // one pixel: the brightness of the picture
extern const char *LENS_FS;      // light shafts, ghosts and streaks, at half the size
extern const char *COMPOSITE_FS; // heat haze, bloom, tone curve, vignette
extern const char *FXAA_FS;
extern const char *UPSCALE_FS;   // upscale_shaders.cpp
extern const char *SHARPEN_FS;

extern const char *BODY_FS;      // a whole world seen from space
extern const char *MAP_FS;       // the whole planet, for the orbit map
