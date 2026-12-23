# The front end and the pause menu

> Written while the port still ran on psxrecomp, a recompiled copy of the original program. That is gone since 23 December 2026, and with it the switches back to the original
> (`ATLANTIS_ORIGINAL`, `_CHECK`, `_LISTS`, `_BOTH`, `_RENDERER`, F2) and the tools that recorded its pictures. They are still named here where they show how something was proven.

How the original menus work, and how to add Options pages to them. Written 22 December 2026 from the code of both regions, older test pictures and
save states. The game was not started for this. Addresses are USA / Europe. Marks: **[C]** read in the code, **[P]** also seen in a picture or
memory image, **[G]** a guess. "Update" is one pass of the game loop: the menus wait two screen refreshes, so about 30 a second (Europe 25) [C].

## Short version
- There are **no page tables**. Every page is hand-written code: one `switch` for input, one `switch` for drawing, with the text ids and places inside. [C]
- One number says which screen is shown. A number the game does not know does nothing harmful: doors, input and the music go on, and only the page itself is
  missing. So our pages can have their own numbers beside the original ones. [C, and tried on 22 December 2026 in both regions: screen 0x40 set from Options is an empty
  page, buttons do no harm, `row` still follows the D-pad, and `next` = 0xD with `doors` = 5 leads back to a working main menu]
- The pause menu is one function that draws and reads buttons together. We already wrap it (`pause_menu_update` in `src/native/wide.cpp`).
- Texts exist only for what the original menus say. New texts come from us, and must be copied into game memory before drawing.
- The big menu fonts have no digits. The small ones do. No font has a percent sign.

## 1. The front end's screens
The game runs in modes. Mode number: 80095c16 / 80095f86; asked-for mode: 80095c17 / 80095f87. 2 = level, 3 = front end, 4 = pause, 5 = backpack, 6 = loading,
7 = splash. Two tables of 7 routines (update 80093848 / 80093bb8, draw 80093828 / 80093b98) serve them. [C]
The front end is code block 9, loaded as "level" 1 (menu), 0xF (save screen, from a level) or 0x10 (after the ending). Level now: 800956ad / 80095a1d.

| Variable | USA | Europe | Meaning |
|---|---|---|---|
| screen | 800ab514 | 800abee0 | screen shown now |
| next | 800aae8c | 800ab854 | screen to go to, -1 none |
| doors | 800aaf60 | 800ab928 | 0 shut, 1 shaking, 2 waiting for files, 3 opening, 4 open, 5 closing, 6 leaving |
| gap | 800aaf2c | 800ab8f4 | how far the doors are open: 0 to about 150, 4 an update |
| wait | 800aaf18 | 800ab8e0 | updates to wait for a spoken line before closing; -1 at once |
| row | 800ab518 | 800abee4 | selected row, 0 first |
| dirs | 800aae94 | 800ab85c | directions newly pressed in this update |
| dirs held | 800aaf78 | 800ab940 | used to find new presses |
| tick | 800aaf3c | 800ab904 | 1: play the "moved" sound at the end of the update |
| idle | 800aaf1c | 800ab8e4 | main menu, counts down from 900 (Europe 750) to the demo or intro film |
| entered | 800aaf38 | 800ab900 | 1: the page has yet to speak its welcome line |
| timer | 800aaf00 | 800ab8c8 | general count-down |
| part | 800aaedc | 800ab8a4 | sub-state of the viewers: ready, loading, playing |
| item / shown | 800aaee8, 800aae90 | 800ab8b0, 800ab858 | wanted and shown entry in the viewers |
| old options | 800aaff8 | 800ab9c0 | copy of the save block, for Cancel |

| Screen | What | Screen | What |
|---|---|---|---|
| 0 | nothing, between pages | 0x17 | back to the level after saving |
| 1-0xC | logos and intro films at power-on | 0x18 | Options: Controller |
| 0xD | main menu | 0x19 | Options: Controller, Layout |
| 0xE | Options | 0x1A | Options: Sound |
| 0xF / 0x10 | Load / Save game | 0x1B | movie list |
| 0x11 | level list after loading a save | 0x1C-0x1E | after the ending: film, then credit pictures |
| 0x12 | "are you sure" for leaving 0x11 | 0x1F | intro film again (idle) |
| 0x13 | Personnel Files | 0x20 / 0x21 | model viewer / concept art |
| 0x14 | Level Selector of the cheat | 0x22 / 0x23 | Special Features / "collect all crystals" note |
| 0x15 / 0x16 | leave: new game (progress reset) / chosen level | 0x24, 0x25 | **Europe only**: ends the program, no page asks for it [C] / Screen Adjust |

**Changing screen** [C, doors P]
- *With doors*: set `next`, `doors` = 5 and `wait`. The doors close, `screen_load` frees the old files and asks for the new ones, `screen_ready` waits, `screen_enter`
  makes `next` the screen, the doors open. The input code runs only while `doors` is 4 or 6.
- *Without doors* (Options and its sub-pages): set `next`, call `screen_enter(0)`. The files are the same for all these pages.
- For a number they do not know, `screen_load` does nothing, `screen_ready` says ready at once, `screen_enter` only sets the number. Good for us.
- There is no fade between pages. Leaving for a level uses the ordinary screen fade.

**Input** [C]. `menu_read_dirs` turns the D-pad and left stick (more than 0x30 of 0x80) into `dirs`: 0x10 up, 0x20 right, 0x40 down, 0x80 left. One press is one step:
**there is no key repeat**. Lists stop at the ends. Buttons are the console's own bits, newly pressed: 80096a48 / 80096dc8: 0x4000 Cross (accept),
0x1000 Triangle (back), 0x8000 Square (format card; Europe: Screen Adjust default). The Layout option does not change them.
`dirs` goes up or down the rows in one place for every page; each page then only limits `row` to its last one.

**Sounds**, all `sfx_play(id, 0, 0xff, 0x2000, 0x8000)`: 0x708 moved or changed, 0x709 accept, 0x70a back, 0x70b new picture, 0x70d doors move, 0x70e doors shut.
Spoken lines: `menu_say(force, list)` picks one of a list at random; silent when SFX volume is 0. An idle line comes every 12 to 22 seconds or so on the pages with a figure.

## 2. The Options pages
All text is centred at x 356 (0x164), on the blackboard. Colours below are red, green, blue; 0x80 is the font's own brightness.
| | Title | Row | Selected row | Locked row | Value text |
|---|---|---|---|---|---|
| Main menu | picture | 90 60 30 | grey to white, pulsing | - | - |
| Blackboard pages | a0 a0 40 (yellow) | 80 b0 b0 | pulsing lilac: p, p, 80 or p | 40 40 40 | cc cc cc |
| Pause menu | ff ff ff | de de de | de de 00 (yellow) | - | - |

| Page (USA rows: y) | Rows | Value and place | Changes |
|---|---|---|---|
| Options 0xE (48; 100, 135) | Controller, Sound | - | opens 0x18, 0x1A |
| Options 0xE, Europe (56; 98, 128, 158) | + Screen Adjust | - | opens 0x25 |
| Controller 0x18 (48; 80, 150) | Vibration, Layout | slider with 4 steps at 110; a second page | rumble strength; short test buzz |
| Layout 0x19 (48) | none: Left, Right | A, B, C in the title; six button pictures with actions | control layout |
| Sound 0x1A (48; 74, 103, 144) | Audio Mode, SFX Volume, Music Volume | Stereo or Mono at 84 with arrows; 8-step sliders at 128 and 172 | at once |
| Screen Adjust 0x25, Europe | none: four directions, Square = default | the picture itself moves | picture position |

Main menu rows are 20 apart from y 110 (Europe 118): Start Game, Options, Load Game, Special Features, and Level Selector when unlocked.
Europe's pages are 8 lines lower, closer together in places: take the numbers from its own code.

**Where the values live, and the memory card** [C]. The options are part of the 0x508-byte save block at 80098eb8 / 80099238. The card file holds the whole block, so
they **are saved on the card, but only when the player saves a game**, and **loading a save replaces them**. Nothing is written when an Options page closes. A new game
keeps them. Cross keeps the changes; Triangle puts back the `old options` copy taken on entering. Then the page goes back to Options (Layout to Controller).
| Block + | Option | Values | Default |
|---|---|---|---|
| 1 | layout | 0 to 2 | 0 |
| 2 | vibration | 0 to 3 | 2 (Europe 0) |
| 4 (32 bit) | stereo | 0 mono, 1 stereo | 1 |
| 8 | SFX volume (speech too) | 0 to 7 | 7 |
| 9 | music volume | 0 to 7 | 5 |
| 0xA, 0xB | Europe: picture left/right, up/down | 0 to 40 | 0, 21 |

Byte 0 is set to 1 and I found no reader. Texts for a Difficulty page (Easy, Medium, Hard) are on the disc, but no page shows them. The attract demo swaps these options for
fixed ones and puts them back (`demo_save_options`).

**Sliders** (`menu_slider`): two 2D pictures from file 0x1000072, a bar (0x50000ba) and a knob (0x50000b9). Knob offsets in x: 4 steps -2, 20, 40, 60; 8 steps
-2, 8, 17, 26, 35, 43, 52, 60. A minus sign before the value means the short list. `x` is the bar's left edge (320); no other lengths exist.
**On/off values** are a text at the row, with an arrow only on the side that still has a choice (`<` and `>` in the small font are arrows).
**Scrolling**: no Options page scrolls. Two lists do: 0x14 shows five entries with the selected one in the middle and large; 0x11 slides 24 lines for each step.

## 3. The pause menu
- **Opening** [C]: Start in a level (`pause_check_and_run`), if `can_pause` allows it: sounds pause, `pause_menu_reset`, mode 4. A pulled-out controller opens it as well.
- **Running**: mode 4's *draw* routine (8005b7a0 / 8005ba50) draws the frozen picture and HUD, then calls `pause_check_and_run`, which calls `pause_menu_update`. So the pause
  menu's input is read while drawing. Any state we add must cope with that order.
- **Variables**: selected row 800956bc / 80095a2c; stick or D-pad still held 800956c0 / 80095a30; "are you sure" shown 800956c4 / 80095a34. The six text ids are a small table
  at 800956d8 / 80095a48: title and two rows, then the same for the question. The code draws exactly two rows.
- **Rows** (y; Europe in brackets): PAUSED 100 (106); CONTINUE 130 (138); QUIT GAME 143 (152); button line 205 (218). Behind it: one see-through dark panel, a 3D model
  (0x20002c9 of file 0x1000007, middle at y 128, Europe 136). In a USA picture the panel ends at about y 165, so a third row at 156 just fits [P].
- **Are you sure**: same panel, title ARE YOU SURE?, rows YES and NO. The selected row stays 1, so it opens on NO. YES leaves the menu, fades out and loads level 1 (front end).
- **Input**: 80096f2c / 800972ac, the game's own button bits: 0x1000 Cross, 0x8000 Triangle, 0x100000 Start (closes at once), 0x1000000 up, 0x2000000 down. The same for all
  layouts. Left is 0x400000 and right 0x800000, unused here. The stick must return to the middle between steps.
  Triangle already works as back: from the question to the menu, from the menu to the game. `sfx` 0x708 move, 0x709 for accept *and* back.
- **Save prompt**: a second, separate function with its own variables (row 800956c8, held 800956cc, open 800956d0, answer 800956d4; Europe +0x370), its own panel (0x20002f2)
  and the title ENTER SAVE MENU?. It also uses mode 4; mode 4 draws *either* the prompt *or* the pause menu, whichever is open. A place in the levels opens it (object type 8,
  sixth choice, not in the first level) [C; which object it is on screen: G]. YES stores the level's state, fades and loads "level" 0xF, which starts at the Save page; afterwards
  screen 0x17 returns to the level. So saving is not part of the pause menu, and an Options row does not touch it.

## 4. Text
- **Ids** are 0x09000000 + number. `text_get(id)` searches the table of the *current* level's code block (list of tables at 80088d7c / 800890ec). An entry is 36 bytes: id, then
  room for seven string addresses. Only the first is filled, in both regions, and the code reads only the first: **no language choice, English only**. [C]
- The front end has 182 texts (Europe 188: six for Screen Adjust and DEFAULT SETTING); all others are the same. A level has its own small table with the pause texts, **without** the Options
  texts: OPTIONS (0x15d) is not found from the pause menu. An unknown id returns the "last message" entry, not an error.
- **Drawing**: `text_print(view, words..., string)`. Each word has its kind in the top byte: 1 x (and centre), 2 y, 3 depth, 4 flags, 5 letter size, 6 colour, 7 scale, 8 letter limit.
  Flags: 2 centre the line, 4 letters keep their own widths, 0x100 the point given is the letter's middle. Our `text()` reads the same list from game memory. The string must be in game memory.
- **Fonts** (letters are pictures; checked in memory images of the USA front end [P]):

| Setting function | Font | Has | Used for |
|---|---|---|---|
| `font_title` 800a22dc / 800a2b18 | 0x5000064 in 0x1000071, 16 x 16 | capitals and apostrophe only | main menu, level lists |
| `font_board` 800a23ac / 800a2be8 | 0x50000af in 0x1000090, 32 x 32 | capitals, small letters; **no digits or marks** | blackboard titles and rows |
| `font_board_small` 800a2414 / 800a2c50 | 0x50000d8 in 0x1000090, 16 x 32 | letters, digits, `! " ' ( ) , - . / ?`, `< >` as arrows | values, notes, buttons |
| `font_small` 800a2344 / 800a2b80 | 0x5000068 in 0x1000075, 16 x 16 | letters, digits, `! ' ( ) + , - . / : ; = ?`, `< >` as arrows | "press X to select"; always loaded |
| pause menu | 0x5000068 through 80096048 / 800963b4 | the same small font | pause, HUD messages |

- No percent sign, colon only in `font_small`. A name such as "FXAA" fits the big board font, but "16:9" or "4x" does not: draw values with `font_board_small` (write 16-9 or give it
  its own colon) or `font_small`.
- **Buttons, two ways.** In the small font a button is two letters side by side: `]^` Cross, `[#` Triangle, `{&` Square, `}|` Circle, `_*` L1, `$%` R1. On the blackboard,
  `menu_button(x, y, picture, text id)` draws a picture from file 0x1000068 (0x5000069 Cross, 0x500006a Triangle, 0x500006c Square) and a white text 38 to the right. The usual places are
  x 255 and 380, y 186. It takes a text *id*, so new words need the picture and `text_print` called separately.

## 5. What is drawn how
| Piece | Kind | Shrink with a menu size? |
|---|---|---|
| Main menu sea and pattern (0x200020e), floating book (a 3D object of its own), logo (0x20002cc) | 3D | sea and book no; the logo could |
| Room **with the blackboard**, on Options, Features, Load, Save (0x2000212, 0x20002e9, 0x2000224) | one single 3D model a page | cannot be split by the drawing call |
| Whitmore or Milo beside the board (`menu_figure_draw`, at 128, 128) | animated 3D model | no |
| Load/Save grid (0x20002a1) and icons | 3D model; 2D pictures | together with the texts, never apart |
| Doors with the A (`menu_doors_draw`, 0x2000210, 0x200021d, 0x200021e) | three 3D models | no, always the full picture |
| Rows, titles, values | 2D letters | yes |
| Sliders, button pictures, arrows | 2D pictures | yes |
| Concept art, personnel files, credits | full-screen textures on a model | no |
| Pause: frozen picture / HUD / panel, rows, buttons | picture / HUD / 3D panel and 2D | only the last; done already (menu layer) |

All of it goes through three calls: `icon_draw_model`, `icon_draw_animated` (3D) and `draw_sprite_2d` or `text_print` (2D). So "2D yes, 3D no" is an easy rule. But on the
blackboard pages the board then keeps its size while the writing shrinks toward its middle (x 356, y about 115). Shrinking the board too means picking its polygons out of the room model by
place; not looked at [G: possible]. On the main menu the rows, logo and button line can shrink together and look right.

## 6. Recommendation
**Do not replace the screens' big functions first.** Hook the four main-program functions around them, keep the original code for every original page, and add a small native page
runner. Reasons: hooks are found by address, and other code blocks load at the *same* addresses as block 9, so a hook inside the block would also catch level code; the four
functions below are always in memory and mean only one thing.
1. `front_end_update`: run the original, then our page if `screen` is one of ours.
2. `front_end_draw`: run the original (doors, background objects, default font), then draw our page. The original leaves out the page for a number it does not know, and the figure too: we
   call the room model, figure, letters and pictures ourselves.
3. `pause_menu_update`: already ours to wrap. Replace the first page with a native three-row one; keep the same panel, sounds, colours and exit calls.
4. `pause_menu_reset`: also resets our page number.

The first Options page (0xE) needs a longer list. The original limits `row` inside its code. So let the original *enter* 0xE (files, doors, spoken line), then change `screen` to our own
Options page at once. Its Controller and Sound rows can go to the original 0x18 and 0x1A; these return to 0xE and are caught again.

```
OURS = 0x40 options, 0x41 display, 0x42 graphics, 0x43 sound, 0x44 controls     (all above the game's 0x25)

front_end_update():   original()
    if the loaded code block (a byte) is not 1: return
    if screen == 0xE: screen = 0x40; row = 0                        # doors may still be opening
    if screen < 0x40: return
    menu_figure_update()                                           # the original does it only for its own pages
    if doors != 4: return
    if entered: say the welcome line, entered = 0
    count = rows of this page; if row >= count: row = count - 1     # the original has already moved row and set its sound
    left/right in dirs -> change the setting, sfx 0x708, apply now
    Cross    -> sfx 0x709, open the row's page (screen = n, row = 0) or accept
    Triangle -> sfx 0x70a, back: a sub-page to 0x40; 0x40 to the main menu: next = 0xD, doors = 5, wait = 150

front_end_draw():     original()
    if screen >= 0x40: figure; title; for each row: name, value, slider or arrows; buttons; room model (as page 0x18 does)

pause_menu_update():  if our page is 0: three rows (Continue, Options, Quit Game) and the question, else the shared page runner
```
- **One page runner, two looks.** Describe a page once as native data (name, kind, choices, read, write). Draw it with the blackboard fonts at x 356 or with the small font at x 256.
  Rows 28 apart in the board font: four fit under the title (Special Features does it). For more rows: 16 apart in a small font, about six, or scroll as page 0x14.
- **Store PC settings in `settings.ini`, never in the save block**, or loading an old save would change the player's display. Decide the same for volumes: see the questions.
- **Texts**: take one block with `psx_mod_alloc_guest_memory`, copy the string and the list of words into it, and draw through `text_draw_core`, which reads the list's address from
  80096804 / 80096b84. `guest()` passes four arguments only, so `draw_sprite_2d`, `icon_draw_model` and `text_print` need a small helper that puts the rest on the game's stack.
- **Order of work**: pause row and one page in both looks; the front end's Options; values and sliders; then rewrite the original pages natively (section 7).

**Risks**
- `original()` for a number the game does not know: tried with one number (0x40) for about 20 seconds in both regions, no harm seen.
- The change from 0xE to 0x40 must happen before drawing in the same update, or one picture shows the old page. Update runs before draw, so it should.
- Save states: our page number should be in game memory, or be reset, or a loaded state shows the wrong page. `screen` is; the pause page is not unless we put it there.
- Leaving the front end while a card is being read: `card_menu_update` runs on every page. Keep using the original way out (`next`, `doors` = 5).
- Our letters use the same packet memory as the original's; it has a limit, and drawing stops silently at it.
- On a number it does not know, the original plays the "moved" sound for every press of down, on the last row too. To cure it, `menu_update` itself must be ours (step 4).
- Settings that rebuild the picture (anti-aliasing, window) change while the pause picture is frozen: the frozen copy must be carried over, as resizing already does.

**Open questions for the user**
1. Pause menu: Options between Continue and Quit Game? Should Save stay out of it, as in the original?
2. Which pages: Display, Graphics, Sound, Controls as four rows, or fewer? All of them in the pause menu too?
3. Do the original Controller and Sound pages stay as they are, or are their rows moved into new pages?
4. Volumes and vibration: kept in the save as now (loading a game changes them), or in `settings.ini` for all saves?
5. Does Triangle cancel the changes on a page, as in the original, or does everything count at once and stay?
6. Europe's Screen Adjust has little use on a PC [G: our renderer may ignore it]. Hide it, or keep it?
7. Percent and colon: draw our own letters in the game's style, or word the values without them? Sliders with 8 steps, or finer?
8. Holding a direction: add key repeat?
9. Menu size: only the writing on the blackboard, or the board as well (more work), or main menu and pause menu only?

## 7. Functions, and an order for rewriting them
Names are proposals. Sizes in bytes, USA. Some functions are listed as two in `functions.tsv` (an 8-byte start and the rest); the sum is given here. Step 0 is hooks only.

| USA | Europe | Size | Name | What it does | Step |
|---|---|---|---|---|---|
| 80063c78 | 80063f28 | 84 | front_end_update | calls the block's update, then the models' | 0 |
| 80063bf8 | 80063ea8 | 128 | front_end_draw | background objects, then the block's draw | 0 |
| 80026f00 | 80027030 | 1044 | pause_menu_update | draws and runs the pause menu | 0, 1 |
| 80026b28 | 80026c58 | 20 | pause_menu_reset | clears row, held, question | 0, 1 |
| 80026b60, 6bac | 80026c90, 6cdc | 76, 852 | save_prompt_open, _update | ENTER SAVE MENU? | 1 |
| 8002af90 | 8002b184 | 144 | pause_check_and_run | opens or runs the pause menu | 1 |
| 80026b3c, 8005b550 | 80026c6c, 8005b800 | 36, 68 | quit_to_front_end, pause_leave | the two ways out | 1 |
| 80029518 | 8002963c | 36 | text_get | string of an id | 1 |
| 80051a34 | 80051c04 | 96 | text_print | list of words and string to `text_draw_core` | 1 |
| 80051200, 1244 | 800513d0, 1414 | 68, 52 | text_set_font_by_id, text_set_style | font; size, colour, flags | 1 |
| 800a22dc, 2344, 23ac, 2414 | 800a2b18, 2b80, 2be8, 2c50 | 104 each | the four font functions | see section 4 | 2 |
| 800a207c, 21fc | 800a28b8, 2a38 | 384, 224 | menu_slider, menu_button | bar and knob; button picture and words | 2 |
| 800a0a94 | 800a10ec | 688 | menu_read_dirs | new directions, resets idle timers | 2 |
| 800a657c, 6660, 6880 | 800a6dc8, 6eb0, 70d4 | 228, 544, 216 | menu_figure_start, _update, _draw | 0 Whitmore, 1 Milo; idle movement and lines | 2 |
| 800a6b3c | 800a7390 | 152 | menu_say | random spoken line of a list | 2 |
| 800a247c | 800a2cb8 | 360 | menu_doors_draw | the doors | 3 |
| 8009fa80, fe64 | 800a00b0, 0494 | 996, 1120 | screen_load, screen_ready | loads files for `next`; when all are there, `screen_enter(1)` | 3 |
| 800a02c4 | 800a08d8 | 896 | screen_enter | makes `next` the screen | 3 |
| 8009ea94 | 8009eeb8 | 4076 | menu_update | input of the simple pages, doors | 4 |
| 800a0d44 | 800a139c | 4920 | menu_draw | drawing of the simple pages | 4 |
| 8009e794 | 8009eba4 | 760 | menu_start | first values, first screen | 4 |
| 800a0644 | 800a0c9c | 1104 | power_on_update | logos and films, screens 1 to 0xC | 5 |
| 800a69c0, 6bd4, 6c44 | 800a7214, 7428, 7498 | 204, 112, 56 | cheat_update, book_add, book_remove | the cheat; the main menu's book | 5 |
| 800a5694, 57f8 | 800a5efc, 6060 | 356, 720 | level_selector_update, _draw | screen 0x14 | 5 |
| 800a4b70, 4fb4 | 800a53ac, 57f0 | 868, 1256 | level_list_update, _draw | screens 0x11, 0x12 | 5 |
| 800a2cc0, 302c | 800a34fc, 3868 | 876, 868 | movie_list_update, _draw | screen 0x1B | 5 |
| 800a5e44, 60ec | 800a6690, 6938 | 680, 180 | personnel_update, _draw | screen 0x13 | 5 |
| 800a61a0, 63f8 | 800a69ec, 6c44 | 600, 388 | concept_art_update, _draw | screen 0x21 | 5 |
| 800a6fe4, 7338 | 800a7890, 7be4 | 852, 728 | model_viewer_update, _draw | screen 0x20 | 5 |
| 800a5ac8, 5bc4, 5d74 | 800a6334, 6430, 65c8 | 252, 432, 172 | after_ending_update, credits_update, _draw | screens 0x1C to 0x1E | 5 |
| 800a3390, 3970 | 800a3bcc, 41ac | 1504, 4480 | card_page_update, _draw | Load and Save pages | 6 |
| 800a77c4 | 800a8094 | 2116 | card_menu_update | reads, writes and formats the card in steps | 6 |

Other pieces used: `sfx_play` 8002869c / 800287c0, `sound_pause_all` 80028b80 / 80028ca4, `run_after_fade` 8003e364 / 8003e5ac, `find_file` 80043660 / 80043820,
`icon_draw_model` 8005ae84 / 8005b134, `icon_draw_animated` 8005afb8 / 8005b268, `draw_sprite_2d` 80050300 / 800504c0, `text_draw_core` 80051278 / 80051448.
The menu's view is 8008a2a4 / 8008a614, the pause menu's 8008a2f4 / 8008a664. The code block loaded now: the byte 800963e4 / 80096769; it counts from 1, so the front end (id 9) is **1**.
Check it before touching the block's memory.

**How sure the Europe addresses are.** The front end's code was matched instruction by instruction (95% the same) and every function start found that way; the variables follow
from the same pairs. Not run. Europe differs in: the third Options row and Screen Adjust, times (25 instead of 30 updates a second), heights, and hiding the book while the doors shake.

## Found while translating the pages (23 December 2026)
- Every page background but the model viewer's is one flat 512 x 256 picture of 64 x 64 tiles, not a 3D room; the doors too (the middle 512 x 256, the two wings 256 x 256 each).
  They end exactly at the sides of a 4:3 picture. In a wide window they need black sides, a fill or a wider picture; the model viewer's room (0x20002da) is real 3D and fills it.
- Writing, figure and buttons of a page belong on its painted board and must move with it. Free to go to a corner: Quit on the level list, Rotate, Quit and the arrows of the model viewer.
- The model 0x200020e the main menu asks for is not in its file in either region: that call draws nothing. The sea comes from front_end_draw.

## Ours: Quit Game and the wall round the pages
- **Quit Game** is the last row of the main menu: row 4, or 5 when the Level Selector is there (six rows stand 17 apart instead of 20). It asks with the level list's own question
  (0x2d8, 0x2d9) and starts on No; Triangle is No. Yes fades picture and music and ends the program as closing the window does. `asks_to_quit` in fe_flow.cpp; the page number stays 0xD.
  All 188 texts of the Europe release (182 in USA) were looked at in memory: none has a second language, so Quit Game, Yes and No are English only.
- **The wall** (`menu_border`): every 4:3 page is seen through a doorway in a stone wall, in a window of any shape: wide, or higher than wide. The game's doors shut inside it.
  Its stone is the game's own: bricks (file 0x1000093, block 1), the same bricks carved (0x1000052, block 9) and a row of Atlantean letters (block 24), which stand round the doorway.
  `src/native/wall.cpp` reads them from the disc when the game starts, `src/render/carvings.h` hands them over, `wall()` in screen.frag builds with them, at one size of point: 320 to the
  picture's height, so whole letters fit. The colour is that of the menu's doors, copied when they are shut (`stone_now` in vulkan.cpp). The wall fades with the page. Films and the names
  at the start keep black. The model viewer is 4:3 inside the doorway as well. The files are the same in both releases.
- Tested: `tools/tour.sh` photographs every page at any shape; `ATLANTIS_LOOK_SIZE=WxH` makes the photographs show a window of that size.
