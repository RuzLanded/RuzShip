# V46 - Sharper, and no more waiting

## Sharper at the same speed
- UPSCALING on AUTOMATIC used to stay at the fewest pixels it has (half of them each way) for nearly the whole flight, because it took
  the time the graphics card spends waiting for work itself. It now goes by how long the pictures really take, tries a sharper step
  when there is room, and goes back at once if that was too much.
- Changing the step no longer stops the picture for a moment: the buffers for every step are ready from the start.
- The graphics card has 12 to 25 percent less to do at full resolution: the sky is only worked out where one can see it, hidden
  scenery is no longer coloured in, and the glare of the sun and the engines is worked out at half the size.
- What moves at Starbase (arms, crew, trucks) takes the processor a third less time, the buildings almost none.

## No more waiting in orbit
- T, or A on the controller, while the autopilot waits in orbit: time runs ahead to just before the deorbit burn, and stops there by
  itself. Pressed again after the burn, it skips the long fall down to the air. T once more stops it.
- Before, that button lit the engines at once, and Starship came down far out at sea. That still works, but only with the ship in your
  own hands.

## Space looks like space
- Smoke and vented gas are only braked where there is air. On the Moon and high above Mars the gas used to hang behind the rocket
  like a string of pearls; now it flies along and spreads out.
- Coming down far away from the tower, Starbase is no longer drawn below a ship that is not there yet.

## Where it is
- `render::SolidFirst`, `render::Pace` and the lens pass in `renderer`, `geo` (buffers in turn, one set-up for all buildings),
  `CanSkip`, `SkipLeft`, `SkipScale` in `orbit`, `AirHold` in `particles`. `tools/home_test.cpp` also flies the skipped way home.
