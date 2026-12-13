# Galaga arcade study in Godot

The default runs immediately at **224 × 288** with separately drawn,
built-in pixel art. Godot is the 3D-capable framework for later work;
the player-facing scene remains nearest-neighbor pixel graphics.
This is an engine-port work in progress, not yet a verified identical port.

## Run it

1. Import `project.godot` in Godot 4 and press **F5**, or open a desktop build.
2. Press **Enter** or controller **Start**. Use **Left/Right** and **Space**,
   or the controller's D-pad/stick and **A**. **Esc** ends the run.
3. Optional: on the title screen, press **F2** and choose **Load original
   arcade graphics** to select your own Namco Rev. B ZIP. The importer only
   reads six graphics/PROM files locally; it does not execute ROM code.
   Choose **Use built-in graphics** to switch back.

No ROM, decoded sprite sheet, or original audio is distributed. Nothing is
uploaded. For supported chip names, see [ArcadeGraphics.gd](ArcadeGraphics.gd).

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

### Updating

The window title and Options screen show your version. On the title screen, press **F2** and click **Check
for updates** in Options or press **F1** to open the [Galaga
releases page](https://github.com/Unborne-Fetus/Galaga/releases), including
prereleases. Download the newer ZIP for your OS, extract it to a new
folder, and launch it. Your optional arcade archive selection is kept separately. There is no automatic download or installation.

Tagged builds display the exact version tag; Actions builds on main add a
short commit ID to the development version.
