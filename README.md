# Galaga — native C reconstruction

The active player compiles recovered Galaga game routines as ordinary C.
It runs the original stage/game task structure with a new SDL host for input,
graphics and sound. The browser build compiles that same C to WebAssembly.
There is no game CPU interpreter, instruction decoder, emulator fallback,
Unity player or dependency on a Steam installation at runtime.

The provided Steam build contains the original **Namco Rev. B** program and
graphics. All six program-chip CRCs match that revision. The native game code
starts from [neiderm's Gyaraga C reconstruction](https://github.com/neiderm/arcade),
with its original MAME platform layer excluded. The new host draws the original
graphics and synthesizes the three-voice waveform audio. See
[recovery findings and provenance](native/recovery/README.md).

**This is an experimental reconstruction.** Startup, inputs, rendered frames,
generated PCM and a scripted game session are checked. Complete arcade parity,
all stages and capture/rescue need further validation. The cabinet high score
and Local Top Scores are saved on the device or browser profile.
The previous Godot recreation is preserved in
[legacy/godot](legacy/godot/) and is excluded from the native builds.

## Play and controls

[Download Windows ZIP](https://github.com/Unborne-Fetus/Galaga/releases/download/native-v0.2.0-alpha1/Galaga-Native-Windows.zip)
· [Download Linux ZIP](https://github.com/Unborne-Fetus/Galaga/releases/download/native-v0.2.0-alpha1/Galaga-Native-Linux.zip)
· [Download browser build](https://github.com/Unborne-Fetus/Galaga/releases/download/native-v0.2.0-alpha1/Galaga-Native-Web.zip)
· [Release notes](https://github.com/Unborne-Fetus/Galaga/releases/tag/native-v0.2.0-alpha1)

[Native builds on main](https://github.com/Unborne-Fetus/Galaga/actions/workflows/native.yml)
produce Windows, Linux and browser packages. Extract the entire desktop ZIP
and run `galaga.exe` on Windows or `galaga` on Linux. The graphics and waveforms
are compiled into the player; no ROM selection, game-data folder or terminal
argument is needed. Linux needs SDL2 (`libsdl2-2.0-0` on Debian/Ubuntu).

| Key | Action |
| --- | --- |
| Enter | Start; automatically inserts a credit if needed |
| Left / Right or A / D | Move |
| Space or J | Fire |
| X | Hold for autofire |
| 2 | Start an alternating two-player game |
| 5 | Insert a credit |
| Esc or P | Open or close the pause menu |
| M | Mute / unmute |
| Tab | Switch between arcade and cockpit view |
| F2 | Toggle original pixels and the overhead voxel view |
| F3 | Switch between remastered stereo and original cabinet audio |
| F4 | Open or close Local Top Scores |
| F11 | Fullscreen |
| ↑ / ↓ and Enter | Navigate the desktop pause menu and select |

The browser page also has touch buttons. Click **Play** once to enable the
game and audio, then use **Start** or Enter. Standard controllers work on desktop
and in browsers that expose the standard Gamepad mapping: D-pad/stick to move,
south button to fire, west button for autofire, Start to start/pause, and Back
to change cameras. On desktop, the D-pad and south button navigate the pause
menu. Controller disconnect during a round pauses the game. High score, camera
and audio settings are remembered locally; they are not shared between devices.
On Windows, Galaga checks for new builds in the background. Open the pause
menu, choose **Download Update**, and choose **Restart to Update** when it is
ready. The game verifies the download before replacing the executable; settings
and local scores are stored separately. Extract the game to a writable folder
before using the updater. Existing builds older than 0.5.13 need one manual ZIP
installation to get the new updater.

On Linux, the pause menu opens the ZIP download directly. On web, check for a
new version and restart the tab when the hosting site has a newer build. If a
self-hosted copy has not been updated yet, the menu links directly to the new ZIP.

## Voxel remaster

An optional **Original pixels** setting displays the 224×288 cabinet raster
with integer scaling when it fits; Tab still switches to the cockpit.
The overhead voxel camera preserves the 7:9 action area on wide and ultrawide displays.
The same arcade star palette and motion continue into both mirrored side fields. Tab switches to the first-person
cockpit during a round. The cockpit faces the formation head-on; both views
share the same live game. Ships bank as they move, and the level cockpit
shows sculpted front silhouettes for the three original enemy types using materials
sampled from their actual arcade sprites. Every opaque sprite
pixel, including both kinds of projectiles, text and reserve icons, becomes
a 1×1×1 voxel. Explosions keep their source animation and add brighter,
slower-moving fragments that spread along all three axes. Original scoring, collisions, movement and audio timing are unchanged.
The remastered audio interpolates the original voice waveforms, separates them
gently in stereo, and places synthesized explosions on the matching side.
The original audio option retains the cabinet PCM mix.
Video output targets 60 FPS while game logic stays at its original 60.6 Hz.
Live firing uses one 11-tick cooldown (181.5 ms instead of the prior 132 ms
autofire interval), shared by keyboard, controller, mouse aiming, and touch.
The first shot is immediate. A paired fighter launches both projectiles
together; the cooldown does not limit concurrent in-flight shots. The
original-pixel camera uses the same live rules; the title/attract demo retains
its original shot behavior.
The cockpit has an adaptive render buffer that can trade resolution for frame
pacing during sustained load without changing the arcade simulation. Ship
surface strips are cached to reduce geometry work. Projectiles leave short
trails built from their actual positions. Original pixels are unchanged.
The camera button mirrors Tab for touch devices. The cockpit radar marks actual
enemy contacts by family and excludes debris and shots.

## Local Top Scores

Local Top Scores lists the five best finished games on this device. Enter
three initials after a qualifying game with Left/Right to change letters, Fire
to advance, and Start to save. These entries are separate from the cabinet’s
default 20,000 high score and are not uploaded automatically.

## Local two-player arcade

Press **2** or the controller's north face button on the title screen, or use
**2 Players** in the browser. Two players take turns with the same controls.
Each resumes their own score, spare fighters, and remaining formation;
the cockpit trim turns amber for Player 2. This is local alternating play,
not simultaneous flight or online multiplayer.

## Fighter capture and rescue

In one-player mode, a Boss Galaga can catch your fighter in its tractor beam.
You can dodge the beam, or let it take one fighter and use a spare to shoot
the carrier **while it dives**, without shooting the captive. A rescued
fighter docks to your right and fires with you. The original-pixel view
uses the cabinet beam tiles; the two remaster views draw the beam in voxels.
Approach, return, and docking timings are not cycle-accurate comparisons to
the original cabinet.

## Special diving formations

On eligible combat stages, a flashing attacker can split into three craft.
The formation uses the cabinet's recovered wave patterns and bonus values;
shoot the entire group to earn its round bonus.

## Build and modify

Use CMake 3.20+, a C11 compiler and Ninja or another CMake generator:

```sh
cmake -S . -B build/native -DCMAKE_BUILD_TYPE=Release
cmake --build build/native --config Release --parallel 3
ctest --test-dir build/native -C Release --output-on-failure
python3 -m unittest discover -s native/tests -p 'test_*.py'
```

SDL 2.30.11 is fetched at a pinned revision when an installed SDL2 package
is unavailable. Windows builds link SDL statically. For the core and media
checks without SDL, configure with `-DGALAGA_BUILD_PLAYER=OFF`.

| Source | Recovered behavior |
| --- | --- |
| [game_ctrl.c](native/recovered/game_ctrl.c) | Attract, start, player lifecycle, scoring and stage flow |
| [gg1-2.c](native/recovered/gg1-2.c) | Formation, stage tokens, game task dispatch |
| [gg1-2_1700.c](native/recovered/gg1-2_1700.c) | Fighters, rockets and attack scheduling |
| [gg1-3.c](native/recovered/gg1-3.c) | Entry waves and flight tables |
| [gg1-5.c](native/recovered/gg1-5.c) | Enemy movement, bombs and collisions |
| [gg1-7.c](native/recovered/gg1-7.c) | Original sound task logic |
| [native/host](native/host/) | New platform, pixel renderer, audio mixer and SDL player |

These are editable C functions and data structures. Changes rebuild directly
for the desktop and browser; no ROM patch or emulator is involved.

Build the web player with **Emscripten 4.0.19**:

```sh
emcmake cmake -S . -B build/web -DCMAKE_BUILD_TYPE=Release
cmake --build build/web --parallel 3
cp native/web/index.html build/web/index.html
```

Serve `index.html`, `galaga.js` and `galaga.wasm` together over HTTP. The build
uses Asyncify to preserve the recovered C task flow while yielding to the
browser between frames.

The browser check exercises the compiled game in Chromium, including movement,
firing, pause/resume, a running audio context, pointer controls and portrait
layout at desktop and mobile sizes. Install `native/tests/requirements-web.txt`
and run `python native/tests/browser_smoke.py http://localhost:3000` against
your local server to repeat it.

## Verify or reproduce the extracted data

Normal builds use the reviewed, checked-in C data tables. To reproduce them
from your own copy of the supplied Steam build:

```sh
python3 native/tools/extract_steam_assets.py /path/to/GALAGA.zip
```

The extractor also accepts the GALAGA installation folder or `Release_1.dll`.
It checks the native plugin's SHA-256 and the identified data CRCs before
writing anything. It extracts **13,088 bytes of graphics and waveforms**;
the six original program chips are identified but not bundled. The original
Steam executable, native plugin and Steam libraries are not redistributed.

Run `galaga_probe --frames 18000` for a scripted session, or add
`--capture frame.ppm` to inspect its final software-rendered frame. Linux CI
also checks these paths with AddressSanitizer and UndefinedBehaviorSanitizer.

See [notices and upstream attribution](native/NOTICES.md).

### Optional global score sharing

Local scores need no network. The separate [community scoreboard service](online-leaderboard/README.md) can be connected when hosted. On Web select **Global scores**; desktop uses **F5** with `GALAGA_LEADERBOARD_URL` configured. Opening it never submits a score. The community board is self-reported.

### Private playtest reports

During a run, press **N** in the Windows player or on the hosted web game.
On touch, use the existing two-finger pause gesture and select **Report issue**.
Enter the separate Galaga upload-only token provided by the playtest organizer.
Opening or closing the form does not send anything. **Send report** sends
only the title and details you entered, selected category, game version,
platform and current stage. The game does not attach images, gameplay,
saves or scores. No token is built into the game or stored for you.

For a local browser check, serve the repository's `docs` folder and run
`python native/tests/browser_marked_report.py http://localhost:3000`.
The test intercepts all report requests locally; it does not contact the inbox.
