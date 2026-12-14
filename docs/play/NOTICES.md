# Galaga native reconstruction notices

Galaga and its original graphics, music, program design and trademarks belong
to their respective owners. This is an unofficial reconstruction project.

The recovered C game routines originate from the Gyaraga project by GitHub
user **neiderm**: https://github.com/neiderm/arcade, pinned revision
248be0d9d80e04cf24ec5eaa1a2b50aa2f90795f, `galag/c_code/src`.
Original source comments are retained. `native/recovered/upstream.json` records
the original file hashes; the recovery notes describe local changes.
Its MAME platform adapter, MAME code and CPU interpreters are excluded.

Graphics, palette tables and the sound waveform PROM were recovered from the
reviewed Steam installation. Provenance and hashes are in
`native/recovery/steam-data.json`. The distributed native data contains no
arcade program chips, Unity player, Steam client libraries or original DLL.

Windows builds and source fallback use SDL 2.30.11; Linux can use an installed
SDL2 package. Browser builds use the SDL port supplied by the pinned Emscripten
SDK. SDL is distributed under the following license:

Simple DirectMedia Layer
Copyright (C) 1997-2025 Sam Lantinga <slouken@libsdl.org>

This software is provided 'as-is', without any express or implied warranty.
In no event will the authors be held liable for any damages arising from
the use of this software.

Permission is granted to anyone to use this software for any purpose,
including commercial applications, and to alter it and redistribute it
freely, subject to the following restrictions:

1. The origin of this software must not be misrepresented; you must not
   claim that you wrote the original software. If you use this software
   in a product, an acknowledgment in the product documentation would be
   appreciated but is not required.
2. Altered source versions must be plainly marked as such, and must not be
   misrepresented as being the original software.
3. This notice may not be removed or altered from any source distribution.
