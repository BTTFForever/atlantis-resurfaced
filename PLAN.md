# Plan

Goal: the PC version the developers might have made. Each step keeps the game playable, and keeps the original path behind
a build switch until its replacement is proven (trace, baseline, replace, prove).

The first plan had eight steps, from a recompiled program to none of the console left. All eight are done (23 December 2026); the native stages
below are how.

## Standalone game (user, 2026-12-22)
The port starts straight into the game, as its own program.
- Windows icon from the game's own art: the Atlantean memory-card save icon.
- Window title, first-run disc choice, options and loading in the game's own style, using its fonts, frames and sounds.
- PC options belong in the game's own menus, not in a separate window.
- Nothing from the disc goes in the repository. The icon and art are read from the player's disc, or redrawn by us.

## Native stages (function counts from docs/FUNCTIONS.md)
Same method as RC Revenge Pro: trace, record what the original does, replace, prove against it. The original stays behind a build switch
until its replacement is proven. The game is playable after every stage.

| Stage | Parts | Functions | What the player gains |
|---|---|---:|---|
| A. PC foundations | PAD, CARD, FILE, SYS + libpad, libcard, libcd, libapi | 177 | quick loading, PC saves, any controller |
| B. Maths | MATH + libgte | 44 | nothing visible; everything later needs it |
| C. Drawing, own Vulkan renderer (docs/RENDERER_PLAN.md) | GFX, WORLD, drawing halves of ANIM and FX + libgpu | up to 335 | true high resolution, widescreen, steady geometry |
| D. Screens | HUD, MENU | 184 | own title and menus, PC options and prompts, Atlantean icon; no launcher |
| E. Sound and movies | SND, MOVIE + libspu, libsnd, libpress | 81 | clean sound, no sound-chip or movie-chip emulation |
| F. Game logic | COLL, MILO, OBJ, AI, CAM, script half of ANIM, motion half of FX | 308 | smooth motion at any refresh rate |
| G. Levels | LEVEL, then MINI | 134 | every level fully native |
| H. No console left | remaining recompiled code and OpenBIOS removed | 0 | one ordinary PC program |

### Stage H, in order (measured 2026-12-23)
What still ran of the console's code was counted over six levels, the menus and a fresh start.

| Step | What still runs | What replaces it | State |
|---|---|---|---|
| H1 Sound library and chip | nothing any more: 75 of Sony's functions ran for nothing | our player (audio.cpp, speech.cpp) | done; the library is not started. The chip's own emulation goes with H8 |
| H2 System code | only the loops that never return (program_entry, main, main_loop, set_memory_limits): native behind ATLANTIS_NATIVE_LOOP=1, because states can't be saved or loaded while they are native | rest_system.cpp, 140 functions | done; the loops are always native in src/shell |
| H3 Controllers | nothing: Sony's driver is never started (only saved states from before still have it running) | pad.cpp | done |
| H4 Disc and memory card start-up | CdInit, callbacks, MemCardSync | file.cpp, card.cpp do the work already | done in src/shell |
| H5 Pictures in video memory | PutDispEnv, SetDrawEnv, SetDefDispEnv and what they call; the rest is answered by draw.cpp, which keeps the 1 MB itself | the renderer | done in src/shell |
| H6 Time | VSync, interrupts, events, OpenBIOS | our own clock, paced by the renderer | done in src/shell |
| H7 Calls between native functions | 1,170 of about 1,500 are plain C++ calls (`calls.h`). By address still: what the game's own data points to, functions something is put around, and code loaded only sometimes | 23 December 2026 | every level and menu screen the same as 0.1.0 at every step |
| H8 One ordinary PC program | recompiled code, OpenBIOS and the emulated chips leave the program | own start-up, window and first-run disc choice | runs; what is left is listed below |

From a fresh start into the first level about 60 of Sony's 478 functions still run (a third of them only once, while starting). Then: the Mini-Games page (docs/JOURNAL.md has the recipe), smooth motion for the levels' own objects, widescreen menu backgrounds.

ANIM and FX are counted in C; their logic halves are finished in F. Stage 2's test routes come before A, so every stage can be checked.

## Where it stands (23 December 2026)
Stages A to G are done: 1,327 functions native in the USA version, 1,330 in Europe. Of H, everything but H7: `src/shell` is the program around the
native code, with no recompiled code, no OpenBIOS and no emulated chips, and psxrecomp has left the project.

**Next**
1. Version 0.2.0: docs/RELEASE_0.2.0.md. (0.1.0 came out on 23 December 2026.)
2. Playing it from start to end, both regions; other graphics cards than NVIDIA.
3. The Mini-Games page (docs/JOURNAL.md has the recipe), Strong vibration, widescreen menu backgrounds.
4. H7 is done as far as it is useful: see the table.
5. Perhaps: one program for both regions.
