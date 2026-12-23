// Controllers and keyboard, read directly through SDL: what the player does ("Jump"), not which PlayStation button. docs/CONTROLS.md
#pragma once
#include "native.h"
#include <string>
union SDL_Event;

namespace atl::controls {
enum Action { Forward, Backward, Left, Right, Jump, Punch, Weapon, Search, Look, Item, Pack, CameraLeft, CameraRight, CameraUp, CameraDown,      // on foot
              Go, Brake, SteerLeft, SteerRight,         // driving: truck, digger
              Fire, FlyUp, FlyDown, FlyLeft, FlyRight,  // submarine, flight
              Accept, Back, MenuUp, MenuDown, MenuLeft, MenuRight, Overwrite, TurnLeft, TurnRight, Actions };
struct Raw { int x, y, right_x, right_y; u32 buttons; };       // sticks: -128 to 127, up and right positive; buttons: for the menus, as the console's bits
enum Style { Keys, Xbox, PlayStation, Nintendo, Steam, SteamFirst };      // Steam: the 2026 controller and the Deck; SteamFirst: the one of 2015

extern bool escape_starts;                               // films and logos: Escape is Start
bool direct();                                          // off: button presses from the tests. ATLANTIS_CONTROLS=console
Raw read();                                             // once a game step
u32 actions(u32 menu_actions);                          // what the bindings make of it, in the game's bits (the table in docs/CONTROLS.md)
int push(Action a);                                     // how far its trigger is pulled, 1 to 256; buttons and keys: 256
bool take_unplugged();                                  // the controller in use has gone; true once
void rumble(u32 small, u32 large);                      // the game's motors, every step
void ask_rumble(int steps, int strength);               // what an event asked for, before the game's own setting: for "Strong"
void forget_rumble();                                   // the game stops all vibration
void menu_sound(u32 id);                                // menu haptics follow the menus' sounds
bool event(const SDL_Event& e);                         // false: not for us
double camera_speed();                                  // 1: the original's

Style style();                                          // of what was used last
std::string bound_to(Action a, bool keyboard);          // the names of its buttons or keys
void listen(Action a);                                  // the next button key or stick direction becomes its binding; Start or Escape: leave it as it is
int listening();                                        // 0, or the action waited for + 1
struct Mark { std::string text; int colour = 1; bool round = false, original = false; std::string name() const { return text + char('0' + colour) + (round ? 'o' : '-'); } };
Mark mark(int which);                                   // what to show for a PlayStation button in the game's texts: 0 Cross, 1 Triangle, 2 Circle, 3 Square, 4 L1, 5 R1
void preset(int which);                                 // 0: ours; 1 to 3: the original's layouts A, B and C. Controllers only
int preset_now();                                       // 4: none of them
void standard_bindings();
}
