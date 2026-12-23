# Extras: cheats, developer options and what was left on the disc (built 2026-12-23, choice A)

> Written while the port still ran on psxrecomp, a recompiled copy of the original program. That is gone since 23 December 2026, and with it the switches back to the original
> (`ATLANTIS_ORIGINAL`, `_CHECK`, `_LISTS`, `_BOTH`, `_RENDERER`, F2) and the tools that recorded its pictures. They are still named here where they show how something was proven.

Called The Shepherd's Journal at first; the user renamed the page to **Extras** the same day.

## Where it opens
| Choice | For | Against |
|---|---|---|
| **A. Last row of our Options page (recommended)** | the same in the main menu and the pause menu, so cheats can be switched during a level; the page system is already there | one step deeper |
| B. Row on the main menu | easy to find; the book floats right there | crowds the title screen; not reachable during a level |
| C. Row in Special Features | sits beside the other extras | not reachable during a level |

## What is in it
| Page | Row | State |
|---|---|---|
| Cheats | No Damage | known: 0x800956B3; also needs falls and the truck level, which have their own code (native, or being translated) |
| | Endless Lives | known: 0x80096760 |
| | All Levels (the game's own Level Selector) | known: bit 1 of 0x800966D0, and menu screen 0x14 |
| | All Extras (movies, concept art, models) | known: bits 2 and 4 |
| Developer | Camera Distance | known: 0x800956B0, a leftover setting of the developers |
| | Show Speed | to build |
| | Original Picture (the console's rounding of corners) | exists for tests: ATLANTIS_CORNERS=ps1 |
| | Skip To Checkpoint | exists for tests: ATLANTIS_RADIO |

## Rules
- Cheats are off each time the game starts, and are never written to settings.ini.
- Unlocking for the session does not mark a save as having earned anything: what the player has really unlocked is kept apart and is what gets saved.
- The original button sequence on the main menu keeps working as it did.
- The user also wants whatever test levels, modes or models the developers left behind.

## What the developers left on the disc (searched 2026-12-23, both regions the same)
The last code block of OVERLAY.BIN (number 30) is the disc's file directory, with the developers' own file names.
- **Test level: gone.** Slot 0 of the level table (0x8008a0f4 / 0x8008a464) points to map 0x1000036, which is not in the directory. Only its sounds are left: `lev_test.sfx`, 146,016 bytes. Every map that is there belongs to a
  normal level or mini-game (`secretsw` is Swim, `balloon` Save Kida, `stonefsh` Flight). So there is nothing to restore.
- `fxtest.bin` is the ordinary effects file, `tests.bin` one small object in the table of objects: used, in spite of the names.
- **Models that no code or table refers to**, complete with skins and movements: `ml1.bin` 0x100002d (a small Leviathan, 5 movements), `moray.bin` 0x100006e (a green eel, 2), `oruil.bin` 0x100007c (an armoured, many-legged creature, 5).
  Their movements have no numbers, so the game's viewer cannot play them; ours numbers the first (`number_first_move`, fe_pages.cpp). `padsys.bin` 0x1000077 is two tiny pictures, no model.
- Difficulty (Easy, Medium, Hard): texts and a saved byte, but nothing reads the byte. No page, and it would change nothing.
- No hidden developer menu.
- **Five mini-games that nothing in the finished game seems to open.** Level slots 17 to 21, maps `sgmmole`, `sgmaudry`, `sgmcook`, `sgmwhit`, `sgmalpha`, code blocks 11 to 15. The level selector and all level exits lead only to 2 to 14 and 16;
  the only other way is the script command 37 (`cmd_change_level`), and a scan of GFXFILE.BIN finds about 1,700 script commands and none with that number, in either region. All five load and start (USA) when the level number is set by hand
  (from a level: NextLevel 0x800956ae = 17 to 21, 0x80095c17 = 6, 0x80095c15 = 1):

| Slot | Game | First look |
|---|---|---|
| 17 | Vinny's cards: sixteen face down, find the pairs | the table is there, the cards are not: their models are not loaded |
| 18 | Audrey's engine: put gears on pegs, 30 seconds | the room is there, gears not seen |
| 19 | Cookie Game: remember the ingredients asked for and repeat them, one more each time | runs |
| 20 | Wash the Moliere: hose the dirt off | starts; Milo's model stands in for Mole |
| 21 | A run along squares, press the button shown in time; Easy, Medium, Hard | the level can be chosen |


### Making the mini-games playable (user, 2026-12-23: wanted, but after the native work)
Names: `mini::Levels`, `Blocks`, `NeededFiles` in lv_mini.h. Addresses USA / Europe. Found by running the original code outside the game; the menu page has to do these itself:
1. **Go there:** next level 0x800956ae / 0x80095a1e = 17 to 21, mode 0x80095c17 / 0x80095f87 = 6, changed 0x80095c15 / 0x80095f85 = 1.
2. **Models (17 to 20):** while it loads, once the level byte 0x800956ad / 0x80095a1d is the new one, write 0 to 0x800956b7 / 0x80095a27 after every step until the mode 0x80095c16 / 0x80095f86 is 2: the game then loads files 0x1000021, 27, 13, 0a itself.
   Slot 21: load 0x1000016 (its button pictures) once the mode is 2.
3. **Room for the player's own words:** item_heap_alloc 0x8003f500 / 0x8003f6c0 (32, 1, 0) into player + 0x1c, and bit 0x100 in the player's first word. Without it the state is at address 0 and Wash sticks at "OUT OF TIME".
4. **Buttons:** the finished pad table does not give the four choices. 0x80088944 / 0x80088cb4 = 0x1000 (was 0x200) and 0x80088a1c / 0x80088d8c = 0 (was 0x1000) make layout A right; put both back afterwards. The cookies: triangle, square, circle, cross as painted on the crates.
5. **Way out:** no game ever leaves by itself. The pause menu's Quit, or our own.
6. Clocks count 30 steps a second: about 20% slow in Europe. The button run is laid out for a 4:3 picture.

| Slot | Won | Lost |
|---|---|---|
| 17 | "COMPLETE", new deal | after 1829 steps "times up", new deal |
| 18 | "WELL DONE AUDREY", again | after 929 steps "WRONG", again |
| 19 | no end, one longer each time up to 19 | "WRONG", new sequence |
| 20 | more than 12 washed: "Well Done" | "Try again" |
| 21 | next difficulty | "GAME OVER", same again |


## As built (`src/native/journal.cpp`, rows in `menu.cpp`)
- **Cheats**: No Damage (the developers' switch, and health is put back when something ignores it: falls, vehicles; what kills at once still does), Endless Lives, All Levels, All Extras. Off at every start.
- **Developer**: Camera (Farther to Closer; `camera_distance`), Show Speed (`show_speed`, pictures shown a second), Picture (Steady or PS1; `picture`), Next Checkpoint (pause menu only, where there is one). The first three are kept.
- **Lost Creatures** (main menu only): the three models in the game's viewer; Cross shows the next movement. The names Leviathan, Moray Eel and Crawler are ours. While it is open the viewer's own list is replaced, and it is put back on leaving.
- Not tried: every checkpoint of every level; the cheats through a whole level.
