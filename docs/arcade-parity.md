# Arcade parity

Target: Namco's 1981 arcade game, **Namco rev. B** (`galaga` in MAME), default
cabinet settings, single-player. Keep the original horizontal movement and
portrait playfield in the default view. The alternate camera is cosmetic.

References: [Namco English operator manual](https://www.arcade-museum.com/manuals-videogames/N/NamcoGalagaEng.pdf#page=9),
[MAME hardware driver](https://github.com/mamedev/mame/blob/master/src/mame/namco/galaga.cpp),
and [Gyaraga disassembly project](https://github.com/neiderm/arcade) as a
reference lead, not included as a dependency.

## Checkpoint
- Implemented: five-row, 40-enemy opening grid (4 bosses, 16 butterflies,
  20 bees), differentiated enemy health and score, independently drawn 3D
  actors, and no enemy fire during the Stage 1 opening entry.
- Arcade manual score values captured in tests: bee 50/100, butterfly 80/160,
  boss 150/400, and boss attack score helper 800 or 1600 with escorts. Escort
  state is not implemented yet, so those latter awards are not reachable.
- The two-shot cap and press-to-fire are implemented as a starting model.
  Input behavior, collision envelopes, exact entry groups, paths, launch frames,
  formation motion and timing still need measurement against the original.
- The current stage loop is repeatable for testing, not a reconstruction of
  the arcade's later stages. Tractor beam, dual fighter, escorts, challenging
  stages, later-stage progression, extra lives and cabinet/attract behavior
  remain unimplemented. The synthesized audio and meshes are placeholders for
  comparison, not verified matches.

## First reference run
Record the arcade revision/settings, without distributing its ROM. Capture
one uninterrupted run from game start through the first wave with frame
numbers, a no-input opening followed by a separate input-driven run.
Mark first visible enemy, each cluster's first entry and landing, first dive,
first enemy shot, and first player shot and scoring event. Establish a common
frame-zero event and map the arcade playfield to world coordinates before
comparing. Use the project trace for baseline positions and add assertions
only when the measured reference supports them. Track score and lives
separately from positions. Do not label the build exact until these comparisons
pass for the full game and documented settings.
