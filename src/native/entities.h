// The things in a level, translated exactly: how they are made and removed, where the level places them and how changes to that are kept,
// when they come and go around the player, the signals they send each other, triggers, the lists they are in, and the update of a step.
// Units: positions and speeds are 22.10 fixed point, a level's placements are whole units, angles 4096 a turn.
#pragma once
#include "maths.h"

namespace atl {
void add_entities();                                    // family "entities"

namespace entities {
// Entity, 172 bytes. The blocks it can have, each only if its bit is set in PARTS: script state, body, mind, control, how the level placed it,
// scratch words, its place on a path, a place alone (for things without a body), two more, changing colours. HANDLER: a function of its own.
constexpr u32 FLAGS = 0, FLAGS2 = 4, FIRST_PART = 8, SCRIPT = 8, BODY = 0x0c, MIND = 0x10, CONTROL = 0x14, PLACED = 0x18, SCRATCH = 0x1c, ROUTE = 0x20, SPOT = 0x24, HANDLER = 0x34, OWNER = 0x38,
              LINKS = 0x3c, IN_LISTS = 0x9c, LISTED = 0x9e, LISTED_BEFORE = 0xa0, HAS_PARTS = 0xa2, PARTS = 0xa4, CLASS = 0xa6, KIND = 0xa7, CHECK_IN = 0xa8, FAR_CHECKS = 0xa9, SOUNDS = 0xaa, ENTITY_BYTES = 172, PART_COUNT = 11;
enum Flags : u32 {
    Falls = 4, HasHandler = 0x10, Works = 0x20, JustMade = 0x100, Finished = 0x200, WasHurt = 0x400, NeedsFloor = 0x800, HasSounds = 0x4000000, Thinks = 0x20000,
    Slows = 0x800000, Moves = 0x2000000, OwnsOthers = 0x10000000, OwnsParticles = 0x20000000, Carried = 0x40000000,
};
enum Flags2 : u32 {
    TripsTriggers = 8, KeepsSection = 0x800, NotUsedUp = 0x1000, NeverSuspended = 0x8000, NeverLeaves = 0x10000, SuspendedOutOfSight = 0x200000, KeepsTurning = 0x400000, SeesFromPlacement = 0x800000, ColoursChange = 0x40000000,
};
enum Class : u8 { Player_ = 1, Monster = 2, Camera_ = 3, Object = 4, Trigger = 5 };
enum Parts : u32 { HasPlacement = 0x10, HasRoute = 0x40, HasSpot = 0x80, HasColours = 0x400 };
// The twelve lists: bit n of LISTED puts an entity on list n; its links are at LINKS + n * 8: the one before, the next.
enum List : u32 { Everything = 0, Active = 1, Shaded = 2, Characters = 5, Platforms = 6, Riders = 7, Triggers = 8, Suspended = 9, Extras = 11, ListCount = 12 };
constexpr u32 bit(List n) { return 1u << n; }

// Script state: the animation now, the last one and the one wanted next
constexpr u32 NOW = 4, PREVIOUS = 8, WANTED = 0x0c, FRAME = 0x28;
// Body: +0 position, +0xc position a step ago
constexpr u32 BEFORE = 0x0c, SPEED = 0x18, MOVED = 0x24, ROLL = 0x28, PITCH = 0x2a, HEADING = 0x2c, ROLL_SPEED = 0x30, PITCH_SPEED = 0x34, TURN = 0x38, GRAVITY = 0x44, SCALE = 0x48, TINT = 0x50, FILE_ = 0x58, MODEL = 0x64,
              DRAG = 0x66, HEALTH = 0x68, OPACITY = 0x6a, SECTION = 0x6c, DAMAGE = 0x6e, GROUND = 0x77, STEP = 0x7a, SHADOW = 0x80, STANDS_ON = 0x94, SIZE = 0xa8, CENTRE = 0xaa;
constexpr u32 SPOT_ANGLES = 0x0c;                       // the place of a thing without a body: +0 position, then angles
constexpr u32 ROUTE_BYTES = 100, PATH = 0x5c, POINT = 0x60;

// A placement of the level, unpacked; an entity keeps a copy with its own state behind it (from STATE on). Height comes before y here.
constexpr u32 X = 0, HEIGHT = 4, Y = 8, STORED = 0x0c, SORT = 0x0e, OPTIONS = 0x10, LINK1 = 0x12, WHAT = 0x1a, VALUE_A = 0x1c, VALUE_B = 0x1e, VALUE_C = 0x20, VALUE_D = 0x22, COUNTDOWN = 0x24, SIGNAL = 0x26, ANGLES = 0x2a, PICTURE = 0x30,
              PATH_NUMBER = 0x32, PATH_POINT = 0x34, KEPT = 0x36, PLACEMENT_BYTES = 0x38, STATE = 0x38, NEXT_STATE = 0x3c, NUMBER = 0x44, DELAY = 0x46, INSIDE = 0x4c;
enum Options : u32 {
    NotWritten = 1, StaysAwake = 2, StaysHere = 4, FiresAtOnce = 8, FiresWhenGone = 0x10, FiresAlways = 0x20, SwitchedOff = 0x40, ComesBack = 0x80, SeenFromAfar = 0x100, Cancelled = 0x200, OnPath = 0x400, WaitsOutOfSight = 0x4000,
};
enum State : u32 { Sleeps = 2, Ends = 4, PassesOn = 0x40, SwitchOff = 0x80 };        // what a signal does
// The level's own record: flags (which numbers follow), three packed coordinates of 16 bits, their lowest 5 bits together, the sort, then the numbers the flags name.
enum Stored : u32 { HasPicture = 0x8001, HasOptions = 2, HasAngles = 0x400 };
// Its row in the table of placements, 20 bytes
constexpr u32 RECORD = 0, MADE = 4, LAST_STATE = 8, ROW_FLAGS = 0x0c, RANGE = 0x0e, ROW_SECTION = 0x10, ROW_KEPT = 0x11, ROW_BYTES = 20;
enum RowFlags : u32 { Present = 1, UsedUp = 2, StaysPut = 4, WasFar = 8 };           // StaysPut: its position and path are not written back

void unpack(u32 record, u32 to, u32 row);
void write_back(u32 record, u32 from, u32 row);
void relink(u32 entity);
u32 create(math::Vector at, u32 which_class, u32 kind, u32 placement, s32 section);  // placement 0: none; section -1: look for it. 0: no room
}
}
