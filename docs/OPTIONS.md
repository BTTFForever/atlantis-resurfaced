# Options pages

> Written while the port still ran on psxrecomp, a recompiled copy of the original program. That is gone since 23 December 2026, and with it the switches back to the original
> (`ATLANTIS_ORIGINAL`, `_CHECK`, `_LISTS`, `_BOTH`, `_RENDERER`, F2) and the tools that recorded its pictures. They are still named here where they show how something was proven.

Layout and the points below approved by the user on 22 December 2026, and built that day in `src/native/menu.cpp`. How the menus work: [MENUS.md](MENUS.md).
The same pages open from the main menu (on Whitmore's blackboard) and from the pause menu (in the pause panel).

- Main menu: OPTIONS, as today. Pause menu: CONTINUE, **OPTIONS**, QUIT GAME, set closer to PAUSED than the original two rows so that three fit its panel.
- Options: Display, Graphics, HUD, Sound, Controller.

| Page | Row | Choices (default first) |
|---|---|---|
| Display | Screen | Window, Fullscreen |
| | Aspect Ratio | 4:3, 16:10, 16:9, 21:9, Fit Window, 9:16, 3:4, 5:4 |
| | V-Sync | On, Off, Adaptive |
| | Variable Refresh | Off, On |
| | Frame Rate | Original, 60, 90, 120, 144, 165, 240, Screen |
| | Loading Screens | Fast, 2 Seconds |
| Graphics | Anti-aliasing | 4x, 2x, FXAA, Off |
| | World Textures, Effects, Text and HUD | Original or Smooth (Effects: Smooth), and the other filters there are |
| | View Distance | Full, Original |
| HUD | HUD Size, Menu Size | 100 down to 50 |
| | HUD Shape | Corrected, Stretched |
| | Menu Border | Doorway, Black |
| Sound | Audio Mode, Sound Quality, SFX Volume, Speech Volume, Music Volume, Audio Delay | the original page, a speech slider, clean or original sound, and Normal or Low delay |
| Controller | Bindings (On Foot, Driving, Flying and Submarine, Menus, Reset All), Layout, Feedback (Vibration, Menu Haptics, Light Bar, Trigger Effects), Dead Zone, Camera Speed, Invert Camera X, Y | docs/CONTROLS.md |

Decided:
1. Every change counts at once and is kept. Triangle only goes back. (The original's Triangle takes changes back.)
2. Everything is kept in `settings.ini`, also volumes, vibration and layout: loading a game no longer changes them. The save keeps its fields, so saves stay valid.
3. Europe's Screen Adjust is left out: it moves the picture on a television.
4. Holding a direction repeats.
5. Menu Size shrinks the pause menu, and the writing on the main menu. The blackboard pages stay as they are, since the board is part of the room.
6. Missing letters (digits, hyphen in the large font) are taken from the game's small font; a colon is made of two full stops. Sizes are written without a percent sign.
7. A row appears only when it works.

How it is built:
- A page is one table (rows, choices, the line in `settings.ini`); one routine runs it, two draw it: on the blackboard and in the pause panel.
- In the front end our pages are screens 0x40 and up. The original's Options screen is swapped for ours as soon as it is entered. In the pause menu the whole menu is ours.
- `change()` keeps a setting and applies it with the next picture. A new aspect ratio also reshapes the window (same height). While paused, the picture behind is
  enlarged to fill a wider shape; the real wider view appears when play goes on.
- `hold_options()` puts the volumes, vibration and layout from `settings.ini` into the game's own options each step, except in the attract demo.
- Vibration starts at Off in Europe and Medium in the USA, as in the originals.
- `ATLANTIS_ORIGINAL=menu` brings back the original menus.

Tested in both regions with hidden windows: every page, Quit Game, leaving with Start, loading a saved state (volumes stay). USA only: fullscreen from the menu and each Graphics
and HUD row while paused, the attract demo, the original menus. Not tried: loading a save from the memory card after changing volumes; the pages on a real fullscreen window.

## Loading Screens, Menu Border, and the screen that stays awake
- **Loading Screens** (`loading_screens = fast` or `2s`): with 2 Seconds every loading picture stays at least two seconds. The game waits before the picture fades and counts no step, as it
  waited for the drive. Compared step by step over 261 steps after a level change: the same play as with Fast. The Game Over picture has its own five seconds.
- **Aspect Ratio** (`aspect = W:H` or `auto`): a wide shape shows more at the sides, one higher than 4:3 (5:4, 3:4, 9:16, or a high window with Fit Window) more above and below at the
  same zoom. The HUD keeps to the corners, message boxes to the bottom, a cutscene's bars to the outer edges. From 9:21 to 32:9; black bars beyond.
- **Menu Border** (`menu_border = doorway` or `black`): what stands round the 4:3 menu pages in a window of another shape. See MENUS.md. No difference at 4:3, or with HUD Shape Stretched.
- **The screen stays awake** in a level. It may sleep when the window is minimised, or after ten minutes without a button in a menu, in pause or during the demo. No setting.
  `ATLANTIS_SLEEPY=seconds` shortens the ten minutes for tests. Not tested: a minimised window, and a real screen going dark.
