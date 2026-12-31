#pragma once

// SPACE PROGRAM: the whole game as one long career, the way it is done in a space program game. A new program
// starts with a test stand and one engine type. Flights bring science, science opens the tech tree, contracts
// bring money, money buys rockets and buildings. Every program is a folder of its own under saves/.
//
// Nothing that happens in a flight counts before it is over: until then it can be taken back to the launch, or
// to a quicksave. program_data.cpp holds what there is, program.cpp the books, program_flight.cpp what happens
// in the air, program_ui.cpp and program_hud.cpp the pictures.

#include "simulation.h"
#include <string>
#include <vector>

namespace program
{
struct Report;
enum Mode { CAREER, SCIENCE, SANDBOX, MODES };
enum Skill { EASY, NORMAL, HARD, SKILLS };
extern const char *const MODE_NAME[MODES], *const MODE_WHAT[MODES], *const SKILL_NAME[SKILLS], *const SKILL_WHAT[SKILLS];

// ---------- research ----------
enum Tech
{
    T_PROTOTYPE, T_WEATHER, T_STACK, T_RAPTOR2, T_ARMS, T_TILES2, T_BLOCK2, T_DOOR, T_ANTENNA, T_CABIN,
    T_CARGO, T_DOCK, T_LAB, T_LIFE, T_RAPTOR3, T_TILES3, T_BLOCK3, T_LANDER, T_MARS, TECHS
};
struct TechInfo { const char *name, *what, *gives; int cost; int needs[2]; int col; float row; };      // needs: -1 = nothing
const int TECH_COLS = 8;
const TechInfo &TechOf(int t);

// ---------- parts ----------
const int GRADES = 3;                       // of engines, tanks and tiles
struct EngineInfo { const char *name, *what; float thrust, isp, risk; int priceB, priceS, tech; };
struct TankInfo { const char *name, *what; float tankB, tankS, dryB, dryS; int priceB, priceS, tech, pad; };
struct TileInfo { const char *name, *what; float heat, risk; int price, tech; };
extern const EngineInfo ENGINES[GRADES];
extern const TankInfo TANKS[GRADES];
extern const TileInfo TILES[GRADES];

// ---------- science ----------
enum Experiment { E_THERMO, E_BARO, E_CAMERA, E_CREW, E_COUNTER, E_SPECTRO, E_PLANTS, E_SAMPLE, EXPERIMENTS };
enum Place { P_PAD, P_LOW, P_HIGH, P_SPACE, P_ENTRY, P_ORBIT, P_STATION, P_SEA, P_HOME, P_AWAY, P_MOON_ORBIT, P_MOON, P_SUN, P_MARS_AIR, P_MARS, PLACES };
struct ExperimentInfo { const char *name, *what; int worth, tech, price; };
struct PlaceInfo { const char *name; float times; };
const ExperimentInfo &ExperimentOf(int e);
const PlaceInfo &PlaceOf(int p);
const char *NoteOf(int e, int p);           // what was found out there; null = it does not work there

// ---------- buildings ----------
enum Facility { F_CONTROL, F_LAB, F_HALL, F_PAD, F_CREW, F_DISH, FACILITIES };
struct FacilityInfo { const char *name, *what; int price[2]; const char *gain[3]; };
const FacilityInfo &FacilityOf(int f);

// ---------- people ----------
enum Job { PILOT, ENGINEER, SCIENTIST, JOBS };
extern const char *const JOB_NAME[JOBS], *const JOB_WHAT[JOBS];
struct Person { std::string name; int job = PILOT, flights = 0; bool lost = false; };
int Stars(const Person &p);                 // 0..5
const int SEATS = 3;

// ---------- what flies ----------
struct Design
{
    int mission = MISSION_TEST_HOP;
    int engines = 0, tanks = 0, tiles = 0;
    int cargo = 0;                          // t
    unsigned kit = 1;                       // one bit per experiment
    int crew[SEATS] = {-1, -1, -1};         // who sits where: number in the list of people
    int landing = LANDING_AUTO;
    int time = 1, weather = 0;
};
struct MissionInfo { int mission, tech; const char *name, *what; int ops; bool stack, orbit, cargo; };     // ops = propellant and people, M
const int MISSIONS = 10;
const MissionInfo &MissionOf(int i);        // in the order they are learned
const MissionInfo &InfoOf(int mission);

struct Price { int booster = 0, ship = 0, ops = 0, kit = 0; int All() const { return booster + ship + ops + kit; } };

// ---------- contracts ----------
enum Kind
{
    K_FIRE, K_HOP, K_LAUNCH, K_BOOSTER, K_SHIP, K_BOTH, K_REUSE, K_SCIENCE, K_SATS, K_HAND_ORBIT, K_HAND_LAND, K_DOCK, K_SCOPE, K_CREW,
    K_STATION, K_JOBS, K_MOON, K_MARS, KINDS
};
enum { AT_ANY_TIME, AT_NIGHT, IN_A_STORM };
struct Contract
{
    int kind = 0, need = 0, tool = 0, place = 0, when = AT_ANY_TIME;
    int advance = 0, pay = 0, science = 0, fame = 0;
    int client = 0, left = 0;               // left = flights until it is too late; for an offer: until it is gone
};
const char *ContractName(const Contract &c);
std::string ContractTask(const Contract &c);
const char *ClientOf(const Contract &c);
int MissionFor(const Contract &c);          // a flight that can fulfil it, -1 = any

// ---------- things nobody had done before ----------
enum First
{
    W_FIRE, W_HOP, W_LAUNCH, W_SPACE, W_BOOSTER, W_SHIP, W_AGAIN, W_ORBIT, W_CARGO, W_HAND, W_DOCK, W_SCOPE, W_PEOPLE, W_STATION, W_MOON, W_MOON_HOME, W_MARS, FIRSTS
};
struct FirstInfo { const char *name, *what; int money, science, fame; };
const FirstInfo &FirstOf(int w);

// ---------- one flight ----------
// Plain numbers only: it goes into a quicksave as it is.
struct Flight
{
    bool on = false;                        // it stands on the pad, or flies
    bool started = false;                   // the countdown has begun: from here on it costs
    Design design;
    Price price;
    int number = 0;                         // of this program
    int reports = 0;
    unsigned char tool[EXPERIMENTS * PLACES] = {}, place[EXPERIMENTS * PLACES] = {};
    unsigned firsts = 0;                    // reached on this flight, one bit each
    bool lifted = false, parted = false, orbit = false, handOrbit = false, handLand = false, handDock = false, handMoon = false, shipHome = false;
    bool dished = false;                    // it could send its data home
    int sats = 0, jobs = 0, fire = -1;
    float handT = 0.0f, top = 0.0f;         // seconds without a break in which somebody flew it by hand; highest point
    int phaseWas = 0;
    unsigned told = 0;                      // contracts that were announced as done, one bit each
};

struct LogLine { int number = 0, mission = 0, booster = 0, ship = 0, money = 0, science = 0, contracts = 0; };      // booster, ship: Fate
enum Fate { NOT_THERE, CAUGHT_IT, WET, LOST_IT, STAYED };

// ---------- the program ----------
struct State
{
    std::string name;
    int mode = CAREER, skill = NORMAL;
    int money = 0, science = 0, fame = 0;
    int flights = 0;
    bool tech[TECHS] = {};
    int level[FACILITIES] = {1, 1, 1, 1, 1, 1};
    int seen[EXPERIMENTS][PLACES] = {};     // how often it was brought home
    unsigned firsts = 0;
    unsigned dice = 1;
    std::vector<Person> people;
    std::vector<Contract> offers, active;
    std::vector<LogLine> log;               // the newest at the end
    Design design;                          // as the assembly hall was left
    int best[4] = {};                       // most contracts on a flight, most science, heaviest cargo, most money
    int paidOut = 0, loans = 0;
};

// The programs on the disk.
struct SaveInfo { std::string folder, name; int mode, skill, money, science, fame, flights, techs; bool flying; long long when; };
std::vector<SaveInfo> Saves();              // the one played last comes first
bool Create(const std::string &name, int mode, int skill);      // and goes on with it. False: there is one of that name, or the disk is full
bool Load(const std::string &folder);
void PutAway(const std::string &folder);    // moves it to saves/put away/: nothing is ever deleted
void Leave();                               // back to the classic game
bool Save();
void Pretend(int mode, int stage);          // for tests and test pictures: a program in the middle of things, nothing is written

bool On();
const State &Get();
State &Edit();                              // for tests
bool Career();                              // money, contracts and buildings
bool Free();                                // sandbox: nothing has to be earned

// The books. All of them write the file.
bool Knows(int tech);
bool CanLearn(int tech);                    // everything before it is there, and the lab is big enough
bool Learn(int tech);
int LabCols();                              // how far into the tree the lab can see
int PriceOfLevel(int f);                    // 0 = finished
bool Enlarge(int f);
int CargoMost(); int KitMost(); int ActiveMost(); int PeopleMost();
bool BuyUpgrade(int up);                    // those of upgrades.h, out of the money of this program
bool Accept(int offer);
void GiveUp(int active);
int HirePrice();
bool Hire(int job);
std::string NextHire();                     // who that would be

// The assembly hall.
bool MissionOpen(int mission);
bool GradeOpen(int what, int grade);        // what: 0 engines, 1 tanks, 2 tiles
const char *GradeWhy(int what, int grade);  // why not
bool Fits(Design &d);                       // puts right what is not possible (any more); true = nothing had to be changed
Price PriceOf(const Design &d);
Vehicle VehicleOf(const Design &d);
float BoosterChance(const Design &d);       // of a failure
float ShipChance(const Design &d);
int CrewOf(const Design &d);
void SetDesign(const Design &d);
const char *NoGo(const Design &d);          // why it cannot fly, null = go

// The flight ahead, worked out by the same physics as the flight itself, a little in every picture.
struct Forecast
{
    bool possible = false, done = false;
    bool orbit = false;
    float atOrbit = 0.0f, atEnd = 0.0f;     // % of propellant left in Starship
    int booster = NOT_THERE, ship = NOT_THERE;
    float share = 0.0f;                     // how far the computer is
    double takes = 0.0;                     // s, the whole flight
};
const Forecast &Ahead(const Design &d, float ms);           // ms = how long it may think in this picture

// ---------- between the two halves of the books ----------
namespace books
{
void Spend(int millions);                   // below 0 it costs, never below nothing
void Renew(struct Report *r);               // help for somebody who is broke, and new offers
void Age(std::vector<Contract> &gone);      // a flight has gone by: what is too late now
void Log(const LogLine &l);
bool OnDisk();
std::string Folder();
}

// ---------- in flight (program_flight.cpp) ----------
Flight &Now();
void Prepare(Simulation &s);                // what the assembly hall built goes to the pad
void Ignite(Simulation &s);                 // the countdown begins
int Where(const Simulation &s);             // Place
int NewHere(const Simulation &s, float *worth = nullptr);       // experiments aboard that have something new to do here
struct Finding { int tool, place; float worth; };
std::vector<Finding> Run(const Simulation &s);                  // does them all
float WorthOf(int tool, int place, int before);                 // the first time everything, then less and less
struct News { std::string head, line; int kind; };              // kind 0 first, 1 contract, 2 science
bool Watch(const Simulation &s, float dt, bool byHand, News &news);     // once a picture; true: there is something to tell
bool Meets(const Contract &c, const Flight &f, const Simulation &s, bool over);
bool Over(const Simulation &s);             // nothing more can happen
std::string Next(const Simulation &s);      // what to do, for the line at the top

struct ReportLine { std::string text; int money = 0; float science = 0.0f; int fame = 0; int tone = 0; };        // tone: 0 plain, 1 good, 2 bad, 3 a headline
struct Report { bool ready = false; int number = 0, mission = 0; std::vector<ReportLine> lines; int money = 0, science = 0, fame = 0; int booster = 0, ship = 0; std::vector<Finding> found; };
const Report &Close(const Simulation &s);   // the flight is over: the books are written
const Report &LastReport();
void Drop();                                // it never happened: back to the assembly hall
void AskAgain();                            // the same rocket back on the pad, before the countdown

// Quicksaves. slot 0 = F5, 1 = the flight that was going on when the game was left.
bool KeepFlight(const Simulation &s, int time, int weather, int slot);
bool TakeFlight(Simulation &s, int &time, int &weather, int slot);
bool HasFlight(int slot);
void ForgetFlight(int slot);
}