# V24 — Atmosphere
- Press **M** to cycle time of day: dawn / noon / sunset / night (smooth blend).
- Sky colours, haze, stars, sun elevation and colour change with the time; night adds a moon.
- Whole scene is tinted per time of day (multiply overlay; sky is pre-compensated; fades out in space).
- Night lighting: tower floodlights + red beacon, pad floodlights, road light poles, assembly-bay lamps and door glow.
- Engine flames and the ground splash light up the surroundings at night/dusk.
- Not compiled here (no Raylib); rebuild from source. Rain / reflections not included.

## V24.1
- Night lamps rebuilt as depth-tested 3D glows on the real fixtures (no more glow through walls / floating orbs); second 3D pass after the tint.
- Flame light toned down (was blowing out to a white blob).

## V24.2 (floating-origin fixes)
- Night lamps and dynamic lights now apply the floating-origin shift (they were following the camera).
- Ground splash and the V23.2 plume squash used the shifted height as altitude: the splash discs rode along with the ship and the flame was squashed at altitude. Now use real altitude.

## V24.3 — Weather
- New src/weather.cpp/.h. Press **J** to cycle CLEAR / CLOUDY / RAIN / STORM (smooth blending).
- Cloud layer (320-620 m): world-anchored puffs drifting with time, grey ceiling from below, bright cloud deck from above, grey veil while inside the layer. Sky greys with overcast (fades out above the deck); sun/stars dim.
- Rain: world-anchored streaks slanted by wind, fade out toward the cloud base, ripples on the pad.
- Fog: translucent ground sheets under the camera + horizon haze band; rain adds haze.
- Storm: lightning bolts and full-screen flashes.
- Wind visuals: waving flags on the tower top, pad and bay (direction/strength from wind); smoke, steam and vented gas now drift with the wind.
- Max-Q vapor cone rebuilt (cone shells + turbulent collar + hull wisps) and stronger in wet air. Replaces the flat discs.
- All heights use real altitude; floating-origin shift applied only when drawing.
- Not compiled here (no Raylib); rebuild from source.
