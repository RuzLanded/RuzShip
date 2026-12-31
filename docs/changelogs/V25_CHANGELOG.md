# V25

## Graphics
- New renderer: sunlight with shadows, engine light on the pad, HDR and bloom.
- Curved planet, atmosphere and stars; separate terrain and sky for each world.
- Soft lit smoke and clouds, shader exhaust plumes that widen in thin air.
- Scenery is kept in GPU buffers. `F2` switches between high and fast graphics.

## Flight
- Air density per world: no drag, heating or wind on the Moon, very little on Mars.
- Much softer ship catch, better booster centring, early staging no longer loses the booster.
- Starship waits for the booster to clear the tower before coming in.
- Stronger push at separation, so the boostback burn has real work to do.

## Sound
- Fixed: the engine-cutoff sound restarted every frame during hot-staging and stuttered.
- Fixed: recordings that began or ended at full loudness popped; both ends are now ramped.
- Fixed: effects kept playing through pause, reset and the start of a replay.
- New: continuous synthesised engine rumble, crackle, wind and explosions that follow
  throttle, distance and air density. `-` / `=` volume, `U` mute.

## Cameras and display
- `1` orbit, `2` pad tracking, `3` on board Super Heavy, `4` on board Starship,
  `5` engines, `6` director.
- Telemetry bar with engine diagrams and mission timeline; `F3` engineering panel; `F1` menu.

## Other fixes
- Explosions and dust appear where the vehicle is, not always at the pad centre.
- `tools/flight_test.cpp` also checks that the two vehicles never need the tower at once.

# V25.1 - Mechazilla rebuild

- One pair of catch arms on one carriage, like the real tower (it used to have two).
  They park low for launch, close under the grid fins, set the booster down, then
  climb and catch the ship.
- Tower redrawn as nine bolted truss sections, in proportion to the rocket (about
  146 m to a 121 m stack), with lift, stairs, floors, pipes and work lights inside.
- Deep tapered arms with catch rails, shock absorbers, bumpers and hydraulic rams;
  carriage with rollers; hoist lines over the crown to a winch at the base.
- New ship quick-disconnect arm that swings clear before liftoff.
- `7` tower camera; the director uses it for both catches.

Proportions follow published figures and general appearance; it is not an exact replica.


# V25.2 - New vehicles and graphics

- Starship and Super Heavy rebuilt from scratch in code, in true proportion:
  curved nose, hexagonal heat-shield tiles, folding flaps that trim during the
  belly-flop, payload slot, 3 sea-level and 3 vacuum Raptors; open hot-stage ring,
  lattice grid fins, chines, stringers and all 33 engine bells.
- The GLB files in `assets/models` are no longer loaded.
- Contact shadows, crinkled steel reflections, textured ground, soft smoke edges.
- Trees and bushes redrawn; the pad camera has a clear view.
- `F2` cycles high, ultra (drawn 1.5x larger, then scaled down) and fast.
- Storm cloud layer no longer shows as a flat disc; less heat haze over the pad.


# V25.3 - Landing burns and re-entry

- Super Heavy lands on 33, then 13, then 3 engines; Starship on 3, then 2, then 1.
  The flame shrinks with each step and the call-out and engine display show the count.
- Starship brakes evenly from high up during re-entry instead of all at once near
  the ground, and flips higher for a longer landing burn.
- Super Heavy has three grid fins.


# V25.4 - Sound and ship orientation

- Starship stands with its heat shield towards the viewer, away from the tower. It
  rolls into the airflow for the belly-flop and back before the catch.
- New engine sound: launch boom, shock-wave crackle, and a roar that follows how many
  engines run. Landings are quieter and slower. Sonic booms before each catch.

## V25.5 - Real boostback aerodynamics and a new Pad 2
- Super Heavy flies as a rigid body: thrust, gimbal, gas jets and grid fins turn it, and
  drag and lift depend on its angle to the airflow and on Mach number.
- Ascent is a gravity turn, so the booster really has to fly back. Flip on 3 engines,
  boostback on 13, back to 3, cut off when the predicted impact point reaches the tower.
- It glides home by leaning into the airflow and lights the landing burn as late as it can
  (33, 13, then 3 engines).
- Starship steers with its belly while falling flat and leans on its engines when landing.
- Plume, smoke, light and on-board cameras follow the real attitude; vapour off the grid
  fins; glow at the engine end during fast entry.
- New launch pad built around a Pad 2 model (CC BY 4.0, see `MODEL_ASSETS.md`): deck with an
  open throat, hold-down arms, flame trench with a diverter, exhaust out of both ends.
- The whole site now sits at real ground level below the deck. Water tanks, propellant farm,
  pipes and bunker are new.
- `F3` shows the booster's angle of attack and predicted impact point.

## V25.6 - Solid tower, harder staging, calm catch
- The catch arms are solid. Coming down between them the booster is squeezed to the middle
  and held upright; landing on an arm, swinging into one or arriving too fast blows it up.
- Hot-staging hurls the booster downrange and spinning, after a steeper gravity turn. Without
  the boostback burn it would come down tens of kilometres away.
- No more swinging over the arms: softer steering, and the arms do the last bit of centring.
  If it is off centre it waits above the arms first.
- On the Moon and Mars the booster stages at 77 % propellant, to have enough left for landing.

## V25.7: failures, the sea and music
- Super Heavy can fail in flight: engine out on ascent, propellant leak, engines that do not
  relight, landing engines not ready, engine out on the landing burn, jammed grid fins, engine
  bay fire, navigation fault, tower not ready. `F4`: off / random (default, about 6 flights in 10) /
  every flight.
- Serious failures call off the catch. The booster aims for the sea, lands softly on the water,
  tips over and bursts or sinks. A leak can empty the tanks and a bad fire can break it up. On the
  Moon and Mars it comes down on a marked field. Called off late it burns again or crosses the
  beach under power; staged very low it still tries the catch.
- Failed engines show red on the engine diagram; beach camera on `2` and in the director view.
- New coast: animated sea with surf, sun glitter, splash rings and engine blast; beach, dune grass,
  high clouds, light shafts, sharper shadows. The planet no longer slides along with the camera.
- Background music, synthesised live. `F5` on / off; it steps back while the engines roar.
- Fixed: on Super-Earth an off-centre booster could be steered into the arms.
- `tools/anomaly_test.cpp` flies every failure without a window.
