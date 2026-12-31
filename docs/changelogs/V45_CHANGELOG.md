# V45 - Go aboard

## A space station
- New in MISSIONS: SPACE STATION. Launch, meet the station, dock (or press V / X and dock by hand), go aboard, undock, come home.
- Inside you float: WASD, SPACE and SHIFT, look with the mouse; or both sticks and the triggers. A laboratory, a garden, the living
  quarters, and a cupola with Starship docked outside and the whole Earth below.
- Pip, a small round robot, shows you around. Four jobs: bring the orange case to the lab, water the garden, find the axolotl, look
  out of the cupola. Things float, tumble and bounce, and you can take most of them.
- The wheel outside turns, and you see it turn from the garden window.
- A new achievement for coming home from there, and money for Starbase.

## Save your flights as video
- SAVE AS VIDEO in the quick menu, X or S while the highlights run: an MP4 with sound in the folder `videos`.
- Two sizes: best quality (up to 1080p at 60), or under 10 MB for sending. B or ESC stops and throws it away.

## Race your best landing
- Your best landing by hand flies next to you as a see-through rocket, and a label says how far ahead it is.

## Starbase grows
- Catches, missions, landings by hand and stars bring in money. STARBASE in the menu spends it: a second tower that really catches,
  room for more boosters, a faster crew, a better heat shield, stands for visitors.

## Today's flight
- A new landing or minigame flight every day, the same for everybody: world, weather, time and failure. One try counts.

## Faster and sharper
- As many pictures a second as your screen shows (144 on a 144 Hz screen), or 60, or no limit: FRAME RATE in the settings.
- UPSCALING: the game draws fewer pixels and builds the full picture out of several frames, like DLSS and FSR do. AUTOMATIC only
  does as much of it as it needs. It is our own: DLSS itself does not work with the kind of graphics this game uses.
- The engine jets and the glow of re-entry cost the graphics card much less.

## Engine jets by the equations
- The jet leaves the bell at the pressure the engine really has there. Low down the air squeezes it into a narrow flame with shock
  diamonds; higher up it opens, and in space it spreads into a wide pale fan. Every engine and every world has its own numbers.

## Two new soundtracks
- HOPE and ORGAN, both our own, played live by the game: they follow the flight, up to the landing burn. SOUNDTRACK in the settings
  has HOPE + ORGAN (hope near the ground, the organ in space), one of the two, or the calm one from before.

## Smaller things
- Starship no longer glows on its way up, and its video no longer breaks up there.
- The highlights wait until you have closed the quick menu.
- Prices and numbers in the menu are easier to read.

## Fixed afterwards
- Starship flown to orbit by hand and then given to the landing computer (L): on the way back the whole of Starbase was missing until
  the catch. It is there now, and Starship flies the banked turn home like on any other mission. `tools/home_test.cpp` checks it.

## Where it is
- `station`, `station_inside`, `station_outside`, `cabin_shapes.h`, `movie`, `video`, `ghost`, `upgrades`, `daily`, `nozzle`, `music`,
  `upscale_shaders`, `frame_time`, `render::Indoors`.