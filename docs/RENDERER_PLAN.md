# Native Vulkan renderer: plan

> Written while the port still ran on psxrecomp, a recompiled copy of the original program. That is gone since 23 December 2026, and with it the switches back to the original
> (`ATLANTIS_ORIGINAL`, `_CHECK`, `_LISTS`, `_BOTH`, `_RENDERER`, F2) and the tools that recorded its pictures. They are still named here where they show how something was proven.

Decided by the user, 2026-12-22: the PC version draws with its own Vulkan renderer, as in RC Revenge Pro. This is stage C of PLAN.md.
The design follows RC Revenge Pro's; the code is written new (its code is GPL-3.0, see NOTES.md, Licences).

## Not the same as the engine's "Vulkan" setting
psxrecomp has an experimental Vulkan mode. It copies the PS1's graphics chip on the graphics card: 1 MB video memory, 15-bit colour,
whole-pixel corners. It draws this game correctly (Ice, Outer and Inner Atlantis looked at, a steady 60 pictures a second), so it is a
useful second reference. It isn't the goal: ours draws the game's scene, not the chip's memory.

## How a picture is made today
1. Game code projects models with the PS1's maths unit and writes drawing packets into lists sorted by depth ("ordering tables").
2. Each **view** has two lists: view_create 0x80050C34, view_select 0x80050D80. The world's view is 0x8008A2A4, the screens' view 0x8008A2F4.
3. flip_screen 0x80069604 sends every view's lists to the graphics chip. Everything the player sees, movies apart, passes through here.
4. Textures arrive through geo_download_gfx 0x80042EA4 and are given places in video memory by 0x8006A4BC and 0x8006A840.

## The way: packets first, then real 3D
**Step 1, the reader.** Game code stays as it is. At flip_screen our reader walks the views' lists, records the frame and Vulkan draws it.
No game function has to be rewritten to get the first full picture.

**Step 2, notes beside the packets.** While the game draws, native hooks record what a packet can't say: which object and model, its position
in 3D before projection, the camera, and whether it is world, HUD or overlay. Packets without notes still draw as in step 1.

**Step 3, path by path.** Models, sections, sky, water, particles, shadows and HUD move to native calls with real 3D data, each compared with
the reader's picture before it becomes the default. When none is left, the packet lists and the reader go.

| Problem on the PS1 | Solved in |
|---|---|
| Shaking corners (whole pixels) and swimming textures (no depth) | 2 |
| Surfaces drawn in the wrong order (sorted by list, no depth buffer) | 3 |
| Low resolution, dither pattern | 1 |
| Pop-in and fixed 4:3 view (the game cuts by the old screen edge) | 3, widescreen from 2 |
| 30 pictures a second (0x80069104 waits two refreshes) | 2: blend object and camera positions between game steps |

## Parts
- **Device layer**: small, Vulkan 1.3 only: window, pictures, buffers, pipelines, timing. Shaders are compiled at build time.
- **Frame record**: plain data (views, batches, textures, notes). It can be saved to a file and drawn again without the game, so
  pictures can be compared in tests.
- **Texture store**: keyed by the game's texture ids, filled by hooks on upload and free. It keeps colours at full depth and leaves room for
  replacement textures. Video-memory copies (animated textures, 0x8004399C) become commands on it.
- **Presenter**: any resolution, 4:3 or widescreen, HUD placed separately, sync on or off. Its own thread, so a slow picture never slows the game.

## Order, and when each is done
| Step | Done when |
|---|---|
| C1 Device layer and window beside the current one | Clear screen and text on this PC; validation layer silent |
| C2 Frame record and reader | All packet types this game uses are listed from recorded frames of all 14 levels and the menus |
| C3 Vulkan picture from the record | Pictures at PS1 resolution match the reference on all levels, menus, fades, pause and loading screens, both regions |
| C4 High resolution, widescreen, sync | Same scenes at 1080p and 4K, 4:3 and 16:9 |
| C5 (3D positions done) Notes: object, 3D position, camera, layer | Corners steady and textures straight on models and sections |
| C6 (done 2026-12-22) Vulkan is the default | User has looked at it; OpenGL (emulated) stays in the menu as the fallback |
| C7 Paths to native calls, one at a time | Reader is no longer called, then removed with the emulated graphics chip (stage H) |

Movies stay on the current path until stage E; the presenter shows their pictures. Stage B (maths) is needed for C7, not for C1 to C6.

## Rules
- The original drawing stays selectable until C6 is accepted, and as a test reference until H.
- Comparisons use the same saved state and input, and allow for the original's own differences between two runs.
- Needed from the player: a graphics card with Vulkan 1.3. No driver settings to change. If Vulkan can't start, the game uses OpenGL and says so.

## Status (2026-12-22)
C1, C2 and C3 are done and the high-resolution part of C4 works. Widescreen, vsync choice and texture filtering are not started.

**Code.** `src/native/draw.cpp` watches eight functions of Sony's graphics library and passes on what they are given (`src/render/record.h`).
`src/render/reader.cpp` turns that into triangles; `vulkan.cpp` draws them; `src/native/live.cpp` shows the picture on a panel over the game's
window, from its own thread. `atlantis_replay` (`cmake -S src/render -B build/render -G Ninja`) draws recordings without the game.

**What the game uses** (`tools/survey.py`, 156 recordings, 474 pictures a region): triangles, quads, lines and rectangles; 4, 8 and 15-bit textures; all four
blend modes; no texture windows, no mask bits, nothing unknown. So two pipelines draw everything: one for solid, half, additive and quarter, one
for subtractive. About 1,000 triangles a picture.

**Findings**
- Scrolling textures are shifted through the screen's top left corner, which the game mends afterwards from the next part of the picture. Ours keeps
  that in the texture store only, so the picture is never touched.
- The only place that reads the finished picture is the pause screen: it takes a copy with StoreImage, in 256 colours, and sends it back in strips.
  It therefore still looks like 512x240 behind the menu, and still depends on the original drawing. Later: use our own last picture.
- The store is the 1 MB of video memory for now, not yet keyed by the game's texture ids as planned above. That comes with C5.

**Compared at 1x with the software renderer, pixels off by more than 20 of 255:** most scenes under 2.5%, worst Europe picture 9.3% (Leviathan).
Looked at the largest: smoother colour in transparent layers, where the PS1 rounds to 15 bits at each layer, and texture pixels rounding the other
way. No missing or misplaced shapes in the ones looked at. Vulkan's validation (with synchronisation checks) reports nothing over all 156.

**Limits**
- The original drawing still runs underneath, so nothing is saved yet in work, and the engine's own menu and messages are hidden behind the panel (F2).
- With the validation layer loaded in the game itself (ATLANTIS_VALIDATE=1) the game hangs when closing, in the engine's diagnostics thread. Use
  `atlantis_replay -v` instead. Normal runs close properly.
- Tests run in a hidden window: resizing, F2, full screen and mixed-refresh monitors have not been tried by eye.

## Steady corners and straight textures (C5, first part)
The game copies every projected corner straight from the maths unit into its packets. The engine can follow such copies (a technique emulators
call PGXP), so with each drawing list we also pass on where its corners were before rounding: position and distance. Vulkan does the rest.

What usually spoils this are polygons with some exact and some rounded corners: they leave gaps. Because this is one known game, each cause could
be found and removed:

| Cause | Answer |
|---|---|
| `draw_subdivided_poly` (0x800468D8) splits near polygons and makes new corners by averaging on the processor | After it has run, `subdivide()` in `src/native/draw.cpp` finds each new corner halfway along its edge in 3D, by its texture coordinates |
| Faces nearly edge-on are left out after rounding; with exact corners a thin gap shows | The facing test uses exact corners too. This changes the game's drawing lists slightly, not its logic |

The emulated graphics chip still gets whole-pixel corners, so F2 and the reference pictures stay as on the console.

**Not solved by this:** surfaces are still drawn in the order of the game's lists, without a depth buffer; 2D sprites in the world still sit
on whole pixels; the game still cuts what lies outside 4:3.

## Do all functions have to be native first?
No. Direct drawing needs only the drawing half: about 20 functions that turn models, level sections, sky, water, effects and HUD into packets
(C7), plus stage B's maths. Game logic, sound and files don't matter for it. Each routine is replaced alone, with these exact pictures as the
reference. Order by gain: level sections (0x80044C74 and below), models (0x8004BFBC and below), sky, effects, then HUD and text.

## Native drawing (C7), stage by stage
**How it works.** A native drawing routine reads the game's own model data and works out each corner in floating point: no rounding, no limits near
the camera. It gives whole faces (`rec::Face`) to our renderer. So that a face keeps its place among everything still drawn the old way, one
empty word goes into the game's depth list for each face (`place_face`, `src/native/draw.cpp`). The original routine still runs afterwards and
its packets are left out of our picture. It is needed only for F2, the pause screen (which copies the original picture) and tests.

**How it is checked.** Recordings hold both versions of the same picture. `atlantis_replay -n -s 4` draws both, at four times the console's
resolution, and counts pixels that differ; `tools/pairs.sh` shows where.

| Stage | Replaces | Switch | Result |
|---|---|---|---|
| Level (`src/native/level.cpp`) | `draw_near_mesh`, `draw_subdivided_poly`, `draw_poly_layers`, `draw_far_mesh` | `ATLANTIS_ORIGINAL=level` | 12 USA and 7 Europe levels recorded: under 0.1% of pixels differ in nearly all, worst picture 0.57% |
| Models (`src/native/models.cpp`) | `mesh_draw_strips`, `mesh_draw_strips_skinned`, `mesh_draw_sprites` (all but its upright squares) | `ATLANTIS_ORIGINAL=models` | 6 USA levels, 7 Europe: worst picture as before (0.57%, level geometry). At most 183 of 650,000 triangles in view are drawn by only one version; those looked at are slivers a pixel or so thick |
| Sky and effects (`src/native/effects.cpp`) | `sky_draw_strips`, `sky_draw_mesh`, `draw_trail`, `sprites_draw_all`, `weather_draw` | `ATLANTIS_ORIGINAL=effects` | All 14 USA levels, 10 Europe. Trails, sprites and weather make the same number of packets and leave the game in the same state; pictures under 0.6% except close fire (up to 2.5%): its edges are no longer rounded to whole pixels |
| Text and 2D (`src/native/text.cpp`) | `text_draw_core`, `draw_sprite_2d`, `message_box_draw`, `view_draw_fade`, `add_clip_window` | `ATLANTIS_ORIGINAL=text` | Memory identical to the original in both regions (`ATLANTIS_CHECK=1`, about 12,700 USA calls; the only two mismatches were interrupt data). Resized pictures get exact edges |

**Level, findings**
- The largest differences are improvements: right at the screen's edge the original leaves out parts of beams and floors that are close to the camera.
- Polygons near the camera are still cut in four or sixteen, as in the original, only because each part has its own place in the depth list. A depth
  buffer makes that unnecessary, once everything in the world is native.
- Fog is still sixteen steps of palette per polygon, and distant textures still use the half-size copy. Both can be improved later.
- Speed, level 7 flat out: 87 refreshes a second with the original running along, 103 without it (`ATLANTIS_LEVEL_ONLY=1`, which breaks F2 and the pause screen).

**Models, findings**
- These routines replace the originals completely. The game keeps a model's triangles as ready-made packets, so the native code fills in whole-pixel
  corners for the original picture and gives the exact ones to our renderer (`place_corners`). Colours and texture are read from the packet when the
  list is drawn, because the game changes some afterwards (shiny surfaces).
- While recording, the original also runs and both depth lists are compared. Up to 11% of the triangles on Europe's level 2 are ordered differently:
  nearly all off the screen or behind the camera, where the console's limits spoil the numbers.
- Speed, level 7 flat out: 91 refreshes a second, 109 without the original level drawing.

**Sky and effects, findings**
- Europe's sprite routine allows 16 more lines at the bottom of the screen, and one variable (the sky's place in the depth list) had moved differently.
  `tools/region_consts.py` lists such differences for any routine: run it for everything made native.
- Lines (rain, snow) are now faces with two corners: one console pixel thick, but placed exactly.
- Weather appears only in level 4 of the recorded scenes. Weather of the kinds tied to an area or a section was not checked by hand.

**Text and 2D, findings**
- Europe's fade covers 256 lines, USA's 240.
- Letters at their normal size stay on whole console pixels, so text looks as before. A sharper font would be a separate, player-facing choice.
- Speed, level 7 flat out, everything above native: USA 92 refreshes a second (112 without the original level drawing), Europe 83. The game's other code,
  corner tracking and the emulated graphics chip take the rest.

**Corner tracking is off (2026-12-22).** With all of the above native, no triangle the game draws needs its corners followed from the emulated maths unit any
more: 0 on all 14 levels, menus and movies in both regions (`ATLANTIS_CORNERS=follow tools/live.sh`). The few hundred still counted as flat come from
the one picture stored in a test's save state. Tracking is still switched on for recordings and when `ATLANTIS_ORIGINAL` is set.

| Level 7 flat out, refreshes a second (needs 60 / 50) | USA | Europe |
|---|---|---|
| Before native drawing | 87 | 78 |
| All drawing native, corners still followed | 92 | 83 |
| Corner tracking off (now) | 127 | 118 |
| Original level drawing off too (test only) | 150 | not measured |

`tools/live.sh` used to switch recording on, so its earlier runs tested the recording path. It now runs exactly what players get (`ATLANTIS_LOOK`).

### The last part of C7: no PS1 packets (started 2026-12-23)
The console sorted its drawing with "ordering tables": thousands of places in its memory, each the start of a chain of packets. The port keeps that order
(the game was designed around it) but not the packets.
- `src/native/lists.h`: for every place of a table, what was put there: a finished shape, a triangle of a model (its colours and texture are read when it is
  drawn, since the game may still change them), or a command that is no shape (clip window, texture move, drawing offset).
- `put`, `put_mesh` and `put_face` in `draw.h` are the only ways in. All native drawing uses them.
- **Done on 2026-12-23.** The last producers (texture moves, the settings at the start of a list, the menus' background squares, HUD, shadows, sky, level) are
  ours, and our lists are the default: `DrawOTag` is not called and no drawing packet is made. The emulated graphics chip still gets uploads of textures and
  movies, moves and clears, because saved states and a start without Vulkan need its memory; it goes with stage H.
- The console's lists come back by themselves when Vulkan can't start, with `ATLANTIS_RENDERER=original`, and in the tests `ATLANTIS_CHECK`,
  `ATLANTIS_ORIGINAL`, `ATLANTIS_BOTH` and `ATLANTIS_LISTS=console`. `ATLANTIS_LISTS=check` makes both and compares order, shapes and pinning.
- Check, before the switch: menu, pause and levels 1, 2, 4, 7, 11, 13 (USA), about 1.65 million entries, all the same, in the same order, nothing missing. Some
  of these at 16:9 and four levels in the Europe version were checked earlier, before the last parts came in.
- Speed, level 7 flat out: 162 refreshes a second, 136 with the console's lists.

### Decided by the user (2026-12-22, evening)
The four open choices are answered: yes to all. RC Revenge Pro is the model for the options: its `docs/DISPLAY.md` has the settings, names and
behaviour. Its design is reused, not its code (NOTES.md, Licences).

1. **Everything is drawn by our renderer, the pause screen included.** Its background comes from our own last picture, so the original level drawing
   no longer has to run (127 to about 150). F2 becomes test-only.
   **Done 22 December 2026** (`src/native/pause.cpp`): the record has Keep, Copy and Kept steps for it. Compared from the moment of pausing, 24 pictures each on two
   levels per region: same picture, ours sharp and at most a few shades brighter (the console rounds down to 32 shades). All levels, menus and movies run in both
   regions without the original level drawing. `ATLANTIS_BOTH=1` brings it and F2 back for tests. With a screensaver taking part of the PC: 105 with it, 125 without.
   Note: loaded into the game, Vulkan's validation layer still hangs the closing; `atlantis_replay -v` is silent.
2. **Widescreen and ultrawide, everything RC Revenge Pro's renderer can do.**

| Setting | Choices, as in RC Revenge Pro | Notes for Atlantis |
|---|---|---|
| Aspect ratio | 4:3, 16:9, 16:10, 21:9, Auto | Wider view, nothing stretched. Auto follows the window live while it is resized (the monitor in full screen), from 4:3 to 32:9, black bars beyond. The game's culling must be widened to match |
| HUD and menus | Corrected, Stretched | HUD pinned to the corners, menus kept in shape; movies stay 4:3 |
| HUD scale, Menu scale | 1.0x to 0.5x | |
| Resolution | that of the window or monitor | Recomputed when the window, monitor or aspect changes |
| Anti-aliasing | Off, FXAA, 2x, 4x | Steps down by itself on a graphics card that can't keep up; the setting is kept |
| Screen mode, V-Sync, Variable refresh | as there | |
| Frame rate | Original, 60 to 240, Screen | Built 22 December 2026, Screen by default: SMOOTH_MOTION.md |

   **Built 22 December 2026** (`src/native/wide.cpp`, record step Side): 4:3, 16:9, 16:10, 21:9 and Auto, from the `aspect` line in `settings.ini`
   (`%APPDATA%\Atlantis`) until there is a menu for it. The game's visibility rectangle is made wider, so sections, objects, sky and sprites at the sides are drawn;
   `project_portal` and `sky_add_window` are native (ATLANTIS_CHECK: no difference in either region). HUD items keep their shape and stay in their own corner; the row of
   letters and the pause menu stay in the middle; menus and movies are 4:3. Looked at: 16:9 (3 levels, menus), 21:9 (6 levels), 32:9 (4 Europe levels), one
   place each. Not tried: a window resized by hand, full screen, the backpack, whole levels. Side effect: things at the sides now count as in view for the game too.
   Frame rate and smooth motion: SMOOTH_MOTION.md.

   **Higher than 4:3, built 23 December 2026**: the same upwards and downwards (`above`, in lines; Side carries it). The width stays that of 4:3, so the zoom does too. In the
   screen picture each of the two buffers gets `above` lines before its first and after its last one (`Size.top`, `Size.half`); a clip window that covers a whole buffer
   reaches over them. Sky windows, which may start there, have their own form of the clip packets (record.h). Checked: the same places with all culling switched off (12 USA and 5 Europe
   levels, 9:16) show nothing more; play is the same as before; pause, backpack, fades, a cutscene, a shape changed while paused. The levels do end somewhere: the view can go past
   what the game's camera was meant to show, such as the open top of a room. The game's own window stopped one line above the last; that black line is gone in every shape.
   What empties the picture stopped there too, so it goes a line further as well: a cutscene's lower bar had kept a line of the level.
   On a step where the game changes its mode (pause, backpack, a level begins) it draws nothing and the last picture stays: `nothing_new` keeps that picture's shape too, or it
   showed for one step as 4:3 with black round it.

   **Screen settings, built 22 December 2026** (lines in `settings.ini`, until there are menus for them):
   | Line | Values | Default |
   |---|---|---|
   | `screen` | window, fullscreen | window |
   | `window` | its size, such as 1280x720 | the height the engine gives it, in the picture's shape; the size the player leaves it at is kept |
   | `vsync` | on, off, adaptive | on |
   | `variable_refresh` | on, off | off |
   | `frame_rate` | original, screen, or pictures a second | screen |
   | `antialias` | off, fxaa, 2x, 4x | 4x (decided by the user) |
   | `hud_scale`, `menu_scale` | 1.0 to 0.5 | 1.0 |
   | `hud` | corrected, stretched | corrected |

   Fullscreen (F11, Alt+Enter, remembered) is a window without border exactly as large as the screen. The engine's own makes the window one row taller, which
   keeps Windows from showing pictures directly; ours takes the keys before the engine sees them. The engine's hidden picture no longer goes to the window
   (`__wrap_SDL_GL_SwapWindow`), except in tests with both. V-Sync on waits for the screen (FIFO); off shows at once; adaptive waits unless the picture is late.
   With variable refresh, off and adaptive show at once. *Not checked:* a visible fullscreen window, a variable refresh screen: tests may only use hidden windows.

   Sizes and Stretched work on layers: `hud_draw`, `pause_menu_update` and `message_draw` mark what they draw (packet 0xe8, `rec::Pin`), and the reader moves it.
   HUD items shrink toward their corner, the pause menu toward the middle and its button names toward the bottom, message boxes toward their own
   edge nearest the top or bottom, so they stay clear of a cutscene's black bars. Every test run clean: USA 16:9 stretched, Europe 21:9 fullscreen, both at 0.7.
   In the front end only the main menu's writing follows the menu size; the blackboard pages keep theirs, since the board is part of the room model.

   **Resolution and anti-aliasing, built 22 December 2026** (`src/render/vulkan.cpp`, `screen.frag`; `antialias` = off, fxaa, 2x, 4x in `settings.ini`). The picture is
   drawn at the window's exact size: pixels per console unit are a number for each axis, not whole, and the second screen buffer starts on a whole pixel, so the
   two never differ by part of a pixel. 2x and 4x draw that many times the pixels (1.41 and 2 per axis) and average them, as RC Revenge Pro does. MSAA would leave
   shimmering textures and the edges of cut-out leaves as they are. FXAA works on the finished picture, letters included. A new window size is
   taken over once it has stayed the same for three pictures; what is on the screen is carried over, also while paused (a window made wider then has
   black sides until the game goes on: the frozen picture has nothing there).
   *Slow graphics cards:* when the card is busy more than 90% of the time for two rounds of 60 pictures, the drawing steps down: 4x, 2x, FXAA, off, then 3/4 and 1/2 of
   the size. Under 20% for five rounds, one step up. The setting is never written. Only tried by multiplying the measured time (`ATLANTIS_SLOWER`), not on a slow card.
   Checked: with it off, 198 pictures byte for byte as before (`-s 1 -i`). `atlantis_replay -r 1920x1080 -a 0..3` draws a recording with any choice.
   All 16 test runs clean in both regions (USA 4x, Europe FXAA, 16:9). Level 7 for a 2560x1440 window, RTX 2070 SUPER: 124 refreshes a second off, 123 with 4x
   (2.5 ms of the card for a picture). Europe's test saves for levels 3, 4 and 9 were made while paused, so that pause screen is black behind; a pause in play is right.
   *Known, older than this:* with `ATLANTIS_VALIDATE=1` the game does not quit by itself (the checking layer hangs at the end); without it, it does.

3. **Smooth fog, full-size distant textures and full-detail models (no LOD).** On by default, with a switch in the options. The user expects little or no
   cost: measure it with `tools/speed.sh`. To find out first: whether the game has separate low-detail models, or only the half-size textures and
   `draw_far_mesh`.
   **Built 22 December 2026** (`src/native/level.cpp`; `distance = original` in `settings.ini` goes back). What the console did: half-size textures beyond
   0x480 units, simpler model parts (part record +0x18, +0x1a), and level sections fading into a plain-coloured mesh; that fade is the "fog". Now sections stay
   textured to the end of the view, and the fog is mixed for every pixel: it starts where the console's did and is complete at the end of the view, so the haze
   of the ice, temple and flight levels stays. Pieces with only a plain version are still drawn. All 16 test runs clean in both regions; level 7 at 16:9:
   123 refreshes a second with it, 123 to 124 without. Looked at: one place in each USA level, not Europe's pictures. Tests that also want the
   original picture (ATLANTIS_BOTH, recording) use the console's distances.
   *Asked by the user:* the speckles in smoke and fire are in the game's own textures (one speckle is one texture pixel); our renderer adds no dithering.
   Smooth filtering for effects, apart from the world's, is the candidate answer: show comparison pictures.
4. **Texture filtering, options as in RC Revenge Pro; off by default.** World: Original, Nearest, Anisotropic 2x to 16x. Text and HUD: Original, Sharp, Nearest.
   "Off" is this game's own sharp look. The PS1 has no smoothing, so Original and Nearest would look the same here: offer one of them, and add a plain
   smooth (bilinear) choice, which RC Revenge Pro gets from its "Original".

   **Built 22 December 2026** (`src/render/scene.frag`; lines in `settings.ini`): `texture_filter` original, smooth, aniso2, aniso4, aniso8, aniso16;
   `effect_filter` original, smooth; `hud_filter` original, sharp, smooth. Smoothing never leaves the polygon's own part of its
   texture, so neighbours in the sheet don't bleed in; near polygons drawn in parts share one such area, so the parts meet. Effects blend two texels wide,
   which removes the speckles drawn into smoke and fire. The video image itself (movies) is not filtered yet. All 16 test runs clean in both regions with the
   strongest settings; level 7 at 16:9, RTX 2070 SUPER, 5 times the console's resolution: 122 refreshes a second against 123 to 124.
   **Decided by the user:** effects are smooth by default; world, text and HUD stay original.

   For tests: `atlantis_replay -f W,E,H` draws one recording with any filters. Comparing with the console's picture (`-s 1 -i`) had been wrong since widescreen
   (black bars at the sides); mended. In recordings the console's picture shows additive effects twice, the original's and ours: record with
   `ATLANTIS_ORIGINAL=effects` to compare those (level 6: 26% of the pixels off becomes 5%, edges and rounding).

**Colour (asked by the user):** there is no more in the files. Textures are 16 colours (4 bit) from a palette of 32,768 (15 bit); GFXFILE.BIN only compresses them
   without loss (`edl_unpack`), and in five levels every palette texture drawn was 4 bit, on average 10 colours used. The shading painted on the polygons is full 24-bit
   colour: the console cut it to 15 bit, ours does not. The intro movie is decoded in 24 bit already. What can be made up in between: smooth filters (built), and later
   finer steps in the blending of many see-through layers, removal of colour bands, or a replacement texture pack.

**Default aspect ratio:** 4:3 (confirmed by the user the same evening).

**Order (confirmed):** pause screen (1), then aspect ratio with culling and HUD (2), then distance (3), filters (4), then anti-aliasing and the rest of 2.
