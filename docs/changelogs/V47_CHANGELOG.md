# V47 - Landing you can learn, and a world to land in

## Free flight: landing by hand
- LANDING HELP (on by default, SPACE or A in flight, also in FREE FLIGHT and in the settings). You say where to go and how fast to
  come down. The computer keeps the balance, knows when to flip and how hard to brake, and waits above the arms until the ship is over
  them. It flies the same physics ahead of the ship and uses the same engines, thrusters and flaps as you do.
- With the help off all of it is yours, but you are no longer blind: one short order above the attitude ball, the way down drawn into the
  world, a side view with the height where the ship would stop if it flipped now, and a mark on the throttle for how much it takes.
- LANDING PRACTICE: only the landing, straight away. Near the tower, blown off course, or falling from 100 km. After the landing or the
  crash A flies the same one again and X brings another one. A crash says why: how fast down, how fast sideways, how far tilted.
- In the cockpit these panels no longer lie over the screens of the ship.

## The ground
- Hills, gullies and cliffs are worked out in detail on the graphics card when a world is entered (4096 x 4096), on all four worlds.
- Forests: about 158,000 trees on Earth, every one of them real geometry that moves in the wind. Boulders on the Moon and on Mars.
- Grass, or stones, around every camera that is close to the ground. The round rocks at Starbase are real boulders now.

## Light and water
- Wet ground mirrors the site and the fire: in the rain, and around the pad after the water deluge until it has dried. The sea mirrors a
  rocket that comes down on it.
- Shadows get softer with the distance from what throws them.
- The steel shows the real clouds, the sea and the hills around it.
- Smoke has lumps that stay where they are in the air, and flames are ragged and stretch with the flight. The fire of hot staging starts at
  the ring instead of above it.

## Coming back from space
- The glow of re-entry lies along the hull at any angle and streams back along the way the ship really flies. It used to stand on the ship
  like a chimney when it came in with the nose up. It starts higher up and grows longer, from white over pink to violet.
- Puffs of the thrusters are torn away by the air instead of hanging next to a ship that does 6 km/s.
- Woods cover small steps in the ground, and bare rock only shows on whole slopes. From above the hills no longer look scratched.
- No more lit streets of a town that is not there, seven kilometres from the pad.
- Fields end at a hedge. They used to be cut off along a straight line near the coast.

## Loading
- A picture with a bar while the graphics are made ready. After an update that takes several seconds, once.
- The orbit map is made ready then too. The first flight after an update used to stand still for one to three seconds when it appeared.

## Mars has its own weather
- It used to rain on Mars. Now it is CLEAR, HAZY, DUSTY or a DUST STORM: a dim sun, sand that runs over the ground, and nothing to see
  after a kilometre or two.

## Speed
- On its own about as fast as V46, although far more is drawn: the processor has 10 to 20 percent less to do for the picture, the graphics
  card a little more.
- With another big game running at the same time it is about 10 percent slower than V46. When the picture is already at its smallest and
  that is not enough, AUTOMATIC now also leaves out the soft shadows, the grass and the trees far away, until there is room again.

## Where it is
- New: `landing_help` (the help and the look ahead), `landing_guide` (what the player sees of it), `relief` (the detailed ground),
  `nature` (trees, boulders, grass). `render::Mirror`, `render::Strained` in `renderer`, `WeatherDust` in `weather`.
- `tools/hand_test.cpp` lets players of different skill land with and without the help, on every world.
