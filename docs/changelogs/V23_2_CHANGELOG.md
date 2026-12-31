# V23.2 — Ground Interaction & Starship Plume Attach

- Starship plume and engine glow now start at the GLB nozzle exit (no gap).
- Booster plume is shortened and widened when low over the pad/ground.
- New DrawPlumeGroundWash: flat glowing splash disc plus two expanding shock rings, fading out by ~22 m altitude (booster and ship).
- Not compiled here (no Raylib); rebuild from source.

## V23.2.1 bug fixes
- Ground-wash disc no longer draws around the ship while still stacked on the booster.
- Booster grid-fin force had inverted sign (positive feedback, drifted away when lateral assist was off). Fixed.
- Landing-burn event/sound could re-fire each time throttle dipped; now fires once.
- Booster boostback direction is now latched before the flip (was re-evaluated mid-burn, causing a random 180° flip). Overshoot now shuts engines down instead.
