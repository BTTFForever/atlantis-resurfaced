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
- Page Options > Controller: Bindings, Layout (ours, or the original's A, B, C), Feedback (vibration and so on), Dead Zone, Camera Speed, Invert Camera X and Y.
- Button pictures follow the controller used last (Xbox, PlayStation, Nintendo, keyboard names).
- Light bar, trigger effects, menu haptics, Steam Controller: built for 0.2.0, see below.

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

## Feedback (0.2.0)

`src/native/feedback.cpp`. Page Options > Controller > Feedback: Vibration (`vibration`), Menu Haptics (`menu_haptics`, default Off), Light Bar (`light_bar`, On), Trigger Effects (`trigger_effects`, On).
All of it goes to the controller used last, and none of it changes the game: it only looks.

**Vibration: Strong** (`vibration = 4`; the default stays Medium). The game and its saves know 0 to 3 and get 3. The original scales length and strength by its setting and keeps the strength in one byte, so
its strongest events wrap round: at Medium a heavy blow is weaker than a middling one. Strong takes what the event asked for instead: large motor 35% + 65% x (asked / 500)^0.6, small motor 80% + 20% of the same,
length 4 + 1.2 x asked steps (30 a second), the last third at 60%. Something that goes on (drilling, burning, a shaking camera) starts in full and stays at 60%. Up to four events run at once, the strongest counts.
The small motor of the original is simply on during every event.

| Event (asked steps, strength) | Medium: large motor of 255, time | High | Strong |
|---|---|---|---|
| Light hit, 1 to 3 health (1, 50) | 33, 0.07 s | 50, 0.07 s | 131, 0.17 s |
| Hit, 4 to 6 health (1, 350) | 233, 0.07 s | 94, 0.07 s | 223, 0.17 s |
| Heavy hit, 7 and more (1, 650) | 177, 0.07 s | 138, 0.07 s | 255, 0.17 s |
| Burning floor, falling bomb (2, 200) | 133, 0.07 s | 200, 0.07 s | 185, 0.2 s |
| Explosion (5, 150) | 100, 0.07 s | 150, 0.13 s | 170, 0.33 s |
| Shake in a scene (10, 100) | 66, 0.17 s | 100, 0.3 s | 152, 0.53 s |
| Camera shaking (3, 20), each step | 13 | 20 | 113, then 68 |
| Deadly floor (20, 5) | 3, 0.4 s | 5, 0.63 s | 100, 0.93 s |
| Digger starts (20, 500) | 77, 0.4 s | 244, 0.63 s | 255, 0.93 s |
| Digger drills (1, 500), each step | 77 | 244 | 255, then 153 |

Events away from the camera ask for less, as in the original.

**Menu haptics**: a tick with the menus' own sounds: moving 1 step (33 ms) at 40% of the small motor, accepting and going back 2 steps at 55%. Nothing while Vibration is Off.

**Triggers part of the way** (truck, digger). The trigger bound to Go asks for a speed: the truck's between its slowest and fastest (it never stands still), the digger's between 0 and its most. The brake trigger brakes
the truck that much softer, and sets how fast the digger goes back. From 89% of the way on, and with buttons, sticks and keys, everything is the original's. Measured with a virtual controller: truck 67, 74, 82 and 89 at
35, 51, 71 and 100% (original 60 to 90). Not for submarine and flight: both fly by themselves at one speed, and their only button fires, seven steps between shots, with nothing in between. On foot no action has a half.

**Light bar** (DualSense, DualShock 4): the level's colour (list in `mood()`), the menus blue, dark while paused. Under 40 health it goes to red and at 15 it beats; a hit flashes red, health green, poison is
yellow-green. SDL can not read the colour, and sets its own when it opens the controller; on leaving, the light goes back to that one (blue for the first player).

**Trigger effects** (DualSense), on whichever trigger has the binding: Go a pedal that gets heavier, the brake a firmer one, Go trembles while the digger drills, Fire of submarine and flight has a trigger's break. On foot
only if a trigger is bound to Weapon (break) or Look (light resistance); by default they turn the camera and stay slack. Slack in scenes, menus and pause, when dead, when another window has the focus, with the keyboard in use,
with the setting off, on another controller and at the end. The report's layout is that of SDL's `testcontroller.c` (zlib licence), the modes 0x21, 0x25 and 0x26 as described in Nielk1's TriggerEffectGenerator (MIT). A crash of the game leaves triggers and light
as they were last; switching the controller off and on clears them.

**Steam Controller** (2015 and 2026) and Steam Deck through SDL's own drivers, which are on by default: no SDL hint is needed, and setting one would open real controllers in tests. These controllers type keys and move the mouse until a program stops them. SDL
does that for the 2015 one and the Deck. For the 2026 one it leaves the keys of its buttons on, so the game sends the report that clears them, and gives them back at the end (`ATLANTIS_STEAM_KEYS=on` leaves them alone; after a crash,
reconnect the controller). Grips are L4 R4 L5 R5 (2015: Left Grip, Right Grip) and can be bound, also the clicks of the 2026 pads; the touch sensors of grips and sticks are ignored, else resting a hand would be a press. The right pad
of the 2015 one is its right stick, the left pad its d-pad. SDL gives the 2015 one no vibration.
**While Steam runs, its Desktop Layout can still make the controller a mouse and keyboard in every program Steam did not start.** That is Steam's doing and the game can not stop it: if the mouse moves or letters
are typed while playing, close Steam, choose a layout without mouse and keys for the desktop, or add the game to Steam and start it from there (then it sees Steam's virtual Xbox controller).

Tested with virtual controllers only (`gamerun.py --direct --pad ps5|ps4|steam|steam1`, `squeeze:L,R`; the log lists every vibration, light and effect sent): the truck and digger at several trigger positions, drilling, pause, every row
switched, unplugging, leaving the game, binding a grip while a touch sensor is held. With the settings at their defaults all 13 levels
play the same at every step as before, both regions (Europe's truck level differed once in a thing beside the player and was the same in three repeats). How anything feels nobody has checked. For the player with the real controllers:

1. Feedback > Vibration: go through Low to Strong. Each change buzzes: Strong clearly the longest and firmest?
2. Strong: take a light hit, then a grenade or bomb nearby. Can you tell them apart? Is the light one too much?
3. Drill a rock with the digger on Strong: does it get tiresome? The value to change is the 0.6 in `fades()`.
4. Truck: pull the right trigger half, then fully. Two speeds? Brake lightly and hard.
5. DualSense: right trigger of the truck heavier towards the end, left one firmer; in flight a click before it fires. Does the click come at about the point of the shot?
6. Pause in the truck: both triggers slack at once? Quit the game: slack, light back to blue?
7. Light bar: other colour in each level, red flash on a hit, beating near death. Too bright at night?
8. Do 5 to 7 by cable and by Bluetooth. Vibration must go on when a trigger effect changes (drilling).
9. Menu Haptics On: a tick you feel but do not hear? If nothing is felt, two steps in place of one for moving.
10. Steam Controller with Steam closed: no mouse movement and no typing while playing; after quitting it is a mouse and keyboard again. Then once with Steam running.
