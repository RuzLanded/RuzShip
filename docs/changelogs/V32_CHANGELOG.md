# V32 - Orbit map

## Small map
- The corner map is now a real planet with day, night, clouds and city lights, turning with the time of day.
- It shows the path ahead, highest (AP) and lowest point (PE), Super Heavy, the tower and where Starship comes down.
- Close to the ground it looks at the arc from the side; higher up it backs off until the whole orbit fits.

## Big map
- `M` in flight (controller: D-pad right) fills the screen with it. The flight goes on and can be flown from there.
- Drag or `W A S D` turns it, the wheel or `Q` / `E` zooms, `C` resets it. `M`, `ESC` or a camera key goes back.
- Point at the path to read the height there and the time until Starship passes.
- Times to the highest and lowest point, once around, deorbit window, predicted miss.
- Orange path: braking in the air. Dashed ring: the orbit to reach. Dashed path: where it would land if it left orbit now.
- `F12` saves a picture of it.

## Changed
- Time of day in flight is now `ALT + M`. On the pad, in the free camera and in photo mode it is still `M`.
- Free flight warns when the ship is leaving the planet for good, and mentions fast forward in orbit.
- Labels no longer cover the flight instruments, and landing banners no longer cover the help page.
- PREDICTED MISS after the deorbit burn is worked out live. Before, it kept showing the value from before the burn.
