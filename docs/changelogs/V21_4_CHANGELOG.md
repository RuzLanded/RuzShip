# V21.4 — Restore Original Dark GLB Materials

- Removed the forced light-gray albedo tint from the Starship and Super Heavy GLB materials.
- The renderer now preserves the original material/base-color values embedded in each GLB asset.
- Kept the V21.3 baked geometry transforms and vehicle placement unchanged.
- Updated the application window title to V21.4.

This restores the darker appearance from the earlier build without forcing every material to pure black. The final appearance still depends on the GLB's embedded materials, textures, and scene lighting.
