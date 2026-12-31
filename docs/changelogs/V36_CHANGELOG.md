# V36 - The broadcast bar

## The bar at the bottom
- Laid out like the overlay of the real Starship streams, measured on frames of one: engines on the outside, SPEED and ALTITUDE, LOX and CH4, a line drawing of the vehicle over the horizon, the clock in the middle.
- Super Heavy and Starship have their own drawings now: grid fins, hot-staging ring and engine skirt on one, nose, flaps and tile line on the other. Until staging the left one shows both on top of each other. The flaps spread for the belly-flop, and the lander for the Moon has legs and no flaps.
- Starship's half stays dark until its engines light. Super Heavy's half steps back a few seconds after it is home.
- Engines light and go out one after the other, never all at once.
- The bar grows with the window, and the text is made for the exact size, so it is sharp from 1180 x 640 to fullscreen.

## What the real one does not have
- THR: the throttle. When you fly by hand, a white mark shows what you asked for.
- Percentages at the tanks. The orange mark on LOX is where Super Heavy has to stage to get home.
- Metres below 10 km, where a stream says 0 KM.
- The phase of the flight, the next event, and a small arrow at the drawing: that is where it is really going.
- An orange line and YOU FLY over the half that is in your hands. Failed engines are red, and so are nearly empty tanks.
- `F7` hides all of that and leaves what a stream shows.

## Also
- Call-outs and result banners in the same lettering. Notes at the top left grow with the window.
- The game leaves the controller alone (buttons and vibration) while another window is in front.
- Messages no longer cover the launch prompt or the list of keys.

## Files
- `src/telemetry.h/.cpp`: the bar. `src/ui.h/.cpp`: the readout font and shapes with smooth edges.
- `assets/fonts/D-DIN-Bold.ttf`: D-DIN by Datto, SIL Open Font License 1.1 (`D-DIN_LICENSE_OFL.txt`). Without the file the game takes a font from Windows.
