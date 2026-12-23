# Building and testing

## Building
MSYS2 with the mingw64 packages gcc, cmake, ninja, SDL3 (static), xz, zlib, zstd, vulkan-headers and shaderc (`glslc`); Python and ffmpeg for the tests.
Run everything from the repository's folder, in Git Bash or MSYS2:

    . tools/env.sh
    cmake -S src/shell -B build/pc -G Ninja && cmake --build build/pc -j 6
    bash tools/game_folder.sh build/game        # as a player has it, with the icon

`python tools/build.py` does the first line, one build at a time however many copies of the project ask.

Your own disc images go in `disc/` (USA) and `eu/disc/` (Europe), as .cue with its .bin files. They are only needed for tests and for the
icon `game_folder.sh` puts into the program. They are never committed.

## How the program is put together
| Folder | What |
|---|---|
| `src/shell/` | the program around the game: `src/native/calls.h` lists the functions the files call from each other; a new function goes there and at the end of its own file. `start.cpp` asks for the disc once and picks the release, `cd.cpp` copies a CD, `disc.cpp` and `chd.cpp` read images; memory, clock, disc, cards, window, crash reports, the tests' door |
| `src/native/` | the game's own functions, one source for both releases; `at(USA, Europe)` picks an address. Compiled twice into the one program: the namespaces `atl`, `shell` and `snd` become `atl_usa`, `atl_eu` and so on |
| `src/render/` | the Vulkan renderer |
| `src/media/` | movies, sound banks and the music player; know nothing of the game |

The game keeps its original memory layout (2 MB), because its data files point into it. `src/shell/machine.h` is all the native code stands on.
A function is registered with `add(family, name, address, function)`; `guest(address, ...)` calls the one at an address, `wrapped()` the one
registered there before it. An address nobody registered prints `[game] MISSING ...`.

## Tests
All of them run hidden, silent and without real controllers.

| Tool | What |
|---|---|
| `tools/gamerun.py` | starts the game and plays a script of steps; its header lists them |
| `tools/levels.sh load OUT` | saved states of every level, which the others start from |
| `tools/same.sh OUT OLD NEW levels...` | do two builds play exactly the same? Compares every step |
| `tools/jumps.sh OUT levels or screens...` | what still moves in steps between two pictures? Table and pictures (docs/SMOOTH_MOTION.md) |
| `tools/own_sweep.sh OUT SEEDS` | plays every level by itself; looks for crashes and missing functions |
| `tools/own_saves.sh OUT` | saves, saves over it, loads |
| `tools/menus.sh OUT usa` | walks through every Options page |
| `tools/heroes.sh OUT` | a saved state for every playable character |

`EU=--eu` before a script runs it on Europe. With `--control-port` the clock only moves when the game waits, so runs repeat exactly.
Settings for one run: any setting of `settings.ini` as `ATLANTIS_...`, for example `ATLANTIS_ASPECT=21:9`; others are explained where they are read.

## A release
1. Set the version in `src/shell/version.h`.
2. `bash tools/release/build.sh` makes the zip and its .sha256 in `dist/`. It stops if a private folder name, the game's art or an unexpected
   file would be in it. `dist/symbols-v<version>/` is kept, not given out: `tools/crash_lookup.sh` needs it to read crash reports.
3. `python tools/release/fresh.py ZIP USA.cue EUROPE.cue OUT` tries it as a new player: scratch folder, empty settings, every way of starting it.
4. Release notes: `tools/release/notes-v<version>.md`. Publishing only with the author's word.
