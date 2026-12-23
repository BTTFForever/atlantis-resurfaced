// What the controller gives back: vibration, light bar, trigger effects. docs/CONTROLS.md
#pragma once
#include "native.h"
struct SDL_Gamepad;

namespace atl::controls {
enum Pull { Slack, Pedal, BrakePedal, Grinds, Gun, Aim };   // how a trigger feels
struct Moment { SDL_Gamepad* pad; bool typing; Pull left, right; };      // the controller used last, whether the keyboard was used after it, and what its triggers do now

void feel(const Moment& m);                             // once a game step, after the input was read
void shake(SDL_Gamepad* pad, u32 small, u32 large);     // the game's two motors, 0 to 255; nothing: no controller to shake
void give_back(SDL_Gamepad* pad);                       // slack triggers, still motors, the light as SDL sets it: before the controller is closed or another one is used
}
