// The Extras page: cheats (off again at every start), developer options and the creatures left over on the disc. Plan: docs/JOURNAL.md. The rows are in menu.cpp.
#pragma once
#include "native.h"
#include <string>

namespace atl {
enum Cheat { NoDamage, EndlessLives, AllLevels, AllExtras, Cheats };
extern bool cheat_on[Cheats];
void journal_pad();                                     // every time the pad is read: holds what is switched on
void journal_step();                                    // once a game step in a level
void draw_speed();                                      // with the HUD
bool has_next_checkpoint();
void go_to_next_checkpoint();                           // with the next game step

extern bool lost_creatures;                             // the model viewer shows them instead of its own list
void open_lost_creatures();
void lost_creatures_closed();                           // the viewer's own list comes back
struct LostCreature { u32 file; const char* name; s32 y, away; };
extern const LostCreature lost_creature[3];
void next_movement();

// elsewhere
void camera_nearness(s32 to);                           // camera.cpp: the developers' setting, 1 is the game's own
extern float shown_rate();                              // live.cpp: pictures shown a second
}
