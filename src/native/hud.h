// What is shown over the picture, translated exactly: the counters, the backpack, the compass, the movie pieces, messages, questions, the pause and loading screens,
// and the 3D models used as icons. Places on the screen are in the console's 512 x 240 (Europe 256); an icon's distance is its place in the drawing order.
#pragma once
#include "native.h"

namespace atl {
void add_hud();                                         // family "hud"

namespace hud {
// The table of items, 28 bytes each
constexpr u32 ITEM_BYTES = 28, FILE_ = 0, MODEL = 4, MODEL_IN_PACK = 8, USED_BY = 0x0d, ITEM_FLAGS = 0x0e, CAN_RUN_OUT = 0x10, MOST = 0x11, ORDER = 0x12, NAME = 0x14;   // USED_BY: a bit for each character; ORDER: its layer times 100 and its place there
enum ItemFlags : u32 { CanUse = 1, IsWeapon = 0x20, NeedsTrigger = 0x40, GroupA = 0x800, GroupB = 0x1000, GroupC = 0x2000 };       // the lowest five: the lines of its menu
enum Item : s32 { NoItem = -1, Compass = 5, CompassForPlaces = 0x27, CompassForMonsters = 0x3c, CompassTimed = 0x3d };
// What is carried: 20 of {s16 item, u8 how many}, sorted by ORDER
constexpr u32 SLOT_BYTES = 4, HOW_MANY = 2; constexpr s32 SLOTS = 20;
// Two items that make one: {a, b, what they make, what else happens}
constexpr u32 PAIR_BYTES = 16, MAKES = 8, THEN = 12; constexpr u32 PAIRS = 34;

// A model on the backpack screen, 36 bytes. Its place is 22.10 fixed point; with OnScreen it is a point of the screen instead.
constexpr u32 ICON_BYTES = 36, TURN_Y = 0x0c, TURN_X = 0x0e, TURN_Z = 0x10, SEEN = 0x12, ICON_FILE = 0x14, ICON_MODEL = 0x18, ICON_FLAGS = 0x1c, ICON_ITEM = 0x20;
enum IconFlags : u32 { OnScreen = 1 };

// A counter, 32 bytes, and its row in the level's layout, 16 bytes: s16 x, s16 which number, file, picture, colour
constexpr u32 ROW_BYTES = 32, SHOWN = 0, SIDE = 1, AWAY_TO = 2, PAUSE = 3, NUMBER = 4, LINE = 8, HEIGHT = 0x0c, OUT = 0x10, SWING = 0x14, WAIT = 0x18, MESH = 0x1c, LAYOUT_BYTES = 16;
constexpr s32 Gone = 0x80, NoHeight = -0x20000, LineHeight = 307, FirstLine = -742;    // OUT: 0 in place, 0x80 off the screen

// A text: its number, who says it, the letters
constexpr u32 TEXT_BYTES = 36, SPEAKER = 2, LETTERS = 4, HOLDS_GAME = 0x1c, NOT_SKIPPED = 0x20;

s32 carried(s32 item);                                  // how many
bool give(s32 item, s32 count);                         // false when there were too many
s32 take(s32 item, s32 count, bool even_if_kept);       // 1 when none is left
u32 text(u32 id);                                       // where its letters are
}
}
