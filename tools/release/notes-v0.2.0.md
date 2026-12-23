# Atlantis: ReSurfaced v0.2.0

*Disney's Atlantis: The Lost Empire* (PlayStation, 2001) as a native Windows game. You need your own copy; no game files are included.

## New

- **Your disc is enough.** With the game disc in a CD or DVD drive, the first start makes a copy to play from (once, a few minutes, 330 MB), or plays straight **from the disc**. Scratches are often no problem. Disc images can also be **`.chd`**, and an **`.iso`** now has its films, and most of the speech and film sound.
- **One program** for the USA and Europe releases. The `usa` and `europe` folders are gone.
- **Smooth motion** for much that still moved in steps: the menus and the pause menu, fades, the HUD, lights and colours, reflections. Clouds and still objects no longer wobble as the camera moves.
- **Creatures keep their textures** at any distance, with View Distance on Full.
- **Controllers**: *Strong* vibration, triggers that steer the truck's and digger's speed part of the way, and for the DualSense a light bar that shows health and mood and triggers with resistance. The Steam Controller no longer moves the mouse while you play. All on a new page, Options, Controller, Feedback.
- **Sound** follows Windows when you change the output device, and **Audio Delay: Low** shortens the wait on hardware that allows it.
- **Taller pictures**: *Aspect Ratio* now goes the other way too (5:4, 3:4, 9:16, or a tall window with *Fit Window*): the same zoom, with more above and below.
- **Quit Game** on the main menu, a carved Atlantean **doorway** round the menus instead of black bars in any window shape (*Menu Border*), a choice for the length of loading screens, and a screen that stays on while you play.

## Changed underneath

- The game's functions call each other directly now instead of through a copy of the console's registers. Every level of both releases was compared with 0.1.0, step by step, and plays the same. One small exception came later: with View Distance on Full, distant enemies now aim and throw exactly as they do up close.

## Coming from 0.1.0

Unzip it anywhere. Your saves, settings and choice of disc image are kept.

## Requirements

- **Windows 10 (1903 or later) or 11, 64-bit**
- **A graphics card with Vulkan 1.3** and a current driver
- Your own disc: USA (SCUS-94636) or Europe (SCES-03533, also sold in Australia), or an image of it

## Getting started

1. Download `Atlantis_ReSurfaced-v0.2.0-windows-x86_64.zip` and unzip it anywhere.
2. Run `Atlantis.exe` and choose: copy my game disc, play from the disc, or a disc image.

To choose again later, run `Atlantis.exe --choose`. Windows may show a SmartScreen warning because the program is not signed (More info → Run anyway).

## Still early

The game **has not been played from start to end** in this form yet, and it has only run on one PC (Windows 11, NVIDIA RTX 2070 SUPER). Keep more than one save. If you have an **AMD or Intel** graphics card, please tell us how it runs, good or bad.

## If something goes wrong

Please attach `log.txt` from `%APPDATA%\Atlantis`, and the `crash-<date>-<time>.txt` beside it if there is one. **Nothing is sent anywhere** by itself.
