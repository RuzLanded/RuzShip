#pragma once

// Flight state and the core simulation update (stacked ascent, separation, scoring, wind).

#include "config.h"
#include "vehicle.h"

enum BoosterPhase
{
    ATTACHED,
    COASTING,
    FLIPPING,
    ALIGNING,
    BOOSTBACK,
    DESCENDING,
    LANDING_BURN,
    CATCHING,
    SETTING_DOWN,
    CAUGHT,
    DESTROYED,
    SPLASHDOWN,      // standing in the water (or on open ground), engines off
    TIPPING,
    FLOATING
};

enum MissionKind { MISSION_HOP, MISSION_STARLINK, MISSION_TANKER, MISSION_FREE, MISSION_MOON, MISSION_MARS, MISSION_STATION, MISSION_SCOPE, MISSION_TEST_HOP, MISSION_FIRE, MISSION_COUNT };     // FREE = flown by hand; the last three: see missions.h

enum ChallengeKind { CHALLENGE_NONE, CHALLENGE_BOOSTER, CHALLENGE_SHIP, CHALLENGE_GAMES, CHALLENGE_COUNT };    // GAMES = see arcade.h

// Minigame flight: a decision the autopilot leaves to the player.
enum Hand : unsigned char { HAND_AUTO, HAND_WAIT, HAND_GO };

// Where they come down: at the tower unless something serious breaks, always out at
// sea, or at the tower no matter what.
enum LandingPlan { LANDING_AUTO, LANDING_SEA, LANDING_TOWER, LANDING_PLANS };

enum OrbitPhase
{
    ORB_NONE,        // not in orbital flight
    ORB_ASCENT,
    ORB_COAST_UP,
    ORB_CIRCULARIZE,
    ORB_ARRIVED,
    ORB_DEPLOY,
    ORB_RENDEZVOUS,
    ORB_DOCKED,
    ORB_WAIT,        // until the deorbit window
    ORB_DEORBIT,
    ORB_ENTRY,
    ORB_FREE,        // the player flies Starship by hand, see free_flight.h
    ORB_STATION,     // docked to the space station, see station.h
    ORB_UNDOCK,

    // To the Moon and back, see moon.h. In this order.
    ORB_MOON_WAIT,   // round the Earth until the Moon will be there when the ship is
    ORB_MOON_BURN,
    ORB_OUTBOUND,
    ORB_MOON_BRAKE,  // into orbit round the Moon
    ORB_MOON_ORBIT,  // until the landing site comes round
    ORB_MOON_LOWER,  // drops the low point of the orbit
    ORB_MOON_DOWN,   // coasts down to it
    ORB_DESCENT,
    ORB_TOUCHDOWN,   // the last few hundred metres
    ORB_SURFACE,
    ORB_MOON_LIFTOFF,
    ORB_MOON_UP,
    ORB_MOON_ROUND,  // makes the orbit round again
    ORB_MOON_MEET,   // the crew changes over to the Starship that takes them home
    ORB_HOME_WAIT,
    ORB_HOME_BURN,
    ORB_HOMEBOUND,

    // To Mars, see mars.h. After that ORB_ENTRY again, this time into the air of Mars.
    ORB_MARS_WAIT,   // round the Earth until it heads the right way
    ORB_MARS_BURN,
    ORB_MARS_CRUISE  // away from the Earth, half a year round the Sun, falling to Mars
};

const float COUNTDOWN = 10.0f;       // seconds from the start of the countdown to liftoff

// Position and speed beside the plane of the flight, the lean of the nose out of it (rad), and the bank of the hull.
struct Sideways
{
    float z = 0.0f, vz = 0.0f, lean = 0.0f, turn = 0.0f, bank = 0.0f, hold = 0.0f;
    float push = 0.0f;                      // what the engines do along the hull right now (m/s2)
    float gimbal = 0.0f;                    // steering, -1..1, for the eye
    bool Any() const { return z != 0.0f || vz != 0.0f || lean != 0.0f || turn != 0.0f || bank != 0.0f; }
};
const float SIDE_TOL = 1.5f;                // the arms reach along z: that far off the pins still land on them

struct Simulation
{
    int planet = DEFAULT_PLANET;
    float gravity = 9.81f;

    bool counting = false;
    float countdown = 0.0f;

    // Hot-staging sequence: ship ignition -> booster cutoff -> physical separation.
    bool hotStageActive = false;
    float hotStageTimer = 0.0f;
    bool shipIgnitionEvent = false;
    bool boosterCutoffEvent = false;
    bool separationEvent = false;
    bool boostbackEvent = false;
    bool landingBurnEvent = false;
    bool landingBurnFired = false;
    float boosterRcs = 0.0f;   // signed cold-gas brake accel (drives vent puffs)
    float gridFinDeploy = 0.0f; // Latched deployment: stays open after separation.
    float gridFinDeflection = 0.0f; // Aerodynamic guidance command, -1..1.
    bool boosterDirectReturn = false; // staged too low to flip: go straight to the landing burn
    float boostbackTurnSign = 1.0f; // Side the boostback pushes to, chosen before the flip.
    // How the grid fins and flaps stand right now, for the eye (see surfaces.cpp). Fins: turned on their axle (rad),
    // at +x, +z, -x. Flaps: folded back from sticking straight out (rad); tail +z, tail -z, nose +z, nose -z.
    float gridFin[3] = {0.0f, 0.0f, 0.0f}, gridFinSpeed[3] = {0.0f, 0.0f, 0.0f};
    float flap[4] = {FLAP_STOWED, FLAP_STOWED, FLAP_STOWED, FLAP_STOWED}, flapSpeed[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    float shipRollSpeed = 0.0f, shipRollWas = 0.0f;
    float boosterOmega = 0.0f;      // turn rate (rad/s)
    float boosterGimbal = 0.0f;     // engine steering, -1..1
    float boosterAoA = 0.0f;        // angle between the hull and the airflow (rad)
    float boosterQ = 0.0f;          // dynamic pressure on the way down (Pa)
    int boosterBackEngines = 3;     // lit for the flip and boostback: 3 - 13 - 3
    float boosterPhaseT = 0.0f;     // time since the flip / boostback / alignment began
    float boosterImpactX = 0.0f;    // where it would come down without a landing burn
    float boosterImpactT = 0.0f;    // and in how many seconds
    float boosterBurnFrom = 0.0f;     // height above the arms at which the landing burn will start, looked up ahead
    float boosterGuideT = 0.0f;     // time until the prediction is refreshed
    float boosterCatchRot = 0.0f;   // lean at the moment of the catch
    int boosterHold = 0;            // landing: 1 = waiting above the arms, off centre; 2 = let down from there
    float boosterLean = 0.0f;       // smoothed lean asked for under landing power
    float boosterShort = 0.0f;      // the boostback ends with the impact point this far beside the target: out at sea
    float armOpen = 1.0f;           // catch arms while the booster comes in: 1 wide open, 0 closed
    bool armContact = false;        // an arm is touching the hull and pushing it to the middle
    bool boosterHitTower = false;

    // Failures (see anomaly.h) and the divert away from the tower.
    int anomalyMode = 0;            // kept through a reset
    int anomaly = 0;
    unsigned anomalySeed = 0;
    float anomalySeverity = 0.0f;
    bool anomalyActive = false;     // it has happened
    float anomalyTime = 0.0f;
    unsigned long long deadEngines = 0;   // one bit per failed engine
    bool boosterDivert = false;     // no catch: come down offshore
    float boosterTargetX = 0.0f;    // where it is flying to: 0 = the tower
    float divertTime = -1.0f, goTime = -1.0f;   // mission time of the abort / of the go for catch
    bool boosterReaimed = false;    // spent its second boostback burn
    bool boosterSplashed = false;   // came down softly offshore
    float splashT = 0.0f, splashX = 0.0f;

    // The flight that was chosen in the menu. Kept through a reset.
    int mission = MISSION_HOP, challenge = CHALLENGE_NONE;
    int boosterPick = -1, shipPick = -1;    // failure: -1 = by chance, 0 = none, else this one
    float severityPick = -1.0f;             // -1 = by chance
    float boosterChance = -1.0f, shipChance = -1.0f;    // of a failure, 0..1; -1 = the usual
    int landing = LANDING_AUTO;             // LandingPlan; can change during the flight

    Vehicle vehicle;                        // what it is built from. Kept through a reset.

    // The booster on the pad (see fleet.h). Kept through a reset.
    int boosterSerial = 12, boosterFlights = 0;     // flights it has behind it
    float boosterWear = 0.0f;                       // soot: flights, counting up during the landing burn

    // Starship failures (see anomaly.h) and its own divert.
    int shipAnomaly = 0;
    float shipAnomalySeverity = 0.0f, shipAnomalyTime = 0.0f;
    bool shipAnomalyActive = false;
    int shipDeadEngines = 0;
    bool shipDivert = false, shipSplashed = false, shipRemote = false;   // remote = far from the pad
    float shipTargetX = 0.0f, shipDivertTime = -1.0f, shipSplashT = 0.0f, shipSplashX = 0.0f;

    // Orbital flight (see orbit.h).
    OrbitPhase orbit = ORB_NONE;
    double orbY = 0, orbS = 0, orbVr = 0, orbVt = 0;    // height, ground distance flown, speed up, speed along
    float orbitT = 0.0f, orbitHigh = 0.0f, orbitLow = 0.0f;
    bool orbitReached = false, orbitDone = false, orbitFailed = false, deorbitNow = false, refuelled = false;
    float doorOpen = 0.0f, deployTime = -1.0f;
    float tankerX = 0, tankerY = 0, tankerVX = 0, tankerVY = 0, dockSpeed = 0;
    int dockBumps = 0;
    bool aboard = false, beenAboard = false, castOff = false, undocked = false;     // the space station: the player floats around in there; has been; wants to leave; is gone
    int stationJobs = 0;                                 // done in there
    float shipRcsX = 0, shipRcsY = 0, shipLift = 0;      // thrusters; shipLift = player input
    float predictT = 0, landingMiss = 0, windowTime = 0, deorbitGoal = 0, entryLift = 0;
    float shipShift = 0;            // one-off jump of the place on screen, for the camera

    // To the Moon (see moon.h).
    bool luna = false;              // height and speeds are measured from the Moon, not from the Earth
    double clock = 0;               // mission time without rounding: this flight takes days
    double eventAt = 0;             // on that clock: the next burn, or the next look at the course
    double trimX = 0, trimY = 0;    // course correction still to fly, along fixed axes
    double landClock = -1;          // touchdown on the Moon
    double boardClock = -1;         // the crew was called back
    float moonX = 0.0f;             // where it stands, from the middle of the landing site
    int trims = 0;
    bool trimming = false, moonOrbited = false, moonLanded = false, moonLeft = false;
    bool rush = false;              // T: time runs ahead to the next burn
    bool crewMoved = false;         // from the lander to the ship with the heat shield: that is the one that flies on
    float moonSpeed = 0;            // at touchdown

    // To Mars (see mars.h).
    int realm = 0;                  // what pulls: the Earth, the Sun or Mars. Heights and speeds are measured from there
    double earthPhase = 0, marsPhase = 0;       // where the two are round the Sun at liftoff
    double marsTurn = 0;            // how far round Mars the base lies
    double marsDue = 0;             // planned arrival, on the clock
    double leftEarth = -1;          // end of the burn, on the clock
    double skipped = 0;             // time that was jumped over: not part of the mission time
    bool marsLanded = false;
    bool twoTowers = false;         // Starship has a tower of its own, at pad 1 (upgrades.h)
    float padShift = 0.0f;          // how far its way home has been moved over to there, 0..1
    int crewLevel = 0, tileLevel = 0;       // how well both are looked after between flights
    int marsBase = 0;               // landings before this one: what stands there (see mars_base.h)

    // Flown by hand (see free_flight.h).
    int sas = 0;                    // SasMode
    float sasHold = 0.0f;           // attitude the stability assist holds
    float shipOmega = 0.0f, shipGimbal = 0.0f;
    float shipAoA = 0.0f;           // between the hull and the airflow (rad)
    float hullDamage = 0.0f;        // 1 = it comes apart
    float freeImpact = 1e9f;        // where it comes down if nothing is done, from the tower; 1e9 = nowhere

    // Landing help (see landing_help.h).
    bool help = false, helpTouched = false;     // on; the player has switched it by hand on this flight
    int helpStep = 0;               // HelpStep
    float helpPush = 0.0f;          // player input: -1 let it fall, 1 full thrust
    float helpT = 0.0f, helpLookT = 0.0f;
    bool helpLight = false, helpAsk = false;    // only the balance is kept, flip and burn are the player's; the player wants to flip
    float helpTrig = 0.0f, helpLast = 1e9f;     // the trigger, smoothed; how high it would stop if it flipped now and gave nearly everything
    bool helpCut = false, helpFlip = false;     // the thrust held down does not count until it is let go; it has turned upright to land
    float helpImpact = 1e9f, helpStop = 1e9f, helpDrift = 0.0f;     // where it comes down; how high it would stop if it flipped now, and how far to the side

    // Minigame flight (see arcade.h).
    Hand handStage = HAND_AUTO, handCut = HAND_AUTO, handBurn = HAND_AUTO, handArms = HAND_AUTO;      // staging, end of the boostback, landing burn, arms
    Hand handFlip = HAND_AUTO, handLight = HAND_AUTO, handCatch = HAND_AUTO;     // Starship: flip, landing engines, arms
    float handThrottle = -1.0f;     // of the stack; -1 = the autopilot's
    float handSteer = 0.0f;         // 0..1: how much of centring Starship over the arms is up to the player
    float gust = 0.0f;              // sideways push on Starship
    float entryTrim = 0.0f, entryHeat = 0.0f;    // in the belly-flop: nose up or down, and what that adds to the heat

    // The tests (see missions.h).
    int hopStep = 0;                // on the stand, on its way up, on its own
    float hopT = 0.0f;              // seconds it has been hanging up there
    float fireT = -99.0f, fireIn = 0.0f, fireOut = 0.0f, fireBad = 0.0f;      // since ignition; time with the right thrust and without; far off for so long
    bool fireDone = false, fireStopped = false, fireLever = false;      // stopped = by the computer; the trigger is the throttle

    // Challenge: the player lands it.
    float thrustKey = 0.0f;       // challenge: thrust key, +1 full, -1 cut, 0 hold the speed
    bool challengeOn = false;       // control has been handed over
    float windScale = 1.0f;
    float challengeWind = 1.6f, challengeFuel = 1.0f;       // what a landing by hand has to deal with, see daily.h

    bool shipEngineCutoff = false;
    bool boosterEngineCutoff = false;
    bool shipAutoland = false;
    bool shipSeco = false;            // auto flight plan: engines off until the landing burn
    bool autoStaged = false;          // hot-staging was started by the booster autopilot

    // Re-entry: 0 = none, 1 = belly-flop, 2 = flip / landing
    bool autoEntry = true;
    int shipEntry = 0;
    float shipPitch = 0.0f;         // 0 = upright, ~1.5 = belly-flop
    float shipPitchTarget = 0.0f;
    float swingT = 99.0f, swingGoal = 0.0f, swingDamp = 0.42f;      // since the hull was thrown round, where to, and how soon it stops swinging
    float flipRoom = 0.0f;          // extra seconds between the flip and the catch
    bool shipSlam = false;          // braking hard for the arms
    float shipRoll = 1.0f;          // 1 = heat shield towards the viewer, 0 = rolled for the belly-flop, -1 = towards the viewer after turning back
    bool swoop = false;             // on the bent way home: shipX is measured along it (see approach.h)
    float swoopSize = 1.0f;         // how wide that goes round
    float shipBank = 0.0f, shipBankWas = 0.0f;      // leaning into a turn (rad)
    float shipHeat = 0.0f;          // 0..1 heating (drives the glow)
    float shipScorch = 0.0f;        // marks a re-entry has left (for the picture only)

    float stackY = 0;
    float stackVelocity = 0;

    float shipY = 0;
    float shipVelocity = 0;

    float boosterY = 0;
    float boosterVelocity = 0;

    float shipFuel = 100;
    float boosterFuel = 100;

    float shipThrottle = 1.0f;        // player command
    float shipThrottleActual = 0.0f;  // what the engines really do
    float boosterThrottle = 0.0f;
    bool boosterManual = false;        // B toggles autopilot / manual
    float boosterThrottleCmd = 0.0f;   // player command in manual mode

    float missionTime = 0;
    float separationTime = 0;

    float boosterRotation = 0;

    bool launched = false;
    bool separated = false;
    bool paused = false;

    bool shipCrashed = false;
    bool shipCaught = false;
    bool boosterCaught = false;
    bool boosterCrashed = false;

    // Engines lit for landing: only ever counts down (13-5-3 and 3-2-1). With a centre
    // engine out Super Heavy sets down on the two that are left (13-5-3-2).
    int boosterLandEngines = 13, shipLandEngines = 3;
    float backupWait = 0.0f;                               // an engine quit: seconds until its stand-in burns
    float backupTime = -1.0f;                              // when a middle engine first stood in for another
    float boosterBurnV = 0.0f, shipBurnV = 0.0f;           // descent speed at ignition, 0 = not lit yet
    float boosterEngineT = 99.0f, shipEngineT = 99.0f;     // time since the last change

    bool shipBurning = false;
    bool boosterBurning = false;

    bool shipExplodeEvent = false;
    bool boosterExplodeEvent = false;

    float shipG = 1.0f, boosterG = 1.0f;   // felt acceleration (g), for the HUD
    float maxQ = 0.0f, maxQTime = 0.0f;    // peak dynamic pressure on the way up (Pa)
    float stagingTime = -1.0f;             // mission time of separation
    float stagingGap = 0.0f;               // room between the two along the hull
    float stagingBlast = 0.0f;             // how hard the ship's exhaust hits the booster, 0..1

    float shake = 0.0f;

    // Sideways motion (X axis) and wind
    float shipX = 0.0f, shipVX = 0.0f;
    float boosterX = 0.0f, boosterVX = 0.0f;
    float shipSteer = 0.0f, boosterSteer = 0.0f;   // player input -1..1
    bool lateralAssist = true;
    float windNow = 0.0f;

    // Catch animation state
    bool shipCatching = false;
    float shipCatchT = 0.0f, shipCatchStartY = 0.0f, shipCatchStartX = 0.0f;
    bool boosterCatching = false;
    float boosterCatchT = 0.0f, boosterCatchStartY = 0.0f, boosterCatchStartX = 0.0f;
    bool shipMissed = false;
    bool boosterMissed = false;

    // Landing accuracy score (0..100, -1 = not scored yet)
    float shipScore = -1.0f, boosterScore = -1.0f;
    float shipCatchSpeed = 0.0f, shipCatchOffset = 0.0f;
    float boosterCatchSpeed = 0.0f, boosterCatchOffset = 0.0f;

    BoosterPhase boosterPhase = ATTACHED;

    // The third dimension (see side_flight.h). Everything above happens in one upright plane; these say how far each
    // of the two is beside it, and how its hull leans out of it. Files of flights from before V50 end above this line.
    alignas(8) Sideways shipOut;
    Sideways boosterOut;                    // the whole stack until they part
    float cross = 0.0f;                     // how much of the wind blows across the plane
    float dogleg = 0.0f;                    // the stack leans this far to one side on its way up (rad)
    float sideSteer = 0.0f, sideT = 99.0f;  // player input, > 0 towards the viewer (+z); seconds since the last one
    bool sideHands = false;                 // that input goes to Super Heavy
};

// A flight that counts: not one of the short landing challenges.
inline bool WholeFlight(const Simulation &s) { return s.challenge == CHALLENGE_NONE || s.challenge == CHALLENGE_GAMES; }

inline float AirOf(const Simulation &s) { return PLANETS[s.planet].air; }
// A landing by hand on a world without air is a short hop: from a real climb it would take ten minutes to fall back.
inline bool ShortHop(const Simulation &s) { return !WholeFlight(s) && AirOf(s) < 0.5f && s.mission == MISSION_HOP; }
inline float WindOf(const Simulation &s) { return PLANETS[s.planet].wind * s.windScale; }

const float LEG_HEIGHT = 0.95f;             // on legs the engines stay this far off the ground
inline bool MarsMission(const Simulation &s) { return s.mission == MISSION_MARS && s.challenge == CHALLENGE_NONE; }
// Tests of a single vehicle, close to the ground, and the mission with the telescope (see missions.h).
inline bool TestHop(const Simulation &s) { return s.mission == MISSION_TEST_HOP && s.challenge == CHALLENGE_NONE; }
inline bool StaticFire(const Simulation &s) { return s.mission == MISSION_FIRE && s.challenge == CHALLENGE_NONE; }
inline bool TestFlight(const Simulation &s) { return TestHop(s) || StaticFire(s); }
inline bool ScopeMission(const Simulation &s) { return s.mission == MISSION_SCOPE && s.challenge == CHALLENGE_NONE; }
// Between the road and the beach: the stand it starts from, and the circle it comes back to.
const float HOP_STAND_X = 45.0f, HOP_STAND_TOP = GROUND_Y + 1.25f, HOP_PAD_X = 57.0f, HOP_PAD_R = 7.0f, HOP_PAD_TOP = GROUND_Y + 0.10f, HOP_LEGS = 0.22f;

// Missions that last for days, and a clock that tells how long exactly.
inline bool LongMission(const Simulation &s) { return s.mission == MISSION_MOON || s.mission == MISSION_MARS; }
inline double FlightClock(const Simulation &s) { return LongMission(s) ? s.clock : (double)s.missionTime; }

// Where the engine end of Starship comes to rest: on Mars it stands on legs.
float SwoopX(const Simulation &s, float way);       // see approach.h
inline float ShipGround(const Simulation &s, float x) { return s.swoop ? SwoopX(s, x) : x; }      // shipX and the like as a place on the map
inline float ShipFloor(const Simulation &s, float x) { return TestHop(s) && !OverSea(s.planet, x) ? (fabsf(x - HOP_PAD_X) < HOP_PAD_R ? HOP_PAD_TOP : GROUND_Y) + HOP_LEGS : MarsMission(s) && s.planet == 1 ? GROUND_Y + LEG_HEIGHT : GroundAt(ShipGround(s, x), s.planet); }
// Where Starship comes down: the arms, or the surface when it cannot be caught.
inline float ShipGoalY(const Simulation &s) { return s.shipDivert ? ShipFloor(s, s.shipTargetX) : CATCH_HEIGHT; }

const char *PhaseName(BoosterPhase p);

// How many engines are lit in the current phase.
int ActiveBoosterEngines(const Simulation &s);
// Which ones burn, one bit each (0-2 centre, 3-12 middle ring, 13-32 outside): without the
// failed ones, with the middle engines that stand in for them. backups = only those.
unsigned long long BoosterEnginesLit(const Simulation &s, unsigned long long *backups = nullptr);
int BoosterEnginesRunning(const Simulation &s);
int ActiveShipEngines(const Simulation &s);

// Shuts landing engines down in steps as the descent slows. first / second =
// speeds, as a share of the ignition speed, where the next group goes out.
void StepLandingEngines(int &engines, float &burnV, float &sinceChange, float descent, float throttle,
                        const int counts[3], float first, float second, float dt);

void ResetSimulation(Simulation &s);

// Ship centre above the booster centre while stacked.
const float STACK_ARM = 0.5f * (BOOSTER_HEIGHT + SHIP_HEIGHT);

// Base height of the ship on the (tilted) stack.
inline float StackedShipY(const Simulation &s)
{
    return s.stackY + 0.5f * BOOSTER_HEIGHT + STACK_ARM * cosf(s.boosterRotation) * cosf(s.boosterOut.lean) - 0.5f * SHIP_HEIGHT;
}

void Separate(Simulation &s); // Starts the hot-staging sequence (not an instant detach).

float ScoreCatch(float speed, float maxSpeed, float offset, float vx, float fuel);

const char *GradeFor(float score);

// Sideways wind push (stronger higher up).
float WindAccel(float t, float y, float strength);

void UpdateLateral(float &x, float &vx, float y, float t, float wind, float steerAcc, float dt);

// Auto-hold: cancels most of the wind and pulls back to the tower centerline.
float AssistSteer(float x, float vx, float y, float t, float wind);

void UpdateSimulation(Simulation &s, float dt);
void MoveSurfaces(Simulation &s, float dt);         // grid fins and flaps follow what the flight asks for

void UpdateStack(Simulation &s, float dt);      // until the stages part
float StackMass(const Simulation &s);           // 1 = full tanks

// Altitude where the ship would stop if it started the flip-and-burn now
// (forward simulation with drag; far below zero = it would come down first).
float PredictFlipStopAltitude(const Simulation &s);

void UpdateShip(Simulation &s, float dt);

void UpdateBooster(Simulation &s, float dt);
void CutBoostback(Simulation &s);               // engines off now, wherever that takes it
