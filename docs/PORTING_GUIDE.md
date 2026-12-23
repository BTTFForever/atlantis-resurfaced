# Porting a PlayStation game to PC: a guide

How *Atlantis: ReSurfaced* was made, written so that the same can be done with another PS1 game. It is for the person who directs the
work, and for the AI (or programmer) who does it: a new project can start by reading this file.

Everything here comes from one game. Where something is a guess for other games, it says so.

**Contents:** [Short version](#short-version) · [1. Which kind of port](#1-which-kind-of-port) · [2. Choosing a game](#2-choosing-a-game) ·
[3. Tools](#3-tools) · [4. Setting up](#4-setting-up-the-project) · [5. The steps](#5-the-steps-in-order) ·
[6. Proving it](#6-proving-that-it-is-right) · [7. Mistakes](#7-mistakes-we-made-and-the-rule-from-each) ·
[8. Working with AI](#8-working-with-ai-agents) · [9. What can be reused](#9-what-can-be-reused-from-this-project) ·
[10. PS1 facts](#10-ps1-facts-worth-knowing) · [11. First day](#11-the-first-day-a-checklist)

## Short version
1. **Get the game running on PC first**, with a static recompiler (psxrecomp). It turns the PS1 program into C and runs it on imitated console hardware.
2. **Replace the original piece by piece** with your own C++ while the game stays playable. The recompiled original stays beside it, as the reference.
3. **Prove every piece** against the original: same input, same result, for each function and then for each step of real play.
4. **When nothing of the original program runs any more, remove the recompiler.** What is left is an ordinary PC program that reads the player's disc.
5. **Add the PC features as soon as the piece they need is yours**: high resolution, widescreen, smooth motion, controllers, options in the game's own menus.

The rule for every piece is **trace, baseline, replace, prove**: see what the original does, record it, write the new version behind a switch, and
make it the default only when the comparison agrees.

## 1. Which kind of port
| Route | What you get | Work | What limits it |
|---|---|---|---|
| A. Recompiled only | The game runs as a PC program on imitated hardware. High resolution and more, from the recompiler's own features | Least | Tied to the recompiler, its launcher and its licence |
| B. Recompiled, with some native parts | As A, with your own renderer, sound or menus | Medium. **A good place to stop** | As A |
| C. **Fully native** (this project) | All of the game's code is C++ that you can change | Most | You need a way to prove hundreds of functions |

C goes through A and B, so nothing is wasted by deciding late. The largest visible gains (sharp picture, widescreen, smooth motion, quick loading)
came while this project was still at B.

*Not used here:* a "matching decompilation", which rebuilds the original program byte for byte. It is slower, and a PC port does not need it.

## 2. Choosing a game
What made this game suitable, and what to look for:

| Question | Here | Why it matters |
|---|---|---|
| Is the disc readable, and complete? | Two good images, compared sector by sector with a scratched one | A damaged disc looks like a bug in your code |
| How large is the program? | 1,741 functions, 646 KB, of which 478 functions (111 KB) are Sony's library | The library is replaced, not translated: more than a quarter of the functions, a sixth of the code |
| Does it load code from the disc in pieces (overlays)? | 19 blocks of code, not packed, all at one address, listed in one table | Packed or scattered blocks are more work to find |
| Which Sony library version? | 4.7, in the library's own version stamps | A known version lets you name library functions automatically |
| Is another region available? | Europe: 1,390 of 1,434 main-program functions identical | A second version costs little if it is planned in from the start |
| Is there a level select or cheat? | Yes | Tests need every level quickly. Worth days |
| How does it keep time? | A fixed step, 30 a second (Europe 25) | Good for smooth motion: draw between the steps, leave the game alone |

Ask early whether the game does something unusual: own assembly for the graphics chip, two-player split screen, streaming a world from disc, or
reading the finished picture back. Each needs a plan of its own.

**First check whether a port exists.** psxrecomp's page lists the games already running on it.

### Rules about ownership
- Players use **their own disc**. Nothing from it goes into the repository or the download: no art, sound, text, icons or decompiled output.
- Pictures and icons made from the game (even the program's icon) are made on the player's PC from their disc.
- Sony's development kit is not free to share either. Here a copy of library 4.7 was used on the author's PC, only to recognise and name library functions; it is not in the repository, and none of it is in the code.
  `ghidra_psx_ldr` (section 3) may do that job without one.
- This is not legal advice. The rules differ between countries.

### Licences: decide before the first line
| | Licence | What follows |
|---|---|---|
| psxrecomp | PolyForm Noncommercial, as of December 2026: check again | A release that contains any of it can't also contain GPL code |
| Your own code | GPL-3.0 here | Possible only because the recompiler had left the program before the release |
| Emulators | Usually GPL, or stricter (DuckStation) | Read their documentation and compare with them; don't copy code |

This project reused *designs* from its predecessor ([RC Revenge Pro: Re-Amped](https://github.com/BTTFForever/rc-revenge-pro-re-amped), a PS2 port) and wrote the
code new. Before release its source was compared with psxrecomp's, line by line.

## 3. Tools
### Used in this project
| Job | Tool | Notes |
|---|---|---|
| Run the original on PC | [psxrecomp](https://github.com/RetroPortingToolKit/psxrecomp) | Static recompiler with imitated hardware and a free BIOS (OpenBIOS). In beta and changing fast: keep to one version |
| Read the original's code | [Ghidra](https://github.com/NationalSecurityAgency/ghidra) (needs Java) | Run without its window. `tools/ghidra/ExportFunctions.java` writes one file per function, which is what an AI can search |
| Compiler and libraries | [MSYS2](https://www.msys2.org/), mingw64: gcc, cmake, ninja | One static `.exe`, no DLLs |
| Window, controllers, sound output | [SDL 3](https://github.com/libsdl-org/SDL) | Including the DualSense's light and triggers |
| Picture | Vulkan 1.3, `glslc` ([shaderc](https://github.com/google/shaderc)), Vulkan's validation layer | Shaders are compiled at build time |
| Disc images | liblzma, zlib, zstd | For `.chd`. `.cue`/`.bin` and `.iso` need nothing |
| Pictures and sound in tests | [ffmpeg](https://ffmpeg.org/) | Reference for movies and speech; also contact sheets. Never shipped |
| Scripts | Python 3, Git Bash | Only the standard library |
| Doing the work | Claude Code, with separate agents | See [section 8](#8-working-with-ai-agents) |
| Publishing | git, GitHub and `gh` | |

**The hardware's documentation is [psx-spx](https://psx-spx.consoledev.net/)**: graphics chip, maths unit, sound chip, disc and movie formats.

### Worth knowing, not used here
| Tool | For |
|---|---|
| [ghidra_psx_ldr](https://github.com/lab313ru/ghidra_psx_ldr) | Loads PS1 programs into Ghidra and names Sony's library functions. **Try this first**: we loaded the raw file by hand |
| [PCSX-Redux](https://github.com/pcsx-redux/pcsx-redux) | Emulator with a debugger: stop when an address is read or written |
| [DuckStation](https://github.com/stenzek/duckstation) | Accurate emulator: a second opinion on what the console shows |
| [spimdisasm](https://github.com/Decompollaborate/spimdisasm), [m2c](https://github.com/matt-kempster/m2c) | Another MIPS disassembler and decompiler, for functions that Ghidra shows badly |

### Tools you will write yourself
These paid for themselves many times over. Versions are in `tools/`; most have this game's addresses in them.

| Tool | What it does | When |
|---|---|---|
| Test driver (`gamerun.py`) | Starts the game hidden and silent, presses buttons from a script, takes pictures, saves and loads states, reads and writes memory | **First day** |
| State maker (`levels.sh`) | A saved state in every level | First day |
| Step comparison (`same.sh`) | Plays two versions with the same input and compares every step of the game | Before the first translated game logic |
| Function map (`funcmap.py`, `docs/functions.tsv`) | Every function: address in each region, size, part, what it does, how sure | First days |
| Region matcher (`match_regions.py`, `region_consts.py`) | Pairs the functions of two releases, and lists numbers that differ | With the second region |
| Jump finder (`jumps.sh`) | What still moves in steps when motion should be smooth | With smooth motion |
| New-player test (`release/fresh.py`) | Unpacks the release into an empty folder and starts it in every way a player can | Before each release |

## 4. Setting up the project
```
project/                    not in git: disc images, extracted files, Ghidra projects, decompiled output, test runs
  port/                     the repository
    src/native/             the game's own functions in C++, one source for all regions
    src/render/             the renderer; knows nothing of the game
    src/media/              movies, sound banks, music; knows nothing of the game
    src/shell/              the program around it: memory, disc, cards, window, crash reports
    tools/                  tests and scripts
    docs/                   one design document for each large part
    NOTES.md                facts that were found: addresses, formats, surprises, what was not tested
    PLAN.md                 stages, and what is done
```
- **Keep the decompiled output outside the repository**, not only in `.gitignore`.
- **If the repository will be public later, assume its history will be too.** Ours had to be started afresh with a clean first commit.
- Write addresses for all regions from the first native function: `at(USA, Europe)` picks one, and the same source is compiled once for each.
- Write down **what was not tested** as carefully as what was. It is the first thing the next session needs.

**Working rules** go into a file that the AI reads at every start (`CLAUDE.md`). These proved their worth:
- Nothing is published, and nothing major or visible to players is decided, without your word. Options and a recommendation come first.
- Tests never touch the real mouse, keyboard, window focus, controllers, settings or saves.
- One build at a time, and none while you are playing: a build replaces the program.
- Never stop a program that the AI didn't start.
- Results of agents are checked again before they are committed.

## 5. The steps, in order
The game stays playable after each one.

### Step 1. Know the disc
- List and extract the files; note the program's name, load address and start address (`tools/disc_list.py`).
- Compare all copies you have (`disc_compare.py`), and check the sectors' own checksums (`edc_check.py`).
- Find which file holds what: program, code blocks, level data, streamed sound and movies.

**Done when** you know a good image for each region, and what each file is.

### Step 2. Boot it with the recompiler
- Give psxrecomp the disc and a list of function starts. Start with every address the code calls; it finds more by itself.
- **Find the overlays.** Look in the main program for a table of sector numbers. All of a block's calls to its own functions must land on function starts: that gives
  its load address (this is what our script, `make_overlay_profile.py`, did). Compile them ahead too, or they run slowly or not at all.
- Build the test driver now, and make a saved state in every level.

**Done when** every level loads and answers the controller, without anyone touching the PC.

### Step 3. Make the map
- Export all functions from Ghidra, main program and every code block. Match Sony's library by its code.
- Sort the game's own functions into parts: system, files, pads, cards, movies, sound, drawing, world, animation, effects, HUD, menus, camera, collision, player, enemies, objects, levels, maths.
- Mark each part **rewrite** (it may differ: files, sound, drawing, menus) or **translate exactly** (it must not: collision, player, enemies, camera, maths).
- Look for cheats, debug switches and unused content while reading. Cheats are the test tools of the next weeks.

**Done when** there is one table with every function in it. All planning and all agent work start from it.

### Step 4. Foundations: controllers, cards, files, memory
Small, safe, and useful at once: quick loading, PC saves, any controller. It also tests the method for swapping a function. Read controllers directly and
write what the *game's actions* need ("jump"), not what a DualShock would send. That gives free binding later.

### Step 5. Your own renderer
This order gave a full picture on the first evening:
1. **Read the packets.** The game sends lists of finished 2D shapes to the graphics chip. Copy those lists at that point and draw them with Vulkan. No game code has to be understood yet.
2. **Exact corners.** The console rounds corners to whole pixels and forgets their distance; that is the famous wobble and the bent textures. Let the recompiler follow corners through memory (PGXP), or do 3.
3. **Native drawing, one path at a time**: level, models, sky and effects, text. Read the game's own model data and work corners out in decimals. Compare with the picture from step 1.
4. **Drop the packets.** Keep the game's drawing *order*, which it was designed around, in a list of your own.

Then come resolution, anti-aliasing, filters, widescreen, full detail in the distance and a depth buffer:

| Feature | What to know |
|---|---|
| Widescreen, taller pictures | Drawing wider is easy; the game *leaves out* what is outside 4:3. Widen its checks in the world, objects, sky and sprites. HUD items keep their shape and go to their corners |
| Full detail | Simplified versions can be in several places. Here: half-size textures, plain level meshes, simpler model parts, **and simpler animations with models of their own**. The last was found by a player |
| Depth buffer | Keep the game's order and let the buffer correct it. A buffer alone breaks shadows, marks on walls and see-through things |
| Pause screen and other uses of the finished picture | Find what copies the screen: it needs your own copy |

### Step 6. Movies, speech, music, effects
Cut at the *game's* functions ("play this movie", "start this clip"), not at the sound chip. PS1 movies, XA speech and Sony's sound banks and songs are standard formats:
check the decoders with ffmpeg and your music beside the recompiler's. Let the **game's clock** decide when a clip has ended, never the sound card, or cutscenes hang.

### Step 7. The game's logic
Translate exactly, in this order: maths, collision, camera, player, objects and enemies, animation, then world, HUD, menus and each level's own code.
- Maths first and bit for bit: everything else stands on it.
- Keep the console's memory layout (2 MB). The game's data files point into it, and it lets original and new code run side by side.
- Don't tidy up while translating. Keep odd behaviour and note it; improve it later, on purpose.
- Test with **every playable character** and later checkpoints, not only from the start of a level.

### Step 8. Smooth motion
The game keeps its steps; you draw pictures between them. For each corner, store where it was one step ago, and blend.
- Measure first how the game steps, and how far the camera and things move.
- Recognise jumps (camera cuts, things that appear, animations that start again) and don't blend them.
- **Smooth motion shows every rounding.** Things that looked still at 30 pictures tremble at 144. The camera, bones, objects *and the sky* need exact positions, for drawing only.

### Step 9. Options, in the game's own menus
Settings apply at once and are kept in one text file. Defaults keep the original's look where taste is concerned. A row appears only when it works.

### Step 10. Take the recompiler out
- Count what still runs of the original over all levels, the menus and a **fresh start**. Saved states bring old drivers with them and hide what is missing.
- Write the program around the game: memory, clock, disc, cards, window.
- Compare the new program with the recompiled one, step by step, in every level and menu. **Only then** delete the reference, and keep a copy of its last state.

### Step 11. Release
- One zip, no installer, licences included; a script that stops if a private path or anything of the game's is in it.
- Try the zip as a new player: empty folder, empty settings, each region, disc and image.
- A crash report file from the first version on, with the symbols kept for each release.
- Say plainly what has not been tested. Call it 0.1 until someone has finished the game.

## 6. Proving that it is right
This is what made the rest possible. Each layer found faults the others missed.

| Layer | How | What it finds |
|---|---|---|
| 1. Function against function | Run the original's code and yours on copies of the same memory, with very many inputs; compare results **and** all memory | Nearly all translation errors |
| 2. **Deliberate errors** | Put mistakes into your version and see whether layer 1 notices | Tests that test nothing |
| 3. Live comparison | In the running game, compare a sample of the real calls | Inputs nobody thought of |
| 4. Step comparison | Same state, same input: compare the player, the camera and everybody else at every step | Wrong connections between correct functions |
| 5. Pictures | Old and new side by side, enlarged | What numbers don't show |
| 6. **A person playing** | On a real screen with a real controller | Feel, trembling, flicker, missing vibration, all that "looks wrong" |

**How layer 1 is built.** Each agent wrote a test program of its own: a small interpreter for the PS1's processor and maths unit runs the original function from the game's own program, on memory taken from a
running level. Then the C++ version runs on the same memory, and every changed byte is compared, except the original's leftovers on its stack. It also counts which of the original's instructions were reached: code that was
never reached was never tested. *Next time, make one such program at the start and give it to every agent.*

**How layers 3 and 4 are built.** psxrecomp calls a hook before each recompiled function. Ours looks the address up in a table and runs the C++ version instead. A setting turns any part back to the original (`ATLANTIS_ORIGINAL=camera`),
and another runs both and compares (the first 300 calls of each function, then one in 64). For layer 4 two games start from the same state, one with the part switched back, and write down each step.

- **First compare the original with itself.** If two runs differ, fix that or know why. Here the truck level always varies a little by itself.
- Use the same dice, the same start and a clock that only the test moves.
- A comparison must say how much it compared. "No differences" from an empty log looks like success.
- Layers 1 to 5 all passed on things that a player noticed within minutes. Plan play tests; don't leave them to the end.

## 7. Mistakes we made, and the rule from each
| What happened | Rule |
|---|---|
| The table of replaced functions was full at 1,024 and the last 115 were left out. The tests "passed", comparing the original with itself | Stop with an error at every limit. Make tests report that the new code ran |
| Correct functions failed in the game: a memory copy ignored the console's fast memory | Function tests are not enough: compare real play as well |
| A loaded game mixed up two characters, because a function's result was not visible in the decompiled text | Check which results are used by the callers. Read the machine code when in doubt |
| Decompiled text left out writes behind a jump table | The same: the program's bytes are the truth |
| The character only ran and never walked. Saved states had brought the right controller mode along and hid it | Test from a fresh start too, and with input entering where a real controller does |
| Europe behaved differently in a few functions (screen height, one cancel button, moved variables) | Compare the constants of every translated function between regions |
| Picture comparisons were wrong for a while after widescreen came in: the console's picture was compared with ours, black bars included. Another black picture was only a test state saved while paused | Look at a test's picture before believing its number |
| One line of the picture stayed black; the repair then let a line of the level show in cutscenes | When you change an edge, check what *clears* it as well as what draws it |
| The sky and still objects trembled with smooth motion after everything else was exact | Make a list of everything that is drawn, and tick each one off |
| A propeller swept backwards: its animation starts again from an equal-looking position | Blend by what is seen, not only by the numbers |
| Full detail changed slightly where distant enemies throw from, since the game reads the hand's place from the drawn pose | Even "only graphics" changes get the step comparison |
| The icon was missing once, because another program held the new file and the script went on | Scripts check their result, try again, and fail loudly |
| Vibration was correct and nobody could feel it: the original's pulses are very weak | Right by the numbers is not the same as good. Offer the original and a better one |

## 8. Working with AI agents
**What it took here.** From the first boot (22 December 2026) to a program without the recompiler took about 27 hours by the clock, and version 0.2.0 followed the same evening. 35 agents
(all Claude Opus) used about 9 million tokens; the main session is not counted. `AGENT_USAGE.md` lists each one. This is a record of one game, not a promise for the next.

**What worked**
- **One agent, one part, files of its own.** "Collision: these 64 functions, this file." No two agents write to the same file.
- **Give each the function table, the notes, an example of a finished part, and the test it must pass.** Demand the comparison *and* deliberate errors.
- **Study first, build later.** For large parts (sound, menus, smooth motion) an agent first wrote a design document: how it works today with addresses, what is certain and what is a guess, options, recommendation.
- **Check again in the running game.** Several faults were found only when finished parts met.
- Give each parallel agent its own working copy (`git worktree`), and let builds take turns.
- Log every agent: task, size, result, and what you checked yourself.

**What the person does.** This can't be handed over: choosing what the port should feel like, playing, and saying what looks wrong. Short reports with a screenshot worked best. "The clouds in the
far distance wobble when the camera moves" was enough to find two separate faults.

**Decisions worth making early**
1. True to the console, or the PC version its makers might have made?
2. How far: A, B or C from section 1?
3. Which regions?
4. Which defaults: picture shape, smooth motion, clean or original sound?
5. A launcher, or does the game start as itself?
6. Name, licence, and whether it will be public.

## 9. What can be reused from this project
All of it is GPL-3.0, so a project that takes code from here must be GPL-3.0 too, and can't be released together with psxrecomp's parts (see section 2). How well it moves to another game **has not
been tried**. The judgement below comes from how much of this game is in each file.

| Part | Reuse | Why |
|---|---|---|
| `src/media/movie`, `src/media/synth` | Nearly as it is | Standard formats: PS1 movies, XA sound, Sony's sound banks and songs |
| `src/shell/cd`, `chd`, `disc` | Nearly as it is | Reading CDs (scratched ones too), `.chd`, `.cue`/`.bin`, `.iso` |
| `src/render/` | Good base | Draws PS1 packets and 3D faces; filters, anti-aliasing, blending, depth. Extend it if the game uses packets this one doesn't (texture windows, mask bits) |
| `src/native/live`, `sound`, `prompts`, `lists` | Good base | Presenting pictures, sound output, button names, drawing order. No game addresses |
| `src/shell/machine.h`, `vector`, `crash`, `control` | Good base | Console memory, maths unit, crash reports, the door for tests |
| `src/native/native.cpp`: `add`, `at`, `guest` | The idea and the core | How functions are registered by address and region |
| `src/native/controls`, `motion`, `wide`, `feedback`, `draw`, `pad`, `card`, `file` | Pattern | The method carries over, the addresses and structures don't |
| Everything else in `src/native/` | Example only | This game's own logic |
| `tools/` | Pattern, some directly | `disc_list.py`, `disc_compare.py`, `edc_check.py`, `ExportFunctions.java`, `sheet.sh`, `together.sh` need few changes or none |

**Not in the public repository:** everything that needed the recompiler, since it left with it. The author has it on their PC, and the next project should start from it:
- the private history, up to its tag `with-psxrecomp`: the hook table with live comparison (`src/native/native.cpp`), `make_overlay_profile.py`, `same_steps.sh`, `native_check.sh`, `still_original.py`;
- the agents' function test programs, in the `build/agent-...` folders. **Git ignores those folders: copy them somewhere safe before cleaning up.**

**Same developer or same library?** `tools/shared_code.py` compares another PS1 program with Atlantis (it reads this game's function table) and finds functions they share. Run it early: a game with the same engine would save a great deal.
(Eurocom's *Tarzan* turned out to share only library code with Atlantis.)

If the developer made a real PC version of a similar game, look at it. *Tarzan* for PC showed that its makers had kept the PS1's drawing order and only made corners and textures exact, which is the design chosen here.

## 10. PS1 facts worth knowing
| Fact | Meaning for a port |
|---|---|
| 2 MB memory, 1 KB fast memory ("scratchpad"), 1 MB video memory of 1024 x 512 | All small enough to keep as plain arrays |
| No depth buffer | Games sort whole shapes by distance, in "ordering tables" |
| The maths unit works with whole numbers | Corners land on whole pixels; angles have 4096 parts to a turn |
| Textures have no perspective correction | They bend when near. Games split large shapes to hide it, and you must follow that |
| No decimals in the processor | Positions are whole numbers with a fixed point (here 1,024 to a unit). Shifts and overflow must match exactly |
| 60 refreshes a second in the USA and Japan, 50 in Europe | Many games run slower in Europe and have more lines. Expect other numbers in timing and layout |
| Code blocks share one address | A function's address alone doesn't say what it is: also check which block is loaded |
| Disc sectors: 2,352 bytes raw, 2,048 of data | Speech and movies use the raw form, so a plain `.iso` lacks part of their sound |
| Memory card: 128 KB, in 8 KB blocks | Keep the format: saves can then be exchanged with the console game |

## 11. The first day: a checklist
- [ ] Good disc images, one for each region, checked
- [ ] Project folder as in section 4, rules file written, first commit
- [ ] Ghidra export of the main program
- [ ] psxrecomp builds the game and it reaches the main menu
- [ ] Overlays found and compiled
- [ ] Test driver: hidden, silent, scripted, with pictures
- [ ] Level select or cheat found; a saved state in every level
- [ ] Library version known; first function table
- [ ] The decisions of section 8 written down
- [ ] `NOTES.md` says what is known, what is guessed, what was not tested

**A first message for a new project** (fill in the brackets):

> We are making a native PC version of [game] for PS1. My disc images are in the project folder. Read PORTING_GUIDE.md first and follow its order. The goal is [true to the console / the PC version its makers
> might have made], and we aim for [A, B or C in section 1]. Start with the first-day checklist. Keep the game playable after every step, prove each replaced part against the original, never put anything from the disc in the
> repository, and ask me before decisions that players would notice. Tell me first what is on the disc, how large the program is, and what looks difficult about this game.
