# V41 - Real aerodynamics

## The air
- Every vehicle now flies through one shared set of real equations (`src/aero.cpp`) instead of separate made-up drag numbers:
  - The air: a layered atmosphere in balance with its own weight (the International Standard Atmosphere on Earth), with
    density, pressure, temperature and the speed of sound at every height, for all four worlds. It is squeezed 2.4 times,
    because the flight to space is shorter than in reality.
  - The forces: lift, drag, turning force and centre of pressure at any angle and Mach number, by the slender-body method
    of Jorgensen (NASA TR R-474), with extra drag around the speed of sound. Flaps and grid fins count.
  - The heat: Sutton and Graves for the nose, and the skin temperature at which it radiates away as much as it takes in.
- What that does in flight: Max-Q really is the worst moment, drag jumps at Mach 1, Super Heavy is braked by the air and glides
  on its hull, Starship falls flat at a steady speed like a skydiver, and nose first from orbit it burns up.
- Starship climbs higher on a normal flight (85 km) and comes back hotter. The belly flop lasts about a minute.
- On the short flight it falls straight down into thick air, so it slows down hard: almost 10 g for a few seconds. From
  orbit it comes in flat, and the slowdown is gentle: under 3 g on Earth, spread over about 40 seconds.

## See it
- `F3` (controller: d-pad down) now shows the aerodynamics first: arrows for drag, lift, thrust and weight, the centres of mass
  and pressure, streams of air round the hull, the shock wave, live numbers, a chart and one sentence that says what is
  going on. Press again for the engineering panel, once more for off.
- WIND TUNNEL in the main menu. Pick a vehicle, a world, speed, height, angle and flaps, and watch the air. TRY THIS holds
  seven examples, from the belly flop to re-entry at Mach 22. LET GO lets the vehicle turn by itself, so you can see
  which way it is stable. The colours show pressure or heat.

## The picture
- The launch cloud is far bigger: it boils up on both sides, rolls out over the apron and stays there. It throws shadows on
  itself and glows from the engines.
- The exposure follows the light: the picture closes down when the engines light and opens up in the dark.
- At night the towns have rows of street lamps, side streets and lit houses instead of glowing stripes.
- The director camera no longer hangs at one spot in the air: launch mount, beach, tracking, on board, and more. The
  name of the camera is on the screen. Touching the camera takes over; `6` hands it back.
- The black bars in the ground when the camera was very low are gone.

## Fixed
- On Super-Earth, a booster called off to the sea late could be blown the wrong way by its own burn and run dry. If it is
  already low, it now glides there.
- Free flight: the camera no longer jumps a little when the ship comes back to Starbase from the far side of a planet.

## Inside
- New: `aero` (equations), `airflow` (streams and shock wave, shape after Billig 1967), `aero_view` (the `F3` view), `tunnel`, `director`.
- `ShadeSmoke` in `src/renderer.cpp` lights the smoke, `METER_FS` in `src/shaders.cpp` is the exposure meter.
- `tools/aero_test.cpp` checks the equations against known values.
