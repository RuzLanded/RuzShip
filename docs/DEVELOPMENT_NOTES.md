# Starship Simulator V50

Procedural Starship / Super Heavy launch, re-entry and tower-catch simulator in C++ with raylib.

The game opens with a menu. SPACE PROGRAM is the long game: saves of their own, career, science or sandbox, contracts, a tech tree,
an assembly hall, crew and buildings that grow. ROAD TO MARS is twelve flights with goals and stars. MISSIONS holds
launch and catch, a Starlink mission, tanker docking, a space telescope, the space station, the trips to the Moon and to Mars, a ten kilometre hop and a static fire; MINIGAMES holds the minigame flight, practice, the two landing challenges and RACE A FRIEND;
TODAY'S FLIGHT is a new challenge every day; STARBASE spends the money that flights bring in and shows the place at work;
free flight, the wind tunnel, the flight setup and the hangar with paint jobs and achievements have their own entries. `SPACE` starts the countdown. Left alone, the autopilots fly the
whole mission. Every step can be taken over by hand; `F1` lists the controls and
`ESC` opens the menu. The sections
below are the per-version notes, oldest first; the newest is at the bottom.

## Layout

| File | What lives there |
|---|---|
| `config.h` | constants, colours, tuning numbers, planets |
| `util` | math helpers, drag / thrust formulas, custom 3D camera mode |
| `renderer`, `shaders` | lighting, shadows, sky and planet, soft sprites, plumes, bloom, final image |
| `upscale_shaders` | the upscaler: draws fewer pixels and builds the full picture from several frames |
| `frame_time` | frame rate of the screen, and how long each part of a picture takes |
| `geo`, `geo_draw.h` | batches the scenery into GPU buffers |
| `terrain` | landscape for each world |
| `relief` | the ground around the site in detail, worked out once on the graphics card |
| `nature` | forests, boulders, and the grass or stones around a low camera |
| `particles` | smoke, fire, sparks, plasma, vents, explosions |
| `shapes` | quads, tubes, brushed steel, heat-shield tiles |
| `raptor` | Raptor engines and exhaust plumes |
| `nozzle` | the engine jet by the equations: exit pressure against the air outside, how far it spreads, where the shock diamonds sit |
| `effects` | speed streaks, Max-Q vapour, exhaust wash on the ground |
| `starship_model`, `booster_model` | the two vehicles |
| `vehicle_models` | Starship and Super Heavy: the models from the files, or meshes built in code if those are missing |
| `model_file` | reads the 3D models in `assets/models` (credits in `MODEL_ASSETS.md`), three levels of detail |
| `side_flight` | everything across the plane of the flight: dogleg, crosswind, lean, bank and the way back over the arms |
| `environment`, `launch_pad`, `mechazilla`, `deluge` | light and air of each world, scenery, Pad 2 (model credit in `MODEL_ASSETS.md`), tower, water deluge |
| `cloud_shaders`, `cloud_noise` | the volumetric clouds and the noise they are carved from |
| `weather` | cloud cover, rain, fog, storm, wind flags; haze and dust storms on Mars |
| `simulation`, `stack_flight`, `ship_flight`, `booster_flight` | flight state and physics |
| `surfaces` | the three grid fins and four flaps: an order for each one, and the motor that follows it |
| `approach` | the way home of Starship over the ground: past the tower, out over the sea, banked turn, back to the arms |
| `afterfire` | flames left at the bells after an engine quits, the last belches, the small fire after a catch |
| `title` | the film behind the main menu and the moving drawings next to it |
| `aero` | the air of each world, and lift, drag, turning force and heating at any angle and Mach number |
| `airflow`, `aero_view` | streams of air and shock waves, the `F3` view with forces and charts |
| `tunnel` | the wind tunnel |
| `free_flight` | Starship flown by hand, stability assist, handover to the landing computer |
| `landing_help` | keeps the balance while the player steers a landing, and looks ahead along the way down |
| `landing_guide` | what the player sees of that: the order, the marks in the world, the side view |
| `freecam` | free camera and photo mode |
| `director` | the automatic camera: which shot when, and where it stands |
| `pad`, `rumble` | controller input, button pictures inside texts, vibration |
| `pad_draw`, `pad_hints` | the button pictures, the button bar and the controller page; what each button does right now |
| `quick_menu` | everything else a controller needs, on the VIEW / SHARE button |
| `feel` | how much everything shakes: thrust, G-load, Max-Q, re-entry, touchdowns |
| `cockpit` | the cabin of Starship: windows, live screens, crew, the toy on the string |
| `cabin_shapes.h` | the building blocks of the cockpit and of the station |
| `station` | the space station: rooms, floating, things to hold, the four jobs, Pip |
| `station_inside`, `station_outside` | what it looks like from within and from outside |
| `career` | ROAD TO MARS: twelve flights, goals, stars (`career.txt`) |
| `crew` | the people at Starbase, and the two on the Moon |
| `blast` | explosions |
| `punch` | camera kicks, slow motion, freeze frames and shock rings at the big moments |
| `orbit` | orbital missions: ascent, deployment, docking, deorbit and guided entry; predicts the path |
| `moon` | the mission to the Moon: burns, coasting, landing, liftoff and the way home |
| `mars`, `conics.h` | the mission to Mars: burns, the orbit round the Sun, entry and landing |
| `mars_base` | the base that grows with every landing (`mars.txt`), dust, solar wings |
| `space` | Earth, Moon and Mars as whole worlds in the sky, light on the way |
| `moon_base` | landing legs, lift, flag, instruments and dust on the Moon |
| `arcade`, `arcade_rules.h`, `arcade_draw` | the minigame flight: rules of the twelve games, their panels, points and grades |
| `progress` | achievements and paint jobs (`progress.txt`) |
| `trail` | the lasting smoke trail and the glowing gas high up |
| `orbit_map` | the orbit map: small in the corner, full screen with `M` |
| `anomaly` | failures of both vehicles and the offshore divert |
| `fleet` | the boosters that fly again: numbers, flights (`fleet.txt`) |
| `upgrades`, `upgrades_draw` | money, and what it builds at Starbase (`starbase.txt`) |
| `daily`, `daily_draw` | the flight of the day and its scores (`daily.txt`) |
| `ghost`, `ghost_draw` | your best landing, flying next to you (`ghosts/`) |
| `town` | the town up the coast and its lights |
| `highlights` | picks and films the best moments, mission card |
| `movie`, `video` | the highlights as an MP4 file (`videos/`), with sound, by the encoder of Windows |
| `fireworks` | the celebration after two catches |
| `menu` | main menu and its folders, flight setup, challenge points and high scores (`highscores.txt`) |
| `voice` | mission control call-outs (real recordings, see `assets/voice/SOURCES.md`) |
| `wreck` | hull pieces after a breakup |
| `music` | the music: two soundtracks and the calm one, played live by a synthesiser |
| `camera`, `hud`, `ui`, `audio` | camera views, telemetry display, text, sound |
| `main.cpp` | window, input, frame glue, game loop |
| `site.cpp` | ground plan, lamps and light maps of the launch site |
| `starbase.cpp` | buildings, yard, second pad, parked rockets and traffic |
| `starbase_parts.h` | building blocks of the site: vehicles, cranes, tanks, lettering |
| `site_ops` | the working day of Starbase: rollout, stacking, crane, tankers, engine tests; what the player can order |
| `starbase_work` | draws what works there |
| `starbase_sights` | test site, air plant, Starhopper, village, hop pad |
| `starbase_detail` | fittings on the halls, power, the yard for material, road signs |
| `missions`, `missions_draw` | the ten kilometre hop, the static fire, the space telescope |
| `race`, `race_draw` | flights to send to a friend and back (`races/`) |
| `clip_file` | puts a file on the clipboard |
| `program`, `program_data` | the space program: books, contracts, tech tree, crew, buildings (`saves/<NAME>/program.txt`) |
| `program_flight` | what a flight finds out, what it brings in, quicksaves and the flight that waits |
| `program_ui`, `program_hud`, `program_ball` | its pages, its messages in flight, the navball and the crew in their windows |
| `vehicle` | the parts a rocket is built of, and what they change in the physics |
| `save_path` | which folder the books are in: the classic ones or those of a program |
| `starbase_program` | laboratory, crew quarters, tracking station, control room |

## Build

CMake (downloads raylib if needed):

    cmake -B build
    cmake --build build

Or by hand with MSYS2 UCRT64 + Raylib 6.2:

    g++ -std=c++17 -O2 src/*.cpp -o starship.exe $(pkg-config --cflags --libs raylib) -lopengl32 -lgdi32 -lwinmm -lmfplat -lmfreadwrite -lmfuuid -lole32 -lshell32

In VS Code, `Ctrl+Shift+B` runs the same build and `F5` builds and starts the
debugger (both expect MSYS2 in `C:\msys64`).

Run from the project root so `assets/sounds/` is found:

    ./starship.exe


## V20 upgrade notes

### Hot staging
Press `T` during ascent to start a timed hot-staging sequence:
1. Starship engines ignite while the stages are still connected.
2. Super Heavy shuts down.
3. A short separation delay follows.
4. The stages separate with a small axial push.

This is a stylized timing model; it does not simulate plume impingement, structural loads,
or the full real-world hot-stage ring flow.

### Flight dynamics and booster return
The existing gravity, density-based drag, throttle-based propellant use, and
sub-stepped integration remain. The booster now has a distinct boostback phase
after its flip, followed by a return-to-engines-down alignment and landing.
Boostback uses a game-scale lateral velocity cancellation controller.

### Deployable fins and flaps
The three Super Heavy grid fins are now separate open lattice assemblies with
deployment and steering articulation. Starship forward and aft flaps deflect
as the ship enters belly-flop attitude. Geometry remains procedural.

### Sound
V20 includes five generated WAV sound effects in `assets/sounds/`:
- ignition
- booster engine cutoff
- stage separation
- boostback burn
- landing burn

### Mission scoring and replay
V18's landing scoring and `Y` replay mode are preserved. Press `O` to export
the in-memory 30 Hz flight recording to `flight_telemetry.csv` in the project
working directory. The CSV includes altitude, velocity, propellant, attitude,
booster phase, and catch scores.


## V20 booster boostback correction

- Grid-fin deployment is now latched after separation and remains fully open
  through boostback, descent, landing burn, and catch. It resets only with the
  simulation reset.
- The booster now rotates to a horizontal (90-degree) boostback attitude rather
  than a 180-degree nose-down attitude. This keeps the Raptor bells at the
  correct end of the vehicle and points the visible exhaust sideways.
- The return burn now applies a simplified lateral engine-thrust component
  opposite the initial downrange velocity, with a small guidance trim term.
- The booster rotates back to engines-down before descent and landing burn.

The booster return remains a simplified 2D corridor model; the attitude,
lateral thrust, and grid-fin visuals are not a full 6-DOF aerodynamic simulation.
- Booster exhaust and engine glow now use the same rotation transform as the booster body, so the plume follows the actual nozzle direction during the flip and boostback.


## V20 graphics and booster overhaul

See `V20_CHANGELOG.md` for the full list of updates. The V20 build command is:

```bash
g++ -std=c++17 -O2 src/*.cpp -o starship.exe $(pkg-config --cflags --libs raylib) -lopengl32 -lgdi32 -lwinmm
```


## V21 3D model integration (downloadable GLB assets)

See `MODEL_ASSETS.md`. Run `powershell -ExecutionPolicy Bypass -File .\tools\download_models.ps1` from the project root to fetch the external Starship and Super Heavy GLB models. The loader is optional and retains procedural fallbacks. Vehicle motion, exhaust and telemetry continue to use the existing simulation state. The initial model scale/origin calibration may need adjustment for the upstream asset revision.


## V21.2 model-axis and material calibration
The supplied GLB assets have their vehicle longitudinal axis along local Z, while the simulator uses world Y as vertical. V21.2 rotates the assets into the simulator's Y-up flight frame and brightens their albedo tint so the stainless-steel hull is visible with the simulator's current lighting. This is an initial asset calibration; confirm in the target Windows/Raylib build.


## V21.3 GLB transform-baking fix
The original downloaded GLBs contain non-identity glTF node transforms. Raylib's `Model` drawing path does not preserve the complete glTF scene-node hierarchy in the same way as a full glTF scene renderer. V21.3 therefore bakes each node transform into the mesh vertices, rotates the vehicle's longitudinal Z axis into the simulator's Y-up axis, recenters X/Z, and places the vehicle base at local Y=0. The renderer no longer applies a second axis rotation. The model scales are retained at 3.0, yielding approximately 12.1 simulator units for Starship and 18.1 for Super Heavy.

## V21.4 material note

V21.4 preserves the original dark material colors embedded in the downloaded GLB files. It intentionally does not force a gray albedo tint. If the models still render gray, inspect the GLB's embedded base-color textures and lighting rather than adding another global tint.


## V22 â€” Mechazilla and deluge reconstruction

V22 rebuilds the launch complex while preserving the existing V21.5 vehicle
models, dark GLB materials, flight simulation, hot staging, booster return,
camera, audio, telemetry and catch logic.

### Orbital Launch Mount
- Reworked launch table with a broad steel deck, radial support ribs and six
  visible hold-down assemblies.
- Added a simplified flame-deflector trench and sidewalls.
- Added an eight-branch perimeter water manifold.

### Deluge
- Water flow starts at T-4 seconds, before engine ignition.
- Eight animated high-volume water jets converge into the engine plume zone.
- A procedural steam plume and particle layer build around the launch mount.
- Flow remains active through early liftoff, then ramps down.
- Press R to reset the countdown and deluge sequence.

This is a visual/interactive engineering-inspired representation, not a
hydraulic engineering model. It does not calculate real water pressure,
flow-rate, nozzle losses, acoustic suppression performance or structural loads.

### Mechazilla tower
- Replaced the simple four-post scaffold with heavy corner columns, modular
  X-bracing, splice plates, service platforms, railings and access details.
- Added carriage guide rails, a rear service/elevator spine, cable/utility
  risers and a headframe.
- Rebuilt the two chopstick levels as deep box-truss arms with hinge drums,
  actuator details and industrial contact pads.
- Preserved the existing carriage height and arm open/close animation inputs.

The tower is a procedural, game-scale reconstruction inspired by the visible
Starbase launch tower. It is not a dimensionally certified replica.


## V22.1 â€” Pad 2-style launch mount and quick disconnect systems

V22.1 upgrades the V22 launch mount toward the publicly described newer
Starbase Pad 2 architecture.

### Quick disconnects
- Adds an animated Ship Quick Disconnect (SQD) arm on the tower, with a
  shoulder/hinge, reinforced forearm, service runs and interface plate.
- Adds two physically separate Booster Quick Disconnect (BQD) mechanisms on
  the launch-mount side: one methane-coded and one LOX-coded.
- SQD and BQDs remain connected while standing, retract during the terminal
  countdown and stay clear after liftoff.

### Newer orbital launch mount
- Replaces the simple circular platform with a heavy water-cooled top deck,
  dense deck outlets, reinforced perimeter girders and deeper foundation.
- Adds eight larger hold-down/alignment assemblies.
- Adds a bidirectional flame-diverter layout with two opposite discharge
  channels and reinforced deflector walls.
- Adds a hardened side service bunker with visually separated methane and
  oxygen bays.

The visual design is inspired by SpaceX's publicly described Pad 2 changes.
Exact dimensions, internal plumbing, pressure systems, structural load paths
and operational timing are not public in sufficient detail to reproduce as
an engineering-certified replica.


## V22.2 â€” Launch mount geometry cleanup

- Removed the global editor-style grid from the pad floor and replaced it with
  expansion joints limited to the concrete apron.
- Replaced raised solid flame-diverter slabs with two recessed, open-top
  channels and low reinforced sidewalls.
- Reduced and moved the side service enclosure so it no longer dominates the
  mount or crowds the QD hardware.
- Preserved the central launch deck, water outlets, hold-down assemblies,
  deluge controller, SQD/BQDs and existing flight systems.


## V22.4 â€” Flame-diverter-routed steam

The deluge steam visualization now uses connected tapered plume volumes instead
of broad overlapping spherical puffs. The flow is drawn horizontally through
the two modeled flame-diverter channels first, then bends upward and spreads
after leaving the channel outlets. Opacity is intentionally restrained to
preserve visibility of the launch mount and tower.

This is a visual approximation, not a computational fluid-dynamics simulation.


## V22.5 â€” Clean launch plume and single-channel diverter

- Removed the oversized random P_CLOUD ground bursts from normal engine
  ignition; those particles were the translucent orange discs obscuring the pad.
- Removed random P_VENT sphere bursts around the mount; deluge steam is now
  rendered by the directional plume instead.
- Replaced the two parallel side troughs with one broad recessed open-top
  flame-diverter channel discharging toward +X.
- Added continuous reinforced sidewalls, floor lining panels, outlet beam,
  and a stepped inclined deflector lip.
- Routed deluge steam through the same single channel before it lifts and
  spreads beyond the outlet; reduced opacity and width.
- Crash/explosion cloud particles remain available; only normal launch ground
  cloud spawning was removed.


## V22.6 â€” Directed liftoff wash, visible diverter steam, stack shroud

- Replaced the radial liftoff shockwave cloud burst with a +X directional
  ground-wash particle stream aligned to the modeled flame-diverter trench.
- Added tapered, velocity-aligned smoke streaks for the launch wash.
- Increased the visibility and height of deluge steam inside the trough; it
  now traverses the full channel and lifts after the outlet.
- Added a dark interstage/aft shroud while Starship remains attached, masking
  the ship engine bells until stage separation.
- Increased visible Super Heavy GLB vertical scale by 8% while retaining its
  bottom datum and simulation timing.


## V22.7 â€” High-energy flame-trench exhaust

- Rebuilt the deluge exhaust visualization as a dense, connected exhaust wash
  across the full +X flame trench, with seven overlapping lanes.
- Added a large turbulent outlet cloud bank built from interwoven tapered
  volumes and broad billowing forms; the cloud lifts and spreads downrange.
- Increased the one-shot liftoff wash to a stronger, longer-lived directional
  plume with larger streaks aligned to the trench.
- Retained the engine plume, water curtains, tower and pad geometry.
- Visual simulation effect only; not a CFD or thermal/structural model.


## V22.8 â€” Twin Pad-2-inspired diverters and slim interstage skirt

- Replaced the single +X trench with two mirrored, recessed open-top channels
  discharging in opposite directions (+X and -X).
- Added independent sidewalls, floor panels, stepped outlet deflectors and
  external bracing to each channel.
- Split the deluge exhaust wash, turbulent plume and upper billows between
  both diverter outlets.
- Split liftoff ground-wash particles evenly between the two channels.
- Reduced the attached-stage aft/interstage sleeve from a very large collar
  to a shorter, slimmer shroud with smaller end rings and ribs.
- The geometry is a visual interpretation of Pad 2's two-direction exhaust
  routing, not a dimensionally exact reproduction.


## V22.9 â€” Booster return guidance, booster proportions and altitude-faded launch cloud

- Super Heavy receives a deliberate outward separation impulse (+X offset and velocity),
  while Starship receives a small opposite separation impulse.
- Boostback now uses a closed-loop lateral return demand based on booster X offset
  and lateral velocity, tapering throttle as it approaches the pad centreline X=0.
- Boostback attitude is selected from the booster position relative to the pad.
- Boostback phase lasts longer to allow a controlled braking/return burn.
- Increased booster GLB width to approximately match Starship's nominal diameter;
  slightly increased visible height without changing simulation mass/physics.
- Deluge remains active longer and its visual intensity/size fades exponentially
  with booster altitude rather than switching off abruptly.
- Added continuous, two-direction diverter wash particles during the near-pad
  portion of ascent, with emission rate tapering as altitude increases.


## V22.10 â€” Separation continuity and visible boostback exhaust

- Removed the 4.5 m instantaneous lateral booster offset at stage separation.
- Both stages now begin nearly on the same flight corridor with a small lateral
  drift that develops continuously rather than teleporting the booster sideways.
- Tuned boostback demand for the smaller separation offset.
- Added a dedicated world-space horizontal Raptor plume during boostback.
  The plume is anchored at the rotated engine end and points opposite the
  lateral thrust direction; upright plume rendering remains unchanged.
- This is still a simplified 2D lateral return model, not a full 6-DOF vehicle
  simulation.


## V23.0 â€” Super Heavy engine, attitude and plume rework

### Booster rendering
- Removed the detached world-space boostback cone.
- Booster GLB, all active engine plumes and engine glow now use the exact same
  translation and attitude transform.
- The plume therefore exits the physical aft end and rotates with the booster.
- Booster engine plume subset follows the simulated phase:
  - 33 jets for ascent
  - 13 jets for boostback
  - 3 jets for landing burn
- Boostback plume retains its orange envelope, violet body, pale sheath and
  white-hot core; the light-optimized renderer no longer omits the orange layer.

### Booster guidance
- Boostback thrust direction is recomputed from lateral position and velocity.
- Controller accelerates toward the pad centreline and can reverse thrust to
  brake before crossing the target.
- Throttle can taper to zero near the return target rather than forcing a
  minimum continuous burn.
- The visual attitude and plume direction follow the same thrust-direction sign.

### Preserved
- Downloaded Starship and Super Heavy GLB models.
- Mechazilla, quick-disconnects, launch mount, deluge, diverter, HUD and audio.
- Existing hot-staging and recovery systems.

### Validation
- ZIP integrity, source brace balance and model asset presence checked.
- Not compiled in this environment because Raylib/Windows toolchain is not available.
- The flight model remains a 2D lateral corridor approximation with a simplified
  vertical model; this is not a validated 6-DOF aerospace simulation.


## V24.4 â€” Autopilots that finish the mission

See `V24_4_CHANGELOG.md`. In short: a hands-off flight now ends with both
vehicles caught instead of the ship always being lost.

- Ship: automatic re-entry shuts the engines down once the coast reaches a
  120 km apogee (or only 20 % fuel is left), belly-flops from any altitude and
  flips at the last moment that still leaves room for the landing burn.
  `V` switches to manual re-entry and lifts the engine hold.
- Booster: the autopilot hot-stages by itself at 72 % fuel, the latest point
  that still leaves enough for boostback and landing. `T` stages earlier;
  manual booster control (`B`) leaves staging to the player.
- A stack that falls back onto the pad is destroyed instead of stopping dead.
- Time scale goes up to 8x; HUD columns no longer touch the vehicle name.

Still a game-scale 2D corridor model, not a validated flight simulation.
Staging in the first seconds after liftoff leaves the booster too low to
finish its return manoeuvre, so it is lost (up to about T+12 s on Super-Earth).

## V25 â€” New renderer, worlds, cameras and sound

See `V25_CHANGELOG.md`.

- Sunlight, shadows, bloom, real planet and atmosphere, soft smoke, shader plumes.
- Moon, Mars, Earth and Super-Earth have their own terrain, sky and air.
- Mechazilla rebuilt with a single pair of catch arms (V25.1).
- Camera views on `1`-`7`, new telemetry bar, engineering panel on `F3`.
- Continuous engine and wind sound; `-` / `=` volume, `U` mute.
- `F2` cycles the graphics: high, ultra, fast.
- `F4` booster failures: off, random, every flight. `F5` music on / off (V25.7).
- V25.2: new vehicle models, contact shadows, natural scenery.

## V50 - Really 3D

See `V50_CHANGELOG.md`. The physics in the plane of the flight is the old one; `side_flight` adds the third axis next to it (`Simulation::shipOut`,
`boosterOut`). With `cross`, `dogleg` and `sideSteer` at 0 every flight is exactly the one of V49, which is how the old tests still check it.
`SetCourse` picks wind and dogleg for a flight. `ShipPlace::At` and `Aim` turn a point or a direction of the hull into the world: draw with those.
The models are made with the scripts in `tools/models`. Test tools: `tools/side_test.cpp` (whole flights with and without crosswind),
`tools/steer_test.cpp` (steering across by hand). `STARSHIP_TEST_WATCH=0.5` prints, during a capture, whether the vehicle is in the picture.

## V49 - Space program

See `V49_CHANGELOG.md`. In the menu: SPACE PROGRAM. Saves are in `saves/`; the classic books (`career.txt`, `starbase.txt`, `fleet.txt` ...)
are not touched by it. Test tool: `tools/program_test.cpp` (`files`, `rules`, `lift N`, `career MODE SKILL SEED [FLIGHTS]`: a bot plays
whole careers with the real flight physics, and damaged saves are tried by the thousand). Run it in an empty folder.

## V48 - Starbase goes to work

See `V48_CHANGELOG.md`. `site_ops` only knows where everything is and when; `starbase_work` draws it, so `tools/site_test.cpp` can run whole
working days without a window. What never moves is baked once. Test tools: `tools/site_test.cpp`, `tools/mission_test.cpp`, `tools/race_test.cpp`.

## V47 - Landing you can learn, and a world to land in

See `V47_CHANGELOG.md`. `HelpLook` flies the ship ahead with the same physics as the game; the help and everything on screen read that one
prediction. `relief::Bake` renders the ground once per world and reads its heights back, so trees, rocks and the terrain mesh stand on the
same surface as the shader paints. `render::Mirror` draws the scene a second time, upside down and coarse, for wet ground and the sea.

## V46 - Sharper, and no more waiting

See `V46_CHANGELOG.md`. `render::Pace` picks the resolution from the real time between pictures, never from the timers of the graphics card:
those also count the time it waits for the processor. `render::SolidFirst` draws the depth of the scenery before anything is coloured in.
T / A in orbit sets `sim.rush`, and `SkipScale` says how fast time runs then.

## V45 - Go aboard

See `V45_CHANGELOG.md`. The space station has its own small world: `station` works in metres with its own axes (`ToWorld` turns them), and
`station_inside` is drawn over the finished world with a fresh depth buffer, like the cockpit. Both tell the upscaler which camera
they use (`render::Indoors`).

Its tests, without a window (`P` is the list of physics files that all tests share):

    P="src/aero.cpp src/simulation.cpp src/surfaces.cpp src/stack_flight.cpp src/free_flight.cpp src/landing_help.cpp src/booster_flight.cpp src/ship_flight.cpp src/approach.cpp src/anomaly.cpp src/orbit.cpp src/moon.cpp src/mars.cpp src/util.cpp src/nozzle.cpp"
    L="-lraylib -lopengl32 -lgdi32 -lwinmm"
    g++ -std=c++17 -O2 -Isrc tools/station_test.cpp $P src/station.cpp -o station_test.exe $L
    g++ -std=c++17 -O2 -Isrc tools/home_test.cpp $P -o home_test.exe $L
    g++ -std=c++17 -O2 -Isrc tools/daily_test.cpp $P src/daily.cpp -o daily_test.exe $L
    g++ -std=c++17 -O2 -Isrc tools/ghost_test.cpp $P src/ghost.cpp -o ghost_test.exe $L
    g++ -std=c++17 -O2 -Isrc tools/base_test.cpp $P src/upgrades.cpp src/fleet.cpp -o base_test.exe $L
    g++ -std=c++17 -O2 -Isrc tools/nozzle_test.cpp $P -o nozzle_test.exe $L
    g++ -std=c++17 -O2 -Isrc tools/music_test.cpp src/music.cpp -o music_test.exe $L
    g++ -std=c++17 -O2 -Isrc tools/video_test.cpp src/video.cpp -o video_test.exe -lmfplat -lmfreadwrite -lmfuuid -lole32

Start `ghost_test` and `base_test` in an empty folder: they write files where they run.

## V44 - The turn over the Gulf

See `V44_CHANGELOG.md`. Starship flies in one upright plane as before; near the ground `approach` bends that plane along a track, so
`sim.shipX` is then the way along the track. Everything that needs the place in the world asks `PlaceOf(sim)`.

## V43 - Fast to the tower

See `V43_CHANGELOG.md`. Super Heavy and Starship dive to the tower and brake late (`BurnHeight`, `LandingThrottle`). `surfaces` moves the three
grid fins and the four flaps one by one; the autopilots fly the same without it, in free flight the air feels the flaps.

## V42 - Made for a controller

See `V42_CHANGELOG.md`. With a controller plugged in every hint shows its buttons (`pad::Say` picks the text, `src/ui.cpp`
draws the pictures), a bar says what each button does right now (`src/pad_hints.cpp`: change it together with the input in
`src/main.cpp`), and VIEW / SHARE opens the quick menu (`src/quick_menu.cpp`).

## V41 - Real aerodynamics

See `V41_CHANGELOG.md`. All vehicles share one aerodynamic model (`src/aero.cpp`): the International Standard Atmosphere,
the slender-body method of Jorgensen (NASA TR R-474), Sutton-Graves heating. `F3` shows it in flight, WIND TUNNEL in the menu
lets you play with it. Test tool: `tools/aero_test.cpp`.

## V40 - Coming home at an angle

See `V40_CHANGELOG.md`. Super Heavy and Starship glide in on a slope from the side (`HomePath` in `src/booster_flight.cpp`,
`GlideHome` in `src/ship_flight.cpp`), and the way from orbit down to the pad is one picture (`CLOUD_MAP_GLSL`, `HAZE_GLSL`
in `src/shaders.h`).

## V39 - Mars, a career, a cockpit

See `V39_CHANGELOG.md`. In the menu: ROAD TO MARS, and MISSIONS, MARS MISSION. `C` goes into the cockpit. Test tool:
`tools/mars_test.cpp` (flies whole missions to Mars without a window).

## V38 - Harder, faster, swingier

See `V38_CHANGELOG.md`. Starship flips at 400 m, swings past upright and brakes at the last moment
(`SwingHull` and `SlamThrottle` in `src/ship_flight.cpp`, `FLIP_*` and `SLAM_POWER` in `src/config.h`). The
minigames have a heat meter, quick calls and a much faster HARD (`src/arcade.cpp`).

## V37 - Landing on fewer engines

See `V37_CHANGELOG.md`. Super Heavy lands on 13 - 5 - 3 engines. When a center engine fails, one of the middle
ring stands in for it (`BoosterEnginesLit` in `src/simulation.cpp`).

## V36 - The broadcast bar

See `V36_CHANGELOG.md`. The bar at the bottom follows the overlay of the real Starship streams; `F7` hides
the extras for playing. Files: `src/telemetry.cpp`, `src/ui.cpp`, `assets/fonts`.

## V35 - Minigames, paint jobs, and a sky that remembers

See `V35_CHANGELOG.md`. One flight as twelve small games, a hangar with achievements and paint jobs, lasting
exhaust trails, night launches that light up the coast. `tools/arcade_test.cpp` plays the games without a window.

## V34 - Three kinds of Starship

See `V34_CHANGELOG.md`. The Moon lander, the tanker and the ship that flies home are different vehicles now.

## V33 - Mission to the Moon

See `V33_CHANGELOG.md`. In the menu: MISSIONS, MOON MISSION. Test tool: `tools/moon_test.cpp`
(flies whole missions to the Moon and back without a window).

## V32 - Orbit map

See `V32_CHANGELOG.md`. `M` opens the map in flight, `ALT + M` changes the time of day. Test tool: `tools/map_test.cpp`
(flies the predicted paths and measures how far off the map was).

## V31 - Free flight, free camera, people at Starbase

See `V31_CHANGELOG.md`. Test tools: `tools/free_test.cpp` (free flight to orbit and back) and
`tools/sound_test.cpp` (writes the flight sound to WAV files).

## V30 - New Starbase, new Starship

See `V30_CHANGELOG.md`.

## V29 - Real clouds

See `V29_CHANGELOG.md`.

## V28 - Celebration

See `V28_CHANGELOG.md`. `F9` chooses the landing: tower, sea or forced catch. `F8` plays the highlights of the flight.

## V27 - Reusable booster, real engine sound, city lights

See `V27_CHANGELOG.md`. New keys: `8` flap camera, `9` engine bay, `F7` stream view.

## V26 - Orbit, challenges and a main menu

See `V26_CHANGELOG.md`. Test tools: `tools/orbit_test.cpp` (missions and ship failures)
and `tools/challenge_test.cpp` (a bot plays the challenges with the arrow keys).

Automatic screenshots, without opening a window:

    starship.exe --capture <folder> <t1,t2,...> [time of day] [weather] [planet] [camera] [panels]

Flight test (every staging time, one planet per run; second argument 0-3):

    g++ -std=c++17 -O2 -Isrc tools/flight_test.cpp src/simulation.cpp src/surfaces.cpp src/stack_flight.cpp src/free_flight.cpp src/landing_help.cpp src/booster_flight.cpp src/ship_flight.cpp src/approach.cpp src/anomaly.cpp src/orbit.cpp src/moon.cpp src/mars.cpp src/util.cpp src/nozzle.cpp -o flight_test.exe -lraylib -lopengl32 -lgdi32 -lwinmm
    flight_test.exe 0.01 2