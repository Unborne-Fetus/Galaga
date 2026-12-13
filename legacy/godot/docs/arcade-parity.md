# Arcade parity

Target: Namco's 1981 arcade game, Namco rev. B (`galaga` in MAME), default
cabinet settings, single-player. Gameplay has horizontal movement and a
portrait playfield in the only player-facing view. The underlying Godot 3D scene is retained for later work and not drawn.

References: [Namco English operator manual](https://www.arcade-museum.com/manuals-videogames/N/NamcoGalagaEng.pdf#page=9),
[Midway Galaga arcade manual](https://www.arcade-museum.com/manuals-videogames/G/Galaga.pdf#page=15),
[MAME Galaga hardware driver](https://github.com/mamedev/mame/blob/master/src/mame/namco/galaga.cpp),
and [Gyaraga disassembly project](https://github.com/neiderm/arcade) as a
reference lead, not included as a dependency.

## Implemented and tested in Godot, not yet frame-compared to the arcade
- 40-enemy opening grid: 4 bosses, 16 butterflies and 20 bees. Opening
  convoy membership and order follow the board object-slot table. The first
  Stage 1 convoy enters in paired, opposite-side launches; later groups
  in that stage enter in order. Paths and inter-convoy delays remain approximate.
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
- Cabinet sequence: Player 1, Stage 1, Ready after a lost fighter, Game
  Over, Results, and a qualifying top-five initials screen. Scores are held
  for the runtime session, and the idle display alternates with the
  Galactic Heroes table. Layout and entry behavior follow the
  [cabinet routines](https://github.com/neiderm/arcade/blob/master/galag/galagao_ASxxx/rom0/gg1-4.s).
  Exact message delays are
  not yet measured. Results count a paired rocket as one shot, reflecting
  the original two rocket slots, and round the hit ratio to one decimal.
- Movement alternates one- and two-pixel steps at the fixed board tick.
  A dual fighter uses the original 15-pixel spacing.
- Stage badges compose ones, fives, tens, twenties, thirties, and fifties
  using original tile IDs, with forty shown as thirty plus ten.
- Cabinet layout and rocket/stage badge behavior cross-checked against
  [the operator manual](https://www.arcade-museum.com/manuals-videogames/G/Galaga.pdf#page=15)
  and the public Gyaraga reconstruction's
  [tile-write table](https://github.com/neiderm/arcade/blob/master/galag/c_code/src/pe_string.c),
  [stage badges](https://github.com/neiderm/arcade/blob/master/galag/c_code/src/gg1-2.c),
  and [rocket logic](https://github.com/neiderm/arcade/blob/master/galag/c_code/src/gg1-2_1700.c).
  Source references are not runtime dependencies.

## Remaining parity gaps
- Exact path coordinates, start-to-start convoy timing, fire frame/latency,
  collision envelopes, difficulty progression, escort release and fighter
  capture/rescue timing need measured original runs. Current trajectories,
  beam selection and later-stage formations are approximations.
- Challenging Stages use the eight cyclic sprite/palette selections and
  paired-versus-staggered entrance patterns identified in the board table.
  Flight curves are not yet measured. Special transformations, cabinet credits, attract mode, two
  players, the original attract gameplay demo and audio/visual comparison remain
  unfinished. Classic assets are not distributed.
- Imported sprite, PROM, and character decoding pass synthetic checks and a
  headless Stage 1 start using a private verified arcade archive. These tests
  are not a frame-by-frame arcade comparison.
  The 05xx star palette includes the original red/green pulldown resistance.
  Cabinet timing, HUD, starfield latch changes, sprite animation and sound
  still need original hardware comparison.
  Audio is not wired into Arcade mode.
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

Opening formation and challenge table references: [object-to-cell map](https://github.com/neiderm/arcade/blob/master/galag/galagao_ASxxx/rom0/task_man.s) and
[convoy membership, sprite and entrance controls](https://github.com/neiderm/arcade/blob/master/galag/galagao_ASxxx/rom0/gg1-3.s).
Star palette electrical data: [MAME Galaga driver](https://github.com/mamedev/mame/blob/master/src/mame/namco/galaga.cpp).
