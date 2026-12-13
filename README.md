# Galaga 3D study

A playable, editable Godot 4 reconstruction of the 1981 arcade game's opening stages. The objective is **arcade gameplay parity with 3D presentation**, not a
reinterpretation. This first checkpoint is **not** an exact replica or a release.

Import `project.godot`, then press **F5**. **Enter** starts, **Left/Right**
moves, **Space** fires, and **Tab** switches the default top-down camera to an
angled 3D view without changing gameplay.

The project includes independently written code, procedural models and
synthesized effects. It contains no commercial ROM, original sprites/music,
or copied disassembly source.

## Verification

```sh
godot --headless --path . -- --smoke
godot --headless --path . -- --stage1-trace
```

The smoke test covers camera visibility, formation count, scoring, shot limits,
tractor-beam capture and rescue, dual-ship volleys and loss, the Challenging
Stage result, bonus fighter thresholds, and game over. The trace outputs this build's
opening positions, not arcade golden data. See [Arcade parity](docs/arcade-parity.md).
