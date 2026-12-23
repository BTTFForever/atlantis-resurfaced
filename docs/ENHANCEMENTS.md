# Enhancements: RC Revenge Pro: Re-Amped compared with this port

Asked for by the user, 22 December 2026. Source: RC Revenge Pro's README, docs/DISPLAY.md, AUDIO.md, CONTROLS.md and its commit list. Designs are
reused, code is not (licences). Status here: **Done**, **Part**, **Planned** (already decided), **New** (fits, not in the plan before this list), **No** (doesn't fit).

## Picture
| RC Revenge Pro | Atlantis | Notes |
|---|---|---|
| Native Vulkan renderer, the default | Done | The only one: no emulated graphics chip underneath |
| Fallback when Vulkan can't start | No | The game says so and ends; there is no other renderer |
| Resolution follows the window or monitor | Done | Drawn at the window's exact size |
| Widescreen 4:3, 16:9, 16:10, 21:9, Auto up to 32:9 | Done | |
| Shapes higher than 4:3 (5:4, 3:4, 9:16, any window down to 9:21) | Done | Same zoom, more above and below |
| HUD pinned to its corners, menus in shape, movies 4:3 | Done | With the "Stretched" choice |
| HUD scale, menu scale 1.0x to 0.5x | Done | HUD, message boxes, pause menu, main menu; not the blackboard pages |
| Anti-aliasing Off, FXAA, 2x, 4x | Done | In the settings file until the menus exist |
| Steps down by itself on a slow graphics card | Done | Tried only with a pretended slow card |
| World texture filter: Original, Nearest, Anisotropic 2x to 16x | Done | Plus plain smooth filtering, and effects apart (speckled smoke and fire); in the settings file until the menus exist |
| Text and HUD filter: Original, Sharp, Nearest | Done | Original is this game's nearest, so the third choice is Smooth |
| Frame rate 60 to 240, or the screen's | Done, the screen's by default | This game draws about 30 pictures a second (Europe 25), so it gains more than RC did |
| Smooth motion between game steps | Part | Camera, scenery, characters, effects, 3D HUD icons; cuts stay sharp. Still in steps: moving textures, lights, 2D HUD |
| V-Sync Off, On, Adaptive; variable refresh | Done | Not yet seen on a variable refresh screen |
| Window, borderless fullscreen, F11 | Done | Remembers the choice and the window's size |
| No black border | New | To check: whether this game leaves an unpainted edge |
| Exact positions for camera, particles, shadows | Part | Levels, models and effects have exact corners; the camera itself is not done |
| Work moved to the graphics card | Later | Only if speed needs it |
| Split screen, two-player countdown | No | One-player game |
| - | Done | Only here: steady geometry and straight textures (PS1 wobble), full detail (levels, characters, objects) and smooth fog in the distance |

## Controls
| RC Revenge Pro | Atlantis | Notes |
|---|---|---|
| Gamepads through SDL3, hot-plugging, rumble | Done | docs/CONTROLS.md; tested with virtual controllers and the user's own |
| Keyboard and full rebinding in the game's menus | Done | on foot, driving, flying and submarine, menus |
| Menus keep a standard layout whatever is bound | Other | the user wanted them bindable too; arrows, Enter, Escape and Start always work |
| Button prompts that match the controller | Done | prompts.cpp: Xbox, PlayStation, Nintendo, keyboard; they show what is bound |
| Analog triggers | Done | Truck and digger; submarine and flight have nothing in between. docs/CONTROLS.md, Feedback |
| Light bar: state of the game in colour | Done | Health, damage, level mood |
| DualSense adaptive triggers | Done | Vehicles; on foot if a trigger is bound to Weapon or Look |
| Menu haptics | Done | Off by default |
| - | Done | "Strong" vibration: longer, firmer pulses. The game's own are weak: a usual hit is 32 of 255 for 0.07 s |
| Steam Controller: no mouse mode, sounds through the pads | Part | No mouse mode, grips and pad clicks bindable; no sounds through the pads |
| - | Done | Only here: camera speed and inversion, dead zone slider |

## Sound
| RC Revenge Pro | Atlantis | Notes |
|---|---|---|
| Native sound driver and mixer | Done | docs/SOUND.md |
| SDL3 output, less delay | Done | |
| Audio latency Normal or Low | Done | Options, Sound; how much it gains depends on the device |
| Follows the Windows output device | Done | |
| Volume sliders in the pause menu | Done | with one for speech |

## Game, menus and saves
| RC Revenge Pro | Atlantis | Notes |
|---|---|---|
| Display, Graphics and Controls pages in the main and pause menus | Done | docs/OPTIONS.md |
| Changes apply at once, kept in settings.ini | Done | |
| Cheats as separate switches, never saved | Done | Options, Extras |
| Hidden developer menus and switches | Done | Options, Extras; also three unused creatures |
| Safer saves | Done | Memory card images, written whole or not at all |
| Quit Game with "Are you sure?" | Done | Main menu |
| Movies can be skipped, Back works in the pause menu | Part | Every movie skips at once. Opening logos: X skips one, Start skips all (Space or Enter, Escape) |
| Loading screens Fast or at least 2 seconds | Done | Fast by default |
| No display sleep while playing | Done | Until nothing has been pressed for 10 minutes |
| Bug fixes in the original game | As found | |
| Up to 8 cars, track editor, championships | No | |

## Program
| RC Revenge Pro | Atlantis | Notes |
|---|---|---|
| USA and Europe from the player's own disc | Done | The first start asks with Windows' own window |
| Separate launcher | No | The user wants the game to start as itself |
| Icon from the game | Done | The golden spiral, made from the player's disc |
| Crash report file | Done | crash-<date>-<time>.txt beside the settings |
| Release zip with licences and notices | Done | tools/release; publishing only with the user's OK |
| All game code native, checked against the original | Done | PLAN.md |

## Order
Decided: texture filters, anti-aliasing and the other display settings (done), then the menu code with its Options pages, then the remaining game code by stage.
Frame rate with smooth motion needs our drawing (done) and the positions of everything that moves; it is the largest single piece here.
