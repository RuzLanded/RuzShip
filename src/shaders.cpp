// GLSL sources used by renderer.cpp.
//
// Colour convention: the scene buffer holds display-encoded (gamma) colour as
// 16-bit floats and may go far above 1.0. Solid surfaces are lit in linear space
// and encoded on output; flames simply add up past 1.0 and feed the bloom.

#include "shaders.h"

// ---------------------------------------------------------------------------
// Solid geometry
// ---------------------------------------------------------------------------
// Where people live, seen at night. px = size of a pixel on the ground: whatever is
// smaller is averaged, so nothing flickers. Needs hash() and noise().
#define CITY_GLSL R"GLSL(
vec3 cityLights(vec2 p, float px)
{
    float dens = 0.0;
    // Big cities, at most one per 90 km, and small towns in between.
    for (int l = 0; l < 2; l++)
    {
        float cell = (l == 0) ? 7600.0 : 1500.0;
        vec2 g = p / cell - 0.5, b = floor(g);
        for (int i = 0; i < 4; i++)
        {
            vec2 c = b + vec2(i & 1, i >> 1);
            float h = hash(c + float(l) * 37.0 + 11.0);
            if (h > (l == 0 ? 0.70 : 0.55)) continue;
            vec2 at = (c + 0.25 + 0.5 * vec2(hash(c + 3.1), hash(c + 7.7))) * cell;
            float r = (l == 0) ? mix(700.0, 2300.0, hash(c + 5.0)) : mix(90.0, 330.0, hash(c + 5.0));
            float d = length(p - at) / r * (0.65 + 0.8 * noise(p / (r * 0.45) + h * 40.0));
            dens += exp(-d * d * 2.4) * (l == 0 ? 1.0 : 0.75);
        }
    }
    dens *= smoothstep(1150.0, 2000.0, length(p));           // the launch site is out in the country
    // The town next door: drawn street by street close up, from here on only once it is small.
    vec2 home = p - vec2(-195.0, -740.0);
    dens += 1.1 * exp(-dot(home, home) / 34000.0) * smoothstep(3.0, 9.0, px);
    // Two cities that can always be seen on the way up.
    vec2 c1 = p - vec2(-1500.0, -5600.0), c2 = p - vec2(-5400.0, -2300.0);
    float ragged = 0.55 + 0.9 * noise(p / 420.0 + 5.0);
    dens += exp(-dot(c1, c1) / 1.3e6 * ragged * ragged * 1.6) + 0.8 * exp(-dot(c2, c2) / 6.5e5 * ragged * ragged * 1.6);

    // Highways from one to the next.
    float w = max(0.0022, px / 3900.0);
    float road = smoothstep(w, 0.0, abs(noise(p / 3900.0 + 17.0) - 0.5)) + smoothstep(w, 0.0, abs(noise(p / 5600.0 + 41.0) - 0.5));
    road *= 0.0022 / w * (0.35 + 0.65 * noise(p / 60.0));

    // Streets: a turned grid, brighter where they cross, then blocks and districts.
    float turn = floor(noise(p / 5200.0) * 6.0) * 0.5;
    vec2 q = mat2(cos(turn), sin(turn), -sin(turn), cos(turn)) * p;
    float street = 0.22;
    if (px < 9.0 && dens > 0.004)
    {
        // Rows of lamps: some avenues are bright, others hardly lit; side streets and houses in between.
        vec2 n = (0.5 - abs(fract(q / 34.0) - 0.5)) * 34.0, id = floor(q / 34.0 + 0.5), b = floor(q / 34.0);
        float R = 0.85 + 0.8 * px, thin = 0.85 / R, dots = 1.0 - smoothstep(0.6, 2.2, px);
        vec2 way = exp(-n * n / (R * R)) * thin * (0.25 + 1.5 * vec2(hash(vec2(id.x, 3.0)), hash(vec2(id.y, 8.0))));
        way *= mix(vec2(1.0), 2.6 * smoothstep(0.30, 0.0, abs(fract(q.yx / 3.4) - 0.5)), dots);
        float across = hash(b + 2.0) < 0.5 ? q.x : q.y, along = q.x + q.y - across;
        float m = (0.5 - abs(fract(across / 8.5) - 0.5)) * 8.5, r = 0.55 + 0.7 * px;
        float side = exp(-m * m / (r * r)) * 0.55 / r * (0.2 + hash(b + 9.0)) * mix(1.0, 2.4 * smoothstep(0.32, 0.0, abs(fract(along / 2.6) - 0.5)), dots);
        vec2 h = floor(q / 1.7);
        float house = step(0.86, hash(h + 4.0)) * hash(h + 6.0) * smoothstep(0.8, 0.2, length(fract(q / 1.7) - 0.5) * 2.0);
        street = mix(1.3 * (way.x + way.y) + 0.8 * side + mix(0.9 * house, 0.05, smoothstep(0.5, 1.7, px)), 0.22, smoothstep(2.0, 9.0, px));
    }
    float block = mix(hash(floor(q / 34.0)), 0.5, smoothstep(5.0, 18.0, px)) * 0.6 + mix(noise(q / 150.0), 0.5, smoothstep(40.0, 150.0, px)) * 0.8;
    float lit = dens * street * (0.35 + 1.3 * block * block) * 4.2 + road * 0.8;
    vec3 tint = mix(vec3(1.0, 0.58, 0.24), vec3(1.0, 0.86, 0.66), noise(q / 210.0) * 0.8);
    return tint * lit / (1.0 + 0.45 * lit);
}
)GLSL"

// The ground of the Moon as slopes: craters of every size over rolling hills. px = size of a
// pixel on the ground, small = the finest craters asked for. Needs hash().
#define LUNAR_GLSL R"GLSL(
vec3 noised(vec2 p)          // value, and which way it rises
{
    vec2 i = floor(p), f = fract(p), u = f * f * (3.0 - 2.0 * f), du = 6.0 * f * (1.0 - f);
    float a = hash(i), b = hash(i + vec2(1, 0)), c = hash(i + vec2(0, 1)), d = hash(i + vec2(1, 1));
    return vec3(mix(mix(a, b, u.x), mix(c, d, u.x), u.y), du * (vec2(b - a, c - a) + (a - b - c + d) * u.yx));
}
vec2 pit(vec2 q, float px)   // at most one crater in a cell
{
    vec2 c = floor(q), f = fract(q) - 0.5;
    if (hash(c + 21.0) < 0.42) return vec2(0.0);
    float big = hash(c + 4.0), r = 0.055 + 0.17 * big * big;
    vec2 d = f - (vec2(hash(c), hash(c + 9.0)) - 0.5) * 0.42;
    float k = length(d) / r;
    if (k > 2.4) return vec2(0.0);
    float s = mix(k * k, -0.55 * exp(-(k - 1.0) * 3.0), smoothstep(0.86, 1.10, k));
    return d / max(k * r, 1e-5) * s * (0.55 + 0.45 * hash(c + 33.0)) * (1.0 - smoothstep(1.9, 2.4, k)) * (1.0 - smoothstep(0.25, 0.9, px / r));
}
vec2 lunarSlope(vec2 p, float px, float cell, float small, float rough)
{
    vec2 g = vec2(0.0);
    mat2 m = mat2(1.0);
    for (int i = 0; i < 11 && cell >= small && px < cell * 0.22; i++, cell *= 0.41)
    {
        m = m * mat2(0.8, 0.6, -0.6, 0.8);
        vec2 q = m * p;
        g += pit(q / cell + float(i) * 7.0, px / cell) * m * 0.62;
        g += noised(q / (cell * 0.40) + float(i) * 3.0).yz * m * rough * (1.0 - smoothstep(0.15, 0.6, px / (cell * 0.40)));
    }
    return g;
}
)GLSL"

const char *WORLD_VS = R"GLSL(
#version 330
in vec3 vertexPosition;
in vec3 vertexNormal;
in vec4 vertexColor;
layout(location = 10) in vec4 oneAt;     // one of many (nature.cpp): place and size,
layout(location = 11) in vec4 oneLook;   // turn, tone, rank among its neighbours
uniform float many;          // 1 = that
uniform vec4 manyEye;        // real place of the camera, how far they reach
uniform vec2 breeze;         // time, strength of the wind
uniform mat4 mvp;
uniform mat4 matModel;
uniform vec3 bend;           // the ground curves away from here (x, z), by this much
out vec3 vPos;
out vec3 vNrm;
out vec3 vLocal;
out vec3 vLN;
out vec4 vCol;
invariant gl_Position;       // the same place in every pass, to the last bit: see EARLY_FS
void main()
{
    vec3 at = vertexPosition, nrm = vertexNormal;
    vCol = vertexColor;
    if (many > 0.5)
    {
        float d = distance(oneAt.xyz, manyEye.xyz), t = clamp((d / manyEye.w - 0.72) / 0.28, 0.0, 1.0);
        float share = pow(min(180.0 / max(d, 1.0), 1.0), 1.1) * (1.0 - t * t * (3.0 - 2.0 * t));       // Share() in nature.cpp
        float size = oneAt.w * smoothstep(share, share * 0.90 - 0.005, oneLook.z) * mix(1.30, 1.0, share);
        float a = oneLook.x * 6.2832, c = cos(a), s = sin(a), up = max(at.y, 0.0);
        at = vec3(c * at.x - s * at.z, at.y, s * at.x + c * at.z) * size;
        nrm = vec3(c * nrm.x - s * nrm.z, nrm.y, s * nrm.x + c * nrm.z);
        float gust = sin(breeze.x * 1.3 + oneAt.x * 0.09 + oneAt.z * 0.05) * 0.6 + sin(breeze.x * 3.1 + oneLook.x * 40.0) * 0.4;
        at.x += (0.35 + 0.65 * gust) * breeze.y * up * up * size;
        at += oneAt.xyz;
        vCol.rgb *= vec3(0.74, 0.74, 0.80) + vec3(0.62, 0.50, 0.30) * oneLook.y;
    }
    vLN = nrm;
    vPos = (matModel * vec4(at, 1.0)).xyz;
    vec2 off = vPos.xz - bend.xy;
    float drop = dot(off, off) * bend.z;
    vPos.y -= drop;
    vNrm = mat3(matModel) * nrm;
    vLocal = at;
    gl_Position = mvp * vec4(at - vec3(0.0, drop, 0.0), 1.0);
}
)GLSL";

const char *DEPTH_FS = R"GLSL(
#version 330
out vec4 finalColor;
void main() { finalColor = vec4(1.0); }
)GLSL";

// Only the distance of what is solid for certain, before anything is coloured in. The ground gets
// see-through far out (the end of WORLD_FS): there the sky has to be behind it.
const char *EARLY_FS = R"GLSL(
#version 330
in vec3 vPos;
uniform float most;
out vec4 finalColor;
void main()
{
    if (dot(vPos.xz, vPos.xz) > most * most) discard;
    finalColor = vec4(1.0);
}
)GLSL";

const char *WORLD_FS = R"GLSL(
#version 330
uniform float dice;           // a different pattern of noise every frame, when frames are put together
uniform float sea;           // 1 = this world has a coast (same line as Coast() in config.h)
float coastX(float z) { return 78.0 + 9.0 * sin(z * 0.021) + 5.0 * sin(z * 0.057 + 2.0) - 4.5 + 40.0 * sin(z * 0.0021); }
in vec3 vPos;
in vec3 vNrm;
in vec3 vLocal;
in vec3 vLN;
in vec4 vCol;
uniform vec4 colDiffuse;
uniform float many;          // 1 = trees, grass or stones, drawn by the thousand
uniform float frost;         // ice on full tanks
uniform float scorch;        // marks of a re-entry
uniform float burn;          // glow of a running engine
uniform vec3 tank;           // bottom and top of the tanks, dome between them
uniform int livery;          // paint job on the bare steel (progress.h)
uniform float tall;          // height of the whole vehicle
uniform float shaded;        // 1 = the alpha channel of the corners is how much sky they see
uniform float modelled;      // 1 = welds and dents are in the mesh, 2 = nothing is to be painted on at all
uniform vec2 cut;            // nothing of a vehicle below and above these heights
uniform float fill;          // soft light from behind the camera, where no air scatters any

uniform int kind;            // 0 scenery, 1 vehicle, 2 terrain
uniform vec3 camPos;
uniform float originY;       // floating origin: real height = vPos.y + originY
uniform float fade;          // whole-layer opacity (scenery fades out from high up)

uniform vec3 sunDir;
uniform vec3 sunCol;
uniform vec3 ambUp;
uniform vec3 ambDown;
uniform vec3 envHorizon;     // what polished steel reflects
uniform vec3 envZenith;
uniform vec3 envGround;
uniform vec4 lightPos[4];    // xyz, w = reach
uniform vec3 lightCol[4];
uniform vec3 fogCol;
uniform float fogK;
uniform float lampGlow;      // brightness of lamps (higher at night)
uniform float bare;          // 1 = there is no launch site around here
uniform float rain;          // how wet it has made everything
uniform float soak;          // and the water deluge the pad
uniform vec2 gale;           // dust in the wind on Mars, seconds
uniform float soft;          // 1 = shadows get softer with the distance
float wet;                   // both, here

uniform mat4 lightVP;
uniform sampler2D shadowMap;
uniform float shadowOn;
uniform mat4 farVP;
uniform sampler2D farShadow;
uniform float farOn;

uniform float spec;
uniform float shine;
uniform float metal;
uniform float heat;          // re-entry glow
uniform float tiles;         // heat-shield tile pattern
uniform float soot;
uniform float wear;          // scorch marks of earlier flights
uniform float sootH;
uniform float unitScale;     // model units -> world units
uniform vec4 blasts[4];      // burnt ground: x, z, radius, strength
uniform float embers;        // how much of it still glows
uniform float moon;          // 1 = the landing site on the Moon
uniform float clipY;         // nothing below this is drawn (the mirror picture)
uniform sampler2D mirrorTex; // what the flat ground mirrors, upside down
uniform float mirrorOn;      // 1 = there is one, for this height
uniform float mirrorY;
uniform vec2 sceneSize;

out vec4 finalColor;

float hash(vec2 p)
{
    vec3 q = fract(vec3(p.xyx) * 0.1031);
    q += dot(q, q.yzx + 33.33);
    return fract((q.x + q.y) * q.z);
}
uniform sampler2D hashTex;    // hash() of a whole number and its three neighbours: one look instead of four sums
float noise(vec2 p)
{
    vec2 i = floor(p), f = p - i;
    f = f * f * (3.0 - 2.0 * f);
    vec4 h = texelFetch(hashTex, ivec2(i) & 255, 0);
    vec2 m = mix(h.xy, h.zw, f.y);
    return mix(m.x, m.y, f.x);
}

uniform sampler2D reliefTex; // the ground in detail (relief.h)
uniform float reliefHalf;    // half its size, 0 = none
uniform int biome;           // which world

)GLSL" CITY_GLSL LUNAR_GLSL GROUND_GLSL HAZE_GLSL R"GLSL(
uniform sampler2D mirrorMap; // where the clouds stand (r), for what steel mirrors
uniform vec3 mirrorSky;      // share of the sky with clouds, how far they have drifted, 1 = there are any
vec3 environment(vec3 d)
{
    vec3 up = mix(envHorizon, envZenith, pow(max(d.y, 0.0), 0.5));
    vec2 flat_ = d.xz / (abs(d.y) + 0.35);
    if (mirrorSky.z > 0.01)
    {
        // The real clouds, roughly where they are: bright towards the sun, grey underneath.
        vec2 over = d.xz / (max(d.y, 0.0) + 0.09) * 400.0 + camPos.xz - vec2(mirrorSky.y, 0.0);
        float m = textureLod(mirrorMap, over / 5200.0, 1.5 + 2.0 * (1.0 - max(d.y, 0.0))).r, c = smoothstep(0.0, 0.30, m - 1.0 + mirrorSky.x) * smoothstep(0.0, 0.08, d.y) * mirrorSky.z;
        vec3 white = (ambUp * 0.75 + sunCol * (0.14 + 0.22 * max(dot(d, sunDir), 0.0))) * (0.80 + 0.35 * noise(over / 90.0));
        up = mix(up, white, 0.85 * c);
    }
    else up *= 0.78 + 0.55 * noise(flat_ * 2.3 + 4.0);          // uneven, so polished steel does not look like plastic
    // Sea on one side, land with its hills on the other.
    vec3 low = envGround * (0.80 + 0.40 * noise(flat_ * 3.0));
    float hill = 0.0;
    if (sea > 0.5 && bare < 0.5)
    {
        low = mix(low, mix(envZenith, envHorizon, 0.4) * vec3(0.30, 0.42, 0.50), smoothstep(-0.05, 0.25, d.x / max(length(d.xz), 0.01) + d.y * 0.3));
        hill = 0.055 * noise(vec2(atan(d.z, d.x) * 5.0, 3.0)) * smoothstep(0.1, -0.3, d.x);
    }
    return mix(low, up, smoothstep(-0.06 + hill, 0.04 + hill, d.y));
}

// Distance to the edge of a hexagonal cell (0 = seam) and an id per cell.
vec3 hexCell(vec2 p)
{
    const vec2 s = vec2(1.0, 1.7320508);
    vec4 c = floor(vec4(p, p - vec2(0.5, 1.0)) / s.xyxy) + 0.5;
    vec4 h = vec4(p - c.xy * s, p - (c.zw + 0.5) * s);
    bool first = dot(h.xy, h.xy) < dot(h.zw, h.zw);
    vec2 q = abs(first ? h.xy : h.zw);
    return vec3(0.5 - max(dot(q, s * 0.5), q.x), first ? c.xy : c.zw + 0.5);
}

uniform sampler2D cloudShade; // sunlight that gets through the clouds
uniform vec4 shadeArea;
uniform float shadeDepth;
float cloudLight(vec3 p)     // p = real position
{
    if (shadeDepth <= 0.0) return 1.0;
    vec2 uv = (p.xz + sunDir.xz / max(sunDir.y, 0.12) * max(320.0 - p.y, 0.0) - shadeArea.xy) / shadeArea.z * 0.5 + 0.5;
    vec2 e = abs(uv - 0.5);
    float s = mix(textureLod(cloudShade, uv, 0.0).r, 1.0, max(smoothstep(0.40, 0.5, max(e.x, e.y)), clamp((p.y - 320.0) / 260.0, 0.0, 1.0)));
    return mix(1.0, s, shadeDepth);
}

// Share of a pixel covered by a line of half width w, d away; px = size of the pixel.
float stroke(float d, float w, float px) { return clamp((w - d) / px + 0.5, 0.0, 1.0) * min(1.0, 2.0 * w / px); }

// The paint jobs. ang = around the hull, y = up from the engines, u = the same from 0 to 1.
vec3 paint(float ang, float y, float px)
{
    float u = y / tall, x = ang * 1.07, soft = max(px, 0.004);
    vec3 white = vec3(0.80, 0.81, 0.82), black = vec3(0.012, 0.013, 0.016);
    if (livery == 1) return white;
    if (livery == 2) return mix(black, vec3(0.75, 0.24, 0.03), stroke(abs(u - 0.80) * tall, 0.05, soft));
    if (livery == 3)        // racing red, two white stripes from top to bottom
    {
        float side = abs(mod(ang, 3.14159) - 1.5708) * 1.07;
        return mix(vec3(0.50, 0.012, 0.016), white, stroke(abs(side - 0.20), 0.105, soft));
    }
    if (livery == 4)        // night sky: it gets darker towards the top, with stars
    {
        vec3 c = mix(vec3(0.02, 0.13, 0.46), vec3(0.006, 0.012, 0.055), smoothstep(0.15, 0.85, u + 0.10 * sin(x * 1.9)));
        vec2 g = vec2(x, y) * 4.2, id = floor(g), f = fract(g) - 0.5;
        vec2 at = vec2(hash(id + 3.0), hash(id + 8.0)) * 0.6 - 0.3;
        float big = hash(id + 21.0), r = mix(0.02, 0.10, big * big);
        return c + vec3(0.75, 0.82, 0.95) * step(0.45, hash(id + 13.0)) * smoothstep(r + soft * 4.2, r * 0.4, length(f - at)) * smoothstep(0.10, 0.45, u);
    }
    if (livery == 5)        // the foam of an old tank: rough and rusty orange
        return vec3(0.52, 0.17, 0.035) * (0.78 + 0.30 * noise(vec2(x * 2.0, y * 0.9)) + 0.22 * noise(vec2(x * 11.0, y * 11.0)));
    if (livery == 6)        // like the rockets that went to the Moon: white, with black quarters low down and near the top
    {
        float quarter = sin(ang * 2.0) * 0.535, edge = clamp(quarter / soft * 0.5 + 0.5, 0.0, 1.0);
        float band = max(clamp((0.215 - u) * tall / soft + 0.5, 0.0, 1.0), clamp((0.060 - abs(u - 0.82)) * tall / soft + 0.5, 0.0, 1.0));
        float upper = clamp((u - 0.5) * 100.0, 0.0, 1.0);
        vec3 c = mix(white, black, band * mix(edge, 1.0 - edge, upper));
        return mix(c, vec3(0.55, 0.02, 0.03), stroke(abs(u - 0.62) * tall, 0.035, soft));
    }
    if (livery == 7)        // black and yellow around both ends
    {
        float s = fract((x + y) / 1.12), d = (0.25 - abs(s - 0.5)) * 1.12 * 0.7071;
        vec3 stripes = mix(black, vec3(0.86, 0.50, 0.012), clamp(d / soft + 0.5, 0.0, 1.0));
        float zone = max(clamp((0.13 - u) * tall / soft + 0.5, 0.0, 1.0), clamp((0.055 - abs(u - 0.80)) * tall / soft + 0.5, 0.0, 1.0));
        return mix(vec3(0.86, 0.50, 0.012), stripes, zone);
    }
    if (livery == 8)        // evening: violet, pink, orange
    {
        float w = u + 0.035 * sin(x * 1.87 + u * 9.0);
        vec3 c = mix(vec3(0.95, 0.40, 0.05), vec3(0.72, 0.06, 0.22), smoothstep(0.05, 0.45, w));
        return mix(c, vec3(0.055, 0.02, 0.22), smoothstep(0.45, 0.95, w));
    }
    if (livery == 10)       // half a year of red dust: thick at the bottom, streaks further up
    {
        float n = noise(vec2(x * 2.4, y * 0.55)) * 0.6 + noise(vec2(x * 9.0, y * 2.6)) * 0.4, k = smoothstep(0.0, 1.0, 1.15 - 1.25 * u + 0.9 * (n - 0.5));
        return mix(vec3(0.62, 0.52, 0.45), vec3(0.42, 0.135, 0.05), clamp(k, 0.0, 1.0)) * (0.82 + 0.3 * noise(vec2(x * 21.0, y * 21.0)));
    }
    if (livery == 11)       // axolotl: pink, paler towards the bottom, with freckles
    {
        vec3 c = mix(vec3(0.90, 0.60, 0.62), vec3(0.86, 0.30, 0.42), smoothstep(0.05, 0.9, u));
        vec2 g = vec2(x, y) * 1.7, id = floor(g), f = fract(g) - 0.5;
        vec2 at = vec2(hash(id + 3.0), hash(id + 8.0)) * 0.5 - 0.25;
        float r = mix(0.05, 0.17, hash(id + 21.0));
        return mix(c, vec3(0.62, 0.10, 0.24), step(0.35, hash(id + 13.0)) * smoothstep(r + soft * 1.7, r - soft * 1.7, length(f - at)));
    }
    return vec3(0.92, 0.56, 0.16);      // gold
}

float ground(vec2 p) { return noise(p * 1.7) * 0.55 + noise(p * 5.3 + 3.0) * 0.30 + noise(p * 13.0 + 9.0) * 0.15; }

// The whole site, for what the sharp map around the pad does not cover.
float siteShadow(vec3 p, vec3 n)
{
    if (farOn < 0.5) return 1.0;
    vec4 f = farVP * vec4(p + vec3(0.0, originY, 0.0) + n * 0.13, 1.0);
    vec3 t = f.xyz / f.w * 0.5 + 0.5;
    vec2 e = abs(t.xy - 0.5);
    float edge = smoothstep(0.50, 0.46, max(e.x, e.y));
    if (edge <= 0.0 || t.z >= 1.0) return 1.0;
    vec2 texel = 1.0 / vec2(textureSize(farShadow, 0));
    float a = (hash(gl_FragCoord.xy + 17.0) + dice) * 6.2832, lit = 0.0;
    for (int i = 0; i < 6; i++)
    {
        float r = sqrt((float(i) + 0.5) / 6.0), c = a + float(i) * 2.39996;
        lit += (texture(farShadow, t.xy + vec2(cos(c), sin(c)) * r * 1.7 * texel).r > t.z - 0.0007) ? 1.0 : 0.0;
    }
    return mix(1.0, lit / 6.0, edge);
}

// g = the flat normal, without bumps.
float shadowAt(vec3 p, vec3 n, vec3 g)
{
    if (shadowOn < 0.5) return siteShadow(p, n);
    vec4 q = lightVP * vec4(p + n * 0.05, 1.0);
    vec3 s = q.xyz / q.w * 0.5 + 0.5;
    vec2 e = abs(s.xy - 0.5);
    float edge = s.z > 1.0 ? 0.0 : smoothstep(0.50, 0.44, max(e.x, e.y));
    float wide = edge < 1.0 ? siteShadow(p, n) : 1.0;       // only one of the two is needed almost everywhere
    if (edge <= 0.0) return wide;

    vec2 texel = 1.0 / vec2(textureSize(shadowMap, 0));
    float a = (hash(gl_FragCoord.xy) + dice) * 6.2832;
    mat2 rot = mat2(cos(a), sin(a), -sin(a), cos(a));
    float lit = 0.0, soft_ = 1.6;
    int looks = 8;
    // How the surface itself runs through the map, so that a wide look around does not find the surface as its own shade.
    vec3 rx = vec3(lightVP[0].x, lightVP[1].x, lightVP[2].x), ry = vec3(lightVP[0].y, lightVP[1].y, lightVP[2].y), rz = vec3(lightVP[0].z, lightVP[1].z, lightVP[2].z);
    float deep = length(rz), facing = dot(g, rz) / deep, wideWorld = 1.0 / length(rx);
    vec2 slope = abs(facing) < 0.06 ? vec2(0.0) : -vec2(dot(g, rx), dot(g, ry)) * wideWorld * wideWorld * deep / facing;
    if (soft > 0.5 && abs(facing) >= 0.06)
    {
        // The sun is half a degree wide: the further away the thing that stands in front of it, the softer the edge.
        float found = 0.0, front = 0.0;
        for (int i = 0; i < 6; i++)
        {
            float r = sqrt((float(i) + 0.5) / 6.0) * 13.0, t = float(i) * 2.39996 + 1.0;
            vec2 o = rot * vec2(cos(t), sin(t)) * r * texel;
            float d = textureLod(shadowMap, s.xy + o, 0.0).r, here = s.z + dot(slope, o) - 0.0010;
            if (d < here) { found += 1.0; front += here - d; }
        }
        if (found < 0.5 || found > 5.5) looks = 4;            // all light or all shade
        if (found > 0.0) soft_ = clamp(front / found * 2.0 / deep * 0.0047 / (wideWorld * 2.0 * texel.x), 1.2, 13.0);
    }
    for (int i = 0; i < looks; i++)
    {
        float r = sqrt((float(i) + 0.5) / float(looks)), t = float(i) * 2.39996;
        vec2 o = rot * vec2(cos(t), sin(t)) * r * soft_ * texel;
        lit += (texture(shadowMap, s.xy + o).r > s.z + dot(slope, o) - 0.0005) ? 1.0 : 0.0;
    }
    return mix(wide, lit / float(looks), edge);
}
// ---- the launch site (see site.cpp) ----
uniform sampler2D siteMap;    // distance to the edge of slabs, asphalt, gravel, grime
uniform sampler2D siteLight;  // light of the lamps on the ground
vec2 siteUV(vec2 p) { return (p - vec2(-112.0, -150.0)) / 208.0; }

float gridLine(float x, float period, float w, float px) { return stroke((0.5 - abs(fract(x / period) - 0.5)) * period, w, px); }

// What scenery is made of (geo::Skin).
void skinned(int skin, vec3 p, vec3 V, float dark, inout vec3 N, inout vec3 albedo, inout float sp, inout float gloss,
             inout float mtl, inout float mirror, inout vec3 emit, inout vec3 inner)
{
    bool wall = abs(N.y) < 0.6;
    vec3 T = wall ? normalize(vec3(N.z, 0.0, -N.x)) : vec3(1.0, 0.0, 0.0);
    vec2 u = wall ? vec2(dot(p, T), p.y + 2.84) : p.xz;
    float px = max(length(camPos - vPos) * 0.0013 / max(abs(dot(N, V)), 0.25), 1e-4);
    float far_ = clamp(1.0 - px * 6.0, 0.0, 1.0);
    if (skin == 1)          // ribbed metal cladding
    {
        float k = 1.0 - smoothstep(0.04, 0.13, px);
        float a = u.x * 6.2832 / 0.22;
        if (wall) N = normalize(N + T * clamp(sin(a) * 2.2, -1.0, 1.0) * 0.42 * k);
        albedo *= 1.0 - 0.10 * k * smoothstep(0.55, 1.0, cos(a));
        vec2 id = floor(u / vec2(3.3, 2.64));
        float seam = max(gridLine(u.y, 2.64, 0.022, px), gridLine(u.x, 3.3, 0.014, px));
        albedo *= (0.965 + 0.07 * hash(id + 3.0)) * (1.0 - 0.42 * seam);
        float streak = noise(vec2(u.x * 2.7, u.y * 0.16)) * 0.6 + noise(vec2(u.x * 9.0, u.y * 0.35)) * 0.4;
        albedo *= 1.0 - 0.20 * smoothstep(0.45, 0.95, streak) * float(wall);
        albedo = mix(albedo, albedo * vec3(0.72, 0.64, 0.54), 0.55 * smoothstep(1.7, 0.1, u.y + streak) * float(wall));
        sp = 0.24; gloss = 26.0; mirror = 0.03;
    }
    else if (skin == 2)     // curtain wall
    {
        vec2 cell = floor(u / vec2(0.92, 1.04));
        float frame = max(gridLine(u.x, 0.92, 0.035, px), gridLine(u.y, 1.04, 0.045, px));
        float id = hash(cell + 11.0), id2 = hash(cell * 1.3 + 5.0);
        N = normalize(N + (vec3(id, id2, hash(cell + 31.0)) - 0.5) * 0.022);
        vec3 pane = vec3(0.010, 0.020, 0.028) + 0.014 * step(0.7, id2);
        float blind = smoothstep(id * 0.9 - 0.02, id * 0.9 + 0.02, fract(u.y / 1.04));
        // Whole rooms are lit, not single panes; far off they blend into a dim band.
        float room = hash(vec2(floor(u.x / 2.76), cell.y) + 17.0), storey = hash(vec2(cell.y, 7.0));
        float on = mix(step(0.45 + 0.35 * storey, room) * (0.45 + 0.55 * id), 0.26, smoothstep(0.10, 0.45, px));
        emit = mix(vec3(1.0, 0.80, 0.52), vec3(0.86, 0.93, 1.0), step(0.6, hash(vec2(cell.y, 2.0)))) * on * (0.40 + 0.60 * blind) * 0.62 * dark * dark * (1.0 - frame);
        albedo = mix(pane, vec3(0.10, 0.105, 0.11), frame);
        mirror = mix(0.34, 0.05, frame); sp = 0.9 * (1.0 - frame); gloss = 180.0;
    }
    else if (skin == 3)     // bare rolled steel
    {
        float ring = floor((p.y + 2.84) / 0.43);
        float k = clamp(1.0 - px * 9.0, 0.0, 1.0);
        albedo *= 1.0 + 0.16 * (hash(vec2(ring, 3.0)) - 0.5) - 0.32 * gridLine(p.y + 2.84, 0.43, 0.010, px);
        vec3 q = p * 2.3;
        N = normalize(N + (vec3(noise(q.yz), noise(q.xz + 7.0), noise(q.xy + 3.0)) - 0.5) * vec3(0.14, 0.08, 0.14) * k);
        mtl = 0.93; sp = 0.9; gloss = 55.0;
    }
    else if (skin == 4)     // painted tank: runs of dirt, a cold belly
    {
        float run_ = noise(vec2((p.x + p.z * 0.7) * 4.0, p.y * 0.5)) * 0.6 + noise(vec2((p.x - p.z) * 11.0, p.y * 1.1)) * 0.4;
        albedo *= 1.0 - 0.17 * smoothstep(0.45, 0.95, run_);
        albedo = mix(albedo, vec3(0.30, 0.17, 0.09), 0.35 * far_ * smoothstep(0.80, 0.92, noise(p.xz * 5.0 + p.y * 7.0)));
        albedo *= 1.0 - 0.18 * smoothstep(0.0, -1.0, N.y);
        sp = 0.45; gloss = 48.0; mirror = 0.045;
    }
    else if (skin == 5)     // shuttered concrete
    {
        float joint = wall ? max(gridLine(u.x, 1.24, 0.010, px), gridLine(u.y, 0.92, 0.010, px)) : max(gridLine(u.x, 3.1, 0.014, px), gridLine(u.y, 3.1, 0.014, px));
        vec2 id = floor(u / (wall ? vec2(1.24, 0.92) : vec2(3.1)));
        float run_ = noise(vec2(u.x * 3.1, u.y * 0.35)) * 0.6 + noise(vec2(u.x * 11.0, u.y * 0.8)) * 0.4;
        albedo *= (0.93 + 0.14 * hash(id)) * (1.0 - 0.38 * joint) * (1.0 - 0.26 * smoothstep(0.42, 0.9, run_) * float(wall));
        albedo *= 0.90 + 0.20 * noise(u * 6.0) * far_ + 0.10 * (1.0 - far_);
        sp = 0.03; gloss = 12.0;
    }
    else if (skin == 6)     // solar panels
    {
        float cellL = max(gridLine(p.x, 0.30, 0.010, px), gridLine(p.z, 0.30, 0.010, px));
        float frame = gridLine(p.x, 1.8, 0.030, px);
        albedo = mix(vec3(0.012, 0.020, 0.058) * (0.8 + 0.4 * hash(floor(p.xz / 0.30))), vec3(0.16, 0.18, 0.22), cellL * 0.5);
        albedo = mix(albedo, vec3(0.52), frame);
        mirror = 0.22 * (1.0 - frame); sp = 0.9; gloss = 120.0;
    }
    else if (skin == 7) { sp = 0.7; gloss = 85.0; mirror = 0.07; }                   // car paint
    else if (skin == 8) { inner = vec3(1.0, 0.92, 0.78) * (0.20 + 0.42 * dark); sp = 0.06; }   // a lit hall
    else if (skin == 9)     // flat roof
    {
        float seam = wall ? 0.0 : gridLine(u.x, 1.7, 0.02, px);
        albedo *= (1.0 - 0.30 * seam) * (0.80 + 0.30 * noise(u * 0.5) + 0.12 * noise(u * 2.7));
        sp = 0.06;
    }
}

// Two rings of floodlights shine on whatever stands on the pads.
vec3 flood(vec3 p, vec3 N, float dark)
{
    vec3 sum = vec3(0.0);
    if (bare > 0.5) return sum;
    for (int k = 0; k < 2; k++)
    {
        vec2 pad = k == 0 ? vec2(0.0) : vec2(-64.0, -24.0);
        vec2 q = p.xz - pad - vec2(0.0, -2.5);
        float reach = (1.0 - smoothstep(5.0, 15.0, length(q))) * (1.0 - smoothstep(26.0, 62.0, p.y));
        if (reach <= 0.0) continue;
        for (int i = 0; i < 4; i++)
        {
            vec3 lamp = vec3(pad.x + (i < 2 ? -20.0 : 18.0), 9.5, pad.y + ((i & 1) == 0 ? 15.0 : -11.0));
            vec3 L = lamp - p;
            sum += reach * vec3(0.92, 0.95, 1.0) * max(dot(N, normalize(L)), 0.0) * 640.0 / (380.0 + dot(L, L));
        }
    }
    return sum * dark;
}

// What an explosion leaves behind: black in the middle, streaks thrown outwards, up the walls as well.
float charred(vec3 p)
{
    float s = 0.0;
    for (int i = 0; i < 4; i++)
    {
        if (blasts[i].w <= 0.0) continue;
        vec2 d = p.xz - blasts[i].xy;
        float r = length(d) / blasts[i].z;
        if (r > 1.7) continue;
        vec2 a = d / max(length(d), 0.01);
        float ray = noise(a * 5.0 + 3.0 + float(i) * 7.0) * 0.55 + noise(a * 15.0 + 1.0) * 0.45;
        float k = 1.0 - smoothstep(0.30, 1.05 + 0.9 * (ray - 0.5), r + 0.30 * (noise(p.xz * 0.45) - 0.5) + 0.14 * (noise(p.xz * 2.3) - 0.5));
        s = max(s, k * blasts[i].w * exp(-max(p.y + 2.84, 0.0) / (blasts[i].z * 0.9)));
    }
    return s;
}

void main()
{
    if (vPos.y < clipY) discard;
    if (kind == 1 && (vLocal.y < cut.x || vLocal.y > cut.y)) discard;
    vec3 V = normalize(camPos - vPos);
    vec3 N = (dot(vNrm, vNrm) > 1e-8) ? normalize(vNrm) : normalize(cross(dFdx(vPos), dFdy(vPos)));
    if (dot(N, V) < 0.0 && kind == 1) N = -N;      // the vehicle shells are double sided

    vec4 base = vCol * vec4(colDiffuse.rgb, 1.0);
    vec3 albedo = pow(base.rgb, vec3(2.2));
    float glow = (kind == 0 && shaded < 0.5) ? 1.0 - vCol.a : 0.0, open = shaded > 0.5 ? vCol.a : 1.0;
    float mtl = metal, sp = spec, gloss = shine;
    vec3 world = vPos + vec3(0.0, originY, 0.0);
    wet = rain;
    if (soak > 0.01 && world.y < -1.5) wet = max(wet, soak * (1.0 - smoothstep(14.0, 27.0, length(world.xz) + 11.0 * (noise(world.xz * 0.16) - 0.5))));
    float dark = clamp((lampGlow - 0.6) / 4.4, 0.0, 1.0);
    float mirror = 0.0, puddle = 0.0;
    vec3 emit = vec3(0.0), inner = vec3(0.0);
    vec2 suv = siteUV(world.xz);
    bool onSite = bare < 0.5 && all(greaterThan(suv, vec2(0.002))) && all(lessThan(suv, vec2(0.998)));
    int skin = 0;
    if (many > 0.5)
    {
        // Leaves and needles, or the grain of a boulder, instead of a smooth skin.
        float near_ = exp(-length(camPos - vPos) * 0.016);
        if (near_ > 0.03)
        {
            vec3 w = world * 6.5;
            float a = noise(w.xz + w.y * 1.7), b = noise(w.zy * 1.9 + w.x * 0.8 + 5.0), c = noise(w.xy * 1.4 + w.z + 9.0);
            albedo *= mix(1.0, 0.34 + 1.30 * (a * 0.40 + b * 0.35 + c * 0.25), near_);
            N = normalize(N + (vec3(a, b, c) - 0.5) * 1.5 * near_);
        }
    }
    if (kind == 0 && shaded > 0.5) emit += albedo * burn;
    if (kind == 0 && shaded < 0.5)
    {
        float code = (1.0 - vCol.a) * 255.0;
        if (code > 0.5 && code < 9.5) { skin = int(code + 0.5); glow = 0.0; }
    }

    if (kind == 2 && moon > 0.5)
    {
        // Powder, trodden by nobody: craters down to the size of a boot, a few stones.
        float dist = length(camPos - vPos), px = max(dist * 0.0011 / max(abs(V.y), 0.10), 0.002);
        vec2 p = vLocal.xz;
        float calm = 0.35 + 0.65 * smoothstep(8.0, 40.0, length(p));
        vec2 g = lunarSlope(p, px, 46.0, 0.30, 0.085) * calm;
        N = normalize(N - vec3(g.x, 0.0, g.y));
        albedo *= 0.80 + 0.26 * noise(p * 0.011) + 0.14 * noise(p * 0.13);
        albedo *= 1.0 + (noise(p * 9.0) - 0.5) * 0.34 * exp(-dist * 0.030);
    }
    else if (kind == 2)
    {
        // Ground: broad patches plus fine grain that fades with distance.
        float dist = length(camPos - vPos);
        if (reliefHalf > 0.0)
        {
            vec2 ruv = world.xz / reliefHalf * 0.5 + 0.5;
            vec4 m = texture(reliefTex, ruv);
            vec2 g = (m.xy * 255.0 - 128.0) / 127.0;
            float px = max(dist * 0.0011 / max(abs(V.y), 0.12), 0.004);
            N = normalize(vec3(g.x, sqrt(max(1.0 - dot(g, g), 0.01)), g.y));
            albedo = pow(groundTone(biome, world.xz, world.y, N.y, textureLod(reliefTex, ruv, 5.0).xy, m.z, m.w, px), vec3(2.2));
            float tops = biome > 1 ? smoothstep(0.35, 0.70, m.z) * (1.0 - smoothstep(0.7, 2.2, px)) : 0.0;
            if (tops > 0.0)
            {
                vec3 t = crowns(world.xz);
                albedo *= mix(1.0, t.x, tops);
                N = normalize(N + vec3(t.y, 0.0, t.z) * 0.9 * tops);
            }
            if (biome == 0)
            {
                vec2 pits = lunarSlope(world.xz, px, 11.0, 0.30, 0.085) * smoothstep(60.0, 150.0, length(world.xz));
                N = normalize(N - vec3(pits.x, 0.0, pits.y));
            }
        }
        float big = noise(world.xz * 0.021) * 0.6 + noise(world.xz * 0.077) * 0.4;
        float fine = noise(world.xz * 0.9) * 0.6 + noise(world.xz * 3.1) * 0.4;
        albedo *= 0.62 + 0.62 * big;
        albedo *= 1.0 + (fine - 0.5) * 0.55 * exp(-dist * 0.006);
        // Small bumps: tufts, stones and ripples catch the light.
        float k = exp(-dist * 0.010);
        if (k > 0.02)
        {
            const float e = 0.12;
            float h0 = ground(world.xz);
            vec2 g = vec2(ground(world.xz + vec2(e, 0.0)) - h0, ground(world.xz + vec2(0.0, e)) - h0) / e;
            N = normalize(N - vec3(g.x, 0.0, g.y) * 0.55 * k);
            albedo *= mix(1.0, 0.62 + 0.80 * h0, k);
        }

        if (sea > 0.5)
        {
            // Beach: dry sand with wind ripples, dark and shiny where the waves reach.
            float d = coastX(world.z) - world.x;
            float edge = d + 9.0 * (big - 0.5) + 3.0 * (fine - 0.5);
            float sand = 1.0 - smoothstep(13.0, 20.0, edge);
            if (sand > 0.0)
            {
                float rip = 0.5 + 0.5 * sin(d * 5.0 + 5.0 * noise(world.xz * 0.35));
                vec3 dry = vec3(0.52, 0.43, 0.29) * (0.82 + 0.22 * fine + 0.10 * rip * exp(-dist * 0.02));
                float damp = 1.0 - smoothstep(1.5, 5.0, d + 2.0 * (big - 0.5));
                albedo = mix(albedo, mix(dry, dry * vec3(0.50, 0.47, 0.44), damp), sand);
                sp = mix(sp, 0.30, damp * sand);
                gloss = mix(gloss, 60.0, damp * sand);
            }
        }

        // The site: gravel, asphalt and concrete, sharp at any distance.
        float road = -1.0, slab = -1.0, gravel = -1.0, grime = -1.0;
        if (onSite)
        {
            vec4 s = (textureLod(siteMap, suv, 0.0) * 255.0 - 128.0) / 127.0 * 2.0;
            slab = s.r; road = s.g; gravel = s.b; grime = s.a;
        }
        else if (sea > 0.5 && world.z < -149.0 && world.z > -525.0)
        {
            // The highway on its way to the town (same line as the lamps in town.cpp).
            float t = clamp((-150.0 - world.z) / 375.0, 0.0, 1.0);
            float off = abs(world.x - mix(-84.0, -155.0, t * t * (3.0 - 2.0 * t))) / sqrt(1.0 + pow(71.0 * 6.0 * t * (1.0 - t) / 375.0, 2.0));
            road = 1.6 - off; gravel = 3.2 - off;
        }
        if (max(max(road, slab), gravel) > -0.99)
        {
            float px = max(dist * 0.0011 / max(V.y, 0.06), 0.004), near = exp(-dist * 0.018);
            float grit = noise(world.xz * 7.0) * 0.5 + noise(world.xz * 19.0) * 0.5;
            float ragged = 0.9 * (noise(world.xz * 0.55) - 0.5) + 0.5 * (noise(world.xz * 2.1) - 0.5);
            float g = smoothstep(-0.55, 0.55, gravel + ragged * 1.5);
            vec3 dirt = vec3(0.275, 0.238, 0.182) * (0.70 + 0.55 * big) * (0.90 + 0.22 * fine) * mix(1.0, 0.72 + 0.56 * grit, near);
            // Ruts where trucks cut across it.
            float rut = smoothstep(0.62, 0.80, noise(vec2(world.x * 0.09 + world.z * 0.31, world.z * 0.07 - world.x * 0.16)));
            dirt *= 1.0 - 0.20 * rut;
            puddle = g * wet * max(0.8 * rut, smoothstep(0.52, 0.64, noise(world.xz * 0.21 + 5.0) * 0.7 + noise(world.xz * 0.9) * 0.3));     // water stands in the ruts and hollows
            albedo = mix(albedo, dirt, g);
            N = normalize(mix(N, normalize(vNrm), 0.45 * g));

            float a = clamp(road / px + 0.5, 0.0, 1.0);
            if (a > 0.0)
            {
                float crack = 1.0 - smoothstep(0.0, 0.05, abs(noise(world.xz * 0.9) - 0.5));
                vec3 tar = vec3(0.052, 0.053, 0.056) * (0.80 + 0.36 * big + 0.22 * (fine - 0.5)) * mix(1.0, 0.72 + 0.56 * grit, near * 0.8);
                tar *= 1.0 - 0.38 * crack * near;
                tar = mix(tar, dirt * 0.55, 0.55 * smoothstep(0.32, 0.0, road + 0.25 * ragged));      // dust blown on from the edge
                tar = mix(tar, vec3(0.50, 0.50, 0.47), 0.80 * stroke(abs(road - 0.26), 0.035, px));     // painted edge line
                albedo = mix(albedo, tar, a);
                N = normalize(mix(N, normalize(vNrm), 0.94 * a));
                sp = mix(sp, 0.06, a);
                puddle = max(puddle, a * smoothstep(0.50 - 0.09 * wet, 0.66 - 0.09 * wet, noise(world.xz * 0.33 + 9.0) * 0.7 + noise(world.xz * 1.3) * 0.3));
            }
            float c = clamp(slab / px + 0.5, 0.0, 1.0);
            if (c > 0.0)
            {
                vec2 cell = floor(world.xz / 3.1);
                float joint = max(gridLine(world.x, 3.1, 0.018, px), gridLine(world.z, 3.1, 0.018, px));
                float spots = noise(world.xz * 0.42 + 3.0) * 0.55 + noise(world.xz * 1.7 + 8.0) * 0.45;
                vec3 mixd = vec3(0.262, 0.257, 0.243) * (0.88 + 0.20 * hash(cell + 7.0)) * (0.80 + 0.36 * big);
                mixd *= (1.0 - 0.24 * smoothstep(0.52, 0.78, spots)) * mix(1.0, 0.86 + 0.28 * grit, near) * (1.0 - 0.50 * joint);
                float burnt = smoothstep(-0.9, 1.9, grime + 1.3 * (spots - 0.5) + 0.5 * ragged);
                mixd *= mix(vec3(1.0), vec3(0.30, 0.275, 0.25), burnt * (0.72 + 0.28 * spots));
                mixd = mix(mixd, dirt * 0.8, 0.45 * smoothstep(0.5, 0.0, slab + 0.35 * ragged));
                albedo = mix(albedo, mixd, c);
                N = normalize(mix(N, normalize(vNrm), 0.95 * c));
                sp = mix(sp, 0.05, c);
                puddle = mix(puddle, smoothstep(0.52 - 0.13 * wet, 0.66 - 0.13 * wet, noise(world.xz * 0.17 + 2.0) * 0.7 + noise(world.xz * 1.1) * 0.3), c);
            }
        }
    }
    else if (kind == 0)
    {
        // Slight weathering so big flat panels are not one flat colour.
        float w = noise(world.xz * 0.7 + world.y * 0.31) * 0.6 + noise(world.xy * 1.9 + world.z) * 0.4;
        albedo *= 0.86 + 0.26 * w;
        if (base.g > base.r * 1.12 && base.g > base.b * 1.12)
        {
            // Foliage: break the surface up into clumps of leaves.
            float k = exp(-length(camPos - vPos) * 0.006);
            float leaf = noise(world.xy * 3.1 + world.z * 2.3) * 0.6 + noise(world.zy * 7.3 + world.x * 5.1) * 0.4;
            albedo *= mix(1.30, 0.55 + 1.50 * leaf, k);
            N = normalize(N + (vec3(leaf, noise(world.xz * 4.1), noise(world.yx * 4.7 + 3.0)) - 0.5) * 1.3 * k);
        }
        if (skin > 0) skinned(skin, world, V, dark, N, albedo, sp, gloss, mtl, mirror, emit, inner);
    }
    else
    {
        float y = vLocal.y * unitScale, rr = length(vLocal.xz), ang = atan(vLocal.z, vLocal.x);
        float px = length(camPos - vPos) * 0.0013;
        if (tiles > 1.5)
        {
            // Engine bell: fine cooling channels, straw and blue where it runs hot, black inside.
            float a = atan(vLN.z, vLN.x), k = 1.0 - smoothstep(0.002, 0.009, px);
            bool inside = dot(vNrm, V) < 0.0;
            float up = clamp(y / 0.45, 0.0, 1.0);
            albedo *= 1.0 - 0.30 * k * (0.5 + 0.5 * sin(a * 132.0));
            albedo *= mix(vec3(1.0), mix(vec3(1.0, 0.80, 0.56), vec3(0.62, 0.68, 0.92), smoothstep(0.35, 0.95, up)), 0.55 * smoothstep(0.05, 0.6, up));
            if (inside) { albedo *= 0.16 * (1.0 - 0.6 * up); mtl = 0.15; sp = 0.12; }
            if (burn > 0.0) emit += burn * (inside ? vec3(5.2, 2.5, 1.25) * (0.45 + 1.3 * up) : vec3(0.75, 0.20, 0.05) * smoothstep(0.10, 0.95, up));
        }
        else if (tiles > 1.25)
        {
            // Every tile is a piece of the mesh, with its own colour. The hot gas leaves its marks across them.
            float n = noise(vec2(cos(ang), sin(ang)) * 2.4 + y * 0.9);
            albedo *= 0.88 + 0.24 * n;
            sp *= 0.7 + 0.6 * n;
            if (scorch > 0.0)
            {
                // Pale ash in soft patches, a few thin streaks, and rust where hot gas got into the gaps.
                float patch_ = noise(vec2(cos(ang), sin(ang)) * 3.1 + vec2(y * 0.8, 7.0)), run_ = noise(vec2(ang * 31.0, y * 0.9 + 3.0));
                albedo = mix(albedo, vec3(0.125, 0.117, 0.108), scorch * (0.04 + 0.26 * smoothstep(0.35, 0.85, patch_) + 0.07 * smoothstep(0.62, 0.95, run_)));
                albedo = mix(albedo, vec3(0.13, 0.060, 0.030), scorch * 0.30 * (1.0 - open) * patch_);
            }
        }
        else if (tiles > 0.5)
        {
            // Hexagonal tiles in their real size, 92 around the hull; towards the tip of the nose
            // fewer fit. They blend into an even tone where they get smaller than a pixel.
            const float size = 0.0730;
            bool hull = rr < 1.12;
            float fit = !hull || rr > 0.56 ? 1.0 : (rr > 0.28 ? 0.5 : 0.25);
            vec3 c = hexCell(vec2(hull ? ang * 1.07 * fit : rr, vLocal.y) / size);
            vec2 centre = c.yz * vec2(1.0, 1.7320508) * size;
            if (tiles < 1.1)
            {
                float t = clamp((centre.y - 7.95) / 3.2, 0.0, 1.0);
                if (abs(centre.x / (1.07 * fit)) > mix(1.60, 2.05, t * t * (3.0 - 2.0 * t))) discard;
            }
            float k = 1.0 - smoothstep(0.012, 0.045, px);
            float id = hash(c.yz * 1.7 + 5.0), id2 = hash(c.yz * 2.3 + 1.0);
            float seam = 1.0 - smoothstep(0.018, 0.055 + px / size * 0.8, c.x);
            albedo *= mix(0.88, (1.0 + (id - 0.5) * 0.24) * (1.0 - 0.62 * seam), k);
            albedo *= 0.92 + 0.16 * noise(vec2(cos(ang), sin(ang)) * 2.4 + y * 0.9);
            if (tiles < 1.1) albedo = mix(albedo, vec3(0.105, 0.10, 0.095), step(0.9935, id) * max(k, 0.25));    // a few newer tiles
            N = normalize(N + (vec3(id, id2, hash(c.yz + 9.0)) - 0.5) * 0.042 * k * (1.0 - seam));
            sp *= 0.80 * (1.0 + k * (id2 - 0.5) * 0.7);
            if (scorch > 0.0)
            {
                // Pale streaks of ash drawn back along the flow, rusty stains in the gaps.
                float run_ = noise(vec2(ang * 9.0, y * 0.55)) * 0.6 + noise(vec2(ang * 23.0, y * 1.4 + 3.0)) * 0.4;
                albedo = mix(albedo, vec3(0.30, 0.265, 0.225), scorch * (0.08 + 0.42 * smoothstep(0.42, 0.85, run_)) * (0.65 + 0.7 * id));
                albedo = mix(albedo, vec3(0.17, 0.075, 0.035), scorch * 0.45 * k * seam * run_);
            }
        }
        else if (metal > 0.5)
        {
            // Rolled steel: rings 1.8 m high, each closed by one upright weld, all a little uneven.
            const float RING = 0.43;
            float ring = floor(y / RING), k = 1.0 - smoothstep(0.02, 0.14, px);
            if (livery > 0)
            {
                albedo = paint(ang, y, px) * (modelled > 0.5 ? clamp(dot(albedo, vec3(0.333)) / 0.55, 0.25, 1.1) : 1.0);
                if (livery != 9) { mtl = 0.0; sp = livery == 5 ? 0.05 : 0.65; gloss = 70.0; mirror = livery == 5 ? 0.0 : 0.045; }
            }
            float tone = hash(vec2(ring, 3.0)), join = (hash(vec2(ring, 5.0)) - 0.5) * 6.2832;
            float e = (0.5 - abs(fract(y / RING) - 0.5)) * RING;
            float w = abs(mod(ang - join + 3.14159, 6.28318) - 3.14159) * 1.07;
            if (modelled < 0.5)
            {
                float weld = max(stroke(e, 0.0075, px), stroke(w, 0.0065, px)), warm = max(exp(-e * 42.0), exp(-w * 48.0)) * k;
                albedo *= (0.965 + 0.07 * tone) * (1.0 - 0.34 * weld);
                albedo *= mix(vec3(1.0), vec3(0.90, 0.86, 0.80), 0.5 * warm);
            }
            // Thin sheet is never flat: it pulls in at the welds and bends the reflections.
            vec3 T = normalize(cross(vec3(0.0, 1.0, 0.0), N) + 1e-4);
            float d1 = noise(vec2(ang * 4.0 + ring * 7.0, y * 1.3)) - 0.5, d2 = noise(vec2(ang * 7.0 + 7.0 + ring * 3.0, y * 4.1)) - 0.5;
            if (modelled < 1.5) N = normalize(N + k * (T * d1 * 0.075 + vec3(0.0, d2 * 0.060 + (modelled < 0.5 ? (fract(y / RING) - 0.5) * 0.050 * (0.4 + tone) : 0.0), 0.0)));
            if (scorch > 0.0)
            {
                // Straw, purple and blue next to the heat shield, soot drawn around behind it.
                float edge = mix(1.60, 2.05, smoothstep(7.95, 11.15, y));
                float heat_ = scorch * smoothstep(0.75, 0.0, abs(ang) - edge) * (0.55 + 0.75 * noise(vec2(ang * 6.0, y * 2.1)));
                albedo *= mix(vec3(1.0), vec3(0.86, 0.68, 0.40), smoothstep(0.10, 0.45, heat_));
                albedo = mix(albedo, vec3(0.26, 0.25, 0.42), 0.75 * smoothstep(0.50, 0.85, heat_));
                float soot_ = scorch * (0.25 + 0.55 * smoothstep(0.45, 0.8, noise(vec2(ang * 11.0, y * 0.7))));
                albedo *= 1.0 - 0.5 * soot_;
                mtl *= 1.0 - 0.5 * soot_;
            }
        }
        if (frost > 0.0 && metal > 0.3 && tiles < 0.5 && livery != 5)
        {
            // Ice on the tanks: none over the engines, a gap at the dome between them, thin at the top.
            float n1 = noise(vec2(cos(ang), sin(ang)) * 3.0 + y * 1.1), n2 = noise(vec2(ang * 14.0, y * 4.5)) * 0.6 + noise(vec2(ang * 37.0, y * 11.0)) * 0.4;
            float at = y + 0.30 * (n1 - 0.5);
            float ice = smoothstep(tank.x - 0.10, tank.x + 0.16, at) * (1.0 - smoothstep(tank.y - 0.75, tank.y + 0.05, at));
            ice *= 1.0 - 0.80 * smoothstep(0.24, 0.05, abs(at - tank.z));
            if (livery > 0) ice *= 0.30 * smoothstep(0.35, 0.75, n2);      // on paint it only sticks in patches
            ice = clamp(frost * ice * (0.52 + 0.45 * n1 + 0.42 * (n2 - 0.35)), 0.0, 1.0);
            albedo = mix(albedo, vec3(0.70, 0.75, 0.80) * (0.88 + 0.20 * n2), 0.88 * ice);
            mtl *= 1.0 - 0.88 * ice;
            sp *= 1.0 - 0.75 * ice;
        }
        float s = soot * (1.0 - smoothstep(0.0, sootH, vLocal.y));
        if (wear > 0.0)
        {
            // Flown before: black at the engines, streaks licking up the hull, thinner on one
            // side, and tide marks where frost kept the tanks clean.
            float ang = atan(vLocal.z, vLocal.x), up = vLocal.y / 17.0;
            float around = noise(vec2(cos(ang), sin(ang)) * 1.6 + 4.0);
            float lick = noise(vec2(ang * 9.0, up * 2.2)) * 0.6 + noise(vec2(ang * 24.0, up * 5.0 + 3.0)) * 0.4;
            float reach = wear * (0.85 + 0.75 * around) + 0.45 * (lick - 0.5);
            float band = 1.0 - smoothstep(reach - 0.30, reach + 0.12, up);
            float tide = 0.35 * smoothstep(0.02, 0.0, abs(up - 0.455 - 0.01 * lick)) + 0.35 * smoothstep(0.30, 0.0, abs(up - 0.93)) * lick;
            s = max(s, clamp(band * (0.70 + 0.75 * lick) + tide, 0.0, 1.0) * (0.62 + 0.38 * wear));
        }
        albedo = mix(albedo, albedo * (wear > 0.0 ? vec3(0.13, 0.105, 0.085) : vec3(0.30, 0.26, 0.22)), s * 0.85);
        mtl *= 1.0 - (wear > 0.0 ? 0.88 : 0.7) * s;
        sp *= 1.0 - 0.7 * s;
    }

    vec3 lamps = vec3(0.0);
    if (kind == 2 && sea > 0.5)
    {
        // The town up the coast: streets by day, street light at night.
        vec2 q = world.xz - vec2(-195.0, -740.0);
        float r = length(q), town = 1.0 - smoothstep(190.0, 235.0, r + 30.0 * (noise(world.xz * 0.03) - 0.5));
        float px = length(camPos - vPos) * 0.0011 / max(V.y, 0.05);
        if (town > 0.0)
        {
            vec2 s = (0.5 - abs(fract(q / vec2(26.0, 20.0)) - 0.5)) * vec2(26.0, 20.0);
            float way = 1.0 - smoothstep(1.6, 2.2 + px, min(s.x, s.y));
            albedo = mix(albedo, mix(vec3(0.20, 0.21, 0.19), albedo, 0.45), town * 0.8);
            albedo = mix(albedo, vec3(0.085, 0.087, 0.092), way * town);
            // Pools of light under the lamps, on both sides of every street.
            vec2 id = floor(q / vec2(26.0, 20.0) + 0.5), step_ = (abs(fract(q / 4.0) - 0.5)) * 4.0;
            float R = 0.95 + 0.7 * px, k = 0.95 * 0.95 / (R * R);
            float along = exp(-(s.x * s.x + step_.y * step_.y) / (R * R)) * (0.35 + 0.9 * hash(vec2(id.x, 3.0))) + exp(-(s.y * s.y + step_.x * step_.x) / (R * R)) * (0.35 + 0.9 * hash(vec2(id.y, 8.0)));
            lamps = mix(vec3(1.0, 0.62, 0.28), vec3(1.0, 0.84, 0.62), hash(id)) * town * (0.05 * way + 2.1 * k * along) * (1.0 - smoothstep(3.0, 9.0, px));
        }
        lamps *= 0.42 * dark;
        if (dark > 0.02)
        {
            float flat_ = smoothstep(0.90, 0.985, normalize(vNrm).y) * (1.0 - smoothstep(35.0, 70.0, world.y)) * smoothstep(4.0, 30.0, coastX(world.z) - world.x);
            lamps += cityLights(world.xz, px) * 0.55 * dark * flat_;
        }
    }
    // Windows of the town (see town.cpp): dark glass by day, lit at night.
    float window = float(kind == 0) * step(abs(glow - 0.4), 0.02);
    vec3 pane = albedo;
    albedo *= 1.0 - 0.85 * window;
    if (kind != 1)
    {
        float black = charred(world);
        if (black > 0.004)
        {
            albedo = mix(albedo, albedo * 0.13 + vec3(0.010, 0.009, 0.008), min(black, 1.0) * 0.94);
            sp *= 1.0 - 0.8 * black; mirror *= 1.0 - 0.8 * black;
            float spark = smoothstep(0.66, 0.86, noise(world.xz * 3.7 + world.y * 2.1) * 0.6 + noise(world.xz * 11.0) * 0.4);
            emit += vec3(3.4, 0.85, 0.12) * embers * spark * smoothstep(0.55, 1.0, black);
        }
    }

    float ndl = max(dot(N, sunDir), 0.0), sh = 0.0;
    if (ndl > 0.0) sh = shadowAt(vPos, N, dot(vNrm, vNrm) > 1e-8 ? normalize(vNrm) : N) * cloudLight(world);
    float hemi = 0.5 + 0.5 * N.y;
    vec3 diffuse = sunCol * ndl * sh + mix(ambDown, ambUp, hemi) * open + inner;
    if (kind == 1) diffuse += fill * vec3(0.90, 0.96, 1.06) * (0.25 + 0.75 * max(dot(N, V), 0.0)) * (0.3 + 0.7 * open);
    if (dark > 0.02)
    {
        // Lamps of the site: pools on the ground that also light the walls around them.
        if (onSite)
        {
            vec3 l = texture(siteLight, suv).rgb;
            float high = max(world.y + 2.84, 0.0);
            diffuse += l * l * 3.0 * dark * exp(-high * 0.11) * (kind == 2 ? 1.0 : 0.50 + 0.20 * N.y) * open;
        }
        if (kind != 2) diffuse += flood(world, N, dark) * (0.4 + 0.6 * open);
    }
    vec3 H = normalize(sunDir + V);
    vec3 shiny = sunCol * sh * pow(max(dot(N, H), 0.0), gloss) * sp * step(0.0, dot(N, sunDir));

    for (int i = 0; i < 4; i++)
    {
        if (lightPos[i].w <= 0.0) continue;
        vec3 L = lightPos[i].xyz - vPos;
        float d2 = dot(L, L), r2 = lightPos[i].w * lightPos[i].w;
        float att = 1.0 / (1.0 + 12.0 * d2 / r2) * max(0.0, 1.0 - d2 / (r2 * 6.0));
        L = normalize(L);
        diffuse += lightCol[i] * att * max(dot(N, L) * 0.85 + 0.15, 0.0);
        shiny += lightCol[i] * att * pow(max(dot(N, normalize(L + V)), 0.0), gloss) * sp * 0.5;
    }

    float up = smoothstep(0.55, 0.95, N.y) * wet * float(kind != 1);
    albedo *= 1.0 - 0.45 * up - 0.25 * wet * puddle;

    float fres = pow(1.0 - max(dot(N, V), 0.0), 4.0);
    // Grass and dry concrete mirror next to nothing: for them the colour of the sky or the ground will do.
    vec3 env, off = reflect(-V, N);
    if (kind == 1 || mtl > 0.02 || mirror > 0.01 || up > 0.01 || wet * puddle > 0.01 || skin == 2) env = environment(off);
    else env = mix(envGround, mix(envHorizon, envZenith, pow(max(off.y, 0.0), 0.5)), smoothstep(-0.06, 0.04, off.y));
    if (kind == 1 && mtl > 0.4)          // brushed: the picture in it is smeared up and down
        env = env * 0.4 + 0.3 * (environment(reflect(-V, normalize(N + vec3(0.0, 0.11, 0.0)))) + environment(reflect(-V, normalize(N - vec3(0.0, 0.11, 0.0)))));
    if (kind == 1 && fill > 0.0) env += fill * vec3(0.55, 0.60, 0.68) * (0.12 + pow(max(dot(off, normalize(V + vec3(0.0, 0.8, 0.0))), 0.0), 3.0) + 0.8 * fres);
    env *= 0.15 + 0.85 * open;
    float standing = 0.0;
    if (mirrorOn > 0.5 && kind != 1 && wet * up > 0.02 && abs(vPos.y - mirrorY) < 0.7)
    {
        // Puddles show it sharp, damp concrete only smeared; rain ripples both.
        float deep = clamp(puddle * 1.4, 0.0, 1.0);
        vec2 at = gl_FragCoord.xy / sceneSize, shake = N.xz * 0.05 + (vec2(noise(world.xz * 9.0), noise(world.xz * 9.0 + 40.0)) - 0.5) * mix(0.030, 0.006, deep);
        vec4 m = textureLod(mirrorTex, vec2(at.x, 1.0 - at.y) + shake, mix(3.6, 0.6, deep));
        env = env * (1.0 - clamp(m.a, 0.0, 1.0)) + pow(max(m.rgb, 0.0), vec3(2.2));
        standing = wet * up * mix(0.16, 0.90, deep) * (0.34 + 0.66 * fres);
        albedo *= 1.0 - 0.30 * wet * up;
    }
    vec3 col = albedo * diffuse * (1.0 - 0.55 * mtl) + shiny + env * standing;
    col += env * mix(vec3(0.04), albedo, mtl) * (mtl * 1.05 + fres * (0.20 + 0.5 * mtl) + up * (0.08 + 0.5 * fres));
    if (skin == 2) env = env * vec3(0.72, 0.92, 1.12) * 0.8 + 0.12 * envZenith;
    col += env * (mirror * (1.0 + 1.6 * fres) + wet * puddle * (0.20 + 0.7 * fres)) + emit;

    if (heat > 0.0)
    {
        // Hottest along the belly line, uneven from tile to tile.
        float belly = smoothstep(-0.2, 1.0, vLocal.x / max(length(vLocal.xz), 0.05));
        float patchy = 0.65 + 0.7 * noise(vec2(atan(vLocal.z, vLocal.x) * 9.0, vLocal.y * 8.0));
        float h = heat * mix(0.35, 1.0, belly) * patchy;
        col += h * h * vec3(1.0, 0.24 + 0.16 * h, 0.05 + 0.08 * h) * (0.6 + 1.6 * h);
    }
    col += mix(albedo * glow * lampGlow, pane * 0.62 * max(lampGlow - 0.6, 0.0), window) + lamps;

    float dist = length(camPos - vPos);
    float thick = 1.0;
    if (gale.x > 0.01)
    {
        // It comes in gusts, and close to the ground the sand runs along in streamers.
        vec2 w = world.xz + (camPos.xz - vPos.xz) * 0.35;
        thick = max(1.0 + gale.x * 1.5 * (noise(w * 0.016 - vec2(gale.y * 0.13, 0.0)) * 0.65 + noise(w * 0.047 - vec2(gale.y * 0.30, 3.0)) * 0.35 - 0.5), 0.2);
        if (N.y > 0.6 && world.y < 60.0)
        {
            float bend = noise(world.xz * 0.09 - vec2(gale.y * 0.4, 0.0));
            float run = noise(vec2(world.x * 0.14 - gale.y * 2.4, world.z * 0.85 + 2.6 * bend)) * 0.7 + noise(vec2(world.x * 0.45 - gale.y * 6.0, world.z * 2.3 + 4.0 * bend)) * 0.3;
            col = mix(col, fogCol * 1.15, 0.75 * gale.x * smoothstep(0.46, 0.80, run) * exp(-dist * 0.010));
        }
    }
    float f = 1.0 - exp(-dist * fogK * thick * (kind == 1 ? 1.0 : 1.0 - haze.z));
    col = mix(col, fogCol, f);

    float a = fade;
    if (kind == 2) a *= moon > 0.5 ? vCol.a : 1.0 - smoothstep(2900.0, 4300.0, length(world.xz));
    vec3 shown = pow(max(col, 0.0), vec3(1.0 / 2.2));
    // This only starts 300 units up: what is nearer than that flies up here too, above that air.
    if (kind != 1 && haze.z > 0.0) shown = mix(shown, throughAir(shown, V.y, dist), smoothstep(240.0, 300.0, dist));
    finalColor = vec4(shown, a);
}
)GLSL";

// ---------------------------------------------------------------------------
// The sea: one flat sheet, everything else happens per pixel.
// ---------------------------------------------------------------------------
const char *WATER_FS = R"GLSL(
#version 330
uniform float dice;           // a different pattern of noise every frame, when frames are put together
in vec3 vPos;
uniform vec3 camPos;
uniform float originY;
uniform float fade;
uniform float time;
uniform vec3 sunDir;
uniform vec3 sunCol;
uniform vec3 ambUp;
uniform vec3 envHorizon;
uniform vec3 envZenith;
uniform vec4 lightPos[4];
uniform vec3 lightCol[4];
uniform vec3 fogCol;
uniform float fogK;
uniform float wind;          // 0 calm .. 1 storm
uniform float green;         // tint of the water on other worlds
uniform vec4 splash;         // xz = centre, z = seconds since, w = strength
uniform vec4 wash;           // xz = centre, z = radius, w = strength of engine blast on the water
uniform mat4 lightVP;
uniform sampler2D shadowMap;
uniform float shadowOn;
uniform sampler2D mirrorTex;   // rockets and fire, upside down
uniform float mirrorOn;
uniform vec2 sceneSize;
uniform vec3 camR;             // to the right in the picture
uniform float tanF;
out vec4 finalColor;
)GLSL" HAZE_GLSL R"GLSL(
float coastX(float z) { return 78.0 + 9.0 * sin(z * 0.021) + 5.0 * sin(z * 0.057 + 2.0) - 4.5 + 40.0 * sin(z * 0.0021); }
float hash(vec2 p)
{
    vec3 q = fract(vec3(p.xyx) * 0.1031);
    q += dot(q, q.yzx + 33.33);
    return fract((q.x + q.y) * q.z);
}
uniform sampler2D cloudShade; // sunlight that gets through the clouds
uniform vec4 shadeArea;
uniform float shadeDepth;
float cloudLight(vec3 p)     // p = real position
{
    if (shadeDepth <= 0.0) return 1.0;
    vec2 uv = (p.xz + sunDir.xz / max(sunDir.y, 0.12) * max(320.0 - p.y, 0.0) - shadeArea.xy) / shadeArea.z * 0.5 + 0.5;
    vec2 e = abs(uv - 0.5);
    float s = mix(textureLod(cloudShade, uv, 0.0).r, 1.0, max(smoothstep(0.40, 0.5, max(e.x, e.y)), clamp((p.y - 320.0) / 260.0, 0.0, 1.0)));
    return mix(1.0, s, shadeDepth);
}
// Value noise with its slope: x = value, yz = gradient.
vec3 noised(vec2 p)
{
    vec2 i = floor(p), f = fract(p);
    vec2 u = f * f * (3.0 - 2.0 * f), du = 6.0 * f * (1.0 - f);
    float a = hash(i), b = hash(i + vec2(1, 0)), c = hash(i + vec2(0, 1)), d = hash(i + vec2(1, 1));
    float k = a - b - c + d;
    return vec3(a + (b - a) * u.x + (c - a) * u.y + k * u.x * u.y,
                du * vec2(b - a + k * u.y, c - a + k * u.x));
}
float shadowAt(vec3 p)
{
    if (shadowOn < 0.5) return 1.0;
    vec4 q = lightVP * vec4(p, 1.0);
    vec3 s = q.xyz / q.w * 0.5 + 0.5;
    if (max(abs(s.x - 0.5), abs(s.y - 0.5)) > 0.48 || s.z > 1.0) return 1.0;
    float a = (hash(gl_FragCoord.xy) + dice) * 6.2832, lit = 0.0;
    vec2 texel = 1.0 / vec2(textureSize(shadowMap, 0));
    for (int i = 0; i < 5; i++)
    {
        float r = sqrt((float(i) + 0.5) / 5.0) * 4.0, t = a + float(i) * 2.39996;
        lit += texture(shadowMap, s.xy + vec2(cos(t), sin(t)) * r * texel).r > s.z - 0.0008 ? 0.2 : 0.0;
    }
    return lit;
}
void main()
{
    vec2 w = vPos.xz;
    float off = w.x - coastX(w.y);                       // distance out from the beach
    if (off < -3.5) discard;
    vec3 toCam = camPos - vPos;
    float dist = length(toCam);
    vec3 V = toCam / dist;

    // Waves: a swell towards the beach and chop on top, fading out with distance.
    float px = dist * 0.0012 / max(V.y, 0.04);           // size of a pixel on the water
    vec2 g = vec2(0.0);
    float amp = 0.55 + 0.9 * wind;
    vec2 p = w + vec2(time * 1.6, time * 0.5);
    const mat2 turn = mat2(0.80, 0.60, -0.60, 0.80);
    float f = 0.11, h = 0.0, lost = 0.0;
    for (int i = 0; i < 6; i++)
    {
        float keep = 1.0 - smoothstep(0.15, 0.6, px * f);
        float a = amp * (i < 2 ? 0.085 : 0.115);
        if (keep > 0.0)
        {
            vec3 n = noised(p * f + float(i) * 7.3);
            vec2 gg = n.yz;
            for (int k = 0; k < i; k++) gg = gg * turn;
            g += gg * a * keep;
            h += (n.x - 0.5) * keep * (i < 3 ? 1.0 : 0.3);
        }
        lost += a * a * (1.0 - keep);
        p = turn * p + vec2(time * (0.9 + 0.35 * float(i)), -time * 0.4);
        f *= 2.05;
    }

    // Rings running out from a splash.
    float foam = 0.0;
    if (splash.w > 0.0)
    {
        vec2 d = w - splash.xy;
        float r = length(d), t = splash.z, front = 3.0 + 9.0 * t;
        float ring = sin((r - front) * 1.4) * exp(-pow((r - front + 4.0) / 7.0, 2.0)) * exp(-t * 0.22) * splash.w;
        g += d / max(r, 0.1) * ring * 0.45;
        float n = noised(w * 0.9 + time * 0.3).x * 0.6 + noised(w * 2.7).x * 0.4;
        foam += smoothstep(0.30, 0.85, n + 0.55 * (1.0 - r / (4.0 + 3.2 * sqrt(t * 4.0)))) * exp(-t * 0.17) * splash.w * step(r, 40.0);
        foam += smoothstep(0.45, 0.8, n) * exp(-pow((r - front) / 1.6, 2.0)) * exp(-t * 0.6) * splash.w;
    }
    // Engine blast: pushed flat and torn to spray, streaming outwards.
    if (wash.w > 0.0)
    {
        vec2 d = w - wash.xy;
        float r = length(d), a = atan(d.y, d.x);
        float s = noised(vec2(a * 9.0, r * 0.5 - time * 14.0)).x * 0.6 + noised(vec2(a * 23.0, r * 1.1 - time * 21.0)).x * 0.4;
        float k = wash.w * exp(-pow(r / wash.z, 2.0) * 1.4);
        g += d / max(r, 0.1) * (s - 0.5) * k * 1.6;
        foam += smoothstep(0.35, 0.9, s + 0.35 * k) * k;
    }

    vec3 N = normalize(vec3(-g.x, 1.0, -g.y));
    float NV = max(dot(N, V), 0.02);
    // Rough water far away never mirrors the horizon at full strength.
    float fres = 0.02 + 0.98 * pow(1.0 - NV, 5.0) * (1.0 - 0.45 * smoothstep(0.0, 0.05, lost));
    vec3 R = reflect(-V, N);
    R.y = abs(R.y) + sqrt(lost) * 0.55;
    R = normalize(R);
    vec3 sky = mix(envHorizon, envZenith, pow(R.y, 0.5));
    if (mirrorOn > 0.5)
    {
        // Every wave shows another part of it: pulled long towards the eye, shaken a little sideways.
        vec2 ahead = vec2(camR.z, -camR.x), at = gl_FragCoord.xy / sceneSize;
        at = vec2(at.x + dot(N.xz, camR.xz) * 0.35 * V.y / tanF, 1.0 - at.y + dot(N.xz, ahead) * 0.9 / tanF);
        float spread = sqrt(lost) * 0.9 / tanF + 0.004, turn_ = hash(gl_FragCoord.xy) + dice;
        vec4 m = vec4(0.0);
        for (int i = 0; i < 5; i++) m += textureLod(mirrorTex, at + vec2(0.0, (float(i) + fract(turn_) - 2.5) * 0.5 * spread), clamp(log2(spread * 60.0), 0.5, 4.0));
        m *= 0.2;
        sky = sky * (1.0 - clamp(m.a, 0.0, 1.0)) + pow(max(m.rgb, 0.0), vec3(2.2));
    }

    float sh = shadowAt(vPos + vec3(0.0, 0.05, 0.0)) * cloudLight(vPos + vec3(0.0, originY, 0.0));
    float depth = max(off, 0.0) * 0.09;
    vec3 deep = mix(vec3(0.010, 0.050, 0.085), vec3(0.008, 0.075, 0.080), green);
    vec3 shoal = mix(vec3(0.085, 0.27, 0.27), vec3(0.06, 0.30, 0.22), green);
    vec3 body = mix(deep, shoal, exp(-depth * 0.75));
    body *= 1.0 + 0.55 * h * exp(-dist * 0.004);
    vec3 light = sunCol * max(sunDir.y, 0.0) * mix(0.45, 1.0, sh) + ambUp;
    vec3 col = body * light * (1.0 - fres) + sky * fres;

    // Sun on the water: sharp sparkles close by, a broad glitter path far out.
    vec3 H = normalize(sunDir + V);
    float rough = 0.0018 + lost * 1.1;
    float nh = max(dot(N, H), 0.0), tn = (1.0 - nh * nh) / (nh * nh);
    float spark = exp(-tn / rough) / (rough * 3.1416 * nh * nh * nh * nh);
    float fh = 0.02 + 0.98 * pow(1.0 - max(dot(V, H), 0.0), 5.0);
    col += sunCol * sh * min(spark * fh * 0.07 / max(NV, 0.12), 1.5) * step(0.0, sunDir.y);
    for (int i = 0; i < 4; i++)
    {
        if (lightPos[i].w <= 0.0) continue;
        vec3 L = lightPos[i].xyz - vPos;
        float d2 = dot(L, L), r2 = lightPos[i].w * lightPos[i].w;
        float att = 1.0 / (1.0 + 12.0 * d2 / r2) * max(0.0, 1.0 - d2 / (r2 * 14.0));
        L = normalize(L);
        vec3 Hl = normalize(L + V);
        col += lightCol[i] * att * (body * 1.2 + pow(max(dot(N, Hl), 0.0), 90.0) * 0.9 + foam * 0.35);
    }

    // Breakers: lines of foam rolling in, and the wash running up the sand.
    float lace = noised(w * 1.3 + vec2(time * 0.25, 0.0)).x * 0.55 + noised(w * 3.4 - time * 0.2).x * 0.45;
    float swash = 1.3 * sin(time * 0.55 + 2.5 * noised(vec2(w.y * 0.05, time * 0.05)).x + w.y * 0.03);
    float shore = off + swash;
    float roll = off * 0.30 + time * 0.55 + 2.2 * noised(w * vec2(0.03, 0.055)).x;
    float crest = pow(0.5 + 0.5 * sin(roll), 7.0) * smoothstep(26.0, 6.0, off);
    foam += smoothstep(0.42, 0.75, lace + 0.45 * crest - 0.10) * crest * 1.1;
    foam += smoothstep(2.6, 0.2, shore) * smoothstep(0.25, 0.65, lace + 0.25);
    foam += smoothstep(0.62, 0.80, lace) * smoothstep(0.62, 0.95, wind + 0.35 * h) * 0.5;      // whitecaps
    foam = clamp(foam, 0.0, 1.0);
    col = mix(col, vec3(0.80, 0.85, 0.87) * light * 0.62, foam * 0.88);

    col = mix(col, fogCol, 1.0 - exp(-dist * fogK * (1.0 - haze.z)));
    float a = fade * smoothstep(-0.6, 2.2, shore) * (1.0 - smoothstep(2900.0, 4300.0, length(w)));
    a = max(a, fade * foam * smoothstep(-0.9, 0.2, shore));
    finalColor = vec4(throughAir(pow(max(col, 0.0), vec3(1.0 / 2.2)), V.y, dist), a);
}
)GLSL";

// ---------------------------------------------------------------------------
// Sky, atmosphere, stars and the planet seen from altitude
// ---------------------------------------------------------------------------
const char *SKY_FS = R"GLSL(
#version 330
in vec2 fragTexCoord;
uniform vec2 resolution;
uniform float fine;          // pixels of the scene for each of the screen: with fewer, stars must not get fatter
uniform vec3 camF;
uniform vec3 camR;
uniform vec3 camU;
uniform float tanF;
uniform float altitude;      // world units (10 m)
uniform float time;
uniform vec3 sunDir;         // direction of the visible sun / moon light
uniform vec3 horizonCol;     // display colours
uniform vec3 zenithCol;
uniform vec3 sunTint;
uniform float atm;           // 0 = airless
uniform float night;
uniform float overcast;
uniform int world;           // 0 moon, 1 mars, 2 earth, 3 super-earth, -1 only the sky
uniform vec3 groundCol;
uniform vec2 camXZ;          // the planet stays put while the camera travels
uniform vec3 travel;         // ground flown over in orbit: offset, second offset, mix of the two
uniform vec3 nearClouds;     // the real cloud layer: strength, reach, how closed it is
out vec4 finalColor;

const float RADIUS = 637100.0;
const float SCALE_H = 780.0;

float hash(vec2 p)
{
    vec3 q = fract(vec3(p.xyx) * 0.1031);
    q += dot(q, q.yzx + 33.33);
    return fract((q.x + q.y) * q.z);
}
float noise(vec2 p)
{
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash(i), hash(i + vec2(1, 0)), f.x),
               mix(hash(i + vec2(0, 1)), hash(i + vec2(1, 1)), f.x), f.y);
}
float fbm(vec2 p, int n)
{
    float a = 0.5, s = 0.0, t = 0.0;
    for (int i = 0; i < n; i++)
    {
        s += a * noise(p); t += a;
        p = mat2(1.6, 1.2, -1.2, 1.6) * p; a *= 0.5;
    }
    return s / t;
}

float fbmL(vec2 p, int n, float px)
{
    float a = 0.5, s = 0.0, t = 0.0, f = px;
    for (int i = 0; i < n; i++)
    {
        s += a * mix(noise(p), 0.5, smoothstep(0.25, 0.9, f)); t += a;
        p = mat2(1.6, 1.2, -1.2, 1.6) * p; a *= 0.5; f *= 2.0;
    }
    return s / t;
}

// Fixed to the sky, not to the screen: cells on the faces of a cube.
float stars(vec3 d)
{
    vec3 a = abs(d);
    vec2 uv; float face;
    if (a.x > a.y && a.x > a.z) { uv = d.yz / a.x; face = d.x > 0.0 ? 1.0 : 2.0; }
    else if (a.y > a.z)         { uv = d.xz / a.y; face = d.y > 0.0 ? 3.0 : 4.0; }
    else                        { uv = d.xy / a.z; face = d.z > 0.0 ? 5.0 : 6.0; }
    float s = 0.0;
    for (int l = 0; l < 2; l++)
    {
        float k = (l == 0) ? 34.0 : 80.0;
        vec2 g = uv * k, c = floor(g);
        vec2 id = c + face * 131.0 + float(l) * 57.0;
        float h = hash(id);
        if (h > 0.62)
        {
            vec2 p = vec2(hash(id + 7.1), hash(id + 3.7)) * 0.7 + 0.15;
            float r = length(fract(g) - p) / k / (tanF * 2.0 / resolution.y);
            float b = pow((h - 0.62) / 0.38, 5.0) * 1.7 + 0.10;
            s += b * exp(-r * r * 0.9 / fine) * (0.85 + 0.15 * sin(time * 3.0 + h * 90.0));
        }
    }
    return s;
}

vec3 craters(vec2 p, float px)
{
    float s = 0.0;
    for (int i = 0; i < 3; i++)
    {
        vec2 c = floor(p), f = fract(p) - 0.5;
        vec2 o = (vec2(hash(c), hash(c + 9.0)) - 0.5) * 0.5;
        float r = 0.12 + 0.20 * hash(c + 4.0), d = length(f - o) / r;
        vec2 dir = normalize(sunDir.xz + 1e-4);
        s += exp(-pow((d - 1.0) * 3.0, 2.0)) * dot(normalize(f - o + 1e-4), dir) * 0.45 * (1.0 - smoothstep(0.03, 0.12, px));
        p = p * 2.7 + 11.0; px *= 2.7;
    }
    return vec3(s);
}

)GLSL" CITY_GLSL CLOUD_MAP_GLSL R"GLSL(
// The small clouds near the launch site from above: how thick the layer is there. The same shapes as in cloud_shaders.cpp.
float puffs(vec2 w, float px)
{
    vec2 m = cloudMap(w, max(log2(px / 10.0), 0.0));
    if (m.x <= 0.0) return -0.5;
    float n = textureLod(shapeTex, vec3(w.x - drift * 1.15, 430.0, w.y) / vec3(270.0, 230.0, 270.0), max(log2(px / 2.8), 0.0)).r;
    return m.x * (2.0 - m.x) * 1.40 - (1.0 - n) * 1.02;
}

// How much cloud there is over this place: weather systems, banks inside them, and lumps like
// cauliflower along their edges. n = octaves, px = size of a pixel on the ground.
float cloudBank(vec2 p, int n, float px)
{
    vec2 bend = vec2(fbm(p / 26000.0, 3), fbm(p / 26000.0 + 5.0, 3)) - 0.5;
    vec2 w = p + 9000.0 * bend;
    float f = fbmL(w / 8200.0, n, px / 8200.0) + (fbm(p / 47000.0 + 2.0, 2) - 0.5) * 0.30;
    vec2 q = w / 1500.0 + 3.0 * bend; float a = 0.075, s = px / 1500.0;
    for (int i = 0; i < n - 4; i++)
    {
        f += a * mix(1.0 - 2.0 * abs(2.0 * noise(q) - 1.0), 0.0, smoothstep(0.25, 0.9, s));
        q = mat2(1.6, 1.2, -1.2, 1.6) * q + 7.0; a *= 0.60; s *= 2.0;
    }
    return f;
}

uniform sampler2D landTex;   // the real ground round the launch site: colour, height
uniform float landHalf;      // half its size, 0 = none
uniform vec3 sunLin;
uniform vec3 ambUpLin;
uniform vec3 ambDownLin;

// Rough water in the colours of the real sea (WATER_FS): a little of the sky, a broad glitter below the sun.
vec3 seaLike(float off, vec3 d)
{
    float up = max(-d.y, 0.02), fres = 0.02 + 0.54 * pow(1.0 - up, 5.0);
    vec3 deep = world == 3 ? vec3(0.008, 0.075, 0.080) : vec3(0.010, 0.050, 0.085), shoal = world == 3 ? vec3(0.06, 0.30, 0.22) : vec3(0.085, 0.27, 0.27);
    vec3 light = sunLin * max(sunDir.y, 0.0) + ambUpLin;
    vec3 sea = mix(deep, shoal, exp(-max(off, 0.0) * 0.0675)) * light * (1.0 - fres) + pow(mix(horizonCol, zenithCol, pow(min(up + 0.107, 1.0), 0.5)), vec3(2.2)) * fres;
    vec3 H = normalize(sunDir - d);
    float nh = max(H.y, 0.05), tn = (1.0 - nh * nh) / (nh * nh);
    sea += sunLin * min(exp(-tn / 0.043) / (0.043 * 3.1416 * nh * nh * nh * nh) * (0.02 + 0.98 * pow(1.0 - max(dot(-d, H), 0.0), 5.0)) * 0.07 / max(up, 0.12), 1.5) * step(0.0, sunDir.y);
    return pow(max(sea, 0.0), vec3(1.0 / 2.2));
}
// Flat grassland in the colours of the real ground (GroundColor in terrain.cpp).
vec3 grassLike(vec2 p, float px)
{
    float n = fbmL(p / 1900.0 + 7.0, 6, px / 1900.0);
    vec3 a = world == 3 ? vec3(0.180, 0.361, 0.306) : vec3(0.259, 0.361, 0.180), b = world == 3 ? vec3(0.361, 0.408, 0.290) : vec3(0.455, 0.439, 0.259);
    vec3 albedo = pow(mix(a, b, smoothstep(0.34, 0.68, n)), vec3(2.2)) * 0.93;
    return pow(max(albedo * (sunLin * max(sunDir.y, 0.0) + ambUpLin), 0.0), vec3(1.0 / 2.2));
}

// Land and sea round the launch site, lit like the real ones that fade in further down.
vec3 homeGround(vec2 p, float dist, vec3 d, float px, vec3 water, float low)
{
    float lod = max(log2(px * 512.0 / landHalf), 0.0);
    // The mountains stand up towards the eye.
    vec2 way = d.xz * dist / max(altitude, 1.0), q = p;
    for (int i = 0; i < 2; i++) q = p - way * max(textureLod(landTex, q / landHalf * 0.5 + 0.5, lod).a, 0.0);
    vec2 uv = q / landHalf * 0.5 + 0.5; float e = 1.0 / 1024.0 * max(exp2(lod), 1.0);
    vec4 g = textureLod(landTex, uv, lod);
    vec3 N = normalize(vec3(textureLod(landTex, uv - vec2(e, 0.0), lod).a - textureLod(landTex, uv + vec2(e, 0.0), lod).a, 4.0 * e * landHalf,
                            textureLod(landTex, uv - vec2(0.0, e), lod).a - textureLod(landTex, uv + vec2(0.0, e), lod).a));
    float off = q.x - (73.5 + 9.0 * sin(q.y * 0.021) + 5.0 * sin(q.y * 0.057 + 2.0) + 40.0 * sin(q.y * 0.0021));
    float big = mix(noise(q * 0.021) * 0.6 + noise(q * 0.077) * 0.4, 0.5, smoothstep(6.0, 30.0, px));
    vec3 albedo = pow(g.rgb, vec3(2.2)) * (0.62 + 0.62 * big);
    albedo = mix(albedo, vec3(0.46, 0.38, 0.26), (1.0 - smoothstep(13.0, 20.0 + px, -off)) * step(off, 0.0));
    vec3 land = albedo * (sunLin * max(dot(N, sunDir), 0.0) + mix(ambDownLin, ambUpLin, 0.5 + 0.5 * N.y));
    if (low > 0.0) water = mix(water, seaLike(off, d), low);
    return mix(pow(max(land, 0.0), vec3(1.0 / 2.2)), water, smoothstep(-0.5 * px, 0.5 * px + 1.0, off));
}

vec3 planet(vec2 p, float dist, float sunUp, vec3 d)
{
    // p in world units; detail fades with grazing distance to avoid shimmer.
    float lod = exp(-dist / 90000.0);
    float px = dist * tanF * 2.0 / resolution.y / sqrt(max(-d.y, 0.02));
    vec3 c = groundCol;
    float light = mix(0.10, 1.0, 1.0 - night) * (0.35 + 0.65 * sunUp);

    if (world == 0)
    {
        c *= 0.55 + 0.45 * fbmL(p / 5200.0, 5, px / 5200.0) + 0.45 * smoothstep(0.35, 0.65, fbmL(p / 42000.0 + 3.0, 4, px / 42000.0));
        c += c * craters(p / 7000.0, px / 7000.0);
        return c * light * 1.15;
    }
    if (world == 1)
    {
        float n = fbmL(p / 7000.0, 5, px / 7000.0), m = fbm(p / 21000.0 + 4.0, 3);
        c = mix(c * 0.55, c * 1.25, smoothstep(0.30, 0.72, n));
        c = mix(c, vec3(0.42, 0.26, 0.19), smoothstep(0.52, 0.70, m) * 0.7);
        c += c * craters(p / 9000.0, px / 9000.0) * 0.5;
        float dust = smoothstep(0.55, 0.80, fbm(p / 16000.0 + vec2(time * 0.003, 9.0), 4));
        return mix(c, vec3(0.86, 0.62, 0.44), dust * 0.45) * light;
    }

    float coast = fbm(p / 14000.0 + vec2(2.35, 1.15), 5) - 0.535 - 0.10 * exp(-dot(p, p) / 9e6);
    // Around the launch site it has to match the real coast: sea downrange.
    float bays = (fbm(vec2(p.y / 2300.0 + 4.0, p.x / 5200.0), 5) - 0.5) * 5200.0 * smoothstep(500.0, 5500.0, abs(p.y));
    float here = (p.x - 74.0 - 40.0 * sin(p.y * 0.0021) - bays) / 3000.0;
    coast = mix(coast, clamp(here, -0.08, 0.08), exp(-dot(p, p) / 1.6e8));
    float land = smoothstep(0.012, -0.012, coast);
    vec3 grass = mix(c, vec3(0.50, 0.46, 0.30), smoothstep(0.35, 0.65, fbm(p / 5200.0 + 7.0, 4)));
    vec3 sea = (world == 2) ? vec3(0.05, 0.16, 0.31) : vec3(0.04, 0.24, 0.27);
    sea = mix(sea, sea * 2.4 + 0.06, smoothstep(0.05, 0.0, coast) * 0.6);
    vec3 r = reflect(d, vec3(0, 1, 0));
    float glint = pow(max(dot(r, sunDir), 0.0), 60.0) * 0.9 + pow(max(dot(r, sunDir), 0.0), 6.0) * 0.14;
    // From space everything is a little brighter and bluer; on the way down it takes on the colours of the real ground and sea.
    float near = landHalf > 0.0 ? 1.0 - smoothstep(3500.0, 9000.0, altitude) : 0.0;
    vec3 water = (sea + sunTint * glint * (1.0 - night)) * light, field = grass * light;
    if (near > 0.0) field = mix(field, grassLike(p, px), near);
    vec3 surf = mix(near > 0.0 ? mix(water, seaLike(coast * 3000.0, d), near) : water, field, land);

    // The launch site itself, as it really looks.
    float home = landHalf > 0.0 ? 1.0 - smoothstep(0.66, 0.97, length(p) / landHalf) : 0.0;
    if (home > 0.0) surf = mix(surf, homeGround(p, dist, d, px, water, near), home);

    // City lights on the night side.
    if (night > 0.02 && land > 0.01) surf += cityLights(p, px) * 1.5 * land * night * mix(1.0, lod, 0.6);

    // The clouds are not on the ground but above it: where the ray meets them.
    float toLayer = dist * min(450.0 / max(altitude, 1.0), 1.0);
    vec2 over = p - d.xz * toLayer, toLight = normalize(sunDir.xz + 1e-4);
    float small = cloudHere(over), flat_ = 1.0 - clamp(sunDir.y, 0.0, 1.0);
    // Close by they are drawn as real clouds instead.
    float painted = 1.0 - nearClouds.x * (1.0 - smoothstep(0.55, 0.95, dist / max(nearClouds.y, 1.0)));
    if (small > 0.003)
    {
        // At a flat angle a pixel covers a long strip: without this the pattern would show up as a grid.
        float strip = max(px, 0.9 * px / sqrt(max(-d.y, 0.004)));
        float thick = puffs(over, strip), above = puffs(p + toLight * min(450.0 * flat_ / max(sunDir.y, 0.15), 1500.0), strip * 2.0);
        surf *= 1.0 - 0.55 * painted * small * (1.0 - exp(-max(above, 0.0) * 9.0)) * (1.0 - night);
        float body = 1.0 - exp(-max(thick, 0.0) * 13.0);
        float lit = clamp(0.94 + 0.40 * (thick - puffs(over + toLight * (70.0 + 150.0 * flat_), strip)), 0.62, 1.10);
        surf = mix(surf, mix(vec3(0.62, 0.70, 0.86), vec3(1.0, 1.0, 1.01), smoothstep(0.45, 0.95, lit)) * lit * light, body * painted * 0.96);
        if (small > 0.997) return surf;
    }

    // Further out: cloud systems with a soft shadow offset.
    vec2 w = p + vec2(time * 1.2, 0.0);
    float cover = mix(0.51, 0.31, max(overcast, nearClouds.z));
    vec2 toSun = normalize(sunDir.xz + 1e-4);
    float here2 = cloudBank(w, 9, px) - cover, deep = max(here2, 0.0);
    float cl = 1.0 - exp(-deep * deep * 260.0 - deep * 5.0), far = 1.0 - small;
    cl *= far;
    // The side towards the sun is bright, the far side and the thick middle are greyer.
    float low = 1.0 - clamp(sunDir.y, 0.0, 1.0);
    float slope = here2 - (cloudBank(w + toSun * (150.0 + 260.0 * low), 7, px) - cover);
    float cast = max(cloudBank(w + toSun * (420.0 + 900.0 * low), 6, px) - cover, 0.0);
    surf *= 1.0 - 0.55 * far * (1.0 - exp(-cast * 16.0)) * (1.0 - cl) * (1.0 - night);
    float shade = clamp(0.80 + 2.4 * slope - 0.35 * smoothstep(0.05, 0.40, deep), 0.42, 1.10);
    // Thin high streaks over everything.
    float veil = smoothstep(0.50, 0.85, fbmL(vec2(w.x / 2.2 + w.y * 0.4, w.y) / 6400.0 + 31.0, 4, px / 6400.0)) * 0.16 * far;
    vec3 tint = mix(vec3(0.62, 0.70, 0.86), vec3(1.0, 1.0, 1.01), smoothstep(0.45, 0.95, shade));
    surf = mix(surf, vec3(0.93, 0.96, 1.0) * light, veil * (1.0 - cl));
    return mix(surf, tint * shade * light, cl * 0.96);
}

void main()
{
    vec2 q = vec2(fragTexCoord.x, 1.0 - fragTexCoord.y) * 2.0 - 1.0;
    vec3 d = normalize(camF + camR * q.x * tanF * resolution.x / resolution.y + camU * q.y * tanF);

    float h = max(altitude, 1.0) / RADIUS;
    float b = d.y * (1.0 + h);
    float c = h * (2.0 + h);
    float disc = b * b - c;
    bool hit = b < 0.0 && disc > 0.0 && world >= 0;

    float dens = exp(-max(altitude, 0.0) / SCALE_H) * atm;
    float sunUp = clamp(sunDir.y * 2.6, 0.0, 1.0);
    vec3 col = vec3(0.0);
    float od;                                     // how much air this ray crosses

    if (hit)
    {
        float t = -b - sqrt(disc);
        float dist = t * RADIUS;
        vec2 at = d.xz * dist + camXZ;
        if (travel.z < 0.999) col = planet(at + vec2(travel.x, 0.0), dist, sunUp, d);
        if (travel.z > 0.001) col = mix(col, planet(at + vec2(travel.y, 0.0), dist, sunUp, d), travel.z);
        float slope = max(-d.y, 0.02);
        od = atm * (1.0 - exp(-max(altitude, 0.0) / SCALE_H)) * 0.20 / (slope + 0.05);
        od += dens * dist / 14000.0;
    }
    else
    {
        if (d.y >= 0.0) od = dens * 2.2 / (d.y + 0.16);
        else
        {
            float ha = ((1.0 + h) * sqrt(max(1.0 - d.y * d.y, 0.0)) - 1.0) * RADIUS;
            od = atm * 13.75 * exp(-max(ha, 0.0) / SCALE_H);
        }
    }

    float a = 1.0 - exp(-od);
    float mu = max(dot(d, sunDir), 0.0);
    vec3 air = mix(zenithCol, horizonCol, smoothstep(1.2, 13.0, od));
    // From space the limb is a thin saturated line rather than a pale haze.
    float space = smoothstep(500.0, 3500.0, altitude);
    vec3 limb = (world == 1) ? vec3(0.80, 0.52, 0.36) : (world == 3 ? vec3(0.30, 0.75, 0.72) : vec3(0.32, 0.60, 1.0));
    air = mix(air, limb * mix(0.12, 1.0, 1.0 - night) * (0.75 + 0.5 * a), space * 0.85);
    float halo = pow(mu, 8.0) * 0.30 + pow(mu, 90.0) * 0.45;
    air += sunTint * halo * (1.0 - overcast) * (1.0 - 0.75 * night) * (1.0 - 0.6 * space);

    if (!hit)
    {
        float vis = clamp(max(1.0 - a * 1.25, night * 0.85), 0.0, 1.0) * (1.0 - 0.95 * overcast * dens);
        if (vis > 0.01)
        {
            float band = exp(-pow(dot(d, normalize(vec3(0.35, 0.55, 0.76))) * 3.2, 2.0));
            float milky = band * (0.35 + 0.65 * fbm(d.xy * 6.0 + d.z * 3.0, 4));
            col += (vec3(0.95, 0.97, 1.0) * stars(d) + vec3(0.055, 0.060, 0.085) * milky) * vis;
        }
        // Earth hanging over the lunar horizon.
        if (world == 0)
        {
            vec3 ed = normalize(vec3(0.62, 0.33, -0.71));
            vec3 er = normalize(cross(vec3(0, 1, 0), ed)), eu = cross(ed, er);
            vec2 e = vec2(dot(d, er), dot(d, eu)) / 0.055;
            float r2 = dot(e, e);
            if (r2 < 1.0 && dot(d, ed) > 0.0)
            {
                vec3 n = vec3(e, sqrt(1.0 - r2));
                float li = max(dot(n, normalize(vec3(0.6, 0.5, 0.65))), 0.0);
                float cl = smoothstep(0.45, 0.72, fbm(e * 2.6 + n.z, 5));
                vec3 s = mix(vec3(0.06, 0.20, 0.48), vec3(0.24, 0.34, 0.16), smoothstep(0.52, 0.58, fbm(e * 1.7 + 3.0, 4)));
                col = mix(s, vec3(1.0), cl * 0.85) * li * 1.2 + vec3(0.25, 0.5, 1.0) * pow(1.0 - n.z, 3.0) * li;
            }
            else if (dot(d, ed) > 0.0) col += vec3(0.20, 0.42, 0.95) * exp(-(sqrt(r2) - 1.0) * 14.0) * 0.4;
        }
    }

    vec3 starry = col;
    col = mix(col, air, a * mix(1.0, 0.86, float(hit) * space));

    // High, thin ice clouds, combed out by the wind.
    if (!hit && world >= 2 && d.y > 0.015 && altitude < 1500.0)
    {
        vec2 c = d.xz / (d.y + 0.10) * 1.15 + camXZ * 0.00012 + vec2(time * 0.0016, 0.0);
        c += 0.35 * vec2(noise(c * 1.3), noise(c * 1.3 + 9.0));
        float veil = fbm(vec2(c.x * 0.55 + c.y * 0.35, c.y * 2.3 - c.x * 0.9), 6);
        float tufts = fbm(c * 3.1 + 20.0, 4);
        float ci = smoothstep(0.50, 0.86, veil * 0.78 + tufts * 0.32) * smoothstep(0.30, 0.62, noise(c * 0.55 + 3.0) + 0.12);
        ci *= smoothstep(0.015, 0.16, d.y) * (1.0 - smoothstep(700.0, 1500.0, altitude)) * (1.0 - overcast);
        vec3 lit = mix(mix(horizonCol, vec3(1.0), 0.55), sunTint, 0.35) * mix(1.0, 0.16, night) + sunTint * pow(mu, 12.0) * 0.45 * (1.0 - night);
        col = mix(col, lit, ci * 0.62);
    }

    if (!hit) col += starry * night * a * 0.85 * (1.0 - overcast) * smoothstep(0.0, 0.25, d.y);
    if (!hit)
    {
        float size = (night > 0.5) ? 0.99985 : 0.99990;
        float disk = smoothstep(size, size + 0.00004, dot(d, sunDir));
        float clear = 1.0 - 0.97 * overcast * min(dens * 2.0, 1.0);
        col += sunTint * disk * ((night > 0.5) ? 1.3 : 9.0) * clear;
        float g = pow(mu, 900.0) * 1.1 + pow(mu, 160.0) * 0.20;
        col += sunTint * g * clear * ((night > 0.5) ? 0.18 : 1.0);
    }

    // Break up gradient banding.
    col += (hash(gl_FragCoord.xy) - 0.5) / 255.0;
    finalColor = vec4(max(col, 0.0), 1.0);
}
)GLSL";

// ---------------------------------------------------------------------------
// Sprites. texcoord packs the position inside the quad (fraction part) with the
// puff shape (x) and a rotation step (y), see sprites in renderer.cpp.
// ---------------------------------------------------------------------------
const char *SPRITE_VS = R"GLSL(
#version 330
in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec4 vertexColor;
in vec3 vertexNormal;        // smoke: share of the sun and of the sky that gets through to it
uniform mat4 mvp;
out vec3 vPos;
out vec2 vUV;
out vec4 vCol;
out vec2 vOpen;
void main()
{
    vOpen = vertexNormal.xy;
    vPos = vertexPosition;
    vUV = vertexTexCoord;
    vCol = vertexColor;
    gl_Position = mvp * vec4(vertexPosition, 1.0);
}
)GLSL";

const char *SMOKE_FS = R"GLSL(
#version 330
in vec3 vPos;
in vec2 vUV;
in vec4 vCol;
uniform sampler2D texture0;
uniform vec3 camR;
uniform vec3 camU;
uniform vec3 camF;
uniform vec3 sunDir;
uniform vec3 sunCol;
uniform vec3 ambUp;
uniform vec3 ambDown;
uniform vec4 lightPos[4];
uniform vec3 lightCol[4];
uniform sampler2D sceneDepth;  // g = distance of the solid scene behind
uniform vec2 resolution;
uniform float softOn;
uniform sampler2D veilTex;     // clouds between here and the ground
uniform float veil;
uniform float veilBelow;
uniform vec3 camPos;
in vec2 vOpen;
uniform sampler3D shapeTex;    // the lumps and curls the clouds are carved from
uniform sampler3D detailTex;
uniform float originY;
uniform float rich;            // 1 = with those
uniform float time;
uniform float murk;            // a dust storm swallows it with the distance
out vec4 finalColor;
void main()
{
    vec2 id = floor(vUV * 0.5);
    vec2 l = (vUV - 2.0 * id) * 2.0 - 1.0;
    float r2 = dot(l, l);
    if (r2 >= 1.0) discard;

    float a = id.y * 0.0982;
    mat2 rot = mat2(cos(a), sin(a), -sin(a), cos(a));
    vec2 cell = vec2(mod(id.x, 2.0), floor(id.x * 0.5));
    vec4 t = texture(texture0, (cell + (rot * l) * 0.49 + 0.5) * 0.5);
    float dens = t.a, lump = 0.5;
    vec2 rise = vec2(0.0);
    if (rich > 0.5)
    {
        // Lumps that stay where they are in the air and are the same for every puff around: so many puffs grow together
        // into one cloud that boils, instead of a heap of balls.
        vec3 q = vPos + vec3(0.0, originY - time * 0.55, 0.0);
        float a1 = texture(shapeTex, q / 21.0).r, a2 = texture(detailTex, q / 9.0 + a1 * 0.12).r;
        lump = a1 * 0.62 + a2 * 0.38;
        float eat = 0.66 * (1.0 - lump);
        dens = clamp((t.a - eat * (1.15 - 0.55 * t.a)) / (1.0 - eat) * 1.20, 0.0, 1.0);
        dens *= mix(dens, 1.0, 0.55) * smoothstep(0.16, 0.74, (1.0 - r2) * 0.95 + (lump - 0.5) * 1.5);       // torn towards the edge, or a lone puff is a ball
        vec2 px = vec2(length(dFdx(vPos)), length(dFdy(vPos)));
        rise = clamp(vec2(dFdx(lump), dFdy(lump)) / max(px, vec2(1e-4)) * 1.5, -1.2, 1.2) * (1.0 - smoothstep(0.10, 0.45, px.x));
    }
    float alpha = dens * vCol.a;
    if (softOn > 0.5)   // melt into whatever the puff touches instead of cutting a hard line
        alpha *= clamp((texture(sceneDepth, gl_FragCoord.xy / resolution).g - dot(vPos - camPos, camF)) / 1.6, 0.0, 1.0);
    if (veil > 0.5 && vPos.y < veilBelow) alpha *= 1.0 - texture(veilTex, gl_FragCoord.xy / resolution).a;
    if (alpha < 0.004) discard;

    // Treat the puff as a lumpy ball so the sun gives it a bright and a dark side.
    vec2 bump = transpose(rot) * (t.rg * 2.0 - 1.0);
    vec3 nv = normalize(vec3(l * 0.9 + bump * 0.40 - rise, sqrt(1.0 - r2) + 0.30));
    vec3 N = camR * nv.x + camU * nv.y - camF * nv.z;

    float wrap = max(dot(N, sunDir) * 0.62 + 0.38, 0.0);
    float through = pow(max(dot(camF, sunDir), 0.0), 6.0) * (1.0 - t.a) * 0.9;
    // Deep inside a cloud only light that has bounced around arrives, from all sides and so without much colour of its own.
    vec3 round_ = mix(ambDown, ambUp, 0.5 + 0.5 * N.y) * 1.35;
    round_ = mix(round_, vec3(dot(round_, vec3(0.30, 0.55, 0.15))), 0.40 + 0.35 * (1.0 - vOpen.x)) * mix(0.50, 1.0, vOpen.y);
    vec3 light = sunCol * ((wrap * 0.80 + through) * vOpen.x + 0.16 * (1.0 - vOpen.x) * (0.4 + 0.6 * vOpen.y)) + round_;
    vec3 fire = vec3(0.0);
    for (int i = 0; i < 4; i++)
    {
        if (lightPos[i].w <= 0.0) continue;
        vec3 L = lightPos[i].xyz - vPos;
        float d2 = dot(L, L), R2 = lightPos[i].w * lightPos[i].w;
        vec3 f = lightCol[i] * (dot(N, normalize(L)) * 0.42 + 0.58) / (1.0 + 16.0 * d2 / R2) * 0.8;
        fire += mix(f, vec3(dot(f, vec3(0.34, 0.46, 0.20))), 0.45 * smoothstep(0.02, 0.25, d2 / R2));       // white again once it has gone through a lot of steam
    }
    light *= mix(1.0, 0.42 + 0.98 * lump, rich);         // less gets into the folds
    // Close to the engines it glows, but the billows keep their shape.
    light += fire * mix(0.45, 1.0, vOpen.y) / (1.0 + 0.75 * max(fire.r, max(fire.g, fire.b)));
    vec3 c = pow(vCol.rgb, vec3(2.2)) * light;
    finalColor = vec4(pow(max(c, 0.0), vec3(1.0 / 2.2)), alpha * exp(-length(camPos - vPos) * murk));
}
)GLSL";

const char *GLOW_FS = R"GLSL(
#version 330
in vec3 vPos;
in vec2 vUV;
in vec4 vCol;
uniform sampler2D texture0;
uniform sampler3D shapeTex;    // the lumps and curls the clouds are carved from
uniform sampler3D detailTex;
uniform float rich;            // 1 = with those
uniform float time;
uniform float gain;
uniform sampler2D veilTex;     // clouds between here and the ground
uniform vec2 resolution;
uniform float veil;
uniform float veilBelow;
out vec4 finalColor;
void main()
{
    vec2 id = floor(vUV * 0.5);
    vec2 l = (vUV - 2.0 * id) * 2.0 - 1.0;
    float r2 = dot(l, l);
    if (r2 >= 1.0) discard;
    float k = (1.0 - r2);
    vec3 tint = vec3(1.0);
    k = k * k * (0.35 + 0.65 * exp(-r2 * 7.0));
    if (id.x > 3.5) { }                             // smooth light source
    else
    {
        float a = id.y * 0.0982;                    // ragged flame
        mat2 rot = mat2(cos(a), sin(a), -sin(a), cos(a));
        vec2 cell = vec2(mod(id.x, 2.0), floor(id.x * 0.5));
        k = texture(texture0, (cell + (rot * l) * 0.49 + 0.5) * 0.5).a * (0.4 + k);
        if (rich > 0.5)
        {
            // Torn by the air it burns in: long tongues that run the way it flies, never the same twice.
            vec3 q = vec3(l.x * 0.34, l.y * 0.17 - time * 0.55, id.y * 0.137 + id.x * 0.31);
            float n = texture(shapeTex, q).r * 0.60 + texture(detailTex, q * 2.3 + vec3(0.0, -time * 0.8, 0.0)).r * 0.40;
            k *= 1.75 * smoothstep(0.26, 0.80, n + 0.46 - 0.80 * r2);
            tint = mix(vec3(1.0, 0.66, 0.46), vec3(1.0, 1.12, 1.30), smoothstep(0.15, 0.95, k));       // hottest in the thick of it
        }
    }
    if (veil > 0.5 && vPos.y < veilBelow) k *= 1.0 - texture(veilTex, gl_FragCoord.xy / resolution).a;
    finalColor = vec4(vCol.rgb * tint * gain * k * vCol.a, 1.0);
}
)GLSL";

// ---------------------------------------------------------------------------
// Exhaust: marched through in 3D. The shape comes from the pressures, see nozzle.h
// ---------------------------------------------------------------------------
const char *PLUME_FS = R"GLSL(
#version 330
uniform float dice;           // a different pattern of noise every frame, when frames are put together
in vec3 vPos;
uniform sampler3D shapeTex;
uniform sampler3D detailTex;
uniform sampler2D depthTex;
uniform vec2 clip;           // near, far
uniform vec2 resolution;
uniform vec3 camPos;
uniform vec3 camDir;
uniform vec3 at;             // middle of the engine exits
uniform vec3 axis;           // where the gas goes
uniform vec3 sideX;          // the engine layout: its x and z
uniform vec3 sideZ;
uniform float len;
uniform float time;
uniform float seed;
uniform float thr;
uniform vec4 shape;          // the whole cluster: radius, the one it settles at, slope at the start, spreading by mixing
uniform vec4 gas;            // 1 = nothing around it, oxygen to burn in, splash, how far the jets stay apart
uniform vec2 fan;            // in a vacuum: widest angle, sharpness
uniform vec2 cone;           // the space it is in: radius at the engines, slope
uniform vec4 ringA[3];       // engines, number of the first, distance from the axis, angle of the first
uniform vec4 ringB[3];       // radius of the bell, the one it settles at, slope, length of a shock cell
uniform float ringC[3];      // strength of the shocks
uniform ivec2 lit;           // 17 and 16 engines, one bit each
uniform float load;          // how many jets the eye looks through
out vec4 finalColor;

// Edge of a jet: starts out with the slope of the gas at the lip and settles at the radius where
// it is as thin as the air.
float edge(float z, float r0, float r1, float slope)
{
    float g = r1 - r0;
    return r0 + g * (1.0 - exp(-z * abs(slope) / max(abs(g), 1e-3)));
}
void main()
{
    vec3 d = normalize(vPos - camPos), o = camPos - at;
    float oz = dot(o, axis), dz = dot(d, axis);
    vec3 op = o - axis * oz, dp = d - axis * dz;

    // The part of the ray inside the cone that holds the flame.
    float t0 = 0.0, t1 = 1e5;
    if (abs(dz) < 1e-5) { if (oz < 0.0 || oz > len) discard; }
    else { float a = -oz / dz, b = (len - oz) / dz; t0 = max(t0, min(a, b)); t1 = min(t1, max(a, b)); }
    float r0 = cone.x + cone.y * oz;
    float A = dot(dp, dp) - cone.y * cone.y * dz * dz, B = dot(op, dp) - cone.y * dz * r0, C = dot(op, op) - r0 * r0;
    float disc = B * B - A * C;
    if (A > 1e-6)
    {
        if (disc <= 0.0) discard;
        float q = sqrt(disc);
        t0 = max(t0, (-B - q) / A); t1 = min(t1, (-B + q) / A);
    }
    else if (A < -1e-6 && disc > 0.0)
    {
        float q = sqrt(disc), a = (-B + q) / A, b = (-B - q) / A;       // outside between these two
        if (t0 < a) t1 = min(t1, a); else t0 = max(t0, b);
    }
    // Up to whatever stands in the way.
    float w = texture(depthTex, gl_FragCoord.xy / resolution).r * 2.0 - 1.0;
    t1 = min(t1, 2.0 * clip.x * clip.y / (clip.y + clip.x - w * (clip.y - clip.x)) / max(dot(d, camDir), 0.05));
    if (t1 <= t0) discard;

    float thin = gas.x, burn = gas.y;
    float spin = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))) + dice);
    float least = (t1 - t0) / mix(44.0, 20.0, thin), stride = mix(0.16, 0.42, thin), t = t0;       // out there it is smooth
    float z0 = shape.x / max(tan(fan.x * 0.24), 0.05);                  // the point the gas seems to come from
    float outer = 0.0;                                                  // nothing of a single jet gets further from the axis than this
    for (int k = 0; k < 3; k++) if (ringA[k].x > 0.5) outer = max(outer, ringA[k].z + 1.9 * max(ringB[k].x, ringB[k].y));
    vec3 hot  = mix(vec3(0.80, 0.80, 1.00), vec3(1.00, 0.86, 0.72), burn);
    vec3 near = mix(vec3(0.40, 0.44, 1.00), vec3(1.00, 0.56, 0.42), burn);
    vec3 far  = mix(vec3(0.24, 0.27, 0.80), vec3(1.00, 0.36, 0.10), burn);
    vec3 sum = vec3(0.0);
    for (int i = 0; i < 46 && t < t1; i++)
    {
        float zz = oz + dz * t, E0 = edge(max(zz, 0.0), shape.x, shape.y, shape.z);
        float ds = max(least, stride * min(E0, 2.5 * shape.x));
        // Gas let go into nothing only changes with how far it has come: there the steps grow with the way.
        if (thin > 0.6) ds = max(ds, (thin - 0.6) * 0.62 * length(vec2(length(op + dp * t), max(zz, 0.0) + z0)));
        float s = t + ds * spin;
        t += ds;
        if (s > t1) { ds *= 0.5; s = t1; }
        float z = oz + dz * s;
        if (z < 0.0 || z > len) continue;
        vec3 q = op + dp * s;
        float r = length(q), v = z / len;
        E0 = edge(z, shape.x, shape.y, shape.z);
        float E = E0 + shape.w * z + gas.z * 2.0 * shape.x * v * v;

        // Swirls carried along with the gas: small ones first, then bigger and bigger.
        vec2 c = vec2(dot(q, sideX), dot(q, sideZ)) / shape.x;
        float zr = z / shape.x;
        float swirl = 0.5;
        if (thin < 0.97)
            swirl = texture(shapeTex, vec3(c * 0.11 + seed, zr * 0.050 - fract(time * 0.83))).r * 0.6
                  + texture(detailTex, vec3(c * 0.17 - seed, zr * 0.105 - fract(time * 2.10))).r * 0.4;
        float x = r / E * (1.0 + (swirl - 0.5) * (0.35 + 1.5 * v) * (1.0 - 0.75 * thin));

        // The whole flame, held together by the air...
        float tail = pow(1.0 - v, 1.15), dim = pow(shape.x / E0, 0.9);
        float body = exp(-x * x * 1.9) * tail * (0.35 + 1.15 * swirl) * dim / (1.28 * E);
        float middle = exp(-x * x * 5.0) * pow(1.0 - smoothstep(0.0, 0.62, v), 1.5) * dim * dim / (0.8 * E);
        // ...or let go into nothing: density falls with the square of the distance, and with the angle.
        float zf = z + z0, ang = atan(r, zf);
        float cloud = pow(max(cos(min(ang / fan.x, 1.0) * 1.5708), 0.0), fan.y) * z0 * z0 / (zf * zf + r * r) / (0.9 * z0) * smoothstep(1.0, 0.45, v);
        float rim = exp(-pow((r / (E0 + 0.02 * z) - 0.97) * 6.0, 2.0)) * tail * dim / shape.x;     // the shock around a flame that fans out

        // The jet of every engine, as far as they are apart.
        float jet = 0.0, dia = 0.0, sheet = 0.0, hold = exp(-z / max(gas.w, 0.01));
        if (r < outer + 0.067 * z && z < 27.0 * max(gas.w, 0.01)) for (int k = 0; k < 3; k++)
        {
            if (ringA[k].x < 0.5) continue;
            float turn = 6.2831853 / ringA[k].x, a = atan(c.y, c.x) - ringA[k].w;
            float id = floor(a / turn + 0.5), an = id * turn + ringA[k].w;
            int bit = int(ringA[k].y + mod(id, ringA[k].x) + 0.5);
            if ((bit < 17 ? (lit.x >> bit) & 1 : (lit.y >> (bit - 17)) & 1) == 0) continue;
            float bell = ringB[k].x, J = edge(z, bell, ringB[k].y, ringB[k].z);
            float dj = length(c * shape.x - ringA[k].z * vec2(cos(an), sin(an))), f = dj / (J + 0.035 * z);
            float thinner = bell / J;
            jet += exp(-f * f * 2.4) * thinner * thinner / bell * hold;
            // Shock diamonds: the gas is pressed together and glows where the waves cross.
            float cell = z / ringB[k].w, ph = abs(fract(cell) - 0.5) * 2.0;
            float left = ringC[k] * exp(-cell * 0.26) * exp(-z / max(gas.w * 5.0, 0.01));
            dia += smoothstep(0.62, 0.0, dj / J * 0.9 + ph * 1.25) * left / bell * thinner;
            sheet += exp(-pow((dj / J - ph) * 9.0, 2.0)) * step(dj, J) * left / bell * thinner;
        }
        jet /= load; dia /= load; sheet /= load;

        vec3 col = mix(near, far, smoothstep(0.05, 0.75, v)) * body * (0.55 + 0.42 * burn) * (1.0 - thin);
        col += hot * middle * mix(1.15, 0.34, burn) * (1.0 - thin);
        col += (near * 0.95 + hot * 0.80 * exp(-zr * 0.30)) * cloud * thin;
        col += hot * jet * mix(0.62, 0.40, burn);
        col += mix(vec3(0.72, 0.70, 1.0), vec3(1.0, 0.90, 0.84), burn) * (dia * mix(1.05, 1.75, burn) + sheet * mix(0.16, 0.34, burn));
        col += vec3(0.42, 0.50, 1.0) * rim * 0.10 * smoothstep(1.2, 3.0, shape.y / shape.x) * (1.0 - 0.6 * thin);
        sum += col * ds * smoothstep(0.0, 0.12, z / shape.x + 0.04) * mix(0.35, 1.0, smoothstep(0.0, 6.0, s));      // do not blind the cameras on the hull
    }
    // Many engines in thick air are far too bright to look into; a little darker, the shocks can be seen.
    float flick = (0.95 + 0.05 * sin(time * 61.0 + seed * 5.0)) * mix(1.0, 0.50, burn * clamp((load - 1.0) / 4.0, 0.0, 1.0));
    sum = mix(sum, sum * sum / (sum + 0.45), 0.55 * burn);
    finalColor = vec4(sum * flick * (0.35 + 0.65 * thr), 1.0);
}
)GLSL";
// The glowing air around the ship is marched through in 3D: a thin shock standing off the
// windward side, hot gas squeezed under it, and a wake torn off the edges and swept back.
// Light at the edges, and lines that run up the hull.
const char *HOLO_FS = R"GLSL(
#version 330
in vec3 vPos;
in vec3 vNrm;
in vec3 vLocal;
uniform vec4 colDiffuse;
uniform vec3 eye;
uniform float time;
uniform float strength;
out vec4 finalColor;
void main()
{
    vec3 V = normalize(eye - vPos), N = normalize(vNrm);
    float edge = pow(1.0 - abs(dot(N, V)), 2.4);
    float lines = 0.72 + 0.28 * sin(vLocal.y * 24.0 - time * 6.0);
    float sweep = exp(-9.0 * fract(time * 0.45 - vLocal.y * 0.055));
    vec3 c = colDiffuse.rgb * colDiffuse.rgb;
    finalColor = vec4(c * (0.10 + 1.55 * edge + 0.35 * sweep) * lines, strength);
}
)GLSL";

const char *PLASMA_FS = R"GLSL(
#version 330
uniform float dice;           // a different pattern of noise every frame, when frames are put together
in vec3 vPos;
uniform sampler3D shapeTex;
uniform sampler3D detailTex;
uniform vec3 camPos;
uniform vec3 centre;         // of the hull
uniform vec3 hullDir;
uniform vec3 flight;         // direction of travel
uniform float halfLen;
uniform float reach;         // radius of the space it fills, around centre - flight * reach * 0.7
uniform float time;
uniform float heat;
out vec4 finalColor;

const float R = 0.95;

void main()
{
    vec3 d = normalize(vPos - camPos), o = camPos - centre;
    // Only the ball that holds the glow.
    vec3 m = o + flight * reach * 0.7;
    float b = dot(m, d), disc = b * b - dot(m, m) + reach * reach;
    if (disc <= 0.0) discard;
    float t0 = max(-b - sqrt(disc), 0.0), t1 = -b + sqrt(disc);
    if (t1 <= t0) discard;

    vec3 side = normalize(cross(hullDir, flight) + vec3(0.0, 0.0, 1e-4));
    float seg = halfLen - R;
    // The hull rarely meets the wind square on. Seen along the flight it is only this long, and it leans by that much.
    float along = dot(hullDir, flight), broad = sqrt(max(1.0 - along * along, 0.0025)), lean = along / broad;
    vec3 over = (hullDir - flight * along) / broad;
    float spread = max((halfLen - 0.4) * broad, 1.3);
    float spin = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))) + dice);
    vec3 sum = vec3(0.0);
    float t = t0 + 0.55 * spin;
    for (int i = 0; i < 90 && t < t1; i++)
    {
        vec3 p = o + d * t;
        float x = dot(p, hullDir), u = dot(p, flight), s = dot(p, side);
        vec3 q = p - hullDir * clamp(x, -seg, seg);
        float r = length(q), gap = r - R;
        if (gap < -0.12) break;                                  // the hull hides the rest
        float ds = clamp(abs(gap) * 0.25, 0.14, 0.60 + 0.05 * max(gap - 3.0, 0.0));

        float face = dot(q, flight) / max(r, 0.01);              // 1 = straight into the wind
        float wind = smoothstep(-0.30, 0.65, face);
        float off = 0.30 + 0.30 * (1.0 - max(face, 0.0));        // the shock bends away at the sides
        float tip = 1.0 - 0.75 * smoothstep(halfLen - 2.2, halfLen + 0.4, abs(x));      // weaker around the ends
        float shock = exp(-pow((gap - off) / 0.20, 2.0)) * wind * tip;
        float layer = exp(-max(gap, 0.0) * 2.4) * wind * tip;

        float y = dot(p, over), back = max(clamp(y, -seg * broad, seg * broad) * lean - u, 0.0), w = 1.05 + 0.050 * back;
        float run = fract(time * 0.31);
        float n = texture(shapeTex, vec3(y * 0.050, s * 0.075, u * 0.022 + run)).r;
        float xx = y + (n - 0.5) * (0.6 + 0.42 * back);          // the further back, the more it wanders
        float e = texture(detailTex, vec3(xx * 0.085, s * 0.12, u * 0.042 + run * 3.0)).r;
        float torn = smoothstep(0.42, 0.95, n * 0.55 + e * 0.50);
        shock *= 0.65 + 0.6 * e; layer *= 0.55 + 0.8 * n;
        float across = exp(-pow(s / w, 2.0) * 1.3);
        float rim = exp(-pow((abs(s) - w) / 0.35, 2.0)) * exp(-back * 0.35);     // sheets coming off the edges
        float half_ = spread * (0.30 + 0.70 * exp(-back * 0.11));
        float ends = exp(-pow(abs(xx) / half_, 3.0));
        float len = (4.0 + 17.0 * heat) * (0.45 + 1.1 * texture(shapeTex, vec3(y * 0.06, 0.37, run * 2.0)).r);
        float wake = smoothstep(0.2, 1.4, back) * exp(-back / len) * (across * 0.55 + rim) * ends * (0.16 + 1.9 * torn);

        vec3 c = vec3(1.0, 0.70, 0.52) * shock * 0.48 + vec3(1.0, 0.40, 0.17) * layer * 0.72;
        c += mix(vec3(1.0, 0.40, 0.20), mix(vec3(1.0, 0.28, 0.40), vec3(0.45, 0.22, 0.85), smoothstep(5.0, 15.0, back)),
                 smoothstep(0.5, 5.0, back)) * wake * 1.05;
        sum += c * ds * mix(0.35, 1.0, smoothstep(0.0, 9.0, t));      // do not blind the cameras on the hull
        t += ds;
    }
    float edge = heat * (0.80 + 0.70 * heat) * (0.95 + 0.05 * sin(time * 47.0));
    finalColor = vec4(sum * edge, 1.0);
}
)GLSL";
// ---------------------------------------------------------------------------
// Post processing
// ---------------------------------------------------------------------------
// Ambient occlusion: how much of the sky a point cannot see because of its
// surroundings. Output r = light left, g = distance.
const char *AO_FS = R"GLSL(
#version 330
uniform float dice;           // a different pattern of noise every frame, when frames are put together
in vec2 fragTexCoord;
uniform sampler2D texture0;  // depth buffer
uniform vec2 clip;           // near, far
uniform float tanF;
uniform float aspect;
out vec4 finalColor;
float lin(vec2 uv)
{
    float d = texture(texture0, uv).r * 2.0 - 1.0;
    return 2.0 * clip.x * clip.y / (clip.y + clip.x - d * (clip.y - clip.x));
}
vec3 at(vec2 uv) { float z = lin(uv); return vec3((uv * 2.0 - 1.0) * tanF * vec2(aspect, 1.0) * z, z); }
void main()
{
    vec2 uv = gl_FragCoord.xy / vec2(textureSize(texture0, 0)) * 2.0;
    vec3 P = at(uv);
    if (P.z > 450.0) { finalColor = vec4(1.0, P.z, 0.0, 1.0); return; }
    vec2 t = 2.0 / vec2(textureSize(texture0, 0));
    vec3 l = P - at(uv - vec2(t.x, 0)), r = at(uv + vec2(t.x, 0)) - P;
    vec3 d = P - at(uv - vec2(0, t.y)), u = at(uv + vec2(0, t.y)) - P;
    vec3 n = normalize(cross(abs(l.z) < abs(r.z) ? l : r, abs(d.z) < abs(u.z) ? d : u));
    if (dot(n, P) > 0.0) n = -n;

    const float R = 1.5;                                   // reach in world units
    float px = min(R / (P.z * tanF * 2.0), 0.12);          // same, as a share of the screen
    if (px < t.y * 1.0) { finalColor = vec4(1.0, P.z, 0.0, 1.0); return; }
    float spin = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))) + dice) * 6.2832;
    float occ = 0.0;
    for (int i = 0; i < 11; i++)
    {
        float k = (float(i) + 0.5) / 11.0, a = spin + float(i) * 2.39996;
        vec3 v = at(uv + vec2(cos(a) / aspect, sin(a)) * px * k) - P;
        float vv = dot(v, v);
        float f = max(1.0 - vv / (R * R), 0.0);
        occ += f * f * max(dot(v, n) - 0.012 - P.z * 0.0012, 0.0) / (vv + 0.02) * sqrt(vv + 0.02);
    }
    float ao = clamp(1.0 - occ / 11.0 * 3.4, 0.0, 1.0);
    ao = mix(ao, 1.0, smoothstep(220.0, 450.0, P.z));
    finalColor = vec4(ao, P.z, 0.0, 1.0);
}
)GLSL";

const char *AO_BLUR_FS = R"GLSL(
#version 330
in vec2 fragTexCoord;
uniform sampler2D texture0;
uniform float apply;         // 1 = final pass, output a multiplier
out vec4 finalColor;
void main()
{
    vec4 c = texture(texture0, fragTexCoord);
    if (apply > 0.5) { finalColor = vec4(vec3(mix(1.0, c.r, 0.85)), 1.0); return; }
    vec2 t = 1.0 / vec2(textureSize(texture0, 0));
    float s = 0.0, w = 0.0;
    for (int y = -2; y <= 2; y++)
        for (int x = -2; x <= 2; x++)
        {
            vec2 q = texture(texture0, fragTexCoord + vec2(x, y) * t).rg;
            float k = exp(-abs(q.g - c.g) * 30.0 / (c.g + 4.0));
            s += q.r * k; w += k;
        }
    finalColor = vec4(s / w, c.g, 0.0, 1.0);
}
)GLSL";

const char *BLOOM_DOWN_FS = R"GLSL(
#version 330
in vec2 fragTexCoord;
uniform sampler2D texture0;
uniform float first;         // 1 = also keep only what is brighter than white
out vec4 finalColor;
void main()
{
    vec2 t = 1.0 / vec2(textureSize(texture0, 0));
    vec3 c = texture(texture0, fragTexCoord).rgb * 0.4;
    c += texture(texture0, fragTexCoord + t * vec2( 1.0,  1.0)).rgb * 0.15;
    c += texture(texture0, fragTexCoord + t * vec2(-1.0,  1.0)).rgb * 0.15;
    c += texture(texture0, fragTexCoord + t * vec2( 1.0, -1.0)).rgb * 0.15;
    c += texture(texture0, fragTexCoord + t * vec2(-1.0, -1.0)).rgb * 0.15;
    if (first > 0.5)
    {
        c = min(c, vec3(8.0));
        float b = max(max(c.r, c.g), c.b);
        c *= smoothstep(0.92, 1.7, b);
    }
    finalColor = vec4(c, 1.0);
}
)GLSL";

const char *BLOOM_UP_FS = R"GLSL(
#version 330
in vec2 fragTexCoord;
uniform sampler2D texture0;
uniform float gain;
out vec4 finalColor;
void main()
{
    vec2 t = 1.0 / vec2(textureSize(texture0, 0));
    vec3 c = texture(texture0, fragTexCoord).rgb * 4.0;
    c += (texture(texture0, fragTexCoord + vec2(t.x, 0.0)).rgb + texture(texture0, fragTexCoord - vec2(t.x, 0.0)).rgb
        + texture(texture0, fragTexCoord + vec2(0.0, t.y)).rgb + texture(texture0, fragTexCoord - vec2(0.0, t.y)).rgb) * 2.0;
    c += texture(texture0, fragTexCoord + t).rgb + texture(texture0, fragTexCoord - t).rgb
       + texture(texture0, fragTexCoord + vec2(t.x, -t.y)).rgb + texture(texture0, fragTexCoord + vec2(-t.x, t.y)).rgb;
    finalColor = vec4(c / 16.0 * gain, 1.0);
}
)GLSL";

// What the lens and the haze make of bright lights: shafts, ghosts, a streak. All of it is soft, so it is worked out
// at half the size of the picture.
const char *LENS_FS = R"GLSL(
#version 330
in vec2 fragTexCoord;
uniform sampler2D texture0;  // the bloom
uniform sampler2D sceneTex;
uniform float aspect;
uniform float dice;
uniform vec4 sun;            // xy = position (uv), z = strength of the light shafts, w = of the flare in the lens
uniform vec3 sunTint;
uniform float streak;        // bright lights draw a line across the lens in the dark
out vec4 finalColor;
// Light that bounces between the lenses: soft discs on the line from the sun through the middle.
vec3 ghosts(vec2 uv)
{
    vec2 a = vec2(aspect, 1.0), s = (sun.xy - 0.5) * a, p = (uv - 0.5) * a;
    float seen = 0.0;            // is something in front of it?
    for (int i = 0; i < 5; i++)
    {
        vec2 at = sun.xy + 0.008 * vec2(float(i == 1) - float(i == 2), float(i == 3) - float(i == 4)) / a;
        if (at == clamp(at, 0.0, 1.0)) seen += smoothstep(1.2, 5.0, dot(textureLod(sceneTex, at, 0.0).rgb, vec3(0.333))) * 0.2;
    }
    if (seen < 0.01) return vec3(0.0);
    vec3 sum = vec3(0.0);
    const vec4 spot[7] = vec4[7](vec4(0.55, 0.030, 0.55, 0.0), vec4(0.28, 0.060, 0.30, 0.2), vec4(-0.22, 0.022, 0.70, 0.5), vec4(-0.42, 0.095, 0.26, 0.7),
                                 vec4(-0.66, 0.045, 0.45, 0.1), vec4(-1.05, 0.150, 0.22, 0.6), vec4(-1.35, 0.060, 0.32, 0.9));
    for (int i = 0; i < 7; i++)
    {
        float r = length(p - s * spot[i].x) / spot[i].y;
        float disc = smoothstep(1.0, 0.86, r) * (0.35 + 0.65 * smoothstep(0.2, 1.0, r));
        sum += disc * spot[i].z * (0.55 + 0.45 * cos(6.2832 * (spot[i].w + vec3(0.0, 0.33, 0.67))));
    }
    float r = length(p - s);     // a faint ring around the sun
    vec3 rainbow = clamp(1.0 - abs((r - vec3(0.395, 0.380, 0.365)) / 0.016), 0.0, 1.0);
    sum += rainbow * 0.18;
    return sum * seen * 0.13;
}

void main()
{
    vec2 uv = fragTexCoord;
    float grain = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))) + dice);
    vec3 col = vec3(0.0);
    if (sun.z > 0.001)
    {
        // Light shafts: smear the glow of the sun outwards; whatever stands in front
        // of it leaves a dark streak.
        vec2 step1 = (sun.xy - uv) / 18.0;
        vec2 at = uv + step1 * grain;
        float k = 1.0;
        vec3 shaft = vec3(0.0);
        for (int i = 0; i < 18; i++)
        {
            shaft += min(textureLod(texture0, at, 0.0).rgb, vec3(1.6)) * k * step(0.0, at.x) * step(at.x, 1.0) * step(at.y, 1.0);
            at += step1; k *= 0.965;
        }
        vec2 away = (uv - sun.xy) * vec2(aspect, 1.0);
        col += shaft / 18.0 * sunTint * sun.z * exp(-dot(away, away) * 1.6);
    }
    if (sun.w > 0.001) col += ghosts(uv) * sunTint * sun.w;
    if (streak > 0.001)
    {
        vec3 line = vec3(0.0);
        for (int i = -14; i <= 14; i++)
        {
            float x = (float(i) + grain - 0.5) * 0.022;
            line += max(textureLod(texture0, vec2(uv.x + x, uv.y), 0.0).rgb - 1.1, 0.0) * exp(-abs(x) * 9.0);
        }
        col += min(line, vec3(24.0)) * vec3(0.30, 0.48, 1.0) * 0.011 * streak;
    }
    finalColor = vec4(col, 1.0);
}
)GLSL";
const char *COMPOSITE_FS = R"GLSL(
#version 330
in vec2 fragTexCoord;
uniform sampler2D texture0;
uniform sampler2D bloomTex;
uniform float bloomK;
uniform float time;
uniform float aspect;
uniform vec4 heat[4];        // xy = position (uv), z = strength, w = radius
uniform sampler2D lensTex;   // result of LENS_FS
uniform float lensOn;
uniform float glitch;        // bad reception on board, 0..1
uniform float lost;          // no picture at all
uniform vec4 ring;           // shock wave: centre (uv), radius (of the picture height), strength
uniform sampler2D meterTex;  // how bright the picture has been lately
uniform vec4 photo;          // brightness, filter, dark corners, focus blur
uniform float shape;         // black bars: width / height of what is left, 0 = none
uniform vec2 clip;           // near and far plane
uniform sampler2D depthTex;
out vec4 finalColor;

float hash(vec2 p) { return fract(sin(dot(p, vec2(12.9898, 78.233))) * 43758.5453); }

float distanceAt(vec2 p)
{
    float z = textureLod(depthTex, p, 0.0).r;
    return clip.x * clip.y / (clip.y - z * (clip.y - clip.x));
}
float circle(float d, float focus, float most) { return most * clamp(abs(d - focus) / max(d, 0.05) * 1.25 - 0.04, 0.0, 1.0); }

// Focus blur: what is in the middle of the picture, or closest to it, is sharp. Each pixel collects the light
// of the neighbours whose own circle of blur reaches it.
vec3 focused(vec2 uv)
{
    vec2 px = 1.0 / vec2(720.0 * aspect, 720.0);
    float focus = distanceAt(vec2(0.5));
    // Only sky or far country there: look for something close around it.
    for (int k = 1; k <= 8 && focus > 1500.0; k++)
        for (int i = 0; i < 12; i++) focus = min(focus, distanceAt(vec2(0.5) + 12.0 * float(k) * px * vec2(cos(float(i) * 0.5236), sin(float(i) * 0.5236))));
    for (int i = 0; i < 5; i++) focus = min(focus, distanceAt(vec2(0.5) + 6.0 * px * vec2(float(i == 1) - float(i == 2), float(i == 3) - float(i == 4))));
    float most = 17.0 * photo.w, d = distanceAt(uv), own = circle(d, focus, most);
    vec3 sum = texture(texture0, uv).rgb;
    float n = 1.0, r = 1.0;
    for (float a = 0.0; r < most; a += 2.39996)
    {
        vec2 at = uv + vec2(cos(a), sin(a)) * px * r;
        float di = distanceAt(at), ci = circle(di, focus, most);
        if (di > d) ci = min(ci, own * 2.0);
        sum += mix(sum / n, min(texture(texture0, at).rgb, vec3(12.0)), smoothstep(r - 0.6, r + 0.6, ci));
        n += 1.0; r += 1.0 / r;
    }
    return sum / n;
}

vec3 filtered(vec3 c, int k)
{
    float l = dot(c, vec3(0.299, 0.587, 0.114));
    vec3 s = c * c * (3.0 - 2.0 * c);
    if (k == 1) return mix(c, s, 0.25) * vec3(1.08, 1.0, 0.86) + vec3(0.020, 0.008, 0.0);
    if (k == 2) return mix(vec3(l), mix(c, s, 0.30), 0.82) * vec3(0.90, 0.99, 1.12) + vec3(0.0, 0.006, 0.020);
    if (k == 3) return mix(vec3(l), mix(c, s, 0.45), 1.08) * mix(vec3(0.80, 1.00, 1.12), vec3(1.10, 1.00, 0.86), smoothstep(0.12, 0.62, l));
    if (k == 4) { float g = clamp((l - 0.03) * 1.12, 0.0, 1.0); return vec3(mix(g, g * g * (3.0 - 2.0 * g), 0.55)); }
    if (k == 5) return mix(vec3(l), c, 0.62) * vec3(0.98, 0.90, 0.74) * 0.86 + vec3(0.095, 0.075, 0.060);
    if (k == 6) return mix(vec3(l), mix(c, s, 0.20), 1.38);
    return c;
}

void main()
{
    vec2 uv = fragTexCoord;
    float split = 0.0, beat = floor(mod(time, 600.0) * 14.0);
    if (glitch > 0.0)
    {
        // Strips slide sideways, blocks lose their detail, the colours come apart.
        float row = floor(uv.y * 24.0), bad = step(1.0 - glitch * 0.30, hash(vec2(row, beat)));
        uv.x = clamp(uv.x + bad * (hash(vec2(row, beat + 3.0)) - 0.5) * 0.14 * glitch, 0.0, 1.0);
        vec2 cell = floor(uv * vec2(32.0, 18.0));
        float spell = step(0.45, hash(vec2(floor(beat / 5.0), 1.0)));
        if (hash(cell + beat * 0.37) > 1.0 - glitch * 0.16 * spell)
            uv = (floor(uv * vec2(128.0, 72.0)) + 0.5) / vec2(128.0, 72.0) + (hash(cell) - 0.5) * 0.03;
        split = glitch * (0.0012 + 0.008 * bad);
    }
    vec2 off = vec2(0.0);
    for (int i = 0; i < 4; i++)
    {
        float str = heat[i].z;
        if (str <= 0.0) continue;
        vec2 d = uv - heat[i].xy;
        d.x *= aspect;
        d.y *= 0.5;
        float fall = 1.0 - smoothstep(0.0, heat[i].w, length(d));
        float w1 = sin(uv.y * 110.0 - time * 16.0 + sin(uv.x * 45.0 + time * 4.0) * 2.5);
        float w2 = cos(uv.x * 95.0 + time * 13.0 + uv.y * 20.0);
        off += vec2(w1, w2 * 0.6) * fall * str * 0.0006;
    }

    // A shock wave bends the light on its way past.
    float front = 0.0;
    if (ring.w > 0.001)
    {
        vec2 d = (uv - ring.xy) * vec2(aspect, 1.0);
        float r = length(d), e = (r - ring.z) / (0.010 + 0.07 * ring.z);
        front = exp(-e * e) * ring.w;
        off -= d / max(r, 0.001) / vec2(aspect, 1.0) * front * e * 0.030;
    }

    vec3 col = photo.w > 0.01 ? focused(clamp(uv + off, 0.0, 1.0)) : texture(texture0, uv + off).rgb;
    col *= 1.0 + 0.22 * front;
    if (split > 0.0) { col.r = texture(texture0, uv + off + vec2(split, 0.0)).r; col.b = texture(texture0, uv + off - vec2(split, 0.0)).b; }
    col += texture(bloomTex, uv).rgb * bloomK;
    if (lost > 0.5) col = vec3(0.012, 0.016, 0.024) + vec3(0.03, 0.035, 0.045) * step(0.985, hash(vec2(floor(uv.y * 180.0), beat)));
    if (lensOn > 0.5)
    {
        vec2 t = 0.5 / vec2(textureSize(lensTex, 0));
        col += 0.25 * (texture(lensTex, uv + t).rgb + texture(lensTex, uv - t).rgb + texture(lensTex, uv + vec2(t.x, -t.y)).rgb + texture(lensTex, uv + vec2(-t.x, t.y)).rgb);
    }

    // The camera opens up in the dark and closes down when the engines light, never by much.
    col *= photo.x * clamp(pow(0.46 / max(texture(meterTex, vec2(0.5)).r, 0.001), 0.34), 0.78, 1.12);
    // Leave normal tones alone, roll everything brighter off towards white.
    vec3 over = max(col - 0.72, 0.0);
    col = min(col, vec3(0.72)) + 0.28 * (1.0 - exp(-over / 0.28 * 0.62));
    float hot = max(max(over.r, over.g), over.b);
    col = mix(col, vec3(1.0), smoothstep(1.6, 7.0, hot) * 0.7);

    // Grade: a touch more contrast, slightly calmer colours.
    float lu = dot(col, vec3(0.299, 0.587, 0.114));
    col = mix(col, col * col * (3.0 - 2.0 * col), 0.22 * smoothstep(0.10, 0.45, lu));   // not at night
    col = mix(vec3(dot(col, vec3(0.299, 0.587, 0.114))), col, 0.92);

    vec2 q = uv - 0.5;
    if (photo.y > 0.5) col = clamp(filtered(clamp(col, 0.0, 1.0), int(photo.y + 0.5)), 0.0, 1.0);
    col *= 1.0 - 0.45 * dot(q, q);
    if (photo.z > 0.0) col *= mix(1.0, smoothstep(0.86, 0.22, length(q * vec2(1.1, 1.0))), photo.z);
    if (shape > 0.0 && (aspect > shape ? abs(q.x) * aspect > 0.5 * shape : abs(q.y) * shape > 0.5 * aspect)) col = vec3(0.0);
    else col += (hash(uv + fract(time)) - 0.5) * 0.012;
    finalColor = vec4(col, 1.0);
}
)GLSL";

// How bright the picture is, following slowly, like the exposure of a camera. One pixel.
const char *METER_FS = R"GLSL(
#version 330
uniform sampler2D texture0;
uniform sampler2D before;
uniform float follow;
out vec4 finalColor;
void main()
{
    float s = 0.0, w = 0.0;
    for (int y = 0; y < 13; y++)
        for (int x = 0; x < 22; x++)
        {
            vec2 p = (vec2(x, y) + 0.5) / vec2(22.0, 13.0);
            float k = 1.0 - 0.9 * length(p - 0.5);
            s += log(dot(min(textureLod(texture0, p, 0.0).rgb, vec3(5.0)), vec3(0.299, 0.587, 0.114)) + 0.02) * k; w += k;
        }
    float now = exp(s / w) - 0.02;
    finalColor = vec4(mix(textureLod(before, vec2(0.5), 0.0).r, now, follow), 0.0, 0.0, 1.0);
}
)GLSL";

const char *FXAA_FS = R"GLSL(
#version 330
in vec2 fragTexCoord;
uniform sampler2D texture0;
out vec4 finalColor;
float luma(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }
void main()
{
    vec2 t = 1.0 / vec2(textureSize(texture0, 0));
    vec2 uv = fragTexCoord;
    vec3 m = texture(texture0, uv).rgb;
    float nw = luma(texture(texture0, uv + vec2(-1, -1) * t).rgb), ne = luma(texture(texture0, uv + vec2(1, -1) * t).rgb);
    float sw = luma(texture(texture0, uv + vec2(-1, 1) * t).rgb), se = luma(texture(texture0, uv + vec2(1, 1) * t).rgb);
    float lm = luma(m);
    float lo = min(lm, min(min(nw, ne), min(sw, se))), hi = max(lm, max(max(nw, ne), max(sw, se)));
    if (hi - lo < max(0.03, hi * 0.08)) { finalColor = vec4(m, 1.0); return; }

    vec2 dir = vec2(-((nw + ne) - (sw + se)), (nw + sw) - (ne + se));
    float red = max((nw + ne + sw + se) * 0.03125, 0.0078);
    dir = clamp(dir / (min(abs(dir.x), abs(dir.y)) + red), -8.0, 8.0) * t;
    vec3 a = 0.5 * (texture(texture0, uv + dir * (1.0 / 3.0 - 0.5)).rgb + texture(texture0, uv + dir * (2.0 / 3.0 - 0.5)).rgb);
    vec3 b = a * 0.5 + 0.25 * (texture(texture0, uv - dir * 0.5).rgb + texture(texture0, uv + dir * 0.5).rgb);
    float lb = luma(b);
    finalColor = vec4((lb < lo || lb > hi) ? a : b, 1.0);
}
)GLSL";

// ---------------------------------------------------------------------------
// The orbit map: the whole planet from outside. The ground is the one that passes below
// the ship (planet() in SKY_FS), wrapped around a ball: x of the plane runs along the
// flight path from the launch site, y towards the poles.
// ---------------------------------------------------------------------------
#define GLOBE_GLSL R"GLSL(
#version 330
in vec4 fragColor;
uniform vec2 middle;         // of the view, in pixels from the lower left
uniform float halfH;         // half its height, in pixels
uniform float tanF;
uniform vec3 camP;           // in planet radii, from its centre; the launch site is at (0, 1, 0)
uniform vec3 camF;
uniform vec3 camR;
uniform vec3 camU;
uniform vec3 sun;
uniform int world;           // 0 moon, 1 mars, 2 earth, 3 super-earth, 4 the Moon of the Moon mission
uniform float radius;        // of the planet, world units
uniform vec3 groundCol;
uniform float atm;
uniform float overcast;
uniform float time;
out vec4 finalColor;

const float PI = 3.14159265;

float hash(vec2 p)
{
    vec3 q = fract(vec3(p.xyx) * 0.1031);
    q += dot(q, q.yzx + 33.33);
    return fract((q.x + q.y) * q.z);
}
float noise(vec2 p)
{
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash(i), hash(i + vec2(1, 0)), f.x),
               mix(hash(i + vec2(0, 1)), hash(i + vec2(1, 1)), f.x), f.y);
}
// px = size of a pixel in the units of p: waves smaller than that are averaged.
float fbm(vec2 p, int n, float px)
{
    float a = 0.5, s = 0.0, t = 0.0, f = px;
    for (int i = 0; i < n; i++)
    {
        s += a * mix(noise(p), 0.5, smoothstep(0.35, 1.1, f)); t += a;
        p = mat2(1.6, 1.2, -1.2, 1.6) * p; a *= 0.5; f *= 2.0;
    }
    return s / t;
}

float craters(vec2 p, vec2 dir, float px)
{
    float s = 0.0;
    for (int i = 0; i < 3; i++)
    {
        vec2 c = floor(p), f = fract(p) - 0.5;
        vec2 o = (vec2(hash(c), hash(c + 9.0)) - 0.5) * 0.5;
        float r = 0.10 + 0.22 * hash(c + 4.0), d = length(f - o) / r;
        s += (exp(-pow((d - 1.0) * 3.2, 2.0)) * dot(normalize(f - o + 1e-4), dir) * 0.55 - 0.10 * smoothstep(1.0, 0.6, d))
             * step(0.35, hash(c + 21.0)) * (1.0 - smoothstep(0.06, 0.22, px)) * smoothstep(0.50, 0.38, max(abs(f.x), abs(f.y)));      // nothing is cut off where the next field begins
        p = p * 2.7 + 11.0; px *= 2.7;
    }
    return s;
}
)GLSL" CITY_GLSL LUNAR_GLSL R"GLSL(
struct Skin { vec3 c; float water; float cloud; float shadow; vec3 lights; };

Skin skin(vec2 p, float px, vec2 dir, float dark)
{
    Skin k;
    k.water = 0.0; k.cloud = 0.0; k.shadow = 0.0; k.lights = vec3(0.0);
    vec3 c = groundCol;
    if (world == 0)
    {
        c *= 0.62 + 0.45 * fbm(p / 5200.0, 5, px / 5200.0) + 0.45 * smoothstep(0.35, 0.65, fbm(p / 42000.0 + 3.0, 5, px / 42000.0));
        c *= mix(0.62, 1.10, smoothstep(0.38, 0.56, fbm(p / 130000.0 + 8.0, 5, px / 130000.0)));       // the dark seas
        k.c = c * (1.0 + craters(p / 46000.0, dir, px / 46000.0) + 0.7 * craters(p / 15000.0 + 5.0, dir, px / 15000.0));
        return k;
    }
    if (world == 1)
    {
        float n = fbm(p / 7000.0, 5, px / 7000.0), m = fbm(p / 21000.0 + 4.0, 4, px / 21000.0), l = fbm(p / 52000.0 + 13.0, 4, px / 52000.0);
        c = mix(c * 0.62, c * 1.28, smoothstep(0.30, 0.72, n));
        c = mix(c, vec3(0.42, 0.26, 0.19), smoothstep(0.52, 0.70, m) * 0.7);
        c = mix(c, vec3(0.34, 0.21, 0.17), smoothstep(0.50, 0.62, l) * 0.55);
        k.c = c * (1.0 + 0.7 * craters(p / 19000.0, dir, px / 19000.0));
        k.cloud = 0.45 * smoothstep(0.55, 0.80, fbm(p / 16000.0 + vec2(time * 0.003, 9.0), 4, px / 16000.0));
        return k;
    }

    // Land and sea: the same line as in SKY_FS.
    float coast = fbm(p / 14000.0 + vec2(2.35, 1.15), 5, px / 14000.0) - 0.535 - 0.10 * exp(-dot(p, p) / 9e6);
    float bays = (fbm(vec2(p.y / 2300.0 + 4.0, p.x / 5200.0), 5, px / 2300.0) - 0.5) * 5200.0 * smoothstep(500.0, 5500.0, abs(p.y));
    float here = (p.x - 74.0 - 40.0 * sin(p.y * 0.0021) - bays) / 3000.0;
    coast = mix(coast, clamp(here, -0.08, 0.08), exp(-dot(p, p) / 1.6e8));
    float soft = 0.012 + 0.6 * px / 14000.0, land = smoothstep(soft, -soft, coast);

    float dry = smoothstep(0.35, 0.65, fbm(p / 5200.0 + 7.0, 4, px / 5200.0)), belt = smoothstep(0.42, 0.62, fbm(p / 24000.0 + 31.0, 3, px / 24000.0));
    vec3 green = (world == 2) ? vec3(0.21, 0.31, 0.13) : vec3(0.13, 0.34, 0.24);
    vec3 grass = mix(mix(c, green, 0.65), vec3(0.58, 0.50, 0.32), clamp(0.45 * dry + 0.65 * belt, 0.0, 1.0));
    grass *= 0.82 + 0.40 * fbm(p / 1700.0, 4, px / 1700.0);
    vec3 sea = (world == 2) ? vec3(0.035, 0.125, 0.29) : vec3(0.03, 0.21, 0.26);
    sea = mix(sea, sea * 2.3 + 0.05, smoothstep(0.05, 0.0, coast) * 0.6);
    k.c = mix(sea, grass, land);
    k.water = 1.0 - land;
    if (dark > 0.02 && land > 0.01) k.lights = cityLights(p, px) * land;

    vec2 w = p + 2600.0 * vec2(fbm(p / 26000.0, 3, px / 26000.0), fbm(p / 26000.0 + 5.0, 3, px / 26000.0)) + vec2(time * 1.2, 0.0);
    float cover = mix(0.48, 0.30, overcast);
    k.cloud = smoothstep(cover, cover + 0.20, fbm(w / 8200.0, 6, px / 8200.0));
    k.shadow = smoothstep(cover, cover + 0.26, fbm((w + dir * 700.0) / 8200.0, 4, px / 8200.0));
    return k;
}

Skin blend(Skin a, Skin b, float t)
{
    return Skin(mix(a.c, b.c, t), mix(a.water, b.water, t), mix(a.cloud, b.cloud, t), mix(a.shadow, b.shadow, t), mix(a.lights, b.lights, t));
}

// A young crater with bright rays, like Tycho.
float rays(vec2 p, vec2 at, float size)
{
    vec2 d = p - at;
    float r = length(d) / size, a = atan(d.y, d.x);
    if (r > 6.0) return 0.0;
    float beam = smoothstep(0.52, 0.86, noise(vec2(a * 5.0 + at.x, 2.0)) * 0.65 + noise(vec2(a * 13.0, 7.0 + at.y)) * 0.35);
    return (exp(-r * r * 1.5) + beam * smoothstep(6.0, 0.5, r)) * 0.55;
}
// Slope of the ground, and how bright it is.
vec3 lunar(vec2 p, float px)
{
    float seas = smoothstep(0.40, 0.55, fbm(p / 17000.0 + 8.3, 5, px / 17000.0));
    vec2 g = lunarSlope(p, px, 9000.0, 3.0, mix(0.05, 0.11, seas)) * mix(0.60, 1.0, seas);
    float tone = mix(0.62, 1.0, seas) * (0.82 + 0.36 * fbm(p / 2600.0 + 3.0, 5, px / 2600.0));
    tone += rays(p, vec2(-30500.0, -9800.0), 900.0) + 0.8 * rays(p, vec2(-13800.0, 11200.0), 600.0) + 0.8 * rays(p, vec2(21000.0, -7000.0), 750.0);
    return vec3(g, tone);
}
vec3 moonGround(vec3 n, float pix)
{
    float th = atan(n.x, n.y), ph = asin(clamp(n.z, -1.0, 1.0)), px = pix * radius, polar = smoothstep(0.90, 1.15, abs(ph));
    vec2 p = vec2(th, ph) * radius;
    vec3 k = vec3(0.0), east = vec3(cos(th), -sin(th), 0.0), north = vec3(-sin(ph) * sin(th), -sin(ph) * cos(th), cos(ph)), lean = vec3(0.0);
    if (polar < 1.0)
    {
        k = lunar(p, px);
        float seam = clamp((abs(th) - PI + 0.05) / 0.10, 0.0, 0.5);
        if (seam > 0.0) k = mix(k, lunar(p - vec2(sign(th) * 2.0 * PI * radius, 0.0), px), seam);
        lean = east * k.x + north * k.y;
    }
    if (polar > 0.0)
    {
        vec3 q = lunar(n.xy * radius * 1.1 + vec2(sign(n.z) * 9.0e3, 4.0e3), px);
        lean = mix(lean, vec3(q.xy, 0.0), polar);
        k = mix(k, q, polar);
    }
    vec3 N = normalize(n - lean);
    float up = dot(n, sun), lit = max(dot(N, sun), 0.0) * smoothstep(-0.03, 0.05, up);
    vec3 c = pow(groundCol * k.z, vec3(2.2));
    return pow(c * (vec3(2.5, 2.45, 2.35) * lit + vec3(0.012, 0.015, 0.020)), vec3(1.0 / 2.2));
}

// n = the place on the ball, v = towards the viewer, pix = size of a pixel there in radii.
vec3 surface(vec3 n, vec3 v, float pix)
{
    if (world == 4) return moonGround(n, pix);
    float th = atan(n.x, n.y), ph = asin(clamp(n.z, -1.0, 1.0)), up = dot(n, sun), dark = 1.0 - smoothstep(-0.14, 0.16, up);
    vec2 dir = normalize(vec2(dot(sun, vec3(cos(th), -sin(th), 0.0)), dot(sun, vec3(-sin(ph) * sin(th), -sin(ph) * cos(th), cos(ph)))) + 1e-4);
    float px = pix * radius, polar = smoothstep(0.80, 1.10, abs(ph));
    vec2 p = vec2(th, ph) * radius;

    Skin k;
    if (polar < 1.0)
    {
        k = skin(p, px, dir, dark);
        float seam = clamp((abs(th) - PI + 9000.0 / radius) * radius / 18000.0, 0.0, 0.5);       // both ends meet opposite the launch site
        if (seam > 0.0) k = blend(k, skin(p - vec2(sign(th) * 2.0 * PI * radius, 0.0), px, dir, dark), seam);
    }
    if (polar > 0.0)
    {
        Skin q = skin(n.xy * radius * 1.1 + vec2(sign(n.z) * 9.0e4, 4.0e4), px, dir, dark);
        if (polar < 1.0) k = blend(k, q, polar); else k = q;
    }
    if (world > 0)
    {
        // The axis leans well over, so that the flight does not cross the ice.
        float ice = smoothstep(1.22, 1.27, asin(min(abs(dot(n, vec3(-0.647, 0.302, 0.700))), 1.0)) + 0.30 * (fbm(n.xy * 9.0 + 40.0, 5, 0.0) - 0.5));
        k.c = mix(k.c, vec3(0.86, 0.90, 0.95), ice * 0.92); k.water *= 1.0 - ice;
    }

    // Never quite black on the night side: it has to stay readable.
    float day = clamp(up * 2.6, 0.0, 1.0), light = mix(0.15, 1.06 * (0.42 + 0.58 * day), 1.0 - dark);
    vec3 tint = mix(vec3(0.72, 0.86, 1.25), vec3(1.0), 1.0 - dark);
    tint = mix(tint, vec3(1.18, 0.88, 0.66), 0.7 * atm * smoothstep(-0.12, 0.04, up) * smoothstep(0.30, 0.06, up));
    vec3 h = normalize(v + sun);
    float shine = max(dot(n, h), 0.0), glint = (pow(shine, 160.0) * 0.55 + pow(shine, 14.0) * 0.16) * k.water * (1.0 - dark);
    vec3 col = k.c * (1.0 - 0.40 * k.shadow * (1.0 - k.cloud)) * light * tint + vec3(1.0, 0.93, 0.80) * glint;
    vec3 white = (world == 1) ? vec3(0.86, 0.62, 0.44) : vec3(0.98, 0.99, 1.02) * (0.80 + 0.30 * (k.cloud - k.shadow));
    col = mix(col, white * light * tint, k.cloud * 0.90);
    col += k.lights * 1.25 * dark * (1.0 - 0.75 * k.cloud);

    // The air above it, thickest where the ball turns away.
    vec3 air = (world == 1) ? vec3(0.80, 0.52, 0.36) : (world == 3 ? vec3(0.30, 0.75, 0.72) : vec3(0.34, 0.62, 1.0));
    float edge = 1.0 - max(dot(n, v), 0.0);
    return mix(col, air * (0.10 + 0.95 * (1.0 - dark)), min(atm, 1.0) * (0.05 + 0.72 * pow(edge, 3.5)));
}
)GLSL"

// A world of its own in the picture: only the ball and the air around it, to lay over
// whatever is behind. In space, and for the second one on the map.
const char *BODY_FS = GLOBE_GLSL R"GLSL(
uniform float high;          // of the eye above the ground, in radii
uniform float plain;
void main()
{
    vec2 q = (gl_FragCoord.xy - middle) / halfH;
    vec3 d = normalize(camF + (camR * q.x + camU * q.y) * tanF);
    float along = -dot(camP, d), c = high * (2.0 + high), pix = tanF / halfH * max(along, 1e-5);
    float over = (c - along * along) * 0.5;           // closest approach to the ground, for small ones
    if (over > 0.05) over = sqrt(1.0 + 2.0 * over) - 1.0;
    if (along <= 0.0 && high > 0.01) discard;
    float inside = along > 0.0 ? smoothstep(pix, -pix, over) : 0.0;
    vec3 air = vec3(0.0);
    if (atm > 0.0)
    {
        vec3 p = camP + d * along;
        float day = smoothstep(-0.30, 0.35, dot(normalize(p), sun)), o = max(over, 0.0);
        air = (world == 1 ? vec3(0.86, 0.55, 0.36) : (world == 3 ? vec3(0.30, 0.75, 0.72) : vec3(0.30, 0.58, 1.0))) * min(atm, 1.0) * (0.80 * exp(-o / 0.010) + 0.26 * exp(-o / 0.040)) * (0.04 + 0.96 * day);
        air *= smoothstep(0.0, 0.8, along / sqrt(max(c, 1e-6)));         // it ends where the eye looks level
    }
    vec3 col = vec3(0.0);
    if (inside > 0.0)
    {
        float t = c / (along + sqrt(max(along * along - c, 0.0)));
        vec3 n = normalize(camP + d * t);
        col = plain > 0.5 ? pow(pow(groundCol * 0.9, vec3(2.2)) * 2.4 * max(dot(n, sun), 0.0), vec3(1.0 / 2.2)) : surface(n, -d, tanF / halfH * t / max(dot(-d, n), 0.04));
    }
    else if (dot(air, vec3(1.0)) < 0.002) discard;
    col = max(col + (hash(gl_FragCoord.xy) - 0.5) / 255.0, 0.0);
    finalColor = vec4(col * inside + air * (1.0 - inside), inside) * fragColor.a;
}
)GLSL";

const char *MAP_FS = GLOBE_GLSL R"GLSL(
float stars(vec3 d)
{
    vec3 a = abs(d);
    vec2 uv; float face;
    if (a.x > a.y && a.x > a.z) { uv = d.yz / a.x; face = d.x > 0.0 ? 1.0 : 2.0; }
    else if (a.y > a.z)         { uv = d.xz / a.y; face = d.y > 0.0 ? 3.0 : 4.0; }
    else                        { uv = d.xy / a.z; face = d.z > 0.0 ? 5.0 : 6.0; }
    float s = 0.0;
    for (int l = 0; l < 2; l++)
    {
        if (l == 1 && halfH < 200.0) break;            // the small map would be full of them
        float k = (l == 0) ? 26.0 : 60.0;
        vec2 g = uv * k, id = floor(g) + face * 131.0 + float(l) * 57.0;
        float h = hash(id);
        if (h < 0.84) continue;
        float r = length(fract(g) - vec2(hash(id + 7.1), hash(id + 3.7)) * 0.7 - 0.15) / k * halfH / 0.5;
        s += (pow((h - 0.84) / 0.16, 6.0) * 0.9 + 0.10) * exp(-r * r * 1.1);
    }
    return s;
}

void main()
{
    vec2 q = (gl_FragCoord.xy - middle) / halfH;
    vec3 d = normalize(camF + (camR * q.x + camU * q.y) * tanF);
    float along = -dot(camP, d);
    vec3 p = camP + d * along;                        // where the line of sight passes closest to the centre
    float b = length(p), pix = tanF / halfH * along;

    vec3 far = normalize(camF + (camR * q.x + camU * q.y) * 0.5);       // the stars do not zoom
    float band = exp(-pow(dot(far, normalize(vec3(0.35, 0.55, 0.76))) * 3.0, 2.0));
    vec3 col = vec3(0.012, 0.017, 0.030) + vec3(0.022, 0.026, 0.042) * band * noise(far.xy * 5.0 + far.z * 3.0) + vec3(0.90, 0.94, 1.0) * stars(far);

    if (atm > 0.0)
    {
        vec3 air = (world == 1) ? vec3(0.80, 0.52, 0.36) : (world == 3 ? vec3(0.30, 0.75, 0.72) : vec3(0.30, 0.58, 1.0));
        float over = max(b - 1.0, 0.0), day = smoothstep(-0.30, 0.35, dot(p / b, sun));
        col += air * min(atm, 1.0) * (0.75 * exp(-over / 0.010) + 0.30 * exp(-over / 0.045)) * (0.12 + 0.88 * day) * mix(0.42, 1.0, smoothstep(0.0002, 0.002, pix));       // close by it would drown the path
    }
    float inside = smoothstep(pix, -pix, b - 1.0);
    if (inside > 0.0 && along > 0.0)
    {
        float h = sqrt(max(1.0 - b * b, 0.0));
        col = mix(col, surface(normalize(p - d * h), -d, pix / max(h, 0.06)), inside);
    }
    col += (hash(gl_FragCoord.xy) - 0.5) / 255.0;
    finalColor = vec4(max(col, 0.0), fragColor.a);
}
)GLSL";