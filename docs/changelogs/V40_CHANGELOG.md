# V40 - Coming home at an angle

## The return
- Super Heavy no longer drops straight down onto the tower. The boostback aims up to 3 km beside it, over the sea. The booster glides
  in leaning about 20 degrees, steered by the air on its hull, and only stands up straight during the landing burn, just before the arms.
  If the approach goes wrong, it is still over the water.
- Starship waits offset by about 9 km and glides down a sloping line to the tower, then flips. From orbit it comes in on the same slope.
- `BOOSTER IMPACT POINT` on the engineering panel (`F3`) therefore reads about +3000 m after a normal boostback.
- Where the booster has to divert to the sea it still aims straight at that spot.
- The Moon and Mars have too little air to glide in: nothing has changed there, nor in the two landing challenges.
- The BOOSTBACK minigame counts from the new aim point.

## From orbit to the landing without a break
- The clouds seen from space and the real ones near the ground now stand in the same places. They gain depth on the way down
  instead of being swapped.
- The mountains, the coast and the sea round Starbase can already be seen from high up, in the same colours as the real ones.
- Ground, sea and clouds lie under the same blue haze as the planet around them, so there is no ring or edge any more.
- On orbital missions the ship switches to its real position high above the clouds, not in the middle of them.

## Inside
- `Path`, `HomePath` and `PathPush` in `src/booster_flight.cpp`, `GlideHome` in `src/ship_flight.cpp`; `SHORT_MAX`, `PATH_SHORT`
  and `GLIDE_*` in `src/config.h`.
- `CLOUD_MAP_GLSL` and `HAZE_GLSL` in `src/shaders.h` are shared by the sky, the ground, the sea and the clouds.
- `Picture` in `src/terrain.cpp` draws the ground round the pad from above for the sky shader.
