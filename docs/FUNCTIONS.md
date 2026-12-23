# What has to become native

> Written while the port still ran on psxrecomp, a recompiled copy of the original program. That is gone since 23 December 2026, and with it the switches back to the original
> (`ATLANTIS_ORIGINAL`, `_CHECK`, `_LISTS`, `_BOTH`, `_RENDERER`, F2) and the tools that recorded its pictures. They are still named here where they show how something was proven.

Every function of the USA game, sorted by part: `docs/functions.tsv` (address, Europe's address, size, part, how sure, name, what it does).
1,741 functions, 645,892 bytes: 1,263 of the game's own and 478 of Sony's library. Europe has the same code almost everywhere
(1,390 of 1,434 main-program functions identical, 40 changed, 4 without a twin), so one native version serves both.

| Part | Code | Functions | KB | Of these 3D maths (GTE) | How it goes native |
|---|---|---:|---:|---:|---|
| Start-up, main loop, timing, memory, level flow | SYS | 90 | 13 | | rewrite; PC clock and frame pacing |
| Disc files, loading, level data | FILE | 68 | 14 | | rewrite; straight file reads, no waiting |
| Controllers, rumble, demo recording | PAD | 14 | 4 | | rewrite on SDL |
| Saves | CARD | 5 | 2 | | rewrite; save files on the PC |
| Movies | MOVIE | 20 | 5 | 2 | rewrite with a PC video decoder |
| Sound, speech, music | SND | 61 | 13 | | rewrite on a PC mixer |
| Drawing core, textures, fades, 2D | GFX | 73 | 18 | 12 | rewrite on the native renderer |
| Drawing the level, sky, water | WORLD | 47 | 25 | 19 | rewrite on the native renderer |
| Models and animation | ANIM | 126 | 42 | 18 | drawing half: renderer; script half: logic |
| Particles, trails, shadows | FX | 89 | 32 | 6 | drawing half: renderer; motion: logic |
| Text, HUD, backpack, pause | HUD | 81 | 34 | 3 | rewrite; widescreen, PC prompts |
| Front-end menus (block 9) | MENU | 103 | 41 | | rewrite; PC options live here |
| Camera | CAM | 34 | 20 | 2 | translate, then smooth motion |
| Collision, paths, line of sight | COLL | 64 | 35 | 11 | translate exactly |
| Milo | MILO | 26 | 24 | | translate exactly |
| Enemies and companions | AI | 55 | 23 | 1 | translate exactly |
| Triggers, doors, pick-ups, platforms | OBJ | 129 | 57 | 1 | translate exactly |
| One-level code (blocks 16-29) | LEVEL | 106 | 89 | 1 | translate exactly, level by level |
| Mini-games (blocks 11-15) | MINI | 28 | 26 | 1 | last; not seen in any level yet |
| Vectors, matrices, random numbers | MATH | 44 | 6 | 10 | translate bit-exact |
| **Sony's PsyQ 4.7 library** | SDK | 478 | 108 | | **replaced, not translated** |

"Rewrite" is free to differ from the PS1. "Translate exactly" must give the same answers, or levels play differently.

Sony's library: the game calls only 130 of the 478 directly. When those have a PC version, all 478 are gone.

| Library | Functions | Called by the game | Replaced by |
|---|---:|---:|---|
| libgpu (drawing) | 43 | 16 | native renderer |
| libgte (3D maths) | 22 | 21 | C++ maths |
| libspu + libsnd (sound) | 173 | 37 | PC mixer and music player |
| libcd (disc) | 48 | 20 | file reads |
| libpress (movies) | 10 | 4 | PC video decoder |
| libcard + libmcrd (cards) | 82 | 12 | save files |
| libpad | 51 | 7 | SDL |
| libapi, libetc, libc | 48 | 12 | the operating system |

Code blocks: 9 menus; 11 "Wash the Moliere", 12 "Cookie Game", 13 one with Easy/Medium/Hard, 14 Vinny's wreckage, 15 Audrey's engine;
16 Leviathan, 17 Truck, 18 Fire, 19 Ice, 20 Flight, 21 Cove, 22 Mansion, 23 Inner City, 24 Ulysses, 26 Outer City, 27 Treachery,
28 Save Kida, 29 Swim. The loader's number is the block number less 8.

How it was made: five sub-agents read the main program's own code; block functions are sorted by block only; library names come from
matching the code against the 4.7 library release. "sure" is H (code proves it), M (strong context), L (guess).
Function counts can still shift a little: small handlers reached only through tables were found by a search.

Watch out for: timing counted in frames everywhere (logic stays at its original rate; smooth motion is added between steps);
memory blocks that move, with their owners' pointers rewritten; drawing code that keeps its stack in the PS1's scratchpad.
