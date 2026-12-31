#pragma once

// The frame pipeline: shadow map -> HDR scene -> bloom -> tone curve -> FXAA.
//
// Positions passed to this module are real world positions; the floating origin
// (everything is drawn shifted by -originY) is applied in here.

#include "config.h"
#include <functional>

// Light and air of the place we are looking at. Colours called "display" are
// screen colours (0..1), the others are linear light.
struct SceneEnv
{
    int world = DEFAULT_PLANET;
    Vector3 sunDir = {0.55f, 0.62f, 0.45f};
    Vector3 sunCol = {2, 2, 2}, ambUp = {0.4f, 0.4f, 0.5f}, ambDown = {0.2f, 0.2f, 0.2f};
    Vector3 horizon = {0, 0, 0}, zenith = {0, 0, 0}, sunTint = {1, 1, 1};   // display
    Vector3 ground = {0.3f, 0.4f, 0.25f};                                   // display
    float atm = 1.0f;        // 0 = airless sky
    float night = 0.0f;
    float overcast = 0.0f;
    float fogK = 0.0f;
    float wet = 0.0f;
    float dust = 0.0f;       // blowing over Mars
    bool space = false;      // only stars and the sun in the sky: whole worlds are laid over it (DrawBody)
    float skyHigh = -1.0f;   // how high above the painted planet the eye is, when that is not its real height
};

struct PointLight
{
    Vector3 pos;
    float reach;             // distance at which it has mostly faded
    Vector3 color;           // linear light, may exceed 1
};

// What the water needs to know. xy of the vectors = world x and z.
struct SeaLook
{
    float wind = 0.3f, green = 0.0f;
    Vector4 splash = {0, 0, 0, 0};     // centre, seconds since, strength
    Vector4 wash = {0, 0, 0, 0};       // centre, radius, strength of engine blast
};

// The cloud layer of the current weather.
struct CloudLook
{
    float cover = 0.2f;                // share of the sky; above 1 = closed
    float storm = 0.0f, drift = 0.0f;
    Vector4 bolt = {0, 0, 0, 0};       // lightning: real position, strength
    bool on = false;
};

// A whole world, seen from the outside. Everything in its radii.
struct BodyLook
{
    int world = 2;                     // 2 the Earth, 4 the Moon
    float radius = 64000.0f;           // world units
    Vector3 X = {1, 0, 0}, Y = {0, 1, 0}, Z = {0, 0, 1};   // its axes; the launch or landing site is at Y, the flight goes towards X
    Vector3 eye = {0, 2, 0};           // from its centre
    Vector3 sun = {0, 1, 0};
    float high = 1.0f;                 // of the eye above the ground
    float alpha = 1.0f;
    bool plain = false;                // its ground will not be seen
};

enum SolidKind { SOLID_SCENERY = 0, SOLID_VEHICLE = 1, SOLID_TERRAIN = 2 };

struct SurfaceLook
{
    Color color = {255, 255, 255, 255};
    float spec = 0.05f, shine = 24.0f, metal = 0.0f;
    float heat = 0.0f, tiles = 0.0f, soot = 0.0f, sootH = 1.0f, unitScale = 1.0f;
    float wear = 0.0f;       // scorch marks of earlier flights, 0..1
    float frost = 0.0f, scorch = 0.0f, burn = 0.0f;     // ice on the tanks, marks of a re-entry, glowing bells
    Vector3 tank = {0, 1, 0};                           // bottom and top of the tanks, dome between them
    int livery = 0;                                     // paint job on the bare steel
    float tall = 12.0f;                                 // height of the whole vehicle, for its pattern
    bool shaded = false;                                // the alpha channel of its corners holds how much sky they see
    float modelled = 0.0f;                              // 1 = welds and dents are in the mesh; 2 = and nothing at all is to be painted on
    Vector2 cut = {-1e9f, 1e9f};                        // nothing of a vehicle below and above these heights
};

namespace render
{
bool Init(const std::function<void(float)> &told = nullptr);      // told = how far it is, 0..1; building the shaders takes seconds the first time
void Unload();

// 0 = fast, 1 = high (default), 2 = ultra (drawn larger and scaled down).
void SetQuality(int level);
int Quality();
float Scale();

// Fewer pixels, and a large picture put together from the last few of them (upscale_shaders.cpp).
enum { UPSCALE_OFF, UPSCALE_AUTO, UPSCALE_NATIVE, UPSCALE_QUALITY, UPSCALE_BALANCED, UPSCALE_PERFORMANCE, UPSCALES };
void SetUpscaling(int mode);
int Upscaling();
const char *UpscaleName(int mode);
bool Strained();                                    // the automatic one is at its end and it is still too slow: leave out what is not needed
void Pace(float want);                              // once a frame: the milliseconds it may take; the automatic one works towards that
void Hull(int which, Vector3 a, Vector3 b, float radius);     // before Prepare: where a rocket is, so that it stays sharp while it moves
void Inside(bool cabin);                            // the camera is in the cockpit, or in the station
void Indoors(const Camera3D &c, float nearP, float farP);     // with this: the camera the room is drawn with, in its own metres, every frame
void Exact(bool on);                                // films and test pictures: nothing is left for the next frame
void NewView();                                     // a cut: forget the last picture                        // scene pixels per window pixel

// Per frame, in this order.
void Prepare(const SceneEnv &env, const std::vector<PointLight> &lights,
             const Camera3D &cam, float originY, float altitude, int w, int h);
// Which part of the planet is below: its surface is shifted by a, or by b, or a mix.
void PlanetTravel(float a, float b, float mix);
void GroundPicture(unsigned texture, int world, float half);     // the ground round the launch site from above: colour, height. 0 = none
void BareGround(bool on);              // before Prepare: no launch site here, so no roads, slabs and floodlights
void ShadowFocus(Vector3 centre, float reach);   // before ShadowPass; real world position
void ShadowPass(const std::function<void()> &drawSolids);
// Shadows of what never moves, over the whole site. Drawn again only when the sun has moved.
void SiteShadow(const std::function<void()> &drawStatic, bool changed);
// Before BeginScene: what wet ground and the sea mirror, at half the size. y = height of the water. solids(true) = everything, false = only the rockets.
void Mirror(float y, bool all, float nearP, float farP, const std::function<void(bool)> &solids, const std::function<void()> &fire);
void NoMirror();
void Soak(float much);              // 0..1, how wet the water deluge has left the launch pad
void BeginScene();
void Clouds(const CloudLook &look);       // before BeginScene: sets the layer up and works out its shadow
// Between BeginScene and DrawSky, inside BeginMode3D: what is solid for certain, so that nothing behind it is coloured in.
void SolidFirst(const std::function<void()> &drawSolids);
void DrawSky();
void DrawBody(const BodyLook &b);         // straight after the sky
// The same shader in the picture of a map: the view is given in pixels and half heights.
void DrawBody(const BodyLook &b, Vector3 forward, Vector3 right, Vector3 up, float tanHalf, Vector2 middle, float half, Rectangle area);
void Occlusion(float nearP, float farP);   // after the solids, outside BeginMode3D
// The clouds lie in two sheets, so that flames and smoke at the distance "split" sit between
// them. Both go outside BeginMode3D: the first after Occlusion, the second after FlushGlow.
void CloudsBehind(float nearP, float farP, float split);
void CloudsFront();
void EndScene();
void Present(const float heat[16]);   // post-process and draw to the window
void Reception(float glitch, bool lost);     // picture from on board: 0 = clean
void Shock(Vector4 ring);                    // shock wave in the picture: centre (uv), radius / height, strength
struct PhotoLook { float exposure = 1.0f, blur = 0.0f, vignette = 0.0f; int filter = 0, frame = 0; };   // see freecam.h
void Photo(const PhotoLook &look);
void Scorch(const Vector4 marks[4], float embers);      // burnt ground: x, z, radius, strength. Before ShadowPass

// Material for solid meshes; also valid inside the shadow pass.
Material &Solid(SolidKind kind, const SurfaceLook &look, float fade = 1.0f);
Material &Water(const SeaLook &look, float fade);
Material &Holo(float strength);       // see-through and glowing at its edges. Between HoloState(true) and (false), after everything solid
void HoloState(bool on);
Matrix WorldShift();                  // translation by the floating origin
Vector3 Eye();                        // where the camera really is
bool Sees(Vector3 centre, float radius, float &dense);        // is a ball in the picture that is being drawn, and how many pixels is one unit there (screen-space y, origin applied)
void Many(bool on, float reach, float sway);    // after Solid(): what follows is drawn many times over (nature.cpp)
Material &MoonGround(Vector2 under, float radius, float fade);      // curves away from the place "under" like a ball of this size

// Queue soft sprites, then flush them once per frame inside the 3D pass.
void Smoke(Vector3 pos, float size, Color c, float alpha, unsigned seed);
void Glow(Vector3 pos, float size, Color c, float alpha);              // soft light
void Lamp(Vector3 pos, float size, Color c, float alpha, float pixels);  // never smaller than this on screen
void Flame(Vector3 pos, float size, Color c, float alpha, unsigned seed, Vector3 way = {0, 0, 0});      // way = how fast it flies past what is watched: drawn out along that
void FlushSmoke();
void FlushGlow();

// Exhaust of one engine or a whole cluster. What the numbers mean is worked out in nozzle.h.
struct JetRing                  // engines that stand in a circle
{
    int count = 0, first = 0;               // first = number of its first engine
    float dist = 0, phase = 0;              // from the axis, and the angle of the first one
    float bell = 0.1f, grow = 0.1f;         // radius at the exit, and the one it settles at
    float slope = 0, cell = 1, shocks = 0;  // at the lip; length of a shock cell and how strong it is
};
struct PlumeLook
{
    Vector3 at{}, axis{0, -1, 0};           // axis = direction the gas travels
    Vector3 sideX{1, 0, 0}, sideZ{0, 0, 1}; // the engines are laid out along these
    JetRing ring[3];
    unsigned long long lit = 1;             // one bit per engine
    float radius = 1, grow = 1, slope = 0, mix = 0.05f;     // all of them together: radius, the one it settles at, slope at the start, spreading as the air mixes in
    float apart = 1;                        // length over which the jets can be told apart
    float length = 10, thr = 1;
    float thin = 0, burn = 1;               // 1 = no air around it; oxygen left to burn in
    float fan = 2.4f, sharp = 12.0f;        // without air: widest angle, and how much of the gas stays near the axis
    float splash = 0, seed = 0;
};
void Plume(const PlumeLook &look);
void Plasma(Vector3 center, Vector3 hullDir, float halfLength, float heat, Vector3 flight = {0, -1, 0});   // flight = direction of travel

const SceneEnv &Env();
}
