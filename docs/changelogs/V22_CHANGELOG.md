# V22 — Mechazilla and Deluge Upgrade

## Launch mount and deluge
- Rebuilt the pad center as a broad steel orbital launch table with radial ribs,
  support legs and six hold-down assemblies.
- Added a simplified flame-deflector trench with sidewalls.
- Added a perimeter water manifold with eight radial supply branches.
- Added eight animated water jets and a layered steam plume.
- Deluge starts at T-4 seconds, remains active through early liftoff, then
  gradually shuts down.
- Replaced the old random ignition-only pad steam burst with flow-driven
  deluge steam particles.

## Mechazilla
- Replaced the minimal tower frame with four heavy columns, dense modular
  cross-bracing, splice plates and reinforced footings.
- Added working platforms, guardrails, access ladder/elevator spine, service
  risers, cable tray details, headframe and warning beacons.
- Rebuilt both animated chopstick assemblies as box-truss structures with
  hinge drums, actuator details and contact pads.
- Preserved existing carriage animation state and catch behavior.

## Compatibility and preserved systems
- Preserves V21.5 GLB vehicle assets and original dark materials.
- Preserves flight physics, hot staging, booster return, grid-fin behavior,
  ship flaps, audio, telemetry, replay, camera and HUD.
- Adds `src/deluge.h` and `src/deluge.cpp`; CMake's source glob includes them.
- Window title updated to V22.

## Validation notes
- Source structure and integration points checked.
- ZIP contents and bundled GLB asset presence checked.
- Not compiled against the user's Windows/MSYS2 Raylib 6.2 installation.
- Water flow is a visual simulation, not a CFD/hydraulic model. Tower geometry
  is an engineering-inspired procedural approximation, not a surveyed replica.
