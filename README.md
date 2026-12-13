# Galaga arcade study in Godot

The default is the original **224 × 288 Arcade graphics mode**, not a 3D art
redesign. Godot is the 3D-capable framework for later work; the current
player-facing scene uses nearest-neighbor arcade sprites and tiles.
This is an engine-port work in progress, not yet a verified identical port.

## Run it

1. Import `project.godot` in Godot 4 and press **F5**.
2. Choose **Open Galaga ZIP** and select your own Namco arcade graphics ROM
   archive. The importer checks six exact graphics/PROM files against the
   Namco rev. B catalog. It never runs the ROM's executable code.
3. Press **Enter** to start, use **Left/Right** to move and **Space** to fire.
   **Esc** ends the current run. There is no alternate camera key.

No ROM, decoded sprite sheet, or original audio is distributed here. The
loader remembers only the local archive path. Nothing is uploaded.
For supported chip names, see [ArcadeGraphics.gd](ArcadeGraphics.gd).

## Verify

```sh
godot --headless --path . -- --graphics-smoke
godot --headless --path . -- --smoke
godot --headless --path . -- --stage1-trace
```

The graphics check uses synthetic data to test chip layout, color conversion,
transparent pixels, native raster, file rejection and the render path. Game
tests cover movement, scoring, tractor capture, rescue, dual fire and
Challenging Stage results. No actual-ROM visual comparison is claimed.
See [Arcade parity](docs/arcade-parity.md).
