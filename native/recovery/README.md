# Steam GALAGA recovery

The reviewed input archive has SHA-256
`ff1db3d22dee6bbe481c57c6052c8f49b210303c8202954ac67b8ce3d9ea3a02`
and is 50,903,138 bytes. It contains a Unity Mono build: managed C# menus and
platform services, Unity textures, and a native game module at
`GALAGA_Data/Plugins/Release_1.dll`.

The native DLL is x86-64, 505,344 bytes, SHA-256
`5bb94ff88f87835374d865af00686e9f3a4ed03f12963e579a2403a7584c34f8`.
Its export table identifies it as `GameGalaga_dx9_Release.dll`, with 45
entry points for input, frame updates, rendering, audio, settings and saves.
Its retained type information identifies the Galaga virtual machine, Z80
state and Namco waveform sound. The original Steam native module therefore
uses an arcade CPU emulator. That module is not used by this port.

## Identified original program

The original game program is present verbatim in the native DLL's data section.
The following file offsets identify **Namco Rev. B**, not a guessed variant:

| Chip / role | DLL file offset | Bytes | CRC32 |
| --- | --- | --- | --- |
| gg1-1b.3p / main 0000 | 0x66a00 | 4096 | ab036c9f |
| gg1-2b.3m / main 1000 | 0x67a00 | 4096 | d9232240 |
| gg1-3.2m / main 2000 | 0x68a00 | 4096 | 753ce503 |
| gg1-4b.2l / main 3000 | 0x69a00 | 4096 | 499fcc76 |
| gg1-5.3f / movement | 0x65a00 | 4096 | bb5caae3 |
| gg1-7.2c / sound | 0x64a00 | 4096 | d016686b |

Complete SHA-256 fingerprints and graphics/audio offsets are recorded in
[steam-data.json](steam-data.json). No CPU program chips are included in the
native assets. The runtime contains native C functions and compiled constants.

## Recovered C and new host

The existing repository already cited the public Gyaraga reconstruction.
This port imports its recovered C functions from pinned revision
`248be0d9d80e04cf24ec5eaa1a2b50aa2f90795f` of
[neiderm/arcade](https://github.com/neiderm/arcade), `galag/c_code/src`.
Its C functions follow the original game task and interrupt structure.
This is an existing manual reconstruction, not a claim that the Steam DLL
was automatically decompiled into complete high-level source.

The old `galag.c` MAME adapter, the MAME tree, CPU interpreters and binary
placeholders are excluded. New platform code supplies ordinary arrays for
screen state, keyboard input, frame scheduling, graphics decoding, waveform
mixing and SDL output. Original game routines run directly as compiled C.
The fixed frame period is 16.5 ms; sound tasks run twice per frame.

Original upstream files and hashes are listed in
[upstream.json](../recovered/upstream.json). Local corrections:

- Normalize source line endings and complete tentative table bounds using
  their existing initializer sizes so the same C compiles with MSVC.
- Make the intended signed 8-bit type explicit across compilers.
- Declare `flv_init_data` before use for modern C compilers.
- Size the collision-notification storage to the full 0x9200–0x927f bank.
  The original bomb collision path reads 0x9268–0x9276, beyond the upstream
  C array's 96 bytes. The assembly memory map labels this tail as unused RAM.
  The change removes a real global-buffer overflow found with ASan.
- Preserve the original 0xff sentinels in 8-bit comparisons. Restore the
  original high-score cursor and the missing bonus-fighter award branch.
  Rule checks cover digit carry, high-score updates, first and repeating
  bonus thresholds, and avoiding duplicate awards at the same score.
- Match the original two-byte challenge attribute stride and three-bit
  sprite variant mask. Reset the bomb-drop table cursor on each new stage,
  as the original routine does. Checks exercise all 64 challenging-stage
  selections twice, including repeated stage initialization.
- Preserve the linear ROM byte lookup for bomber timing across row boundaries
  ([original routine `c_08BE`](https://github.com/neiderm/arcade/blob/248be0d9d80e04cf24ec5eaa1a2b50aa2f90795f/galag/galagao_ASxxx/rom0/game_ctrl.s)).
  A 40-enemy formation legitimately addresses the next row; the 2D C-array
  expression instead invoked undefined behavior. The last lookup reads the
  first opcode at 0935, matching the cabinet layout.
- Correct the [stage table wrap and clone-attack threshold](https://github.com/neiderm/arcade/blob/248be0d9d80e04cf24ec5eaa1a2b50aa2f90795f/galag/galagao_ASxxx/rom0/new_stage.s).
  The four-stage loop starts at 27, not 28; the threshold is zero on the first
  two stages and during challenges, and ten otherwise.
- Restore the movement and exit conditions of the formation transition task
  [`f_1D32`](https://github.com/neiderm/arcade/blob/248be0d9d80e04cf24ec5eaa1a2b50aa2f90795f/galag/galagao_ASxxx/rom0/gg1-2_fx.s)
  instead of writing an uninitialized task state.

Native assets consist of the original character/sprite graphics, palette and
lookup tables, plus the sound waveform PROM. They are compiled C arrays, not
an original DLL or ROM image. The extractor uses only Python's standard library.

## Validation and limits

- Local x86-64 Linux builds run the recovered game with keyboard-equivalent
  scripted movement and firing. The software renderer produces the original
  224 × 288 screen and the mixer produces nonzero signed PCM samples.
- Sanitized and optimized scripted sessions exercise gameplay, rendered pixels,
  and PCM. A second run plays from the title to Stage 8 using only legal inputs
  and verifies the displayed and awarded bonuses on Stages 3 and 7.
- An SDL smoke test runs the real native frontend with dummy video/audio
  devices. This checks loading and the frontend path, not audible quality.
- Windows and Linux native checks pass in CI. The local Chromium check loads
  the real WebAssembly game, starts Stage 1, verifies keyboard movement and
  firing, pauses/resumes it, and checks an active browser audio context.
  It also checks pointer controls and the portrait layout at desktop and
  mobile viewport sizes. Browser output uses SDL's Canvas framebuffer path.
- This does not prove cycle-accurate arcade equivalence. Full stage coverage,
  challenging stages, capture/rescue, sound quality and exact timing still
  need runtime comparison against the original. The host starfield also
  needs further latch/timing validation. High score persists on this device;
  complete arcade initials-table behavior has not been independently verified.
- The one-player tractor beam, rescue, and paired fighter are playable and have
  ordinary-input regressions; their movement and exact arcade timing still
  need independent cabinet comparisons.
- Recover the special-squad selection and flight tokens (flash, split, return)
  using the original stage parameters and ROM tables. Regression play reaches
  Stage 4 and sees both transient clones join the leader.
- Local alternating two-player turns preserve each player's own formation,
  Captured fighters now stay with their owner across turns and can be rescued
  when that player returns. Being captured does not itself switch players.
  task state and spare fighters. Both players share upright cabinet controls.
- The Steam front-end menus, achievements, leaderboards and platform services
  are not part of this native reconstruction.
