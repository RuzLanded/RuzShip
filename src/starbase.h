#pragma once

// The launch site around the pad: halls, second pad, tank farm, cranes, traffic, crew.

#include "config.h"
#include "crew.h"
#include "fleet.h"
#include "mechazilla.h"
#include "upgrades.h"

// What has been built so far, and the boosters that wait. Set before anything of it is drawn.
struct SiteLook
{
    int level[UPGRADES] = {};
    MechaState arms;                        // of the tower at pad 1
    std::vector<FleetBooster> resting;
    bool program = false, follow = false;   // a space program: its own buildings, level 1 to 3 (program::Facility)
    int hall[6] = {};
    Vector3 aim = {0, 0, 0};                // what the dishes follow
    int Key() const;                        // changes with everything that never moves
};
void ShowSite(const SiteLook &look);
bool SiteCamera(Camera3D &camera, int upgrade, float t);       // looks at the place of one of them

void DrawStarbase(int planet, float time, const CrewScene &crew);
// starbase_program.cpp: what only a space program builds.
void DrawProgramSite(const SiteLook &look);                         // never moves
void DrawProgramDishes(const SiteLook &look, float time);           // turns after the rocket
void DrawProgramLights(const SiteLook &look, float night, float blink);

// starbase_sights.cpp: test site, air plant, Starhopper, village, signs. Part of what never moves.
void DrawSights();
// starbase_detail.cpp: fittings on the walls, power, the yard for material, signs at the roads.
void DrawDetails(int planet);
// starbase_work.cpp: what works there, see site_ops.h.
void DrawWork(int planet, float time, const CrewScene &crew);       // inside geo::BeginFrame; also decides where the machines are
void DrawWorkSolids(Material &mat, const Matrix &shift);            // the machines themselves
void DrawWorkLights(float night, float fade);
void DrawWorkVapour(int planet, float time, float wind);
struct PointLight;
void WorkFire(std::vector<PointLight> &lights);                     // the engine test lights up its surroundings
void UnloadWork();

// Bits of it that the crew uses. Drawn at the current matrix.
namespace starbase
{
void Sign(const char *text, Vector3 at, float h, float thick, float depth, Color c);     // reads towards -z
void Vehicle(int kind, Color paint);        // 0 pickup, 1 van, 2 the angular one; front towards +x
void Lift(float reach, float lift);         // work platform
}
void DrawStarbaseLights(int planet, float night, float fade);   // halos of all lamps
void DrawStarbaseVapour(int planet, float time, float wind);    // cold gas from tanks and the second booster

// Rockets that stand around, drawn with the real vehicle models. Real positions.
struct ParkedRocket { bool booster; Vector3 pos; float yaw; float wear; bool moves; int serial; float frost; int kind = 0; float burn = 0.0f; };      // kind: ShipKind
const std::vector<ParkedRocket> &ParkedRockets(float time);