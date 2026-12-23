# Atlantis: ReSurfaced v0.1.0

The first release: *Disney's Atlantis: The Lost Empire* (PlayStation, 2001) as a native Windows game.

- **Its own Vulkan renderer**: full resolution, steady geometry, a depth buffer, anti-aliasing, widescreen with the HUD in its corners.
- **Smooth motion** at your screen's refresh rate; game speed is unchanged.
- **Any controller or the keyboard**, with separate bindings for walking, driving, flying and the menus, and matching button prompts.
- **Clean sound**, a volume slider for speech, much faster loading, and logos and movies you can skip.
- **Options in the game's own menus**, in the pause menu too. **Extras** has cheats, every level, concept art, models and what the developers left on the disc.
- **USA and Europe**, from your own disc image.

## You need your own copy of the game

No game files are included. On the first start, choose an image of **your own** disc: USA (SCUS-94636) or Europe (SCES-03533, also sold in Australia), as `.cue`/`.bin`. The image is read while you play, so leave it where it is. An `.iso` works too, but has no speech or movies.

## Requirements

- **Windows 10 (1903 or later) or 11, 64-bit**
- **A graphics card with Vulkan 1.3** and a current driver

## Getting started

1. Download `Atlantis_ReSurfaced-v0.1.0-windows-x86_64.zip` and unzip it anywhere.
2. Run `Atlantis.exe` and choose your disc image.

To choose another image later, run `Atlantis.exe --choose`. Windows may show a SmartScreen warning because the program is not signed (More info → Run anyway).

## This is an early version

Every level of both releases runs, but the game **has not been played from start to end** in this form yet, and it has only run on one PC (Windows 11, NVIDIA RTX 2070 SUPER). Keep more than one save. If you have an **AMD or Intel** graphics card, please tell us how it runs, good or bad.

## If something goes wrong

Please attach `log.txt` from `%APPDATA%\Atlantis`, and the `crash-<date>-<time>.txt` beside it if there is one. **Nothing is sent anywhere** by itself. Saves (`saves\card1.mcd`, `card2.mcd`) and `settings.ini` are in the same folder.
