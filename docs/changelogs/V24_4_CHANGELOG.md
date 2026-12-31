# V24.4 — Autopilots that finish the mission

Found by running the flight code headless over a sweep of staging times
(T+4 s to T+60 s, all four planets). Before: ship caught 0 of 29 flights on
every planet, booster 19 of 29 on Earth. After: ship 29 of 29 on every planet,
booster 28 of 29 on Earth, 29 Moon, 29 Mars, 24 Super-Earth (the remaining
losses are staging within seconds of liftoff).

## Ship
- Auto re-entry only armed below 450 units, so a ship falling from high up
  arrived far too fast, skipped the belly-flop and tried an impossible
  landing burn. It now goes flat as soon as it starts to fall.
- The flip point is found by simulating the flip and landing burn forward
  (drag included) instead of a closed-form estimate that ignored drag.
- New SECO: with auto re-entry on, the engines shut down when the coast will
  reach a 120 km apogee or fuel drops to 20 %, and stay off until the landing
  burn. Before, the default full throttle burned the tanks dry.
- HUD shows SECO status; `V` (manual re-entry) lifts the hold.

## Booster / stack
- Booster autopilot hot-stages at 72 % fuel if `T` has not been pressed.
- HUD shows the staging hint while the stack is together.
- A stack that falls back to the pad faster than the touchdown limit explodes.

## Other
- Time scale up to 8x.
- HUD: altitude column no longer touches "SUPER HEAVY".
- Chopstick truss diagonals follow the arm taper (unused `z2`).
- Compiles clean with `-Wall -Wextra`.
- VS Code build task compiled a `main.cpp` that does not exist in the root and
  the debug launch pointed at a task with another name; both fixed.
