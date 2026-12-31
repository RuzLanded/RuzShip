# Starship Simulator V20 — Booster & Graphics Overhaul

V20 is based on the supplied V19.1 project. Existing mission flow, hot staging,
planet selection, ship flight, re-entry, audio events, Mechazilla, scoring,
telemetry export and replay are retained.

## Main upgrades

### Super Heavy grid fins
- Rebuilt the four fin assemblies as visibly open lattice structures.
- Added perimeter rails, internal grid members, diagonal reinforcement,
  hinge barrels, attachment lugs and actuator struts.
- Kept the fin deployment latched after separation; fins remain extended
  throughout boostback, descent, landing burn and catch.
- Added a smoothed aerodynamic deflection command, rather than driving fin
  articulation directly from the keyboard input.

### Booster guidance
- Grid-fin aerodynamic authority scales with atmospheric density.
- Lateral fin force increases with dynamic-pressure proxy and is capped.
- Guidance uses lateral position and velocity to trim the return corridor.
- Boostback thrust direction is now consistent between the simulation and
  rendered booster attitude: it points against the current lateral velocity.
- The 90-degree boostback attitude is retained, followed by engines-down
  alignment for the landing burn.

### Exhaust orientation
- Retains the V19.1 correction that applies the booster attitude transform to
  its exhaust plume and engine glow. The plume therefore rotates with the
  nozzle direction instead of remaining world-vertical.

## Build (MSYS2 UCRT64 + Raylib 6.2)

```bash
g++ -std=c++17 -O2 src/*.cpp -o starship.exe $(pkg-config --cflags --libs raylib) -lopengl32 -lgdi32 -lwinmm
```

Run:

```bash
./starship.exe
```

## Important simulation note

The booster return remains a 2D flight-corridor approximation. Fin lift/side
force is represented by an altitude-dependent guidance model, not a full
six-degree-of-freedom rigid-body aerodynamic simulation. The visual grid fins
are procedural geometry and can be replaced by a detailed GLB model later.

This source package has not been compiled against the user's local Raylib
installation in this environment. Build it locally and share the complete
compiler output if any error appears.
