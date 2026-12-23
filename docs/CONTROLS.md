# Controls: design

> Written while the port still ran on psxrecomp, a recompiled copy of the original program. That is gone since 23 December 2026, and with it the switches back to the original
> (`ATLANTIS_ORIGINAL`, `_CHECK`, `_LISTS`, `_BOTH`, `_RENDERER`, F2) and the tools that recorded its pictures. They are still named here where they show how something was proven.

Option C and its default buttons approved by the user on 23 December 2026, with one change: **the stick keeps the game's own range**
(dead zone 48 of 128, walking from 73, running from 89), so that it feels the same. There is no digital mode.

Asked for: any controller directly, no DualShock in between, and bindings to what the player does ("Jump"), not to Cross or Circle.

## What the game has

Play code never reads PlayStation buttons. `process_pad` (rest_system.cpp, ours) turns them into **actions** through one of three tables
(layouts A, B, C at 800888F8) and a fixed table for the menus; everything else reads the result at 80096F18: stick across, up, strength
(0 to 64), actions held, actions new.

| Bit | Action | Layout A |
|---|---|---|
| 0x1, 0x10 | Jump; swim up, leap out of the water | Cross |
| 0x2 | Punch; let go | Square |
| 0x8 | Weapon; dive | Circle |
| 0x4 | Use the item | L1 |
| 0x20 | Look round, aim | R1 |
| 0x40, 0x80 | Turn the camera | L2, R2 |
| 0x100 | Backpack | Select |
| 0x200 | Search, open, talk | Triangle |
| 0x1000 | in vehicles: fire (submarine, flight), go (truck) | Cross |
| 0x2000 | in vehicles: brake (truck) | Square |
| 0x1000 and up | menus: accept, back, start, directions | fixed |

The stick: the first 48 of 128 count as nothing, the last 16 as full (worn DualShocks). Walking starts at a bit over half.

## Options

| | Gain | Cost |
|---|---|---|
| A. As now: a DualShock made from any controller, rebinding its buttons | small | what was asked to go |
| B. As RC Revenge Pro: a virtual pad, with the action shown beside each button | known to work | still buttons underneath |
| C. **Actions directly (recommended)**: SDL3 to actions, written where `process_pad` writes them | no pad in between, free binding | the attract demo and saved sessions keep the old way in |

## C in detail

- One file reads SDL3 itself: every connected controller and the keyboard at once, plugging in and out while playing, rumble on the one used last.
- Four groups, each with its own bindings (asked for by the user): **On Foot**, **Driving** (truck, digger), **Flying / Submarine**, **Menus**. Directions too,
  and an input may be a button, a trigger, a stick direction or a key. In a vehicle an input counts for the vehicle first; what it does not use still
  works as on foot.
- A new binding takes the input away from whoever had it in that group, who gets the old one in return if nothing else is left.
- Arrows, Enter, Escape and Start always work in the menus, so no binding can lock the player out.
- Stick: as a DualShock would send it, then the game's own dead zone. D-pad and keys are a full push. **Dead zone slider** (asked for by the user): the default is the original's; lower, walking starts at a lighter push. Camera on the right stick, with speed and inversion.
- Page Options > Controller: Bindings, Layout (ours, or the original's A, B, C), Vibration, Dead Zone, Camera Speed, Invert Camera X and Y.
- Button pictures follow the controller used last (Xbox, PlayStation, Nintendo, keyboard names).
- Later: light bar, trigger effects, menu haptics, Steam Controller.

Defaults (Xbox names):

| Action | Controller | Keyboard |
|---|---|---|
| Move | left stick, d-pad | W A S D |
| Camera | right stick | left, right arrow |
| Jump, swim up | A | Space |
| Punch | X | left Ctrl |
| Weapon, dive | B | F |
| Search, open, talk | Y | E |
| Look round, aim | LB | Q |
| Use the item | RB | R |
| Backpack | Back | Tab |
| Pause | Start | Esc |
| Truck: go, brake | right and left trigger, also A and X | W, S |
| Submarine, flight: fire | right trigger, also A | Space |

Tests: SDL's virtual controllers only. The game's steps must be the same when the same actions come through the old way and the new.

## Built (23 December 2026)

`src/native/controls.cpp`; `pad.cpp` and `process_pad` take from it. The engine gets no controller at all any more (`SDL_OpenGamepad` is wrapped): its
shortcuts (Select with R1 and so on) sat on our buttons. Settings: `bind_...` (b: controller input, k: key by scancode), `dead_zone`, `camera_speed`,
`invert_x`, `invert_y`. A lower dead zone moves the point where walking starts; the original's is 57 percent.
The engine's pad stays for recorded sessions and tests that press buttons by step: `ATLANTIS_CONTROLS=console`, which gamerun.py sets unless `--direct`.
Unplugging the controller in use pauses the game.

Vibration: the original is timid. An ordinary hit sends 32 of 255 for 0.07 seconds; it also uses it for landing hard, burning, bombs, explosions,
camera shakes and the digger. Walking, punching and shooting send nothing.

Button pictures (`prompts.cpp`): drawn by code in the original's size and 16 colours, over the original ones in the texture memory, and put back for a
PlayStation controller with its usual buttons. They show what is bound: Accept, Back and so on in the menus, Jump, Search and so on while playing.
