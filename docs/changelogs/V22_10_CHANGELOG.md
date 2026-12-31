# V22.10 — Separation & Boostback Plume Fix

## Fixes
- Stage separation no longer teleports Super Heavy 4.5 m sideways.
- Initial lateral position and velocity are reduced to a small separation drift.
- Boostback guidance is retuned for the new initial conditions.
- Added a dedicated horizontal exhaust plume for boostback, drawn from the
  transformed engine/nozzle end in world space.
- Upright ascent and landing plume rendering remains on the existing Raptor renderer.

## Validation
- ZIP integrity and source brace balance checked.
- Both GLB assets preserved.
- Not compiled in this environment because Raylib is unavailable.
- Flight corridor remains a simplified 2D lateral model.
