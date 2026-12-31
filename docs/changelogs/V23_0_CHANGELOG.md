# Starship Simulator V23.0 — Super Heavy Rework

## Core changes
1. Replaced the separate world-space boostback cone with the 33-engine Raptor
   plume renderer transformed together with the booster body.
2. Added phase-based active engine groups: 33 ascent, 13 boostback, 3 landing.
3. Restored the orange exhaust envelope in the light-optimized booster plume.
4. Made boostback thrust direction responsive to lateral position and velocity.
5. Added throttle taper and braking reversal near the pad centreline.
6. Kept engine glow, vehicle attitude, and exhaust direction on one transform.

## Preserved assets and systems
- Starship and Super Heavy GLB models.
- Launch mount, Mechazilla, QD systems, deluge, flame diverter, HUD, audio,
  telemetry, and existing mission/recovery flow.

## Validation
- ZIP integrity and structural source checks completed.
- Not compiled against Raylib in this environment.
- Physics remains simplified 2D lateral guidance, not full 6-DOF dynamics.
