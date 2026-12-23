# Smooth motion: 60 to 240 pictures a second from a game of 30 steps

> Written while the port still ran on psxrecomp, a recompiled copy of the original program. That is gone since 23 December 2026, and with it the switches back to the original
> (`ATLANTIS_ORIGINAL`, `_CHECK`, `_LISTS`, `_BOTH`, `_RENDERER`, F2) and the tools that recorded its pictures. They are still named here where they show how something was proven.

Study and first version, 22 December 2026. "As built" says what exists; the rest is the study it was built from.
Addresses are USA / Europe. **[C]** certain: read in the code of the game or measured. **[L]** likely. **[G]** guess, to be tested.

## As built
Setting `frame_rate`: `screen` (default, chosen by the user 23 December 2026), `original` (one picture a step), or a number. In the menu: Options, Display, Frame Rate.

**Measured first** (all levels, both regions, running, turning and jumping): every step took exactly two refreshes, one step a picture. Catch-up never happened.
Camera on foot: up to 60 units and 5 degrees a step; truck 240 units; glider 144 units and 22 degrees.

| Part | Where |
|---|---|
| Camera history, cuts, history of every mesh, sprites, exact places | `src/native/motion.cpp` |
| Second place of each corner: record `Was` after `Faces`; `Step` when all lists of a picture are sent | `src/native/draw.cpp`, `src/render/record.h` |
| Blending; drawing the lists again without moving textures | `src/render/reader.cpp` |
| Clock | `src/render/pace.h` |
| Holding a picture's lists and drawing them several times | `Smooth` in `src/native/live.cpp` |

- **A mesh is known by** its owner (body address), its own address and how often it came up in this picture. No entity numbers were needed: a jump test catches reused addresses.
- **Cut:** more than 3 times the last step's way + 150 units, or 3 times its turn + 8 degrees, or no picture of the world just before. Objects: 3 times + 250 units.
- **No history:** taken as standing still in the world. Trails flow: each piece starts where the one behind it is.
- **In-between pictures come first, the exact one last.** The game moves its textures at the end of its lists, so all pictures of a step use the same ones.
- **Exact places.** The game draws with camera and objects rounded to whole units, which trembles visibly once motion is smooth. With smooth motion on, sections, characters,
  shadows, sprites, trails and weather use the game's own finer numbers. Objects that stand still in a level have an exact place too (`motion_fine_still`), unless they always face the camera or are made of several animated parts.
- **Clock:** the game should be 0.12 of a step ahead. Too late: 15% of the error is taken back a step; too early: 5%. It never passes the game's last step.

**Tests.** `atlantis_replay -t T`; `ATLANTIS_BLEND=T` in the game; `ATLANTIS_PACE_LOG`, `ATLANTIS_MOTION_LOG`. The start of a step against the end of the one before, eight levels,
running, turning, jumping: 0 to 0.2% of the pixels differ, where a whole step changes up to 17%. More only where the game itself changes at once: explosions (level 6, up to 28%), a blinking
character, trails, text. All levels in both regions: no unknown packets, no Vulkan problems.

**Also smooth since 0.2.0** (`t` = 1, the last picture of a step, is still exactly the game's own):

| What | How |
|---|---|
| Colours, light and fog of scenery and models | Remembered by mesh and corner (triangle for models). A change of up to 96 of 255 in a channel glides, more is a switch and jumps |
| Sprites: size, turn, colour; trails: colour | Remembered by address. A piece of a trail with more life left than before is a new one in old memory |
| Fades to and from black, flashes | The box over the picture goes from its last darkness to the new one |
| 2D pictures and texts: HUD rows, icons, menus, message boxes | See the rule below |
| Models in menus, the backpack ring, the shaking doors | As in the world, but by how far they move on the screen (48 of 512 units when new, 200 for the ring) |
| Pause menu over its kept picture | The kept picture is drawn again under each picture between two steps |
| Reflections on crystals and hearts | Their texture slides over them as they turn: `u`, `v` of a step ago in `Place`, only for meshes the game treats as mirrors |
| Copies of one mesh (ice splinters) | Known by order; when one of them ends, the rest are found again as the nearest of those still to come |
| Faces that turn away, or pass the camera, during a step | Sent with `Gone`: drawn only before the end of the step. `OneSided` where the side changes: the reader sees when it turns |
| Steps in which the game loads a texture | Were shown without blending; now the loading only breaks a picture it falls into |

**The rule for 2D.** An item is one call of the game: a text (its letters, font and view) or a picture (its file and number); a shape drawn by itself counts by its texture and layer. The same item twice
in a picture: by order. It starts from its earlier place only if it was drawn in the picture just before, and moved at most 6 units, or on in the same direction at most 3 times the last move + 6, or at most 24
when it had been there for one picture only (the start of a slide). `Gliding` in the code marks what always slides: HUD rows, the item menu, the backpack ring, the crosshair, the doors of the menu (48 units). Every letter must move
along with the whole, within 8 units. Everything else jumps, so nothing new slides in from another thing's place.

**The rings behind the main menu's book** are two copies of one model that come nearer and start again. The restart was once blended, so the rings shrank for a moment: a model on the page that comes
much nearer or goes much further in one step, or a little and turns far, is now taken for another one (`stays_near` in motion.cpp).

**Meant to jump, left alone:** flip-book pictures, the radio's static, typed text, counters, the white flash and blinking after a hit, explosions that end at once, page and selection changes, camera cuts.

**Finding what still jumps:** `tools/jumps.sh OUT WHAT...` plays levels and menu screens and compares the start of each step with the end of the one before (`ATLANTIS_STEP_CHECK=DIR`, `src/render/check.h`). It
prints a table and keeps the worst steps as pictures: end before, start, end.

With `ATLANTIS_CHECK_BETWEEN=1` the kept pictures show the end before, 25, 50, 75% and the end; `ATLANTIS_CHECK_FROM=S`, `ATLANTIS_CHECK_KEEP=N` choose them.

**Not done:** a third place for fast spinners (step 11), movies. Things that turn 60 to 80 degrees a step exist in most levels, 120 in level 6 (the last two columns of `ATLANTIS_MOTION_LOG`: most degrees, mesh):
their corners go straight, so they are a little smaller half way. Shiny surfaces shaded by palette still change in 16 steps.

## Short answer
- The game does all its moving first and all its drawing after, once per step. Movement is fixed per step, not scaled by time.
- **Recommended (design C):** when native code works out a corner, it also works out where that corner was one drawn step ago, and stores both.
  Our renderer then draws the same faces several times, each time a bit further along from "before" to "now".
- No game logic has to be native first, and the renderer has to match nothing. Identities are needed only in our drawing hooks.
- **No extra delay is needed.** Our renderer shows each picture a whole step (33 ms) after it receives it. The blending fits in that wait.

## 1. The frame loop
| What | Address | Size |
|---|---|---:|
| `main_loop`: flip, services, run mode, fades, timing, for ever | 80068D50 / 80069028 | 396 |
| `flip_screen`: shows the finished buffer, sends the new lists | 80069604 / 80069900 | 292 |
| `frame_services`: counters, sound, rumble, pad | 80068EDC / 800691D8 | 240 |
| `run_mode`: update, then draw | 80068FCC / 800692C8 | 312 |
| `mode_update_dispatch`, `mode_draw_dispatch` | 80039AF4 / 80039D34, 80039A34 / 80039C74 | 228, 192 |
| `level_update_frame`: camera, world, trails, message, HUD values | 80041BA0 / 80041D60 | 508 |
| `level_draw_frame`: draws the level | 80041A44 / 80041C04 | 348 |
| `frame_timing`: waits | 80069104 / 80069400 | 500 |

**Order in a step [C].** Flip; services; update; draw; fades; wait. The level's update runs pad (only in a demo; otherwise in the services),
pause and backpack check, `update_world` 8003E45C / 8003E6A4, `camera_update` 8005538C / 80055584, `camera_water_check`, `update_trails`
80060AD0 / 80060D80, message, `hud_update` 8005A7FC / 8005AAAC. The world moves before the camera, so the camera sees this step's player.
The level's draw runs moving textures, light expiry, view matrices, water order, visible sections, ambience, world (sections, static objects, sky,
weather), trails, sprites, shadows, objects, HUD, message.

**Step rate [C].** `frame_timing` calls Sony's VSync(2): at least two screen refreshes a step, so at most 30 a second (USA) or 25 (Europe).
- **Catch-up [C].** If a level step already took two refreshes or more, the game shows the picture, runs one step **without drawing**, then one
  with drawing, and waits until six refreshes have passed. That is 3 steps but only 2 pictures. So game speed holds, and the pictures get uneven.
  Only when that is not enough does the game slow down. Not used in menus, or while a mode change is waiting.
- The switch for this is 80095C19 / 80095F89. Loading a level clears it at the start and sets it to 1 at the end. The decompiled text misses both
  writes (they sit behind a jump table); they were found in the program bytes of both regions.
- The emulated refresh is counted in emulated processor time. So heavy scenes can use catch-up even on a fast PC. **[G]** How often is
  not measured. It matters here: a package can cover one step or two.

**Movement is fixed per step [C]** for actors (`entity_apply_motion` 8003ECF4 / 8003EEB4), particles, trails, animation (one frame a step), camera
springs (a set part of the remaining way each step) and HUD slides. No elapsed time is used.

**Europe.** The routines just named have the same numbers in both regions **[C]**: the game world runs at 25/30 of the USA's speed. Some routines
differ in layout (`milo_update`, `milo_swim_control`, some missiles), so tuned values there can't be excluded. Smooth motion must not change this.

**When a picture is shown [C].** Lists made in step N are sent at the start of step N+1, into the buffer not on the screen. The flip of step N+2 shows it.
Recordings agree: each "display buffer 1" is followed by a list drawn into buffer 0. Our renderer has everything for picture N one step
before it shows it.

## 2. What moves, and where it lives
Positions are 32 bit, 1024 to a unit. Angles are 16 bit, 4096 to a turn: blend them the short way round.

**Camera [C]**
| State | Where |
|---|---|
| Player and camera entities | pointers 80095E84 / 800961F0 and 80095E88 / 800961F4 |
| Camera position | camera entity's body (+0x0C): +0, +4, +8; speed +0x18 |
| Goal, look-at point | control block (player entity +0x14): +0x1C, +0x28 |
| Roll, lens angle, mode | control block +0x66, +0x68, +0x69 (0 normal ... 5 snap) |
| Finished rotation and offset | 80096B60 / 80096EE0, offset 0x14 further. The lens is already in this matrix |
| Position used for drawing: fine, and section origin | 80096C50 / 80096FD0, 80096C60 / 80096FE0 |
| Scripted shot | flags 800999A8 / 80099D28; start and end points from 80099974 / 80099CF4 |

*Identity:* there is one. *Jumps:* `camera_jump_to` 8002B554 / 8002B748, `camera_snap_current` 800530E0 / 800532D8, `camera_set_mode`
80055AD0 / 80055CC8 (with duration 0), `cutscene_camera_end` 80055E34 / 8005602C, `camera_init_level`, restart at a checkpoint.
*Trap:* scripted shots copy the position every step through `camera_set_mode` too. So "this function ran" does not mean "this is a cut". A new shot
is started by script commands (`run_script_opcode` 8003A378 / 8003A5C0). A test on distance and angle is needed as well, see step 4.

**Everything else**
| Thing | State | Identity | New, gone or jumping |
|---|---|---|---|
| Level sections | Still. Matrix = camera and the section's origin **[C]** | none needed | none: moves only with the camera |
| Static objects (`draw_static_objects` 800453BC / 8004557C) | 32-byte records in the section **[C]** | none needed | as sections |
| Water, waving meshes | `run_mesh_animators` 80048A78 / 80048C38 rewrites corners in place from a frame counter, after the mesh is drawn **[C]** | address of the corner in the loaded section | level data can move in memory: check that the mesh was also drawn last step |
| Actors | body = entity +0x0C: position +0, last position +0x0C, speed +0x18, angles +0x28, scale +0x48, model file +0x58, skeleton +0x5C, section +0x6C **[C]** | entity address **and** a number we count up at `entity_alloc` 80040228 / 800403E8, because addresses are used again | alloc and `entity_delete` 80040318 / 800404D8; else a distance test |
| Bones | skeleton +4 count, +8 on: 32 bytes each: position +0, angles +0x0C, scale +0x12, flags and mesh +0x18, packet block +0x1C **[C]** | entity + bone number | a changed skeleton or bone count |
| Pose | written once a step by `anim_apply_frame` 8004D4B4 / 8004D674 or `anim_apply_blended` 8004DCCC / 8004DE8C **[C]** | as bones | a cut in a cutscene can change it at once |
| Flip-book meshes | `mesh_flipbook_frame` 8004D0D4 / 8004D294, a new frame every 4 steps **[C]** | as bones | same corner number in the last frame |
| Shadows (`draw_actor_shadow` 8005ED24 / 8005EFD4) | position from the body, height from the floor, tilt +0x3C **[C]** | entity + "shadow" | floor height can jump at an edge |
| Particles and sprites | list 800966C8 / 80096A48, 200 at most: position +8, speed +0x14, angles +0x28, size +0x44, life +0x46, brightness +0x4A **[C]** | address + a number counted at `particle_setup` 80036CA8 / 80036EE8 | the game's own "new" flag is already cleared before drawing: don't use it |
| Trails, lightning | 32 lists at 80098BF8 / 80098F78, 128 pieces of 52 bytes at 800971F8 / 80097578: two points +4 and +0x10, life +0x32 **[C]** | address + a number counted at `allocate_trail_segment` 800609F4 / 80060CA4 | lightning is a new random line: do not blend new pieces |
| Weather | 16-bit points, moved **while drawing** (`weather_draw`, already ours) **[C]** | system + index | points wrap round in a box: if the wrap changed, take only the camera's movement |
| Sky | turns with the camera, small shift with height **[C]** | none needed | several windows on one sky are fine |
| Moving textures | `animate_textures` 80043AD0 / 80043C90: whole texels, by copying video memory **[C]** | - | leave in steps at first |
| Dynamic lights | 8 records of 56 bytes at 800994C0 / 80099840, baked into corner colours **[C]** | - | leave in steps at first |
| HUD icons in 3D | `icon_draw_model` 8005AE84 / 8005B134, `icon_draw_animated` 8005AFB8 / 8005B268 **[C]** | HUD slot | menus use the same functions: only while the HUD is drawn |
| HUD sliding | slots of 32 bytes at 800999B8 / 80099D38: row +0x0C, slide +0x10 **[C]** | slot + picture number | hidden to shown: no blend |
| Fades, tints, letterbox, text | flat boxes and letters **[C]** | - | leave in steps; a fade can blend its strength later |

- *Objects that blink* are drawn only every second step. A level 11 recording has a model of about 250 faces doing this. "Not drawn last step"
  must not mean "forget it": keep two drawn steps of history, and take the right share of a longer movement.
- *Steps without drawing* (catch-up): "before" must be the last **drawn** state, not the last step. Kept in our drawing hooks, it is so by itself.
  Distance limits for cuts must then allow for two steps.
- *Overlays* (level code) mostly spawn particles, draw HUD icons and pictures, and move the camera with `camera_set_mode` (4 files). No drawing of
  3D worlds of their own was found. **[L]** So all levels go through `level_draw_frame`.

## 3. Designs compared
**A. Draw the scene again between steps**, with blended camera and objects put into game memory, by running the draw routines again.
**B. Blend two recorded pictures in the renderer**, by finding the same face in both.
**C. Two places per corner.** When a face is recorded, its corners at the last step's pose are worked out too. The renderer blends each corner.

| | A | B | C |
|---|---|---|---|
| Picture quality | Best: true rotation, right culling and order in every picture | Good where faces match, broken where not | Good. Corners move in straight lines within a step |
| Added delay | None | None | None |
| Cost | High. Level 7 needs about 16 ms of game thread for a step of 33 (124 refreshes a second flat out). 120 pictures need 3 more draws a step, 240 need 7. The draw's share is not measured | Low, plus matching | Low: about 1,000 to 1,500 faces moved and sent again for each picture |
| Risk of wrong pictures | High, see below | High | Low to medium: edges and turned faces, see below |
| Must be native first | All of the level's drawing, about 40 functions, to be safe | Nothing | Nothing. Small hooks |
| Things coming into view | Right | No partner: pop or guess | Sections and still things: exact, only the camera's movement is applied. New actors: the same |
| Split near polygons | Right | Number of parts changes from step to step: no match | Both places are halved the same way. No matching |
| Camera cuts | Must be found | Must be found | Must be found; then "before" = "now" for all |

**Why not A.** Drawing changes the game. Sprites that can't be seen are ended. Weather moves. Textures scroll by a remembered amount. Packet memory is
taken and freed. Section visibility is written, and the update reads it (despawning, level streaming). Each would need saving and restoring, and any
miss changes the game. It also asks the slow, recompiled part for more work. It can come back when all drawing is native.

**Why not B.** Measured on three level recordings, pictures following each other: 20 to 30% of the faces are at the same place in the list, 30 to 45%
have a texture and texture coordinates that are unique in the last picture. The rest is ambiguous. Object identity would have to be added
to the record; then the drawing side knows the answer anyway, which is C.

**Why C works.** A corner is recorded as (x times z, y times z, z). That is a point in front of the camera, before the division. A straight blend of
two such points is a true movement in 3D, with right perspective and textures. If level and actors are blended by the same rule, an actor standing
on a floor stays exactly on it.

**What C gets slightly wrong**
1. *Turning.* A straight line cuts the corner of an arc. The error at the middle of a step is 0.1% for 5 degrees a step, 3.4% for 30, 29% for 90.
   The camera is fine. Fast spinners need a third place, "half way", from properly turned matrices. Add it only for those.
2. *Screen edges.* Faces were chosen for the camera of step N. Earlier in the step it looked slightly elsewhere, so an edge can be empty.
   Answer: widen the view by what the camera turned; `wide.cpp` already does this for wide screens. The game then counts slightly more
   as "in view", as it does now in widescreen.
3. *Faces turned away.* A face that turns away during the step is not in the list. Answer: record it if it faces the camera at either end,
   and let the renderer decide for each picture.
4. *Drawing order* is that of step N. Rarely visible; a depth buffer would end it.
5. *Colours, fog and texture choice* are those of step N, as today.

## 4. Recommendation: design C, in small steps
Setting names as in RC Revenge Pro: **Frame rate** 60, 90, 120, 144, 165, 240 and **Smooth motion** On, Off. Off is exactly today's path.

| Step | Work | Proof |
|---|---|---|
| 0. Measure | Log per step: refreshes used, real time, drawn or not (catch-up), camera movement and turn, actors' largest movements. All levels, both regions | A table of step lengths and movements. It sets the limits for step 4 |
| 1. Record | `FaceCorner` gets a second place (12 bytes). For now it equals the first. New record version; old recordings still read | All recordings replay byte for byte as before |
| 2. Replay | `atlantis_replay -t T` draws at blend T | T = 1: byte-identical on every recording. T = 0, 0.25, 0.5: also identical, as both places are equal |
| 3. Camera only | Keep the last camera. "Before" of every corner = the same point through the last camera. All 3D kinds at once, so nothing slides against anything | Blend 1 identical. Blend 0 of picture N against blend 1 of N-1: still things agree within a hundredth of a console pixel. Compare numbers first, then pictures |
| 4. Cuts | A cut if a jump function ran, or if movement or turn is over the limit from step 0 and does not fit the last two steps. Then "before" = "now" everywhere. Also after loading, save states, mode change, restart | A log of every cut. Watch contact sheets around each: no picture between two shots. No cuts during a normal run |
| 5. Actors | Number at alloc and delete. Key = entity number + bone + mesh. Bone number: the skeleton entry whose packet block holds the packet. Keep the last matrix per key | As step 3, now for actors. An actor on a floor or lift: the gap between foot and floor is constant for all T |
| 6. Water, flip-books | Last corner positions, by address or frame | Blend 0 equals the last picture for these meshes |
| 7. Effects | Particles, trails, weather, shadows | As step 3; new ones move only with the camera |
| 8. Several pictures a step | Renderer keeps the package of step N and draws it at rising T. See section 6 | A test clock with fixed T: picture hashes repeat between two runs. Game state after 1,000 steps is the same with it on and off. One test must contain catch-up steps |
| 9. Edges and turned faces | View margin; faces kept if they face the camera at either end | Blend 1 still identical. In fast turns at T = 0.1: no background colour at the edges |
| 10. HUD | 3D icons, slides, fade strength | Contact sheet of one slide-in at 120 |
| 11. Later | Third place for spinners; finer camera rounding; scrolling textures; lights | Each by eye, with numbers |

**The rule about blend 0 and 1.** Blend 1 must be byte-identical to today's picture. Blend 0 can **not** be byte-identical to the last picture: it shows
step N's faces at step N-1's places. New faces, order, colours, fog and textures differ. So test corner numbers at blend 0, and
pictures with a small tolerance. At blend 1 return the stored "now" itself, not `before + (now - before)`: rounding would break the test.

**Finding "before" for something without history.** Take it as standing still in the world: undo this step's camera, apply the last one. This is right for
everything static and a good answer for anything new. HUD icons are the exception: "before" = "now".

Suggested release points: after step 8 (behind a setting, for the user to try), after step 10 (on by default, if the user agrees).

## 5. What must be native
**For a first working version: nothing new.** Corners for all 3D kinds are already made in our own code (`level.cpp`, `models.cpp`, `effects.cpp`).
Hooks that only watch are enough: `entity_alloc` (128), `entity_delete` (112), `particle_setup` (472), `allocate_trail_segment` (220),
`object_draw`, `draw_actor_shadow`, the icon functions and the camera functions of section 2. PLAN.md puts this gain in stage F, after the
game logic. That is not necessary.

**For better quality, in this order:**
| Order | Function | USA / Europe | Bytes | Gain |
|---:|---|---|---:|---|
| 1 | `build_view_matrices` | 80041278 / 80041438 | 952 | camera without rounding to whole units: no jitter in slow glides |
| 2 | `skeleton_draw` | 8004B6E8 / 8004B8A8 | 2260 | bone numbers directly, exact bone matrices |
| 3 | `object_draw` | 8004BFBC / 8004C17C | 2188 | exact actor matrix, true turning |
| 4 | `draw_sections` | 80045018 / 800451D8 | 932 | exact section offsets, margin without side effects |
| 5 | `draw_static_objects` | 800453BC / 8004557C | 1464 | the same for props |
| 6 | `mesh_draw`, `objects_draw_all` | 8004C848 / 8004CA08, 8004CB04 / 8004CCC4 | 700, 540 | drawing apart from packet memory |
| 7 | `animate_textures` | 80043AD0 / 80043C90 | 1376 | smooth scrolling |
| 8 | `hud_draw`, `hud_slide_rows` | 800597EC / 800599E4, 8005A764 / 8005AA14 | 3008, 152 | smooth 2D HUD |

1 to 6 are about 9 KB of code. After them, design A becomes possible in native code, if it is ever wanted.

## 6. Pacing in the renderer
Today `vulkan.cpp` presents once per finished picture. The render thread waits for work, and up to three pictures may queue.

**Package.** At a flip, `draw.cpp` sends Display first and then the lists of the next picture. Add a "step complete" mark after the last list, with the
time, the length of a step and a flag "may be blended" (level picture, no cut, no movie, no menu). From this mark until the next Display the render
thread draws the package again and again. Records that arrive later (texture uploads for the next step) wait in the queue, so textures stay right.
- Texture copies inside the lists (scrolling) must run once per step, not once per picture.
- Blended pictures go into their own image. The console's two buffers get the blend 1 picture as today. The pause screen needs it.
- At most one package waits. Three would add up to 100 ms of delay.

**Time.** T = (time this picture will be seen - time the package came) / step length. Step length is two refreshes (33.4 ms, Europe 40) times the
number of game steps in the package: 1, or 2 after a catch-up. The game counts steps at 800963D8 / 8009675C (it stands still in pause). Take time from
this count, not from the flips: in catch-up the flips are uneven.
- T never goes above 1 and never backwards. If the next step is late, hold at 1. Never guess ahead: that overshoots at walls and cuts.
- Do not use the raw clock. Use a presentation clock that moves by the measured time between pictures and is pulled gently towards the game's clock.
  RC Revenge Pro needed exactly this against small speed jumps.
- With 60 pictures and 30 steps, T should be 0.5 and 1. Lock to such a ratio when the screen's rate is a whole multiple. Europe at 60 or 120
  has no whole ratio: T changes from step to step, which is right.

| Setting | Behaviour |
|---|---|
| V-Sync On (FIFO) | One picture per refresh. The present queue sets the pace; T is for the refresh it will appear in. If Frame rate is under the screen's rate, show every second or third refresh, not an uneven mix |
| V-Sync Off (immediate) | Own timer at the chosen rate: sleep, then a short spin |
| Adaptive (FIFO relaxed) | As On; a late picture is shown at once |
| Variable refresh | Own timer at the chosen rate, at most 3 below the screen's. Even spacing matters more than the exact rate. At 25 or 30 pictures many such screens are below their range; 60 and more puts them inside it |
| Smooth motion Off, menus, movies | One picture per flip, as today |

*Present wait* (VK_KHR_present_wait) would tell when a picture was really seen. Use it if the card has it; otherwise measure the time between presents.
*Graphics card:* 2.5 ms a picture with 4x at 2560x1440 (measured for the present renderer). 120 pictures: 30% busy. 240: 60%. The automatic step-down starts at 90%
and works on real time, so it still fits. Its 60-picture rounds become very short at 240: count time instead.
*Processor:* blending is about 6,000 corners a picture: well under a millisecond **[L]**. It stays on the render thread, not in a shader, so blend 1 stays byte-identical.

## 7. Open questions for the user
1. **Default:** Smooth motion on for everyone, with the frame rate following the screen? Recommended: yes, once step 10 is approved by eye.
2. **Slow scenes:** the console skips pictures in heavy scenes, and slows down in the worst. If step 0 shows this on PC too, may we give the game
   enough processor time to draw every step? Recommended: yes. Speed stays right, motion gets more even.
3. **Europe's speed:** stays 25 steps, a sixth slower than USA? Recommended: yes, it is that version's own pace.
4. **Slow graphics card:** lower the anti-aliasing first, or the frame rate? Recommended: anti-aliasing first.
5. **Cutscenes:** smooth camera and characters there too? Recommended: yes, with cuts kept sharp.
6. **Text, 2D menus and blinking:** stay at the game's own steps? Recommended: yes.

## Least certain
- How large a camera or actor jump must be to count as a cut. Only measuring (step 0) can say.
- How often catch-up steps happen on PC, and in which levels.
- Keeping turned-away faces of models (step 9): their packets are shared with the game's own lists, so ours need a path of their own.
- Whether each effect has a steady identity in every overlay. Unknown ones move only with the camera, which is safe but not smooth.

## After the first play test (December 2026)

Smooth motion moved evenly between the game's steps, but the steps themselves are coarse: angles of 1/4096 turn rounded several times
over, places in whole units. Seen as characters that twitch while standing and a camera that turns in jerks. Now:

- Bones: `fine_pose` keeps an unrounded pose beside the game's; it follows the disc's coarse steps by gliding, never more than one step behind.
- Camera: the exact direction is worked out again (`look_along_exactly`) and everything is drawn with it (`motion_fine_turn`).
- Sky: turns exactly as the level does, and its height above the eye is no longer in whole units (`motion_fine_sky`). A sky is small and near, so one unit is several pixels:
  before, its place was off by 1.5 pixels more or less from step to step, at most 9, in a picture 1080 high.
- Scrolling textures: slid in the shader (`Reader::find_slides`). Not the radio's static, which jumps 10 of 64 lines a step: it flickers as on the console.
- Trails: start from the shape the piece behind had in the last picture.

Only what is drawn changes. Tool: a recording drawn with `atlantis_replay -t 0` must look like the step before with `-t 1`; what differs still jumps.
Left as they are, since there is nothing between two of them: flip-book pictures, typed text, counters, blinking. Flickering light and
cycling colours could be blended, but they aren't movement.
