// What there is in a space program: research, parts, instruments, buildings, contracts (see program.h).

#include "program.h"

namespace program
{
const char *const MODE_NAME[MODES] = {"CAREER", "SCIENCE", "SANDBOX"};
const char *const MODE_WHAT[MODES] = {
    "The whole job. Contracts bring money, flights bring science, and both are short. You start with a test stand, one kind of engine and a lot of sand.",
    "No money, no contracts, every building finished. Only what you find out on your flights opens the next part of the tech tree.",
    "Everything is there from the first day: all parts, all missions, all buildings. Build something silly and see how far it gets."};
const char *const SKILL_NAME[SKILLS] = {"EASY", "NORMAL", "HARD"};
const char *const SKILL_WHAT[SKILLS] = {
    "250 M to start with, contracts pay a third more, and things break half as often. A flight can be taken back at any time.",
    "150 M to start with. A lost rocket hurts, a caught one pays for the next.",
    "110 M to start with, contracts pay less, things break more often. No quicksaves, nothing can be taken back, and people can be lost."};

// ---------------------------------------------------------------- research
static const TechInfo TECH[TECHS] = {
    {"PROTOTYPES", "One ship, three engines, a stand in the sand. Everybody starts here.", "STATIC FIRE, TEN KILOMETRE HOP, THERMOMETER", 0, {-1, -1}, 0, 1.5f},
    {"WEATHER STATION", "Before you shoot at the sky you should know what it is made of.", "BAROMETER, CAMERA", 6, {T_PROTOTYPE, -1}, 1, 2.6f},
    {"FULL STACK", "Thirty-three engines below, six above. Tall enough to need its own weather.", "BIG RUZ: LAUNCH, AND FREE FLIGHT BY HAND. BOTH COME DOWN AT SEA", 10, {T_PROTOTYPE, -1}, 1, 0.9f},
    {"KOMODO 2", "Half the pipes, more thrust. The other half of the pipes is on somebody's desk.", "ENGINES WITH 18% MORE THRUST, AND FEWER FAILURES", 20, {T_STACK, -1}, 2, 0.0f},
    {"CATCH ARMS", "Landing legs are heavy. A tower that grabs the rocket out of the air is only heavy for the tower.", "BOTH CAN BE CAUGHT, AND A CAUGHT ROCKET FLIES AGAIN", 26, {T_STACK, -1}, 2, 1.2f},
    {"BETTER TILES", "They stay on now. Most of them. The glue department is very proud.", "HEAT SHIELD THAT FAILS LESS OFTEN", 18, {T_WEATHER, -1}, 2, 2.6f},
    {"BLOCK 2", "Longer tanks, thinner walls.", "TANKS WITH A THIRD MORE PROPELLANT FOR RUZSHIP", 45, {T_RAPTOR2, -1}, 3, 0.0f},
    {"PAYLOAD DOOR", "A slot in the side that lets things out. In orbit, if at all possible.", "REAL ORBITS: THE BINTANGNET MISSION, WITH UP TO 250 T OF SATELLITES", 40, {T_ARMS, -1}, 3, 1.2f},
    {"ANTENNA", "Data that is already on the ground cannot burn up.", "WHAT YOU MEASURE IS SENT HOME AT ONCE", 30, {T_TILES2, -1}, 3, 2.6f},
    {"CREW CABIN", "Seats, air, a toilet. The toilet took longest.", "UP TO THREE PEOPLE ON BOARD, AND THEIR REPORTS", 35, {T_ARMS, T_WEATHER}, 3, 1.9f},
    {"BIG CARGO", "A cradle for things that must not be shaken, and a bill for everything that is.", "THE SPACE TELESCOPE", 60, {T_BLOCK2, T_DOOR}, 4, 0.0f},
    {"DOCKING PORT", "Two ships, back to back, very slowly.", "THE TANKER: FULL TANKS IN ORBIT", 65, {T_DOOR, -1}, 4, 1.2f},
    {"FLYING LABORATORY", "Two boxes. One counts what flies through you, the other one takes light apart.", "RADIATION COUNTER, SPECTROMETER, AND EXPERIMENTS THAT RUN BY THEMSELVES", 55, {T_ANTENNA, -1}, 4, 2.6f},
    {"LIFE SUPPORT", "Yesterday's coffee becomes tomorrow's coffee.", "THE SPACE STATION, AND A GARDEN IN A BOX", 70, {T_CABIN, T_DOCK}, 5, 1.7f},
    {"KOMODO 3", "So simple it looks unfinished. It is not.", "ENGINES WITH 41% MORE THRUST THAN THE FIRST ONES", 90, {T_BLOCK2, -1}, 5, 0.0f},
    {"METAL TILES", "Heavier, tougher, and they ring like a bell.", "THE BEST HEAT SHIELD THERE IS", 80, {T_LAB, -1}, 5, 2.6f},
    {"BLOCK 3", "As long as the hall allows, and one metre more.", "THE BIGGEST TANKS: 200 T AND MORE INTO ORBIT", 130, {T_RAPTOR3, -1}, 6, 0.0f},
    {"LUNAR LANDER", "White, tall, with a lift. The lift is the part everybody asks about.", "THE MOON, AND SAMPLES FROM THE GROUND", 140, {T_LIFE, T_DOCK}, 6, 1.5f},
    {"MARS", "Twelve people, two hundred days, one try. Pack a book.", "MARS", 600, {T_LANDER, T_BLOCK3}, 7, 1.2f},
};
const TechInfo &TechOf(int t) { return TECH[t]; }

// ---------------------------------------------------------------- parts
const EngineInfo ENGINES[GRADES] = {
    {"KOMODO 1", "The first ones. Loud, thirsty, and full of pipes nobody can explain.", 0.85f, 0.97f, 0.08f, 16, 6, T_PROTOTYPE},
    {"KOMODO 2", "Simpler and stronger.", 1.00f, 1.00f, 0.00f, 22, 8, T_RAPTOR2},
    {"KOMODO 3", "Everything that could be left out has been left out.", 1.20f, 1.03f, -0.06f, 30, 11, T_RAPTOR3},
};
const TankInfo TANKS[GRADES] = {
    {"BLOCK 1", "Short tanks. Fine for the first steps; hardly anything heavy gets into orbit.", 0.90f, 0.60f, 0.97f, 0.95f, 34, 24, T_PROTOTYPE, 1},
    {"BLOCK 2", "A third more propellant for RuzShip.", 1.00f, 0.80f, 1.00f, 1.00f, 40, 30, T_BLOCK2, 2},
    {"BLOCK 3", "The big one.", 1.10f, 1.05f, 1.03f, 1.06f, 48, 38, T_BLOCK3, 3},
};
const TileInfo TILES[GRADES] = {
    {"FIRST TILES", "Eighteen thousand of them, and a bucket for the ones that fall off.", 1.25f, 0.10f, 4, T_PROTOTYPE},
    {"BETTER TILES", "New glue, and felt underneath.", 1.00f, 0.00f, 8, T_TILES2},
    {"METAL TILES", "They do not crack, and they do not care.", 0.70f, -0.10f, 15, T_TILES3},
};

// ---------------------------------------------------------------- science
static const ExperimentInfo TOOLS[EXPERIMENTS] = {
    {"THERMOMETER", "How warm is it? The most useful question there is.", 2, T_PROTOTYPE, 0},
    {"BAROMETER", "Counts the air that is left.", 2, T_WEATHER, 1},
    {"CAMERA", "Pictures. The only instrument the press understands.", 3, T_WEATHER, 1},
    {"CREW REPORT", "Somebody looks out of the window and says what they see. Needs somebody.", 3, T_CABIN, 0},
    {"RADIATION COUNTER", "Clicks. More clicks are worse.", 4, T_LAB, 2},
    {"SPECTROMETER", "Takes light apart and tells you what it has met on its way.", 5, T_LAB, 3},
    {"GARDEN BOX", "Lettuce, lamp, water. The only crew member that never complains.", 5, T_LIFE, 2},
    {"GROUND SAMPLE", "A shovel, a bag, and somebody to hold them.", 6, T_LANDER, 1},
};
static const PlaceInfo WHERE[PLACES] = {
    {"ON THE PAD", 0.5f}, {"LOWER AIR", 1.0f}, {"UPPER AIR", 1.5f}, {"EDGE OF SPACE", 2.5f}, {"RE-ENTRY", 3.5f}, {"EARTH ORBIT", 4.0f}, {"SPACE STATION", 5.0f}, {"IN THE SEA", 1.5f},
    {"HOME AGAIN", 0.5f}, {"BETWEEN EARTH AND MOON", 5.0f}, {"MOON ORBIT", 6.0f}, {"ON THE MOON", 8.0f}, {"ROUND THE SUN", 9.0f}, {"SKY OF MARS", 11.0f}, {"ON MARS", 15.0f},
};
const ExperimentInfo &ExperimentOf(int e) { return TOOLS[e]; }
const PlaceInfo &PlaceOf(int p) { return WHERE[p]; }

const char *NoteOf(int e, int p)
{
    static const char *const NOTE[EXPERIMENTS][PLACES] = {
        {   // thermometer
            "Warm on the sunny side. The tank next to it is at minus 180, and the thermometer would like to know why.",
            "It gets colder by six degrees for every kilometre. Somebody left the window open.",
            "Minus fifty-six. This is where the weather ends.",
            "The number means nothing out here, but it is very precise.",
            "It went up, and up, and then it said ERROR. We have written down ERROR.",
            "A hundred and twenty in the sun, minus a hundred in the shade, sixteen times a day.",
            "Twenty-two degrees. Somebody aboard likes it warm.",
            "Eighteen degrees. The fish are used to it.",
            "Still ticking as it cools. So are we.",
            "It turns slowly so that one side does not cook. Like a chicken.",
            "Below us it changes by three hundred degrees between breakfast and dinner.",
            "The ground is hot, the shadow of the ship is minus a hundred and seventy. One step apart.",
            "A little less sun every day. The heaters notice first.",
            "Thin air can be hot as well, if you hit it fast enough.",
            "Minus sixty at noon at the feet. At the head it is another twenty less.",
        },
        {   // barometer
            "A thousand and thirteen. Normal. Boring. Good.",
            "It falls so fast that the needle hums.",
            "A quarter of the air is above us, the rest is somebody else's problem.",
            "Zero. We tapped on it. Still zero.",
            "From zero to a lot. The needle is now bent.",
            nullptr, "One atmosphere, and it smells of tomatoes.",
            "A thousand and twenty, plus a wave.",
            "A thousand and thirteen again. It missed that number.",
            nullptr, nullptr, nullptr, nullptr,
            "Something is there! Not much. But something.",
            "Six. Not six hundred. Six.",
        },
        {   // camera
            "Everybody waves. One of them holds the hose the wrong way round.",
            "Beach, sea, and a very long shadow.",
            "The sky turns dark blue at the top, and nobody touched the brightness.",
            "The Earth is round. We have it on film now.",
            "Orange, pink, violet, and a flap that is smaller than it was.",
            "One picture every second: sunrise, sea, sunset, city lights, sunrise.",
            "Through the big window. Eleven pictures of the same cloud.",
            "Mostly water. One curious dolphin.",
            "The arms from very close. Closer than they say in the manual.",
            "The whole Earth fits behind a thumb.",
            "Craters in craters in craters.",
            "Footprints. They will be there in a million years, and so will the one where somebody slipped.",
            "Stars, stars, stars, and a small blue dot that everybody keeps looking for.",
            "Pink sky, and a canyon as long as a continent.",
            "Rocks. Beautiful rocks. We have taken four thousand pictures of rocks.",
        },
        {   // crew report
            "\"It creaks. They say it is supposed to creak.\"",
            "\"I can see my house from here. I left the lights on.\"",
            "\"It got quiet. Then I noticed it was me who stopped screaming.\"",
            "\"My pen is floating. My lunch is thinking about it.\"",
            "\"Like sitting inside a neon lamp. Ten out of ten. Never again. When do we go again?\"",
            "\"Every ninety minutes a sunrise. I have stopped getting up for them.\"",
            "\"Pip showed me round. The garden is nicer than mine.\"",
            "\"We are bobbing. Send a boat. Send one with biscuits.\"",
            "\"The tower caught us like an egg. A thirty-storey egg.\"",
            "\"I covered the Earth with my thumb. Then I took the thumb away again, quickly.\"",
            "\"Nobody is home on the far side. We checked.\"",
            "\"It smells of fireworks in here. That is the dust. It is in everything.\"",
            "\"Day eighty. We know all of each other's jokes now. All of them.\"",
            "\"The ground is coming up in a colour I have never landed on before.\"",
            "\"I had a sentence ready. Then I just said: wow.\"",
        },
        {   // radiation counter
            nullptr, nullptr,
            "Four times as much as at the beach. Pilots know.",
            "Click. Click. Clickclick.",
            nullptr,
            "Quiet, except over the South Atlantic, where it rattles for ten minutes.",
            "The water tanks are around the beds. Clever.",
            nullptr, nullptr,
            "The belts are behind us. The counter needs a rest.",
            "Nothing shields you here but good luck and aluminium.",
            "Two hundred times what we get at home. The lava tubes look better every minute.",
            "The sun coughed on day forty-one. Everybody slept in the pantry.",
            nullptr,
            "Half of space: the ground stops the other half.",
        },
        {   // spectrometer
            nullptr, nullptr, nullptr,
            "The last thin line of air is green. Oxygen.",
            nullptr,
            "Sodium, a trace of rocket, and forty thousand tonnes of dust a year.",
            "Somebody is frying something in module two.",
            nullptr, nullptr,
            "A tail of sodium behind the Moon, like a comet. Nobody sees it from the ground.",
            "Water in the shadow of the south pole. We measured twice. Then we celebrated.",
            "Titanium, iron, oxygen: a whole hardware shop, ground to flour.",
            "The light between the planets is dust, and most of that is from Mars.",
            "Carbon dioxide, a little argon, and a very little hope.",
            "Clay! Clay needs water. Water was here, for a long time.",
        },
        {   // garden box
            nullptr, nullptr, nullptr, nullptr, nullptr,
            "The roots do not know where down is. They went to the lamp to ask.",
            "Pip has put a name tag on every tomato.",
            nullptr, nullptr,
            "It turns its leaves to the window. The Earth is the brightest thing out there.",
            nullptr,
            "First lettuce on the Moon. It tastes of lettuce.",
            "Harvest on day one hundred and twelve: one salad for twelve people.",
            nullptr,
            "Red ground, washed three times, with a bean in it. The bean says yes.",
        },
        {   // sample
            nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
            "One bag of sea water. It leaks.",
            "Sand from the beach. We had to try the shovel somewhere.",
            nullptr, nullptr,
            "Four billion years old, and now it is on somebody's boots.",
            nullptr, nullptr,
            "Red on the outside, grey inside. And something dark in the middle that has to go to the big laboratory at home.",
        },
    };
    return NOTE[e][p];
}

// ---------------------------------------------------------------- buildings
static const FacilityInfo BUILT[FACILITIES] = {
    {"MISSION CONTROL", "Phones, screens, and people who say \"go\". More desks can look after more contracts, and bigger customers call.", {60, 180},
        {"2 CONTRACTS AT A TIME", "4 CONTRACTS AT A TIME", "6 CONTRACTS AT A TIME"}},
    {"RESEARCH LAB", "Where data turns into parts. A bigger lab sees further into the tech tree.", {70, 260},
        {"THE FIRST 3 COLUMNS OF THE TREE", "THE FIRST 6 COLUMNS OF THE TREE", "THE WHOLE TREE"}},
    {"ASSEMBLY HALL", "The Mega Bays. Stronger cranes lift heavier cargo and more instruments into the ship.", {60, 200},
        {"40 T OF CARGO, 2 INSTRUMENTS", "120 T OF CARGO, 5 INSTRUMENTS", "250 T OF CARGO, ALL INSTRUMENTS"}},
    {"LAUNCH PAD", "Steel, concrete and a very large amount of water. A longer rocket needs a stronger one.", {80, 240},
        {"CARRIES BLOCK 1", "CARRIES BLOCK 2", "CARRIES BLOCK 3"}},
    {"CREW QUARTERS", "Beds, a gym, a kitchen that is open at three in the morning.", {40, 120},
        {"ROOM FOR 3 PEOPLE", "ROOM FOR 6 PEOPLE", "ROOM FOR 12 PEOPLE"}},
    {"TRACKING STATION", "Dishes that listen. With an antenna on the ship, what it measured is safe even if the ship is not.", {50, 160},
        {"40% OF THE DATA OF A LOST SHIP", "75% OF IT, 10% MORE SCIENCE", "ALL OF IT, 20% MORE SCIENCE"}},
};
const FacilityInfo &FacilityOf(int f) { return BUILT[f]; }

// ---------------------------------------------------------------- people
const char *const JOB_NAME[JOBS] = {"PILOT", "ENGINEER", "SCIENTIST"};
const char *const JOB_WHAT[JOBS] = {
    "What you fly by hand pays 8% more for every star.",
    "Things break less often: 2% for every star.",
    "8% more science for every star."};
int Stars(const Person &p) { const int f = p.flights; return f >= 14 ? 5 : f >= 9 ? 4 : f >= 5 ? 3 : f >= 2 ? 2 : f >= 1 ? 1 : 0; }

// ---------------------------------------------------------------- missions
static const MissionInfo FLIGHTS[MISSIONS] = {
    {MISSION_FIRE, T_PROTOTYPE, "STATIC FIRE", "Big Ruz stays on the pad and lights all 33 engines. You hold the lever.", 4, false, false, false},
    {MISSION_TEST_HOP, T_PROTOTYPE, "TEN KILOMETRE HOP", "RuzShip alone: up on three engines, down on its belly, a flip, and onto the circle.", 6, false, false, true},
    {MISSION_HOP, T_STACK, "LAUNCH", "The whole stack, up to the edge of space and back.", 14, true, false, true},
    {MISSION_FREE, T_STACK, "FREE FLIGHT", "The whole stack, and you fly it yourself, as far as it goes.", 14, true, false, true},
    {MISSION_STARLINK, T_DOOR, "SATELLITES", "Into orbit, door open, twelve satellites out. The cargo is their weight.", 18, true, true, true},
    {MISSION_TANKER, T_DOCK, "TANKER DOCKING", "Meet the tanker in orbit and fill up.", 32, true, true, false},
    {MISSION_SCOPE, T_CARGO, "SPACE TELESCOPE", "Sixty tonnes of gold and glass. Do not drop it.", 26, true, true, false},
    {MISSION_STATION, T_LIFE, "SPACE STATION", "Supplies up, a few jobs aboard, home again.", 24, true, true, true},
    {MISSION_MOON, T_LANDER, "MOON", "Fill up, fly there, land, come home.", 80, true, true, true},
    {MISSION_MARS, T_MARS, "MARS", "Fill up, burn, wait half a year, land. The ship stays there.", 130, true, true, true},
};
const MissionInfo &MissionOf(int i) { return FLIGHTS[i]; }
const MissionInfo &InfoOf(int mission) { for (const MissionInfo &m : FLIGHTS) if (m.mission == mission) return m; return FLIGHTS[2]; }

// ---------------------------------------------------------------- firsts
static const FirstInfo NEW[FIRSTS] = {
    {"FIRST FIRE", "All 33 engines at once", 12, 3, 2}, {"FIRST HOP", "Up, down, and in one piece", 25, 5, 4}, {"FIRST LAUNCH", "The full stack leaves the pad", 45, 6, 5},
    {"EDGE OF SPACE", "Eighty kilometres up", 25, 6, 4}, {"FIRST CATCH", "Big Ruz in the arms", 45, 8, 8}, {"RUZSHIP CAUGHT", "The arms can hold that one too", 45, 8, 8},
    {"FLOWN AGAIN", "The same booster, a second time", 25, 5, 4}, {"FIRST ORBIT", "All the way round", 60, 12, 10}, {"DELIVERY", "Satellites in orbit", 35, 8, 6},
    {"LOOK, NO COMPUTER", "Orbit, flown by hand", 40, 10, 8}, {"PETROL STATION", "Full tanks in orbit", 50, 12, 8}, {"A NEW EYE", "The telescope is open", 55, 14, 9},
    {"PEOPLE IN SPACE", "Somebody was up there, and is back", 50, 12, 10}, {"VISITORS", "Docked with the station", 55, 12, 9}, {"THE MOON", "Somebody stands on it", 150, 30, 20},
    {"THERE AND BACK", "Home from the Moon", 80, 15, 10}, {"MARS", "Another planet", 400, 60, 40},
};
const FirstInfo &FirstOf(int w) { return NEW[w]; }

// ---------------------------------------------------------------- contracts
static const char *const CLIENTS[] = {"COASTLINE RADIO", "THE WEATHER OFFICE", "NORTHWIND UNIVERSITY", "ORBIT TOURS", "BLUE MARBLE INSTITUTE", "SAND AND SEA TV", "AXOLOTL FOUNDATION", "THE MAP MAKERS",
    "MOONSHINE MINING", "RED HORIZON", "TALL THINGS INC.", "SOMEBODY'S UNCLE", "NIGHT OWL NETWORKS", "THE INSURANCE PEOPLE"};
const char *ClientOf(const Contract &c) { return CLIENTS[c.client % (int)(sizeof(CLIENTS) / sizeof(CLIENTS[0]))]; }

const char *ContractName(const Contract &c)
{
    static const char *const NAME[KINDS] = {"ENGINE TEST", "HOP AND LAND", "SOUNDING FLIGHT", "CATCH BIG RUZ", "CATCH RUZSHIP", "CATCH THEM BOTH", "USED ROCKET", "DATA WANTED", "SATELLITE DELIVERY",
        "ORBIT BY HAND", "LANDING BY HAND", "FUEL DEPOT", "NEW TELESCOPE", "TOURISTS", "STATION SUPPLIES", "ODD JOBS IN ORBIT", "MOON LANDING", "MARS EXPRESS"};
    return NAME[c.kind];
}
std::string ContractTask(const Contract &c)
{
    std::string t;
    switch (c.kind)
    {
        case K_FIRE: t = TextFormat("Keep all 33 engines on the green line for %d%% of a static fire.", c.need); break;
        case K_HOP: t = c.need > 0 ? std::string(TextFormat("Fly the ten kilometre hop with %d t of ballast and land on the circle.", c.need)) : std::string("Fly the ten kilometre hop and land on the circle."); break;
        case K_LAUNCH: t = TextFormat("Carry %d t of instruments to the edge of space with the full stack.", c.need); break;
        case K_BOOSTER: t = "Launch the full stack and catch Big Ruz at the tower"; break;
        case K_SHIP: t = c.need > 0 ? std::string(TextFormat("Catch RuzShip with at least %d points for accuracy", c.need)) : std::string("Catch RuzShip at the tower"); break;
        case K_BOTH: t = "Catch Big Ruz and RuzShip on the same flight"; break;
        case K_REUSE: t = TextFormat("Fly a booster that has flown at least %d %s before, and catch it again.", c.need, c.need == 1 ? "time" : "times"); break;
        case K_SCIENCE: t = std::string("Bring home data: ") + ExperimentOf(c.tool).name + ", " + PlaceOf(c.place).name + "."; break;
        case K_SATS: t = TextFormat("Put twelve satellites into orbit, %d t altogether.", c.need); break;
        case K_HAND_ORBIT: t = "Free flight: reach a stable orbit by hand."; break;
        case K_HAND_LAND: t = "Free flight: bring RuzShip back into the arms."; break;
        case K_DOCK: t = c.need ? "Dock with the tanker by hand and fill up." : "Dock with the tanker and fill up."; break;
        case K_SCOPE: t = "Take our telescope to orbit and wait until it is open."; break;
        case K_CREW: t = TextFormat("Take %d %s to orbit and bring them back in one piece.", c.need, c.need == 1 ? "person" : "people"); break;
        case K_STATION: t = TextFormat("Bring %d t of supplies to the space station.", c.need); break;
        case K_JOBS: t = TextFormat("Go aboard the station and finish %d of the jobs there.", c.need); break;
        case K_MOON: t = c.need > 0 ? std::string(TextFormat("Land %d t of equipment on the Moon, and come home.", c.need)) : std::string("Land on the Moon and come home."); break;
        case K_MARS: t = c.need > 0 ? std::string(TextFormat("Land %d t of cargo on Mars.", c.need)) : std::string("Land on Mars."); break;
        default: break;
    }
    if (c.when == AT_NIGHT) t += t.back() == '.' ? " At night." : ", at night.";
    else if (c.when == IN_A_STORM) t += t.back() == '.' ? " In a storm." : ", in a storm.";
    else if (t.back() != '.') t += '.';
    return t;
}
int MissionFor(const Contract &c)
{
    static const int BY[KINDS] = {MISSION_FIRE, MISSION_TEST_HOP, MISSION_HOP, MISSION_HOP, MISSION_HOP, MISSION_HOP, MISSION_HOP, -1, MISSION_STARLINK, MISSION_FREE, MISSION_FREE, MISSION_TANKER, MISSION_SCOPE,
        MISSION_STARLINK, MISSION_STATION, MISSION_STATION, MISSION_MOON, MISSION_MARS};
    if (c.kind != K_SCIENCE) return BY[c.kind];
    switch (c.place)
    {
        case P_PAD: return MISSION_FIRE;
        case P_LOW: case P_HIGH: case P_HOME: return MISSION_TEST_HOP;
        case P_SPACE: case P_SEA: case P_ENTRY: return MISSION_HOP;
        case P_ORBIT: return MISSION_STARLINK;
        case P_STATION: return MISSION_STATION;
        case P_AWAY: case P_MOON_ORBIT: case P_MOON: return MISSION_MOON;
        default: return MISSION_MARS;
    }
}
}