// Window setup, input, per-frame glue, rendering and the game loop.

#include "config.h"
#include "util.h"
#include "particles.h"
#include "shapes.h"
#include "raptor.h"
#include "effects.h"
#include "starship_model.h"
#include "vehicle_models.h"
#include "booster_model.h"
#include "environment.h"
#include "starbase.h"
#include "raymath.h"
#include "weather.h"
#include "mechazilla.h"
#include "deluge.h"
#include "simulation.h"
#include "anomaly.h"
#include "music.h"
#include <cstring>
#include "station.h"
#include "camera.h"
#include "side_flight.h"
#include "director.h"
#include "aero.h"
#include "aero_view.h"
#include "tunnel.h"
#include "hud.h"
#include "landing_guide.h"
#include "landing_help.h"
#include "renderer.h"
#include "nature.h"
#include "terrain.h"
#include "town.h"
#include "geo.h"
#include "ui.h"
#include "audio.h"
#include "menu.h"
#include "title.h"
#include "orbit.h"
#include "voice.h"
#include "wreck.h"
#include "fleet.h"
#include "fireworks.h"
#include "highlights.h"
#include "movie.h"
#include "pad_hints.h"
#include "quick_menu.h"
#include "free_flight.h"
#include "freecam.h"
#include "blast.h"
#include "crew.h"
#include "pad.h"
#include "site_ops.h"
#include "orbit_map.h"
#include "moon.h"
#include "mars.h"
#include "mars_base.h"
#include "cockpit.h"
#include "career.h"
#include "daily.h"
#include "race.h"
#include "missions.h"
#include "missions_draw.h"
#include "ghost_draw.h"
#include "frame_time.h"
#include "upgrades.h"
#include "upgrades_draw.h"
#include "space.h"
#include "moon_base.h"
#include "arcade.h"
#include "punch.h"
#include "feel.h"
#include "progress.h"
#include "trail.h"
#include "approach.h"
#include "afterfire.h"
#include "program_ui.h"
#include "presence.h"
#include "discord.h"
#include <ctime>
#include <fstream>
#include <sstream>

// Laptops with two graphics chips: ask the drivers for the fast one.
extern "C"
{
__declspec(dllexport) unsigned long NvOptimusEnablement = 1;
__declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}

// How much is at stake right now, 0..1. The music grows with it.
static float Tension(const Simulation &s)
{
    if (!s.launched) return s.counting ? 0.25f + 0.55f * ClampF(1.0f - s.countdown / COUNTDOWN, 0.0f, 1.0f) : 0.0f;
    if (!s.separated) return 0.60f + (s.anomalyActive ? 0.25f : 0.0f);
    // The last six kilometres on the way down, for whichever of the two is closer.
    auto coming = [](bool over, float y, float v) { return over || v >= 0.0f ? 0.0f : ClampF(1.15f - y / 600.0f, 0.0f, 1.0f); };
    float t = std::max(coming(s.boosterCaught || s.boosterCrashed || s.boosterSplashed, s.boosterY, s.boosterVelocity),
                       s.orbit == ORB_NONE || s.orbit == ORB_ENTRY ? coming(s.shipCaught || s.shipCrashed || s.shipSplashed, s.shipY, s.shipVelocity) : 0.0f);
    if (s.missionTime - s.stagingTime < 8.0f) t = std::max(t, 0.75f);
    if (s.orbit == ORB_ENTRY) t = std::max(t, 0.55f);
    return t;
}

int main(int argc, char **argv)
{
    // Developer option: fly hands-off in a hidden window and save screenshots.
    //   starship.exe --capture <dir> <t1,t2,...> [time of day 0-3] [weather 0-3] [planet 0-3] [camera 0-8] [panels: 1 menu, 2 details, 4 fast graphics, 8 ultra, 16 main menu, 32 stream view]
    // A mission time of 0 or less captures the pad before liftoff.
    std::vector<float> shotTimes;
    size_t shotNext = 0;
    std::string shotDir;
    int shotOpt[5] = {1, 0, DEFAULT_PLANET, 0, 0};
    if (argc > 3 && std::string(argv[1]) == "--capture")
    {
        shotDir = argv[2];
        std::stringstream list(argv[3]);
        for (std::string tok; std::getline(list, tok, ',');) shotTimes.push_back((float)atof(tok.c_str()));
        for (int i = 0; i < 5 && 4 + i < argc; ++i) shotOpt[i] = atoi(argv[4 + i]);
    }
    const bool capturing = !shotTimes.empty();

    const bool unseen = getenv("STARSHIP_TEST_HIDDEN") != nullptr;      // the real game, but without window and sound: for tests
    SetConfigFlags(FLAG_WINDOW_RESIZABLE | (capturing || unseen ? FLAG_WINDOW_HIDDEN : 0));
    int openW = INIT_W, openH = INIT_H;
    if (const char *size = capturing || getenv("STARSHIP_TEST_HIDDEN") ? getenv("STARSHIP_SHOT_SIZE") : nullptr) sscanf(size, "%d,%d", &openW, &openH);     // pictures of other window sizes
    // A race dropped on the icon of the game, or opened with it. The folder changes below, so its whole name is needed.
    const std::string handed = argc == 2 && FileExists(argv[1]) ? (argv[1][0] == '/' || argv[1][0] == '\\' || (argv[1][0] && argv[1][1] == ':') ? std::string(argv[1]) : std::string(GetWorkingDirectory()) + "/" + argv[1]) : std::string();
    InitWindow(openW, openH, "RUZSHIP");
    SetWindowMinSize(1180, 640);
    SetExitKey(KEY_NULL);            // ESC opens the menu
    SetTargetFPS(capturing ? 0 : 60);         // until the settings are read

    // Models and sounds are loaded from "assets/": make sure we run next to it,
    // even when the exe is started from another folder.
    if (!DirectoryExists("assets")) ChangeDirectory(GetApplicationDirectory());

    // The whole screen or a window: the way it was when the game was left.
    int windowedW = INIT_W, windowedH = INIT_H;
    auto WholeScreen = [&](bool on)
    {
        if (capturing || unseen || on == IsWindowFullscreen()) return;
        if (on)
        {
            windowedW = GetScreenWidth(); windowedH = GetScreenHeight();
            const int mon = GetCurrentMonitor();
            SetWindowSize(GetMonitorWidth(mon), GetMonitorHeight(mon));
            ToggleFullscreen();
        }
        else { ToggleFullscreen(); SetWindowSize(windowedW, windowedH); }
    };
    if (!capturing) { FlightSetup last; LoadSetup(last); WholeScreen(last.full); }

    UiLoadFont();
    // After an update the driver builds every shader afresh, which takes seconds: show how far it is.
    const double loadFrom = GetTime();
    double lastShown = -1.0;
    auto loading = [&](float share)
    {
        if (capturing || GetTime() - lastShown < 0.08) return;
        const int w = GetScreenWidth(), h = GetScreenHeight(), wide = std::min(420, w / 2), x = (w - wide) / 2, y = h / 2 + 34;
        BeginDrawing();
        ClearBackground({7, 10, 15, 255});
        UiTextCentered("RUZSHIP", w / 2, h / 2 - 46, 52, WHITE);
        DrawRectangle(x, y, wide, 3, Fade(WHITE, 0.16f));
        DrawRectangle(x, y, (int)(wide * share), 3, WHITE);
        UiTextCentered("AN UNOFFICIAL FAN GAME BY RUZLANDED", w / 2, h - 44, 15, {120, 132, 148, 255});
        if (GetTime() - loadFrom > 1.0) UiTextCentered("GETTING THE GRAPHICS READY. THIS TAKES LONGER THE FIRST TIME.", w / 2, y + 22, 17, {160, 174, 190, 255});
        EndDrawing();
        lastShown = GetTime();
    };
    if (!render::Init(loading))
        TraceLog(LOG_ERROR, "Some shaders did not build; OpenGL 3.3 is required.");
    loading(0.97f);
    orbitmap::Prepare();
    loading(1.0f);

    VehicleModels vehicleModels;
    LoadVehicleModels(vehicleModels);
    LoadTowerModel();

    MissionAudio missionAudio;
    if (!capturing && !unseen) { InitMissionAudio(missionAudio); InitVoice(); }

    Menu menu;
    auto Front = [&]() { return menu.open || progui::IsOpen(); };       // a page is in front of the picture: the main menu, or one of a space program
    FlightSetup setup;
    const int shotUpscale = getenv("STARSHIP_SHOT_UPSCALE") ? atoi(getenv("STARSHIP_SHOT_UPSCALE")) : render::UPSCALE_OFF;       // tests
    const float shotStep = getenv("STARSHIP_SHOT_STEP") ? (float)atof(getenv("STARSHIP_SHOT_STEP")) : 1.0f / 30.0f;
    Wreck wreck;
    int calmWeather = -1, calmTime = -1;    // what to go back to after a challenge in the storm, or a flight of the career
    float challengeT = 0.0f;
    int challengePoints = 0, challengeRank = 0;
    bool quit = false;
    float careerT = 0.0f;            // seconds since a flight of the career was over
    float briefT = 0.0f;             // how much of its briefing is on the screen
    float curtain = 0.0f;            // black, and then the next picture
    std::vector<int> shotProgram;    // tests: kind, how far, page, line of a space program
    auto given = []() { return CareerNow() >= 0 || DailyNow() || race::Now() || program::On(); };       // the world, the weather and what breaks are not up to the player

    // The minigame flight.
    Arcade arcade;
    Punch punch;
    ArcadeInput lateInput;           // pressed while time stood still
    float botSkill = -1.0f;          // test pictures: somebody plays
    unsigned botDice = 11;
    int shotPaint[2] = {-1, -1};

    Simulation sim;
    sim.gravity = PLANETS[sim.planet].g;

    Camera3D camera = {};
    CameraControl cam;

    if (!capturing)
    {
        LoadSetup(setup);
        frametime::SetRate(setup.rate);
        SetScore(setup.score);
        LoadProgress(true);
        LoadMarsBase(true);
        LoadCareer(true);
        LoadDaily(true);
        ghost::Keep(true);
        race::Open(true);
        LoadBase(true, 40 + 12 * AchievedCount() + 5 * CareerTotal());
        if (const char *bot = unseen ? getenv("STARSHIP_TEST_BOT") : nullptr) botSkill = (float)atof(bot);
        if (const char *sky = unseen ? getenv("STARSHIP_TEST_SKY") : nullptr)        // "time of day,weather", 0-3 each
        {
            int hour = 0, rain = 0; sscanf(sky, "%d,%d", &hour, &rain);
            for (int i = 0; i < 4 && GetTimeOfDay() != hour; ++i) CycleTimeOfDay();
            for (int i = 0; i < 4 && GetWeather() != rain; ++i) CycleWeather();
        }
        sim.anomalyMode = setup.failures;
        sim.planet = setup.planet;
        sim.gravity = PLANETS[sim.planet].g;
        OpenMenu(menu);
        if (!handed.empty() && race::Take(handed) >= 0) OpenRaces(menu);
    }

    ResetCamera(cam);

    camera.position = {18, 25, 70};
    camera.target = {0, 15, 0};
    camera.up = {0, 1, 0};
    camera.fovy = 55;
    camera.projection = CAMERA_PERSPECTIVE;

    std::vector<Particle> particles;
    particles.reserve(MAX_PARTICLES + 64);

    bool followBooster = true;
    bool autoFrame = true;
    bool showHelp = false;       // F1 toggles the help menu
    bool aeroKnown = false;      // the hint about F3 has been given
bool showDetails = false, showAero = false;    // F3: first the aerodynamics, then the engineering panel, then nothing
    bool streamView = false;     // F7: readouts like a launch broadcast
    CameraView view = VIEW_DIRECTOR;
    int sceneryPlanet = -1;      // planet the static scenery was built for
    float timeScale = 1.0f;
    float shipMsgTime = 0.0f;
    float boosterMsgTime = 0.0f;
    float wreckTime = 0.0f;
    float settingToast = 0.0f;       // F4 / F5 label
    std::string settingText;
    float splashAge = 99.0f, splashPower = 0.0f, splashAt = DIVERT_X, splashSide = 0.0f;
    float telemetrySavedToast = 0.0f;

    MechaState mecha, mechaShip;     // the second is the tower at pad 1, once it works
    DelugeState deluge;
    Blasts blasts;
    FreeCam freeCam;
    bool chosen = false;             // a flight was picked in the menu and waits on the pad
    float sinceCatch = -1.0f, sinceBlast = -1.0f;    // for the people on the ground, -1 = did not happen
    bool cutOff = false;             // the player moved the camera: no cutaways during this countdown
    float blastHeat = 0.0f, blastX = 0.0f;
    Vector3 eye = {18, 25, 70};      // where the camera was in the last picture, real position
    float streakPhase = 0.0f;
    int watching = 0;                // what the camera followed in the last picture: 0 both, 1 Super Heavy, 2 Starship

    // Replay camera: the flight is recorded at 30 Hz and can be played back.
    std::vector<Simulation> frames;
    frames.reserve(4096);
    Simulation liveBackup;
    bool replaying = false;
    bool replayPaused = false;
    bool rpShipCrashed = false, rpBoosterCrashed = false;
    float replayT = 0.0f;
    float recAcc = 0.0f;
    const float REC_DT = 1.0f / 30.0f;
    const size_t MAX_FRAMES = 60000;
    // Free flight: the moment Starship was about to land, to try just that again.
    Simulation landingFrom;
    size_t landingFrames = 0;
    bool landingKept = false, landingNew = true;
    float lastDown = 0.0f, lastSide = 0.0f, lastTilt = 0.0f;         // how it was going right before it was over
    // After both catches: fireworks, the highlights of the flight, fireworks and the mission card.
    Reel reel;
    Fireworks fireworks;
    FlightStats stats;
    float partyT = -1.0f;            // since both were caught, -1 = not yet; stands still during the reel
    bool reelShown = false, reelCut = false;
    float cardT = -1.0f;
    float cheer = 0.0f;              // how much the camera has turned to the fireworks
    bool cheerOff = false;           // the player took the camera
    const float REEL_AFTER = 7.0f, CARD_TIME = 14.0f;
    const bool shotReel = capturing && getenv("STARSHIP_SHOT_REEL");     // capture times then count from the start of the reel
    float reelClock = 0.0f;
    Lever lever;                     // the right trigger as the throttle
    bool liftoffDone = false;

    const float TIME_SCALES[] = {0.25f, 0.5f, 1.0f, 2.0f, 4.0f, 8.0f, 16.0f, 32.0f, 64.0f, 256.0f, 1024.0f, 4096.0f};
    const int FAST_INDEX = 5;        // more than this only while coasting in orbit
    const int TIME_SCALE_COUNT = 9;  // and the rest only on the long way to the Moon and back
    const int TRAVEL_SCALE_COUNT = sizeof(TIME_SCALES) / sizeof(TIME_SCALES[0]);
    int timeIndex = 2;

    if (capturing)
    {
        if (const char *n = getenv("STARSHIP_SHOT_FLIGHTS")) sim.boosterWear = (float)(sim.boosterFlights = atoi(n));
        sim.planet = shotOpt[2] % PLANET_COUNT;
        sim.gravity = PLANETS[sim.planet].g;
        while (GetTimeOfDay() != shotOpt[0] % 4) CycleTimeOfDay();
        for (int i = 0; i < shotOpt[1]; ++i) CycleWeather();
        if (const char *ev = getenv("STARSHIP_SHOT_EVENT"))     // "kind,severity,seed"
        {
            int kind = 0, seed = 1; float sev = 0.5f;
            sscanf(ev, "%d,%f,%d", &kind, &sev, &seed);
            sim.anomalySeed = (unsigned)seed;
            SetAnomaly(sim, kind, sev);
        }
        if (const char *mi = getenv("STARSHIP_SHOT_MISSION"))   // "mission,challenge,ship failure,severity"
        {
            float sev = 0.5f; int fail = 0;
            sscanf(mi, "%d,%d,%d,%f", &sim.mission, &sim.challenge, &fail, &sev);
            if (fail) SetShipAnomaly(sim, fail, sev);
            setup.mission = sim.mission;
            if (TestHop(sim)) BeginHop(sim);
        }
        if (const char *ar = getenv("STARSHIP_SHOT_ARCADE"))     // "difficulty,only this game or -1,skill of the player 0..1"
        {
            int level = 1;
            botSkill = 1.0f;
            sscanf(ar, "%d,%d,%f", &level, &setup.only, &botSkill);
            SetGameLevel(level);
            sim.challenge = setup.challenge = CHALLENGE_GAMES;
        }
        if (const char *pt = getenv("STARSHIP_SHOT_PAINT")) sscanf(pt, "%d,%d", &shotPaint[0], &shotPaint[1]);
        if (const char *mb = getenv("STARSHIP_SHOT_BASE")) sim.marsBase = atoi(mb);        // landings on Mars so far
        if (const char *lv = getenv("STARSHIP_SHOT_LEVELS"))     // what Starbase has, one digit each: see upgrades.h
        {
            PretendLevels(lv);
            sim.twoTowers = LevelOf(UP_TOWER) > 0; sim.crewLevel = LevelOf(UP_CREW); sim.tileLevel = LevelOf(UP_TILES);
        }
        if (const char *cr = getenv("STARSHIP_SHOT_CAREER")) BeginCareer(atoi(cr));
        if (const char *dy = getenv("STARSHIP_SHOT_DAILY"))      // the number of the day
        {
            SetDailyDay(atoi(dy));
            BeginDaily(true);
            const DailyFlight &d = DailyFlying();
            sim.planet = d.planet; sim.gravity = PLANETS[d.planet].g; sim.challenge = setup.challenge = d.challenge;
            while (GetTimeOfDay() != d.time) CycleTimeOfDay();
            while (GetWeather() != d.weather) CycleWeather();
            ApplyDaily(sim);
            chosen = true;
        }
        if (const char *rc = getenv("STARSHIP_SHOT_RACE"))      // the file of a race
        {
            RaceFlight r;
            if (race::Read(r, rc))
            {
                race::Take(rc); race::BeginWith(r);
                const DailyFlight &d = r.flight;
                sim.planet = d.planet; sim.gravity = PLANETS[d.planet].g; sim.challenge = setup.challenge = d.challenge;
                while (GetTimeOfDay() != d.time) CycleTimeOfDay();
                while (GetWeather() != d.weather) CycleWeather();
                race::Apply(sim);
                ghost::Against(r.run, r.name);
                chosen = true;
            }
            else printf("RACE: cannot read %s\n", rc);
        }
        if (const char *gh = getenv("STARSHIP_SHOT_GHOST")) { float dx = 0, dy = 0; sscanf(gh, "%f,%f", &dx, &dy); ghost::Pretend(dx, dy); }
        if (const char *lp = getenv("STARSHIP_SHOT_LANDING")) sim.landing = setup.landing = atoi(lp) % LANDING_PLANS;
        if (shotOpt[4] & 16)
        {
            OpenMenu(menu);
            menu.sel = 1;
            if (const char *pg = getenv("STARSHIP_SHOT_PAGE")) { const char *row = strchr(pg, ','); menu.page = (MenuPage)atoi(pg); menu.sel = row ? atoi(row + 1) : 2; if (menu.page == PAGE_TOUR) menu.place = menu.sel; }
        }
        if (const char *pr = getenv("STARSHIP_SHOT_PROGRAM"))      // "kind,how far,page,line"; page -1 = the flight itself
        {
            shotProgram = {0, 2, 2, -1};
            sscanf(pr, "%d,%d,%d,%d", &shotProgram[0], &shotProgram[1], &shotProgram[2], &shotProgram[3]);
            program::Pretend(shotProgram[0], shotProgram[1]);
            program::Design d = program::Get().design;
            if (const char *ms = getenv("STARSHIP_SHOT_MISSION")) d.mission = atoi(ms); else d.mission = shotProgram[1] ? MISSION_STARLINK : MISSION_TEST_HOP;
            d.engines = d.tanks = d.tiles = program::GRADES - 1; d.cargo = 60; d.kit = 0xFFu; d.crew[0] = 0; d.crew[1] = 2; d.landing = LANDING_AUTO; d.time = shotOpt[0]; d.weather = shotOpt[1];
            program::SetDesign(d);
            sim.planet = 2; sim.gravity = PLANETS[2].g; sim.challenge = CHALLENGE_NONE;
            if (shotProgram[2] >= 0) { progui::Open((progui::Page)shotProgram[2]); if (shotProgram[3] >= 0) progui::Select(shotProgram[3]); }
            else { program::Prepare(sim); ResetSimulation(sim); program::Ignite(sim); }
        }
        sim.counting = !Front() && !getenv("STARSHIP_SHOT_READY");
        sim.countdown = std::max(5.0f, 1.0f - shotTimes[0]);
        SetCourse(sim);
        if (const char *co = getenv("STARSHIP_SHOT_COURSE")) sscanf(co, "%f,%f", &sim.cross, &sim.dogleg);
        if (FreeMission(sim)) sim.boosterThrottleCmd = 1.0f;
        if (sim.counting && sim.challenge == CHALLENGE_GAMES) BeginArcade(arcade, sim, GameLevel(), setup.only, 4711);
        if (const char *ph = getenv("STARSHIP_SHOT_PHOTO"))      // "filter,frame,brightness,blur,dark corners"
        {
            freeCam.on = freeCam.photo = true;
            sscanf(ph, "%d,%d,%f,%f,%f", &freeCam.filter, &freeCam.frame, &freeCam.exposure, &freeCam.blur, &freeCam.vignette);
        }
        view = (CameraView)(shotOpt[3] % VIEW_COUNT);
        showHelp = shotOpt[4] & 1;
        showDetails = shotOpt[4] & 2;
        showAero = getenv("STARSHIP_SHOT_AERO") != nullptr;
        if (const char *qu = getenv("STARSHIP_SHOT_QUICK")) { int tab = 0, line = 0; sscanf(qu, "%d,%d", &tab, &line); quick::Show(tab, line); }
        if (const char *ta = getenv("STARSHIP_SHOT_PADPAGE")) OpenPadPage(atoi(ta));
        if (const char *tu = getenv("STARSHIP_SHOT_TUNNEL")) { menu.open = true; tunnel::Open(2); tunnel::Try(atoi(tu)); }
        streamView = shotOpt[4] & 32;

        if (shotOpt[4] & 4) render::SetQuality(0);
        if (shotOpt[4] & 8) render::SetQuality(2);
    }

    // Back to the pad, with nothing left over from the last flight.
    auto takeBooster = [&]()        // the one that is next in line
    {
        if (capturing) return;
        const FleetBooster b = CurrentBooster();
        sim.boosterSerial = b.serial; sim.boosterFlights = b.flights; sim.boosterWear = (float)b.flights;
        sim.marsBase = MarsLandings();
        sim.twoTowers = LevelOf(UP_TOWER) > 0; sim.crewLevel = LevelOf(UP_CREW); sim.tileLevel = LevelOf(UP_TILES);
        FleetRoom(LevelOf(UP_HANGAR));
    };
    takeBooster();
    bool boosterCounted = false, marsCounted = false;
    auto resetFlight = [&]()
    {
        ResetSimulation(sim);           // a flight to the Moon always starts on the Earth
        arcade = Arcade{};
        trail::Clear();
        takeBooster();
        boosterCounted = marsCounted = false;
        careerT = 0.0f;
        DailyAgain();
        NewFlightPay();
        ghost::Stop();
        StopMissionSounds(missionAudio);
        HushVoice();
        replaying = false;
        replayPaused = false;
        frames.clear();
        reel = Reel{}; reelShown = false; partyT = cardT = -1.0f; cheer = 0.0f; cheerOff = false; ClearFireworks(fireworks);
        recAcc = 0.0f;
        ResetCamera(cam);
        orbitmap::Reset();
        particles.clear();
        wreck.clear();
        mecha = MechaState{};
        ResetDeluge(deluge);
        ClearBlasts(blasts);
        sinceCatch = sinceBlast = -1.0f;
        Calm(punch); lateInput = ArcadeInput{};
        cutOff = false;
        blastHeat = 0.0f;
        liftoffDone = false;
        splashAge = 99.0f;
        followBooster = true;
        autoFrame = true;
        timeIndex = 2;
        challengeT = 0.0f;
        landingKept = false; landingNew = true;
        if (TestHop(sim)) { boosterCounted = true; followBooster = false; }
    };
    // The same landing once more. What the flight has earned so far stays as it is.
    auto landAgain = [&]()
    {
        sim = landingFrom;
        sim.paused = false; sim.shake = 0.0f;
        sim.shipExplodeEvent = sim.boosterExplodeEvent = sim.separationEvent = false;
        replaying = replayPaused = false;
        if (frames.size() > landingFrames) frames.erase(frames.begin() + landingFrames, frames.end());
        reel = Reel{}; reelShown = false; reelCut = true; partyT = cardT = -1.0f; cheer = 0.0f; cheerOff = false; ClearFireworks(fireworks);
        recAcc = 0.0f;
        trail::After(sim.missionTime);
        orbitmap::Reset();
        particles.clear(); wreck.clear(); ClearBlasts(blasts);
        mecha = MechaState{}; mechaShip = MechaState{};
        sinceCatch = sinceBlast = -1.0f; blastHeat = 0.0f; splashAge = 99.0f;
        Calm(punch);
        ResetCamera(cam);
        HushVoice();
        shipMsgTime = 0.0f; boosterMsgTime = sim.boosterCaught || sim.boosterCrashed || sim.boosterSplashed ? 99.0f : 0.0f;
        settingToast = 0.0f;
        liftoffDone = true; autoFrame = true; timeIndex = 2; landingNew = false;
    };
    // Landing practice: Starship is up there already, Super Heavy stands on its mount.
    auto startDrill = [&]()
    {
        auto any = [](float a, float b) { return a + (b - a) * GetRandomValue(0, 1000) / 1000.0f; };
        const float slow = sqrtf(sim.gravity / 9.81f), side = GetRandomValue(0, 1) ? 1.0f : -1.0f;
        const bool air = AirOf(sim) > 0.5f;
        sim.counting = false; sim.launched = sim.separated = sim.boosterCaught = true; sim.boosterPhase = CAUGHT; sim.boosterY = 0.0f; sim.boosterScore = -1.0f;
        sim.missionTime = 60.0f; sim.stagingTime = 40.0f;
        if (setup.drill == 0) { sim.shipY = any(700, 1000); sim.shipVelocity = -10.0f * slow; sim.shipX = side * any(40, 110); sim.shipVX = -side * any(0, 4) * slow; sim.shipFuel = any(40, 55); }
        else if (setup.drill == 1) { sim.shipY = any(1300, 2000); sim.shipVelocity = any(15, 45) * slow; sim.shipX = side * any(200, 450); sim.shipVX = side * any(15, 45) * slow; sim.shipFuel = any(60, 75); }
        else { sim.shipY = any(8000, 10000); sim.shipVelocity = -20.0f * slow; sim.shipX = side * any(100, 400); sim.shipVX = -side * any(0, 6) * slow; sim.shipFuel = any(50, 60); }
        sim.shipPitch = !air ? 0.0f : setup.drill == 1 ? 0.4f * side : BELLY_PITCH;
        BeginFreeShip(sim);
        sim.shipThrottle = 0.0f; sim.orbitT = 5.0f;
        SetCourse(sim);
        sim.shipOut = Sideways{}; sim.boosterOut = Sideways{}; sim.sideT = 99.0f;
        const float beside = GetRandomValue(0, 1) ? 1.0f : -1.0f;       // off to the other side as well
        sim.shipOut.z = beside * (setup.drill == 0 ? any(8, 28) : setup.drill == 1 ? any(40, 130) : any(30, 110));
        sim.shipOut.vz = -beside * any(0, 3) * slow;
        boosterMsgTime = 99.0f; liftoffDone = true; reelCut = true; boosterCounted = true;
        followBooster = false; landingKept = false; landingNew = true;
    };
    // The long coasts of the Moon mission are recorded with few pictures, so they pass quickly in a replay.
    auto record = [&](float h)
    {
        trail::Feed(sim);
        ghost::Feed(sim);
        recAcc += CanRush(sim) || CanSkip(sim) || sim.aboard ? h / 30.0f : h;
        if (recAcc < REC_DT) return;
        recAcc = std::min(recAcc - REC_DT, REC_DT);
        if (!sim.launched || frames.size() >= MAX_FRAMES) return;
        Simulation f = sim;
        f.shipExplodeEvent = false;
        f.boosterExplodeEvent = false;
        frames.push_back(f);
    };
    // A cut to another moment of the recording: nothing on screen carries over.
    auto cutTo = [&](size_t shot)
    {
        reel.at = shot; reel.t = 0.0f; reelCut = true;
        Calm(punch);
        const size_t from = reel.shots[shot].from;
        replayT = from * REC_DT;
        rpShipCrashed = frames[from].shipCrashed; rpBoosterCrashed = frames[from].boosterCrashed;
        particles.clear(); wreck.clear(); ClearBlasts(blasts);
        orbitmap::Reset();
        sinceCatch = sinceBlast = -1.0f;
        splashAge = 99.0f;
        liftoffDone = frames[from].stackY > 0.4f || frames[from].separated;
    };
    // For the quick menu of the controller.
    auto quickFacts = [&]()
    {
        quick::Facts w;
        w.inFlight = sim.launched || sim.counting; w.replaying = replaying; w.canReplay = frames.size() > 30;
        w.gaming = sim.challenge == CHALLENGE_GAMES; w.career = given(); w.program = program::On() && program::Now().on; w.hard = program::Get().skill == program::HARD; w.ball = progui::BallOn();
        w.byHand = FreeMission(sim) && (!sim.separated || sim.orbit == ORB_FREE);
        w.map = orbitmap::IsOpen(); w.autoFrame = autoFrame; w.followBooster = autoFrame ? watching != 2 : followBooster;
        w.aero = showAero; w.details = showDetails; w.stream = streamView; w.view = view;
        return w;
    };
    auto startReel = [&]()
    {
        std::vector<ReelShot> shots = FindHighlights(frames, REC_DT);
        if (shots.empty()) return;
        stats = StatsOf(frames);
        if (!replaying) liveBackup = sim;
        StopMissionSounds(missionAudio);
        HushVoice();
        ClearFireworks(fireworks);
        reel.shots = shots; reel.on = true; reel.film = false;
        replaying = true; replayPaused = false; showHelp = false;
        cardT = -1.0f;
        cutTo(0);
    };
    auto endReel = [&]()
    {
        reel.on = false; reelCut = true;
        replaying = false;
        sim = liveBackup;
        particles.clear(); wreck.clear(); ClearBlasts(blasts);
        liftoffDone = true;
        shipMsgTime = boosterMsgTime = 99.0f;        // their banners were already shown
        if ((sim.boosterCaught && sim.shipCaught) || OnMars(sim)) { cardT = CareerNow() >= 0 ? -1.0f : 0.0f; partyT = REEL_AFTER; cheer = 1.0f; cheerOff = false; }
    };
    // The highlights once more, picture by picture, into a file.
    const float FILM_CARD = 7.5f;
    auto startFilm = [&]()
    {
        if (movie::On()) return;
        if (sim.paused) { sim.paused = false; PauseMissionSounds(missionAudio, false); }
        if (reel.on) cutTo(0); else startReel();
        if (!reel.on) { settingText = "NOTHING TO FILM YET: FLY FIRST"; settingToast = 4.0f; return; }
        const bool card = ((liveBackup.boosterCaught && liveBackup.shipCaught) || OnMars(liveBackup)) && CareerNow() < 0;
        char day[32];
        const std::time_t t = std::time(nullptr);
        std::strftime(day, sizeof day, "%d %b %Y", std::localtime(&t));
        for (char *c = day; *c; ++c) *c = (char)toupper(*c);
        reel.film = true;
        reel.title = FlightName(sim.mission, sim.challenge);
        reel.line = TextFormat("BIG RUZ B%d, FLIGHT %d      %s", sim.boosterSerial, sim.boosterFlights + 1, day);
        if (!movie::Start(GetScreenWidth(), GetScreenHeight(), setup.movie, ReelSeconds(reel, REC_DT) + (card ? FILM_CARD : 0.0f), missionAudio.musicOn))
        {
            settingText = "NO VIDEO: " + movie::Error(); settingToast = 6.0f;
            reel.film = false;
            return;
        }
        frametime::SetRate(frametime::RATE_FREE);       // as fast as it goes
        settingToast = 0.0f;
    };
    auto finishFilm = [&](bool keep)
    {
        const float length = movie::Shown();
        const bool saved = movie::Stop(keep);
        if (capturing) SetTargetFPS(0); else frametime::SetRate(setup.rate);
        settingText = saved ? TextFormat("SAVED: %s   (%.0f S, %.0f MB)", movie::File().c_str(), length, movie::Megabytes()) : keep ? "NO VIDEO: " + movie::Error() : "VIDEO THROWN AWAY";
        settingToast = saved ? 9.0f : 4.0f;
        if (saved) PlayChime(12);
        if (cardT >= 0.0f) cardT = -1.0f;
        if (capturing) { printf("MOVIE: %s\n", settingText.c_str()); quit = true; }
    };
    // The end of a race against the best run.
    auto beaten = [&](int points)
    {
        if (race::Now())
        {
            if (points > race::Flying().run.points && !capturing) Achieve(DID_RACE);
            return;
        }
        const int old = ghost::Best();
        if (!ghost::Finish(points) || !setup.ghost) return;
        if (old > 0 && !capturing) Achieve(DID_GHOST);
        settingText = old > 0 ? TextFormat("%d POINTS BETTER THAN YOUR GHOST: THIS RUN IS THE NEW ONE", points - old) : "THIS RUN IS YOUR GHOST NOW: BEAT IT";
        settingToast = 5.0f;
    };
    auto startCountdown = [&]()
    {
        sim.counting = true;
        sim.countdown = COUNTDOWN;
        sim.boosterThrottleCmd = FreeMission(sim) ? 1.0f : 0.0f;
        cutOff = false;
        PlanAnomaly(sim, (unsigned)GetRandomValue(1, 1000000));
        if (program::On()) program::Ignite(sim);
        ApplyDaily(sim);
        race::Apply(sim);
        SetCourse(sim);
        const DailyFlight *fixed = race::Now() ? &race::Flying().flight : DailyNow() ? &DailyFlying() : nullptr;
        const int level = fixed ? fixed->level : CareerNow() >= 0 ? CareerOf(CareerNow()).level : GameLevel();
        const unsigned dice = fixed ? fixed->seed : (unsigned)GetRandomValue(1, 1000000);
        if (race::Now()) ghost::Against(race::Flying().run, race::Flying().name);
        else ghost::Begin(setup.only >= 0 ? "" : ghost::KeyOf(sim.challenge, sim.planet, level, DailyNow() ? DailyFlying().day : 0));
        if (sim.challenge != CHALLENGE_NONE && setup.only < 0) race::Note(sim, GetTimeOfDay(), GetWeather(), level, dice);
        if (sim.challenge != CHALLENGE_GAMES) return;
        BeginArcade(arcade, sim, level, setup.only, dice);
        if (setup.only < 0) return;
        // Practice: the autopilot flies up to just before the one that was picked.
        for (int i = 0; i < 60000 && !ArcadeAlmost(arcade, sim); ++i) { UpdateSimulation(sim, 0.01f); record(0.01f); }
        sim.shipExplodeEvent = sim.boosterExplodeEvent = sim.separationEvent = false;
        sim.shake = 0.0f;
        liftoffDone = sim.launched;
        reelCut = true;                  // nothing carries over
        particles.clear();
        ResetCamera(cam);
    };
    // Puts what was picked in the menu on the pad. A flight of the career brings its own weather and troubles.
    auto takeFlight = [&]()
    {
        const CareerFlight *c = setup.career >= 0 ? &CareerOf(setup.career) : nullptr;
        race::Begin(c || setup.daily ? -1 : setup.race);
        BeginDaily(setup.daily && !c);
        const DailyFlight *d = race::Now() ? &race::Flying().flight : DailyNow() ? &DailyFlying() : nullptr;
        sim.mission = setup.mission; sim.challenge = d ? d->challenge : setup.challenge;
        sim.planet = d ? d->planet : c ? c->planet : setup.planet;
        sim.anomalyMode = c ? c->failures : setup.failures;
        sim.boosterPick = c ? c->boosterPick : setup.boosterPick; sim.shipPick = c ? c->shipPick : setup.shipPick;
        sim.severityPick = c ? 0.35f : setup.severityPick; sim.landing = c ? (int)LANDING_AUTO : setup.landing;
        sim.boosterChance = c ? -1.0f : setup.boosterChance; sim.shipChance = c ? -1.0f : setup.shipChance;
        BeginCareer(setup.career);
        resetFlight();
        const int sky = d ? d->weather : c ? c->weather : (WholeFlight(sim) ? -1 : 3), hour = d ? d->time : c ? c->time : -1;
        if (sky >= 0) { if (calmWeather < 0) calmWeather = GetWeather(); ToWeather(sky); }
        else if (calmWeather >= 0) { ToWeather(calmWeather); calmWeather = -1; }
        if (hour >= 0) { if (calmTime < 0) calmTime = GetTimeOfDay(); ToTimeOfDay(hour); }
        else if (calmTime >= 0) { ToTimeOfDay(calmTime); calmTime = -1; }
        chosen = true;              // the countdown starts with SPACE
        if (setup.drill >= 0 && FreeMission(sim)) startDrill();
    };
    // ---------------- a space program (program.h) ----------------
    auto skyOf = [&](int hour, int sky)
    {
        if (calmWeather < 0) calmWeather = GetWeather();
        if (calmTime < 0) calmTime = GetTimeOfDay();
        if (GetWeather() != sky) ToWeather(sky);
        if (GetTimeOfDay() != hour) ToTimeOfDay(hour);
    };
    auto plainSky = [&]()
    {
        if (calmWeather >= 0) { ToWeather(calmWeather); calmWeather = -1; }
        if (calmTime >= 0) { ToTimeOfDay(calmTime); calmTime = -1; }
    };
    auto onEarth = [&]()        // nothing of the other ways to play is left
    {
        race::Begin(-1); BeginDaily(false); BeginCareer(-1);
        sim.planet = 2; sim.gravity = PLANETS[2].g;
        sim.challenge = CHALLENGE_NONE;
    };
    auto openProgram = [&](progui::Page page)
    {
        onEarth();
        sim.mission = MISSION_HOP; sim.vehicle = Vehicle{};
        resetFlight();
        chosen = false;
        progui::ClearMessages();
        progui::Open(page);
        curtain = 0.8f;
    };
    auto rollOut = [&]()        // what the assembly hall built stands on the pad
    {
        onEarth();
        program::Prepare(sim);
        resetFlight();
        skyOf(program::Now().design.time, program::Now().design.weather);
        chosen = true;
        progui::ClearMessages();
        progui::Close();
        curtain = 1.0f;
    };
    auto backToPad = [&]() { program::AskAgain(); resetFlight(); chosen = true; progui::ClearMessages(); progui::Close(); curtain = 1.0f; };
    auto pickUp = [&](int slot)     // a flight that was kept: 0 = the quicksave, 1 = the one that waited
    {
        Simulation kept = sim;
        int hour = 1, sky = 0;
        if (!program::TakeFlight(kept, hour, sky, slot)) return false;
        const bool fresh = slot == 1;
        std::vector<Simulation> old;
        if (!fresh) { old.swap(frames); while (!old.empty() && old.back().missionTime > kept.missionTime) old.pop_back(); }
        onEarth();
        resetFlight();
        sim = kept;
        sim.paused = false; sim.shake = 0.0f;
        sim.shipExplodeEvent = sim.boosterExplodeEvent = sim.separationEvent = false;
        frames.swap(old);
        if (!fresh) trail::After(sim.missionTime);
        skyOf(hour, sky);
        liftoffDone = sim.launched; reelCut = true;
        followBooster = !TestHop(sim);
        shipMsgTime = sim.shipCaught || sim.shipCrashed || sim.shipSplashed ? 99.0f : 0.0f;
        boosterMsgTime = sim.boosterCaught || sim.boosterCrashed || sim.boosterSplashed ? 99.0f : 0.0f;
        chosen = true;
        progui::ClearMessages();
        progui::Close();
        curtain = 1.0f;
        return true;
    };
    auto quickSave = [&]()
    {
        const bool can = program::Get().skill != program::HARD, up = sim.launched && !sim.shipCrashed;
        const bool ok = can && up && program::KeepFlight(sim, GetTimeOfDay(), GetWeather(), 0);
        settingText = ok ? "QUICKSAVED" : !can ? "NO QUICKSAVES ON HARD" : !up ? "NOTHING TO KEEP YET" : "THE QUICKSAVE COULD NOT BE WRITTEN";
        settingToast = 2.5f; PlayChime(ok ? 12 : 8);
        return ok;
    };
    auto quickLoad = [&]()
    {
        const bool can = program::Get().skill != program::HARD;
        const bool ok = can && pickUp(0);
        settingText = ok ? "BACK TO THE QUICKSAVE" : !can ? "NO QUICKSAVES ON HARD" : "NO QUICKSAVE OF THIS FLIGHT";
        settingToast = 2.5f; PlayChime(ok ? 12 : 8);
        return ok;
    };
    auto finishProgram = [&]()      // the books, and the next rocket
    {
        if (replaying) { replaying = false; sim = liveBackup; }
        program::Close(sim);
        PauseMissionSounds(missionAudio, false);
        openProgram(progui::REPORT);
    };
    auto programPage = [&](progui::Result r)
    {
        const bool wasPaused = sim.paused;
        auto unpause = [&]() { if (wasPaused || sim.paused) { sim.paused = false; PauseMissionSounds(missionAudio, false); } };
        switch (r)
        {
            case progui::CLOSE:
                progui::Close();
                sim.vehicle = Vehicle{};
                sim.mission = setup.mission; sim.challenge = setup.challenge; sim.planet = LongMission(sim) ? DEFAULT_PLANET : setup.planet; sim.gravity = PLANETS[sim.planet].g;
                sim.anomalyMode = setup.failures; sim.landing = setup.landing; sim.boosterChance = setup.boosterChance; sim.shipChance = setup.shipChance;
                resetFlight(); plainSky();
                chosen = false;
                OpenMenu(menu);
                break;
            case progui::TO_PAD: unpause(); rollOut(); PlayChime(12); break;
            case progui::CONTINUE_FLIGHT: if (pickUp(1)) PlayChime(12); else { PlayChime(8); program::ForgetFlight(1); progui::Open(progui::CENTRE); } break;
            case progui::RESUME: progui::Close(); unpause(); break;
            case progui::QUICK_SAVE: if (quickSave()) { progui::Close(); unpause(); } break;
            case progui::QUICK_LOAD: unpause(); quickLoad(); break;
            case progui::TO_LAUNCH: unpause(); backToPad(); PlayChime(12); break;
            case progui::TO_HALL: unpause(); program::Drop(); openProgram(progui::HALL); break;
            case progui::FINISH: unpause(); finishProgram(); break;
            case progui::LEAVE_FLIGHT:
            {
                if (replaying) { replaying = false; sim = liveBackup; }
                bool kept = true;
                if (!program::Now().started) program::Drop();
                else { Simulation keep = sim; keep.paused = false; kept = program::KeepFlight(keep, GetTimeOfDay(), GetWeather(), 1); }
                if (!kept) { settingText = "THE FLIGHT COULD NOT BE WRITTEN: IT GOES ON"; settingToast = 4.0f; PlayChime(8); progui::Close(); break; }
                unpause();
                program::Now() = program::Flight{};
                openProgram(progui::CENTRE);
                break;
            }
            case progui::SETTINGS: OpenMenu(menu); menu.page = menu.lastPage = PAGE_SETTINGS; menu.sel = 0; break;
            case progui::CONTROLS: showHelp = true; OpenPadPage(PADS_FLIGHT); break;
            default: break;
        }
    };
    // One frame of the minigames: what is pressed, and how fast time goes until the next one.
    auto playArcade = [&](float step, bool still)
    {
        ArcadeInput in;
        if (botSkill >= 0.0f) in = ArcadeBot(arcade, sim, botSkill, botDice);
        else if (!freeCam.on)
        {
            auto key = [](int a, int b) { return IsKeyPressed(a) || IsKeyPressed(b); };
            const Vector2 left = pad::LeftStick();
            in.press = IsKeyPressed(KEY_SPACE) || pad::Pressed(pad::A);
            in.held = IsKeyDown(KEY_SPACE) || pad::Down(pad::A);
            in.x = ClampF((float)(IsKeyDown(KEY_RIGHT) || IsKeyDown(KEY_D)) - (float)(IsKeyDown(KEY_LEFT) || IsKeyDown(KEY_A)) + left.x, -1.0f, 1.0f);
            in.y = ClampF((float)(IsKeyDown(KEY_UP) || IsKeyDown(KEY_W)) - (float)(IsKeyDown(KEY_DOWN) || IsKeyDown(KEY_S)) + left.y, -1.0f, 1.0f);
            in.arrow = key(KEY_UP, KEY_W) || pad::Pressed(pad::UP) ? 1 : (key(KEY_RIGHT, KEY_D) || pad::Pressed(pad::RIGHT) ? 2 : (key(KEY_DOWN, KEY_S) || pad::Pressed(pad::DOWN) ? 3 : (key(KEY_LEFT, KEY_A) || pad::Pressed(pad::LEFT) ? 4 : 0)));
            if (!in.arrow && sim.handSteer <= 0.0f && (arcade.quick || arcade.game == G_FAULT)) in.arrow = pad::Flick();      // where the stick does not steer
        }
        // Time stands still for a blink after a hit; what is pressed then still counts.
        if (still) { lateInput.press |= in.press; if (in.arrow) lateInput.arrow = in.arrow; return; }
        in.press |= lateInput.press; if (!in.arrow) in.arrow = lateInput.arrow;
        lateInput = ArcadeInput{};
        UpdateArcade(arcade, sim, in, step);
        PlayChime(arcade.sound, arcade.pitch);
        if (arcade.impact > 0.0f)
        {
            Hit(punch, 0.55f * arcade.impact, arcade.hitScore < 20.0f ? -1.6f : 0.4f);
            if (arcade.hitScore < 20.0f) Tap(0.75f * arcade.impact, 0.25f, 0.28f);          // a dull thud, or a crisp click
            else Tap(0.12f, 0.35f + 0.55f * arcade.impact, arcade.hitScore >= 95.0f ? 0.13f : 0.07f);
            if (arcade.verdictT <= 0.0f && arcade.verdictScore >= 75.0f && punch.on && !capturing) punch.freeze = arcade.verdictScore >= 95.0f ? 0.075f : 0.045f;
            if (arcade.hitScore < 20.0f) sim.shake = std::max(sim.shake, 0.45f * arcade.impact);
        }
    };

    // For test pictures: flies to this moment, over the long coasts in one go.
    auto flyOn = [&](double most, bool keep)
    {
        if (most > 1.0 && CanRush(sim) && Rush(sim, keep ? std::min(0.04 * (ToNextEvent(sim) - 16.0) + 30.0, most) : most) > 0.0) { if (keep) record(1.0f); return; }
        UpdateSimulation(sim, 0.01f);
        if (keep) record(0.01f); else trail::Feed(sim);
    };

    if (capturing && !shotProgram.empty() && shotProgram[2] == progui::REPORT)       // a flight for the report, without pictures
    {
        program::Prepare(sim); ResetSimulation(sim); program::Ignite(sim); PlanAnomaly(sim, 5); sim.counting = true; sim.countdown = 1.0f;
        for (long i = 0; i < 2000000 && !program::Over(sim); ++i) { UpdateSimulation(sim, 0.01f); if (CanRush(sim)) Rush(sim, 50.0 + 0.02 * ToNextEvent(sim)); program::News n; if (i % 5 == 0) { program::Run(sim); program::Watch(sim, 0.05f, false, n); } }
        program::Close(sim); openProgram(progui::REPORT); progui::Select(901);
    }

    while (!WindowShouldClose() && !quit)
    {
        // Capture: fly physics-only up to a few seconds before the next shot, so
        // particles and camera have settled without rendering the whole mission.
        if (shotReel && sim.launched && !reelShown)
        {
            while (!((sim.boosterCaught || sim.boosterCrashed || sim.boosterSplashed) && (sim.shipCaught || sim.shipCrashed || sim.shipSplashed)) && sim.missionTime < (MoonMission(sim) ? 400000.0f : 2500.0f) && sim.clock < 4e7)
                flyOn(1e6, true);
            for (int i = 0; i < (OnMars(sim) ? 6000 : 200); ++i) { UpdateSimulation(sim, 0.01f); record(0.01f); }
            sim.shipExplodeEvent = sim.boosterExplodeEvent = false;
            reelShown = true;
            startReel();
            if (getenv("STARSHIP_SHOT_MOVIE")) startFilm();
            else if (reel.on) { const size_t n = (size_t)atoi(getenv("STARSHIP_SHOT_REEL")); if (n < reel.shots.size()) cutTo(n); else endReel(); }
            for (const ReelShot &s : reel.shots) TraceLog(LOG_INFO, "REEL: %s frames %d-%d, %.1f s", s.title, (int)s.from, (int)s.to, (s.to - s.from) * REC_DT / s.speed);
        }
        if (capturing && sim.launched && !sim.separated && getenv("STARSHIP_SHOT_FREE"))      // "height,up,along,tilt,throttle,place": Starship by hand
        {
            float y = 0, up = 0, along = 0, tilt = 0, thr = 0, x = 0;
            sscanf(getenv("STARSHIP_SHOT_FREE"), "%f,%f,%f,%f,%f,%f", &y, &up, &along, &tilt, &thr, &x);
            sim.separated = true; sim.boosterCaught = true; sim.boosterY = 0.0f;
            BeginFreeShip(sim);
            sim.orbY = sim.shipY = y; sim.orbVr = up; sim.orbVt = along; sim.orbS = x; sim.shipPitch = sim.sasHold = tilt; sim.shipThrottle = thr; sim.shipFuel = 55.0f;
        }
        if (capturing && arcade.on && sim.launched && !(shotNext > 0 && getenv("STARSHIP_SHOT_LIVE")))
            while (sim.missionTime < shotTimes[shotNext] - 1.6f)
            {
                playArcade(1.0f / 60.0f, false);
                const int n = std::max(1, (int)ceilf(arcade.rate / 0.6f));
                for (int i = 0; i < n; ++i) { UpdateSimulation(sim, arcade.rate / 60.0f / n); trail::Feed(sim); }
            }
        else if (capturing && sim.launched && !shotReel && !(shotNext > 0 && getenv("STARSHIP_SHOT_LIVE")) && !getenv("STARSHIP_TEST_WATCH"))      // LIVE: after the first picture it runs like the real thing
            while (sim.missionTime < shotTimes[shotNext] - 4.0f) flyOn((double)shotTimes[shotNext] - 4.0 - sim.missionTime, false);

        if (const char *from = capturing && sim.launched && getenv("STARSHIP_TEST_WATCH") ? strchr(getenv("STARSHIP_TEST_WATCH"), (int)44) : nullptr)     // "every,from": looks from there on
            while (sim.missionTime < (float)atof(from + 1)) flyOn(atof(from + 1) - sim.missionTime, false);
        static float testFrom = unseen && getenv("STARSHIP_TEST_FROM") ? (float)atof(getenv("STARSHIP_TEST_FROM")) : 0.0f;       // hidden runs may begin in the middle
        if (testFrom > 0.0f && sim.launched && sim.missionTime > 0.5f) { while (sim.missionTime < testFrom) flyOn((double)testFrom - sim.missionTime, false); testFrom = 0.0f; }

        frametime::Mark(frametime::START);
        if (movie::On() && IsWindowMinimized()) { PollInputEvents(); WaitTime(0.05); continue; }       // nothing to see, nothing to film
        float dt = movie::On() ? movie::Step() : capturing ? shotStep : ClampF(GetFrameTime(), 0, 0.05f);
        telemetrySavedToast = std::max(0.0f, telemetrySavedToast - dt);

        // The window is resizable: everything below uses the live size.
        const int WIDTH = std::max(GetScreenWidth(), 1);
        const int HEIGHT = std::max(GetScreenHeight(), 1);

        // ---------------- INPUT ----------------

        if (!capturing) pad::Update(dt);
        pad::SetSigns(setup.signs);
        pad::SetLever(setup.lever);
        // The whole screen: F11 or Alt+Enter on every page, the button in the menu, or the lists. It stays that way until somebody changes it.
        if (!capturing && (IsKeyPressed(KEY_F11) || ((IsKeyDown(KEY_LEFT_ALT) || IsKeyDown(KEY_RIGHT_ALT)) && IsKeyPressed(KEY_ENTER)))) { setup.full = !setup.full; SaveSetup(setup); }
        if (!capturing && !unseen && setup.full != IsWindowFullscreen()) { WholeScreen(setup.full); setup.full = IsWindowFullscreen(); }
        const bool inFlight = sim.launched || sim.counting;
        // What friends see in Discord. Never from a test, except when it brings its own Discord.
        static const bool mayTell = !capturing && (!unseen || getenv("STARSHIP_TEST_DISCORD"));
        static double told = -1.0;
        if (mayTell && GetTime() - told > 1.0)
        {
            told = GetTime();
            std::string details, state;
            if (setup.discord) { presence::Words(sim, {menu.open, progui::IsOpen(), tunnel::IsOpen(), inFlight, replaying}, details, state); discord::Show(details, state); }
            else discord::Stop();
        }
        const bool menuKeys = menu.open && !capturing, pages = progui::IsOpen() && !capturing;
        curtain = std::max(curtain - 1.5f * dt, 0.0f);
        if (!capturing && pad::Change())
        {
            // Pulled out, or the battery is empty: nobody holds the rocket any more.
            const bool lost = pad::Change() < 0, holding = FreeMission(sim) || sim.challengeOn || arcade.on || sim.boosterManual || (sim.separated && !sim.autoEntry);
            settingText = lost ? "CONTROLLER DISCONNECTED" : "CONTROLLER CONNECTED"; settingToast = 4.0f;
            if (lost && holding && inFlight && !replaying && !sim.paused && !Front()) { sim.paused = true; PauseMissionSounds(missionAudio, true); }
        }
        if (!capturing && !freeCam.on && pad::Used() != IsCursorHidden()) { if (pad::Used()) HideCursor(); else ShowCursor(); }      // no pointer in the picture while the controller is in use
        if (tunnel::IsOpen()) tunnel::Update(dt, menuKeys);
        else if ((menuKeys || pages) && showHelp) {}    // the page about the controls is in front
        else if (menuKeys)
        {
            const MenuResult r = UpdateMenu(menu, setup, missionAudio, inFlight || chosen, dt);
            if (!inFlight) takeBooster();
            if (!inFlight && chosen && !given()) { sim.anomalyMode = setup.failures; sim.boosterPick = setup.boosterPick; sim.shipPick = setup.shipPick; sim.severityPick = setup.severityPick; sim.landing = setup.landing; sim.boosterChance = setup.boosterChance; sim.shipChance = setup.shipChance; }
            if (progui::IsOpen()) { if (menu.page != PAGE_SETTINGS) { menu.open = false; SaveSetup(setup); } }        // only a look at the settings
            else if (!inFlight && sim.planet != setup.planet && !LongMission(sim) && !(chosen && given())) { sim.planet = setup.planet; sim.gravity = PLANETS[sim.planet].g; }
            if (r == MENU_START)
            {
                takeFlight();
                showHelp = false;
                menu.open = false;
                curtain = 1.0f;
                PlayChime(12);
            }
            else if (r == MENU_RESUME) { menu.open = false; if (sim.paused) { sim.paused = false; PauseMissionSounds(missionAudio, false); } }
            else if (r == MENU_PROGRAM) { menu.open = false; openProgram(progui::SAVES); }
            else if (r == MENU_CONTROLS) { showHelp = true; OpenPadPage(PADS_FLIGHT); }
            else if (r == MENU_TUNNEL) tunnel::Open(setup.planet);
            else if (r == MENU_MOVIE)
                {
                    const bool held = sim.paused;
                    startFilm();
                    if (movie::On()) menu.open = false;
                    else if (held) { sim.paused = true; PauseMissionSounds(missionAudio, true); }
                }
            else if (r == MENU_QUIT) quit = true;
        }
        else if (pages)
        {
            programPage(progui::Update(dt, sim, inFlight, false));
            if (!inFlight && !sim.launched) takeBooster();
            if (progui::ShowsRocket() && program::On()) skyOf(program::Get().design.time, program::Get().design.weather);
        }
        else if (movie::On())
        {
            if (IsKeyPressed(KEY_ESCAPE) || pad::Pressed(pad::B)) { if (reel.on) endReel(); finishFilm(false); }
        }
        else if (reel.on && (IsKeyPressed(KEY_S) || pad::Pressed(pad::X))) startFilm();
        else if (reel.on && (IsKeyPressed(KEY_SPACE) || IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_F8) || IsKeyPressed(KEY_Y) || pad::Pressed(pad::A) || pad::Pressed(pad::B) || pad::Pressed(pad::START))) endReel();
        else if ((IsKeyPressed(KEY_ESCAPE) || pad::Pressed(pad::START) || (showHelp && pad::Pressed(pad::B))) && (!capturing || orbitmap::IsOpen()) && !freeCam.on && !quick::IsOpen())      // the free camera handles its own
        {
            if (showHelp) showHelp = false;
            else if (orbitmap::IsOpen()) orbitmap::Open(false);
            else
            {
                if (replaying) { replaying = false; sim = liveBackup; particles.clear(); wreck.clear(); ClearBlasts(blasts); liftoffDone = true; }
                if (!given())
                {
                    if (!LongMission(sim)) setup.planet = sim.planet;
                    setup.failures = sim.anomalyMode;
                }
                if (program::On()) progui::Open(progui::PAUSE); else OpenMenu(menu);
                if (careerT > 0.0f) { menu.page = PAGE_CAREER; menu.sel = std::min(CareerNow() + (CareerEarned() ? 1 : 0), CAREER_FLIGHTS - 1); }
                if (inFlight && !sim.paused) { sim.paused = true; PauseMissionSounds(missionAudio, true); }
            }
        }
        if (menu.open) menu.shown += capturing ? dt : 0.0f;
        if (progui::IsOpen() && capturing) progui::Update(dt, sim, inFlight, true);
        if (menu.open) AnimateMenu(menu, inFlight || chosen, WIDTH, HEIGHT, dt);
        // Aboard the space station the player is a person, not a rocket.
        static station::Visit visit;
        static bool wasAboard = false;
        static const char *shotAboard = capturing ? getenv("STARSHIP_SHOT_ABOARD") : nullptr;         // "x,y,z,yaw,pitch"
        if (shotAboard && sim.orbit == ORB_STATION && sim.orbitT > 2.5f) sim.aboard = true;
        const bool within = sim.aboard && sim.orbit == ORB_STATION && !replaying && !reel.on && !reelCut && !movie::On();
        if (within && !wasAboard) { station::Enter(visit, sim.planet == 2); curtain = 1.0f; orbitmap::Open(false); if (freeCam.on) CloseFreeCam(freeCam); timeScale = 1.0f; }
        wasAboard = within || (wasAboard && sim.aboard);
        const bool gate = !menuKeys && !pages, photo = freeCam.on && freeCam.photo;
        const bool afloat = within && gate && !Front() && !freeCam.on && !showHelp && !quick::IsOpen();
        const bool filming = reel.on || reelCut || movie::On();      // the reel runs by itself; the key that ends it does nothing else
        // In the minigame flight the keys belong to the games; the autopilot does the rest.
        const bool gaming = arcade.on && inFlight && !replaying && !arcade.finished;
        auto Theirs = [&](int k)
        {
            for (int g : {KEY_SPACE, KEY_T, KEY_B, KEY_V, KEY_N, KEY_Z, KEY_X, KEY_L, KEY_H, KEY_I, KEY_K, KEY_COMMA, KEY_PERIOD, KEY_F9, KEY_TAB, KEY_LEFT_BRACKET, KEY_RIGHT_BRACKET,
                          KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT, KEY_W, KEY_A, KEY_S, KEY_D}) if (k == g) return !freeCam.on;
            return false;
        };
        auto Taken = [&](int k)       // by the free camera or photo mode, or by whoever floats around in the station
        {
            if (within && !freeCam.on) return !(k == KEY_U || k == KEY_F1 || k == KEY_F2 || k == KEY_F5 || k == KEY_F6 || k == KEY_F11 || k == KEY_F12 || k == KEY_MINUS || k == KEY_EQUAL || k == KEY_ZERO || k == KEY_LEFT_ALT || k == KEY_ENTER);
            if (!freeCam.on) return false;
            if (photo) return !(k == KEY_U || k == KEY_F2 || k == KEY_F5 || k == KEY_F11 || k == KEY_M || k == KEY_J || k == KEY_ZERO || k == KEY_F10);
            return k == KEY_F || k == KEY_C || k == KEY_LEFT_SHIFT || k == KEY_LEFT_CONTROL || k == KEY_F12;
        };
        // The quick menu of the controller presses the keys for it.
        const bool quickOpen = quick::IsOpen() && !capturing;
        quick::Ask asked;
        if (quickOpen && (!gate || filming || freeCam.on || showHelp)) quick::Open(false);
        else if (quickOpen) asked = quick::Update(sim, setup, missionAudio, quickFacts());
        auto Pressed = [&](int k) { return gate && !Taken(k) && !(gaming && Theirs(k)) && (!filming || k == KEY_U || k == KEY_F2 || k == KEY_F5 || k == KEY_F11) && (quickOpen ? asked.key == k : IsKeyPressed(k)); };
        auto Down = [&](int k) { return gate && !quickOpen && !Taken(k) && !(gaming && Theirs(k)) && IsKeyDown(k); };
        // Controller: the same rules. The free camera uses all of its buttons.
        const bool padFlies = gate && !filming && !freeCam.on && !showHelp && !capturing && !quickOpen;
        auto Button = [&](pad::Button b)
        {
            if (within && b != pad::BACK && b != pad::START) return false;
            if (gaming && b != pad::Y && b != pad::BACK && b != pad::R3 && b != pad::START && !(b == pad::X && arcade.practised)) return false;
            return padFlies && pad::Pressed(b);
        };
        const Vector2 stick = padFlies && !within ? pad::LeftStick() : Vector2{0, 0};
        const bool byHand = FreeMission(sim) && !replaying && (!sim.separated || sim.orbit == ORB_FREE);

        if (showHelp && pad::Used() && !capturing) TurnPadPage();
        if ((menuKeys || pages) && showHelp && (pad::Pressed(pad::B) || pad::Pressed(pad::START) || IsKeyPressed(KEY_F1) || IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_DOWN))) showHelp = false;
        if (Pressed(KEY_F1) || Pressed(KEY_SLASH))
            showHelp = !showHelp;
        if (Pressed(KEY_F2)) render::SetQuality((render::Quality() + 1) % 3);
        const bool mapOpen = orbitmap::IsOpen();
        // Buttons with more than one meaning. pad_hints.cpp tells the player the same.
        const bool flownOut = WholeFlight(sim) && !program::On() && !arcade.on && CareerNow() < 0 && inFlight && !replaying && std::min(shipMsgTime, boosterMsgTime) > 2.5f && (!OnMars(sim) || SinceMars(sim) > MARS_DONE);
        const bool drill = setup.drill >= 0 && FreeMission(sim) && !program::On();
        // A flight of a space program: when it is over, its books are waiting.
        static float overT = 0.0f;
        const bool flownHere = program::On() && program::Now().on && !replaying && !reel.on;
        overT = flownHere && program::Over(sim) ? overT + dt : 0.0f;
        const bool toBooks = flownHere && overT > 2.2f && !Front() && !sim.paused && !freeCam.on && !mapOpen && !showHelp;
        if (flownHere && !Front())
        {
            const bool typed = !quickOpen;
            if (asked.key == quick::PROGRAM_SAVE || (typed && Pressed(KEY_F5))) quickSave();
            else if (asked.key == quick::PROGRAM_BALL) progui::ShowBall(!progui::BallOn());
            else if (asked.key == quick::PROGRAM_LOAD || (typed && Pressed(KEY_F9))) quickLoad();
            else if (Pressed(KEY_R)) { if (!sim.paused && inFlight) { sim.paused = true; PauseMissionSounds(missionAudio, true); } progui::Open(progui::PAUSE); }
        }
        const bool runsNow = flownHere && !Front() && !sim.paused && !freeCam.on && program::NewHere(sim) > 0;
        if (runsNow && (within || Pressed(KEY_E) || asked.key == quick::PROGRAM_RUN || Button(pad::L3))) program::Run(sim);
        else if (flownHere && !Front() && !sim.paused && !freeCam.on && (Pressed(KEY_E) || asked.key == quick::PROGRAM_RUN)) { settingText = "NOTHING NEW TO MEASURE HERE"; settingToast = 2.0f; }
        const bool booksNow = toBooks && ((Pressed(KEY_ENTER) && !Down(KEY_LEFT_ALT) && !Down(KEY_RIGHT_ALT)) || Pressed(KEY_SPACE) || Button(pad::A));
        if (booksNow) finishProgram();
        const bool landMore = landingKept && FreeMission(sim) && !given() && !replaying && !reel.on && !Front() && cardT < 0.0f && (sim.shipCaught || sim.shipCrashed || sim.shipSplashed) && shipMsgTime > 0.8f;
        const bool handsOffer = PadHandsOffer(sim) && !replaying && !gaming && !flownOut;
        const bool padBooster = sim.boosterManual && !byHand && !sim.challengeOn && !gaming && !replaying && sim.launched && !(sim.boosterCaught || sim.boosterCrashed || sim.boosterSplashed) && (!sim.separated || (autoFrame ? watching != 2 : followBooster) || sim.autoEntry);
        const bool padShip = !padBooster && !byHand && !gaming && !replaying && sim.separated && !sim.autoEntry && !sim.shipAutoland && !sim.challengeOn && sim.orbit == ORB_NONE && !(sim.shipCaught || sim.shipCrashed || sim.shipSplashed);
        // The rocket somebody flies by hand stays in the picture: 1 Super Heavy, 2 Starship.
        const bool nobody = byHand || gaming || replaying || sim.challengeOn || !sim.separated;
        const int flown = nobody ? 0 : sim.boosterManual && !(sim.boosterCaught || sim.boosterCrashed || sim.boosterSplashed) ? 1 : !sim.autoEntry && !sim.shipAutoland && sim.orbit == ORB_NONE && !(sim.shipCaught || sim.shipCrashed || sim.shipSplashed) ? 2 : 0;
        const bool padZoom = !(StaticFire(sim) && sim.counting) && !padBooster && !padShip && !gaming && !(byHand && sim.launched) && !(sim.challengeOn && !replaying) && !(sim.orbit == ORB_TOUCHDOWN && !sim.autoEntry);
        if (!program::On() && asked.key == quick::TIME_OF_DAY) for (int i = 0; i < (asked.by > 0 ? 1 : 3); ++i) CycleTimeOfDay();
        if (!program::On() && asked.key == quick::WEATHER) for (int i = 0; i < (asked.by > 0 ? 1 : 3); ++i) CycleWeather();
        if (asked.key == quick::VOLUME) SetMissionVolume(missionAudio, missionAudio.volume + 0.1f * asked.by, false);
        if (asked.key == quick::BUTTONS) { showHelp = true; OpenPadPage(gaming ? PADS_GAMES : (byHand || sim.challengeOn || padShip || padBooster ? PADS_BY_HAND : PADS_FLIGHT)); }
        if (asked.key == quick::SIGNS) setup.signs = (setup.signs + pad::SIGN_SETS + asked.by) % pad::SIGN_SETS;
        if (asked.key == quick::BAR) setup.bar = !setup.bar;
        if (asked.key == quick::HELPING) { setup.help = NextHelp(byHand && sim.separated ? (!sim.help ? HELP_NONE : sim.helpLight ? HELP_LIGHT : HELP_FULL) : setup.help, asked.by); if (byHand && sim.separated) HelpSwitch(sim, setup.help != HELP_NONE, setup.help == HELP_LIGHT); SaveSetup(setup); }
        if (asked.key == quick::SHAKING) { setup.shake = (setup.shake + SHAKE_LEVELS + asked.by) % SHAKE_LEVELS; Tap(0.7f * ShakeForce(setup.shake), 0.4f * ShakeForce(setup.shake), 0.35f); }
        if (asked.key == quick::MOVIE) startFilm();
        if (asked.key == quick::UPSCALE) setup.upscale = (setup.upscale + render::UPSCALES + asked.by) % render::UPSCALES;
        if (asked.key == quick::SCORE) { setup.score = (setup.score + SCORES + asked.by) % SCORES; SetScore(setup.score); }
        if (asked.key == quick::LEVER) setup.lever = (setup.lever + LEVERS + asked.by) % LEVERS;
        if (asked.key == KEY_F11) setup.full = !setup.full;
        if (asked.key == quick::LEVER || asked.key == KEY_F11 || asked.key == quick::SIGNS || asked.key == quick::BAR || asked.key == quick::SHAKING || asked.key == quick::UPSCALE || asked.key == quick::SCORE) SaveSetup(setup);
        if (Button(pad::BACK)) quick::Open(true);
        if (Pressed(KEY_F3) || (Button(pad::DOWN) && !mapOpen))
        {
            const bool first = !showAero && !showDetails;
            showDetails = showAero; showAero = first; aeroKnown = true;
        }
        if (!aeroKnown && !capturing && sim.launched && !sim.separated && !arcade.on && !Front() && !reel.on && sim.missionTime > 4.5f)
        {
            aeroKnown = true;
            if (AirOf(sim) > 0.0f) { settingText = pad::Say("{<DOWN>|F3}: SEE WHAT THE AIR DOES"); settingToast = 4.0f; }
        }

        // C: into the cockpit, and back to where the camera was.
        static CameraView before = VIEW_ORBIT;
        if (Pressed(KEY_C) && !mapOpen)
        {
            if (view == VIEW_COCKPIT) view = before; else { before = view; view = VIEW_COCKPIT; }
            cutOff = true; settingText = ViewName(view); settingToast = 1.6f;
        }
        for (int k = 0; k < VIEW_COCKPIT; ++k)
            if (Pressed(KEY_ONE + k)) { view = (CameraView)k; cutOff = true; orbitmap::Open(false); if (freeCam.on) CloseFreeCam(freeCam); }
        static bool borrowed = false;           // the right stick took the camera from the director: R3 gives it back
        auto turnView = [&](int by) { view = (CameraView)((view + VIEW_COUNT + by) % VIEW_COUNT); cutOff = true; borrowed = false; settingText = ViewName(view); settingToast = 1.6f; };
        if (Button(pad::Y) && mapOpen) orbitmap::Open(false);
        else if (Button(pad::Y) || (Button(pad::RIGHT) && !sim.launched)) turnView(1);
        if (Button(pad::LEFT) && !mapOpen) turnView(-1);
        if (asked.key == quick::NEXT_VIEW) { orbitmap::Open(false); turnView(asked.by); }
        if (padFlies && padZoom && !mapOpen && !within) cam.zoom = ClampF(cam.zoom + (pad::LeftTrigger() - pad::RightTrigger()) * 45.0f * dt, -25.0f, 90.0f);

        if (Pressed(KEY_U)) SetMissionVolume(missionAudio, missionAudio.volume, !missionAudio.muted);
        if (Down(KEY_MINUS)) SetMissionVolume(missionAudio, missionAudio.volume - 0.6f * dt, false);
        if (Down(KEY_EQUAL)) SetMissionVolume(missionAudio, missionAudio.volume + 0.6f * dt, false);


        if (booksNow) {}
        else if (Pressed(KEY_SPACE) || Button(pad::A))
        {
            if (program::On() && StaticFire(sim) && sim.fireDone) {}                       // one fire, one flight
            else if (StaticFire(sim) && sim.fireDone && sim.boosterThrottle > 0.0f) {}         // still winding down
            else if (!sim.launched && !sim.counting) { if (StaticFire(sim) && sim.fireDone) resetFlight(); startCountdown(); }
            else if (landMore && !sim.paused) { landAgain(); curtain = 1.0f; }
            else if (byHand && sim.launched && sim.separated && !sim.paused && !sim.shipCrashed)
            {
                if (HelpSwitch(sim, !sim.help, setup.help == HELP_LIGHT)) { settingText = pad::Say(sim.help && sim.helpLight ? "LIGHT HELP: IT KEEPS THE BALANCE, YOU FLIP {<B>|H} AND BURN {<RT>|UP}" : sim.help ? "LANDING HELP ON: YOU STEER, IT KEEPS THE BALANCE" : "LANDING HELP OFF: ALL YOURS NOW"); settingToast = 3.0f; PlayChime(sim.help ? 12 : 11); }
            }
            else if (byHand && sim.launched && !sim.separated && !sim.paused) Separate(sim);
            else if (Button(pad::A) && !replaying && !sim.paused && !sim.challengeOn && sim.launched)     // the controller has no T key
            {
                if (sim.orbit != ORB_NONE) OrbitAction(sim);
                else if (OnMars(sim)) { if (SinceMars(sim) > 3.0f && SinceMars(sim) < MARS_LATER - 1.0f) sim.landClock = sim.clock - (MARS_LATER - 1.0); }
                else if (!sim.separated) Separate(sim);
            }
        }

        // The end of a flight of the career: first the points, then the stars, then the next one.
        const float starsWait = sim.challenge != CHALLENGE_NONE ? 6.0f : (OnMars(sim) ? 0.0f : 3.2f), starsT = careerT - starsWait;
        if (careerT > 1.0f && ((Pressed(KEY_ENTER) && !Down(KEY_LEFT_ALT) && !Down(KEY_RIGHT_ALT)) || Button(pad::A)))
        {
            if (starsT < 0.0f) careerT = starsWait;
            else if (CareerEarned() && CareerNow() + 1 < CAREER_FLIGHTS)
            {
                setup.career = CareerNow() + 1; setup.daily = false; setup.race = -1;
                setup.mission = CareerOf(setup.career).mission; setup.challenge = CareerOf(setup.career).challenge; setup.only = -1;
                takeFlight();
            }
        }

        // A flight somebody else can race against: it goes on the clipboard as a file.
        const bool mayBeSent = race::CanSend() && challengeT > 3.0f && careerT <= 0.0f && !replaying && !reel.on;
        if (mayBeSent && !Front() && ((Pressed(KEY_ENTER) && !Down(KEY_LEFT_ALT) && !Down(KEY_RIGHT_ALT)) || Button(pad::A))) PlayChime(race::Send(!unseen && !capturing) ? 12 : 8);
        // And one that comes in, dropped on the window.
        if (IsFileDropped())
        {
            FilePathList files = LoadDroppedFiles();
            int got = 0;
            for (unsigned i = 0; i < files.count && i < 20; ++i) got += race::Take(files.paths[i]) >= 0;
            UnloadDroppedFiles(files);
            const std::string from = got ? race::Of(0).name : "";
            settingText = !got ? "THAT IS NOT A RACE" : inFlight ? TextFormat("RACE AGAINST %s: IT IS IN THE MENU, UNDER MINIGAMES", from.c_str()) : TextFormat("RACE AGAINST %s", from.c_str());
            settingToast = 5.0f;
            PlayChime(got ? 12 : 8);
            if (got && !inFlight) { OpenRaces(menu); showHelp = false; }
        }

        // F4: booster failures off / random / every flight. F5: music.
        if (Pressed(KEY_F4) && !replaying && !given())
        {
            sim.anomalyMode = (sim.anomalyMode + 1) % ANOMALY_MODES;
            settingText = std::string("FAILURES: ") + AnomalyModeName(sim.anomalyMode) + pad::Say("{|  (F4)}");
            setup.failures = sim.anomalyMode;
            SaveSetup(setup);
            if (sim.launched || sim.counting)
            {
                // What has already broken stays broken.
                if (sim.anomalyMode == ANOMALIES_OFF && !sim.anomalyActive && !sim.shipAnomalyActive) sim.anomaly = sim.shipAnomaly = 0;
                else settingText += "   FROM THE NEXT FLIGHT";
            }
            settingToast = 2.5f;
        }
        if (Pressed(KEY_F9) && program::On())
        {
            if (quickOpen && !replaying)            // only out of the quick menu: the key itself brings the quicksave back
            {
                if (!program::Knows(program::T_ARMS)) settingText = "THE TOWER NEEDS CATCH ARMS FIRST: SEE THE RESEARCH LAB";
                else { sim.landing = (sim.landing + 1) % LANDING_PLANS; settingText = std::string("LANDING: ") + LandingName(sim.landing); }
                settingToast = 3.0f;
            }
        }
        else if (Pressed(KEY_F9) && !replaying)
        {
            sim.landing = setup.landing = (sim.landing + 1) % LANDING_PLANS;
            SaveSetup(setup);
            settingText = std::string("LANDING: ") + LandingName(sim.landing) + pad::Say("{|  (F9)}");
            if (sim.boosterDivert && sim.landing != LANDING_SEA && !sim.boosterSplashed && !sim.boosterCrashed) settingText += "   BIG RUZ IS ALREADY ON ITS WAY TO THE SEA";
            settingToast = 3.0f;
        }
        if (Pressed(KEY_F5) && (!program::On() || quickOpen))
        {
            missionAudio.musicOn = !missionAudio.musicOn;
            settingText = pad::Say(missionAudio.musicOn ? "MUSIC ON{|  (F5)}" : "MUSIC OFF{|  (F5)}");
            settingToast = 2.5f;
        }
        if (Pressed(KEY_F7))
        {
            streamView = !streamView;
            settingText = pad::Say(streamView ? "STREAM VIEW ON{|  (F7)}" : "STREAM VIEW OFF{|  (F7)}");
            settingToast = 2.5f;
        }
        if (Pressed(KEY_F6))
        {
            missionAudio.voiceOn = !missionAudio.voiceOn;
            settingText = pad::Say(missionAudio.voiceOn ? "MISSION CONTROL ON{|  (F6)}" : "MISSION CONTROL OFF{|  (F6)}");
            settingToast = 2.5f;
        }
        settingToast = std::max(0.0f, settingToast - dt);

        if (Pressed(KEY_T) && !replaying && !sim.paused)
        {
            if (sim.orbit != ORB_NONE) OrbitAction(sim);
            else if (OnMars(sim)) { if (SinceMars(sim) > 3.0f && SinceMars(sim) < MARS_LATER - 1.0f) sim.landClock = sim.clock - (MARS_LATER - 1.0); }     // on to what gets built
            else if (sim.launched || !byHand) Separate(sim);
        }

        if (Pressed(KEY_P) || (Button(pad::A) && (sim.paused || replaying)))
        {
            if (replaying) replayPaused = !replayPaused;
            else if (sim.launched || sim.counting)
            {
                sim.paused = !sim.paused;
                PauseMissionSounds(missionAudio, sim.paused);
            }
        }

        if (program::On()) {}
        else if (Pressed(KEY_R) || (Button(pad::X) && (challengeT > 2.5f || careerT > 0.0f || arcade.practised || flownOut)))
        {
            const bool again = arcade.on && arcade.only >= 0;
            resetFlight();
            if (again) startCountdown();
            if (drill) { startDrill(); curtain = 1.0f; }
            if (freeCam.on) freeCam.ride = false;
        }

        // M: the orbit map in flight. On the pad, in the free camera and with Alt the time of day.
        {
            const bool alt = Down(KEY_LEFT_ALT) || Down(KEY_RIGHT_ALT), flying = sim.launched && !freeCam.on;
            if (Pressed(KEY_M) && (alt || !flying) && program::On()) { settingText = "THE TIME OF DAY IS PLANNED IN THE ASSEMBLY HALL"; settingToast = 2.5f; }
            else if (Pressed(KEY_M) && (alt || !flying)) CycleTimeOfDay();
            else if ((Pressed(KEY_M) || Button(pad::RIGHT)) && flying) orbitmap::Open(!mapOpen);
        }
        if (Pressed(KEY_J) && program::On()) { settingText = "THE WEATHER IS PLANNED IN THE ASSEMBLY HALL"; settingToast = 2.5f; }
        else if (Pressed(KEY_J)) CycleWeather();

        if (Pressed(KEY_G) && !inFlight && (LongMission(sim) || given())) { settingText = race::Now() ? "A RACE IS FLOWN WHERE IT WAS FLOWN BEFORE" : DailyNow() ? "TODAY'S FLIGHT STAYS WHERE IT IS" : CareerNow() >= 0 ? "THIS FLIGHT STARTS ON THE EARTH" : (MoonMission(sim) ? "THE MOON MISSION STARTS ON THE EARTH" : "THE MARS MISSION STARTS ON THE EARTH"); settingToast = 2.5f; }
        else if (Pressed(KEY_G) && !inFlight)
        {
            sim.planet = (sim.planet + 1) % PLANET_COUNT;
            sim.gravity = PLANETS[sim.planet].g;
            setup.planet = sim.planet;
        }

        const bool coasting = (sim.orbit == ORB_COAST_UP || sim.orbit == ORB_WAIT || (sim.orbit == ORB_ENTRY && sim.shipY > EntryTop(sim.planet) + 1000.0f) ||
                                (sim.orbit == ORB_FREE && sim.shipY > EntryTop(sim.planet) + 500.0f && sim.shipThrottleActual < 0.02f && fabsf(sim.shipSteer) < 0.05f) || CanRush(sim)) &&
                              (sim.boosterCaught || sim.boosterCrashed || sim.boosterSplashed);
        const int fastest = !(coasting || replaying) ? FAST_INDEX : (!replaying && CanRush(sim) ? TRAVEL_SCALE_COUNT : TIME_SCALE_COUNT) - 1;
        if ((Pressed(KEY_COMMA) || Button(pad::LB)) && timeIndex > 0) timeIndex--;
        if ((Pressed(KEY_PERIOD) || Button(pad::RB)) && timeIndex < fastest) timeIndex++;
        if (timeIndex > fastest) timeIndex = fastest == FAST_INDEX ? 2 : fastest;      // something is about to happen
        timeScale = TIME_SCALES[timeIndex];

        if ((Pressed(KEY_TAB) || (Button(pad::X) && challengeT <= 0.0f && !handsOffer)) && sim.separated)
        {
            followBooster = !(autoFrame ? watching != 2 : followBooster);        // away from the one in the picture
            autoFrame = false;
        }

        if (Pressed(KEY_F))
            autoFrame = !autoFrame;

        const bool resetView = Pressed(KEY_HOME) || (mapOpen && Pressed(KEY_C)) || Button(pad::R3);
        if (resetView && !mapOpen)
        {
            ResetCamera(cam);
            if (borrowed && view == VIEW_ORBIT) view = VIEW_DIRECTOR;
            borrowed = false;
        }

        // The triggers and a throttle somebody flies by hand.
        bool levered = false;
        auto Triggers = [&](float &ask, float rate, bool other)
        {
            if (!padFlies || !pad::Here() || pad::Away() || sim.paused) return;           // nobody holds it: it stays where it is
            levered = true;
            if (setup.lever == LEVER_DIRECT) TurnLever(lever, ask, pad::RightTrigger(), pad::LeftTrigger(), other, dt);
            else ask = ClampF(ask + rate * (pad::RightTrigger() - pad::LeftTrigger()) * dt, 0.0f, 1.0f);
        };
        if (byHand && sim.launched && !sim.paused)
        {
            float &ask = sim.separated ? sim.shipThrottle : sim.boosterThrottleCmd;
            const bool helped = sim.separated && sim.help;           // then the triggers are orders, not the throttle itself
            if (Pressed(KEY_Z) && !helped) ask = 1.0f;
            if (Pressed(KEY_X) && !helped) ask = 0.0f;
            const float up = (float)(Down(KEY_UP) || Down(KEY_LEFT_SHIFT)) - (float)(Down(KEY_DOWN) || Down(KEY_LEFT_CONTROL));
            sim.helpPush = ClampF(up + (padFlies ? pad::RightTrigger() - pad::LeftTrigger() : 0.0f), -1.0f, 1.0f);
            if (!helped)
            {
                ask = ClampF(ask + 0.8f * up * dt, 0.0f, 1.0f);
                Triggers(ask, 0.8f, up != 0.0f || Pressed(KEY_Z) || Pressed(KEY_X));
            }
            if ((Pressed(KEY_H) || Button(pad::B)) && helped && sim.helpLight)
            {
                if (HelpFlipNow(sim)) PlayChime(9);
                else if (!sim.helpFlip) { settingText = "TOO HIGH TO FLIP: LET IT FALL"; settingToast = 2.0f; }
            }
            else if ((Pressed(KEY_H) || Button(pad::B)) && helped) { settingText = pad::Say("THE LANDING HELP KEEPS THE BALANCE     {<A>|SPACE}: FLY WITHOUT IT"); settingToast = 3.0f; }
            else if (Pressed(KEY_H) || Button(pad::B))
            {
                sim.sas = (sim.sas + 1) % SAS_MODES;
                sim.sasHold = sim.separated ? sim.shipPitch : sim.boosterRotation;
                settingText = std::string("STABILITY: ") + SasName(sim.sas);
                settingToast = 2.0f;
            }
            if (Pressed(KEY_L) || Button(pad::L3)) { settingText = HandToAutopilot(sim); settingToast = 4.0f; }
            if (sim.separated && sim.orbit == ORB_FREE && !sim.shipCrashed && !sim.shipCatching && !sim.shipCaught && !sim.shipSplashed)
            {
                const float vy = (float)sim.orbVr, height = OrbitHeight(sim);
                lastDown = -vy; lastSide = fabsf((float)sim.orbVt); lastTilt = fabsf(sim.shipPitch);
                // It comes home: the help takes hold by itself, once. Not at the top of the way into an orbit.
                const bool home = vy < -0.5f && sim.orbitLow < (AirOf(sim) > 0.0f ? EntryTop(sim.planet) : 0.0f) && (height <= 0.0f || sim.orbitHigh < 0.6f * height || sim.shipY < EntryTop(sim.planet));
                if (setup.help && home && !sim.help && !sim.helpTouched && sim.orbitT > 2.0f && HelpSwitch(sim, true, setup.help == HELP_LIGHT))
                {
                    settingText = pad::Say(sim.helpLight ? "LIGHT HELP IS ON: IT KEEPS THE BALANCE, YOU FLIP {<B>|H} AND BURN {<RT>|UP}" : "LANDING HELP IS ON: YOU STEER, IT KEEPS THE BALANCE     {<A>|SPACE}: OFF"); settingToast = 5.0f; PlayChime(12);
                }
                // Where trying again begins: about half a minute before the ground.
                if (vy > 5.0f && sim.shipY > 150.0f) landingNew = true;
                if (home && vy < -1.0f && (landingNew || !landingKept || sim.shipY > -35.0f * vy)) { landingFrom = sim; landingFrames = frames.size(); landingKept = true; landingNew = false; }
            }
        }
        else if (StaticFire(sim) && sim.counting && !sim.paused && sim.countdown < 0.6f)        // the lever is all there is
        {
            timeIndex = 2;
            if (capturing) sim.boosterThrottleCmd = FireGoal(sim.fireT + 0.18f) + 0.03f * sinf(1.7f * sim.fireT);
            else FireThrottle(sim, (float)(Down(KEY_UP) || Down(KEY_LEFT_SHIFT)) - (float)(Down(KEY_DOWN) || Down(KEY_LEFT_CONTROL)) + (padFlies && fabsf(pad::LeftStick().y) > 0.15f ? pad::LeftStick().y : 0.0f), padFlies ? pad::RightTrigger() : 0.0f, dt);
        }
        else if (Pressed(KEY_X) && !byHand && !sim.challengeOn && sim.separated && !sim.shipCrashed && !MoonFlight(sim) && !MarsFlight(sim))
            sim.shipEngineCutoff = !sim.shipEngineCutoff;

        if (Pressed(KEY_Z) && !byHand && !sim.challengeOn && sim.separated && !sim.boosterCaught && !sim.boosterCrashed)
            sim.boosterEngineCutoff = !sim.boosterEngineCutoff;

        if (Pressed(KEY_L) && !FreeMission(sim) && !sim.challengeOn && sim.separated)
            sim.shipAutoland = !sim.shipAutoland;

        // F8: the highlights of this flight so far.
        if (Pressed(KEY_F8) && sim.launched && !sim.paused) { if (sim.boosterCaught && sim.shipCaught) reelShown = true; startReel(); }

        // Y: replay camera on / off.
        if (Pressed(KEY_Y) || (replaying && Button(pad::B)))
        {
            if (replaying)
            {
                replaying = false;
                sim = liveBackup;
                particles.clear();
                liftoffDone = true;
            }
            else if (frames.size() > 30)
            {
                liveBackup = sim;
                StopMissionSounds(missionAudio);
                replaying = true;
                replayPaused = false;
                replayT = 0.0f;
                rpShipCrashed = false;
                rpBoosterCrashed = false;
                splashAge = 99.0f;
                wreck.clear();
                HushVoice();
                particles.clear();
                mecha = MechaState{};
                liftoffDone = false;
                sim = frames[0];
            }
        }

        // O: export the recorded flight telemetry to CSV for external analysis.
        if (Pressed(KEY_O) && !frames.empty())
        {
            std::ofstream csv("flight_telemetry.csv", std::ios::out | std::ios::trunc);
            if (csv)
            {
                csv << "mission_time,stack_altitude,stack_velocity,ship_altitude,ship_velocity,"
                       "booster_altitude,booster_velocity,ship_fuel,booster_fuel,ship_pitch,"
                       "booster_phase,ship_score,booster_score\n";
                for (const Simulation& f : frames)
                {
                    csv << f.missionTime << ',' << f.stackY << ',' << f.stackVelocity << ','
                        << f.shipY << ',' << f.shipVelocity << ','
                        << f.boosterY << ',' << f.boosterVelocity << ','
                        << f.shipFuel << ',' << f.boosterFuel << ','
                        << f.shipPitch << ',' << PhaseName(f.boosterPhase) << ','
                        << f.shipScore << ',' << f.boosterScore << '\n';
                }
                telemetrySavedToast = 2.5f;
            }
        }

        // V: automatic re-entry on/off.  N: manual flip / belly-flop (auto off only).
        if ((Pressed(KEY_V) || (handsOffer && Button(pad::X))) && !byHand && !sim.challengeOn)
            sim.autoEntry = !sim.autoEntry;

        if ((Pressed(KEY_N) || Button(pad::B)) && !byHand && !replaying && sim.separated && !sim.autoEntry && sim.orbit == ORB_NONE)
            sim.shipPitchTarget = (sim.shipPitchTarget < 0.1f) ? BELLY_PITCH : 0.0f;

        // Steering (X axis) and lateral assist
        // The stick is not the rudder itself: soft is fine in the middle, sharp is all there at once. Keys swell up instead of jumping.
        {
            static float keys = 0.0f;
            const float held = ClampF((float)Down(KEY_RIGHT) - (float)Down(KEY_LEFT), -1.0f, 1.0f), swell[STEERINGS] = {3.2f, 7.0f, 60.0f};
            keys = held == 0.0f ? 0.0f : ClampF(keys * held < 0.0f ? 0.0f : keys + held * swell[setup.steer] * dt, -1.0f, 1.0f);
            sim.shipSteer = ClampF(keys + SteerCurve(padBooster ? 0.0f : stick.x, setup.steer), -1.0f, 1.0f);
        }
        // The third dimension: the stick up and down, or W and S, lean it away from the viewer and back.
        const bool hands = (byHand || (sim.challengeOn && !WholeFlight(sim)) || flown) && !gaming && !replaying && sim.launched;
        float across = 0.0f;
        cam.steers = hands;
        {
            static float keys = 0.0f;
            const float held = hands ? (float)Down(KEY_S) - (float)Down(KEY_W) : 0.0f, swell[STEERINGS] = {3.2f, 7.0f, 60.0f};
            keys = held == 0.0f ? 0.0f : ClampF(keys * held < 0.0f ? 0.0f : keys + held * swell[setup.steer] * dt, -1.0f, 1.0f);
            if (hands) across = ClampF(keys + SteerCurve(-stick.y, setup.steer), -1.0f, 1.0f);
            // Never while somebody steers.
            int &quarter = SteerQuarter();
            const float yaw = view == VIEW_ORBIT ? cam.yaw + cam.round : 0.0f;
            if (!hands) quarter = 0;
            else if (fabsf(across) < 0.02f && fabsf(sim.shipSteer) < 0.02f && fabsf(stick.x) < 0.02f && fabsf(remainderf(yaw - quarter * MY_PI * 0.5f, 2.0f * MY_PI)) > 1.02f) quarter = (int)roundf(yaw / (MY_PI * 0.5f)) & 3;
        }
        auto turned = [&](float &along)
        {
            const float a = SteerQuarter() * MY_PI * 0.5f, x = along * cosf(a) + across * sinf(a), z = -along * sinf(a) + across * cosf(a);
            along = x; across = z;
        };
        static const bool lander = (capturing || unseen) && getenv("STARSHIP_TEST_LAND");        // tests: somebody who flies to the tower with the landing help
        if (lander && sim.challengeOn) { sim.lateralAssist = true; if (sim.challenge == CHALLENGE_BOOSTER) sim.boosterManual = false; else sim.autoEntry = sim.shipAutoland = true; }
        if (lander && byHand && sim.help) { sim.shipSteer = ClampF(-0.35f * sim.shipX, -1.0f, 1.0f); sim.helpPush = sim.helpStep == HELP_BACK || sim.helpStep == HELP_SLOW ? 1.0f : 0.0f; }
        sim.shipLift = ClampF((Down(KEY_UP) ? 1.0f : 0.0f) - (Down(KEY_DOWN) ? 1.0f : 0.0f) + (sim.challengeOn ? 0.0f : stick.y), -1.0f, 1.0f);
        const float pulled = !padFlies ? 0.0f : setup.lever == LEVER_DIRECT ? LeverPull(pad::RightTrigger()) - LeverPull(pad::LeftTrigger()) : (float)pad::Down(pad::RT) - (float)pad::Down(pad::LT);
        if (sim.challengeOn) sim.shipLift = ClampF(sim.shipLift + pulled, -1.0f, 1.0f);
        const bool landByHand = sim.orbit == ORB_TOUCHDOWN && !sim.autoEntry;               // on the Moon: arrows up and down are the engine
        if (landByHand) sim.shipLift = ClampF(sim.shipLift + pulled, -1.0f, 1.0f);
        const bool flyBooster = sim.challenge == CHALLENGE_BOOSTER && sim.challengeOn;     // arrow keys go to Super Heavy

        sim.thrustKey = sim.challengeOn || landByHand ? sim.shipLift : 0.0f;
        sim.boosterSteer = 0.0f;
        if (Down(KEY_RIGHT_BRACKET)) sim.boosterSteer += 1.0f;
        if (Down(KEY_LEFT_BRACKET)) sim.boosterSteer -= 1.0f;
        if (padBooster) sim.boosterSteer = ClampF(sim.boosterSteer + stick.x, -1.0f, 1.0f);
        if (flyBooster) { sim.boosterSteer = ClampF(sim.boosterSteer + sim.shipSteer, -1.0f, 1.0f); sim.shipSteer = 0.0f; }

        if (Pressed(KEY_H) && !FreeMission(sim) && !sim.challengeOn)
            sim.lateralAssist = !sim.lateralAssist;

        // B: booster autopilot <-> manual.  I / K: booster throttle.
        if (Pressed(KEY_B) && !byHand && !sim.challengeOn)
        {
            sim.boosterManual = !sim.boosterManual;
            sim.boosterThrottleCmd = sim.boosterThrottle;
        }

        if (sim.boosterManual)
        {
            if (Down(KEY_I)) sim.boosterThrottleCmd += 0.7f * dt;
            if (Down(KEY_K)) sim.boosterThrottleCmd -= 0.7f * dt;
            sim.boosterThrottleCmd = ClampF(sim.boosterThrottleCmd, 0.0f, 1.0f);
            if (padBooster) Triggers(sim.boosterThrottleCmd, 0.9f, Down(KEY_I) || Down(KEY_K));
        }

        if (hands) turned(flyBooster || padBooster ? sim.boosterSteer : sim.shipSteer);
        sim.sideSteer = fabsf(across) > 0.01f ? across : 0.0f; sim.sideHands = flyBooster || padBooster;
        if (gaming) sim.shipSteer = sim.shipLift = sim.thrustKey = sim.boosterSteer = sim.sideSteer = 0.0f;       // the final approach sets it itself

        // Ship throttle (manual flight only)
        if (sim.separated && !sim.shipAutoland && !sim.challengeOn && sim.orbit == ORB_NONE)
        {
            if (Down(KEY_UP) || Down(KEY_LEFT_SHIFT))
                sim.shipThrottle += 0.7f * dt;
            if (Down(KEY_DOWN) || Down(KEY_LEFT_CONTROL))
                sim.shipThrottle -= 0.7f * dt;
            sim.shipThrottle = ClampF(sim.shipThrottle, 0.0f, 1.0f);
            if (padShip) Triggers(sim.shipThrottle, 0.9f, Down(KEY_UP) || Down(KEY_LEFT_SHIFT) || Down(KEY_DOWN) || Down(KEY_LEFT_CONTROL));
        }
        if (!levered) lever = Lever();

        // ---------------- FREE CAMERA ----------------
        // Opened here, flown further down once everything has moved.
        bool openCam = false, openPhoto = false, quickShot = Pressed(KEY_F12);
        if (gate && !filming && !showHelp && !capturing)
        {
            const bool camBack = freeCam.on && pad::Pressed(pad::BACK);
            if (Pressed(KEY_ZERO) || (Button(pad::UP) && !mapOpen) || (camBack && photo)) { if (freeCam.on) { if (photo) freeCam.photo = freeCam.frozen = false; else CloseFreeCam(freeCam); } else openCam = true; }
            else if (Pressed(KEY_F10) || camBack) { if (photo) CloseFreeCam(freeCam); else { openCam = !freeCam.on; openPhoto = true; } }
        }
        if (openCam) orbitmap::Open(false);
        if (freeCam.on && menuKeys) CloseFreeCam(freeCam);
        {
            static bool still = false;          // everything holds its breath in photo mode
            const bool now = (freeCam.on && freeCam.frozen) || (inFlight && !Front() && !capturing && (quick::IsOpen() || (showHelp && pad::Used())));
            if (now != still && !sim.paused) PauseMissionSounds(missionAudio, now);
            still = now;
        }

        // ---------------- PHYSICS (sub-stepped) ----------------

        const bool frozen = !capturing && ((freeCam.on && freeCam.frozen) || (inFlight && !Front() && (quick::IsOpen() || (showHelp && pad::Used()))));      // reading about the buttons takes time
        AdvanceSceneTime(frozen || (sim.paused && inFlight) ? 0.0f : dt);
        punch.on = setup.action;
        const bool playing = !replaying && !sim.paused && !frozen && !(Front() && inFlight);
        const float feel = playing && !capturing ? PunchTime(punch, dt) : 1.0f;      // slow motion at the big moments
        if (arcade.on && playing && !Front() && inFlight)
        {
            playArcade(dt, feel <= 0.0f);
            timeScale = arcade.rate;
        }
        {
            static float skip = 1.0f;       // T while it waits in orbit
            if (!replaying && sim.rush && CanSkip(sim)) timeScale = skip = std::max(SkipScale(sim, skip, dt), timeScale); else skip = 1.0f;
        }
        float dtSim = frozen || (replaying ? replayPaused : sim.paused) ? 0.0f : dt * timeScale * feel;

        if (reel.on)
        {
            dtSim = dt * reel.shots[reel.at].speed;
            if (!reelCut && replayT + dtSim >= reel.shots[reel.at].to * REC_DT) { if (reel.at + 1 < reel.shots.size()) cutTo(reel.at + 1); else endReel(); }
            timeScale = reel.on ? reel.shots[reel.at].speed : TIME_SCALES[timeIndex];
            dtSim = reel.on ? dt * timeScale : 0.0f;
            reel.t += dt;
            reel.left = (reel.shots[reel.at].to * REC_DT - replayT) / reel.shots[reel.at].speed;
        }

        const bool travels = !replaying && dtSim > 0.0f && CanRush(sim) && (sim.rush || timeScale > 8.0f);
        static double travelPace = 1.0;         // how fast time runs on the long coasts
        if (!travels) travelPace = 1.0;
        if (replaying)
        {
            // Playback: rebuild the sim state from the recorded frames (interpolated).
            replayT += dtSim;

            float fi = replayT / REC_DT;
            size_t last = frames.size() - 1;
            size_t i0 = (fi >= (float)last) ? last : (size_t)fi;
            size_t i1 = std::min(i0 + 1, last);
            float u = (i0 == last) ? 0.0f : fi - (float)i0;

            const Simulation &A = frames[i0];
            const Simulation &B = frames[i1];
            if (A.luna != B.luna || A.realm != B.realm || A.crewMoved != B.crewMoved) u = 0.0f;         // measured from another world, or another ship
            auto lp = [&](float a, float b) { return a + (b - a) * u; };

            sim = A;
            sim.stackY = lp(A.stackY, B.stackY);
            sim.stackVelocity = lp(A.stackVelocity, B.stackVelocity);
            sim.shipY = lp(A.shipY, B.shipY);
            sim.shipVelocity = lp(A.shipVelocity, B.shipVelocity);
            sim.boosterY = lp(A.boosterY, B.boosterY);
            sim.boosterVelocity = lp(A.boosterVelocity, B.boosterVelocity);
            sim.shipX = fabsf(A.shipX - B.shipX) > 100.0f ? A.shipX : lp(A.shipX, B.shipX);
            sim.orbY = A.orbY + (B.orbY - A.orbY) * u; sim.orbS = A.orbS + (B.orbS - A.orbS) * u;
            sim.tankerX = lp(A.tankerX, B.tankerX); sim.tankerY = lp(A.tankerY, B.tankerY);
            sim.doorOpen = lp(A.doorOpen, B.doorOpen);
            sim.boosterX = lp(A.boosterX, B.boosterX);
            sim.shipPitch = lp(A.shipPitch, B.shipPitch);
            sim.shipRoll = lp(A.shipRoll, B.shipRoll);
            sim.shipBank = lp(A.shipBank, B.shipBank);
            sim.boosterRotation = lp(A.boosterRotation, B.boosterRotation);
            for (Sideways Simulation::*w : {&Simulation::shipOut, &Simulation::boosterOut})
            {
                Sideways &o = sim.*w;
                const Sideways &a = A.*w, &b = B.*w;
                o.z = fabsf(a.z - b.z) > 100.0f ? a.z : lp(a.z, b.z); o.lean = lp(a.lean, b.lean); o.bank = lp(a.bank, b.bank);
            }
            for (int i = 0; i < 3; ++i) sim.gridFin[i] = lp(A.gridFin[i], B.gridFin[i]);
            for (int i = 0; i < 4; ++i) sim.flap[i] = lp(A.flap[i], B.flap[i]);
            sim.shipHeat = lp(A.shipHeat, B.shipHeat);
            sim.shipThrottleActual = lp(A.shipThrottleActual, B.shipThrottleActual);
            sim.boosterThrottle = lp(A.boosterThrottle, B.boosterThrottle);
            sim.missionTime = lp(A.missionTime, B.missionTime);
            sim.clock = A.clock + (B.clock - A.clock) * u;

            // Explosions fire again when the replay reaches the crash.
            if (A.shipCrashed && !rpShipCrashed) sim.shipExplodeEvent = true;
            if (A.boosterCrashed && !rpBoosterCrashed) sim.boosterExplodeEvent = true;
            rpShipCrashed = A.shipCrashed;
            rpBoosterCrashed = A.boosterCrashed;
        }
        else if (travels)
        {
            // On a long coast time runs as fast as it likes. T: to the next burn within seconds.
            const double jump = Rush(sim, space::Pace(sim, sim.rush ? RushPace(sim, dt) : (double)dtSim, dt, travelPace));
            timeScale = (float)jump / dt;
            dtSim = dt;                      // everything else in the picture goes on at its own pace
            record(dt * 30.0f);
        }
        else if (dtSim > 0.0f)
        {
            if (!MoonFlight(sim) && !MarsFlight(sim) && sim.orbit != ORB_WAIT && !CanSkip(sim)) sim.rush = false;     // there it goes on after a course correction
            int steps = std::max(1, (int)ceilf(dtSim / 0.01f));
            float h = dtSim / steps;
            for (int i = 0; i < steps; ++i)
            {
                UpdateSimulation(sim, h);
                if (capturing)      // test captures can push the booster into the arms
                    if (const char *off = getenv("STARSHIP_SHOT_PUSH"))
                        if (sim.separated && sim.boosterY < 24.0f && sim.boosterVelocity < 0.0f && !sim.boosterCrashed) sim.boosterX = (float)atof(off);

                record(h);
            }
        }

        if (!replaying)
            PlayMissionAudioEvents(missionAudio, sim.separationEvent);
        sim.shipIgnitionEvent = false;
        sim.boosterCutoffEvent = false;
        sim.separationEvent = false;
        sim.boostbackEvent = false;
        sim.landingBurnEvent = false;

        // Coming back from orbit the ship gets its real place over the ground again: the
        // camera and everything around the ship move along, so nothing is seen of it.
        {
            static float lastShipX = 0.0f;
            const float shipIs = PlaceOf(sim).x, jump = shipIs - lastShipX;
            if (sim.separated && fabsf(jump) > 100.0f && (sim.shipY > 700.0f || sim.orbit == ORB_FREE || MoonFlight(sim) || MarsScene(sim)))
            {
                cam.smoothTarget.x += jump;
                freeCam.pos.x += jump; freeCam.last.x += jump;
                for (Particle &p : particles) p.pos.x += jump;
            }
            lastShipX = shipIs;
        }
        const ShipPlace place = PlaceOf(sim);           // of Starship on the map: on its way home it goes round over the sea
        const ShipPlace low = BoosterPlace(sim);        // and of Super Heavy
        const float lowZ = sim.boosterOut.z, lowVZ = sim.boosterOut.vz;

        float shipY = sim.separated ? sim.shipY : StackedShipY(sim);
        float boosterY = sim.separated ? sim.boosterY : sim.stackY;
        // V22 deluge controller: water comes on before ignition and remains
        // active through the initial liftoff plume before a controlled rundown.
        if (StaticFire(sim)) UpdateDeluge(deluge, sim.counting, sim.countdown, sim.fireDone, sim.fireDone ? 99.0f : 0.0f, boosterY, dtSim);
        else UpdateDeluge(deluge, sim.counting && !TestHop(sim), sim.countdown, sim.launched,
                     sim.missionTime, boosterY, dtSim);

        // Sounds that belong to a moment: engine start, liftoff, landing ignition,
        // the double sonic boom of a returning stage, the arms taking the weight.
        {
            static bool pLaunched = false, pLit = false, pCatchB = false, pCatchS = false, pTouch = false;
            static float pT = 0.0f, pVB = 0.0f, pVS = 0.0f;
            const float MACH = 34.0f;
            const bool thick = AirOf(sim) > 0.5f, rewound = sim.missionTime < pT - 1.0f || reelCut;
            const bool lit = !sim.launched && (sim.boosterThrottle > 0.0f || (TestHop(sim) && sim.shipThrottleActual > 0.0f));
            if (lit && !pLit) PlayBoom(0.30f);
            if (sim.launched && sim.missionTime < 0.5f && (!pLaunched || rewound)) { PlayBoom(TestHop(sim) ? 0.8f : 1.3f); sim.shake = std::max(sim.shake, TestHop(sim) ? 0.6f : 1.1f); if (TestHop(sim)) Shockwave(particles, {sim.shipX, GROUND_Y + 0.3f, 0.0f}, 0.8f); }
            if (sim.separated && !rewound)
            {
                if (thick && pVB < -MACH && sim.boosterVelocity >= -MACH && sim.boosterVelocity < -5.0f) PlaySonicBoom(1.0f);
                if (thick && pVS < -MACH && sim.shipVelocity >= -MACH && sim.shipVelocity < -5.0f) PlaySonicBoom(0.9f);
                const float close = 1.0f / (1.0f + Vector3Distance(eye, {0.0f, 20.0f, 0.0f}) / 160.0f);
                if (sim.boosterCatching && !pCatchB) { PlayBoom(0.34f * close); PlayClang(1.1f * close); }
                if (sim.armContact && !pTouch) { PlayBoom(0.14f * close); PlayClang(0.45f * close); sim.shake = std::max(sim.shake, 0.15f); }
                if (sim.shipCatching && !pCatchS) { PlayBoom(0.34f * close); PlayClang(0.9f * close); }
            }
            pLaunched = sim.launched; pLit = lit; pT = sim.missionTime;
            pTouch = sim.armContact || (pTouch && sim.boosterPhase == LANDING_BURN);
            // Failures and the offshore landing, seen from the state so replays show them too.
            static BoosterPhase pPhase = ATTACHED;
            static bool pFault = false;
            if (!rewound)
            {
                const bool sea = OverSea(sim.planet, sim.boosterX);
                if (sim.anomalyActive && !pFault && sim.anomaly != ANOM_GUIDANCE && sim.anomaly != ANOM_TOWER)
                { PlayBoom(0.30f); sim.shake = std::max(sim.shake, 0.35f); }
                const bool contact = sim.boosterPhase == SPLASHDOWN && pPhase != SPLASHDOWN;
                const bool slap = pPhase == TIPPING && sim.boosterPhase != TIPPING;
                if ((contact || slap) && sea)
                {
                    Splash(particles, {sim.boosterX, SEA_Y, lowZ}, contact ? 0.55f : 1.0f, contact ? 0.0f : BOOSTER_HEIGHT * 0.9f);
                    splashAge = 0.0f; splashPower = contact ? 0.6f : 1.0f; splashAt = sim.boosterX; splashSide = lowZ;
                    PlayBoom(contact ? 0.25f : 0.60f);
                    sim.shake = std::max(sim.shake, contact ? 0.2f : 0.7f);
                }
                else if (contact) Shockwave(particles, {sim.boosterX, GROUND_Y + 0.3f, lowZ}, 0.25f);
            }
            pPhase = sim.boosterPhase; pFault = sim.anomalyActive;
            splashAge += dtSim;
            pCatchB = sim.boosterCatching; pCatchS = sim.shipCatching;
            pVB = sim.boosterVelocity; pVS = sim.shipVelocity;

            // Starship in the water, and the knock of the docking port.
            static bool pSplash = false, pDown = false;
            static OrbitPhase pOrbit = ORB_NONE;
            static bool pMeets = false;
            if (!rewound && sim.shipSplashed)
            {
                if (!pSplash && OnMars(sim)) cutOff = false;
                const bool lying = sim.shipPitch > 1.54f, sea = OverSea(sim.planet, place.x);
                if (!pSplash || (lying && !pDown))
                {
                    if (sea)
                    {
                        Splash(particles, {place.x, SEA_Y, place.z}, pSplash ? 0.85f : 0.5f, pSplash ? SHIP_HEIGHT * 0.9f : 0.0f);
                        splashAge = 0.0f; splashPower = pSplash ? 0.9f : 0.55f; splashAt = place.x; splashSide = place.z;
                    }
                    else if (!OnMars(sim)) Shockwave(particles, {place.x, GROUND_Y + 0.3f, place.z}, 0.22f);
                    PlayBoom(pSplash ? 0.55f : 0.25f);
                    sim.shake = std::max(sim.shake, pSplash ? 0.6f : 0.2f);
                }
                pDown = lying;
            }
            const bool meets = sim.orbit == ORB_MOON_MEET && sim.orbitT >= MEET_DOCK;
            if (!rewound && ((sim.orbit == ORB_DOCKED && pOrbit != ORB_DOCKED) || (sim.orbit == ORB_STATION && pOrbit != ORB_STATION) || (sim.orbit == ORB_UNDOCK && pOrbit != ORB_UNDOCK) || (meets && !pMeets && pOrbit == ORB_MOON_MEET))) { PlayBoom(0.18f); PlayClang(0.5f); sim.shake = std::max(sim.shake, 0.25f); }
            if (!rewound && sim.orbit == ORB_SURFACE && pOrbit == ORB_TOUCHDOWN) { PlayBoom(0.22f); cutOff = false; }
            pSplash = sim.shipSplashed; pOrbit = sim.orbit; pMeets = meets;
        }

        // ---------------- THE MOMENTS THAT HIT ----------------
        {
            static bool pLaunch = false, pHot = false, pSep = false, pBack = false, pBurn = false, pFlip = false, pLit = false, pSlam = false, pGrabS = false, pGrabB = false;
            static float pTime = 0.0f;
            const bool cut = !sim.launched || reelCut || sim.missionTime < pTime - 0.5f, rush = timeScale > 2.5f;
            const bool toShip = watching != 1, toBooster = watching != 2;
            const bool back = sim.boosterPhase == BOOSTBACK && sim.boosterThrottle > 0.05f, burn = sim.boosterPhase == LANDING_BURN && sim.boosterThrottle > 0.05f;
            const bool home = sim.separated && (sim.orbit == ORB_NONE || sim.orbit == ORB_FREE) && sim.shipEntry == 2 && !sim.shipCrashed && !sim.shipSplashed, lit = home && sim.shipThrottleActual > 0.05f && !sim.shipCatching && !sim.shipCaught;
            const float all = rush ? 0.35f : 1.0f, air = std::min(AirOf(sim), 1.0f);
            auto now = [](bool a, bool b) { return a && !b; };
            // Not during a minigame: there the pace is part of the game.
            auto slowly = [&](float rate, float seconds) { if (!rush && !replaying && !(arcade.on && arcade.game >= 0) && timeScale > 0.9f) SlowDown(punch, rate, seconds); };
            auto bang = [&](Vector3 at, float power, float side, float boom, float shake)
            {
                Hit(punch, power * all, side);
                Ring(punch, at, power * air);
                punch.flash = std::max(punch.flash, power);
                PlayBoom(boom);
                sim.shake = std::max(sim.shake, shake * all);
            };
            const Vector3 bells = RotatePoint({0.0f, shipY, 0.0f}, shipY + SHIP_HEIGHT * 0.5f, sim.shipPitch), tail = place.At({sim.shipX + bells.x, bells.y, 0.0f}), foot = low.At({sim.boosterX, boosterY, 0.0f});
            if (!cut)
            {
                if (now(sim.launched, pLaunch)) Hit(punch, 1.0f, 0.6f);
                if (now(sim.hotStageActive, pHot)) Hit(punch, 0.45f * all, 1.0f);
                if (now(sim.separated, pSep)) { bang(place.At({sim.shipX, shipY, 0.0f}), 1.1f, -1.0f, 0.55f, 0.9f); slowly(0.35f, 0.9f); }
                if (now(back, pBack) && toBooster) bang(foot, 0.55f, 1.0f, 0.40f, 0.5f);
                if (now(burn, pBurn) && toBooster) bang(foot, 1.0f, -1.0f, 0.75f, 1.0f);
                if (now(home && sim.shipPitch > 0.8f, pFlip) && toShip) { PlayWhoosh(0.35f + 0.65f * air); Hit(punch, 0.40f * all, 1.8f); }
                if (now(lit, pLit) && toShip) bang(tail, 1.0f, -1.4f, 0.75f, 0.9f);
                if (now(lit && sim.shipSlam, pSlam) && toShip)
                {
                    bang(tail, 0.75f, 1.0f, 0.60f, 0.8f);
                    if (shipY < 60.0f && !sim.luna && !MarsScene(sim) && !OverSea(sim.planet, place.x)) Shockwave(particles, {place.x, GROUND_Y + 0.3f, place.z}, 0.42f);
                }
                if (now(sim.shipCatching, pGrabS)) { Hit(punch, 0.9f * all, -1.0f); sim.shake = std::max(sim.shake, 0.55f); slowly(0.50f, 0.45f); }
                if (now(sim.boosterCatching, pGrabB) && toBooster) { Hit(punch, 0.9f * all, 1.0f); sim.shake = std::max(sim.shake, 0.55f); slowly(0.50f, 0.45f); }
            }
            pLaunch = sim.launched; pHot = sim.hotStageActive; pSep = sim.separated; pBack = back; pBurn = burn; pFlip = home && (pFlip || sim.shipPitch > 0.8f); pLit = lit || (pLit && home);
            pSlam = (lit && sim.shipSlam) || (pSlam && home); pGrabS = sim.shipCatching; pGrabB = sim.boosterCatching; pTime = sim.missionTime;
        }

        // ---------------- MISSION CONTROL ----------------
        {
            static Simulation was;
            const bool fresh = reel.on || reelCut || sim.missionTime < was.missionTime - 0.5f || sim.mission != was.mission;
            // "5, 4, 3, 2, 1, ignition": five seconds, also on the first frame of a new flight.
            if (sim.counting && sim.countdown <= 5.0f && sim.countdown > 4.0f && (!was.counting || was.countdown > 5.0f)) Say(V_IGNITION);
            if (!fresh && !Front())
            {
                auto now = [](bool a, bool b) { return a && !b; };
                auto past = [&](float t) { return sim.missionTime >= t && was.missionTime < t; };
                if (now(sim.launched, was.launched)) Say(V_LIFTOFF);
                if (!sim.separated && past(3.0f)) Say(V_PITCH);
                if (!sim.separated && past(12.0f) && !sim.anomalyActive) Say(V_TELEMETRY);
                if (!sim.separated && AirOf(sim) > 0.5f && now(aero::Now(sim, aero::STACK).mach > 1.0f, aero::Now(was, aero::STACK).mach > 1.0f)) Say(V_SUPERSONIC);
                if (now(sim.hotStageActive && sim.hotStageTimer >= 1.0f, was.hotStageActive && was.hotStageTimer >= 1.0f)) Say(V_MECO);
                if (sim.separated && !sim.shipSeco && !sim.shipAnomalyActive && past(sim.stagingTime + 9.0f)) Say(V_TRAJECTORY);
                if (!sim.separated && sim.maxQ > 4000.0f && past(sim.maxQTime + 0.6f) && AirOf(sim) > 0.5f) Say(V_MAXQ);
                if (now(sim.separated, was.separated) && !sim.boosterCrashed) Say(V_STAGING);
                if (sim.boosterPhase == BOOSTBACK && was.boosterPhase == FLIPPING && !sim.boosterReaimed) Say(V_BOOSTBACK);
                if (now(sim.goTime >= 0.0f, was.goTime >= 0.0f) && !sim.boosterDivert) Say(V_GO_CATCH);
                if (now(sim.boosterBurnV > 0.0f, was.boosterBurnV > 0.0f)) Say(V_LANDING_BURN);
                if (now(sim.boosterCatching, was.boosterCatching)) Say(V_BOOSTER_CAUGHT);
                if (now(sim.anomalyActive, was.anomalyActive))
                {
                    if (sim.anomaly == ANOM_FUEL_LEAK) Say(V_LEAK);
                    else if (sim.anomaly == ANOM_ENGINE_FIRE) Say(V_FIRE);
                    else if (!AnomalyDiverts(sim.anomaly)) Say(V_ENGINE_OUT);
                    else if (sim.anomaly != ANOM_TOWER) Say(V_FAULT);
                }
                if (now(sim.boosterDivert, was.boosterDivert) && !SeaPlanned(sim)) Say(V_BOOSTER_DIVERT);
                if (now(sim.boosterSplashed, was.boosterSplashed)) Say(V_BOOSTER_SPLASH);
                if (now(sim.boosterCrashed, was.boosterCrashed) && !sim.boosterSplashed) Say(V_BOOSTER_LOST);
                if (now(sim.challengeOn, was.challengeOn)) Say(V_CONTROL);

                if (now(sim.shipSeco, was.shipSeco)) Say(V_SECO);
                if (now(sim.orbitReached, was.orbitReached)) Say(V_ORBIT);
                if (now(sim.orbitFailed, was.orbitFailed)) Say(V_NO_ORBIT);
                if (sim.orbit != was.orbit)
                {
                    if (sim.orbit == ORB_DEPLOY) Say(V_DOOR);
                    if (sim.orbit == ORB_RENDEZVOUS && !StationMission(sim)) Say(V_TANKER);
                    if (sim.orbit == ORB_STATION) Say(V_DOCKED);
                    if (sim.orbit == ORB_DOCKED) Say(V_DOCKED);
                    if (sim.orbit == ORB_DEORBIT) Say(V_DEORBIT);
                    if (sim.orbit == ORB_OUTBOUND || sim.orbit == ORB_MARS_CRUISE) { Say(V_SECO); Say(V_TRAJECTORY); }
                    if (sim.orbit == ORB_MOON_ORBIT || sim.orbit == ORB_MOON_MEET) Say(V_ORBIT);
                    if (sim.orbit == ORB_SURFACE) Say(V_MOON_LANDED);
                    if (sim.orbit == ORB_MOON_LIFTOFF) Say(V_LIFTOFF);
                    if (sim.orbit == ORB_HOMEBOUND && sim.moonLeft) Say(V_TRAJECTORY);
                }
                if (OnMoon(sim) && sim.orbitT >= 16.4f && was.orbitT < 16.4f && was.orbit == ORB_SURFACE) Say(V_MOON_STEP);      // off the lift
                if (now(SatellitesOut(sim) >= SATELLITES, SatellitesOut(was) >= SATELLITES)) Say(V_DEPLOYED);
                if (sim.orbit == ORB_MOON_MEET && sim.orbitT >= MEET_DOCK && was.orbitT < MEET_DOCK && was.orbit == ORB_MOON_MEET) Say(V_DOCKED);
                if (now(sim.refuelled, was.refuelled)) Say(V_REFUELLED);
                if (sim.orbit == ORB_ENTRY && sim.shipY < EntryTop(sim.planet) && was.shipY >= EntryTop(sim.planet)) Say(V_ENTRY);
                if (now(sim.shipHeat > 0.85f, was.shipHeat > 0.85f) && !sim.shipAnomalyActive) Say(V_HEATING);
                if (now(sim.shipAnomalyActive, was.shipAnomalyActive)) Say(sim.shipAnomaly == SHIP_ANOM_DOOR ? V_DOOR_STUCK : (sim.shipAnomaly == SHIP_ANOM_ENGINE ? V_ENGINE_OUT : V_SHIP_DAMAGE));
                if (now(sim.shipDivert, was.shipDivert) && !SeaPlanned(sim) && !MarsScene(sim)) Say(V_SHIP_DIVERT);
                if (now(OnMars(sim), OnMars(was))) Say(V_MARS_LANDED);
                if (now(sim.shipEntry == 2, was.shipEntry == 2) && sim.shipPitch > 0.8f) Say(V_FLIP);
                if (now(sim.shipCatching, was.shipCatching)) Say(V_SHIP_CAUGHT);
                if (ScopeAge(sim) >= SCOPE_FREE && ScopeAge(was) < SCOPE_FREE) Say(V_DEPLOYED);
                if (now(sim.shipSplashed, was.shipSplashed) && !OnMars(sim)) Say(TestHop(sim) ? V_SHIP_CAUGHT : V_SHIP_SPLASH);
                if (now(sim.shipCrashed, was.shipCrashed) && !sim.shipSplashed) Say(V_SHIP_LOST);
            }
            was = sim;
            if (missionAudio.ready && !sim.paused && !frozen) UpdateVoice(dt, missionAudio.voiceOn);
        }

        const bool practice = (arcade.on && arcade.only >= 0) || drill, real = WholeFlight(sim) && !practice && !TestFlight(sim);
        if (!replaying && !reelCut && !practice && !program::On() && (!capturing || arcade.on)) WatchFlight(sim, arcade, true, GetTimeOfDay() == 3);
        if (!replaying && !reelCut && !capturing && !practice && !program::On()) WatchPay(sim);
        if (flownHere && program::Now().on)
        {
            program::News n;
            if (program::Watch(sim, sim.paused ? 0.0f : dtSim, byHand, n)) { progui::Say(n); if (n.kind == 0) cheer = std::max(cheer, 0.6f); }
        }
        // The booster goes back on the pad for the next flight, or a new one is rolled out.
        if (!replaying && !capturing && !boosterCounted && sim.launched && real && !program::On() &&
            (sim.boosterCaught || sim.boosterCrashed || sim.boosterSplashed))
        {
            boosterCounted = true;
            const FleetBooster next = BoosterReturned({sim.boosterSerial, sim.boosterFlights}, sim.boosterCaught);
            settingText = sim.boosterCaught ? TextFormat("B%d WILL FLY AGAIN: FLIGHT %d NEXT", next.serial, next.flights + 1)
                                            : TextFormat("B%d LOST ON FLIGHT %d     B%d ROLLS OUT NEXT", sim.boosterSerial, sim.boosterFlights + 1, next.serial);
            settingToast = 6.0f;
        }

        // One more Starship on Mars: the base grows for good.
        if (!replaying && !capturing && !marsCounted && OnMars(sim) && !program::On()) { marsCounted = true; CountMarsLanding(); }
        // Everything there has been seen: the highlights, and the card.
        if (!replaying && !sim.paused && real && SinceMars(sim) > MARS_DONE)
        {
            if (!reelShown && !Front() && !showHelp && !quick::IsOpen() && !capturing && CareerNow() < 0 && !program::On()) { reelShown = true; startReel(); }
            if (cardT >= 0.0f) { cardT += dt; if (cardT > CARD_TIME) cardT = -1.0f; }
        }
        if (sim.launched && !replaying) DailyLiftoff();
        // The stars of the career.
        if (CareerNow() >= 0 && !replaying && !reelCut)
        {
            const int stars = CareerTotal();
            WatchCareer(sim, arcade, challengeT > 0.0f ? challengePoints : 0, dtSim);
            if (!capturing && CareerTotal() > stars) Earn(6 * (CareerTotal() - stars), "A NEW STAR");
            if (!CareerOver(sim, arcade)) careerT = 0.0f;
            else if (!sim.paused) careerT += dt;
        }
        briefT = ClampF(briefT + (given() && !program::On() && chosen && !sim.launched && !sim.counting && !Front() ? 3.0f : -3.0f) * dt, 0.0f, 1.0f);

        // Both caught: time to celebrate.
        if (!replaying && !sim.paused && real && sim.boosterCaught && sim.shipCaught && !(quick::IsOpen() && !reelShown))
        {
            partyT = partyT < 0.0f ? 0.0f : partyT + dt;
            if (partyT > REEL_AFTER && !reelShown && !arcade.on && CareerNow() < 0 && !program::On() && !Front() && !showHelp && !quick::IsOpen() && !capturing) { reelShown = true; startReel(); }
            const float after = partyT - REEL_AFTER;
            UpdateFireworks(fireworks, dt, reelShown ? (after < 13.0f ? (after > 8.0f ? 2 : 1) : 0) : (partyT < REEL_AFTER - 1.5f ? 1 : 0));
            if (cardT >= 0.0f) { cardT += dt; if (cardT > CARD_TIME) cardT = -1.0f; }
        }

        // The result of a challenge.
        if (sim.challengeOn && !replaying)
        {
            const bool booster = sim.challenge == CHALLENGE_BOOSTER;
            if (booster ? (sim.boosterCaught || sim.boosterCrashed || sim.boosterSplashed) : (sim.shipCaught || sim.shipCrashed))
            {
                if (challengeT <= 0.0f)
                {
                    challengePoints = ChallengePoints(sim);
                    race::Over(challengePoints, challengePoints > 0);
                    beaten(challengePoints);
                    if (!capturing) { Earn(challengePoints / 50, "LANDED BY HAND"); if (DailyCounts() && challengePoints > 0) Earn(20 + 2 * std::min(DailyStreak(), 10), "TODAY'S FLIGHT"); }
                    if (DailyNow()) DailyDone(challengePoints);       // those are not among the high scores: every day is different
                    else if (race::Now()) challengeRank = 0;          // nor are races

                    else challengeRank = capturing ? 0 : AddScore(sim.challenge, challengePoints, sim.planet);
                }
                challengeT += dt;
            }
        }

        if (arcade.finished && !practice && !replaying)
        {
            if (challengeT <= 0.0f) race::Over(ArcadeTotal(arcade), sim.boosterCaught || sim.shipCaught);
            if (challengeT <= 0.0f && (sim.boosterCaught || sim.shipCaught)) beaten(ArcadeTotal(arcade));
            if (challengeT <= 0.0f && !capturing) { Earn(std::min(ArcadeTotal(arcade) / 250, 60), "WELL PLAYED"); if (DailyCounts()) Earn(20 + 2 * std::min(DailyStreak(), 10), "TODAY'S FLIGHT"); }
            if (challengeT <= 0.0f && DailyNow()) { DailyDone(ArcadeTotal(arcade)); challengeRank = 0; }
            else if (challengeT <= 0.0f && race::Now()) challengeRank = 0;
            else if (challengeT <= 0.0f) challengeRank = capturing ? 1 : AddScore(CHALLENGE_GAMES, ArcadeTotal(arcade), sim.planet);
            if (!sim.paused) challengeT += dt;
        }

        // Explosion events
        if (sim.shipExplodeEvent)
        {
            sim.shipExplodeEvent = false;
            const bool low = sim.shipY < 20.0f, sea = low && OverSea(sim.planet, place.x);
            const float mid = sim.shipY + SHIP_HEIGHT * 0.5f, power = 0.30f + 0.009f * sim.shipFuel;
            const Vector3 going = place.Turn({sim.shipVX * (low ? 0.25f : 0.8f), low ? 0.0f : sim.shipVelocity * 0.8f, sim.shipOut.vz * (low ? 0.25f : 0.8f)});
            Detonate(blasts, particles, {place.x, low && !sim.shipSplashed ? sim.shipY + 1.6f : mid, place.z}, going, power, sim.planet);
            sinceBlast = 0.0f;
            if (sea) { Splash(particles, {place.x, SEA_Y, place.z}, 1.0f, 5.0f); splashAge = 0.0f; splashPower = 1.0f; splashAt = place.x; splashSide = place.z; }
            BreakUp(wreck, InLander(sim) ? vehicleModels.landerBits : vehicleModels.shipBits, {place.x, mid, place.z}, SHIP_HEIGHT, sim.shipPitch * place.c, RollOf(sim) + (place.c < 0.0f ? MY_PI : 0.0f),
                    place.Turn({sim.shipVX * 0.4f, low ? 2.0f : sim.shipVelocity * 0.25f, sim.shipOut.vz * 0.4f}), low ? 1.0f : 1.25f);
            blastX = place.x;
            blastHeat = 1.0f;
        }
        if (sim.boosterExplodeEvent)
        {
            sim.boosterExplodeEvent = false;
            const bool low = sim.boosterY < 20.0f, sea = low && OverSea(sim.planet, sim.boosterX);
            const float power = 0.35f + 0.016f * sim.boosterFuel;
            const Vector3 going = {sim.boosterVX * (low ? 0.25f : 0.8f), low ? 0.0f : sim.boosterVelocity * 0.8f, lowVZ * (low ? 0.25f : 0.8f)};
            Detonate(blasts, particles, {sim.boosterX, sim.boosterSplashed ? sim.boosterY + BOOSTER_HEIGHT * 0.5f + 0.6f : sim.boosterY + (low ? 2.0f : BOOSTER_HEIGHT * 0.5f), lowZ}, going, power, sim.planet);
            if (sim.boosterSplashed)        // lying down: the tanks go one after the other along the hull
                for (int i = -1; i <= 1; i += 2) blasts.later.push_back({0.22f + 0.2f * (i > 0), {sim.boosterX + i * 5.5f, SEA_Y + 1.5f, lowZ}, {0, 0, 0}, 0.35f * power});
            sinceBlast = 0.0f;
            if (sea)
            {
                Splash(particles, {sim.boosterX, SEA_Y, lowZ}, 1.25f, 6.0f);
                splashAge = 0.0f; splashPower = 1.2f; splashAt = sim.boosterX; splashSide = lowZ;
            }
            BreakUp(wreck, vehicleModels.boosterBits, {sim.boosterX, sim.boosterY + BOOSTER_HEIGHT * 0.5f, lowZ}, BOOSTER_HEIGHT, sim.boosterRotation, 0.0f,
                    {sim.boosterVX * 0.4f, low ? 2.0f : sim.boosterVelocity * 0.25f, lowVZ * 0.4f}, low ? 1.0f : 1.3f);
            blastX = sim.boosterX;
            blastHeat = 1.0f;
            if (sim.boosterHitTower)        // it goes up against the arms, along the whole hull
            {
                const float side = sim.boosterX < 0.0f ? -1.0f : 1.0f;
                blasts.later.push_back({0.10f, {sim.boosterX + side, BOOSTER_CATCH_Y + BOOSTER_RAIL - 1.0f, lowZ}, going, 0.30f * power});
                blasts.later.push_back({0.35f, {sim.boosterX, sim.boosterY + BOOSTER_HEIGHT * 0.6f, lowZ}, going, 0.45f * power});
                blasts.later.push_back({0.75f, {sim.boosterX + 0.6f * side, sim.boosterY + BOOSTER_HEIGHT * 0.3f, lowZ + 1.0f}, going, 0.30f * power});
            }
        }
        if (sinceBlast >= 0.0f) sinceBlast += dtSim;
        {
            static bool heldB = false, heldS = false;
            const bool b = (sim.boosterCatching || sim.boosterCaught) && !TestHop(sim), s = sim.shipCatching || sim.shipCaught || (TestHop(sim) && sim.shipSplashed && !sim.shipCrashed);
            if (((b && !heldB) || (s && !heldS)) && WholeFlight(sim)) sinceCatch = 0.0f;
            else if (sinceCatch >= 0.0f) sinceCatch += dtSim;
            heldB = b; heldS = s;
        }

        // The liftoff wash leaves through both ends of the flame trench.
        if (!liftoffDone && sim.launched && sim.stackY > 0.4f)
        {
            liftoffDone = true;
            DiverterBlast(particles, {0, GROUND_Y + 0.6f, 0}, 1.0f);
            sim.shake = std::max(sim.shake, 0.9f);
        }

        // Keep feeding a large turbulent wash through both diverters while
        // the stack is still near the pad. Emission tapers continuously with
        // altitude instead of ending in one short puff at liftoff.
        if (sim.launched && !sim.boosterCrashed && boosterY < 120.0f &&
            sim.missionTime < 22.0f && dtSim > 0.0f)
        {
            float nearPad = expf(-std::max(boosterY, 0.0f) / 72.0f);
            DiverterBlast(particles, {0, GROUND_Y + 0.6f, 0}, dtSim * 3.2f * nearPad);
        }
        if (StaticFire(sim) && sim.boosterThrottle > 0.08f && dtSim > 0.0f) DiverterBlast(particles, {0, GROUND_Y + 0.6f, 0}, dtSim * 2.4f * sim.boosterThrottle);

        EmitDelugeSteam(particles, deluge, sim.separated ? 0.0f : sim.boosterThrottle, boosterY, dtSim);

        blastHeat *= expf(-1.5f * dt);

        // Mechazilla: one pair of arms serves both vehicles. It parks low and wide
        // open for launch, waits under the grid fins for the booster, sets it down,
        // then lets go and climbs to the ship's catch height.
        const float armDt = reelCut ? 20.0f : dtSim;       // after a cut the arms are already in place
        {
            const bool own = sim.twoTowers;              // then Starship is no business of this one
            const bool holdShip = (sim.shipCatching || sim.shipCaught) && !own;
            const bool holdBooster = sim.boosterCatching && !holdShip;
            const bool boosterDue = sim.separated && !sim.boosterCaught && !sim.boosterCrashed && !sim.boosterDivert;
            const bool shipDue = !own && sim.separated && !boosterDue && !sim.shipCrashed && !sim.shipDivert && !sim.shipSplashed;

            float openT = 1.0f;
            if (holdShip || holdBooster) openT = 0.0f;
            else if (boosterDue && boosterY < 60.0f && sim.boosterVelocity < 0.0f) openT = 0.45f;
            else if (shipDue && shipY < 80.0f && sim.shipVelocity < 0.0f) openT = 0.45f;
            // While the booster comes in the flight code moves them: they push on it.
            if (sim.boosterCrashed && sim.boosterHitTower) openT = 1.0f;
            mecha.open = (boosterDue && !holdBooster && boosterY < 60.0f && sim.armOpen < 0.999f)
                ? Slew(mecha.open, sim.armOpen, 2.0f, armDt) : Slew(mecha.open, openT, 1.0f, armDt);

            if (holdShip) mecha.carriage = Slew(mecha.carriage, shipY + SHIP_RAIL, 30.0f, armDt);
            else if (holdBooster) mecha.carriage = Slew(mecha.carriage, boosterY + BOOSTER_RAIL, 30.0f, armDt);
            else
            {
                float tgt = ARMS_PARKED_Y;
                if (boosterDue) tgt = BOOSTER_CATCH_Y + BOOSTER_RAIL;
                else if (shipDue) tgt = CATCH_HEIGHT + SHIP_RAIL;
                // Never lift the arms while they still reach under the grid fins.
                const bool clear = mecha.open > 0.40f || sim.boosterCrashed;
                if (clear) mecha.carriage = Slew(mecha.carriage, tgt, 4.0f, armDt);
            }

            if (own)
            {
                const bool held = sim.shipCatching || sim.shipCaught, due = sim.separated && !sim.shipCrashed && !sim.shipDivert && !sim.shipSplashed && !sim.shipRemote;
                mechaShip.shipQDOut = 0.0f;
                mechaShip.open = Slew(mechaShip.open, held ? 0.0f : (due && shipY < 80.0f && sim.shipVelocity < 0.0f ? 0.45f : 1.0f), 1.0f, armDt);
                if (held) mechaShip.carriage = Slew(mechaShip.carriage, shipY + SHIP_RAIL, 30.0f, armDt);
                else if (mechaShip.open > 0.40f) mechaShip.carriage = Slew(mechaShip.carriage, sim.separated ? CATCH_HEIGHT + SHIP_RAIL : ARMS_PARKED_Y, 4.0f, armDt);
            }

            // The quick disconnects let go during the terminal countdown.
            const bool connected = StaticFire(sim) || !(sim.launched || (sim.counting && sim.countdown <= 2.5f));       // in a static fire nothing lets go
            mecha.shipQDOut = Slew(mecha.shipQDOut, connected && !TestHop(sim) ? 1.0f : 0.0f, 0.55f, armDt);
            mecha.boosterQDOut = Slew(mecha.boosterQDOut, connected ? 1.0f : 0.0f, 1.8f, armDt);
        }

        // Smoke trail and sparks. The flame itself is drawn by DrawBoosterExhaust /
        // DrawShipExhaust. Puffs are spread along the distance flown this frame so
        // the trail stays continuous at speed, and thin out with the air.
        auto emitExhaust = [&](float baseY, float vel, float velX, float lean, float thr, float spread, float len, float xOff, float amount, const ShipPlace &at)
        {
            auto SpawnParticle = [&](std::vector<Particle> &to, Vector3 p, Vector3 v, float life, float size, ParticleKind kind, float warm = 0.0f) { ::SpawnParticle(to, at.At(p), at.Aim(v), life, size, kind, warm); };
            const float sn = sinf(lean), cs = cosf(lean);
            if (thr < 0.05f || dtSim <= 0.0f || sim.luna || (MarsScene(sim) && sim.shipY < 170.0f)) return;       // up there only the dust shows
            // The trail is as wide as the flame, and ends where the air is too thin to hold it together.
            const float left = Smooth01((log10f(std::max(aero::At(sim.planet, std::max(baseY, 0.0f)).press, 1.0f)) - 3.6f) / 1.2f);
            const float dens = expf(-std::max(baseY, 0.0f) / 420.0f) * left;
            const float widen = 1.0f + ClampF(baseY / 160.0f, 0.0f, 2.0f) + 1.5f * (1.0f - left);

            const int n = (int)(230.0f * amount * thr * dens * dtSim + RandF(0, 1));
            for (int i = 0; i < n; ++i)
            {
                const float back = len * RandF(0.55f, 1.0f), flown = dtSim * RandF(0, 1);
                const float px = xOff - sn * back - velX * flown, y = baseY - cs * back - vel * flown;
                if (y < DECK_TOP && fabsf(px) < DECK_HALF)
                {
                    // Gone down the opening: it comes out at the ends of the trench.
                    const float dir = (i % 2) ? 1.0f : -1.0f;
                    SpawnParticle(particles, {dir * RandF(5.0f, 8.0f), GROUND_Y + RandF(0.4f, 1.3f), RandF(-1.5f, 1.5f)},
                                  {dir * RandF(10.0f, 22.0f), RandF(0.5f, 3.0f), RandF(-2.5f, 2.5f)},
                                  RandF(2.0f, 4.0f), RandF(0.9f, 1.6f), P_SMOKE, 0.35f);
                    continue;
                }
                SpawnParticle(particles,
                    {px + RandF(-spread, spread) * widen, std::max(y, GROUND_Y + 0.4f), RandF(-spread, spread) * widen},
                    {RandF(-1.6f, 1.6f) * widen - 9.0f * sn, RandF(-6, -1) * cs, RandF(-1.6f, 1.6f) * widen},
                    RandF(2.6f, 5.2f), RandF(0.9f, 1.7f) * widen, P_SMOKE, 0.25f);
            }
            const int ns = (int)(14.0f * thr * dens * dtSim + RandF(0, 1));
            for (int i = 0; i < ns; ++i)
                SpawnParticle(particles,
                    {xOff + RandF(-spread, spread) - sn, baseY - cs, RandF(-spread, spread)},
                    {RandF(-6, 6) + velX - 15.0f * sn, RandF(-22, -8) * cs + vel, RandF(-6, 6)},
                    RandF(0.4f, 1.1f), 0.09f, P_SPARK);
        };

        // Where the engines are and which way the gas leaves, whatever the attitude.
        const float boosterVis = sim.boosterThrottle;
        const Vector3 boosterFlat = [&]() { const Vector3 q = RotatePoint({0.0f, boosterY + 0.1f, 0.0f}, boosterY + BOOSTER_HEIGHT * 0.5f, sim.boosterRotation);
                                            return Vector3{sim.boosterX + q.x, q.y, 0.0f}; }();         // in the plane of its flight
        const Vector3 boosterNozzle = low.At(boosterFlat), boosterAxis = low.Aim({-sinf(sim.boosterRotation), -cosf(sim.boosterRotation), 0.0f});
        // The gimballed engines tip the flame against the hull while it turns.
        const Vector3 boosterJet = [&]() { const float swing = sim.boosterRotation - 0.16f * sim.boosterGimbal; return low.Leaning(-0.16f * sim.boosterOut.gimbal).Aim({-sinf(swing), -cosf(swing), 0.0f}); }();
        const Vector3 shipJet = place.Leaning(-0.14f * sim.shipOut.gimbal).Aim({-sinf(sim.shipPitch), -cosf(sim.shipPitch), 0.0f});
        const Vector3 shipFlat = [&]() { const Vector3 q = RotatePoint({0.0f, shipY + 0.1f, 0.0f}, shipY + SHIP_HEIGHT * 0.5f, sim.shipPitch);
                                         return Vector3{sim.shipX + q.x, q.y, 0.0f}; }();
        const Vector3 shipNozzle = place.At(shipFlat);
        auto spawnShip = [&](Vector3 p, Vector3 v, float life, float size, ParticleKind kind, float warm = 0.0f) { SpawnParticle(particles, place.At(p), place.Turn({v.x, v.y, v.z + sim.shipOut.vz}), life, size, kind, warm); };
        auto spawnLow = [&](Vector3 p, Vector3 v, float life, float size, ParticleKind kind, float warm = 0.0f) { SpawnParticle(particles, low.At(p), {v.x, v.y, v.z + lowVZ}, life, size, kind, warm); };
        // Which way Starship moves through the air; in orbit almost level.
        const Vector3 flow = [&]()
        {
            const float x = sim.orbit != ORB_NONE ? (float)sim.orbVt : sim.shipVX, y = sim.shipVelocity, l = sqrtf(x * x + y * y);
            return l > 1.0f ? Vector3{x / l, y / l, 0.0f} : Vector3{0, -1, 0};
        }();
        const bool turning = sim.separated && (sim.boosterPhase == FLIPPING || sim.boosterPhase == BOOSTBACK) && !sim.boosterCrashed;
        const float boosterVY = sim.separated ? sim.boosterVelocity : sim.stackVelocity;

        if (turning)
        {
            // Thin air: hardly any trail.
            const float amount = boosterVis * sqrtf(sim.boosterBackEngines / 13.0f);
            const int n = (int)(42.0f * amount * dtSim + RandF(0, 1));
            for (int i = 0; i < n; ++i)
            {
                if (RandF(0, 1) < AirOf(sim) * expf(-boosterY / 500.0f))
                    SpawnParticle(particles, {boosterNozzle.x + boosterAxis.x * 9.0f, boosterNozzle.y + boosterAxis.y * 9.0f, boosterNozzle.z + boosterAxis.z * 9.0f + RandF(-0.8f, 0.8f)},
                                  {sim.boosterVX + boosterAxis.x * 10.0f, boosterVY + boosterAxis.y * 10.0f + RandF(-1.5f, 1.5f), lowVZ + boosterAxis.z * 10.0f + RandF(-2.0f, 2.0f)},
                                  RandF(1.0f, 2.2f), RandF(1.0f, 2.0f), P_SMOKE, 0.35f);
            }
        }
        else
            emitExhaust(boosterFlat.y, boosterVY, sim.boosterVX, sim.boosterRotation, sim.boosterThrottle, 0.9f,
                        sim.separated ? 8.0f : 22.0f, boosterFlat.x,
                        // Few engines make little smoke, so a landing stays visible.
                        sim.separated ? 0.03f + 0.30f * ActiveBoosterEngines(sim) / 33.0f : 1.0f, low);
        if (sim.separated) emitExhaust(shipFlat.y, sim.shipVelocity, sim.shipVX, sim.shipPitch, sim.shipThrottleActual, 0.6f, 9.0f, shipFlat.x,
                                       ActiveShipEngines(sim) > 3 ? 1.0f : 0.05f * ActiveShipEngines(sim), place);

        // Falling through thick air the grid fins drag vapour behind them, most of
        // all around the speed of sound and when they are steering hard.
        if (sim.separated && !sim.boosterCrashed && !sim.boosterCaught && sim.boosterVelocity < -20.0f && AirOf(sim) > 0.5f && dtSim > 0.0f)
        {
            const float mach = aero::Now(sim, aero::BOOSTER).mach;
            const float damp = AirOf(sim) * expf(-boosterY / 260.0f);
            const float amount = damp * (0.25f + 0.75f * expf(-(mach - 1.05f) * (mach - 1.05f) * 9.0f)) * (0.5f + 1.5f * fabsf(sim.gridFinDeflection));
            const int n = (int)(150.0f * amount * dtSim + RandF(0, 1));
            for (int i = 0; i < n; ++i)
            {
                const int fin = GetRandomValue(0, 2);
                const float a = MY_PI * 0.5f * fin, r = RandF(1.3f, 2.2f);
                const Vector3 q = RotatePoint({r * cosf(a), boosterY + 15.5f, r * sinf(a) + RandF(-0.4f, 0.4f)}, boosterY + BOOSTER_HEIGHT * 0.5f, sim.boosterRotation);
                spawnLow({sim.boosterX + q.x, q.y + RandF(0, 1) * -sim.boosterVelocity * dtSim, q.z},
                              {sim.boosterVX * 0.4f + RandF(-0.8f, 0.8f), sim.boosterVelocity * 0.30f, RandF(-0.8f, 0.8f)},
                              RandF(0.25f, 0.6f), RandF(0.16f, 0.32f), P_VENT);
            }
        }
        // Launch deluge steam is rendered as a directional volume by
        // DrawDeluge. Do not spawn random P_VENT spheres around the pad:
        // those were the large white blobs obscuring the launch mount.

        // On the pad the cold tanks breathe: thin wisps that drift off with the wind and sink. Only where the
        // camera is near enough to see how thin they are.
        if (dtSim > 0.0f && !sim.launched && AirOf(sim) > 0.3f && Front())
        {
            static const Vector3 VENTS[] = {{0.42f, 6.9f, 0.40f}, {-0.46f, 11.6f, 0.20f}, {0.36f, 14.6f, 0.30f}};      // both stages, next to the valves
            const int n = (int)(34.0f * dtSim + RandF(0, 1));
            for (int i = 0; i < n; ++i)
            {
                const int k = GetRandomValue(0, 2);
                const float breath = 0.55f + 0.45f * sinf((float)SceneTime() * 0.8f + 2.1f * k);
                if (RandF(0, 1) > breath) continue;
                const float side = VENTS[k].x > 0.0f ? 1.0f : -1.0f;
                SpawnParticle(particles, VENTS[k], {side * RandF(0.5f, 1.1f) + 0.35f, RandF(-0.55f, -0.10f), RandF(0.1f, 0.6f)}, RandF(1.1f, 2.4f), RandF(0.10f, 0.20f), P_VENT);
            }
        }

        // V23.3 hot-staging fire: vented gas and flame blow out of the
        // interstage ring while the ship lights and the booster shuts down.
        static bool prevSeparated = false;
        if (reelCut) prevSeparated = sim.separated;
        if (dtSim > 0.0f)
        {
            if (sim.hotStageActive && !sim.separated)
            {
                float ringY = shipY;
                int n = (int)(140.0f * dtSim + RandF(0, 1));
                for (int i = 0; i < n; ++i)
                {
                    float a = RandF(0.0f, 6.2832f);
                    float sp = RandF(5.0f, 11.0f);
                    spawnShip({sim.shipX + 1.5f * cosf(a), ringY + RandF(-0.3f, 0.3f), 1.5f * sinf(a)},
                                  {sim.boosterVX + sp * cosf(a), RandF(-6.0f, 1.0f) + sim.stackVelocity, sp * sinf(a)},
                                  RandF(0.15f, 0.40f), RandF(0.6f, 1.2f), P_FIRE);
                    if (i % 2 == 0 && RandF(0, 1) < 0.10f * AirHold(sim.planet, shipY) + AirOf(sim) * expf(-shipY / 700.0f))      // in thin air it is gone at once
                        spawnShip({sim.shipX + 1.5f * cosf(a), ringY, 1.5f * sinf(a)},
                                      {sim.boosterVX + 0.6f * sp * cosf(a), RandF(-1.0f, 2.0f) + sim.stackVelocity * 0.98f, 0.6f * sp * sinf(a)},
                                      RandF(1.0f, 2.0f), RandF(0.8f, 1.5f), P_SMOKE, 0.6f);
                }
                sim.shake = std::max(sim.shake, 0.35f);
            }
            if (sim.separated && !prevSeparated)
            {
                float ringY = sim.shipY;
                for (int i = 0; i < 70; ++i)
                {
                    float a = RandF(0.0f, 6.2832f), sp = RandF(6.0f, 16.0f);
                    spawnShip({sim.shipX + 1.5f * cosf(a), ringY, 1.5f * sinf(a)},
                                  {sim.boosterVX + sp * cosf(a), RandF(-4.0f, 3.0f) + sim.boosterVelocity, sp * sinf(a)},
                                  RandF(0.4f, 1.0f), RandF(0.4f, 1.0f), (i % 3) ? P_FIRE : P_SPARK);
                }
                sim.shake = std::max(sim.shake, 0.7f);
            }
        }
        prevSeparated = sim.separated;

        // The ship's exhaust hits the nose of the booster and sprays off to all sides.
        if (sim.separated && dtSim > 0.0f && sim.stagingBlast > 0.02f && !sim.boosterCrashed)
        {
            const float sn = sinf(sim.boosterRotation), cs = cosf(sim.boosterRotation);
            const Vector3 top = {sim.boosterX + sn * BOOSTER_HEIGHT * 0.5f, boosterY + BOOSTER_HEIGHT * 0.5f * (1.0f + cs), 0.0f};
            const int n = (int)(420.0f * sim.stagingBlast * dtSim + RandF(0, 1));
            for (int i = 0; i < n; ++i)
            {
                const float a = RandF(0.0f, 6.2832f), out = RandF(9.0f, 24.0f), back = RandF(-2.0f, 7.0f);
                const float u = cosf(a), w = sinf(a);           // around the hull axis
                spawnLow({top.x + u * cs * 1.1f, top.y - u * sn * 1.1f, w * 1.1f},
                              {sim.boosterVX + u * cs * out - sn * back, sim.boosterVelocity - u * sn * out - cs * back, w * out},
                              RandF(0.10f, 0.34f), RandF(0.35f, 0.9f), P_FIRE);
                if (i % 5 == 0 && RandF(0, 1) < 0.15f * AirHold(sim.planet, boosterY) + AirOf(sim) * expf(-boosterY / 700.0f))
                    spawnLow({top.x + u * cs * 1.1f, top.y - u * sn * 1.1f, w * 1.1f},
                                  {sim.boosterVX + u * cs * out * 0.8f, sim.boosterVelocity - u * sn * out * 0.8f, w * out * 0.8f},
                                  RandF(0.5f, 1.1f), RandF(0.8f, 1.6f), P_SMOKE, 0.22f);
            }
        }

        // Engines going out during a landing burn: a puff and a small jolt. The
        // flame size follows the count over a fraction of a second.
        static int prevBoosterEng = 33, prevShipEng = 6;
        static float boosterEng = 33.0f, shipEng = 6.0f;
        {
            const int nb = BoosterEnginesRunning(sim), ns = ActiveShipEngines(sim);
            auto shutdown = [&](float x, float y, float v, float vx, float r, const ShipPlace &at)
            {
                for (int i = 0; i < 26; ++i)
                {
                    const float a = RandF(0.0f, 6.2832f), sp = RandF(1.5f, 5.0f);
                    SpawnParticle(particles, at.At({x + r * cosf(a), y - 0.3f, r * sinf(a)}),
                                  at.Turn({vx + sp * cosf(a), RandF(-9.0f, -3.0f) + v, sp * sinf(a)}),
                                  RandF(0.5f, 1.2f), RandF(0.3f, 0.7f), P_SMOKE, 0.35f);
                }
                sim.shake = std::max(sim.shake, 0.22f);
                PlayBoom(0.16f);
            };
            if (dtSim > 0.0f && nb < prevBoosterEng && sim.boosterThrottle > 0.05f && (sim.boosterPhase == LANDING_BURN || (sim.boosterPhase == BOOSTBACK && prevBoosterEng == 13)))
                shutdown(boosterFlat.x, boosterFlat.y, sim.boosterVelocity, sim.boosterVX, 0.9f, low);
            if (dtSim > 0.0f && ns < prevShipEng && ns < 3 && sim.shipThrottleActual > 0.05f)
                shutdown(shipFlat.x, shipFlat.y, sim.shipVelocity, sim.shipVX, 0.4f, place);
            if (dtSim > 0.0f && nb > prevBoosterEng && sim.boosterPhase == LANDING_BURN && sim.boosterThrottle > 0.05f) { sim.shake = std::max(sim.shake, 0.18f); PlayBoom(0.12f); }     // the stand-in lights
            prevBoosterEng = nb; prevShipEng = ns;
            boosterEng = (sim.boosterThrottle < 0.02f) ? (float)nb : LerpF(boosterEng, (float)nb, SmoothAlpha(7.0f, dtSim));
            shipEng = (sim.shipThrottleActual < 0.02f) ? (float)ns : LerpF(shipEng, (float)ns, SmoothAlpha(7.0f, dtSim));
        }

        // What a failure looks like from outside.
        if (dtSim > 0.0f && sim.anomalyActive && !sim.boosterCrashed && !sim.boosterCaught && !sim.boosterSplashed)
        {
            const float mid = boosterY + BOOSTER_HEIGHT * 0.5f, cr = cosf(sim.boosterRotation), sr = sinf(sim.boosterRotation);
            auto from = [&](float x, float h, float z) { const Vector3 q = RotatePoint({x, boosterY + h, z}, mid, sim.boosterRotation); return low.At({sim.boosterX + q.x - sim.boosterVX * dtSim, q.y - boosterVY * dtSim, q.z - lowVZ * dtSim}); };
            const float thick = AirOf(sim) * expf(-std::max(boosterY, 0.0f) / 900.0f);
            if (sim.anomaly == ANOM_FUEL_LEAK && sim.boosterFuel > 0.0f)
            {
                // A jet of cold methane out of the side, blown back by the air.
                const int n = (int)((60.0f + 90.0f * sim.anomalySeverity) * dtSim + RandF(0, 1));
                for (int i = 0; i < n; ++i)
                {
                    const float sp = RandF(5.0f, 10.0f), drag = 1.0f - 0.25f * std::min(thick, 1.0f);
                    SpawnParticle(particles, from(0.75f, 7.6f + RandF(-0.2f, 0.2f), 0.78f),
                                  {sim.boosterVX * drag + sp * 0.7f * cr + RandF(-0.8f, 0.8f), boosterVY * drag - sp * 0.7f * sr + RandF(-0.8f, 0.8f), sp * 0.7f + RandF(-0.8f, 0.8f)},
                                  RandF(0.5f, 1.4f), RandF(0.20f, 0.42f), P_VENT);
                }
            }
            if (sim.anomaly == ANOM_ENGINE_FIRE)
            {
                const int n = (int)((60.0f + 80.0f * sim.anomalySeverity) * dtSim + RandF(0, 1));
                for (int i = 0; i < n; ++i)
                {
                    const float a = RandF(0.0f, 6.2832f), keep = RandF(0.80f, 0.98f);
                    const Vector3 at = from(1.05f * cosf(a), RandF(0.2f, 1.6f), 1.05f * sinf(a));
                    const Vector3 v = {sim.boosterVX * keep + 1.5f * cosf(a), boosterVY * keep + RandF(-1, 1), 1.5f * sinf(a)};
                    SpawnParticle(particles, at, v, RandF(0.12f, 0.40f), RandF(0.35f, 0.8f), P_FIRE);
                    if (i % 2 == 0 && RandF(0, 1) < 0.25f + thick) SpawnParticle(particles, at, v, RandF(0.8f, 2.2f), RandF(0.5f, 1.0f), P_SOOT, 0.6f);
                }
            }
        }

        // Landing on the water: the exhaust tears spray off it; afterwards it steams,
        // and the wreck burns for a while.
        const bool atSea = OverSea(sim.planet, sim.boosterX);
        if (dtSim > 0.0f && atSea && sim.separated)
        {
            const float k = sim.boosterCrashed ? 0.0f : boosterVis * ClampF(1.0f - (boosterNozzle.y - SEA_Y) / 22.0f, 0.0f, 1.0f);
            const int n = (int)(230.0f * k * dtSim + RandF(0, 1));
            for (int i = 0; i < n && k > 0.02f; ++i)
            {
                const float a = RandF(0.0f, 6.2832f), sp = RandF(8.0f, 21.0f) * (0.5f + 0.5f * k), r = RandF(1.0f, 3.5f);
                SpawnParticle(particles, {boosterNozzle.x + r * cosf(a), SEA_Y + 0.3f, boosterNozzle.z + r * sinf(a)}, {sp * cosf(a), RandF(1.5f, 7.0f), sp * sinf(a)},
                              RandF(0.8f, 2.0f), RandF(0.4f, 0.9f), (i % 5) ? P_SPRAY : P_CLOUD);
            }
            if (sim.boosterSplashed && !sim.boosterCrashed && RandF(0, 1) < 9.0f * dtSim)
                SpawnParticle(particles, {sim.boosterX + RandF(-2, 2), SEA_Y + 0.3f, lowZ + RandF(-1.5f, 1.5f)}, {RandF(-1, 1), RandF(1, 3), RandF(-1, 1)}, RandF(2, 4), RandF(0.7f, 1.4f), P_SMOKE);
        }
        if (dtSim > 0.0f && sim.boosterCrashed && wreckTime < 14.0f && sim.boosterY < 5.0f && (atSea || sim.boosterDivert) && !(sim.boosterSplashed && sim.splashT > 101.0f))
        {
            const float left = 1.0f - wreckTime / 14.0f, base = (atSea ? SEA_Y : GROUND_Y) + 0.3f;
            const int n = (int)(110.0f * left * dtSim + RandF(0, 1));
            for (int i = 0; i < n; ++i)
            {
                const Vector3 at = {sim.boosterX + RandF(-6, 6) * left, base, lowZ + RandF(-2.2f, 2.2f)};
                SpawnParticle(particles, at, {RandF(-1, 1), RandF(2, 7), RandF(-1, 1)}, RandF(0.4f, 1.0f), RandF(0.7f, 1.5f) * (0.4f + 0.6f * left), P_FIRE);
                if (i % 3 == 0) SpawnParticle(particles, at, {RandF(-1, 1), RandF(4, 8), RandF(-1, 1)}, RandF(3.0f, 5.5f), RandF(1.0f, 1.9f), P_SOOT, 0.7f);
            }
        }

        // V23.3 booster RCS vents (cold gas puffs during the brake).
        if (fabsf(sim.boosterRcs) > 0.05f && sim.separated && !sim.boosterCrashed && dtSim > 0.0f)
        {
            float dirX = (sim.boosterRcs > 0.0f) ? -1.0f : 1.0f;   // gas goes opposite the push
            int n = (int)(40.0f * dtSim * fabsf(sim.boosterRcs) + RandF(0, 1));
            const float cr = cosf(sim.boosterRotation), sr = sinf(sim.boosterRotation);
            for (int i = 0; i < n; ++i)
            {
                const Vector3 q = RotatePoint({dirX * 1.2f, boosterY + BOOSTER_HEIGHT - 1.5f, RandF(-0.3f, 0.3f)}, boosterY + BOOSTER_HEIGHT * 0.5f, sim.boosterRotation);
                const float sp = dirX * RandF(6.0f, 11.0f);
                spawnLow({sim.boosterX + q.x, q.y, q.z},
                              {sim.boosterVX + sp * cr + RandF(-0.6f, 0.6f), -sp * sr + RandF(-1.0f, 1.0f) + sim.boosterVelocity, RandF(-1.0f, 1.0f)},
                              RandF(0.2f, 0.45f), RandF(0.25f, 0.5f), P_VENT);
            }
        }

        // V23.3 catch feedback: dust puff and a thud when the arms take the booster.
        static bool prevCaught = false;
        if (reelCut) prevCaught = sim.boosterCaught;
        if (sim.boosterCaught && !prevCaught)
        {
            for (int i = 0; i < 60; ++i)
            {
                float a = RandF(0.0f, 6.2832f), sp = RandF(2.0f, 7.0f);
                SpawnParticle(particles, {sim.boosterX + 1.5f * cosf(a), 1.0f, 1.5f * sinf(a)},
                              {sp * cosf(a), RandF(0.5f, 2.5f), sp * sinf(a)},
                              RandF(1.5f, 3.0f), RandF(1.0f, 2.0f), P_SMOKE, 0.15f);
            }
            for (int i = 0; i < 25; ++i)
                SpawnParticle(particles, {sim.boosterX, 1.2f, 0.0f},
                              {RandF(-5, 5), RandF(2, 8), RandF(-5, 5)},
                              RandF(0.4f, 0.9f), 0.12f, P_SPARK);
            sim.shake = std::max(sim.shake, 0.8f);
        }
        prevCaught = sim.boosterCaught;

        // Re-entry: sparks off the heat shield (the glow itself is render::Plasma).
        if (sim.shipHeat > 0.10f && !sim.shipCrashed && !sim.shipCaught && dtSim > 0.0f)
        {
            float hh = sim.shipHeat;
            float cyS = shipY + SHIP_HEIGHT * 0.5f;

            auto Stream = [&](float speed, float mess)
            { return Vector3{sim.shipVX - flow.x * speed + RandF(-mess, mess), sim.shipVelocity - flow.y * speed + RandF(-mess, mess), RandF(-mess, mess)}; };
            auto bellyPoint = [&](float dy)
            {
                Vector3 q = RotatePoint({RandF(1.0f, 1.7f), cyS + dy, RandF(-1.2f, 1.2f)},
                                        cyS, sim.shipPitch);
                // Particles still move this frame, so start one step back.
                return Vector3{sim.shipX + q.x - sim.shipVX * dtSim, q.y - sim.shipVelocity * dtSim, q.z};
            };

            int ns = (int)(35.0f * hh * dtSim + RandF(0, 1));
            for (int i = 0; i < ns; ++i)
                spawnShip(bellyPoint(RandF(-5.5f, 5.5f)),
                    Stream(RandF(50.0f, 110.0f), 4.0f),
                    RandF(0.08f, 0.22f), 0.09f, P_SPARK);
        }

        // Propellant venting: white vapor trail off the booster after hot-staging,
        // and cold-gas thruster puffs from the ship's nose while it rotates.
        if (sim.separated && dtSim > 0.0f)
        {
            if (!sim.boosterCrashed && !sim.boosterCaught && !sim.boosterCatching &&
                sim.boosterThrottle < 0.05f && sim.separationTime < 14.0f)
            {
                float cyB = boosterY + BOOSTER_HEIGHT * 0.5f;
                float cr = cosf(sim.boosterRotation), sr = sinf(sim.boosterRotation);
                // With no air around it the gas keeps the speed of the booster and spreads out into a fan that is soon gone.
                const float hold = AirHold(sim.planet, boosterY), open = LerpF(2.6f, 0.6f, hold), out = LerpF(7.0f, 3.0f, hold), keep = LerpF(1.0f, 0.98f, hold);
                int n = (int)(70.0f * dtSim + RandF(0, 1));

                for (int i = 0; i < n; ++i)
                {
                    Vector3 q = RotatePoint({1.0f, boosterY + 15.5f, RandF(-0.3f, 0.3f)},
                                            cyB, sim.boosterRotation);
                    spawnLow({sim.boosterX + q.x, q.y, q.z},
                        {sim.boosterVX * keep + cr * out + RandF(-open, open),
                         -sr * out + RandF(-open, open) + sim.boosterVelocity * keep,
                         RandF(-open, open)},
                        RandF(2.5f, 4.5f) * LerpF(0.42f, 1.0f, hold), RandF(0.35f, 0.7f), P_VENT);
                }
            }

            // Swinging round low down, the nose, the tail and the flaps tear white trails out of the air.
            const float whirl = sim.orbit == ORB_NONE && sim.shipY < 900.0f && !sim.shipCrashed && !sim.shipCaught && !sim.shipSplashed ? ClampF((fabsf(sim.shipOmega) - 0.5f) / 1.6f, 0.0f, 1.0f) * std::min(AirOf(sim), 1.0f) : 0.0f;
            if (whirl > 0.02f)
            {
                const Vector3 tips[4] = {{0.0f, 11.8f, 0.0f}, {0.0f, 9.6f, 1.7f}, {0.0f, 1.4f, 2.1f}, {0.0f, 1.4f, -2.1f}};
                for (const Vector3 &p : tips)
                {
                    const int n = (int)(150.0f * whirl * dtSim + RandF(0, 1));
                    for (int i = 0; i < n; ++i)
                    {
                        const float back = RandF(0.0f, 1.0f) * dtSim;           // spread over the way since the last picture
                        const Vector3 q = RotatePoint({p.x, shipY + p.y, p.z}, shipY + SHIP_HEIGHT * 0.5f, sim.shipPitch - sim.shipOmega * back);
                        spawnShip({sim.shipX + q.x, q.y - sim.shipVelocity * back, q.z}, {sim.shipVX * 0.15f + RandF(-0.3f, 0.3f), sim.shipVelocity * 0.15f + RandF(-0.3f, 0.3f), RandF(-0.3f, 0.3f)},
                                      RandF(0.55f, 1.0f), RandF(0.22f, 0.42f) * (0.5f + 0.5f * whirl), P_VENT);
                    }
                }
            }

            float pitchErr = sim.shipPitchTarget - sim.shipPitch;
            if (!sim.shipCrashed && !sim.shipCaught && fabsf(pitchErr) > 0.03f)
            {
                float sgn = (pitchErr > 0.0f) ? 1.0f : -1.0f;
                float cyS2 = shipY + SHIP_HEIGHT * 0.5f;
                float cp = cosf(sim.shipPitch), sp = sinf(sim.shipPitch);
                int n = (int)(60.0f * dtSim + RandF(0, 1));
                const bool space = sim.luna || sim.shipY > EntryTop(sim.planet);         // nothing holds the gas together there
                const float out = space ? 9.0f : 4.0f;

                for (int i = 0; i < n; ++i)
                {
                    Vector3 q = RotatePoint({sgn * 1.2f, shipY + 10.8f, RandF(-0.3f, 0.3f)},
                                            cyS2, sim.shipPitch);
                    spawnShip({sim.shipX + q.x, q.y, q.z},
                        {sim.shipVX + sgn * out * cp + RandF(-0.5f, 0.5f), -sgn * out * sp + RandF(-0.5f, 0.5f) + sim.shipVelocity,
                         RandF(-0.8f, 0.8f)},
                        space ? RandF(0.15f, 0.35f) : RandF(0.8f, 1.6f), space ? RandF(0.10f, 0.20f) : RandF(0.2f, 0.4f), P_VENT);
                }
            }
        }

        // Starship over the water: spray off the surface, then steam. Damage smoulders on the way in.
        if (dtSim > 0.0f && sim.separated && !sim.shipCrashed)
        {
            if (OverSea(sim.planet, place.x) && shipY < 60.0f)
            {
                const float k = sim.shipThrottleActual * ClampF(1.0f - (shipNozzle.y - SEA_Y) / 18.0f, 0.0f, 1.0f);
                const int n = (int)(190.0f * k * dtSim + RandF(0, 1));
                for (int i = 0; i < n && k > 0.02f; ++i)
                {
                    const float a = RandF(0.0f, 6.2832f), sp = RandF(7.0f, 18.0f) * (0.5f + 0.5f * k), r = RandF(0.8f, 2.6f);
                    SpawnParticle(particles, {shipNozzle.x + r * cosf(a), SEA_Y + 0.3f, shipNozzle.z + r * sinf(a)}, {sp * cosf(a), RandF(1.5f, 6.0f), sp * sinf(a)}, RandF(0.8f, 1.8f), RandF(0.35f, 0.8f), (i % 5) ? P_SPRAY : P_CLOUD);
                }
                if (sim.shipSplashed && RandF(0, 1) < 8.0f * dtSim)
                    SpawnParticle(particles, {place.x + RandF(-2, 2), SEA_Y + 0.3f, place.z + RandF(-1, 1)}, {RandF(-1, 1), RandF(1, 3), RandF(-1, 1)}, RandF(2, 4), RandF(0.6f, 1.2f), P_SMOKE);
            }
            if (sim.shipAnomalyActive && !sim.shipSplashed && (sim.shipAnomaly == SHIP_ANOM_TILES || sim.shipAnomaly == SHIP_ANOM_FLAP) && sim.shipEntry > 0)
            {
                // A burnt hole in the belly, or the hinge of a flap on the near side.
                const bool flap = sim.shipAnomaly == SHIP_ANOM_FLAP;
                const Vector3 q = RotatePoint({flap ? 0.2f : 1.0f, shipY + (flap ? 9.0f : 5.5f), flap ? 1.5f : 0.5f}, shipY + SHIP_HEIGHT * 0.5f, sim.shipPitch);
                const float hot = 0.35f + 0.65f * sim.shipHeat;
                const int n = (int)((70.0f + 60.0f * sim.shipAnomalySeverity) * hot * dtSim + RandF(0, 1));
                for (int i = 0; i < n; ++i)
                {
                    const Vector3 v = {sim.shipVX - flow.x * RandF(6, 16) + RandF(-1, 1), sim.shipVelocity - flow.y * RandF(6, 16) + RandF(-1, 1), RandF(-0.5f, 2.0f)};
                    const Vector3 at = {sim.shipX + q.x - sim.shipVX * dtSim + RandF(-0.3f, 0.3f), q.y - sim.shipVelocity * dtSim, q.z + RandF(-0.3f, 0.3f)};
                    spawnShip(at, v, RandF(0.15f, 0.5f), RandF(0.25f, 0.6f), P_FIRE);
                    if (i % 3 == 0) spawnShip(at, v, RandF(0.6f, 1.6f), RandF(0.3f, 0.6f), P_SOOT, 0.7f);
                    if (i % 6 == 0) spawnShip(at, {v.x * 1.4f, v.y * 1.4f, v.z}, RandF(0.3f, 0.7f), 0.08f, P_SPARK);
                }
            }
            // Thrusters while it closes in on the tanker.
            if (sim.orbit == ORB_RENDEZVOUS)
            {
                const float push = std::max(fabsf(sim.shipRcsX), fabsf(sim.shipRcsY));
                const int n = (int)(60.0f * push * dtSim + RandF(0, 1));
                const bool level = fabsf(sim.shipRcsX) > fabsf(sim.shipRcsY);
                for (int i = 0; i < n && push > 0.12f; ++i)
                {
                    const float end = (i % 2) ? 4.4f : -4.6f, sx = sim.shipRcsX > 0 ? -1.0f : 1.0f, sy = sim.shipRcsY > 0 ? -1.0f : 1.0f;
                    const Vector3 at = {sim.shipX + end, shipY + SHIP_HEIGHT * 0.5f + (level ? 0.0f : sy * 1.1f), level ? 1.1f : 0.0f};
                    SpawnParticle(particles, at, {level ? sx * RandF(5, 9) : RandF(-0.8f, 0.8f), sim.shipVelocity + (level ? RandF(-0.8f, 0.8f) : sy * RandF(5, 9)), level ? 1.5f : RandF(-0.8f, 0.8f)}, RandF(0.2f, 0.5f), RandF(0.14f, 0.28f), P_VENT);
                }
            }
        }

        sim.shake = std::max(sim.shake, UpdateBlasts(blasts, particles, dtSim, eye, sim.windNow, sim.planet));
        UpdateWreck(wreck, particles, dtSim, sim.gravity, AirOf(sim), sim.planet);
        // Far from the tower the ship stays where it is and the world runs along below: so does the air.
        const Vector3 passing = sim.orbit != ORB_NONE && sim.shipRemote ? place.Turn({sim.shipVX - (float)sim.orbVt, 0.0f, 0.0f}) : Vector3{0, 0, 0};
        // Another world: the smoke of the last one stays there.
        static int worldWas = 0;
        const int worldNow = (int)sim.realm * 2 + (sim.luna ? 1 : 0);
        if (worldNow != worldWas) { worldWas = worldNow; particles.clear(); }
        UpdateParticles(particles, dtSim, sim.gravity, HasSea(sim.planet), sim.planet, passing);
        // V24.3: wind carries smoke, steam and vented gas sideways.
        if (dtSim > 0.0f)
            for (Particle &p : particles)
                if (p.kind == P_SMOKE || p.kind == P_CLOUD || p.kind == P_VENT || p.kind == P_DIVERTER || p.kind == P_SOOT)
                    p.pos.x += sim.windNow * 1.2f * dtSim;

        // ---------------- CAMERA TARGET (smart director) ----------------

        // A lost booster stays in the picture for a few seconds before the ship takes over.
        const bool watchWreck = sim.boosterCrashed && wreckTime < 7.0f && sim.shipY > 400.0f;
        bool boosterDone = sim.boosterCaught || (sim.boosterCrashed && !watchWreck);
        bool shipDone = sim.shipCaught || sim.shipCrashed;

        float shipCenter = shipY + SHIP_HEIGHT * 0.5f;
        float boosterCenter = boosterY + BOOSTER_HEIGHT * 0.5f;
        float gap = sim.separated ? fabsf(shipCenter - boosterCenter) : 0.0f;

        int mode = 0; // 0 = stack/midpoint, 1 = booster, 2 = ship
        const char *targetLabel = "STACK";

        if (sim.separated)
        {
            if (autoFrame)
            {
                const bool apart = fabsf(place.x - sim.boosterX) + fabsf(place.z - lowZ) > 60.0f;
                if (sim.challengeOn && !(sim.challenge == CHALLENGE_BOOSTER ? boosterDone : shipDone))
                {
                    mode = sim.challenge == CHALLENGE_BOOSTER ? 1 : 2;
                    targetLabel = mode == 1 ? "BOOSTER (YOURS)" : "RUZSHIP (YOURS)";
                }
                // The one that will be yours is the one to see, long before it is handed over.
                else if (sim.challenge == CHALLENGE_SHIP && !shipDone && gap > 20.0f) { mode = 2; targetLabel = "RUZSHIP (YOURS SOON)"; }
                else if (sim.challenge == CHALLENGE_BOOSTER && !boosterDone && gap > 20.0f) { mode = 1; targetLabel = "BOOSTER (YOURS SOON)"; }
                else if (arcade.on && !replaying && arcade.game > G_STAGING && !(arcade.game >= G_ENTRY ? shipDone : boosterDone))
                {
                    mode = arcade.game >= G_ENTRY ? 2 : 1;
                    targetLabel = mode == 1 ? "BOOSTER" : "RUZSHIP";
                }
                else if (flown)
                {
                    mode = flown;
                    targetLabel = mode == 1 ? "BOOSTER (YOURS)" : "RUZSHIP (YOURS)";
                }
                else if (TestHop(sim)) { mode = 2; targetLabel = "RUZSHIP (AUTO)"; }
                else if (gap < 70.0f && !apart && !(boosterDone && !shipDone && sim.shipEntry > 0)) { mode = 0; targetLabel = "BOTH (AUTO)"; }
                else if (boosterDone) { mode = 2; targetLabel = "RUZSHIP (AUTO)"; }
                else if (shipDone) { mode = 1; targetLabel = "BOOSTER (AUTO)"; }
                else if (boosterCenter < shipCenter) { mode = 1; targetLabel = "BOOSTER (AUTO)"; }
                else { mode = 2; targetLabel = "RUZSHIP (AUTO)"; }
            }
            else
            {
                mode = followBooster ? 1 : 2;
                targetLabel = followBooster ? "BOOSTER" : "RUZSHIP";
            }
        }

        if (const char *fo = capturing && sim.separated ? getenv("STARSHIP_SHOT_FOLLOW") : nullptr) mode = atoi(fo);
        watching = sim.separated ? mode : 0;
        {
            const bool swings = watching == 2 && (sim.orbit == ORB_NONE || (sim.orbit == ORB_FREE && sim.help)) && sim.shipEntry > 0 && !sim.shipSplashed && !sim.shipCrashed;
            const float g = watching == 2 ? (sim.orbit == ORB_NONE && !sim.shipCaught && !sim.shipCrashed && !sim.shipSplashed ? sim.shipG : 1.0f) : (watching == 1 && !sim.boosterCaught && !sim.boosterCrashed ? sim.boosterG : 1.0f);
            UpdatePunch(punch, sim.paused || frozen || feel <= 0.0f ? 0.0f : dt * LerpF(0.5f, 1.0f, feel), swings ? sim.shipPitch : 0.0f, g);
        }

        Vector3 desiredTarget = {0, 0, 0};
        float targetSpeed = 0;

        if (!sim.separated)
        {
            desiredTarget.y = sim.stackY + (SHIP_HEIGHT + BOOSTER_HEIGHT) * 0.5f;
            desiredTarget.x = sim.boosterX + 0.5f * STACK_ARM * sinf(sim.boosterRotation);
            desiredTarget.z = 0.5f * (lowZ + place.z);
            targetSpeed = sim.stackVelocity;
        }
        else if (mode == 0)
        {
            desiredTarget.y = (shipCenter + boosterCenter) * 0.5f;
            targetSpeed = (sim.shipVelocity + sim.boosterVelocity) * 0.5f;
        }
        else if (mode == 1)
        {
            desiredTarget.y = boosterCenter;
            targetSpeed = sim.boosterVelocity;
        }
        else
        {
            desiredTarget.y = shipCenter;
            targetSpeed = sim.shipVelocity;
        }

        if (sim.separated)
        {
            if (mode == 0) desiredTarget.x = 0.5f * (place.x + sim.boosterX);
            else if (mode == 1) desiredTarget.x = sim.boosterX;
            else desiredTarget.x = place.x;
            desiredTarget.z = mode == 1 ? lowZ : mode == 0 ? 0.5f * (place.z + lowZ) : place.z;
        }

        // After a breakup high up, stay with the falling pieces.
        const bool fallingShip = mode == 2 && sim.shipCrashed && !sim.shipSplashed && sim.shipY > 20.0f;
        const bool fallingBooster = mode == 1 && sim.boosterCrashed && !sim.boosterSplashed && sim.boosterY > 20.0f;
        if ((fallingShip || fallingBooster) && !wreck.empty())
        {
            Vector3 at = {0, 0, 0};
            float vy = 0.0f;
            for (const WreckPiece &p : wreck) { at = VAdd(at, p.pos); vy += p.vel.y; }
            desiredTarget = Vector3Scale(at, 1.0f / wreck.size());
            desiredTarget.y = std::max(desiredTarget.y, 6.0f);
            targetSpeed = vy / wreck.size();
        }

        if (replaying && !reel.on && !replayPaused && !IsMouseButtonDown(MOUSE_BUTTON_RIGHT))
            cam.yaw += 0.22f * dt;

        // Aim a little low so the vehicle sits above the telemetry bar and its
        // exhaust stays in the picture.
        Vector3 orbitTarget = desiredTarget;
        orbitTarget.y -= sim.separated ? 3.5f : 5.0f;
        // The telescope is what there is to see: closer in, and to where it unfolds.
        const auto scopeAt = [](float age) { return Vector3{0.25f + 0.004f * age * age * Smooth01((age - SCOPE_TIME) / 20.0f), 0.30f + 3.3f * Smooth01(age / SCOPE_FREE) + 0.05f * std::max(age - 7.0f, 0.0f), 0.0f}; };
        const float scopeAge = ScopeAge(sim), scopeNear = mode == 2 && sim.separated && scopeAge > 0.0f ? Smooth01((scopeAge - 3.0f) / 6.0f) * (1.0f - Smooth01((scopeAge - SCOPE_TIME) / 4.0f)) : 0.0f;
        if (scopeNear > 0.0f) orbitTarget = VLerp(orbitTarget, VAdd({sim.shipX, shipCenter - 1.5f, place.z}, scopeAt(scopeAge)), scopeNear);
        const bool instruments = byHand && inFlight;            // they take up more of the bottom of the screen
        if (instruments) orbitTarget.y -= sim.separated ? 6.5f : 5.5f;
        static float gameRoom = 0.0f;                           // and so does a minigame
        gameRoom = LerpF(gameRoom, arcade.on && !replaying && !reel.on && (arcade.game >= 0 || arcade.verdictT < 1.5f) ? 1.0f : 0.0f, SmoothAlpha(1.6f, dt));
        orbitTarget.y -= gameRoom * (sim.separated ? 7.0f : 8.0f) + (inFlight ? 1.0f * punch.drop : 0.0f);
        cam.swing = inFlight ? 0.19f * punch.swing : 0.0f;       // it swings round with the hull
        if (Front() && !inFlight)     // title picture: the pad to the right of the menu
        {
            const float t = SceneTime();
            cam.yaw = -0.30f + 0.26f * sinf(t * 0.07f); cam.pitch = 0.17f + 0.05f * sinf(t * 0.05f);
            const bool hall = !menu.open && (progui::ShowsRocket() || progui::Now() == progui::PAUSE);
            const bool hangar = menu.open ? menu.page == PAGE_HANGAR : hall;       // close enough to judge the paint
            static float round = 0.0f;                           // the bare side of Starship is at the back
            round += ((menu.open && LooksAtShip(menu) ? 1.0f : 0.0f) - round) * SmoothAlpha(2.5f, dt);
            orbitTarget.y += hangar ? 4.0f + 6.0f * round : 1.0f;
            if (hangar) { cam.yaw = -0.20f + (0.45f - 0.27f * round) * sinf(t * 0.16f) + (MY_PI + 1.40f) * round; cam.pitch = 0.08f; }
            const float aside = hall ? 3.0f : hangar ? 21.0f + 2.0f * round : 37.0f;
            orbitTarget.x -= aside * (hangar ? cosf(cam.yaw) : 1.0f);
            if (hangar) orbitTarget.z += aside * sinf(cam.yaw);
        }
        // Closer in while there is something small to see.
        {
            const bool small = mode == 2 && (OnMoon(sim) || (MarsScene(sim) && sim.realm == REALM_SUN) || sim.orbit == ORB_DEPLOY || sim.orbit == ORB_DOCKED || (sim.orbit == ORB_RENDEZVOUS && sim.tankerX < 40.0f) ||
                               (sim.orbit == ORB_MOON_MEET && sim.tankerX > -50.0f) || (sim.orbit == ORB_HOME_WAIT && sim.crewMoved && sim.tankerY < 9.0f));
            const bool closeIn = punch.on && mode == 2 && sim.orbit == ORB_NONE && sim.shipEntry > 0 && sim.shipVelocity < 0.0f && sim.shipY < 190.0f && !sim.shipCrashed && !sim.shipSplashed;
            cam.distance = LerpF(cam.distance, Front() && !inFlight && (menu.open ? menu.page == PAGE_HANGAR : progui::ShowsRocket() || progui::Now() == progui::PAUSE) ? (menu.open ? 40.0f : 58.0f) : StationMission(sim) && mode == 2 && (sim.orbit == ORB_STATION || sim.orbit == ORB_UNDOCK || (sim.orbit == ORB_RENDEZVOUS && sim.tankerX < 60.0f)) ? 44.0f : small ? 30.0f - 15.5f * scopeNear : (instruments ? (sim.separated && sim.shipY < 160.0f && sim.shipVelocity < 0.0f && mode == 2 ? 62.0f : 76.0f) : (closeIn || (mode == 2 && sim.swoop && sim.shipY < 1000.0f && !sim.shipCaught) ? 45.0f : 60.0f) + 8.0f * gameRoom), SmoothAlpha(closeIn ? 1.1f : 0.8f, dt));
        }
        const bool steersCamera = gate && !within && !freeCam.on && !reel.on && !orbitmap::IsOpen();
        if (steersCamera && (pad::RightStick().x != 0.0f || pad::RightStick().y != 0.0f)) cutOff = cheerOff = true;
        // Whoever reaches for the camera while the director is on air gets it.
        if (steersCamera && view == VIEW_DIRECTOR && sim.launched && !replaying && !byHand && !arcade.on && !sim.challengeOn && !Front() &&
            (GetMouseWheelMove() != 0.0f || (IsMouseButtonDown(MOUSE_BUTTON_RIGHT) && fabsf(GetMouseDelta().x) + fabsf(GetMouseDelta().y) > 3.0f) || fabsf(pad::RightStick().x) + fabsf(pad::RightStick().y) > 0.3f ||
             Down(KEY_W) || Down(KEY_A) || Down(KEY_S) || Down(KEY_D) || Down(KEY_Q) || Down(KEY_E)))
        {
            view = VIEW_ORBIT; borrowed = true; settingText = pad::Say("YOUR CAMERA   ({<R3>|6}: BACK TO THE DIRECTOR)"); settingToast = 2.5f;
        }
        // The Earth stands low over the mountains there: look from lower down.
        // On an orbit round it the Moon would lie half behind the readouts: there from further up.
        cam.lower = LerpF(cam.lower, NearMoonGround(sim) ? (sim.orbit != ORB_DESCENT ? 0.16f : 0.0f) : (sim.luna ? -0.13f * (1.0f - Smooth01(((float)sim.orbY - 4000.0f) / 9000.0f)) : 0.0f), SmoothAlpha(0.6f, dt));
        cam.pace = std::max(timeScale, 1.0f);
        {
            const bool alone = inFlight && sim.launched && !hands && !arcade.on && !replaying && !reel.on;
            cam.drift = LerpF(cam.drift, alone ? 0.26f * sinf(0.085f * sim.missionTime) : 0.0f, SmoothAlpha(0.7f, dt));
        }
        cam.round = mode == 2 && !(Front() && !inFlight) ? ChaseYaw(sim) : 0.0f;
        cam.above = cam.round != 0.0f ? 0.64f * ChaseHigh(sim) : 0.0f;
        UpdateCamera(camera, cam, orbitTarget,
                     (sim.separated && mode == 0) ? gap : 0.0f,
                     targetSpeed, dt, steersCamera && view != VIEW_COCKPIT);
        {
            Vector2 head = {0, 0};
            if (steersCamera && view == VIEW_COCKPIT)
            {
                if (IsMouseButtonDown(MOUSE_BUTTON_RIGHT)) head = {GetMouseDelta().x * 0.0035f, GetMouseDelta().y * 0.0035f};
                head.x += ((float)Down(KEY_D) - (float)Down(KEY_A)) * 1.3f * dt + pad::RightStick().x * 1.8f * dt;
                head.y += ((float)Down(KEY_S) - (float)Down(KEY_W)) * 1.0f * dt - pad::RightStick().y * 1.3f * dt;
            }
            cockpit::Turn(head, resetView || view != VIEW_COCKPIT, dt);
        }

        // Air streaks scroll with the camera's vertical speed.
        streakPhase = fmodf(streakPhase + targetSpeed * dtSim, 60.0f);

        // What the air does right now. Sound, shaking, vapour and the readouts all use these.
        const aero::Load airUp = sim.separated ? aero::Load{} : aero::Now(sim, aero::STACK), airShip = sim.separated ? aero::Now(sim, aero::SHIP) : airUp, airBooster = sim.separated ? aero::Now(sim, aero::BOOSTER) : airUp;

        // Which hull the aerodynamics view (F3) is about.
        const bool airOnShip = mode == 2 || (mode == 0 && sim.separated), airOnBooster = mode != 2 || !sim.separated;

        // Fixed, on-board and director views replace the orbit camera.
        const float shipRoll = RollOf(sim);
        ViewSubject subject;
        subject.focus = desiredTarget;
        subject.way = place; subject.low = low; subject.pad = ShipTower(sim); subject.shipX = place.x; subject.shipZ = place.z; subject.shipVX = sim.shipVX; subject.swoop = sim.swoop; subject.shipBank = sim.shipBank + sim.shipOut.bank; subject.shipY = shipY; subject.shipPitch = sim.shipPitch; subject.shipRoll = shipRoll;
        subject.boosterX = sim.boosterX; subject.boosterY = boosterY; subject.boosterRotation = sim.boosterRotation;
        subject.separated = sim.separated;
        subject.onShip = mode == 2 || (mode == 0 && boosterDone && !shipDone);
        subject.shipGone = sim.shipCrashed;
        subject.boosterGone = (sim.boosterCrashed && !(watchWreck && view == VIEW_DIRECTOR)) || (sim.boosterCaught && view == VIEW_DIRECTOR);
        subject.missionTime = sim.missionTime; subject.stagingTime = sim.stagingTime;
        subject.shipVelocity = sim.shipVelocity; subject.boosterVelocity = sim.boosterVelocity;
        subject.launched = sim.launched;
        subject.shipBurning = sim.shipThrottleActual > 0.5f;
        subject.divert = sim.boosterDivert || sim.boosterSplashed;
        subject.wet = sim.boosterSplashed;
        subject.shipDivert = sim.shipDivert || sim.shipSplashed;
        subject.shipWet = sim.shipSplashed;
        subject.inOrbit = sim.orbit != ORB_NONE;
        subject.counting = sim.counting && !cutOff && !Front(); subject.countdown = sim.countdown;
        subject.boosterCaught = sim.boosterCaught; subject.shipCaught = sim.shipCaught;
        subject.followShip = mode == 2 && !boosterDone;
        subject.stagingIn = sim.separated ? 99.0f : (sim.boosterFuel - StagingFuel(sim)) / (0.8f * BoosterBurn(sim));
        subject.shipHeat = sim.shipHeat; subject.step = dt;
        subject.hop = TestHop(sim); subject.fire = StaticFire(sim) ? sim.fireT : -99.0f; subject.fired = sim.fireDone;
        // Whoever flies by hand needs a steady picture.
        subject.live = !byHand && !flown && !arcade.on && !sim.challengeOn && !reel.on;
        const bool marsGround = MarsScene(sim) && sim.orbit == ORB_NONE;
        subject.mars = MarsScene(sim);
        subject.moon = MoonFlight(sim) || MarsFlight(sim) || marsGround; subject.moonSite = NearMoonGround(sim) || (marsGround && shipY < 3000.0f); subject.moonStands = OnMoon(sim) || OnMars(sim);
        subject.moonX = marsGround ? sim.shipTargetX : MOON_SITE_X + sim.moonX; subject.phaseTime = marsGround ? std::max(SinceMars(sim), 0.0f) : sim.orbitT;
        subject.moonY = marsGround ? GROUND_Y + 1.3f : std::max(MoonGroundHeight(sim.moonX - 20.0f, 22.0f), MoonGroundHeight(sim.moonX + 24.0f, 21.0f)) + 1.3f;
        CameraView shown = ApplyView(camera, ((Front() && !inFlight) || reel.on) ? VIEW_ORBIT : view, subject, SceneTime());
        bool closeUp = shown == VIEW_DIRECTOR && director::Close();           // something may stand right in front of the lens
        if (!shotDir.empty())           // test captures can put the camera anywhere
            if (const char *at = getenv("STARSHIP_SHOT_CAM"))
            {
                Vector3 p, t;
                const bool rides = *at == 'b' || *at == 's';         // b or s in front: from the engines of the booster or the ship
                if (sscanf(at + rides, "%f,%f,%f,%f,%f,%f", &p.x, &p.y, &p.z, &t.x, &t.y, &t.z) == 6)
                {
                    if (rides)
                    {
                        const Vector3 from = *at == 'b' ? Vector3{sim.boosterX, sim.separated ? sim.boosterY : sim.stackY, lowZ} : Vector3{PlaceOf(sim).x, sim.separated ? sim.shipY : sim.stackY + BOOSTER_HEIGHT, PlaceOf(sim).z};
                        p = Vector3Add(p, from); t = Vector3Add(t, from);
                    } camera.position = p; camera.target = t; camera.up = {0, 1, 0}; camera.fovy = 50.0f; closeUp = p.y < 40.0f; }
            }
        if (reel.on) { ReelCamera(camera, reel, sim); closeUp = reel.shots[reel.at].cam == REEL_MOONWALK; }
        else
        {
            if (gate && (IsMouseButtonDown(MOUSE_BUTTON_RIGHT) || Down(KEY_W) || Down(KEY_A) || Down(KEY_S) || Down(KEY_D) || Down(KEY_Q) || Down(KEY_E) || GetMouseWheelMove() != 0.0f)) cheerOff = cutOff = true;
            const bool up = partyT > 1.0f && partyT < REEL_AFTER + 16.0f && !replaying && !cheerOff && !(capturing && !shotReel);
            cheer = ClampF(cheer + (up ? 0.45f : -0.6f) * dt, 0.0f, 1.0f);
            if (shown == VIEW_ORBIT && cheer > 0.0f) CheerCamera(camera, cheer);
            // For a few seconds of the countdown: what the people on the ground make of it.
            const bool wanted = !capturing || getenv("STARSHIP_SHOT_CUT");
            if (sim.counting && wanted && !cutOff && !freeCam.on && !Front() && !showHelp && !showDetails && shown == VIEW_ORBIT && sim.challenge == CHALLENGE_NONE &&
                sim.countdown < COUNTDOWN - 0.9f && sim.countdown > COUNTDOWN - 5.4f)
            {
                CrewCamera(camera, COUNTDOWN - sim.countdown);
                closeUp = true;
            }
            // And on the Moon, or on Mars, a while with the two outside.
            if (wanted && !cutOff && !freeCam.on && !Front() && !showHelp && !showDetails && !orbitmap::IsOpen() && shown == VIEW_ORBIT && (OnMars(sim) ? MarsCamera(camera, sim) : MoonwalkCamera(camera, sim))) closeUp = true;
        }
        // Behind the main menu runs a film. In the hangar the usual camera shows the paint.
        const bool filmed = Front() && !inFlight && !tunnel::IsOpen() && (menu.open ? menu.page != PAGE_HANGAR : !progui::ShowsRocket() && progui::Now() != progui::PAUSE) && !(capturing && getenv("STARSHIP_SHOT_CAM"));
        static bool wasFilmed = false;
        if (Front() && !inFlight && filmed != wasFilmed) curtain = std::max(curtain, 0.8f);
        wasFilmed = filmed;
        float dip = 0.0f;
        if (filmed)
        {
            static const float skip = capturing && getenv("STARSHIP_SHOT_TITLE") ? (float)atof(getenv("STARSHIP_SHOT_TITLE")) : 0.0f;
            if (!menu.open) { if (!progui::Camera(camera, dt)) dip = title::Film(camera, menu.shown + skip); }
            else if (menu.page == PAGE_TOUR) { ops::Camera(camera, (ops::Place)menu.place, menu.shown); dip = 1.0f - Smooth01(menu.fresh / 0.45f); }
            else if (menu.page == PAGE_BASE && UpgradeAt(menu) < 0) ops::Camera(camera, ops::ROLLOUT, menu.shown);
            else if (menu.page != PAGE_BASE || !SiteCamera(camera, UpgradeAt(menu), menu.shown)) dip = title::Film(camera, menu.shown + skip);
            closeUp = true;
        }
        // Through the eyes of whoever is aboard the space station.
        {
            static bool caught = false;             // the mouse
            const bool live = afloat && !sim.paused && !capturing;
            const bool want = live && !unseen && IsWindowFocused() && !pad::Used();
            static int settles = 0;                 // the pointer jumps when it is caught: that is not a look
            if (want != caught) { if (want) DisableCursor(); else EnableCursor(); caught = want; settles = 3; }
            else if (settles > 0) --settles;
            if (live || (within && shotAboard))
            {
                station::Hands h;
                if (live)
                {
                    const Vector2 l = pad::LeftStick(), r = pad::RightStick();
                    auto key = [](int k) { return IsKeyDown(k) ? 1.0f : 0.0f; };
                    h.push = {ClampF(key(KEY_D) - key(KEY_A) + l.x, -1.0f, 1.0f), ClampF(key(KEY_SPACE) - std::max(key(KEY_LEFT_SHIFT), key(KEY_LEFT_CONTROL)) + pad::RightTrigger() - pad::LeftTrigger(), -1.0f, 1.0f), ClampF(key(KEY_W) - key(KEY_S) + l.y, -1.0f, 1.0f)};
                    h.look = {(key(KEY_RIGHT) - key(KEY_LEFT)) * 2.0f * dt + r.x * fabsf(r.x) * 2.9f * dt, (key(KEY_UP) - key(KEY_DOWN)) * 1.5f * dt + r.y * fabsf(r.y) * 2.2f * dt};
                    if (caught && !settles) { const Vector2 m = GetMouseDelta(); h.look.x += m.x * 0.0024f; h.look.y -= m.y * 0.0024f; }
                    h.use = IsKeyPressed(KEY_E) || (caught && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) || pad::Pressed(pad::A);
                    h.holds = IsKeyDown(KEY_E) || (caught && IsMouseButtonDown(MOUSE_BUTTON_LEFT)) || pad::Down(pad::A);
                }
                station::Step(visit, h, dt);
                if (shotAboard)         // one place for every picture, with ; between them
                {
                    const char *at = shotAboard;
                    for (size_t i = 0; i < shotNext && strchr(at, ';'); ++i) at = strchr(at, ';') + 1;
                    float q[5] = {0, 0, 0, 0, 0};
                    sscanf(at, "%f,%f,%f,%f,%f", q, q + 1, q + 2, q + 3, q + 4);
                    visit.me.at = {q[0], q[1], q[2]}; visit.me.v = {0, 0, 0}; visit.yaw = q[3]; visit.pitch = q[4];
                }
                const unsigned n = visit.noises;
                visit.noises = 0;
                if (n >> station::NOISE_ALL & 1) PlayChime(SOUND_FANFARE); else if (n >> station::NOISE_DONE & 1) PlayChime(4);
                else if (n >> station::NOISE_TALK & 1) PlayChime(20 + visit.lines % 4);
                else if (n >> station::NOISE_GRAB & 1) PlayChime(9);
                if (n >> station::NOISE_BUMP & 1) PlayBoom(0.05f);
                sim.stationJobs = station::JobsDone(visit);
                if (visit.leave) { sim.aboard = false; sim.castOff = true; curtain = 1.0f; }
            }
            if (within) { station::Eyes(visit, {sim.shipX + sim.tankerX, shipY + SHIP_HEIGHT * 0.5f + sim.tankerY, 0.0f}, camera); shown = VIEW_ORBIT; closeUp = true; }
        }
        // The free camera goes over everything else.
        {
            const Vector3 riding = desiredTarget;
            if (openCam || (openPhoto && freeCam.on && !freeCam.photo)) OpenFreeCam(freeCam, camera, riding, openPhoto, sim.launched && !sim.paused);
            else if (freeCam.on && !capturing && !UpdateFreeCam(freeCam, riding, sim.planet, dt)) CloseFreeCam(freeCam);
            if (freeCam.on && !capturing) { ApplyFreeCam(freeCam, camera); shown = VIEW_ORBIT; closeUp = freeCam.pos.y < 60.0f || Vector3Distance(freeCam.pos, desiredTarget) < 60.0f; }
            if (quickShot && !freeCam.on) freeCam.shoot = true;
            FreeCamLook(freeCam);
        }
        eye = camera.position;
        // Music steps back while the engines are loud.
        if (missionAudio.ready)
        {
            const float roar = ClampF(sim.boosterThrottle + sim.shipThrottleActual * 0.5f, 0.0f, 1.0f) * ClampF(1.0f - boosterY / 2500.0f, 0.25f, 1.0f);
            SetMusic(missionAudio.musicOn ? ((reel.on || cardT >= 0.0f ? 0.80f : 0.55f) - 0.25f * roar) * (VoiceSpeaking() ? 0.6f : 1.0f) : 0.0f, within ? 0.0f : ClampF(camera.position.y / 2500.0f, 0.0f, 1.0f), inFlight ? Tension(sim) : 0.0f);
        }
        // Tests: is what the player looks at in the picture at all, and how large?
        static const char *watchTest = (capturing || unseen) ? getenv("STARSHIP_TEST_WATCH") : nullptr;
        if (watchTest && sim.launched && !within && !filmed && !reel.on)
        {
            static float next = -1.0f;
            const bool hull = shown == VIEW_COCKPIT || shown == VIEW_BOOSTER || shown == VIEW_SHIP || shown == VIEW_FLAP || shown == VIEW_BAY || shown == VIEW_ENGINES;
            if (!hull && (sim.missionTime >= next || sim.missionTime < next - 5.0f))
            {
                next = sim.missionTime + (float)atof(watchTest);
                const bool ofShip = subject.onShip && sim.separated;
                const float flat = ofShip ? place.from : sim.boosterX, base = ofShip ? shipY : boosterY, tall = ofShip ? SHIP_HEIGHT : sim.separated ? BOOSTER_HEIGHT : BOOSTER_HEIGHT + SHIP_HEIGHT, rot = ofShip ? sim.shipPitch : sim.boosterRotation, turnAt = ofShip ? 0.5f * SHIP_HEIGHT : 0.5f * BOOSTER_HEIGHT;
                const Vector3 ahead = Vector3Subtract(camera.target, camera.position);
                Vector2 first = {0, 0}, last = {0, 0};
                int in = 0;
                for (int k = 0; k <= 8; ++k)
                {
                    const float up = tall * k / 8.0f - turnAt;
                    const Vector3 p = (ofShip ? place : low).At({flat + sinf(rot) * up, base + turnAt + cosf(rot) * up, 0.0f});
                    const Vector2 on = GetWorldToScreen(p, camera);
                    const bool front = Vector3DotProduct(Vector3Subtract(p, camera.position), ahead) > 0.0f;
                    if (front && on.x > 0.0f && on.x < GetScreenWidth() && on.y > 0.0f && on.y < GetScreenHeight()) ++in;
                    if (k == 0) first = on;
                    if (k == 8) last = on;
                }
                const bool gone = ofShip ? sim.shipCrashed : sim.boosterCrashed;
                printf("WATCH %.1f view %d mode %d orbit %d %s in %d of 9 size %.0f at %.0f,%.0f y %.0f%s\n", sim.missionTime, (int)shown, mode, (int)sim.orbit, ofShip ? "ship" : "booster", in, 720.0f / GetScreenHeight() * hypotf(first.x - last.x, first.y - last.y), 0.5f * (first.x + last.x) / GetScreenWidth() * 100.0f, 0.5f * (first.y + last.y) / GetScreenHeight() * 100.0f, base, gone ? " GONE" : "");
                if (unseen && !capturing) printf("SIDE %.1f ship x %.1f z %.2f vz %.2f lean %.2f bank %.2f, booster z %.2f vz %.2f lean %.2f, steer %.2f %.2f, help %d%s%s%s%s\n", sim.missionTime, sim.shipX, sim.shipOut.z, sim.shipOut.vz, sim.shipOut.lean, sim.shipOut.bank, sim.boosterOut.z, sim.boosterOut.vz, sim.boosterOut.lean, sim.shipSteer, sim.sideSteer, (int)sim.help, sim.shipCaught ? " SHIP CAUGHT" : "", sim.shipCrashed ? " SHIP LOST" : "", sim.boosterCaught ? " BOOSTER CAUGHT" : "", sim.boosterCrashed ? " BOOSTER LOST" : "");
            }
        }
        const bool inCabin = shown == VIEW_COCKPIT, onBoard = shown == VIEW_BOOSTER || shown == VIEW_SHIP || shown == VIEW_FLAP || shown == VIEW_BAY || inCabin;

        // Camera-relative rendering: always rebase around the camera target.
        const float originY = camera.target.y;
        const float worldCamY = std::max(camera.position.y, 0.0f);   // real height of the camera
        WeatherWorld(MarsScene(sim) ? 1 : sim.luna ? 0 : sim.planet);
        UpdateWeather(dt, worldCamY, frozen);

        // What the engines do around lighting and shutting down.
        afterfire::Stage stages[2];
        float bellPops[2] = {0, 0};
        {
            const bool away = sim.luna || MarsScene(sim);
            stages[0].there = sim.launched && !sim.boosterCrashed && !sim.boosterSplashed && !away;
            stages[0].lit = sim.boosterThrottle > 0.02f ? BoosterEnginesLit(sim) : 0;
            stages[0].caught = sim.boosterCaught && sim.separated;
            stages[0].nozzle = boosterNozzle; stages[0].axis = boosterAxis;
            stages[0].going = sim.separated ? Vector3{sim.boosterVX, sim.boosterVelocity, lowVZ} : Vector3{sim.boosterVX, sim.stackVelocity, lowVZ};
            stages[0].air = std::min(AirOf(sim) * expf(-std::max(boosterY, 0.0f) / 900.0f), 1.0f);
            stages[1].there = sim.separated && !sim.shipCrashed && !HighThrusters(sim);
            stages[1].lit = sim.shipThrottleActual > 0.02f ? (1ull << std::min(ActiveShipEngines(sim), 6)) - 1ull : 0;
            stages[1].caught = sim.shipCaught;
            stages[1].nozzle = shipNozzle; stages[1].axis = place.Aim({-sinf(sim.shipPitch), -cosf(sim.shipPitch), 0.0f});
            stages[1].roll = shipRoll; stages[1].heading = place.heading;
            stages[1].going = place.Turn({sim.shipVX, sim.shipVelocity, sim.shipOut.vz});
            stages[1].air = sim.luna ? 0.0f : std::min(AirOf(sim) * expf(-std::max(shipY, 0.0f) / 900.0f), 1.0f);
            stages[0].seed = sim.anomalySeed + 11u * (unsigned)sim.boosterSerial; stages[1].seed = stages[0].seed + 777u;
            static float was = 0.0f;
            afterfire::Update(stages, dtSim, reelCut || !sim.launched || sim.missionTime < was - 0.5f || sim.missionTime > was + 5.0f, particles, bellPops);
            was = sim.missionTime;
        }

        // What the microphone at the camera picks up, and what the hands feel.
        Ride ride;
        {
            const float air = AirOf(sim), dens = air * expf(-worldCamY / 900.0f), carry = 0.30f + 0.70f * std::min(dens, 1.0f);       // never fully silent
            const bool quiet = dtSim <= 0.0f, onShipHull = shown == VIEW_SHIP || shown == VIEW_FLAP || shown == VIEW_BAY || inCabin;
            const Vector3 ahead = Vector3Normalize(Vector3Subtract(camera.target, camera.position)), side = Vector3Normalize(Vector3CrossProduct(ahead, camera.up));
            FlightMix mix;
            float farAway[2] = {0, 0};
            const float nB = (sim.boosterCrashed || sim.boosterThrottle <= 0.02f) ? 0.0f : boosterEng, nS = (sim.shipCrashed || sim.shipThrottleActual <= 0.02f) ? 0.0f : shipEng;
            for (int k = 0; k < 2; ++k)
            {
                const Vector3 d = Vector3Subtract({k ? place.x : sim.boosterX, k ? shipY : boosterY, k ? place.z : lowZ}, camera.position);
                const float far = Vector3Length(d), thr = k ? sim.shipThrottleActual : sim.boosterThrottle;
                const bool mine = onBoard && (k == 1) == onShipHull;
                VehicleSound &v = mix.vehicle[k];
                farAway[k] = far;
                v.engines = k ? nS : nB;
                v.thrust = (quiet || v.engines <= 0.0f) ? 0.0f : ClampF(mine ? 0.85f * thr : thr * carry * (onBoard && sim.separated ? 0.25f : 1.0f) / (1.0f + far / 140.0f), 0.0f, 1.0f);
                v.pan = far > 1.0f ? Vector3DotProduct(d, side) / far : 0.0f;
                v.delay = std::min(far / 260.0f, 0.8f);
            }
            // Engines that light or stop, whoever gave the order: replays sound the same.
            {
                static int was[2] = {0, 0};
                static float wasT = 0.0f;
                const int lit[2] = {sim.boosterCrashed || sim.boosterThrottle <= 0.02f ? 0 : BoosterEnginesRunning(sim), sim.shipCrashed || sim.shipThrottleActual <= 0.02f ? 0 : ActiveShipEngines(sim)};
                const bool cut = reelCut || sim.missionTime < wasT - 0.5f || quiet;
                for (int k = 0; k < 2; ++k)
                {
                    const float loud = (onBoard ? 0.9f : carry / (1.0f + farAway[k] / 170.0f));
                    if (!cut && lit[k] > was[k] && was[k] == 0) PlayEngineStart(k == 1, loud);
                    else if (!cut && k == 0 && lit[k] > was[k] && sim.boosterPhase == LANDING_BURN) PlayEngineStart(false, loud * 0.45f);
                    else if (!cut && lit[k] < was[k]) PlayEngineStop(k == 1, loud * (lit[k] ? 0.40f : 1.0f));
                    if (!cut && bellPops[k] > 0.0f) PlayAfterfire(k == 1, loud * bellPops[k]);
                    if (!quiet) was[k] = lit[k];
                }
                wasT = sim.missionTime;
            }
            const float near = std::max(onBoard ? 1.0f : 0.0f, 1.0f / (1.0f + (mode == 2 ? farAway[1] : farAway[0]) / 110.0f));
            if (!quiet)
            {
                const float v = (mode == 2) ? sim.shipVelocity : boosterVY;
                mix.wind = ClampF(fabsf(v) / 90.0f, 0.0f, 1.0f) * std::min(air * expf(-worldCamY / 500.0f), 1.0f);
                const float belly = sim.separated && !sim.shipCrashed && !sim.shipCaught ? Smooth01((fabsf(sim.shipPitch) - 0.7f) / 0.5f) : 0.0f;
                if (mode == 2) mix.buffet = near * belly * ClampF(airShip.q / 15000.0f, 0.0f, 1.0f);
                if (mode == 2 && !sim.shipCrashed) mix.plasma = near * ClampF(sim.shipHeat * 1.15f, 0.0f, 1.0f);
                // Thrusters and flaps: the same rule as the puffs that are drawn.
                const bool shipJets = sim.separated && !sim.shipCrashed && !sim.shipCaught && !sim.shipSplashed && (fabsf(sim.shipPitchTarget - sim.shipPitch) > 0.03f || fabsf(sim.shipRcsX) + fabsf(sim.shipRcsY) > 0.12f);
                const bool boosterJets = sim.separated && !sim.boosterCrashed && !sim.boosterCaught && fabsf(sim.boosterRcs) > 0.05f;
                mix.thrusters = std::max(shipJets ? 0.55f / (1.0f + farAway[1] / 45.0f) : 0.0f, boosterJets ? 0.55f / (1.0f + farAway[0] / 45.0f) : 0.0f) * (0.35f + 0.65f * carry);
                // The motors of the flaps and grid fins whirr as fast as those really move.
                static float fold[4] = {}, turn[3] = {}, flapWork = 0.0f, finWork = 0.0f;
                float quickFlap = 0.0f, quickFin = 0.0f;
                for (int i = 0; i < 4; ++i) { quickFlap = std::max(quickFlap, fabsf(sim.flap[i] - fold[i]) / std::max(dtSim, 0.001f)); fold[i] = sim.flap[i]; }
                for (int i = 0; i < 3; ++i) { quickFin = std::max(quickFin, fabsf(sim.gridFin[i] - turn[i]) / std::max(dtSim, 0.001f)); turn[i] = sim.gridFin[i]; }
                flapWork = LerpF(flapWork, ClampF((quickFlap - 0.12f) / 2.0f, 0.0f, 1.0f), SmoothAlpha(12.0f, dt));
                finWork = LerpF(finWork, ClampF((quickFin - 0.25f) / 3.0f, 0.0f, 1.0f), SmoothAlpha(12.0f, dt));
                mix.flaps = std::max(sim.shipCrashed ? 0.0f : flapWork * (onShipHull ? 1.0f : 0.6f * expf(-farAway[1] / 40.0f)),
                                     sim.boosterCrashed ? 0.0f : 0.8f * finWork * (shown == VIEW_BOOSTER ? 1.0f : 0.6f * expf(-farAway[0] / 40.0f)));
                // The pad: water, cold gas, and the siren that sends everybody running.
                const float pad0 = 1.0f / (1.0f + Vector3Distance(camera.position, {0.0f, 0.0f, 0.0f}) / 90.0f) * carry;
                mix.water = deluge.flow * pad0;
                if (!Front() || inFlight) mix.vent = sim.launched ? 0.0f : pad0;
                if (sim.counting) mix.siren = pad0 * 1.5f * ClampF((sim.countdown - 1.0f) / 2.5f, 0.0f, 1.0f) * ClampF((COUNTDOWN - sim.countdown) / 0.3f, 0.0f, 1.0f);

                // Of the one that is in the picture, wherever the camera hangs.
                const bool withShip = mode == 2 || (mode == 0 && sim.separated && boosterDone) || onShipHull, withBooster = !withShip || mode == 0;
                auto low = [](float y) { return ClampF(1.0f - y / 80.0f, 0.0f, 1.0f); };
                const float push[2] = {withBooster ? ThrustFelt(sim.boosterCrashed ? 0.0f : sim.boosterThrottle, nB) : 0.0f, withShip || !sim.separated ? 1.2f * ThrustFelt(sim.shipCrashed ? 0.0f : sim.shipThrottleActual, nS) : 0.0f};
                ride.thrust = ClampF(std::max(push[0], push[1]), 0.0f, 1.0f);
                ride.near = std::min(air + (sim.luna ? 0.4f : 0.0f), 1.0f) * low(push[0] >= push[1] ? boosterY : shipY);
                ride.g = push[0] >= push[1] ? sim.boosterG : sim.shipG;
                ride.heat = withShip && !sim.shipCrashed ? sim.shipHeat : 0.0f;
                ride.jets = (withShip && shipJets) || (withBooster && boosterJets) ? 1.0f : 0.0f;
                const float climb = sim.separated ? (withShip && sim.shipPitch < 0.3f && sim.shipThrottleActual > 0.05f ? sim.shipVelocity : 0.0f) : sim.stackVelocity;
                ride.air = std::max(climb > 0.0f ? Smooth01(((sim.separated ? airShip.q : airUp.q) - 14000.0f) / 46000.0f) : 0.0f, withShip ? mix.buffet / std::max(near, 0.1f) * 0.8f : 0.0f);
                if (withBooster && sim.separated && !sim.boosterCrashed && !sim.boosterCaught) ride.air = std::max(ride.air, 0.75f * Smooth01((airBooster.q - 18000.0f) / 90000.0f));
                ride.still = false;
            }
            mix.launch = sim.launched ? expf(-sim.missionTime / 9.0f) : 0.35f;
            mix.air = std::min(dens, 1.0f);
            mix.board = onBoard ? 1.0f : 0.0f;
            mix.echo = std::min(air, 1.0f) * expf(-worldCamY / 260.0f) * (onBoard ? 0.2f : 1.0f);
            if (tunnel::IsOpen()) mix.wind = tunnel::Roar();
            // The engine test across the highway: far away, but it is heard.
            {
                static bool burned = false;
                const float burn = worldCamY < 1500.0f && !MarsScene(sim) && !sim.luna && !tunnel::IsOpen() ? ops::Now().burn : 0.0f;
                const Vector3 d = Vector3Subtract({ops::TEST_X, ops::TEST_DECK, ops::TEST_Z}, {camera.position.x, camera.position.y, camera.position.z});
                const float far = Vector3Length(d), loud = carry / (1.0f + far / 45.0f);
                VehicleSound &v = mix.vehicle[1];
                if (burn > 0.02f && burn * loud > v.thrust) { v.thrust = ClampF(burn * loud, 0.0f, 1.0f); v.engines = 6.0f; v.pan = far > 1.0f ? Vector3DotProduct(d, side) / far : 0.0f; v.delay = std::min(far / 80.0f, 0.8f); }
                if ((burn > 0.02f) != burned && !sim.launched) { if (burned) PlayEngineStop(true, 0.8f * loud); else PlayEngineStart(true, 0.8f * loud); }
                burned = burn > 0.02f;
            }
            SetFlightSound(mix);
        }
        camera.position.y -= originY;
        camera.target.y -= originY;

        // The more thrust, the more everything shakes: the controller and the picture alike.
        sim.shake *= expf(-2.0f * dt);
        const float force = ShakeForce(setup.shake);
        ride.jolt = sim.shake;
        if (sim.counting) ride.countdown = sim.countdown;
        ride.still = ride.still || sim.paused || frozen || Front();
        const Feel felt = UpdateFeel(ride, force, dt);
        if (inCabin) cockpit::Step(sim, ride.still ? 0.0f : felt.shake + 0.4f * sim.shake, replaying ? dtSim : dt * std::min(timeScale, 2.0f));
        if (felt.shake > 0.002f && !ride.still)
        {
            // Small quick turns of the camera. From the ground only what reaches the ground.
            const bool standing = shown == VIEW_PAD || shown == VIEW_TOWER || (shown == VIEW_DIRECTOR && director::Standing());
            const float a = 0.0034f * felt.shake * (freeCam.on ? 0.35f : 1.0f) * (standing ? 0.4f + 0.6f * ride.near : (onBoard ? 1.7f : 1.0f)) * camera.fovy / 50.0f, tt = SceneTime();
            const float nx = 0.55f * sinf(tt * 47.0f) + 0.45f * sinf(tt * 83.0f + 1.3f), ny = 0.55f * sinf(tt * 59.0f + 2.0f) + 0.45f * sinf(tt * 101.0f), nr = 0.6f * sinf(tt * 39.0f + 4.0f) + 0.4f * sinf(tt * 71.0f + 0.7f);
            const Vector3 way = Vector3Subtract(camera.target, camera.position), ahead = Vector3Normalize(way), side = Vector3Normalize(Vector3CrossProduct(ahead, camera.up)), up = Vector3CrossProduct(side, ahead);
            const float far = Vector3Length(way);
            camera.target = VAdd(camera.target, VAdd(Vector3Scale(side, a * far * nx), Vector3Scale(up, 1.25f * a * far * ny)));
            camera.up = Vector3Normalize(VAdd(up, Vector3Scale(side, 0.9f * a * nr)));
        }
        float shk = sim.shake * std::min(force + 0.25f, 1.25f);

        if (freeCam.on) shk *= 0.4f;
        if (shk > 0.001f && !sim.paused && !frozen)
        {
            float tt = SceneTime();
            float nx = 0.6f * sinf(tt * 43.0f) + 0.4f * sinf(tt * 97.0f + 1.3f);
            float ny = 0.6f * sinf(tt * 51.0f + 2.0f) + 0.4f * sinf(tt * 113.0f);
            float nz = 0.6f * sinf(tt * 37.0f + 4.0f) + 0.4f * sinf(tt * 89.0f + 0.7f);

            if (shown == VIEW_PAD || shown == VIEW_DIRECTOR) shk *= std::min(camera.fovy / 60.0f, 1.0f);
            if (onBoard) shk *= 0.25f;
            Vector3 jit = {nx * shk * 0.35f, ny * shk * 0.5f, nz * shk * 0.35f};
            camera.position = VAdd(camera.position, jit);
            camera.target = VAdd(camera.target, jit);
        }

        if (!freeCam.on && !(Front() && !inFlight)) PunchCamera(punch, camera);

        const float localBoosterY = boosterY - originY;
        const float localShipY = shipY - originY;

        // Max-Q condensation amount (0..1) for whichever stack / ship is climbing.
        float qAmt = 0.0f;
        {
            bool climbing = false;

            if (sim.launched && !sim.separated)
            {
                climbing = sim.stackVelocity > 0.0f;
            }
            else if (sim.separated && sim.shipThrottleActual > 0.05f && sim.shipPitch < 0.3f &&
                     !sim.shipCatching && !sim.shipCaught && !sim.shipCrashed)
            {
                climbing = sim.shipVelocity > 0.0f;
            }

            if (climbing)
            {
                // The air that speeds up round the nose cools down, and its water condenses: near the speed of sound.
                const aero::Load &up = sim.separated ? airShip : airUp;
                qAmt = Smooth01((up.q - 6000.0f) / 22000.0f) * Smooth01((up.mach - 0.78f) / 0.17f) * (1.0f - Smooth01((up.mach - 1.35f) / 0.55f));
            }
        }

        // ---------------- FLAMES ----------------

        // 0 = dense air (tight plume), 1 = vacuum (wide plume)
        // What the engines blow into: the air at that height, and the wind when they point into it.
        auto outside = [&](float y, const aero::Load &wind)
        {
            if (sim.luna || AirOf(sim) <= 0.0f) return Outside{0.0f, 0.0f, 0.0f};
            const aero::Air here = aero::At(sim.planet, std::max(y, 0.0f));
            const float into = std::max(-cosf(wind.alpha), 0.0f);
            return Outside{here.press, sim.planet == 1 ? 0.0f : std::min(here.rho / aero::RHO0, 1.0f), 0.8f * wind.q * into * into};
        };

        // ---------------- HEAT DISTORTION INPUTS ----------------

        float heat[16];
        for (int i = 0; i < 16; ++i) heat[i] = 0.0f;

        auto addHeat = [&](int idx, float wx, float wy, float strength, float radiusUnits, float wz = 0.0f)
        {
            if (strength <= 0.01f) return;

            Vector2 s0 = GetWorldToScreen({wx, wy, wz}, camera);
            Vector2 s1 = GetWorldToScreen({wx + radiusUnits, wy, wz}, camera);
            float pxR = fabsf(s1.x - s0.x);

            heat[idx * 4 + 0] = s0.x / (float)WIDTH;
            heat[idx * 4 + 1] = 1.0f - s0.y / (float)HEIGHT;
            heat[idx * 4 + 2] = ClampF(strength, 0.0f, 1.0f);
            heat[idx * 4 + 3] = ClampF(pxR / (float)HEIGHT, 0.03f, 0.35f);
            heat[idx * 4 + 2] *= std::min(AirOf(sim) * expf(-worldCamY / 500.0f), 1.0f);   // no air, no haze
        };

        auto near30 = [](float y) { return ClampF(1.0f - y / 30.0f, 0.0f, 1.0f); };
        float groundHeat = std::max(sim.boosterThrottle * near30(boosterY),
                                    sim.shipThrottleActual * near30(shipY));

        if (!onBoard)
        {
            addHeat(0, sim.boosterX, localBoosterY - 6.0f, sim.boosterThrottle, 3.5f, lowZ);
            addHeat(1, place.x, localShipY - 3.0f,
                    std::max(sim.shipThrottleActual, sim.shipHeat * 0.8f), 3.0f, place.z);
            addHeat(2, 0.0f, 1.0f - originY, groundHeat, 9.0f);
            addHeat(3, blastX, 3.0f - originY, blastHeat, 12.0f);
        }

        // ---------------- ORBIT MAP ----------------
        {
            orbitmap::Hand hand;
            if (orbitmap::IsOpen() && gate && !showHelp)
            {
                if (IsMouseButtonDown(MOUSE_BUTTON_LEFT) || IsMouseButtonDown(MOUSE_BUTTON_RIGHT)) hand.turn = {GetMouseDelta().x * 0.005f, GetMouseDelta().y * 0.005f};
                hand.turn.x -= ((float)Down(KEY_D) - (float)Down(KEY_A)) * 1.4f * dt + (padFlies ? pad::RightStick().x * 2.0f * dt : 0.0f);
                hand.turn.y += ((float)Down(KEY_W) - (float)Down(KEY_S)) * 1.4f * dt + (padFlies ? pad::RightStick().y * 1.6f * dt : 0.0f);
                hand.zoom = GetMouseWheelMove() + ((float)Down(KEY_E) - (float)Down(KEY_Q)) * 9.0f * dt + (padFlies ? ((float)pad::Down(pad::UP) - (float)pad::Down(pad::DOWN) + (padZoom ? pad::RightTrigger() - pad::LeftTrigger() : 0.0f)) * 9.0f * dt : 0.0f);
                hand.reset = resetView;
                if (!pad::Used() && !capturing) hand.pointer = GetMousePosition();
            }
            if (capturing && sim.launched && !orbitmap::IsOpen() && sim.missionTime > shotTimes[shotNext] - 2.5f)
                if (const char *m = getenv("STARSHIP_SHOT_MAP"))         // "yaw,pitch,zoom": the big one
                {
                    orbitmap::Open(true);
                    sscanf(m, "%f,%f,%f", &hand.turn.x, &hand.turn.y, &hand.zoom);
                }
            if (const char *at = capturing ? getenv("STARSHIP_SHOT_POINT") : nullptr) sscanf(at, "%f,%f", &hand.pointer.x, &hand.pointer.y);
            if (reel.on) orbitmap::Open(false);
            orbitmap::Update(sim, hand, dt);
        }

        // ---------------- DRAW ----------------

        BeginDrawing();
        frametime::Mark(frametime::WORLD_UPDATED);

        const float now = SceneTime();
        const bool nearGround = worldCamY < 1500.0f;
        // The working day of Starbase. It stops for a countdown and goes on after the flight.
        {
            static double opsWas = SceneTime();
            static bool opsSkip = capturing && getenv("STARSHIP_SHOT_OPS");        // test pictures: seconds since the start of the day
            const float alarm = sim.fireDone ? COUNTDOWN + sim.fireT : sim.launched ? COUNTDOWN + sim.missionTime : (sim.counting ? COUNTDOWN - sim.countdown : -1.0f);
            if (opsSkip) { opsSkip = false; for (float left = (float)atof(getenv("STARSHIP_SHOT_OPS")); left > 0.0f; left -= 0.05f) ops::Update(0.05f, -1.0f, sim.twoTowers); }
            ops::Update((float)(SceneTime() - opsWas), alarm, sim.twoTowers);
            opsWas = SceneTime();
        }
        // The ground hands over to the painted planet; the pad and the tower stay much longer.
        const float groundFade = 1.0f - Smooth01((worldCamY - 1500.0f) / 2000.0f), siteFade = 1.0f - Smooth01((worldCamY - 5000.0f) / 3500.0f);
        const float farPlane = worldCamY < 1500.0f ? 9000.0f : 16000.0f;

        if (inCabin) cockpit::Screens(sim);

        // Light and air, plus the engines as moving light sources.
        // In orbit the planet turns below the ship, and the sun moves with it.
        float travelled = 0.0f;
        {
            const float half = 0.5f * (float)Circumference(sim.planet), edge = 9000.0f;
            const bool away = sim.orbit != ORB_NONE;
            const float ground = away ? (float)DownrangeOf(sim) : (sim.shipRemote ? sim.landingMiss : 0.0f);
            if (mode == 2) travelled = ground / (float)PlanetRadius(sim.planet);
            static float handed = 99.0f, last = 0.0f;       // far from the pad the last stretch fades over to open sea
            if (away) { handed = 0.0f; last = ground - sim.shipX; } else handed += dtSim;
            if (mode != 2 || (!away && !sim.shipRemote)) render::PlanetTravel(0.0f, 0.0f, 0.0f);
            else if (!away) render::PlanetTravel(last, 0.0f, Smooth01(handed / 5.0f));
            else
            {
                const float near = (fabsf(ground) - (half - edge)) / (2.0f * edge);
                render::PlanetTravel(ground - sim.shipX, ground - sim.shipX + (ground > 0.0f ? -2.0f : 2.0f) * half, ClampF(near, 0.0f, 0.5f));
            }
        }
        const bool atMoon = sim.luna, moonSite = space::SiteInSight(sim), onMars = MarsScene(sim);         // onMars: the base instead of the launch site
        render::BareGround(onMars);
        const SceneEnv env = space::Light(sim, BuildSceneEnv(sim.planet, worldCamY, travelled), worldCamY);
        std::vector<PointLight> lights;
        const float flick = 0.93f + 0.07f * sinf(now * 47.0f);
        auto engineLight = [&](float x, float y, float thr, float reach, float z = 0.0f)
        {
            // In the dark the whole coast is lit, further around the higher the rocket is.
            const float dark = env.night * Smooth01((thr * reach - 9.0f) / 34.0f), high = std::max(y, 0.0f);
            const float far = LerpF(reach, reach + 110.0f + 3.8f * std::min(high, 900.0f), dark);
            const float k = thr * flick * 5.0f * (1.0f + 0.25f * dark) / (1.0f + dark * high / 700.0f);
            lights.push_back({{x, y, z}, far, {1.0f * k, LerpF(0.55f, 0.62f, dark) * k, LerpF(0.30f, 0.36f, dark) * k}});
        };
        if (!sim.boosterCrashed && boosterVis > 0.03f)
            engineLight(boosterNozzle.x + boosterAxis.x * 5.0f, std::max(boosterNozzle.y + boosterAxis.y * 5.0f, 2.5f), boosterVis, LerpF(26.0f, 48.0f, sqrtf(std::min(ActiveBoosterEngines(sim) / 33.0f, 1.0f))), boosterNozzle.z + boosterAxis.z * 5.0f);
        // Fire in the trench lights the walls and the apron at both ends.
        const float trenchFire = atMoon || onMars ? 0.0f : (fabsf(sim.boosterX) < 1.6f && fabsf(lowZ) < 3.0f ? sim.boosterThrottle * expf(-std::max(boosterY, 0.0f) / 11.0f) * sqrtf(ActiveBoosterEngines(sim) / 33.0f) : 0.0f);
        if (trenchFire > 0.03f)
            for (int s = -1; s <= 1; s += 2)
                lights.push_back({{s * 8.0f, GROUND_Y + 1.6f, 0.0f}, 20.0f, {3.6f * trenchFire * flick, 1.9f * trenchFire * flick, 0.9f * trenchFire * flick}});
        if (!sim.shipCrashed && sim.shipThrottleActual > 0.03f)
            engineLight(place.x, std::max(shipY - 3.0f, 2.5f), sim.shipThrottleActual * 0.7f, 32.0f, place.z);
        if (!sim.shipCrashed && sim.shipHeat > 0.05f)
            lights.push_back({{place.x, shipY + 2.0f, place.z}, 16.0f, {4.0f * sim.shipHeat, 1.5f * sim.shipHeat, 0.7f * sim.shipHeat}});
        if (sim.separated && sim.stagingBlast > 0.03f)
        {
            const float k = 7.0f * sim.stagingBlast * flick;
            lights.push_back({{shipNozzle.x, shipNozzle.y - 1.0f, shipNozzle.z + 2.0f}, 26.0f, {0.95f * k, 0.66f * k, 0.50f * k}});
        }
        if (onMars && worldCamY < 900.0f) MarsLamps(sim, env.night, lights);
        if (nearGround && !onMars && !atMoon) WorkFire(lights);
        BlastLights(blasts, now, lights);
        if (!reel.on) FireworkLights(fireworks, lights);

        // What moves on its own, for the picture that is put together from several frames.
        {
            const Vector3 b0 = {boosterNozzle.x + 0.6f * boosterAxis.x, boosterNozzle.y + 0.6f * boosterAxis.y, boosterNozzle.z + 0.6f * boosterAxis.z};
            render::Hull(0, b0, {b0.x - (BOOSTER_HEIGHT + 0.6f) * boosterAxis.x, b0.y - (BOOSTER_HEIGHT + 0.6f) * boosterAxis.y, b0.z - (BOOSTER_HEIGHT + 0.6f) * boosterAxis.z}, 2.3f);
            const Vector3 up = Vector3Normalize(Vector3Subtract(place.At({shipFlat.x + sinf(sim.separated ? sim.shipPitch : sim.boosterRotation), shipFlat.y + cosf(sim.separated ? sim.shipPitch : sim.boosterRotation), shipFlat.z}), shipNozzle));
            render::Hull(1, Vector3Add(shipNozzle, Vector3Scale(up, -0.6f)), Vector3Add(shipNozzle, Vector3Scale(up, 13.4f)), 2.5f);
        }
        render::Inside(inCabin || within);
        render::Exact(capturing || movie::On());
        render::SetUpscaling(capturing ? shotUpscale : setup.upscale);
        if (!capturing && !movie::On()) render::Pace(frametime::Budget());
        render::Prepare(env, lights, camera, originY, worldCamY, WIDTH, HEIGHT);

        CrewScene people;
        people.time = now;
        people.planet = sim.planet;
        people.alarm = sim.fireDone ? COUNTDOWN + sim.fireT : sim.launched ? COUNTDOWN + sim.missionTime : (sim.counting ? COUNTDOWN - sim.countdown : -1.0f);
        people.cheer = sinceCatch; people.blast = sinceBlast;
        people.party = (sim.boosterCaught && sim.shipCaught && partyT > 0.0f) ? partyT : -1.0f;
        people.eye = eye;

        SiteLook built;
        for (int i = 0; i < UPGRADES; ++i) built.level[i] = LevelOf(i);
        built.arms = mechaShip;
        built.resting = RestingBoosters();
        if (capturing && built.level[UP_HANGAR] > 0) for (int i = 0; i < built.level[UP_HANGAR]; ++i) built.resting.push_back({14 + i, 2 + 3 * i});
        if ((int)built.resting.size() > built.level[UP_HANGAR]) built.resting.resize(built.level[UP_HANGAR]);
        built.program = program::On();
        if (built.program)
        {
            for (int i = 0; i < program::FACILITIES; ++i) built.hall[i] = program::Get().level[i];
            built.follow = inFlight && sim.launched;
            built.aim = {sim.separated || TestHop(sim) ? ShipGround(sim, sim.shipX) : sim.shipX, sim.shipY, 0.0f};
        }
        ShowSite(built);

        // Collect the solid scenery: once per planet what never moves, every
        // frame only the moving parts.
        auto scenery = [&]()
        {
            TowersMoved();
            DrawLaunchPad(mecha.boosterQDOut);
            DrawScenery(sim.planet);
            DrawStarbase(sim.planet, now, people);
            DrawTower(now, mecha.open, mecha.carriage, mecha.shipQDOut);
            DrawTown(sim.planet);
        };
        bool siteChanged = false;
        const int site = onMars ? 100 + sim.marsBase : sim.planet + 1000 + 10 * built.Key();
        if (sceneryPlanet != site && !atMoon)
        {
            sceneryPlanet = site;
            geo::BeginStatic();
            if (onMars) DrawMarsSite(sim.marsBase); else scenery();
            geo::EndStatic();
            siteChanged = true;
            TraceLog(LOG_INFO, "SCENERY: %d triangles", geo::StaticTriangles());
        }
        static int siteFrame = 0;
        if (atMoon)
        {
            geo::BeginFrame();
            geo::Moving moving;
            DrawMoonGear(sim, shipRoll);
            if (NearMoonGround(sim) && worldCamY < 900.0f) DrawMoonBase(sim, now, eye);
            DrawDebris(particles);
            geo::EndFrame();
        }
        else if (onMars)
        {
            geo::BeginFrame();
            geo::Moving moving;
            DrawMoonGear(sim, shipRoll);
            DrawCruiseWings(sim, shipRoll);
            if (nearGround && !sim.shipRemote) DrawMarsLife(sim, now, eye);
            DrawDebris(particles);
            geo::EndFrame();
        }
        else if (nearGround || (siteFade > 0.0f && ++siteFrame % 20 == 0))       // from far away the arms need not be up to date
        {
            geo::BeginFrame();
            scenery();
            DrawWindFlags(now, sim.windNow);
            if (TestHop(sim)) { geo::Moving moving; DrawHopLegs(sim); }
            DrawDebris(particles);
            geo::EndFrame();
        }
        // Coming down somewhere else on the planet: the place on the screen is not the real one yet, so there is no base below.
        const bool elsewhere = sim.orbit == ORB_ENTRY && !onMars && fabs(DownrangeOf(sim) - sim.shipX) > 900.0;
        const bool padInSight = !(sim.shipRemote && mode == 2) && !elsewhere && !atMoon;

        // Ice on the full tanks shakes off on the way up; the bells glow while they burn.
        VehicleLook boosterLook, shipLook;
        {
            const bool fitting = menu.open && menu.page == PAGE_HANGAR;
            boosterLook.livery = shotPaint[0] >= 0 ? shotPaint[0] : (fitting && menu.paintB >= 0 ? menu.paintB : BoosterPaint());
            shipLook.livery = InLander(sim) ? 0 : (shotPaint[1] >= 0 ? shotPaint[1] : (fitting && menu.paintS >= 0 ? menu.paintS : ShipPaint()));
            const float up = sim.launched ? sim.missionTime : 0.0f;
            boosterLook.wear = sim.boosterWear;
            boosterLook.frost = (sim.boosterCaught ? 0.0f : 1.0f) * expf(-std::max(up - 1.0f, 0.0f) / 16.0f);
            boosterLook.burn = boosterVis;
            boosterLook.lit = ActiveBoosterEngines(sim);
            boosterLook.gimbal = sim.boosterGimbal;
            boosterLook.serial = sim.boosterSerial;
            boosterLook.fins = sim.gridFin;
            shipLook.flaps = sim.flap;
            shipLook.heat = sim.shipHeat;
            shipLook.scorch = sim.shipScorch;
            shipLook.frost = sim.shipScorch > 0.05f ? 0.0f : expf(-std::max(up - 2.0f, 0.0f) / 45.0f);
            if (atMoon || onMars) boosterLook.lit = 0;
            shipLook.burn = HighThrusters(sim) ? 0.0f : sim.shipThrottleActual;
            shipLook.kind = InLander(sim) ? SHIP_LANDER : SHIP_STANDARD;
            shipLook.lit = ActiveShipEngines(sim);
            shipLook.serial = InLander(sim) ? sim.boosterSerial - 10 > 0 ? sim.boosterSerial - 10 : 1 : sim.boosterSerial + (sim.crewMoved ? 29 : 27);
            if (MarsMission(sim)) shipLook.serial = 29 + sim.marsBase;
        }
        bool inMirror = false;       // what wet ground shows may be simpler
        auto drawVehicles = [&]()
        {
            rlPushMatrix();
            rlTranslatef(sim.boosterX, 0.0f, lowZ);
            if (low.lean != 0.0f) { const float mid = localBoosterY + BOOSTER_HEIGHT * 0.5f; rlTranslatef(0.0f, mid, 0.0f); rlRotatef(low.lean * RAD2DEG, low.kx, low.ky, 0.0f); rlTranslatef(0.0f, -mid, 0.0f); }
            if (!sim.boosterCrashed && !atMoon && !onMars)
            {
                if (vehicleModels.boosterLoaded)
                    DrawBoosterModel(vehicleModels, localBoosterY,
                                   localBoosterY + BOOSTER_HEIGHT * 0.5f,
                                   sim.boosterRotation, boosterLook);
                else
                {
                    DrawBooster(localBoosterY, sim.boosterRotation, sim.boosterThrottle,
                                sim.gridFinDeploy, sim.gridFinDeflection);
                    DrawBoosterDetails(localBoosterY, sim.boosterRotation);
                }
            }
            rlPopMatrix();

            // Starship is pitched about its own centre for belly-flop and flip.
            if (!sim.shipCrashed)
            {
                const float shipC = localShipY + SHIP_HEIGHT * 0.5f;
                rlPushMatrix();
                rlTranslatef(place.x, shipC + MeetShift(sim), place.z);
                rlRotatef(-place.heading * RAD2DEG, 0.0f, 1.0f, 0.0f);
                if (place.lean != 0.0f) rlRotatef(place.lean * RAD2DEG, place.kx, place.ky, 0.0f);
                rlRotatef(-sim.shipPitch * RAD2DEG, 0.0f, 0.0f, 1.0f);
                rlRotatef(shipRoll * RAD2DEG, 0.0f, 1.0f, 0.0f);
                rlTranslatef(0.0f, -shipC, 0.0f);
                if (vehicleModels.starshipLoaded)
                {
                    DrawStarshipModel(vehicleModels, localShipY, shipLook, ScopeMission(sim) ? 0.0f : sim.doorOpen);
                    if (ScopeMission(sim)) DrawScopeDoor(vehicleModels, localShipY, shipLook, sim.doorOpen);
                }
                else
                {
                    DrawStarship(localShipY, sim.shipThrottleActual > 0.05f, sim.shipHeat, 0.12f + sim.shipPitch * 0.42f);
                    DrawStarshipDetails(localShipY);
                }
                rlPopMatrix();
            }
            DrawWreck(wreck, originY);

            // Company in orbit.
            const Vector3 centre = {sim.shipX, localShipY + SHIP_HEIGHT * 0.5f, sim.orbit != ORB_NONE ? place.z : 0.0f};
            for (int i = 0; i < SatellitesOut(sim) && sim.separated; ++i)
            {
                float age;
                const Vector3 p = SatellitePosition(sim, i, age);
                if (age > 0.0f && age < 260.0f && sim.orbit != ORB_ENTRY && sim.orbit != ORB_NONE) DrawSatellite(vehicleModels, VAdd(centre, p), age);
            }
            if (const float age = ScopeAge(sim); age > 0.0f && age < 300.0f && sim.separated && sim.orbit != ORB_ENTRY && sim.orbit != ORB_NONE && !sim.shipCrashed)
                DrawTelescope(vehicleModels, VAdd(centre, scopeAt(age)), age);
            const bool visits = StationMission(sim) && (sim.orbit == ORB_RENDEZVOUS || sim.orbit == ORB_STATION || sim.orbit == ORB_UNDOCK || (sim.orbit == ORB_WAIT && sim.undocked && sim.tankerY < 600.0f));
            if (visits) station::DrawOutside({centre.x + sim.tankerX, centre.y + sim.tankerY, 0.0f}, sim.missionTime, sim.orbit == ORB_STATION ? Smooth01(sim.orbitT / 2.0f) : (sim.orbit == ORB_UNDOCK ? 1.0f - Smooth01(sim.orbitT / 1.4f) : 0.0f), within && !freeCam.on);
            const bool tanker = StationMission(sim) ? false : sim.orbit == ORB_RENDEZVOUS || sim.orbit == ORB_DOCKED || ((sim.orbit == ORB_WAIT || sim.orbit == ORB_MOON_WAIT || sim.orbit == ORB_MARS_WAIT) && sim.refuelled && sim.tankerY < 600.0f);
            if (tanker)
            {
                rlPushMatrix();
                rlTranslatef(centre.x + sim.tankerX, centre.y + sim.tankerY, 0.0f);
                rlRotatef(-90.0f, 0.0f, 0.0f, 1.0f);
                rlRotatef(142.2f, 0.0f, 1.0f, 0.0f);         // back to back, one row of its ports straight down
                rlTranslatef(0.0f, -SHIP_HEIGHT * 0.5f, 0.0f);
                VehicleLook other;
                other.serial = sim.boosterSerial + 28;
                other.kind = SHIP_TANKER;
                other.frost = 0.75f;
                DrawStarshipModel(vehicleModels, 0.0f, other);
                rlPopMatrix();
                if (sim.orbit == ORB_DOCKED) DrawDockingStruts(vehicleModels, {centre.x, centre.y + 1.38f, 0.0f}, ClampF(std::min(sim.orbitT, 17.0f - sim.orbitT), 0.0f, 1.0f));
            }
            // Round the Moon: first the ship that comes for the crew, then the lander they left.
            const bool meets = sim.orbit == ORB_MOON_MEET, leaves = sim.orbit == ORB_HOME_WAIT && sim.crewMoved && sim.tankerY < 600.0f;
            if (meets || leaves)
            {
                rlPushMatrix();
                rlTranslatef(centre.x + sim.tankerX, centre.y + sim.tankerY + MeetShift(sim), 0.0f);
                rlRotatef(-90.0f, 0.0f, 0.0f, 1.0f);
                rlTranslatef(0.0f, -SHIP_HEIGHT * 0.5f, 0.0f);
                VehicleLook other;
                other.kind = meets ? SHIP_STANDARD : SHIP_LANDER;
                other.serial = meets ? sim.boosterSerial + 29 : std::max(sim.boosterSerial - 10, 1);
                DrawStarshipModel(vehicleModels, 0.0f, other);
                rlPopMatrix();
                if (meets) DrawDockingStruts(vehicleModels, {centre.x, centre.y - 1.38f + MeetShift(sim), 0.0f}, ClampF(std::min(sim.orbitT - MEET_DOCK, MEET_END - sim.orbitT), 0.0f, 1.0f));
            }
        };
        auto drawScenerySolids = [&]()
        {
            if (atMoon || (onMars && (siteFade <= 0.003f || sim.orbit != ORB_NONE))) { geo::DrawMovingMesh(render::Solid(SOLID_SCENERY, SurfaceLook{}), render::WorldShift()); return; }
            if (!padInSight || siteFade <= 0.003f) return;
            SurfaceLook look;
            Material &mat = render::Solid(SOLID_SCENERY, look, siteFade);
            geo::DrawStaticMesh(mat, render::WorldShift());
            geo::DrawMovingMesh(mat, render::WorldShift());
            if (!onMars) { DrawWorkSolids(mat, render::WorldShift()); DrawTowerModels(env.night, siteFade, false); }
        };
        // The rockets around the site. still: only those that never move, wherever they are.
        auto drawParked = [&](bool still)
        {
            if (!vehicleModels.starshipLoaded || (!still && (!padInSight || siteFade <= 0.003f || camera.position.y + originY > 1200.0f))) return;
            const Vector3 look = Vector3Normalize(Vector3Subtract(camera.target, camera.position));
            const float shift = render::WorldShift().m13;
            for (const ParkedRocket &p : onMars ? MarsShips(sim.marsBase) : ParkedRockets(now))
            {
                if (still && p.moves) continue;
                const Vector3 at = {p.pos.x, p.pos.y + shift, p.pos.z};
                if (!still)
                {
                    const Vector3 d = Vector3Subtract({at.x, at.y + 8.0f, at.z}, camera.position);
                    const float dist = Vector3Length(d), side = acosf(ClampF(Vector3DotProduct(d, look) / std::max(dist, 0.01f), -1.0f, 1.0f));
                    const float view = atanf(tanf(camera.fovy * 0.5f * DEG2RAD) * 2.1f);
                    if (dist > 14.0f && side > view + asinf(11.0f / dist)) continue;      // out of the picture
                }
                rlPushMatrix();
                rlTranslatef(at.x, at.y, at.z);
                rlRotatef(p.yaw, 0.0f, 1.0f, 0.0f);
                VehicleLook k;
                const float away = Vector3Distance({at.x, at.y + 6.0f, at.z}, camera.position);
                if (inMirror && away > 75.0f) { rlPopMatrix(); continue; }
                k.coarse = still || inMirror || away > 34.0f;
                k.wear = p.wear;
                k.serial = p.serial;
                k.kind = p.kind;
                k.frost = p.frost;
                k.burn = p.burn; k.lit = p.burn > 0.02f ? 6 : 0;
                if (p.booster) DrawBoosterModel(vehicleModels, 0.0f, 8.5f, 0.0f, k);
                else DrawStarshipModel(vehicleModels, 0.0f, k);
                rlPopMatrix();
            }
        };

        bool noSignal = false;
        if (!orbitmap::Covers() && !tunnel::IsOpen())        // nobody sees the scene behind those
        {
        // The sharp shadows follow the action offshore.
        const float shadowX = camera.target.x;
        if (atMoon) render::ShadowFocus({sim.shipX + 12.0f, std::min(shipY, 60.0f) + 6.0f, -8.0f}, 40.0f);
        else if (sim.shipDivert && mode == 2 && shipY < 160.0f) render::ShadowFocus({place.x, 10.0f, place.z}, 44.0f);
        else if (sim.boosterDivert && boosterY < 160.0f && fabsf(shadowX - sim.boosterX) < 70.0f && sim.boosterX > COAST_X) render::ShadowFocus({sim.boosterX, 10.0f, lowZ}, 44.0f);
        else render::ShadowFocus({0.0f, 15.0f, -3.0f}, 42.0f);
        BlastMarks(blasts);
        static const bool bald = unseen && getenv("STARSHIP_TEST_BALD");       // tests: what do the trees cost
        const bool wild = !atMoon && !onMars && padInSight && siteFade > 0.003f && !bald;       // trees, or boulders
        if (groundFade > 0.003f && !atMoon) { ReadyTerrain(sim.planet); if (wild) nature::Ready(sim.planet); }
        if (!atMoon) render::SiteShadow([&]() { geo::DrawStaticMesh(render::Solid(SOLID_SCENERY, SurfaceLook{}), render::WorldShift()); if (wild) nature::Draw(sim.planet, 1.0f, true); if (!onMars) DrawTowerModels(env.night, 1.0f, true); drawParked(true); }, siteChanged);
        render::ShadowPass([&]() { drawScenerySolids(); drawVehicles(); });

        render::Clouds(AirOf(sim) > 0.5f ? WeatherClouds(camera, now) : CloudLook{});
        // On board the hull is right next to the lens, so bring the near plane in.
        const float nearPlane = (onBoard || closeUp) ? 0.25f : (shown == VIEW_PAD || (shown == VIEW_DIRECTOR && director::Long()) ? 4.0f : 1.0f);
        auto below = [&](float x) { return OverSea(sim.planet, x) ? SEA_Y + 0.1f : (fabsf(x) < 1.35f) ? GROUND_Y + 1.1f : (fabsf(x) < DECK_HALF ? DECK_TOP : GROUND_Y + 0.1f); };
        const float groundB = below(boosterNozzle.x), groundS = (sim.boosterCaught && !sim.shipDivert && !sim.twoTowers && !atMoon && !onMars) ? BOOSTER_HEIGHT : below(shipNozzle.x);
        // Rain leaves the ground wet enough to mirror the site and the fire; the sea mirrors a rocket that comes down on it.
        {
            const float pools = HasSea(sim.planet) && !atMoon ? deluge.soaked : 0.0f;       // without air it boils away or freezes
            render::Soak(pools);
            const bool soaked = (env.wet > 0.05f || (pools > 0.05f && hypotf(eye.x, eye.z) < 130.0f)) && worldCamY < 260.0f, atSea2 = HasSea(sim.planet) && ((!sim.boosterCrashed && boosterY < 130.0f && sim.boosterX > COAST_X - 12.0f) || (sim.separated && !sim.shipCrashed && shipY < 130.0f && place.x > COAST_X - 12.0f));
            if (padInSight && !onMars && !onBoard && nearGround && (soaked || atSea2))
                render::Mirror(soaked && !(atSea2 && camera.target.x > COAST_X) ? GROUND_Y : SEA_Y, soaked, nearPlane, farPlane,
                    [&](bool all)
                    {
                        const bool a = boosterLook.coarse, b = shipLook.coarse;
                        inMirror = boosterLook.coarse = shipLook.coarse = true;
                        if (all) { drawScenerySolids(); drawParked(false); }
                        drawVehicles();
                        inMirror = false; boosterLook.coarse = a; shipLook.coarse = b;
                    },
                    [&]()
                    {
                        if (!sim.boosterCrashed)
                        {
                            DrawBoosterExhaust(boosterNozzle, boosterJet, boosterVis, outside(boosterY, airBooster), boosterEng, BoosterEnginesLit(sim), turning ? 1000.0f : std::max(0.0f, boosterNozzle.y - groundB));
                        }
                        if (!sim.shipCrashed && !HighThrusters(sim))
                            DrawShipExhaust(shipNozzle, shipJet, sim.shipThrottleActual, outside(shipY, airShip), shipEng, sim.separated ? std::max(0.0f, shipNozzle.y - groundS) : 0.0f, shipRoll, place.heading);
                    });
            else render::NoMirror();
        }
        frametime::Mark(frametime::SHADOWS);
        render::BeginScene();
        if (groundFade > 0.999f && siteFade > 0.999f && !atMoon)
        {
            BeginMode3DEx(camera, nearPlane, farPlane);
            render::SolidFirst([&]() { DrawTerrain(sim.planet, 1.0f); if (wild) nature::Draw(sim.planet, 1.0f); drawScenerySolids(); });
            EndMode3D();
        }
        render::DrawSky();
        space::Draw(sim, eye);

        BeginMode3DEx(camera, nearPlane, farPlane);

            if (moonSite) DrawMoonGround(space::SiteX(sim), sim.shipX, (float)MOON_RADIUS, 1.0f - Smooth01((worldCamY - 900.0f) / 1500.0f));
            if (groundFade > 0.003f && !atMoon)
            {
                DrawTerrain(sim.planet, groundFade);
                if (HasSea(sim.planet))
                {
                    SeaLook look;
                    look.wind = ClampF(0.22f + 0.25f * WeatherSkyOvercast() + 0.45f * WeatherStorm(), 0.0f, 1.0f);
                    look.green = sim.planet == 3 ? 1.0f : 0.0f;
                    if (splashAge < 30.0f) look.splash = {splashAt, splashSide, splashAge, splashPower};
                    const float blast = (sim.boosterCrashed || !atSea) ? 0.0f : boosterVis * ClampF(1.0f - (boosterNozzle.y - SEA_Y) / 26.0f, 0.0f, 1.0f);
                    look.wash = {boosterNozzle.x, 0.0f, 9.0f + 9.0f * blast, blast};
                    if (OverSea(sim.planet, place.x) && sim.separated && !sim.shipCrashed && shipY < 60.0f)
                    {
                        const float k = sim.shipThrottleActual * ClampF(1.0f - (shipNozzle.y - SEA_Y) / 22.0f, 0.0f, 1.0f);
                        look.wash = {shipNozzle.x, shipNozzle.z, 7.0f + 7.0f * k, k};
                    }
                    DrawSea(look, groundFade);
                }
            }
            if (wild) { nature::Draw(sim.planet, groundFade * siteFade); nature::Grass(sim.planet, groundFade * siteFade); }
            drawScenerySolids();
            drawParked(false);
            drawVehicles();

            // Contact shadows go on the solid scene, before anything see-through.
            EndMode3D();
            frametime::Mark(frametime::SOLIDS);
            render::Occlusion(nearPlane, farPlane);
            const float lookX = camera.target.x - camera.position.x, lookY = camera.target.y - camera.position.y, lookZ = camera.target.z - camera.position.z;
            render::CloudsBehind(nearPlane, farPlane, onBoard ? 12.0f : std::max(4.0f, sqrtf(lookX * lookX + lookY * lookY + lookZ * lookZ)));
            frametime::Mark(frametime::SHADED);
            BeginMode3DEx(camera, nearPlane, farPlane);

            // Smoke and vapour, sorted back to front.
            if (nearGround && padInSight && !onMars) DrawDelugeJets(deluge, now);
            if (padInSight && siteFade > 0.003f) { if (!onMars) DrawNightLights(sim.planet, siteFade); else if (sim.orbit == ORB_NONE) DrawMarsLights(sim, env.night, siteFade, now); }
            if (nearGround && padInSight && !onMars) DrawStarbaseVapour(sim.planet, now, sim.windNow);
            if (qAmt > 0.03f)
                DrawMaxQ(place, shipY, ClampF(qAmt * (0.75f + 0.6f * WeatherWetness()), 0.0f, 1.0f), now);
            const Mover movers[2] = {{{place.x, shipY + 0.5f * SHIP_HEIGHT, place.z}, sim.separated ? Vector3{sim.shipVX, sim.shipVelocity, sim.shipOut.vz} : Vector3{sim.boosterVX, sim.boosterVelocity, lowVZ}},
                                     {{sim.boosterX, boosterY + 0.5f * BOOSTER_HEIGHT, lowZ}, {sim.boosterVX, sim.boosterVelocity, lowVZ}}};
            DrawParticles(particles, movers, 2);
            // Before sunrise and after sunset the sun still reaches the gas high above the dark ground.
            if (!atMoon && !onMars) trail::Draw(sim, eye, std::max(env.night * 0.85f, 1.0f - Smooth01((env.sunDir.y - 0.10f) / 0.40f)) * 0.85f + 0.15f, 1.0f);
            DrawBlasts(blasts, now);
            if (!reel.on) DrawFireworks(fireworks);

            // On the test site a ship tries out its engines.
            if (nearGround && padInSight && !onMars && !atMoon && ops::Now().burn > 0.02f)
                DrawShipExhaust({ops::TEST_X, ops::TEST_DECK + 0.1f, ops::TEST_Z}, {0.0f, -1.0f, 0.0f}, ops::Now().burn, outside(0.0f, airShip), 6.0f, ops::TEST_DECK - GROUND_Y - 1.2f, 0.0f);
            if (nearGround && padInSight && !onMars && !atMoon && ops::Now().burn > 0.02f)       // and the deflector turns the fire round
                DrawShipExhaust({ops::TEST_X - 2.6f, GROUND_Y + 0.9f, ops::TEST_Z}, Vector3Normalize({-1.0f, 0.07f, 0.0f}), 0.55f * ops::Now().burn, outside(0.0f, airShip), 6.0f, 1000.0f, 0.0f);

            // Flames leave the real nozzle end of the vehicle, whatever its attitude.
            // Over the opening they run down to the diverter, next to the mount to the ground.
            DrawTrenchFire(trenchFire, now);
            if (atMoon) DrawMoonDust(sim);
            if (onMars) DrawMarsDust(sim);
            if (!sim.boosterCrashed && !turning && !atMoon && !onMars)
                DrawPlumeGroundWash(boosterNozzle.x, std::max(groundB, groundB < GROUND_Y + 0.5f ? groundB : DECK_TOP), std::max(0.0f, boosterY - groundB),
                                    sim.boosterThrottle * (fabsf(boosterNozzle.x) < 1.35f ? 0.45f : 1.0f), fabsf(boosterNozzle.x) < 1.35f ? 1.5f : 3.0f, boosterNozzle.z);
            if (!sim.shipCrashed && sim.separated && !sim.boosterCaught && !atMoon && !onMars)
                DrawPlumeGroundWash(shipNozzle.x, groundS, std::max(0.0f, shipY - groundS), sim.shipThrottleActual, 1.8f, shipNozzle.z);

            render::FlushSmoke();
            if ((setup.ghost || race::Now()) && !reel.on && !replaying && !Front()) DrawGhosts(vehicleModels, sim, originY, now);

            if (!sim.boosterCrashed && !atMoon && !onMars)
            {
                const float room = turning ? 1000.0f : std::max(0.0f, boosterNozzle.y - groundB);
                DrawBoosterExhaust(boosterNozzle, boosterJet, boosterVis, outside(boosterY, airBooster), boosterEng, BoosterEnginesLit(sim), room);
                // Fast entry: the air squeezed ahead of the engine section glows.
                const float glow = sim.separated ? Smooth01((airBooster.q - 45000.0f) / 80000.0f) * ClampF((-sim.boosterVelocity - 60.0f) / 60.0f, 0.0f, 1.0f) : 0.0f;
                if (glow > 0.02f)
                    for (int i = 0; i < 10; ++i)
                    {
                        const float a = i * 0.6283f, w = 0.8f + 0.2f * sinf(now * 23.0f + i * 1.9f);
                        render::Glow({boosterNozzle.x + 0.95f * cosf(a), boosterNozzle.y - 0.1f, boosterNozzle.z + 0.95f * sinf(a)}, 0.9f, {255, 120, 62, 255}, 0.34f * glow * w);
                    }
            }
            if (!sim.shipCrashed)
            {
                const float room = sim.separated ? std::max(0.0f, shipNozzle.y - groundS) : 0.0f;   // hot-staging: boxed in
                if (HighThrusters(sim)) DrawLanderExhaust(sim.shipX, shipY, sim.shipPitch, sim.shipThrottleActual, GROUND_Y);
                else DrawShipExhaust(shipNozzle, shipJet, sim.shipThrottleActual, outside(shipY, airShip), shipEng, room, shipRoll, place.heading);
                if (punch.flash > 0.02f) render::Glow({punch.ringAt.x, punch.ringAt.y, punch.ringAt.z + 0.6f}, 5.0f + 6.0f * punch.flash, {255, 178, 104, 255}, 0.42f * std::min(punch.flash, 1.0f));
                render::Plasma({place.x, shipY + SHIP_HEIGHT * 0.5f, place.z},
                               place.Aim({sinf(sim.shipPitch), cosf(sim.shipPitch), 0.0f}), SHIP_HEIGHT * 0.5f, sim.shipHeat, place.Turn(flow));
            }

            afterfire::Draw(stages, now);
            render::FlushGlow();
            EndMode3D();
            render::CloudsFront();
            BeginMode3DEx(camera, nearPlane, farPlane);
            if (AirOf(sim) > 0.0f && !onBoard && !closeUp && !(freeCam.on && !freeCam.ride))
                DrawSpeedStreaks(streakPhase, targetSpeed, originY, camera.target.x);
            if (showAero && !onBoard && !reel.on && !Front())
                for (int k = 0; k < 2; ++k) if (k ? airOnShip : airOnBooster) aeroview::Smoke(sim, k, originY, camera.position, now);
            if (AirOf(sim) > 0.5f || env.dust > 0.0f) DrawWeather3D(camera, worldCamY, originY, sim.windNow, now);
        EndMode3D();
        if (AirOf(sim) > 0.5f)
        {
            rlPushMatrix();
            rlScalef(render::Scale(), render::Scale(), 1.0f);
            DrawWeatherVeil(worldCamY);
            DrawWeatherFlash();
            rlPopMatrix();
        }
        if (inCabin) cockpit::Draw(sim, camera, ride.still ? 0.0f : felt.shake + 0.4f * sim.shake);
        if (within && !freeCam.on) station::DrawInside(visit, camera, camera.fovy);
        render::EndScene();
        frametime::Mark(frametime::SPRITES);
        // On board the ship the picture breaks up while plasma is all around the antennas.
        {
            float bad = 0.0f;
            if ((shown == VIEW_SHIP || shown == VIEW_FLAP || shown == VIEW_BAY) && !sim.paused)
            {
                bad = Smooth01((sim.shipHeat - 0.25f) / 0.55f);
                const float slot = fmodf(now, 7000.0f) / 1.1f;
                noSignal = bad > 0.55f && Hash01((unsigned)slot * 7u + 5u) < 0.16f && slot - floorf(slot) < 0.75f;
            }
            else if (shown == VIEW_BOOSTER && !sim.paused) bad = 0.55f * Smooth01((airBooster.q - 60000.0f) / 90000.0f);
            render::Reception(bad, noSignal);
        }
        {
            Vector4 ring = BlastRing(blasts, camera, originY, (float)WIDTH / (float)HEIGHT);
            if (ring.w <= 0.0f && !freeCam.on) ring = PunchRing(punch, camera, originY, (float)WIDTH / (float)HEIGHT);
            render::Shock(ring);
        }
        render::Present(heat);
        }
        frametime::Mark(frametime::PRESENTED);
        orbitmap::DrawBig(sim, WIDTH, HEIGHT, HudBar(WIDTH, HEIGHT) + 6);
        if (freeCam.shoot)
        {
            SavePicture(freeCam);
            PlayShutter();
            if (!freeCam.on) { settingText = freeCam.saved; settingToast = 3.0f; }
        }
        const bool clean = freeCam.on;      // nothing over the picture
        if (onMars && !clean && !Front() && !reel.on && !orbitmap::Covers()) DrawMarsLater(sim, WIDTH, HEIGHT);
        if (!clean && !Front() && !orbitmap::Covers() && !reel.on && !inCabin && !within) space::Names(sim, camera, showHelp ? 0.0f : 1.0f);
        if ((setup.ghost || race::Now()) && !clean && !reel.on && !replaying && !Front() && !showHelp && !orbitmap::Covers()) DrawGhostNames(sim, camera, originY, watching, WIDTH, HEIGHT, HEIGHT - HudBar(WIDTH, HEIGHT));

        HudInfo hud;
        hud.stream = streamView;
        hud.noSignal = noSignal;
        hud.map = orbitmap::IsOpen();
        hud.cockpit = inCabin;
        hud.career = given();
        hud.daily = DailyNow();
        hud.race = race::Now();
        hud.cameraName = hud.map ? "ORBIT MAP" : (MoonFlight(sim) && (shown == VIEW_PAD || shown == VIEW_TOWER)) ? "LUNAR GROUND CAMERA" : (onMars && (shown == VIEW_PAD || shown == VIEW_TOWER)) ? "MARS GROUND CAMERA" : (shown == VIEW_PAD && camera.position.x > 60.0f) ? (HasSea(sim.planet) ? "BEACH CAMERA" : "FIELD CAMERA") : (shown == VIEW_DIRECTOR ? director::ShotName() : ViewName(shown));
        hud.music = missionAudio.musicOn;
        hud.targetName = hud.map ? "" : (shown == VIEW_ORBIT || shown == VIEW_PAD || shown == VIEW_TOWER) ? targetLabel : "";
        const bool arcadeOn = arcade.on && !replaying && !reel.on;
        hud.timeScale = arcadeOn ? 1.0f : timeScale;
        hud.showHelp = showHelp;
        hud.showDetails = showDetails && !hud.map;       // it would push the numbers of the map over the planet
        hud.showAero = showAero && !hud.map;
        hud.quality = render::Quality();
        hud.muted = missionAudio.muted;
        hud.pad = pad::Used();
        hud.lever = setup.lever != LEVER_DIRECT || !hud.pad ? 0 : lever.on ? 1 : levered ? 2 : 0;
        hud.hands = padBooster ? 1 : padShip ? 2 : 0;
        const bool titleOnly = Front() && !inFlight;
        if (std::max(curtain, dip) > 0.0f) DrawRectangle(0, 0, WIDTH, HEIGHT, Fade(Color{4, 6, 10, 255}, Smooth01(std::max(curtain, dip))));
        const bool padBar = setup.bar && !within && hud.pad && !Front() && !clean && !reel.on && !showHelp && !(streamView && inFlight) && cardT < 0.0f;
        PadBarShown(padBar);
        const int aboveBar = HEIGHT - HudBar(WIDTH, HEIGHT) - PadBarRoom(HEIGHT);       // where the free part of the picture ends
        if (byHand && !reel.on && !Front() && !clean && !inCabin && !showHelp && !hud.map && cardT < 0.0f) guide::Marks(sim, camera, originY, (float)GetTime(), WIDTH, HEIGHT, HEIGHT - HudBar(WIDTH, HEIGHT));
        if (within && !freeCam.on) { if (!Front() && !clean && !showHelp && !sim.paused) station::Panel(visit, WIDTH, HEIGHT); if (showHelp) DrawHelp(WIDTH, HEIGHT); }
        else if (!Front() && !reel.on && !clean && cardT < 0.0f) { DrawHUD(sim, hud, WIDTH, HEIGHT); DrawTimeOfDayLabel(); DrawWeatherLabel(); }

        if (showAero && !within && !showHelp && !titleOnly && !Front() && !clean && !reel.on && !hud.map && cardT < 0.0f)
        {
            if (!onBoard) for (int k = 0; k < 2; ++k) if (k ? airOnShip : airOnBooster) aeroview::Arrows(sim, k, originY, camera);
            aeroview::Panel(sim, airOnShip, WIDTH);
            aeroview::JetPanel(sim, airOnShip, 16, 72);
        }

        if (!Front() && !reel.on && !clean && !showHelp && !within) { DrawFirePanel(sim, WIDTH, aboveBar); if (!hud.map) DrawFirstLight(sim, WIDTH, HEIGHT); }

        // ---------------- BANNERS ----------------

        const int CX = WIDTH / 2;
        if (sim.counting && sim.countdown > 0.0f && !showHelp && !Front() && !clean)
            BoldText(TextFormat("%.0f", ceilf(sim.countdown)), CX, 112, 62, Fade(WHITE, 0.92f), ALIGN_CENTER);

        // One call-out at a time, most urgent first.
        {
            const char *call = nullptr;
            Color cc = WHITE;
            const bool flying = sim.separated && !sim.shipCrashed && !sim.shipCaught && !sim.shipCatching;
            if (flying && sim.shipFuel <= 0 && !sim.shipSplashed && (sim.orbit != ORB_FREE || sim.shipVelocity < -8.0f)) { call = "ENGINES OUT - SHIP FALLING"; cc = UI_BAD; }
            else if (sim.hotStageActive) { call = "HOT-STAGING"; cc = UI_WARN; }
            else if (const float t = sim.missionTime - std::max(sim.backupTime, sim.anomalyTime + 0.9f); sim.backupTime >= 0.0f && sim.boosterPhase == LANDING_BURN && t >= 0.0f && t < 2.2f) { call = "BACKUP ENGINE TAKES OVER"; cc = UI_GOOD; }
            else if (sim.anomalyActive && sim.missionTime - sim.anomalyTime < 2.6f) { call = sim.anomaly == ANOM_LANDING_ENGINE && sim.anomalySeverity < 0.5f ? "CENTER ENGINE DID NOT LIGHT" : AnomalyName(sim.anomaly); cc = UI_BAD; }
            else if (sim.boosterDivert && !sim.boosterCrashed && sim.missionTime - std::max(sim.divertTime, sim.anomalyTime + 2.6f) < 3.5f)
            {
                if (SeaPlanned(sim)) call = HasSea(sim.planet) ? "BIG RUZ HEADS OUT TO SEA" : "BIG RUZ HEADS FOR THE OPEN FIELD";
                else { call = HasSea(sim.planet) ? "CATCH ABORTED - DIVERTING OFFSHORE" : "CATCH ABORTED - DIVERTING"; cc = UI_WARN; }
            }
            else if (CatchForced(sim) && sim.anomalyActive && AnomalyDiverts(sim.anomaly) && !sim.boosterCrashed && sim.separated && sim.missionTime - std::max(sim.anomalyTime, sim.stagingTime) < 6.0f) { call = "ABORT OVERRIDDEN - GOING FOR THE CATCH"; cc = UI_WARN; }
            else if (!sim.boosterDivert && sim.goTime >= 0.0f && sim.missionTime - sim.goTime < 3.0f && !sim.boosterCrashed) { call = "TOWER IS GO FOR CATCH"; cc = UI_GOOD; }
            else if (sim.shipAnomalyActive && sim.missionTime - sim.shipAnomalyTime < 2.6f) { call = ShipAnomalyName(sim.shipAnomaly); cc = UI_BAD; }
            else if (TestHop(sim) && !sim.shipCrashed && !sim.shipSplashed && sim.launched && sim.shipEntry < 2 && sim.shipHeat < 0.12f)
            {
                if (sim.missionTime < 3.0f) { call = "LIFTOFF"; cc = UI_WARN; }
                else if (sim.hopStep == 1 && sim.hopT > 0.0f) { call = "TEN KILOMETRES: HANGING ON ONE ENGINE"; cc = UI_GOOD; }
                else if (sim.hopStep == 1 && sim.shipLandEngines < 3 && sim.shipEngineT < 3.0f) { call = sim.shipLandEngines == 2 ? "ONE ENGINE OFF: TWO LEFT" : "TWO ENGINES OFF: ONE LEFT"; cc = UI_INFO; }
                else if (sim.hopStep == 2 && sim.shipY > 0.80f * HOP_TOP) { call = "BELLY FLOP"; cc = UI_TURN; }
            }
            else if (sim.shipDivert && !onMars && !TestHop(sim) && !sim.shipCrashed && !sim.shipSplashed && sim.missionTime - std::max(sim.shipDivertTime, sim.shipAnomalyTime + 2.6f) < 3.5f)
            { call = sim.shipRemote ? "TOWER OUT OF REACH" : (HasSea(sim.planet) ? "RUZSHIP DIVERTING OFFSHORE" : "RUZSHIP DIVERTING"); cc = UI_WARN; }
            else if (sim.orbit == ORB_ARRIVED && sim.orbitT < 5.0f) { call = "RUZSHIP IS IN ORBIT"; cc = UI_GOOD; }
            else if (sim.orbit == ORB_DOCKED && sim.orbitT < 3.5f) { call = "DOCKED"; cc = UI_GOOD; }
            else if (sim.orbit == ORB_STATION && sim.orbitT < 3.5f) { call = "DOCKED WITH THE SPACE STATION"; cc = UI_GOOD; }
            else if (sim.orbit == ORB_STATION && !sim.beenAboard && !replaying) { call = pad::Say("PRESS {<A>|T} TO GO ABOARD"); cc = Fade(WHITE, 0.66f + 0.30f * sinf((float)GetTime() * 3.0f)); }
            else if (sim.orbit == ORB_UNDOCK && sim.orbitT < 4.0f) { call = "UNDOCKED"; cc = UI_INFO; }
            else if (sim.orbit == ORB_DEORBIT) { call = "DEORBIT BURN"; cc = UI_WARN; }
            else if (!replaying && CanSkip(sim) && !sim.rush && timeScale <= 1.01f && SkipLeft(sim) > 23.0f && !hud.map) { call = pad::Say("PRESS {<A>|T} TO SKIP AHEAD"); cc = Fade(WHITE, 0.62f + 0.30f * sinf((float)GetTime() * 3.0f)); }
            else if (MoonFlight(sim) && flying)
            {
                const float t = sim.orbitT;
                auto say = [&](const char *what, Color c) { call = what; cc = c; };
                if (sim.trimming) say("COURSE CORRECTION", UI_INFO);
                else if (sim.orbit == ORB_MOON_BURN) say("BURN FOR THE MOON", UI_WARN);
                else if (sim.orbit == ORB_OUTBOUND && t < 5.0f) say("RUZSHIP IS ON ITS WAY TO THE MOON", UI_GOOD);
                else if (sim.orbit == ORB_MOON_BRAKE) say("LUNAR ORBIT BURN", UI_WARN);
                else if (sim.orbit == ORB_MOON_ORBIT && t < 5.0f) say("RUZSHIP IS IN ORBIT AROUND THE MOON", UI_GOOD);
                else if (sim.orbit == ORB_MOON_LOWER) say("DESCENT BURN", UI_WARN);
                else if (sim.orbit == ORB_DESCENT && t < 5.0f) say("LANDING BURN", UI_WARN);
                else if (sim.orbit == ORB_TOUCHDOWN && t < 4.0f) say("FINAL DESCENT", UI_WARN);
                else if (sim.orbit == ORB_SURFACE && t < 8.0f) say("RUZSHIP IS ON THE MOON", UI_GOOD);
                else if (sim.orbit == ORB_SURFACE && ToNextEvent(sim) > 0.0 && ToNextEvent(sim) < 10.0) say(TextFormat("LIFTOFF IN %.0f", ceil(ToNextEvent(sim))), WHITE);
                else if (sim.orbit == ORB_MOON_LIFTOFF && t < 5.0f) say("LIFTOFF FROM THE MOON", UI_WARN);
                else if (sim.orbit == ORB_MOON_MEET && t < 4.0f) say("BACK IN LUNAR ORBIT", UI_GOOD);
                else if (sim.orbit == ORB_MOON_MEET && t < 11.0f) say("A RUZSHIP COMES TO TAKE THE CREW HOME", UI_INFO);
                else if (sim.orbit == ORB_MOON_MEET && t > MEET_DOCK && t < MEET_DOCK + 4.0f) say("DOCKED", UI_GOOD);
                else if (sim.orbit == ORB_HOME_WAIT && t < 5.0f) say("CREW ON BOARD - THE LANDER STAYS IN ORBIT", UI_GOOD);
                else if (sim.orbit == ORB_HOME_BURN) say("BURN FOR HOME", UI_WARN);
                else if (sim.orbit == ORB_HOMEBOUND && t < 5.0f) say("RUZSHIP IS ON ITS WAY HOME", UI_GOOD);
                else if (!replaying && CanRush(sim) && !sim.rush && timeScale <= 1.01f && ToNextEvent(sim) > 60.0 && !hud.map) say(pad::Say("PRESS {<A>|T} TO SKIP AHEAD"), Fade(WHITE, 0.62f + 0.30f * sinf((float)GetTime() * 3.0f)));
            }
            else if (MarsFlight(sim) && flying)
            {
                const float t = sim.orbitT;
                auto say = [&](const char *what, Color c) { call = what; cc = c; };
                if (sim.trimming) say("COURSE CORRECTION", UI_INFO);
                else if (sim.orbit == ORB_MARS_BURN) say("BURN FOR MARS", UI_WARN);
                else if (sim.orbit == ORB_MARS_CRUISE && sim.realm == REALM_EARTH && t < 5.0f) say("RUZSHIP IS ON ITS WAY TO MARS", UI_GOOD);
                else if (sim.orbit == ORB_MARS_CRUISE && sim.realm == REALM_MARS && ToNextEvent(sim) < 14.0) say(ToNextEvent(sim) > 0.0 ? TextFormat("ENTRY IN %.0f", ceil(ToNextEvent(sim))) : "ENTRY", WHITE);
                else if (!replaying && CanRush(sim) && !sim.rush && timeScale <= 1.01f && ToNextEvent(sim) > 60.0 && !hud.map) say(pad::Say("PRESS {<A>|T} TO SKIP AHEAD"), Fade(WHITE, 0.62f + 0.30f * sinf((float)GetTime() * 3.0f)));
            }
            else if (sim.stagingTime >= 0.0f && sim.missionTime - sim.stagingTime < 2.5f) call = "STAGE SEPARATION";
            else if (qAmt > 0.85f) { call = "MAX-Q"; cc = UI_INFO; }
            else if (flying && sim.shipHeat > 0.12f && (sim.shipPitch > 1.2f || sim.orbit == ORB_ENTRY) && !sim.challengeOn) { call = onMars ? "INTO THE AIR OF MARS" : "RE-ENTRY"; cc = UI_WARN; }
            else if (flying && sim.shipEntry == 2 && sim.shipPitch > 0.30f && !sim.shipSplashed) { call = "FLIP MANEUVER"; cc = UI_TURN; }
            else if (sim.separated && sim.boosterPhase == LANDING_BURN && sim.boosterEngineT < 2.0f)
                call = TextFormat("LANDING BURN: %d ENGINES", BoosterEnginesRunning(sim));
            else if (flying && sim.shipThrottleActual > 0.02f && sim.shipAutoland && sim.shipEngineT < 1.6f)
                call = TextFormat("LANDING BURN: %d ENGINE%s", sim.shipLandEngines, sim.shipLandEngines > 1 ? "S" : "");
            if (call && !within && !Front() && !reel.on && !clean && !arcadeOn)
            {
                const float cap = ClampF(HEIGHT / 36.0f, 18.0f, 34.0f);
                if (hud.map) BoldText(call, WIDTH - 18, HEIGHT - HudBar(WIDTH, HEIGHT) - 30, 18, cc, ALIGN_RIGHT);       // the path is in the middle of the map
                else
                {
                    BoldText(call, CX + 1.5f, 75.5f, cap, Fade(BLACK, 0.45f * cc.a / 255.0f), ALIGN_CENTER);
                    BoldText(call, CX, 74, cap, cc, ALIGN_CENTER);
                }
            }
        }

        if (arcadeOn && !Front() && !showHelp && !clean && challengeT < 2.5f) DrawArcade(arcade, sim, WIDTH, HEIGHT);

        // Replay overlay
        if (replaying && !reel.on && !clean)
        {
            float frac = (frames.size() > 1)
                ? ClampF(replayT / (REC_DT * (float)(frames.size() - 1)), 0.0f, 1.0f) : 1.0f;
            const char *rt = replayPaused ? pad::Say("REPLAY - PAUSED{|   (Y EXIT)}")
                                          : TextFormat(pad::Say(timeScale < 100.0f ? "REPLAY %.2fx{|   (Y EXIT, P PAUSE, , . SPEED)}" : "REPLAY %.0fx{|   (Y EXIT, P PAUSE, , . SPEED)}"), timeScale);
            int bx = WIDTH / 2 - 260, by = aboveBar - 78;

            DrawRectangle(bx, by, 520, 54, Fade(BLACK, 0.75f));
            DrawCircle(bx + 20, by + 19, 6, (fmodf((float)GetTime(), 1.0f) < 0.6f) ? UI_BAD : MAROON);
            UiText(rt, bx + 36, by + 10, 18, WHITE);
            DrawRectangle(bx + 12, by + 38, 496, 6, {40, 50, 60, 255});
            DrawRectangle(bx + 12, by + 38, (int)(496.0f * frac), 6, UI_BAD);
        }

        // Result messages stay for 5 seconds, then fade out.
        if (sim.shipCaught || sim.shipCrashed || sim.shipSplashed) shipMsgTime += dt;
        else shipMsgTime = 0.0f;

        wreckTime = sim.boosterCrashed ? wreckTime + dtSim : 0.0f;
        if (sim.boosterCaught || sim.boosterCrashed || sim.boosterSplashed) boosterMsgTime += dt;
        else boosterMsgTime = 0.0f;

        auto banner = [&](float t, int y, int w, int h, const char *text, int fs,
                          Color col, const char *sub)
        {
            if (t <= 0.0f || t > 5.0f || within || Front() || reel.on || clean || showHelp || (careerT > 0.0f && starsT > 0.0f) || challengeT > 2.5f || (arcadeOn && (arcade.game >= 0 || arcade.verdictT < 1.9f))) return;
            float a = ClampF(5.0f - t, 0.0f, 1.0f);
            const int mid = hud.map ? 18 + w / 2 : WIDTH / 2;
            if (hud.map) y += 60;
            DrawRectangle(mid - w / 2, y, w, h, Fade(Color{4, 6, 8, 255}, 0.70f * a));
            DrawRectangle(mid - w / 2, y, w, 3, Fade(col, a));
            BoldText(text, mid, sub ? y + 28.0f : y + h * 0.5f + 1.0f, fs * 0.76f, Fade(WHITE, a), ALIGN_CENTER);
            if (sub) UiTextCentered(sub, mid, y + 46, 16, Fade(col, a));
        };

        const char *shipSub = TextFormat("ACCURACY %.0f / 100   GRADE %s   (%.1f M/S, %+.0f M OFF)",
                                         sim.shipScore, GradeFor(sim.shipScore),
                                         sim.shipCatchSpeed * 10.0f, sim.shipCatchOffset * 10.0f);
        const char *boosterSub = TextFormat("ACCURACY %.0f / 100   GRADE %s   (%.1f M/S, %+.0f M OFF)",
                                            sim.boosterScore, GradeFor(sim.boosterScore),
                                            sim.boosterCatchSpeed * 10.0f, sim.boosterCatchOffset * 10.0f);

        static float fireMsg = 0.0f;
        fireMsg = StaticFire(sim) && sim.fireDone ? fireMsg + dt : 0.0f;
        if (fireMsg > 0.0f)
        {
            const int got = FirePoints(sim);
            banner(fireMsg, 96, 600, 74, sim.fireStopped ? "ENGINES SHUT DOWN BY THE COMPUTER" : "STATIC FIRE COMPLETE", 24, sim.fireStopped ? UI_BAD : UI_GOOD,
                   sim.fireStopped ? "TOO FAR FROM THE PLAN FOR TOO LONG" : TextFormat("ALL 33 ENGINES   -   %d%% OF THE TIME ON THE PLAN   -   GRADE %s", got, GradeFor((float)got)));
        }
        if (TestHop(sim) && sim.shipSplashed && !sim.shipCrashed)
            banner(shipMsgTime, 96, 640, 74, fabsf(sim.shipX - HOP_PAD_X) < HOP_PAD_R ? "RUZSHIP LANDED - TEN KILOMETRES AND BACK" : "RUZSHIP LANDED NEXT TO THE CIRCLE", 22, UI_GOOD,
                   TextFormat("ACCURACY %.0f / 100   GRADE %s   (%.1f M/S, %.0f M FROM THE MIDDLE)", sim.shipScore, GradeFor(sim.shipScore), sim.shipCatchSpeed * 10.0f, fabsf(sim.shipX - HOP_PAD_X) * 10.0f));
        else if (sim.shipCaught)
            banner(shipMsgTime, 96, 560, 74, "RUZSHIP CAUGHT", 24, UI_GOOD, shipSub);
        else if (OnMars(sim))
            banner(sim.landClock >= 0.0 && SinceMars(sim) < 10.0f ? shipMsgTime : 0.0f, 92, 600, 74, sim.marsBase ? "RUZSHIP IS ON MARS" : "THE FIRST PEOPLE ON MARS", 24, UI_GOOD,
                   sim.shipRemote ? TextFormat("DAY %d   -   %.1f M/S   -   %.0f KM FROM THE BASE", CruiseDay(sim), sim.shipCatchSpeed * 10.0f, fabsf(sim.landingMiss) / 100.0f)
                                  : TextFormat("DAY %d   -   %.1f M/S   -   %.0f M FROM THE MIDDLE OF THE PAD", CruiseDay(sim), sim.shipCatchSpeed * 10.0f, fabsf(sim.shipX) * 10.0f));
        else if (sim.shipSplashed)
            banner(shipMsgTime, 92, 600, 74, OverSea(sim.planet, sim.shipSplashX) ? "RUZSHIP SPLASHDOWN" : (FreeMission(sim) ? "RUZSHIP LANDED" : "RUZSHIP DOWN IN THE OPEN FIELD"), 24, UI_INFO,
                   sim.shipRemote ? TextFormat("%.0f KM FROM THE TOWER   -   %.1f M/S", fabsf(sim.landingMiss) / 100.0f, sim.shipCatchSpeed * 10.0f)
                                  : TextFormat("%.1f M/S%s%s", sim.shipCatchSpeed * 10.0f, sim.shipAnomalyActive ? "   -   " : "", sim.shipAnomalyActive ? ShipAnomalyName(sim.shipAnomaly) : ""));
        else if (sim.shipCrashed && sim.shipY > 20.0f)
            banner(shipMsgTime, 96, 560, 60, "RUZSHIP LOST - BROKE UP DURING RE-ENTRY", 22, UI_BAD, nullptr);
        else if (sim.shipCrashed)
            banner(shipMsgTime, 96, 560, FreeMission(sim) ? 74 : 60, "RUZSHIP CRASHED", 27, UI_BAD, FreeMission(sim) && landingKept ? TextFormat("%.0f M/S DOWN   -   %.0f M/S SIDEWAYS   -   TILTED %.0f DEG", std::max(lastDown, 0.0f) * 10.0f, lastSide * 10.0f, lastTilt * RAD2DEG) : nullptr);
        if (landMore && !within && !clean && !showHelp && !hud.map)
        {
            const std::string offer = pad::Say(drill ? "{<A>|SPACE}  SAME LANDING AGAIN          {<X>|R}  ANOTHER ONE" : "{<A>|SPACE}  TRY THE LANDING AGAIN          {<X>|R}  NEW FLIGHT");
            const int w = UiMeasure(offer.c_str(), 22);
            DrawRectangle(CX - w / 2 - 24, aboveBar - 74, w + 48, 46, Fade(Color{4, 6, 8, 255}, 0.74f));
            DrawRectangle(CX - w / 2 - 24, aboveBar - 74, w + 48, 3, Fade(UI_INFO, 0.9f));
            UiTextCentered(offer.c_str(), CX, aboveBar - 62, 22, WHITE);
        }

        if (sim.boosterCaught && !onMars && !TestHop(sim))
            banner(boosterMsgTime, 176, 560, 74, sim.boosterMissed ? "BIG RUZ LANDED ON THE MOUNT" : "BIG RUZ CAUGHT", 24, UI_GOOD, sim.boosterScore < 0.0f ? nullptr : boosterSub);
        else if (sim.boosterSplashed)
            banner(boosterMsgTime, (shipMsgTime > 0.0f && shipMsgTime < 5.0f) ? 176 : 92, 560, 74, OverSea(sim.planet, sim.splashX) ? "BIG RUZ SPLASHDOWN" : "BIG RUZ DOWN IN THE OPEN FIELD", 24, UI_INFO,
                   TextFormat("%.1f M/S, %.0f M FROM THE %s%s%s", sim.boosterCatchSpeed * 10.0f, (HasSea(sim.planet) ? sim.splashX - Coast(0.0f) : sim.splashX) * 10.0f, HasSea(sim.planet) ? "BEACH" : "TOWER", sim.anomalyActive ? "   -   " : "", sim.anomalyActive ? AnomalyName(sim.anomaly) : ""));
        else if (sim.boosterCrashed)
            banner(boosterMsgTime, 176, 560, 50, sim.boosterHitTower ? "BIG RUZ HIT THE TOWER" : (sim.boosterY > 20.0f ? "BIG RUZ LOST - BROKE UP IN FLIGHT"
                   : (sim.boosterFuel <= 0.0f ? "BIG RUZ LOST - OUT OF PROPELLANT" : "BIG RUZ LOST - HARD LANDING")), 19, UI_BAD, nullptr);

        if (reel.on) DrawReel(reel, WIDTH, HEIGHT);
        else if (cardT >= 0.0f && !Front() && !showHelp && !clean) DrawMissionCard(sim, stats, cardT, (movie::On() ? FILM_CARD : CARD_TIME) - cardT, WIDTH, HEIGHT);
        reelCut = false;

        if (settingToast > 0.0f && !showHelp && !(Front() && inFlight) && !(sim.paused && !Front() && !clean && !orbitmap::IsOpen()))
            UiTextCentered(settingText.c_str(), CX, titleOnly ? 28 : aboveBar - (byHand && sim.separated && !hud.map && !clean ? 268 : (byHand && !hud.map && !clean) || arcadeOn ? 236 : (!sim.launched && !sim.counting && !Front() ? 166 : 78)), 20, Fade(RAYWHITE, ClampF(settingToast, 0.0f, 1.0f)));

        if (briefT > 0.0f && !clean && !showHelp) { DrawCareerBrief(WIDTH, HEIGHT, briefT); DrawDailyBrief(WIDTH, HEIGHT, briefT); race::DrawBrief(WIDTH, HEIGHT, briefT); }
        if (CareerNow() >= 0 && sim.launched && !Front() && !showHelp && !clean && !reel.on && !replaying && !orbitmap::IsOpen())
        {
            if (starsT > 0.0f) DrawCareerResult(starsT, WIDTH, HEIGHT);
            else DrawCareerGoals(18, aboveBar - 90, 1.0f);
        }
        if (!reel.on && !clean && DrawAchieved(dt, WIDTH, 50)) PlayChime(SOUND_FANFARE);
        if (!reel.on && !clean && !Front() && !showHelp) DrawIncome(dt, 18, within ? 186 : HudNotesEnd() + 6);
        // Over the board of the minigames: today's flight or the race; under it, or under the panel of a landing: send it to somebody.
        const int boardTop = (HEIGHT - HudBar(WIDTH, HEIGHT) - 452) / 2, panelEnd = std::max(40, (HEIGHT - 138 - (race::Now() ? 262 : 300)) / 2) + (race::Now() ? 262 : 300) + 8;
        if (flownHere && !reel.on && !clean && !Front() && !showHelp && !within)
        {
            progui::DrawFlight(sim, dt, WIDTH, HEIGHT, aboveBar, hud.map || inCabin);
            progui::DrawBall(sim, followBooster && sim.separated && !TestHop(sim) && !sim.boosterCaught && !sim.boosterCrashed && !sim.boosterSplashed, dt, WIDTH, HEIGHT, aboveBar, hud.map || inCabin || sim.paused, byHand);
            if (toBooks) progui::DrawBooksHint(sim, WIDTH, aboveBar - 74);
        }
        if (mayBeSent && !Front() && !clean && !showHelp) race::DrawOffer(challengeT - 2.5f, WIDTH, arcade.on ? std::min(std::max(20, boardTop) + 452 + 8, HEIGHT - HudBar(WIDTH, HEIGHT) - 38) : panelEnd);
        if (starsT > 0.0f && careerT > 0.0f) {}
        else if (challengeT > 2.5f && arcade.on) { if (!Front() && !replaying && !clean && !showHelp) { DrawArcadeResult(arcade, sim, challengeRank, challengeT - 2.5f, WIDTH, HEIGHT); if (DailyNow()) DrawDailyBand(ArcadeTotal(arcade), challengeT - 2.5f, WIDTH, std::max(4, boardTop - 42)); if (race::Now()) race::DrawBand(challengeT - 2.5f, WIDTH, std::max(4, boardTop - 42)); } }
        else if (challengeT > 0.0f && race::Now() && !arcade.on) { if (!Front() && !replaying && !clean) race::DrawResult(challengeT, WIDTH, HEIGHT); }
        else if (challengeT > 0.0f && DailyNow() && !arcade.on) { if (!Front() && !replaying && !clean) DrawDailyResult(challengePoints, challengeT, WIDTH, HEIGHT); }
        else if (challengeT > 0.0f && !arcade.on && !Front() && !replaying && !clean) DrawChallengeResult(sim, challengePoints, challengeRank, challengeT, WIDTH, HEIGHT);
        if (menu.open)
        {
            if (tunnel::IsOpen()) tunnel::Draw(WIDTH, HEIGHT);
            else DrawMenu(menu, setup, missionAudio, inFlight || chosen, WIDTH, HEIGHT);
            if (showHelp) DrawHelp(WIDTH, HEIGHT);
        }
        else if (progui::IsOpen()) { progui::Draw(sim, WIDTH, HEIGHT); if (showHelp) DrawHelp(WIDTH, HEIGHT); }
        else if (sim.paused && orbitmap::IsOpen()) UiTextCentered("PAUSED", WIDTH / 2, 14, 18, YELLOW);
        else if (sim.paused && !clean)
        {
            // A message that comes up now stands in the box, not behind it.
            const bool said = settingToast > 0.0f && !showHelp;
            const int half = std::max(140, said ? UiMeasure(settingText.c_str(), 18) / 2 + 24 : 0);
            DrawRectangle(WIDTH / 2 - half, HEIGHT / 2 - (said ? 74 : 44), 2 * half, said ? 118 : 88, Fade(BLACK, 0.85f));
            if (said) UiTextCentered(settingText.c_str(), WIDTH / 2, HEIGHT / 2 - 60, 18, WHITE);
            UiTextCentered("SIMULATION PAUSED", WIDTH / 2, HEIGHT / 2 - 28, 20, YELLOW);
            UiTextCentered(pad::Say("{<A>|P}  GO ON"), WIDTH / 2, HEIGHT / 2 + 8, 18, WHITE);
        }
        if (padBar)
        {
            PadState st;
            st.paused = sim.paused; st.replaying = replaying; st.replayPaused = replayPaused;
            st.gaming = arcade.on && inFlight && !arcade.finished; st.practised = arcade.practised;
            st.map = hud.map; st.byHand = byHand; st.over = flownOut; st.landMore = landMore; st.books = toBooks;
            st.careerOver = CareerNow() >= 0 && starsT > 0.0f; st.nextFlight = CareerEarned() && CareerNow() + 1 < CAREER_FLIGHTS;
            st.challengeOver = challengeT > 2.5f; st.sendable = mayBeSent;
            st.followBooster = autoFrame ? watching != 2 : followBooster; st.padBooster = padBooster; st.zoom = padZoom; st.timeScale = timeScale;
            DrawPadBar(PadHints(sim, st), WIDTH, inCabin && !hud.map ? HEIGHT : HEIGHT - HudBar(WIDTH, HEIGHT));
        }
        if (quick::IsOpen()) quick::Draw(sim, setup, missionAudio, quickFacts(), WIDTH, HEIGHT);

        if (telemetrySavedToast > 0.0f)
        {
            const char* savedText = "FLIGHT TELEMETRY SAVED: flight_telemetry.csv";
            int savedW = UiMeasure(savedText, 16);
            DrawRectangle(WIDTH / 2 - savedW / 2 - 14, aboveBar - 48, savedW + 28, 30,
                          Fade(BLACK, 0.82f));
            UiText(savedText, WIDTH / 2 - savedW / 2, aboveBar - 41, 16, UI_GOOD);
        }

        if (!capturing) DrawFreeCam(freeCam, WIDTH, HEIGHT);

        if (movie::On())
        {
            const float left = reel.on ? 9.0f : cardT >= 0.0f ? FILM_CARD - cardT : 0.0f;
            if (left < 0.5f) DrawRectangle(0, 0, WIDTH, HEIGHT, Fade(BLACK, 1.0f - Smooth01(left / 0.5f)));
            movie::Take(WIDTH, HEIGHT);
            static const float most = getenv("STARSHIP_SHOT_MOVIE_LENGTH") ? (float)atof(getenv("STARSHIP_SHOT_MOVIE_LENGTH")) : 1e9f;       // tests
            if (left <= 0.0f || movie::Shown() > most) finishFilm(true); else movie::DrawProgress(WIDTH, HEIGHT);
        }

        // What the hands feel: the engines, and everything that shakes the camera.
        if (!capturing)
        {
            const bool quiet = ride.still || replaying;        // nobody is flying: the controller lies on the table
            pad::Rumble(quiet ? 0.0f : felt.low, quiet ? 0.0f : felt.high, felt.light);
        }

        frametime::Mark(frametime::PANELS);
        frametime::EndFrame();
        EndDrawing();
        if (unseen)
        {
            static double since = GetTime(); static int n = 0; static float worst = 0.0f;
            ++n; worst = std::max(worst, GetFrameTime());
            if (GetTime() - since >= 3.0)
            {
                printf("RATE: %.1f a second, longest %.1f ms, processor %.2f card %.2f ms, %s %.0f%% of %dx%d, T%+.0f\n", n / (GetTime() - since), worst * 1000.0f, frametime::Processor(), frametime::Card(),
                       render::UpscaleName(render::Upscaling()), 100.0f * render::Scale(), WIDTH, HEIGHT, sim.launched ? sim.missionTime : -sim.countdown);
                if (getenv("STARSHIP_TEST_STAGES")) frametime::Report("");
                fflush(stdout);
                since = GetTime(); n = 0; worst = 0.0f;
            }
        }
        if (pad::TestPicture()) { static int n = 0; TakeScreenshot(TextFormat("screenshot%03d.png", n++)); }

        if (capturing)
        {
            if (shotReel && reelShown) reelClock += dt;
            const float now = shotReel ? (reelShown ? reelClock : -9.0f) : menu.open ? menu.shown : sim.launched ? sim.missionTime : (sim.counting ? -sim.countdown : SceneTime());
            static int frames = 0;
            static double since = GetTime();
            ++frames;
            // LIVE=n: after the first one a picture every n frames, with time running as fast as the player lets it.
            const char *live = getenv("STARSHIP_SHOT_LIVE");
            const int film = live && shotNext > 0 ? atoi(live) : 0;
            if (film > 1 && CanRush(sim)) sim.rush = true;
            if (film > 1 ? frames >= film : now >= shotTimes[shotNext])
            {
                printf("PERF: up to %.0f s: %.2f ms a frame\n", shotTimes[shotNext], (GetTime() - since) * 1000.0 / frames);
                frametime::Report(TextFormat("%.0f s", shotTimes[shotNext]));
                Image img = LoadImageFromScreen();
                ExportImage(img, TextFormat("%s/shot_%02d_%.1fs.png", shotDir.c_str(), (int)shotNext, shotTimes[shotNext]));
                UnloadImage(img);
                if (++shotNext >= shotTimes.size()) break;
                frames = 0; since = GetTime();
            }
        }
    }

    // The window was closed in the middle of a flight: it waits. One that is over goes into the books.
    if (program::On() && program::Now().on && program::Now().started && !capturing)
    {
        if (replaying) sim = liveBackup;
        if (program::Over(sim)) program::Close(sim);
        else { sim.paused = false; program::KeepFlight(sim, GetTimeOfDay(), GetWeather(), 1); }
    }
    if (movie::On()) movie::Stop(false);
    RumbleClose();
    discord::Close();
    UnloadVehicleModels(vehicleModels);
    UnloadTowerModel();
    UnloadTerrain();
    nature::Unload();
    UnloadWork();
    geo::Unload();
    orbitmap::Unload();
    tunnel::Unload();
    progui::UnloadBall();
    cockpit::Unload();
    station::Unload();
    render::Unload();
    UiUnloadFont();
    CloseVoice();
    CloseMissionAudio(missionAudio);
    CloseWindow();
    return 0;
}
