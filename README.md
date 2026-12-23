# Atlantis: ReSurfaced

A native PC port of the PlayStation game *Disney's Atlantis: The Lost Empire* (Eurocom, 2001): the game's own code rewritten
in C++, with its own Vulkan renderer, sound and controls. It aims to be the PC version the developers might have made, not a
copy of the console. The USA (SCUS-94636) and Europe (SCES-03533) releases are both supported. **Windows 10 or 11, 64-bit.**

> **You need your own copy of the game.** Nothing from the disc is in this repository or in the download.

> **Made with AI, guided by a human.** The code and documents here were written by Anthropic's Claude. The project's author
> directed the work, played it, and made the decisions. Details: [AI.md](AI.md).

## Screenshots

<table>
  <tr>
    <td><img src="docs/images/temple.jpg" alt="Milo before a temple in Outer Atlantis"></td>
    <td><img src="docs/images/lava.jpg" alt="Milo in the lava caves"></td>
  </tr>
  <tr>
    <td><img src="docs/images/stairs.jpg" alt="Milo on the steps of Inner Atlantis"></td>
    <td><img src="docs/images/submarine.jpg" alt="On the bridge of the submarine Ulysses"></td>
  </tr>
</table>

Taken in ReSurfaced, widescreen, with anti-aliasing. The game's art belongs to its owners.

## Getting started

1. Download the latest zip from [Releases](../../releases) and unzip it anywhere.
2. Start `Atlantis.exe`. With **your own** game disc in a CD or DVD drive it makes a copy to play from (a few minutes, once; scratches are often no problem), or plays straight from the disc. Or choose a disc image: `.chd`, `.cue`/`.bin`, `.img` or `.iso` (an `.iso` lacks part of the speech and film sound).

It tells the releases apart by itself, and later starts go straight into the game. You need a graphics card with Vulkan 1.3 and a
current driver. Saves and settings are kept in `%APPDATA%\Atlantis`.

## Features

Everything is set in the game's own menus, under **Options**, in the main menu and the pause menu, and applies at once.

**Picture**
- A Vulkan renderer that draws the game's scene from its own data: steady geometry and straight textures, a depth buffer, and
  your window's or monitor's full resolution.
- Smooth motion at any frame rate. The game itself still runs its 30 steps a second (Europe 25); its speed is unchanged.
- Widescreen (16:9, 16:10, 21:9), tall (5:4, 3:4, 9:16) or the window's own shape, that shows more instead of stretching, with the HUD kept in its corners.
- Anti-aliasing (FXAA, 2x, 4x), texture filters for the world, effects and text, V-Sync, variable refresh, borderless full screen.

**Controls**
- Any controller through SDL3, or the keyboard, bound to what the player does rather than to console buttons, with separate
  bindings for walking, driving, flying and the menus. Button prompts follow the controller in use.
- Dead zone, camera speed and inversion, vibration as it was or stronger; the DualSense's light bar and triggers.

**Sound and game**
- Music, effects, speech and movies played by our own code, clean or as the console sounded, with a slider of its own for speech.
- Sound follows Windows' output device. Much faster loading. Opening logos and movies can be skipped.
- **Extras**: the cheats as switches, every level, concept art, models, movies, and what the developers left on the disc.
- Saves are ordinary memory card images, so they can be exchanged with the original game.

## Status

All 14 levels of both releases run, and all of the game's own functions are native C++. While they were rewritten they were
compared with the original step by step. The game has **not yet been played from start to end** in this form, and has only run on
one PC (Windows 11, NVIDIA). Please report problems with `log.txt`, and after a crash the `crash-<date>-<time>.txt` beside it, from
`%APPDATA%\Atlantis`. The game writes them itself; nothing is sent anywhere.

## More detail

| Page | What's in it |
|---|---|
| [docs/BUILDING.md](docs/BUILDING.md) | building, how the program is put together, tests, making a release |
| [NOTES.md](NOTES.md) | what was found out about the game: discs, addresses, developer switches |
| [PLAN.md](PLAN.md) | what is done and what comes next |
| [docs/OPTIONS.md](docs/OPTIONS.md), [CONTROLS.md](docs/CONTROLS.md), [JOURNAL.md](docs/JOURNAL.md) | the options pages, controls, Extras |
| [docs/RENDERER_PLAN.md](docs/RENDERER_PLAN.md), [DEPTH.md](docs/DEPTH.md), [SMOOTH_MOTION.md](docs/SMOOTH_MOTION.md) | the picture |
| [docs/SOUND.md](docs/SOUND.md), [MENUS.md](docs/MENUS.md), [FUNCTIONS.md](docs/FUNCTIONS.md) | how the original does it, and what replaced it |
| [docs/PORTING_GUIDE.md](docs/PORTING_GUIDE.md) | how to port another PlayStation game: steps, tools, tests, mistakes to avoid |

## Licence

GPL-3.0, see [LICENSE](LICENSE). The download includes SDL 3 (zlib licence), liblzma, zlib and Zstandard, and the GCC and mingw-w64 runtime libraries; their
licences are in its `licenses` folder.

## Credits

- Eurocom, for the original game.
- [SDL](https://www.libsdl.org/) by Sam Lantinga and contributors: window, sound output and controllers.
- [psxrecomp](https://github.com/RetroPortingToolKit/psxrecomp): the static recompiler the work started from. The game ran on it
  while its functions were rewritten one by one. None of its code is in this program.
- [Ghidra](https://ghidra-sre.org/), used to study the original program.

## Disclaimer

An unofficial fan project, not affiliated with or endorsed by Disney, Eurocom, Sony Interactive Entertainment or any other rights
holder. All trademarks belong to their owners. No game data is included or distributed; you must own the game to use this.
