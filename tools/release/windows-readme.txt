Atlantis: ReSurfaced @VERSION@ (Windows)
========================================

A native PC port of the PlayStation game Disney's Atlantis: The Lost Empire (2001).
It contains no game data. You need your own copy of the game, USA (SCUS-94636) or Europe (SCES-03533):
the disc itself, or an image of it as .chd, .cue/.bin, .img or .iso. The European release was also the one sold in Australia.
A .iso has no room for all of the speech and film sound: some of it is guessed, or silent. The other kinds have everything.

Playing
-------
1. Unzip this folder anywhere. Atlantis.exe is the whole program.
2. Start Atlantis.exe. "Copy my game disc" makes a copy of the disc in your drive, once: a few minutes and 330 MB, after
   that the disc is not needed. Scratched places are tried again at the end; what can't be read is mostly a word of speech
   or a moment of a film.
   "Play from the disc" copies nothing; the disc stays in the drive. Or choose a disc image.
3. Later starts go straight into the game. To choose another image: Atlantis.exe --choose
   An image is read while you play, so leave it where it is.

Controllers work by plugging them in. Keyboard: W A S D move, left and right arrow turn the camera, Space jumps, left Ctrl
punches, F throws, E searches and talks, Tab opens the backpack, Esc pauses. F11 or Alt+Enter: full screen.
In the menus: arrows, Enter, Esc. Every key and button can be changed under Options, Controller.
Everything can be changed in the game: Options, in the main menu and in the pause menu.
Space or A skips one opening logo, Esc or Start skips them all.

Requirements: Windows 10 (version 1903 or later) or 11, 64-bit; a graphics card with Vulkan 1.3 and a current driver.

Coming from 0.1.0: your saves and settings are kept. The old "usa" and "europe" folders are not needed any more.

Files
-----
%APPDATA%\Atlantis\
  saves\card1.mcd, card2.mcd   your saves, ordinary PlayStation memory card images
  settings.ini                 your settings
  disc.txt                     where your disc image is
  disc\Atlantis-<release>.bin  the copy of your disc, if you made one
  icon.ico                     the window's icon, made from your disc
  log.txt, log-before.txt      what the last two runs reported
  crash-<date>-<time>.txt      written if the game stops by a fault

Nothing is sent anywhere. Please include log.txt, and the crash report if there is one, when reporting a problem.

Windows may warn about the program because it is not signed: More info, then Run anyway. Some antivirus programs flag
new, unsigned programs; you can restore the file and allow this folder.

This is an unofficial fan project, not affiliated with Disney, Eurocom or Sony. All trademarks belong to their owners.
Parts by others, and their licences: THIRD-PARTY-NOTICES.txt and the licenses folder.
