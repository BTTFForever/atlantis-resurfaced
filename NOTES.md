# Notes

## The discs (2026-12-22)
| Copy | Verdict |
|---|---|
| USA, SCUS-94636 | Good. The base version (60 Hz). |
| Europe, SCES-03533 | Good. Second version. |
| Europe "Beta (2001-08-02)" | Every file identical to retail Europe. No use. |
| Atlantis.BIN (Australian disc) | Europe again; program and overlays identical. 33 sectors of XADATA.STR differ: 27 blank, 6 failing their own checksum (scratched disc). Deleted by the user on 23 December. |

Files: `SCUS_946.36`/`SCES_035.33` main program (0x80010000, 0x8E000 bytes, entry 0x80010008); `OVERLAY.BIN` code overlays and
menu text; `GFXFILE.BIN` level data (starts `XFSA`); `XADATA.STR` movies, speech and music, interleaved; `3MN_BLNK.DAT` a dummy
that runs into the audio track.

## Overlays
Plain 2 KB-aligned blocks in OVERLAY.BIN, all loaded at one address. The main program holds a table of 21 {sector, 0} pairs.

| | USA | Europe |
|---|---|---|
| Load address | 0x8009D938 | 0x8009DCB8 |
| Table | 0x8008C4B4 | 0x8008C824 |

Each block starts with an id (9 to 30). Two of the 21 hold no code; a 22nd block is in the file but not in the table.
The other 19 are native code too.

## Working on it
Building, tests and releases: docs/BUILDING.md. Until 23 December 2026 the game ran on psxrecomp, a static recompiler, while its functions were rewritten one by one and
compared with the original in the same program. That is over: psxrecomp, its build and the switches back to the original code (`ATLANTIS_ORIGINAL`, `ATLANTIS_CHECK`,
`ATLANTIS_LISTS`, `ATLANTIS_BOTH`, `ATLANTIS_RENDERER`) are gone. Notes and design documents from before still name them where they say how something was proven.
Ghidra: 1,436 functions of the main program and the level code were decompiled for study; that output is never committed.

## Licences
Our source was compared with psxrecomp's line by line on 23 December 2026 (361,286 lines of theirs): only everyday lines such as includes match. RC Revenge Pro's code is
GPL-3.0; its designs are reused, not its code.

## Levels, cheats and developer switches (2026-12-22, USA)
All 14 Level Selector entries load and all 13 playable ones respond to control (`tools/levels.sh`). Tested only for the first
seconds of each level: nobody has played one through, and sound is unchecked. Memory card save and load, options, concept art,
model viewer, movie list, death and restart, pause: work.

**The cheat** (main menu, once it has settled; under 30 frames between presses):
Left, Right, Right, Up, Down, Down, Right, Left, Left, Down, Up, Up. Table 0x800AA3E8, code 0x800A69C0. It is the only sequence
found: every read of the pad words in the main program and the 19 code blocks was checked for one.
Tests skip the typing: `cheat:unlock`.

| Address | What it does |
|---|---|
| 0x800966D0 | unlock bits: 1 Level Selector, 2 all movies, 4 concept art + model viewer |
| 0x800AACD8 | the menu's own copy of bit 4 (front-end block only) |
| 0x800956B3 = 1 | no damage from ordinary hits (0x80013BD4). Only read, never written: a leftover developer switch. Not covered: the truck level (own code, OVERLAY.BIN 0x20BB4 and 0x20D10) and falls (0x80037DC8, minus 10). `cheat:god` therefore also keeps health at 99 |
| 0x800956B8 = 2 | the same (default 1), also only read; it also forces the player's value at +0xA0 to 0x5CD (0x8003E45C) |
| 0x800956B0 | read only, default 1: a developer setting for the camera distance, 600 - 100 x (value - 1), at 0x800558B8 |
| 0x800956B6 = 2 | read only; makes 0x8003FD94 refuse one kind of request. Not studied |
| 0x80096762 / 0x80096760 | health (100 at most) / lives, 16 bit; copies kept at 0x80096778 / 0x80096776 |
| 0x80098F54 / 0x80098F56 | level to start / current level: 2 Mansion ... 14 Save Kida, 16 ending |
| 0x800963E4 | code block loaded now; loader 0x80068110(block) |
| 0x80095C19 | frame skipping allowed (0x80069104) |
| 0x80095C1F | attract-mode demo: 1 starting, 2 playing |
| 0x800AAE8C | menu screen to go to next: 0x0F load, 0x10 save, 0x14 Level Selector, 0x22 features |

Developer leftovers in the data (docs/JOURNAL.md): three unused creatures, the sounds of a removed test level, difficulty names, and the messages "FRAME-SKIP PRIM ERROR" and "PRIM MEMORY OVERFLOW".

## SDK and Europe (2026-12-22)
- Sony PsyQ Runtime Library **4.7**: all 12 library stamps in both programs say 0x0047, and the 4.7 release's code matches function by
  function (the linker dropped unused functions, so whole objects don't match).
- Function map and stages: `docs/FUNCTIONS.md`, `docs/functions.tsv`, PLAN.md. Level code blocks are listed there.
- Tests on Europe: `tools/gamerun.py --eu`. Europe's addresses: unlock 0x80096A50, health 0x80096AE2, lives 0x80096AE0, no-damage
  0x80095A23, level 0x800992D6.
- One program since 0.2.0. `src/shell/start.cpp` asks for the disc once, tells USA from Europe by the program's SHA-1, starts that game.
- Europe tested like USA (2026-12-22): 14 of 14 levels load, 13 of 13 respond to control, opening seconds only. The Level Selector leaves
  the "current level" at 2 in both regions; the loaded code block (USA 0x800963E4) tells which level is running.

## The program without psxrecomp (2026-12-23)
- Compared with the psxrecomp build before that went: levels 0 to 12 in both regions and 15 USA menu screens played the same. Then compared again, build against build, after its last names and files were
  taken out: all levels of both regions the same at every step (tools/same.sh). The truck level (6) varies by itself after a while, the same build against itself too. Not compared: menu screens 1d and 1f, Europe's menus.
- Saves are in `%APPDATA%\Atlantis\saves`; cards in a `saves` folder beside Atlantis.exe are copied there once, when there are none yet.
- Something native code asks for that does not exist prints `[game] MISSING ...` once and does nothing.
- The programs treat text as UTF-8 (src/shell/program.manifest), so any Windows user name and folder works. Needs Windows 10 1903.
- Discs (2026-12-23): `cd.cpp` copies the first track of a CD through Windows' raw reads, no administrator needed: first all that reads well, jumping ahead at scratches, then backwards from behind each
  scratch, then single sectors slowly. The author's scratched Australian disc: 145,484 of 145,491 sectors, all the same as the good Europe image, 7 missing (speech and films), 9 minutes; tried one after
  the other a single bad sector took 25 seconds. Damage in XADATA.STR (sector 16483 on) only touches speech and films: silence as long as what was there, so films keep their time.
- Playing from the disc (`cd::Reader`, choice "D:\" in disc.txt): the game's two files go to memory by a thread that waits while speech or a film needs the drive; without that a film got 3 pictures in 26 seconds.
  A scratched sector is empty after the drive gives up, and not tried again.
- `.chd` (`chd.cpp`, version 5, lzma, zlib, zstd; not FLAC, which only the sound track uses): every sector the same as the .bin. `.iso`: films whole; of each sound sector 16 of 18 groups, known by their
  pattern, the rest is worked out from both sides (`XaSound::bridge`). If an .iso has no sound at all, films run silently at their right speed. `tools/disc_check.cpp` compares two images.
- A disc image as the only argument is played and remembered (for game launchers such as Quiver).

## Native code (2026-12-22)
`src/native/` holds one source for both regions; `at(USA, Europe)` picks the address. How it was checked while the original could still run beside it:
- `ATLANTIS_CHECK` compares the first 300 calls of each function, then one in 64. Differences only at 0x80091bc4 to 0x80091bd7 (Europe 0x80091f3c on) are the emulated drive's position.
- (Then) `tools/same_steps.sh OUT FAMILIES [levels]` (EU=--eu, LEAN=X,Y,BUTTONS) plays the same state and input with families native and original and compares every game step: Milo, camera and one
  number made from everything in the level (`ATLANTIS_PLACE_LOG`). Collision and camera: the same in 13 levels of both regions, 200 to 300 steps each. It found what the function
  tests could not: `copy_in` wrote nothing to the scratchpad in the real game.
- Two differences there are the game's own timing, not our code: the truck level (6) varies for a while in every run, original against original too (six runs of each; the player and
  the camera never differ), and Europe's submarine (2) has two possible first steps after loading.
- Test players, from a loaded state: `ATLANTIS_PLAY=SEED` plays varied directions and buttons, the same for the same seed; `ATLANTIS_WALK=HEADING` walks one way; `ATLANTIS_AT=X,Y,HEIGHT,HEADING`
  puts the player somewhere; `ATLANTIS_RADIO=N` restarts at checkpoint N and stands on its radio.
- **Playable characters.** Number at player+0xa7: 0 Milo, 1 Mole, 2 Audrey, 4 Vinny, 5 Kida (3 unused; 11 submarine, 12 truck, 14 flyer). Changed at a radio, which is also the checkpoint: the stand
  (object sort 9) opens the dial (sort 8), Cross picks, `hero_rebuild` makes the new one. Its placement has a bit for each character it refuses (+0x1a). The dial's sixth position opens the save prompt.
  Milo climbs walls and swings along bars, Kida climbs walls, the others neither; Vinny pushes anything, Milo light things, the others nothing; Mole is smaller and fires three shots. Triggers, doors, guards,
  voices and animations ask for the character too. `tools/heroes.sh OUT` makes a saved state for each through the real radio (EU=--eu; EACH=1 one per checkpoint): test with those, not only with Milo.
- `ATLANTIS_ORIGINAL` also takes single function names. With `ATLANTIS_MOTION_LOG`, also set `ATLANTIS_ORIGINAL=camera`, or the log misses camera jumps.
- Level 7 at full speed, one after the other: 88 refreshes a second with collision and camera original, 115 to 117 native.
- Loading, from choosing a level to playing, in screen refreshes (60 a second), original -> native: Ice 1473 -> 823, Outer 887 -> 260, Swim 1977 -> 1360.
  Ice and Swim include a movie. GFXFILE.BIN and OVERLAY.BIN are kept in PC memory (33 MB).
- Changed on purpose: loading no longer waits for speech or music to stop; no controller search (about half a second at start and after a
  reconnect); every controller counts as an analogue pad; rumble stops if it is switched off while running; the item memory returns
  "none" where the original froze the game on a bad size.
- Saves are ordinary memory card images. New and original code load each other's saves, in both regions, and overwriting works.
- All sound is ours: `src/native/movie.cpp`, `speech.cpp`, `audio.cpp` (docs/SOUND.md, section 8). Streamed sound was measured equal to the original's, not listened to.
- Not tested: a full card, an unformatted card, formatting, a real controller's rumble, playing any level to its end.
- Two identical scripted runs of the original differ a little (Milo can even end up in a pit), so pictures are compared by eye over several runs.

## Our Vulkan renderer (2026-12-22, docs/RENDERER_PLAN.md)
- On by default since the user approved it (22 December 2026). `ATLANTIS_RENDERER=original` leaves it out; With `ATLANTIS_BOTH=1` (tests) the original drawing goes on underneath and F2 switches to it and back.
- No PS1 drawing packets any more: `src/native/lists.h`, `put()` in `draw.h`. `ATLANTIS_LISTS=console|check` for tests (docs/RENDERER_PLAN.md).
- Hooks in a code block that shares its memory with others give `FrontEnd` as last argument of `add()`: they act only while that block is loaded.
- Corners and textures are exact by default; `ATLANTIS_CORNERS=ps1` shows our renderer with the console's rounding. `atlantis_replay -i` does the same.
- (Then) `title.toml` had `pgxp = true` (the engine follows corners through memory). Such a build refuses save states of earlier builds, quick saves
  too; memory cards are not affected. `tools/states.py` converts copies for tests.
- `ATLANTIS_SCALE=N` sets the resolution. If Vulkan can't start, the game says so and ends.
- Building now needs `glslc` (MSYS2 package shaderc).
- Speed (`tools/speed.sh LEVEL`, level 7 at full speed, test build, no other game running), refreshes a second: USA 87 with exact corners,
  130 with `ATLANTIS_CORNERS=ps1`; Europe 78 and 118. The game needs 60 and 50. Following corners through memory costs about a third;
  native drawing routines (C7) make it unnecessary. Not measured on a slower PC.
- Drawing the original picture on the processor (`--renderer software`, used for recordings) runs the menus below full speed; the normal game doesn't.

## Tarzan (Eurocom, 1999), compared with Atlantis (2026-12-22)
- User's own discs, one folder up; unpacked with `tools/disc_files.py` into `../tarzan/`. Never commit any of it.
- PS1: `tools/shared_code.py` finds none of Atlantis's own code in Tarzan's main program. Only Sony's library and four movie unpacking functions match
  (level overlays not compared). A different compiler or rewritten code would hide a common ancestor, so this says "not the same code",
  not "unrelated".
- Its names point to a different layout of data: .GEO/.TEX models and maps, .OVL overlays for heroes and levels, `t:\GameEng\Engine`.
- PC (TARZAN.EXE, 27 May 1999): a real Windows program with its own `_pc_bin` data, Glide, Direct3D and software drawing (low, high, window)
  chosen with F5 to F10, DirectSound, and its own movie files (.ECM). So Eurocom kept the game and wrote PC drawing paths, which is the
  route of stage C7.
- How the PC version draws (from its decompiled program, 1,846 functions; nothing run): the game puts triangles with decimal corners, 1/distance, colours and a
  flags word into one list, sorts them far to near (0x4A9380) and hands them to Glide (0x49D970), Direct3D (0x497050) or software (0x4A5160) (0x4A4CF0). So Eurocom kept
  the PS1's drawing order and its four see-through modes, but used exact corners and straight textures: the same design as ours. One flag chooses the
  smooth or sharp texture setting per polygon.
- Its PC front end is text menus of its own (start mode, graphics, keyboard, joystick, sound, a recovery mode after a crash), F1 to F10 keys included. The save
  screen the user remembers was not found by name in the program's text, so its likeness to Atlantis is not confirmed.

## Name and icon (2026-12-23)
- The port is called **Atlantis: ReSurfaced** (window title in `src/shell/main.cpp`, `TITLE` in `src/shell/start.cpp`). Folders, settings and program files keep the name Atlantis. The page for cheats,
  developer options and leftovers is called **Extras** (docs/JOURNAL.md, after its first name).
- The icon is the golden Atlantean "A" of the game's own lettering: texture 0x5004000 of file 0x1000087, 32 x 32, 16 colours. It is game art, so it is never in the repository: `Atlantis.exe --icon DISC PROGRAM...` makes it
  from the disc (`src/shell/icon.h`; 256 down to 16 points) and puts it into the program; `tools/game_folder.sh` does that. A download comes without it: the program makes icon.ico from the disc for the window.
- `Block(NN)` as last argument of `add()`: a function of code block NN. Several blocks may have different functions at one address; native.cpp keeps them in a chain and runs the one whose block is loaded.
- The user chose the stair-step look for every size of the icon (no blending, no smoothing), 2026-12-23.
- (Then) measuring what was left: `ATLANTIS_COUNT=FILE` counts the console functions that still run; `tools/still_original.py FILE...` names them. Old saved states carry Sony's running pad and sound drivers, so only a fresh start gives a fair count.
- `ATLANTIS_MINI=N` starts level N (17 to 21 are the unused mini-games) a fixed three steps after a saved state is loaded.
- native.cpp holds up to 2,048 hooks and stops the program when one cannot be added. With the earlier 1,024 the last 115 were silently left out.

## Play test, 23 December 2026 (the user, USA)
- Only ran, never walked: the engine starts with a digital pad and turns the stick into the D-pad until the game switches it through Sony's library, which we no longer start. `default_mode = "analog"` alone does not help from a fresh start; `lock_mode = true` does. No digital mode any more (only `build/replay`, for sessions recorded with it). `deadzone = 1`: the game's own (48 of 128) is the only one; it walks from 73 and runs from 89.
  Lesson: saved states bring their pad mode along, and `stick:` in gamerun.py goes in behind the engine. Test with `pad:` or `keep:`, from a fresh start.
- Whitmore not smooth in the menus: `motion_ready()` came only from the level camera. Now also from `front_end_draw_models`.
- `saves/diagnostics/session-*/inputs.csv` holds a whole session's buttons and can be replayed (`PSX_DIAGNOSTIC_REPLAY`, same pad mode as when it was made).
- Fish tank bubbles: a texture the game scrolls in video memory, some lines a step. `Reader::find_slides` finds these copies, up or down; the shader draws the texture part of the way.
- Saved as Vinny, loaded as Milo with Vinny's grenades: `select_hero_model` also returns who it is, which the decompiler does not show. Ours returned nothing. All native functions were
  then checked against the original's calls for results that are used but not given (both regions): this was the only one. The vehicles had the same fault when their level was started afresh.
- Submarine propellers (Ulysses) jumped: their script turns them a quarter in 13 steps and starts again, which looks the same with four blades, but smooth motion swept them back 83 degrees in one step.
  `starts_again` in motion.cpp finds such a restart (8 steady steps, then a jump of 1/2, 1/3, ... of a turn about the same axis) and blends from the pose that looks the same. Crystals (half a turn) had it too.
  The last number of ATLANTIS_MOTION_LOG counts them. Scripts 6 and 7 of file 100000d switch the propellers off, with the same restart before slowing down.
- Glider trails crossed over at the start of each step: a piece took the present width of the one behind it, not the width it had in the last picture (`trail` in effects.cpp).
- Characters and camera in coarse steps: the poses and directions are now drawn exact (`fine_pose`, `motion_exact`, `motion_fine_turn`); the game's own numbers stay as they were.
- Hair in the head, letter before the bookcase: docs/DEPTH.md.
- Window froze to the original drawing after changing the anti-aliasing: the depth picture was made in the middle of a command list. Now made with the others.
- What still jumps between steps, found by drawing "0% of the way" and comparing with "100%" of the step before, all levels: flip-book pictures (flames, smoke), flickering light, colours that cycle, text being typed, counters, blinking after a hit.
- same_steps on Europe's level 2 can differ from step 0: the same run without any switch also comes out in two ways, by the moment the state is loaded. Repeat before looking for a fault. Level 0 there: only the refresh counter, once, from the test switch itself.
