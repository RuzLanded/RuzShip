# V22.4 — Flame-Diverter Smoke Revision

- Replaced the obvious sphere-cloud smoke with connected tapered plume segments.
- Routes the initial plume horizontally through both modeled flame-diverter channels.
- Turns the plume upward only after it reaches the channel outlets.
- Adds subtle turbulence and widening with height.
- Reduced opacity and removed the large ground-level blanket effect to keep the pad and tower visible.
- Only runtime source file changed: `src/deluge.cpp`.
- Visual approximation only; no CFD or real plume/thermal calculations.
