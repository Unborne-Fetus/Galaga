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
3. Press **Enter** or controller **Start** to start. Use **Left/Right**
   and **Space**, or the controller's D-pad/stick and **A**.
   **Esc** ends the current run. There is no alternate camera key.

No ROM, decoded sprite sheet, or original audio is distributed here. The
loader remembers only the local archive path. Nothing is uploaded.
For supported chip names, see [ArcadeGraphics.gd](ArcadeGraphics.gd).

## Verify

```sh
bash tests/check.sh        # All three checks; fails on runtime errors.
godot --headless --path . -- --graphics-smoke
godot --headless --path . -- --cabinet-smoke
godot --headless --path . -- --smoke
godot --headless --path . -- --stage1-trace
```

The graphics check uses synthetic data to test chip layout, color conversion,
transparent pixels, native raster, stage badges and rejection of invalid
downloads, console ROMs, and incorrect chip contents. The cabinet test
covers start, ready, game over, results, top-five initials, restart, and
dual-fighter shot slots.
The gameplay test covers scoring, capture/rescue, and Challenging Stages.
The optional private-archive test exercises the actual game loader and
a Stage 1 start using your own files:

```sh
godot --headless --path . --script tests/arcade_archive_smoke.gd -- /path/to/galaga.zip
```

It does not execute arcade program chips or compare emulator frames.
See [Arcade parity](docs/arcade-parity.md).

## Desktop builds and releases

[Galaga desktop release](https://github.com/Unborne-Fetus/Galaga/actions/workflows/release.yml)
builds x86-64 Windows and Linux ZIPs on pushes to `main` or when run
manually. Get both ZIPs from the run's **Galaga-Desktop-Packages** artifact.
A push of a version tag such as `v0.1.0` pointing to a commit on `main`
also publishes an unofficial GitHub prerelease after checks pass.
No release is created for ordinary commits or manual runs. Packages
contain the executable, its matching PCK and setup instructions, not ROMs.
