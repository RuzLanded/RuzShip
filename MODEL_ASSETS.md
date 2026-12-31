# Starship, Super Heavy and the tower (since V50)

| File | Made from | By | Licence |
|---|---|---|---|
| `assets/models/starship.bin` | "Starship V2", https://github.com/kain26/starship-blender | kain26 | MIT |
| `assets/models/superheavy.bin`, `tower.bin` | "As solid as the proof", https://github.com/tangle-discovery/as-solid-as-the-proof | Machinist and the Tangle Discovery contributors | MIT (or Apache 2.0) |

Changes made: pieces nobody can see were left out, the rest thinned out into three levels of detail, moved into the frame of the game,
given joints (flaps, grid fins, catch arms, ship arm) and contact shadows. Heat shield tiles, engines, paint and light are the game's own.
The scripts are in `tools/models`. Both licence texts are in `assets/models/licences`: keep them if you share the simulator.
Without the three files the game falls back to the models it builds itself. SpaceX has nothing to do with any of this.

---
# Launch pad model (used since V25.5)

`assets/models/pad2.bin` is adapted from **"Ship 42 / Pad 2 Reconstruction" by Jay1023CN**
(https://github.com/Jay1023CN/ship42-pad2-reconstruction), created with Hi3D, licensed under
[CC BY 4.0](https://creativecommons.org/licenses/by/4.0/).

Changes made: only the eight launch-pad groups were extracted, then rescaled, moved, recoloured and
converted with `tools/convert_pad2.py`. Hold-down arms, quick disconnects, pipes, tanks and the
apron are drawn by `src/launch_pad.cpp`. The author describes the dimensions as estimates from
reference images. Keep this notice if you share the simulator.
