# V35 - Minigames, paint jobs, and a sky that remembers

## Minigames
- MINIGAMES in the main menu. THE WHOLE FLIGHT turns one flight into twelve small games: light the engines, hold the throttle through Max-Q, three beats for the hot-staging, stop the boostback on the tower, repair a failure, start the landing burn, close the arms, steer through re-entry, flip, relight, hover over the arms, catch.
- All it takes is `SPACE` and the arrow keys, or `A`, the left stick and the d-pad on a controller.
- How well you do is what the rocket has to live with. Cut the boostback in the wrong place and it comes down off the tower, close the arms too late and the booster sinks onto the mount, lose the heat shield and Starship goes into the sea.
- Easy, normal and hard. Points, combos, a grade from D to S and an own high score list. Time runs ahead while there is nothing to do, so a flight takes about two minutes.
- PRACTICE: pick one of the twelve and play just that one. `R` starts it again at once.
- The games answer with a few notes, up or down.
- The two landing challenges moved in here.

## Hangar
- 18 achievements. They are kept in `progress.txt`.
- Ten paint jobs for Super Heavy and Starship; nine of them come with achievements. All of them can be tried on in the hangar, where the camera comes closer.
- High scores moved in here.

## Graphics
- The engines leave a trail that stays: a column of smoke over the site, a contrail where the air is damp, bent by winds that differ with the height. It is still there when the booster comes back.
- High up the exhaust spreads into a huge pale bell. Around dawn, dusk and night the sun lights it from below the horizon.
- A night launch lights up the coast, the sea, the clouds and its own smoke.
- The planet from above: cloud systems with clear edges, bright and dark sides and shadows, instead of flat white patches.
- Reflections of the sun in the lens; bright engines draw a line across the picture in the dark.

## For developers
- `tools/arcade_test.cpp` lets a bot of a given skill play whole flights without a window.
- The flight code takes orders by hand (`hand...` in `Simulation`). Left alone, every flight is the same as in V34.