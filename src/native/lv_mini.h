// The five mini-games, translated exactly from the console's code. Each is a level of its own (17 to 21) with its own block of code.
// They look left over: the finished game loads such a level but not the file with the models of its objects, so nothing it makes appears (NeededFiles).
// Nothing here makes drawing packets: words, sprites and counters are drawn by text, hud and draw code of the main program.
#pragma once
#include "native.h"

namespace atl {
void add_lv_mini();                                     // family "lv_mini"

namespace mini {
// Values of the level number (byte 800956ad, Europe 80095a1d) and the block of code each one loads
enum Levels : u32 { CardsLevel = 17, GearsLevel = 18, CookieLevel = 19, WashLevel = 20, ButtonRunLevel = 21 };
enum Blocks : u8 { WashBlock = 11, CookieBlock = 12, ButtonRunBlock = 13, CardsBlock = 14, GearsBlock = 15 };
// The files the games need besides the level's own: models, and for the run its pictures
enum NeededFiles : u32 { WashModels = 0x100000a, CookieModels = 0x1000013, ButtonRunPictures = 0x1000016, CardsModels = 0x1000021, GearsModels = 0x1000027 };
}
}
