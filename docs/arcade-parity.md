# Arcade parity

Target: Namco's 1981 arcade game, Namco rev. B (`galaga` in MAME), default
cabinet settings, single-player. Gameplay has horizontal movement and a
portrait playfield in the default view. The angled 3D view is cosmetic.

References: [Namco English operator manual](https://www.arcade-museum.com/manuals-videogames/N/NamcoGalagaEng.pdf#page=9),
[Midway Galaga arcade manual](https://www.arcade-museum.com/manuals-videogames/G/Galaga.pdf#page=15),
[MAME Galaga hardware driver](https://github.com/mamedev/mame/blob/master/src/mame/namco/galaga.cpp),
and [Gyaraga disassembly project](https://github.com/neiderm/arcade) as a
reference lead, not included as a dependency.

## Implemented and tested in Godot, not yet frame-compared to the arcade
- 40-enemy opening grid: 4 bosses, 16 butterflies and 20 bees. Three
  independently shaped 3D meshes. No enemy fire during the Stage 1 entry.
- Distinct scoring in formation vs. flight. Bosses take two hits with a
  visible color change; 1–2 escorts alter airborne boss score.
- Tractor beam takes a ship; defeating the captor during a dive returns the
  ship to the player. Dual fighters shoot as a pair and can lose one half
  without costing another reserve. Captive ships are hittable independently.
- Challenging Stages at 3, 7, 11 and so on, with five formations of eight and
  no enemy fire, followed by the hit tally and a 10,000-point perfect score.
  Stage 3 has executable zero-hit, partial-hit and perfect-result checks.
- Bonus fighter thresholds start at 20,000 and 70,000, then every 70,000.
- Fixed gameplay frame of 16.5 ms (60.606... Hz), derived from the MAME
  board's 384 × 264 raster at 6.144 MHz, independent of display speed.
- Per-run hit ratio, two-shot baseline, game over and restart.

## Remaining parity gaps
- Exact entry group membership, path coordinates, fire frame/latency,
  collision envelopes, difficulty progression, escort release and fighter
  capture/rescue timing need measured original runs. Current trajectories,
  beam selection and later-stage formations are approximations.
- Later bonus stages repeat the same route families. Individual stage
  patterns, special transformations, cabinet credits, attract mode, two
  players, high-score initials and original sound/visual matching remain
  unfinished. Classic assets are not distributed.
- Camera size/audio look acceptable in headless scene checks only; no
  visual comparison result is claimed.
- Never label the build with a parity percentage without defined acceptance
  criteria and a trusted original reference.

## First reference run
Capture one uninterrupted arcade run from game start through Stage 3.
Include separate no-input and guided capture/rescue runs with frame numbers.
Mark each group's first entry and landing, first dive, first enemy
shot, player shots and score transitions. Establish a shared frame-zero
event and map the arcade 224 × 288 visible area to the Godot world.
Use `--stage1-trace` for fixed-step positions and add reference assertions
only once the original data supports them.
