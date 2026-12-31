# V22.9 — Booster Return & Altitude-Faded Launch Cloud

## Booster separation / boostback
- Separation starts Super Heavy at X=+4.5 with VX=+2.6, moving away from pad.
- Starship receives a small opposite offset/velocity.
- Boostback direction is selected toward pad centreline X=0.
- Closed-loop return demand combines lateral position and velocity.
- Boostback throttle tapers toward zero as the booster approaches the pad.
- Boostback phase is extended to provide a longer return window.

## Vehicle proportions
- Booster GLB width scale increased from 0.734x ship scale to 0.98x.
- Visible booster height scale increased from 1.08x to 1.12x.
- Simulation height and mass remain unchanged.

## Launch cloud
- Deluge remains active to 26 seconds / 180 m rather than shutting down at 8.5 seconds / 45 m.
- Plume size and intensity fade smoothly with booster altitude.
- Continuous diverter wash is emitted while the stack remains near the pad.
- Both +X and -X outlets remain active, with larger, longer-lived wash streaks.

## Validation
- Source brace balance and ZIP integrity checked.
- Not compiled in this environment (Raylib is not installed).
- Physics remains a 2D lateral flight-corridor approximation, not a full 6-DOF flight model.
