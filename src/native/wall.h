// The stone pictures of the wall round the menus.
#pragma once
#include "native.h"
namespace atl {
const u8* disc_sectors(u32 first, u32 count);           // file.cpp: of the game's files, null if they can't be read
void wall_pictures(u32 (*sector_of)(u32 number));       // once the list of files is there
}
