// Main menu, flight setup and high scores.

#include "menu.h"
#include "discord.h"
#include "fleet.h"
#include "anomaly.h"
#include "orbit.h"
#include "environment.h"
#include "weather.h"
#include "renderer.h"
#include "ui.h"
#include "util.h"
#include "pad.h"
#include "progress.h"
#include "career.h"
#include "daily.h"
#include "race.h"
#include "feel.h"
#include "title.h"
#include "movie.h"
#include "music.h"
#include "frame_time.h"
#include "upgrades.h"
#include "site_ops.h"
#include "landing_help.h"
#include <fstream>

namespace
{
const Color INK = {8, 12, 18, 255}, DIM = {160, 174, 190, 255}, FAINT = {96, 110, 126, 255}, ACCENT = {130, 200, 255, 255}, HILITE = {255, 200, 96, 255};
const char *SCORE_FILE = "highscores.txt";
const int KEEP = 5;

enum Row
{
    R_RESUME, R_PROGRAM, R_DAILY, R_CAREER, R_MISSIONS, R_FREE, R_CHALLENGES, R_BASE, R_SETUP, R_SCORES, R_TUNNEL, R_CONTROLS, R_QUIT,
    R_HOP, R_STARLINK, R_TANKER, R_MOON, R_MARS, R_STATION, R_SCOPE, R_TEST, R_FIRE, R_GAMES, R_LEVEL, R_ONLY, R_BOOSTER, R_SHIP, R_BACK,
    R_HANGAR, H_BOOSTER, H_SHIP, H_ACHIEVED, H_VIDEO, H_FOLDER, R_FLY, R_DRILL, R_HELP, R_TOUR, R_RACE,
    F_NAME, F_SEND, F_RACE, F_FOLDER = F_RACE + race::SHOWN,                // races: the ones that came in stand in between
    U_FIRST, U_LAST = U_FIRST + UPGRADES - 1,       // what money can build, see upgrades.h
    S_WORLD, S_TIME, S_WEATHER, S_FAILURES, S_LANDING, S_FLEET, S_BOOSTER, S_CHANCE_B, S_SHIP, S_CHANCE_S, S_SEVERITY, S_MORE, S_GRAPHICS, S_UPSCALE, S_RATE, S_ACTION, S_SHAKE, S_SIGNS, S_BAR, S_HELP, S_STEER, S_LEVER, S_FULL, S_DISCORD, S_GHOST, S_MOVIE, S_MUSIC, S_SCORE, S_VOICE, S_VOLUME, S_BACK,
    C_FLIGHT                        // the first flight of the career, the others follow
};

struct Item { Row id; const char *name, *what; };

const Item MAIN[] = {
    {R_RESUME, "RESUME", "Back to the flight you are in."},
    {R_PROGRAM, "SPACE PROGRAM", "Your own space agency, from one engine in the sand to Mars. Career, science or sandbox: contracts, money, a tech tree, a rocket you build yourself, crew, experiments and saves."},
    {R_DAILY, "TODAY'S FLIGHT", "A new landing or minigame flight every day, the same for everybody. One try counts."},
    {R_CAREER, "ROAD TO MARS", "The career: twelve flights, three goals each, from the first catch to the first landing on Mars. A star on one flight opens the next."},
    {R_MISSIONS, "MISSIONS", "The autopilot flies, you watch or take over whenever you like: launch and catch, satellites, a space telescope, docking, the Moon and Mars. And two tests close to the ground."},
    {R_FREE, "FREE FLIGHT", "You fly by hand, with real orbital mechanics: from the pad, or only the landing, as often as you like."},
    {R_CHALLENGES, "MINIGAMES", "One flight, twelve small games: from lighting the engines to closing the arms. What you do decides what the rockets do. The two landing challenges. And races against your friends."},
    {R_BASE, "RUZBASE", "Flights bring in money, and money builds a second tower, room for more boosters, people who look after them, and stands for those who come to watch."},
    {R_SETUP, "FLIGHT SETUP", "World, time of day, weather and failures. And everything about picture, sound and controls."},
    {R_HANGAR, "HANGAR", "Paint jobs, achievements, high scores, the wind tunnel, and your flights as videos."},
    {R_CONTROLS, "CONTROLS", "{Every button of the controller and what it does.|All the keys, and the buttons of a controller.}"},
    {R_QUIT, "QUIT", "Leave the game."},
};
const Item MISSIONS[] = {
    {R_HOP, "LAUNCH AND CATCH", "The classic: launch, hot-stage, and catch both vehicles at the tower. About three minutes on Earth."},
    {R_STARLINK, "BINTANGNET MISSION", "Fly RuzShip into a real orbit, open the payload door and deploy twelve satellites. Then burn out of orbit at the right moment to come down at the tower."},
    {R_TANKER, "TANKER DOCKING", "Reach orbit, meet the tanker, a longer RuzShip full of propellant, dock back to back and fill up. Press {<X>|V} to fly the docking yourself."},
    {R_STATION, "SPACE STATION", "Dock with the station, go aboard and float around: a laboratory, a garden, a window on the whole Earth, and Pip, who knows its way around. Then undock and fly home."},
    {R_SCOPE, "SPACE TELESCOPE", "Carry a telescope with a mirror of gold into orbit, let it go and watch it unfold: solar panel, sunshield, the small mirror, the two wings. It sends its first picture before RuzShip flies home."},
    {R_MOON, "MOON MISSION", "The white lander refuels in orbit and takes the crew down to the Moon. Back in lunar orbit they change to a ship that can fly home. {<A> skips the long coasts, <X>: land by hand.|T skips the long coasts, V: land by hand.}"},
    {R_MARS, "MARS MISSION", "Fill up in orbit, burn for Mars, two hundred days round the Sun, and down on legs next to your base. The base is yours: every landing brings something new, and it stays. {<A>|T} skips ahead."},
    {R_TEST, "TEN KILOMETRE HOP", "RuzShip alone, the way the first ones learned to fly: up on three engines, then two, then one. It hangs up there, falls on its belly, flips, and lands on the circle next to the beach. {<X>|V}: fly it down yourself."},
    {R_FIRE, "STATIC FIRE", "Big Ruz stays on the pad, held down by its clamps, and all 33 engines burn for fourteen seconds. You hold the lever: {<RT>|UP and DOWN} keeps the thrust on the green line."},
    {R_BACK, "BACK", "Return to the main menu."},
};
const Item FREE[] = {
    {R_FLY, "FROM THE PAD", "All of it by hand: tilt the stack, choose when to stage, circularise at the top and find your own way home."},
    {R_DRILL, "LANDING PRACTICE", "Only the landing, straight away: near the tower, blown off course, or falling from a hundred kilometres. {<A>|SPACE} tries the same one again, {<X>|R} brings another one."},
    {R_HELP, "LANDING HELP", "Full: you say where to go, the computer flips and burns. Light: it keeps the balance and tells you when, but the flip {<B>|H} and the burn are yours; half the trigger hovers. Off: tilt and throttle are all yours."},
    {R_BACK, "BACK", "Return to the main menu."},
};
const Item CHALLENGES[] = {
    {R_GAMES, "THE WHOLE FLIGHT", "Twelve small games, with quick arrow calls in between. Hits in a row multiply the points and heat it up: the hotter, the faster. Miss one and the rocket has to live with it. All you need is {<A>, <LS> and <DPAD>|SPACE and the arrow keys}."},
    {R_LEVEL, "DIFFICULTY", "Easy: wide windows, and the computer saves the day. Normal: faster, and a mistake costs you. Hard: a lot faster, things break twice, and a red arrow means press the opposite. Nobody helps, half as many points again."},
    {R_ONLY, "PRACTICE", "Pick one of the twelve with left and right and play just that one, straight away and as often as you like. No points."},
    {R_BOOSTER, "BOOSTER CHALLENGE", "The autopilot lets go on the way down. Land Big Ruz between the arms yourself, in a storm, with little propellant."},
    {R_SHIP, "RUZSHIP CHALLENGE", "You get RuzShip at the end of its belly-flop. Flip it, light the engines and put it in the arms yourself."},
    {R_RACE, "RACE A FRIEND", "Send somebody a flight of yours: one small file. They fly it in the same world, weather and trouble, with you next to them, see-through. Then they send you theirs."},
    {R_BACK, "BACK", "Return to the main menu."},
};
const Item HANGAR[] = {
    {H_BOOSTER, "BIG RUZ PAINT", "Paint jobs come with achievements. You can look at all of them here; a locked one stays in the hangar."},
    {H_SHIP, "RUZSHIP PAINT", "Paint jobs come with achievements. You can look at all of them here; a locked one stays in the hangar."},
    {H_ACHIEVED, "ACHIEVEMENTS", "What you have done so far, and what is still out there."},
    {R_SCORES, "HIGH SCORES", "The best minigame flights and the best landings by hand."},
    {R_TUNNEL, "WIND TUNNEL", "Put a rocket into the air of any planet, up to twenty-five times the speed of sound, and see the forces, the shock wave and the heat."},
    {H_VIDEO, "SAVE LAST FLIGHT AS VIDEO", "Films the highlights of the flight you have just flown, with sound, as an MP4 you can send to anybody. It takes a minute or two."},
    {H_FOLDER, "MY VIDEOS", "Opens the folder with the videos you have made."},
    {R_BACK, "BACK", "Return to the main menu."},
};
const Item BASE[UPGRADES + 2] = {};     // the tour, then these lines come from upgrades.cpp
const Item TOUR = {R_TOUR, "LOOK AROUND", "RuzBase at work: the next ship rolls out to pad 1, cranes stack rings, tankers unload, engines are tested. Go from place to place and give orders."};
const Item SETUP[] = {
    {S_WORLD, "WORLD", "Where you fly. Each world has its own gravity, air and sea. The Moon has no air, so orbital missions are not possible there."},
    {S_TIME, "TIME OF DAY", "In orbit the sun rises and sets as you go round."},
    {S_WEATHER, "WEATHER", "Clouds, rain and lightning; on Mars haze, dust and dust storms. The Moon has none."},
    {S_FAILURES, "FAILURES", "Off, by chance, or on every flight. Serious ones end in a splashdown instead of a catch."},
    {S_LANDING, "LANDING", "Where both come down. Normally the tower, or the sea when something serious breaks. Or always at sea, or force the catch and see what happens. {The quick menu <VIEW>|F9} changes it in flight."},
    {S_FLEET, "BOOSTER", "After a catch it flies again: more soot, and more likely to break. Lose it and the next one rolls out. Change this to pick another one from the hangar, or a new one."},
    {S_BOOSTER, "BOOSTER FAILURE", "Leave it to chance or choose exactly what breaks on Big Ruz."},
    {S_CHANCE_B, "BOOSTER CHANCE", "How likely it is that something breaks on Big Ruz, on every flight. Automatic: 30% on a new booster, more with every flight. Also counts for a failure you chose yourself."},
    {S_SHIP, "RUZSHIP FAILURE", "Leave it to chance or choose exactly what breaks on RuzShip."},
    {S_CHANCE_S, "RUZSHIP CHANCE", "How likely it is that something breaks on RuzShip, on every flight. Automatic: 35%. Also counts for a failure you chose yourself."},
    {S_SEVERITY, "HOW BAD", "A severe fire or a badly damaged heat shield can tear the vehicle apart. A center landing engine stays dark from the start when it is light, and quits in mid-burn when it is worse."},
    {S_MORE, "PICTURE, SOUND AND CONTROLS", "Graphics, upscaling, frame rate, camera, controller, ghost, videos, music and voices."},
    {S_BACK, "BACK", "Return to the main menu."},
};
const Item SETTINGS[] = {
    {S_FULL, "FULL SCREEN", "The whole screen, or a window. The game starts the way you left it. {<Y>|F11} and the button at the top right do the same."},
    {S_GRAPHICS, "GRAPHICS", "How much there is to see. Fast is for weak graphics cards; ultra has finer clouds, and without upscaling draws everything larger and scales it down."},
    {S_UPSCALE, "UPSCALING", "Like DLSS: draws fewer pixels and puts a sharp large picture together from the last few frames. Automatic picks as many pixels as the frame rate allows. Native draws all of them and only smooths the edges. Performance is the fastest."},
    {S_RATE, "FRAME RATE", "As many pictures a second as your screen can show, 60 to save power, or no limit at all."},
    {S_ACTION, "ACTION CAMERA", "Slow motion, camera kicks and shock waves at the big moments: staging, the flip, the landing burns, the catch."},
    {S_SHAKE, "SHAKING", "Controller and camera shake with the engines: the more thrust and the closer you are, the harder. Controllers for Xbox, and for PlayStation when they are plugged in with a cable."},
    {S_SIGNS, "BUTTON HINTS", "What the game tells you to press. Automatic looks at the controller, and goes back to the keys when you use the keyboard. Some controllers call themselves Xbox although they are something else: pick the right buttons here."},
    {S_BAR, "BUTTON BAR", "With a controller: a line above the readouts that says what the buttons do right now."},
    {S_HELP, "LANDING HELP", "Free flight, when RuzShip comes down. Full: the computer keeps the balance, flips and burns, you steer. Light: it keeps the balance, the flip {<B>|H} and the burn are yours. {<A>|SPACE} switches it off and on in flight."},
    {S_STEER, "STEERING", "How the ship follows the stick when you fly it. Soft: small movements stay small. Sharp: all of it at once. The keys follow the same way."},
    {S_LEVER, "THROTTLE TRIGGER", "For flying by hand with a controller. Direct: the throttle is exactly as far up as you press the right trigger. The left one keeps it where it is, so that your finger can rest. Gradual: right for more, left for less, the longer the more."},
    {S_GHOST, "GHOST", "Your best run flies next to you, see-through: in the landing challenges, the minigame flight and today's flight."},
    {S_MOVIE, "VIDEO SIZE", "Large: as big as the window, up to 1080p at 60 pictures a second. Small: under 10 MB, for sending to friends."},
    {S_DISCORD, "DISCORD", "When Discord is open on this computer, your friends see there what you are flying: the kind of flight and how high. Nothing else."},
    {S_MUSIC, "MUSIC", "Background music."},
    {S_SCORE, "SOUNDTRACK", "Hope: wood blocks, steel pans, a choir, and two who learn to talk in chords. Organ: a church organ over a ticking clock. Hope + organ: hope near the ground, the organ out in space. Calm: the quiet music of before."},
    {S_VOICE, "MISSION CONTROL", "Spoken call-outs over the radio."},
    {S_VOLUME, "VOLUME", "Everything together."},
    {S_BACK, "BACK", "Return to the flight setup."},
};
struct Page { const Item *items; int n; const char *title; Row from; MenuPage up; };        // from = the line that opens it, on the page above
const Page PAGES[] = {
    {MAIN, sizeof(MAIN) / sizeof(MAIN[0]), "CHOOSE A FLIGHT", R_RESUME, PAGE_MAIN},
    {SETUP, sizeof(SETUP) / sizeof(SETUP[0]), "FLIGHT SETUP", R_SETUP, PAGE_MAIN},
    {nullptr, 1, "HIGH SCORES", R_SCORES, PAGE_HANGAR},
    {MISSIONS, sizeof(MISSIONS) / sizeof(MISSIONS[0]), "MISSIONS", R_MISSIONS, PAGE_MAIN},
    {CHALLENGES, sizeof(CHALLENGES) / sizeof(CHALLENGES[0]), "MINIGAMES", R_CHALLENGES, PAGE_MAIN},
    {HANGAR, sizeof(HANGAR) / sizeof(HANGAR[0]), "HANGAR", R_HANGAR, PAGE_MAIN},
    {nullptr, 1, "ACHIEVEMENTS", H_ACHIEVED, PAGE_HANGAR},
    {nullptr, CAREER_FLIGHTS + 1, "ROAD TO MARS", R_CAREER, PAGE_MAIN},      // its lines come from career.cpp
    {BASE, UPGRADES + 2, "RUZBASE", R_BASE, PAGE_MAIN},
    {SETTINGS, sizeof(SETTINGS) / sizeof(SETTINGS[0]), "PICTURE, SOUND AND CONTROLS", S_MORE, PAGE_SETUP},
    {FREE, sizeof(FREE) / sizeof(FREE[0]), "FREE FLIGHT", R_FREE, PAGE_MAIN},
    {nullptr, 1, "LOOK AROUND", R_TOUR, PAGE_BASE},
    {CHALLENGES, 4, "RACE A FRIEND", R_RACE, PAGE_CHALLENGES},       // its lines come from race.cpp
};

int First(const Menu &m, bool inFlight) { return (m.page == PAGE_MAIN && !inFlight) ? 1 : 0; }
bool Races(const Menu &m) { return m.page == PAGE_RACE; }
int Count(const Menu &m) { return PAGES[m.page].n + (Races(m) ? race::Count() : 0); }
bool Dense(const Menu &m) { return m.page == PAGE_SETUP || m.page == PAGE_SETTINGS; }                      // many lines, each with a value
bool Career(const Menu &m) { return m.page == PAGE_CAREER; }
bool Table(const Menu &m) { return !PAGES[m.page].items && !Career(m); }        // nothing to choose there
Item Line(const Menu &m, int i)
{
    if (m.page == PAGE_BASE) return i == 0 ? TOUR : i == UPGRADES + 1 ? Item{R_BACK, "BACK", "Return to the main menu."} : Item{(Row)(U_FIRST + i - 1), UpgradeOf(i - 1).name, UpgradeOf(i - 1).what};
    if (Races(m))
    {
        const int n = race::Count();
        if (i == 0) return {F_NAME, "YOUR NAME", "It goes with every flight you send. Type one, or pick a call sign with left and right."};
        if (i == 1) return {F_SEND, "SEND YOUR LAST FLIGHT", "A landing challenge, a minigame flight or today's flight that ended in the arms. It goes on the clipboard as a file: paste it into any chat."};
        if (i < n + 2) return {(Row)(F_RACE + i - 2), race::Of(i - 2).name.c_str(), ""};
        if (i == n + 2) return {F_FOLDER, "OPEN THE FOLDER", "Got a race from a friend? Drop the file on this window, or put it into this folder. It is in the list the next time you come here."};
        return {R_BACK, "BACK", "Return to the minigames."};
    }
    if (!Career(m)) return PAGES[m.page].items[i];
    if (i == CAREER_FLIGHTS) return {R_BACK, "BACK", "Return to the main menu."};
    return {(Row)(C_FLIGHT + i), CareerOf(i).name, CareerOf(i).story};
}
bool Race(Row id) { return id >= F_RACE && id < F_FOLDER; }
bool Buyable(Row id) { return id >= U_FIRST && id <= U_LAST; }
bool Valued(Row id) { return id == R_LEVEL || id == R_ONLY || id == R_DRILL || id == R_HELP || id == H_BOOSTER || id == H_SHIP || id == F_NAME; }
float Width(const Menu &m) { return Dense(m) ? 590.0f : (m.page == PAGE_CHALLENGES || m.page == PAGE_HANGAR || m.page == PAGE_BASE || m.page == PAGE_FREE || Races(m) || Career(m) ? 500.0f : 380.0f); }

// The menu is laid out for a window of 1280 x 720 and grows with it.
float Scale(int sw, int sh) { return std::max(std::min(sw / 1280.0f, sh / 720.0f), 0.5f); }
const float LEFT = 64.0f;
Rectangle FullBox(float W) { return {W - 236.0f, 78.0f, 196.0f, 28.0f}; }          // the button for the whole screen, top right on every page
float ListTop(const Menu &m, float H) { return (Dense(m) || Career(m) ? 172.0f : 204.0f) + 0.40f * (H - 720.0f); }
// What starts a flight stands out from what does not.
bool Big(const Menu &m, Row id)
{
    if (m.page == PAGE_MAIN) return id <= R_CHALLENGES;
    if (Races(m)) return Race(id);
    return !Dense(m) && !Career(m) && m.page != PAGE_HANGAR && (m.page != PAGE_BASE || id == R_TOUR) && id != R_BACK;
}
float Tall(const Menu &m, int i, float H)
{
    const Row id = Line(m, i).id;
    if (Dense(m)) return std::min(26.0f, (H - ListTop(m, H) - 66.0f) / Count(m));
    if (Career(m)) return 34.0f;
    if (m.page == PAGE_HANGAR) return 31.0f;
    if (m.page == PAGE_MISSIONS || Races(m)) return Big(m, id) ? 39.0f : 34.0f;
    return Big(m, id) ? 46.0f : 34.0f;
}
Rectangle RowBox(const Menu &m, int i, bool inFlight, float H)
{
    float y = ListTop(m, H);
    for (int j = First(m, inFlight); j <= i; ++j)
    {
        if (j > First(m, inFlight) && !Dense(m) && ((Big(m, Line(m, j - 1).id) && !Big(m, Line(m, j).id)) || (Career(m) && j == CAREER_FLIGHTS) || (Races(m) && j == 2))) y += 14.0f;     // a gap between the groups
        if (j < i) y += Tall(m, j, H);
    }
    return {LEFT, y, Width(m), Tall(m, i, H) - 3.0f};
}

title::Sketch Pictured(int challenge) { return challenge == CHALLENGE_GAMES ? title::GAMES : challenge == CHALLENGE_BOOSTER ? title::BOOSTER : title::SHIP; }
title::Sketch SketchOf(const Item &it)
{
    if (Race(it.id)) return Pictured(race::Of(it.id - F_RACE).flight.challenge);
    if (it.id >= C_FLIGHT)
    {
        const CareerFlight &c = CareerOf(it.id - C_FLIGHT);
        if (c.challenge == CHALLENGE_GAMES) return title::GAMES;
        if (c.challenge == CHALLENGE_BOOSTER) return title::BOOSTER;
        if (c.challenge == CHALLENGE_SHIP) return title::SHIP;
        static const title::Sketch BY[] = {title::HOP, title::STARLINK, title::TANKER, title::FREE, title::MOON, title::MARS, title::STATION, title::SCOPE, title::TEST, title::FIRE};
        return BY[c.mission];
    }
    switch (it.id)
    {
        case R_RESUME: return title::RESUME;
        case R_DAILY: { const int c = DailyOf(DailyToday()).challenge; return c == CHALLENGE_GAMES ? title::GAMES : (c == CHALLENGE_BOOSTER ? title::BOOSTER : title::SHIP); }
        case R_CAREER: return title::CAREER;
        case R_PROGRAM: return title::HANGAR;
        case R_MISSIONS: return title::MISSIONS;
        case R_FREE: case R_FLY: return title::FREE;
        case R_DRILL: case R_HELP: return title::SHIP;
        case R_CHALLENGES: case R_GAMES: case R_ONLY: return title::GAMES;
        case R_LEVEL: return title::LEVEL;
        case R_TUNNEL: return title::TUNNEL;
        case R_SETUP: return title::SETUP;
        case R_HANGAR: return title::HANGAR;
        case R_BASE: case R_TOUR: return title::BASE;
        case R_CONTROLS: return title::CONTROLS;
        case R_HOP: return title::HOP;
        case R_STARLINK: return title::STARLINK;
        case R_TANKER: return title::TANKER;
        case R_STATION: return title::STATION;
        case R_MOON: return title::MOON;
        case R_SCOPE: return title::SCOPE;
        case R_TEST: return title::TEST;
        case R_FIRE: return title::FIRE;
        case R_MARS: return title::MARS;
        case R_BOOSTER: return title::BOOSTER;
        case R_SHIP: return title::SHIP;
        case R_RACE: return title::RACE;
        default: return title::NONE;
    }
}
// Back to the page above, to the line this one was opened from.
void Leave(Menu &m)
{
    const Row from = PAGES[m.page].from;
    m.page = PAGES[m.page].up;
    m.sel = 0;
    m.paintB = m.paintS = -1;
    while (m.sel < Count(m) - 1 && Line(m, m.sel).id != from) ++m.sel;
}
bool NeedsAir(Row id) { return id == R_STARLINK || id == R_TANKER || id == R_STATION || id == R_SCOPE; }
int Tried(const Menu &m, bool ship) { const int p = ship ? m.paintS : m.paintB; return p >= 0 ? p : (ship ? ShipPaint() : BoosterPaint()); }

int Cycle(int v, int by, int lo, int hi) { v += by; return v > hi ? lo : (v < lo ? hi : v); }

const char *ChanceText(float c, float usual) { return c < 0.0f ? TextFormat("AUTOMATIC   %.0f%%", 100.0f * usual) : TextFormat("%.0f%%", 100.0f * c); }
// In steps of 5 %, with automatic between 100 and 0. Setting one means failures come by chance.
void ChangeChance(float &c, int by, FlightSetup &f)
{
    const int i = Cycle(c < 0.0f ? -1 : (int)(c * 20.0f + 0.5f), by, -1, 20);
    c = i < 0 ? -1.0f : i / 20.0f;
    f.failures = ANOMALIES_RANDOM;
}

const char *Value(Row id, const FlightSetup &f, const MissionAudio &a)
{
    static const char *TIME[4] = {"DAWN", "NOON", "SUNSET", "NIGHT"}, *GFX[3] = {"FAST", "HIGH", "ULTRA"};
    switch (id)
    {
        case S_WORLD: return PLANETS[f.planet].name;
        case S_TIME: return TIME[GetTimeOfDay()];
        case S_WEATHER: return WeatherName();
        case S_FAILURES: return AnomalyModeName(f.failures);
        case S_LANDING: return LandingName(f.landing);
        case S_FLEET: { const FleetBooster b = CurrentBooster(); return b.flights ? TextFormat("B%d   FLIGHT %d", b.serial, b.flights + 1) : TextFormat("B%d   NEW", b.serial); }
        case S_BOOSTER: return f.boosterPick < 0 ? "BY CHANCE" : (f.boosterPick == 0 ? "NONE" : AnomalyName(f.boosterPick));
        case S_SHIP: return f.shipPick < 0 ? "BY CHANCE" : (f.shipPick == 0 ? "NONE" : ShipAnomalyName(f.shipPick));
        case S_CHANCE_B: return ChanceText(f.boosterChance, BoosterRisk(CurrentBooster().flights, LevelOf(UP_CREW)));
        case S_CHANCE_S: return ChanceText(f.shipChance, ShipRisk(LevelOf(UP_TILES)));
        case S_SEVERITY: return f.severityPick < 0.0f ? "BY CHANCE" : (f.severityPick < 0.4f ? "LIGHT" : (f.severityPick < 0.8f ? "MEDIUM" : "SEVERE"));
        case S_GRAPHICS: return GFX[render::Quality()];
        case S_UPSCALE: return f.upscale == render::UPSCALE_AUTO && render::Upscaling() == render::UPSCALE_AUTO ? TextFormat("AUTOMATIC   %.0f%%", 100.0f * render::Scale()) : render::UpscaleName(f.upscale);
        case S_RATE: return frametime::RateName(f.rate);
        case S_ACTION: return f.action ? "ON" : "OFF";
        case S_SHAKE: return ShakeName(f.shake);
        case S_SIGNS: return SignsName(f.signs);
        case S_BAR: return f.bar ? "ON" : "OFF";
        case S_HELP: return HelpName(f.help);
        case S_STEER: return SteerName(f.steer);
        case S_LEVER: return LeverName(f.lever);
        case S_FULL: return f.full ? "ON" : "OFF";
        case S_DISCORD: { static const char *HOW[4] = {"NOT SET UP YET", "ON, DISCORD IS CLOSED", "ON, CONNECTED", "ON, BUT REFUSED"}; return f.discord ? HOW[discord::Now()] : "OFF"; }
        case S_GHOST: return f.ghost ? "ON" : "OFF";
        case S_MOVIE: return movie::SizeName(f.movie);
        case S_MUSIC: return a.musicOn ? "ON" : "OFF";
    case S_SCORE: return ScoreName(f.score);
        case S_VOICE: return a.voiceOn ? "ON" : "OFF";
        case S_VOLUME: return a.muted ? "MUTED" : TextFormat("%.0f%%", a.volume * 100.0f);
        default: return "";
    }
}

void Change(Row id, int by, FlightSetup &f, MissionAudio &a)
{
    switch (id)
    {
        case S_WORLD: f.planet = Cycle(f.planet, by, 0, PLANET_COUNT - 1); break;
        case S_TIME: for (int i = 0; i < (by > 0 ? 1 : 3); ++i) CycleTimeOfDay(); break;
        case S_WEATHER: for (int i = 0; i < (by > 0 ? 1 : 3); ++i) CycleWeather(); break;
        case S_FAILURES: f.failures = Cycle(f.failures, by, 0, ANOMALY_MODES - 1); break;
        case S_LANDING: f.landing = Cycle(f.landing, by, 0, LANDING_PLANS - 1); break;
        case S_FLEET: SwapBooster(by); break;
        case S_BOOSTER: f.boosterPick = Cycle(f.boosterPick, by, -1, ANOM_COUNT - 1); break;
        case S_SHIP: f.shipPick = Cycle(f.shipPick, by, -1, SHIP_ANOM_COUNT - 1); break;
        case S_CHANCE_B: ChangeChance(f.boosterChance, by, f); break;
        case S_CHANCE_S: ChangeChance(f.shipChance, by, f); break;
        case S_SEVERITY:
        {
            const float v[4] = {-1.0f, 0.25f, 0.55f, 0.95f};
            int i = 0;
            while (i < 3 && fabsf(v[i] - f.severityPick) > 0.01f) ++i;
            f.severityPick = v[Cycle(i, by, 0, 3)];
            break;
        }
        case S_GRAPHICS: render::SetQuality(Cycle(render::Quality(), by, 0, 2)); break;
        case S_UPSCALE: f.upscale = Cycle(f.upscale, by, 0, render::UPSCALES - 1); render::SetUpscaling(f.upscale); break;
        case S_RATE: f.rate = Cycle(f.rate, by, 0, frametime::RATES - 1); frametime::SetRate(f.rate); break;
        case S_ACTION: f.action = !f.action; break;
        case S_SHAKE: f.shake = Cycle(f.shake, by, 0, SHAKE_LEVELS - 1); Tap(0.7f * ShakeForce(f.shake), 0.4f * ShakeForce(f.shake), 0.35f); break;
        case S_SIGNS: f.signs = Cycle(f.signs, by, 0, pad::SIGN_SETS - 1); pad::SetSigns(f.signs); break;
        case S_BAR: f.bar = !f.bar; break;
        case S_HELP: f.help = NextHelp(f.help, by); break;
        case S_STEER: f.steer = Cycle(f.steer, by, 0, STEERINGS - 1); break;
        case S_LEVER: f.lever = Cycle(f.lever, by, 0, LEVERS - 1); break;
        case S_FULL: f.full = !f.full; break;          // main.cpp does it
        case S_DISCORD: f.discord = !f.discord; break;
        case S_GHOST: f.ghost = !f.ghost; break;
        case S_MOVIE: f.movie = Cycle(f.movie, by, 0, movie::SIZES - 1); break;
        case S_MUSIC: a.musicOn = !a.musicOn; break;
    case S_SCORE: f.score = Cycle(f.score, by, 0, SCORES - 1); SetScore(f.score); break;
        case S_VOICE: a.voiceOn = !a.voiceOn; break;
        case S_VOLUME: SetMissionVolume(a, a.volume + 0.1f * by, false); break;
        default: break;
    }
}

// The few lines with a value outside the flight setup.
const char *Choice(Row id, const Menu &m, const FlightSetup &f)
{
    switch (id)
    {
        case R_LEVEL: return ArcadeLevelName(GameLevel());
        case R_ONLY: return ArcadeName(f.practice);
        case R_DRILL: { static const char *FROM[3] = {"NEAR THE TOWER", "OFF COURSE", "FROM 100 KM"}; return FROM[f.drillFrom]; }
        case R_HELP: return HelpName(f.help);
        case H_BOOSTER: return PaintOf(Tried(m, false)).name;
        case H_SHIP: return PaintOf(Tried(m, true)).name;
        case F_NAME: return race::MyName().empty() ? "_" : race::MyName().c_str();
        default: return "";
    }
}
void Choose(Row id, int by, Menu &m, FlightSetup &f)
{
    if (id == F_NAME) race::NextName(by);
    if (id == R_LEVEL) SetGameLevel(Cycle(GameLevel(), by, 0, ARCADE_LEVELS - 1));
    if (id == R_ONLY) f.practice = Cycle(f.practice, by, 0, GAMES - 1);
    if (id == R_DRILL) f.drillFrom = Cycle(f.drillFrom, by, 0, 2);
    if (id == R_HELP) { f.help = NextHelp(f.help, by); SaveSetup(f); }
    if (id == H_BOOSTER || id == H_SHIP)
    {
        int &p = id == H_SHIP ? m.paintS : m.paintB;
        p = Cycle(Tried(m, id == H_SHIP), by, 0, PAINTS - 1);
        SetPaint(id == H_SHIP, p);
    }
}

std::vector<ScoreEntry> &Scores()
{
    static std::vector<ScoreEntry> list;
    static bool loaded = false;
    if (!loaded)
    {
        loaded = true;
        std::ifstream in(SCORE_FILE);
        ScoreEntry e;
        while (in >> e.challenge >> e.points >> e.planet)
            if (e.challenge > 0 && e.challenge < CHALLENGE_COUNT && e.planet >= 0 && e.planet < PLANET_COUNT) list.push_back(e);
    }
    return list;
}

void ScoreList(int challenge, int x, int y, int w, int mark, float k = 1.0f)
{
    const int size = (int)(18 * k);
    UiText(FlightName(0, challenge), x, y, size, ACCENT);
    int n = 0;
    for (const ScoreEntry &e : Scores())
    {
        if (e.challenge != challenge) continue;
        ++n;
        const Color c = n == mark ? HILITE : WHITE;
        const int at = y + (int)((8 + n * 26) * k);
        UiText(TextFormat("%d", n), x, at, size, n == mark ? HILITE : FAINT);
        UiText(PLANETS[e.planet].name, x + (int)(34 * k), at, size, c);
        UiTextRight(TextFormat("%d", e.points), x + w, at, size, c);
    }
    if (n == 0) UiText(challenge == CHALLENGE_GAMES ? "NOT FLOWN YET" : "NO LANDINGS YET", x, y + (int)(34 * k), (int)(16 * k), FAINT);
}
} // namespace

const char *SignsName(int signs)
{
    static const char *NAMES[pad::SIGN_SETS] = {"AUTOMATIC", "XBOX", "PLAYSTATION", "KEYBOARD"};
    return NAMES[signs];
}
const char *FlightName(int mission, int challenge)
{
    if (challenge == CHALLENGE_BOOSTER) return "BOOSTER CHALLENGE";
    if (challenge == CHALLENGE_SHIP) return "RUZSHIP CHALLENGE";
    if (challenge == CHALLENGE_GAMES) return "MINIGAME FLIGHT";
    if (mission == MISSION_FREE) return "FREE FLIGHT";
    if (mission == MISSION_MOON) return "MOON MISSION";
    if (mission == MISSION_MARS) return "MARS MISSION";
    if (mission == MISSION_STATION) return "SPACE STATION";
    if (mission == MISSION_SCOPE) return "SPACE TELESCOPE";
    if (mission == MISSION_TEST_HOP) return "TEN KILOMETRE HOP";
    if (mission == MISSION_FIRE) return "STATIC FIRE";
    return mission == MISSION_STARLINK ? "BINTANGNET MISSION" : (mission == MISSION_TANKER ? "TANKER DOCKING" : "LAUNCH AND CATCH");
}

static const char *SETUP_FILE = "settings.txt";
void LoadSetup(FlightSetup &f)
{
    std::ifstream in(SETUP_FILE);
    FlightSetup g;
    if (!(in >> g.planet >> g.failures >> g.boosterPick >> g.shipPick >> g.severityPick >> g.boosterChance >> g.shipChance >> g.landing)) return;
    auto in01 = [](float v) { return v <= 1.0f && (v >= 0.0f || v == -1.0f); };
    if (g.planet < 0 || g.planet >= PLANET_COUNT || g.failures < 0 || g.failures >= ANOMALY_MODES || g.boosterPick < -1 || g.boosterPick >= ANOM_COUNT ||
        g.shipPick < -1 || g.shipPick >= SHIP_ANOM_COUNT || g.landing < 0 || g.landing >= LANDING_PLANS || !in01(g.severityPick) || !in01(g.boosterChance) || !in01(g.shipChance)) return;
    int action;                                     // not there in files of older versions
    if (in >> action) g.action = action != 0;
    int shake;
    if (in >> shake && shake >= 0 && shake < SHAKE_LEVELS) g.shake = shake;
    int signs, bar;
    if (in >> signs && signs >= 0 && signs < pad::SIGN_SETS) g.signs = signs;
    if (in >> bar) g.bar = bar != 0;
    int film, ghost;
    if (in >> film && film >= 0 && film < movie::SIZES) g.movie = film;
    if (in >> ghost) g.ghost = ghost != 0;
    int upscale, rate;
    if (in >> upscale && upscale >= 0 && upscale < render::UPSCALES) g.upscale = upscale;
    if (in >> rate && rate >= 0 && rate < frametime::RATES) g.rate = rate;
    int score;
    if (in >> score && score >= 0 && score < SCORES) g.score = score;
    int help;
    if (in >> help && help >= 0 && help < HELP_LEVELS) g.help = help;
    int steer;
    if (in >> steer && steer >= 0 && steer < STEERINGS) g.steer = steer;
    int lever, full, talks;
    if (in >> lever && lever >= 0 && lever < LEVERS) g.lever = lever;
    if (in >> full) g.full = full != 0;
    if (in >> talks) g.discord = talks != 0;
    f = g;
}
void SaveSetup(const FlightSetup &f)
{
    std::ofstream out(SETUP_FILE, std::ios::trunc);
    out << f.planet << ' ' << f.failures << ' ' << f.boosterPick << ' ' << f.shipPick << ' ' << f.severityPick << ' '
        << f.boosterChance << ' ' << f.shipChance << ' ' << f.landing << ' ' << (int)f.action << ' ' << f.shake << ' ' << f.signs << ' ' << (int)f.bar << ' ' << f.movie << ' ' << (int)f.ghost << ' ' << f.upscale << ' ' << f.rate << ' ' << f.score << ' ' << f.help << ' ' << f.steer << ' ' << f.lever << ' ' << (int)f.full << ' ' << (int)f.discord << '\n';
}

int UpgradeAt(const Menu &m) { return m.page == PAGE_BASE && m.sel > 0 && m.sel <= UPGRADES ? m.sel - 1 : -1; }
bool LooksAtShip(const Menu &m) { return m.page == PAGE_HANGAR && m.sel >= 0 && HANGAR[m.sel].id == H_SHIP; }
void OpenMenu(Menu &m) { m.open = true; m.page = PAGE_MAIN; m.sel = -1; m.shown = m.turned = m.fresh = 0.0f; m.bar = -1.0f; m.lastPage = PAGE_MAIN; m.lastSel = -1; m.paintB = m.paintS = -1; }
void OpenRaces(Menu &m) { OpenMenu(m); m.page = m.lastPage = PAGE_RACE; m.sel = race::Count() ? 2 : 0; }

MenuResult UpdateMenu(Menu &m, FlightSetup &f, MissionAudio &audio, bool inFlight, float dt)
{
    m.shown += dt;
    const int lo = First(m, inFlight), n = Count(m);
    if (m.sel < lo || m.sel >= n) m.sel = lo;
    if (IsKeyPressed(KEY_DOWN) || pad::Step(pad::DOWN)) m.sel = Cycle(m.sel, 1, lo, n - 1);
    if (IsKeyPressed(KEY_UP) || pad::Step(pad::UP)) m.sel = Cycle(m.sel, -1, lo, n - 1);

    const bool naming = Races(m) && m.sel == 0;         // the letters go into the name
    if (naming)
    {
        for (int c = GetCharPressed(); c > 0; c = GetCharPressed()) race::Type(c);
        if (IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE)) race::Type(8);
    }
    bool go = IsKeyPressed(KEY_ENTER) || (IsKeyPressed(KEY_SPACE) && !naming);
    if (IsKeyDown(KEY_LEFT_ALT) || IsKeyDown(KEY_RIGHT_ALT)) go = false;          // full screen
    go = go || pad::Pressed(pad::A);
    int by = (int)(IsKeyPressed(KEY_RIGHT) || pad::Step(pad::RIGHT)) - (int)(IsKeyPressed(KEY_LEFT) || pad::Step(pad::LEFT));
    const float k = Scale(GetScreenWidth(), GetScreenHeight()), H = GetScreenHeight() / k;
    const Vector2 at = GetMousePosition(), mouse = {at.x / k, at.y / k}, moved = GetMouseDelta();
    if (m.page != PAGE_TOUR && (pad::Pressed(pad::Y) || (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(mouse, FullBox(GetScreenWidth() / k)))))
    {
        f.full = !f.full; SaveSetup(f); PlayChime(9);
        return MENU_NOTHING;
    }
    if (!Table(m))
        for (int i = lo; i < n; ++i)
        {
            const Rectangle r = RowBox(m, i, inFlight, H);
            if (!CheckCollisionPointRec(mouse, r)) continue;
            if (moved.x != 0.0f || moved.y != 0.0f || IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) m.sel = i;
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) { 
                const Row id = Line(m, i).id;
                if (Dense(m) && id != S_BACK && id != S_MORE) by = mouse.x < r.x + 274.0f ? -1 : 1;
                else if (Valued(id) && mouse.x > r.x + r.width - 250.0f) by = mouse.x < r.x + r.width - 125.0f ? -1 : 1;
                else go = true; }
        }
    else if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) go = true;

    if (IsKeyPressed(KEY_ESCAPE) || pad::Pressed(pad::B) || pad::Pressed(pad::START) || (IsKeyPressed(KEY_BACKSPACE) && m.page != PAGE_MAIN && !naming))
    {
        if (m.page != PAGE_MAIN) { Leave(m); return MENU_NOTHING; }
        return inFlight ? MENU_RESUME : MENU_NOTHING;
    }
    if (m.page == PAGE_TOUR)
    {
        if (by) { m.place = Cycle(m.place, by, 0, ops::PLACES - 1); m.fresh = 0.0f; PlayChime(9); }
        if (go) PlayChime(ops::Do((ops::Place)m.place) ? 12 : 8);
        return MENU_NOTHING;
    }
    if (Table(m)) { if (go) Leave(m); return MENU_NOTHING; }
    if (Dense(m))
    {
        const Row line = Line(m, m.sel).id;
        if (go && line == S_BACK) { Leave(m); return MENU_NOTHING; }
        if (go && line == S_MORE) { m.page = PAGE_SETTINGS; m.sel = 0; return MENU_NOTHING; }
        if (go) by = 1;
        if (by) { Change(line, by, f, audio); SaveSetup(f); }
        return MENU_NOTHING;
    }
    const Row id = Line(m, m.sel).id;
    if (id >= C_FLIGHT)
    {
        const int i = id - C_FLIGHT;
        if (!go || !CareerOpen(i)) return MENU_NOTHING;
        const CareerFlight &c = CareerOf(i);
        f.mission = c.mission; f.challenge = c.challenge; f.only = -1; f.career = i; f.race = -1; f.daily = false; f.drill = -1;
        return MENU_START;
    }
    if (Buyable(id))
    {
        if (go && Buy(id - U_FIRST)) { m.built = 0.0f; FleetRoom(LevelOf(UP_HANGAR)); PlayChime(SOUND_FANFARE); if (AllBuilt()) Achieve(DID_BASE); }
        else if (go) PlayChime(8);
        return MENU_NOTHING;
    }
    if (go && naming) { m.sel = 1; return MENU_NOTHING; }
    if (go && Race(id))
    {
        f.mission = MISSION_HOP; f.challenge = race::Of(id - F_RACE).flight.challenge; f.only = f.career = f.drill = -1; f.daily = false; f.race = id - F_RACE;
        return MENU_START;
    }
    if (go && Valued(id) && id != R_ONLY && id != R_DRILL) by = 1;
    if (by && Valued(id)) { Choose(id, by, m, f); return MENU_NOTHING; }
    if (!go || (id == R_ONLY && !ArcadePossible(f.practice, f.planet))) return MENU_NOTHING;

    if (NeedsAir(id) && !OrbitAvailable(f.planet)) return MENU_NOTHING;
    auto start = [&](int mission, int challenge) { f.mission = mission; f.challenge = challenge; f.career = f.race = -1; f.daily = id == R_DAILY; f.drill = id == R_DRILL ? f.drillFrom : -1; f.only = id == R_ONLY ? f.practice : -1; return MENU_START; };
    auto open = [&](MenuPage p) { m.page = p; m.sel = 0; };

    switch (id)
    {
        case R_RESUME: return MENU_RESUME;
        case R_DAILY: return start(MISSION_HOP, DailyOf(DailyToday()).challenge);
        case R_HOP: return start(MISSION_HOP, CHALLENGE_NONE);
        case R_STARLINK: return start(MISSION_STARLINK, CHALLENGE_NONE);
        case R_TANKER: return start(MISSION_TANKER, CHALLENGE_NONE);
        case R_STATION: return start(MISSION_STATION, CHALLENGE_NONE);
        case R_MOON: return start(MISSION_MOON, CHALLENGE_NONE);
        case R_SCOPE: return start(MISSION_SCOPE, CHALLENGE_NONE);
        case R_TEST: return start(MISSION_TEST_HOP, CHALLENGE_NONE);
        case R_FIRE: return start(MISSION_FIRE, CHALLENGE_NONE);
        case R_MARS: return start(MISSION_MARS, CHALLENGE_NONE);
        case R_PROGRAM: return MENU_PROGRAM;
        case R_CAREER:          // at the first flight without a star
            open(PAGE_CAREER);
            while (m.sel < CAREER_FLIGHTS - 1 && CareerStars(m.sel)) ++m.sel;
            break;
        case R_FREE: open(PAGE_FREE); break;
        case R_FLY: case R_DRILL: return start(MISSION_FREE, CHALLENGE_NONE);
        case R_GAMES: case R_ONLY: return start(MISSION_HOP, CHALLENGE_GAMES);
        case R_BOOSTER: return start(MISSION_HOP, CHALLENGE_BOOSTER);
        case R_SHIP: return start(MISSION_HOP, CHALLENGE_SHIP);
        case R_MISSIONS: open(PAGE_MISSIONS); break;
        case R_CHALLENGES: open(PAGE_CHALLENGES); break;
        case R_RACE: race::Refresh(); open(PAGE_RACE); if (race::Count()) m.sel = 2; break;
        case F_SEND: PlayChime(race::Send(true) ? 12 : 8); break;
        case F_FOLDER: race::OpenFolder(); break;
        case R_BASE: open(PAGE_BASE); break;
        case R_TOUR: if (!inFlight || !ops::Now().closed) { open(PAGE_TOUR); m.place = 0; } else PlayChime(8); break;
        case R_SETUP: open(PAGE_SETUP); break;
        case R_SCORES: open(PAGE_SCORES); break;
        case R_HANGAR: open(PAGE_HANGAR); break;
        case H_ACHIEVED: open(PAGE_ACHIEVED); break;
        case R_BACK: Leave(m); break;
        case R_TUNNEL: return MENU_TUNNEL;
        case H_VIDEO: return MENU_MOVIE;
        case H_FOLDER: movie::OpenFolder(); break;
        case R_CONTROLS: return MENU_CONTROLS;
        case R_QUIT: return MENU_QUIT;
        default: break;
    }
    return MENU_NOTHING;
}

void AnimateMenu(Menu &m, bool inFlight, int sw, int sh, float dt)
{
    m.turned += dt; m.fresh += dt; m.built += dt;
    if (m.page != m.lastPage) { m.turned = m.fresh = 0.0f; m.bar = -1.0f; if (m.shown > 0.3f) PlayChime(m.page == PAGE_MAIN ? 11 : 10); }
    else if (m.sel != m.lastSel) { m.fresh = 0.0f; if (m.lastSel >= 0 && m.shown > 0.3f) PlayChime(9); }
    m.lastPage = m.page; m.lastSel = m.sel;
    if (Table(m) || m.sel < First(m, inFlight) || m.sel >= Count(m)) return;
    const float y = RowBox(m, m.sel, inFlight, sh / Scale(sw, sh)).y;
    m.bar = m.bar < 0.0f ? y : LerpF(m.bar, y, SmoothAlpha(22.0f, dt));
}

// Round Starbase: the place, what happens there, and what can be ordered.
static void DrawTour(const Menu &m, int sw, int sh)
{
    const float k = Scale(sw, sh), W = sw / k, H = sh / k, in = Smooth01(std::min(m.turned, m.fresh + 0.25f) / 0.3f), slide = 14.0f * (1.0f - Smooth01(m.fresh / 0.25f));
    const ops::Place p = (ops::Place)m.place;
    auto px = [&](float v) { return (int)roundf(v * k); };
    DrawRectangleGradientV(0, sh - px(190), sw, px(190), Fade(INK, 0.0f), Fade(INK, 0.86f));
    DrawRectangleGradientV(0, 0, sw, px(90), Fade(INK, 0.60f), Fade(INK, 0.0f));
    BoldText("RUZBASE", LEFT * k, 34.0f * k, 15.0f * k, Fade(WHITE, 0.92f), ALIGN_LEFT);
    // One mark for every place, the one that is shown is wide.
    float x = W - 40.0f;
    for (int i = ops::PLACES - 1; i >= 0; --i)
    {
        const float w = i == m.place ? 30.0f : 10.0f;
        x -= w;
        DrawRectangle(px(x), px(32), px(w), std::max(px(4), 1), i == m.place ? HILITE : Fade(WHITE, 0.35f));
        x -= 7.0f;
    }
    const float y = H - 112.0f;
    BoldText(ops::Name(p), (LEFT + slide) * k, y * k, 24.0f * k, Fade(WHITE, in), ALIGN_LEFT);
    UiText(ops::Doing(p), px(LEFT + slide), px(y + 24), px(18), Fade(ACCENT, in));
    const std::string order = ops::Order(p);
    std::string line = pad::Say("{<DPADX>|LEFT / RIGHT}  NEXT PLACE");
    if (!order.empty()) line += std::string(pad::Say("      {<A>|ENTER}  ")) + order;
    line += pad::Say("      {<B>|ESC}  BACK");
    UiText(line.c_str(), px(LEFT), px(H - (pad::Used() ? 44 : 38)), px(pad::Used() ? 18 : 15), pad::Used() ? WHITE : DIM);
}

void DrawMenu(const Menu &m, const FlightSetup &f, const MissionAudio &audio, bool inFlight, int sw, int sh)
{
    if (m.page == PAGE_TOUR) { DrawTour(m, sw, sh); return; }
    // Everything below is measured in the window it was laid out for: W x H.
    const float k = Scale(sw, sh), W = sw / k, H = sh / k, in = Smooth01(m.shown / 0.5f);
    auto px = [&](float v) { return (int)roundf(v * k); };
    auto text = [&](const char *t, float x, float y, float size, Color c) { UiText(t, px(x), px(y), px(size), c); };
    auto right = [&](const char *t, float x, float y, float size, Color c) { UiTextRight(t, px(x), px(y), px(size), c); };
    auto bold = [&](const char *t, float x, float cy, float cap, Color c, TextAlign al = ALIGN_LEFT) { BoldText(t, x * k, cy * k, cap * k, c, al); };
    auto box = [&](float x, float y, float w, float h, Color c) { DrawRectangle(px(x), px(y), px(x + w) - px(x), px(y + h) - px(y), c); };
    auto story = [&](const char *t, float x, float y, float w, float size, Color c) { return UiParagraph(t, px(x), px(y), px(w), px(size), c) / k; };
    auto star = [&](float x, float y, float r, bool on, float a) { DrawStar(x * k, y * k, r * k, on, a); };

    if (inFlight) DrawRectangle(0, 0, sw, sh, Fade(INK, 0.50f * in));
    const int edge = px(LEFT + Width(m));         // dark enough for the numbers at the end of the rows too
    DrawRectangleGradientH(0, 0, edge, sh, Fade(INK, 0.90f * in), Fade(INK, 0.62f * in));
    DrawRectangleGradientH(edge, 0, px(330.0f), sh, Fade(INK, 0.62f * in), Fade(INK, 0.0f));
    DrawRectangleGradientV(0, sh - px(300), sw, px(300), Fade(INK, 0.0f), Fade(INK, 0.62f * in));

    if (!inFlight) DrawRectangleGradientV(0, 0, sw, px(130), Fade(INK, 0.55f * in), Fade(INK, 0.0f));

    // The name, letter by letter.
    const float top = 82.0f + 0.25f * (H - 720.0f) - (Dense(m) || Career(m) ? 14.0f : 0.0f);
    float x = LEFT;
    for (int i = 0; i < 7; ++i)
    {
        const char letter[2] = {"RUZSHIP"[i], 0};
        const float a = Smooth01((m.shown - 0.15f - 0.07f * i) / 0.55f);
        bold(letter, x + 18.0f * (1.0f - a), top, 46.0f, Fade(WHITE, a));
        x += BoldWidth(letter, 46.0f * k) / k + 11.0f;
    }
    x -= 11.0f;
    const float rule = Smooth01((m.shown - 0.45f) / 0.8f);
    DrawRectangleGradientH(px(LEFT), px(top + 41), px((x - LEFT) * rule), std::max(px(2), 1), Fade(ACCENT, 0.9f), Fade(ACCENT, 0.15f));
    const float turn = Smooth01(m.turned / 0.22f), head = std::min(in, turn);
    bold(PAGES[m.page].title, LEFT + 10.0f * (1.0f - turn), top + 63, 11.0f, Fade(ACCENT, head));

    // Where and when the next flight is, top right.
    if (!inFlight && !Table(m))
    {
        const FleetBooster b = CurrentBooster();
        right(TextFormat("%s     %s     %s", PLANETS[f.planet].name, Value(S_TIME, f, audio), Value(S_WEATHER, f, audio)), W - 40, 30, 15, Fade(WHITE, 0.85f * in));
        right(b.flights ? TextFormat("BIG RUZ B%d     FLIGHT %d", b.serial, b.flights + 1) : TextFormat("BIG RUZ B%d     BRAND NEW", b.serial), W - 40, 53, 14, Fade(WHITE, 0.62f * in));
    }

    {
        const Rectangle r = FullBox(W);
        const bool over = !pad::Used() && CheckCollisionPointRec(GetMousePosition(), {r.x * k, r.y * k, r.width * k, r.height * k});
        box(r.x, r.y, r.width, r.height, Fade(over ? ACCENT : INK, (over ? 0.35f : 0.62f) * in));
        box(r.x, r.y, 3.0f, r.height, Fade(ACCENT, 0.9f * in));
        const char *what = TextFormat("%s%s", pad::Say("{<Y>   |F11   }"), f.full ? "BACK TO A WINDOW" : "FULL SCREEN");
        UiTextCentered(what, px(r.x + 0.5f * r.width), px(r.y + 7.0f), px(14.0f), Fade(WHITE, in));
    }

    if (!inFlight && m.page == PAGE_MAIN) right("UNOFFICIAL FAN GAME, INSPIRED BY SPACEX'S STARSHIP. NOT MADE OR ENDORSED BY SPACEX OR NASA.", W - 40, H - 24, 11, Fade(WHITE, 0.55f * in));

    const char *back = pad::Say(m.page != PAGE_MAIN ? "      {<B>|ESC}  BACK" : (inFlight ? "      {<B>|ESC}  RESUME" : ""));
    if (Table(m))
    {
        const float y0 = top + 92.0f;
        if (m.page == PAGE_SCORES)
        {
            box(LEFT - 18, y0, 1000, 188, Fade(INK, 0.72f * head));
            for (int i = 0; i < 3; ++i) ScoreList(i == 0 ? CHALLENGE_GAMES : (i == 1 ? CHALLENGE_BOOSTER : CHALLENGE_SHIP), px(LEFT + 340 * i), px(y0 + 18), px(280), 0, k);
        }
        else
        {
            const int half = (ACHIEVEMENTS + 1) / 2;
            const float step = std::min(46.0f, (H - y0 - 80.0f) / half);
            box(LEFT - 16, y0, 1010, half * step + 18, Fade(INK, 0.72f * head));
            right(TextFormat("%d OF %d", AchievedCount(), (int)ACHIEVEMENTS), LEFT + 480, top + 54, 18, HILITE);
            for (int i = 0; i < ACHIEVEMENTS; ++i)
            {
                const bool done = Achieved(i);
                const float ax = LEFT + (i / half) * 500, ay = y0 + 12 + (i % half) * step;
                star(ax + 14, ay + 15, 12.0f, done, 1.0f);
                text(AchievementOf(i).name, ax + 38, ay - 1, 17, done ? WHITE : DIM);
                text(AchievementOf(i).what, ax + 38, ay + 18, 14, done ? DIM : FAINT);
            }
        }
        text(pad::Say("{<B>|ESC}  BACK"), LEFT, H - (pad::Used() ? 44 : 38), pad::Used() ? 18 : 15, pad::Used() ? WHITE : DIM);
        return;
    }

    if (Career(m))
    {
        right(TextFormat("%d OF %d", CareerTotal(), 3 * CAREER_FLIGHTS), LEFT + Width(m) - 30, top + 54, 18, Fade(HILITE, head));
        star(LEFT + Width(m) - 12, top + 63, 9.0f, true, head);
    }

    if (m.page == PAGE_BASE) right(TextFormat("%d M", Money()), LEFT + Width(m) - 14, top + 52, 22, Fade(LerpColor(HILITE, WHITE, 1.0f - Smooth01(m.built / 0.8f)), head));

    // The bar slides to the chosen line.
    const bool any = m.sel >= First(m, inFlight) && m.sel < Count(m);
    if (any)
    {
        const Rectangle r = RowBox(m, m.sel, inFlight, H);
        const float y = m.bar < 0.0f ? r.y : m.bar;
        DrawRectangleGradientH(px(r.x), px(y), px(r.width), px(r.height), Fade(ACCENT, 0.36f * head), Fade(ACCENT, 0.03f * head));
        box(r.x, y, 4, r.height, Fade(ACCENT, head));
    }
    for (int i = First(m, inFlight); i < Count(m); ++i)
    {
        const Item item = Line(m, i);
        const Rectangle r = RowBox(m, i, inFlight, H);
        const bool on = i == m.sel;
        const int flight = item.id - C_FLIGHT;
        const bool off = (item.id == R_TOUR && ops::Now().closed) || (NeedsAir(item.id) && !OrbitAvailable(f.planet)) || (flight >= 0 && !CareerOpen(flight));
        // One after the other they come in from the left.
        const float late = 0.018f * (i - First(m, inFlight)) + (m.page == PAGE_MAIN && m.shown < 2.0f ? 0.45f : 0.0f), here = Smooth01((std::min(m.turned, m.shown) - late) / 0.25f), a = in * here;
        const float slide = -26.0f * (1.0f - here) + (on ? 8.0f * Smooth01(m.fresh / 0.14f) : 0.0f), mid = r.y + r.height * 0.5f, x0 = r.x + slide, x1 = r.x + r.width;
        const float cap = Dense(m) ? 9.5f : (Big(m, item.id) ? 14.0f : 11.0f);
        if (flight >= 0)
        {
            bold(TextFormat("%d", flight + 1), x0 + 36, mid, 10.0f, Fade(off ? FAINT : ACCENT, a), ALIGN_RIGHT);
            if (off) right("LOCKED", x1 - 16, mid - 7, 14, Fade(FAINT, a));
            else for (int g = 0; g < CAREER_GOALS; ++g) star(x1 - 70.0f + 24.0f * g, mid, 8.5f, (CareerStars(flight) >> g) & 1, a);
        }
        bold(item.name, x0 + (flight >= 0 ? 52 : 18), mid, cap, Fade(off ? FAINT : (on ? WHITE : (Big(m, item.id) ? Color{206, 216, 226, 255} : DIM)), a));
        if (item.id == R_DAILY)
            right(DailyOpen() ? "NEW" : TextFormat("%d", DailyPoints(DailyToday())), x1 - 14, mid - 8, 16, Fade(DailyOpen() || on ? HILITE : FAINT, a));
        if (Race(item.id))
        {
            const RaceFlight &r = race::Of(item.id - F_RACE);
            if (race::BestAgainst(r) > r.run.points) star(x1 - 18, mid, 8.5f, true, a);
            right(TextFormat("%d", r.run.points), x1 - 34, mid - 9, 17, Fade(on ? HILITE : WHITE, a));
            right(TextFormat("%s     %s", race::Task(r.flight), PLANETS[r.flight.planet].name), x1 - 98, mid - 8, 14, Fade(DIM, a));
        }
        if (item.id == R_RACE)
        {
            if (race::Count()) right(TextFormat("%d", race::Count()), x1 - 32, mid - 8, 16, Fade(on ? HILITE : FAINT, a));
            SoftTriangle({(x1 - 21) * k, (mid - 5) * k}, {(x1 - 21) * k, (mid + 5) * k}, {(x1 - 14) * k, mid * k}, Fade(on ? HILITE : FAINT, a));
        }
        if (m.page == PAGE_MAIN)
            for (const Page &p : PAGES)         // there is more behind this one
                if (p.from == item.id && (p.items || p.from == R_CAREER) && p.items != MAIN)
                {
                    const Color c = Fade(on ? HILITE : FAINT, a);
                    if (p.from == R_CAREER) right(TextFormat("%d / %d", CareerTotal(), 3 * CAREER_FLIGHTS), x1 - 32, mid - 8, 16, c);
                    else if (p.items == BASE) right(TextFormat("%d M", Money()), x1 - 32, mid - 8, 16, c);
                    else if (p.items != SETUP) right(TextFormat("%d", p.n - 1), x1 - 32, mid - 8, 16, c);
                    SoftTriangle({(x1 - 21) * k, (mid - 5) * k}, {(x1 - 21) * k, (mid + 5) * k}, {(x1 - 14) * k, mid * k}, c);
                }
        auto arrows = [&](float from, float to)
        {
            const float push = 2.0f * sinf(m.fresh * 5.0f);
            SoftTriangle({(from + 7 - push) * k, (mid - 5) * k}, {(from + 7 - push) * k, (mid + 5) * k}, {(from - push) * k, mid * k}, Fade(HILITE, a));
            SoftTriangle({(to - 7 + push) * k, (mid - 5) * k}, {(to - 7 + push) * k, (mid + 5) * k}, {(to + push) * k, mid * k}, Fade(HILITE, a));
        };
        if (Buyable(item.id))
        {
            // A box for every level, filled when it is there; then what the next one costs.
            const int up = item.id - U_FIRST, level = LevelOf(up), most = UpgradeOf(up).levels, price = PriceOf(up);
            for (int l = 0; l < most; ++l)
            {
                const float bx = x1 - 176.0f + 19.0f * l, pop = l == level - 1 && on ? 1.0f - Smooth01(m.built / 0.5f) : 0.0f;
                box(bx - 2 * pop, mid - 6 - 2 * pop, 15 + 4 * pop, 12 + 4 * pop, Fade(l < level ? LerpColor(HILITE, WHITE, pop) : Color{52, 64, 78, 255}, a));
            }
            right(price ? TextFormat("%d M", price) : "DONE", x1 - 16, mid - 9, 17, Fade(!price ? ACCENT : (Money() >= price ? (on ? HILITE : WHITE) : Color{150, 160, 172, 255}), a));
        }
        if (Valued(item.id))
        {
            const bool locked = (item.id == H_BOOSTER || item.id == H_SHIP) && !PaintFree(Tried(m, item.id == H_SHIP));
            bold(Choice(item.id, m, f), x1 - 125, mid, 11.0f, Fade(locked ? DIM : (on ? HILITE : WHITE), a), ALIGN_CENTER);
            if (on) arrows(x1 - 232, x1 - 16);
        }
        if (item.id == S_MORE)
            SoftTriangle({(x1 - 21) * k, (mid - 5) * k}, {(x1 - 21) * k, (mid + 5) * k}, {(x1 - 14) * k, mid * k}, Fade(on ? HILITE : FAINT, a));
        else if (Dense(m) && item.id != S_BACK)
        {
            bold(Value(item.id, f, audio), r.x + 282, mid, 9.5f, Fade(on ? HILITE : WHITE, a));
            if (on) arrows(r.x + 256, x1 - 12);
        }
    }

    // What the chosen line means: a strip along the bottom, with a drawing that moves. In the hangar it
    // stays under the list, so that nothing stands in front of the paint.
    if (any)
    {
        const Item it = Line(m, m.sel);
        const int flight = it.id - C_FLIGHT;
        const title::Sketch sketch = SketchOf(it);
        const bool hangar = m.page == PAGE_HANGAR || m.page == PAGE_BASE, pic = sketch != title::NONE && !Dense(m);
        const float h = flight >= 0 ? 222.0f : 188.0f, x0 = hangar ? LEFT : LEFT + Width(m) + (Dense(m) ? 34.0f : 48.0f), x1 = hangar ? LEFT + Width(m) : W - 40.0f;
        const Rectangle last = RowBox(m, Count(m) - 1, inFlight, H);
        const float y0 = hangar ? std::min(last.y + last.height + 22.0f, H - 62.0f - h) : H - 40.0f - h;
        const float show = Smooth01(m.fresh / 0.20f), a = in * (0.35f + 0.65f * show), w = x1 - x0;
        box(x0, y0, w, h, Fade(INK, 0.70f * in));
        DrawRectangleGradientH(px(x0), px(y0), px(w * (0.25f + 0.75f * Smooth01(m.fresh / 0.35f))), std::max(px(2), 1), Fade(ACCENT, 0.9f * in), Fade(ACCENT, 0.0f));
        float tx = x0 + 20.0f;
        if (pic)
        {
            const float pw = 248.0f;
            DrawRectangleGradientH(px(x0), px(y0 + 2), px(pw), px(h - 2), Fade(Color{20, 34, 52, 255}, 0.75f * in), Fade(Color{20, 34, 52, 255}, 0.0f));
            title::Draw(sketch, {(x0 + 6) * k, (y0 + 8) * k, (pw - 12) * k, (h - 16) * k}, m.fresh, k, a);
            tx = x0 + pw + 14.0f;
        }
        const bool goals = flight >= 0 && x1 - tx > 420.0f;
        const float tw = x1 - tx - 20.0f, half = goals ? tw * 0.52f : tw;
        const bool racing = Race(it.id);
        const RaceFlight &r = race::Of(racing ? it.id - F_RACE : -1);
        text(it.name, tx + 6.0f * (1.0f - show), y0 + 15, 21, Fade(WHITE, a));
        float y = story(racing ? TextFormat("%s.     %s", DailyTask(r.flight), DailyConditions(r.flight)) : it.id == S_WEATHER ? WeatherWhat() : pad::Say(it.what), tx, y0 + 46, half, tw < 460.0f && !Dense(m) ? 15 : 16, Fade(DIM, a));
        const float foot = y0 + h - 26.0f;
        if (flight >= 0)
        {
            const float gx = goals ? tx + half + 24.0f : tx, gy = goals ? y0 + 48.0f : y + 4.0f;
            if (!CareerOpen(flight)) story("Locked: get a star on the flight before this one.", gx, gy, goals ? tw - half - 24.0f : tw, 16, Fade(HILITE, a));
            else for (int g = 0; g < CAREER_GOALS; ++g)
            {
                const bool done = (CareerStars(flight) >> g) & 1;
                star(gx + 10, gy + g * 28 + 9, 9.5f, done, a);
                text(CareerOf(flight).goals[g].text, gx + 30, gy + g * 28, 16, Fade(done ? WHITE : DIM, a));
            }
        }
        else if (racing)
        {
            text(DailyTrouble(r.flight), tx, y + 4, 15, Fade(UI_WARN, a));
            text(TextFormat("%d POINTS TO BEAT", r.run.points), tx, foot - 24, 15, Fade(WHITE, a));
            text(race::BestAgainst(r) < 0 ? "NOT FLOWN YET" : TextFormat("YOUR BEST %d     %s", race::BestAgainst(r), race::BestAgainst(r) > r.run.points ? "YOU WON" : "NOT ENOUGH YET"), tx, foot, 14, Fade(HILITE, a));
        }
        else if (it.id == F_SEND) text(!race::Said().empty() ? race::Said().c_str() : race::CanSend() ? "READY" : "NOTHING YET: FLY ONE AND GET IT CAUGHT", tx, foot, 14, Fade(race::CanSend() ? HILITE : FAINT, a));
        else if (it.id == R_RACE) text(race::Count() ? TextFormat("%d WAITING FOR YOU", race::Count()) : "NONE YET: SEND THE FIRST ONE", tx, foot, 14, Fade(HILITE, a));
        else if (it.id == R_DAILY)
        {
            const DailyFlight d = DailyOf(DailyToday());
            text(TextFormat("%s     %s", DailyTask(d), DailyConditions(d)), tx, foot - 46, 15, Fade(WHITE, a));
            text(DailyTrouble(d), tx, foot - 24, 15, Fade(UI_WARN, a));
            text(TextFormat("%s     STREAK %d     BEST %d     %s", DailyOpen() ? "YOUR TRY IS WAITING" : TextFormat("%d POINTS TODAY", DailyPoints(d.day)), DailyStreak(), DailyBest(), DailyNext()), tx, foot, 14, Fade(HILITE, a));
        }
        else if (it.id == R_CAREER)
        {
            int next = 0;
            while (next < CAREER_FLIGHTS - 1 && CareerStars(next)) ++next;
            text(CareerDone() ? "ALL TWELVE FLOWN" : TextFormat("NEXT:  %d   %s", next + 1, CareerOf(next).name), tx, foot, 14, Fade(HILITE, a));
        }
        else if (NeedsAir(it.id) && !OrbitAvailable(f.planet)) text("NOT POSSIBLE ON THE MOON. PICK ANOTHER WORLD IN THE FLIGHT SETUP.", tx, foot, 14, Fade(HILITE, a));
        else if (it.id == S_FLEET)
            text(TextFormat("RISK OF A FAILURE %.0f%%    RECORD %d FLIGHTS", 100.0f * (f.boosterChance >= 0.0f ? f.boosterChance : BoosterRisk(CurrentBooster().flights, LevelOf(UP_CREW))), FleetRecord()), tx, foot, 14, Fade(ACCENT, a));
        else if (Buyable(it.id))
        {
            const int up = it.id - U_FIRST, level = LevelOf(up), price = PriceOf(up);
            const UpgradeInfo &u = UpgradeOf(up);
            text(TextFormat("NOW:   %s", u.gain[level]), tx, foot - 46, 15, Fade(WHITE, a));
            if (price) text(TextFormat("NEXT:  %s", u.gain[level + 1]), tx, foot - 24, 15, Fade(ACCENT, a));
            text(!price ? "FINISHED. NOTHING LEFT TO BUILD HERE." : (Money() >= price ? pad::Say(TextFormat("{<A>|ENTER}  BUILD IT FOR %d M", price)) : TextFormat("%d M MORE NEEDED: CATCHES AND MISSIONS PAY", price - Money())), tx, foot, 15, Fade(HILITE, a));
        }
        else if (it.id == R_BASE) text(TextFormat("%d M TO SPEND", Money()), tx, foot, 14, Fade(HILITE, a));
        else if (it.id == H_FOLDER) text(movie::Saved() ? TextFormat("%d SAVED", movie::Saved()) : "NONE YET", tx, foot, 14, Fade(ACCENT, a));
        else if (it.id == H_BOOSTER || it.id == H_SHIP)
        {
            const PaintInfo &p = PaintOf(Tried(m, it.id == H_SHIP));
            if (p.needs >= 0 && !Achieved(p.needs)) { text(TextFormat("LOCKED: %s", AchievementOf(p.needs).name), tx, y + 6, 16, Fade(HILITE, a)); story(AchievementOf(p.needs).what, tx, y + 30, tw, 15, Fade(DIM, a)); }
            else text("YOURS", tx, y + 6, 16, Fade(ACCENT, a));
        }
        else if (it.id == R_HANGAR || it.id == H_ACHIEVED) text(TextFormat("%d OF %d ACHIEVEMENTS", AchievedCount(), (int)ACHIEVEMENTS), tx, foot, 14, Fade(ACCENT, a));
        else if (it.id == R_ONLY && !ArcadePossible(f.practice, f.planet)) text(TextFormat("THERE IS NO %s WITHOUT AIR. PICK ANOTHER WORLD IN THE FLIGHT SETUP.", ArcadeName(f.practice)), tx, foot, 14, Fade(HILITE, a));
        else if (it.id == R_GAMES || it.id == R_ONLY) text(TextFormat("%s    %s", PLANETS[f.planet].name, ArcadeLevelName(GameLevel())), tx, foot, 14, Fade(ACCENT, a));
        else if (it.id == R_FREE || (it.id != R_LEVEL && it.id >= R_HOP && it.id <= R_SHIP))
            text(TextFormat("%s    FAILURES %s", it.id == R_MOON ? "EARTH TO THE MOON" : it.id == R_MARS ? "EARTH TO MARS" : PLANETS[f.planet].name, it.id == R_BOOSTER || it.id == R_SHIP ? "MINOR" : (f.boosterPick > 0 || f.shipPick > 0 ? "CHOSEN" : AnomalyModeName(f.failures))), tx, foot, 14, Fade(ACCENT, a));
    }
    const char *change = Dense(m) || m.page == PAGE_CHALLENGES || m.page == PAGE_HANGAR || (Races(m) && m.sel == 0) ? "      {<DPADX>|LEFT / RIGHT}  CHANGE" : "";
    text(TextFormat("%s%s%s%s", pad::Say("{<DPADY>|UP / DOWN}  CHOOSE"), pad::Say(change), pad::Say("      {<A>|ENTER}  GO"), back), LEFT, H - (pad::Used() ? 44 : 38), pad::Used() ? 18 : 15, Fade(pad::Used() ? WHITE : DIM, in));
}
int ChallengePoints(const Simulation &s)
{
    const bool booster = s.challenge == CHALLENGE_BOOSTER;
    if (booster ? !s.boosterCaught : !s.shipCaught) return 0;
    const float score = booster ? s.boosterScore : s.shipScore;
    const bool broken = booster ? s.anomalyActive : s.shipAnomalyActive;
    return (int)(10.0f * score + 0.5f) + (broken ? 200 : 0) + (int)(100.0f * std::max(PLANETS[s.planet].wind, 0.0f));
}

int AddScore(int challenge, int points, int planet)
{
    if (points <= 0) return 0;
    std::vector<ScoreEntry> &list = Scores();
    list.push_back({challenge, points, planet});
    std::stable_sort(list.begin(), list.end(), [](const ScoreEntry &a, const ScoreEntry &b) { return a.points > b.points; });
    int rank = 0, n[CHALLENGE_COUNT] = {};
    std::vector<ScoreEntry> kept;
    for (const ScoreEntry &e : list)
    {
        if (++n[e.challenge] > KEEP) continue;
        kept.push_back(e);
        if (e.challenge == challenge && e.points == points) rank = n[e.challenge];
    }
    list = kept;
    std::ofstream out(SCORE_FILE, std::ios::trunc);
    for (const ScoreEntry &e : list) out << e.challenge << ' ' << e.points << ' ' << e.planet << '\n';
    return rank;
}

void DrawScoreList(int challenge, int x, int y, int w, int mark) { ScoreList(challenge, x, y, w, mark); }

void DrawChallengeResult(const Simulation &s, int points, int rank, float t, int sw, int sh)
{
    const float in = Smooth01((t - 2.5f) / 0.6f);
    if (in <= 0.0f) return;
    const int w = 460, h = 300, x = (sw - w) / 2, y = std::max(40, (sh - 138 - h) / 2);
    DrawRectangle(x, y, w, h, Fade(INK, 0.88f * in));
    if (in < 0.6f) return;
    UiTextCentered(points > 0 ? (rank == 1 ? "NEW BEST LANDING" : "YOU LANDED IT") : "NO CATCH THIS TIME", x + w / 2, y + 18, 24, points > 0 ? HILITE : Color{255, 96, 84, 255});
    if (points > 0) UiTextCentered(TextFormat("%d POINTS", points), x + w / 2, y + 50, 30, WHITE);
    ScoreList(s.challenge, x + 60, y + 96, w - 120, rank);
    UiTextCentered(pad::Say("{<X>|R}  TRY AGAIN      {<MENU>|ESC}  MENU"), x + w / 2, y + h - 30, pad::Used() ? 17 : 15, DIM);
}
