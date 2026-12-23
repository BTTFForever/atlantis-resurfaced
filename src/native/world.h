// The level map, translated exactly: zones, sections, which of them can be seen through the doorways, and the drawing of the world.
// Units: level data and the numbers of the view are whole units, the camera's place is 1024 to a unit. "Linked": an offset counted from its own place.
#pragma once
#include "native.h"

namespace atl {
void add_world();                                       // family "world"

namespace world {
// Two level maps can be there at once, 16 bytes each: the file, its map (below), the states of the sections (10 bytes each), a number for the caller.
constexpr u32 WORLDS = at(0x800967a0, 0x80096b20), MAP = WORLDS + 4, STATES = WORLDS + 8, OWNER = 12, WORLD_BYTES = 16, MOST_WORLDS = 2;

// The map: +0 how many sections, +2 how many zones, +4 tree of planes, +8 zones, +0x14 markers (all linked), then the sections' records.
constexpr u32 ZONE_COUNT = 2, PLANES = 4, ZONES = 8, MARKERS = 0x14, RECORDS = 0x2c, RECORD_BYTES = 0x1c, PLANE_BYTES = 0x14, ZONE_BYTES = 0x20, MARKER_BYTES = 0x1c;
// Record of a section: +0 its data in memory (0: not there), +4 where the data starts in the file, +8 its doorways (linked), +0xc its zone, +0xe the bank it is loaded with (0: always there)
constexpr u32 STARTS = 4, DOORWAYS = 8, OF_ZONE = 0x0c, BANK = 0x0e;
// The level's file: +0x34 the map (linked), then a record of 20 bytes for each bank
constexpr u32 FILE_DATA = 4, FILE_MAP = 0x34, BANKS = 0x48, BANK_BYTES = 0x14, BANK_START = 4, BANK_MEMORY = 0x0c, BANK_STATE = 0x12;
enum : u32 { BankLoaded = 2 };

// Zone: +6 twice the distance to which it is drawn (bit 0: a flag of its own), +8 where the plain version of its meshes takes over
constexpr u32 FAR_END = 6, NEAR_END = 8, LIGHT = 0x0a, SKY_HEIGHT = 0x0c, ZONE_FLAGS = 0x0f, SKY = 0x10, BACKGROUND = 0x14;     // SKY: number of a model, 0xffff none
enum ZoneFlags : u8 { Weather = 1, FarFlag = 8 };

// Section data: linked tables. MESH_BOXES: boxes of 16 bytes with the number of a mesh. SHOWN: numbers of those boxes, up to 0xffff. FRAMES: rectangles that hide what is beyond them.
constexpr u32 MESH_BOXES = 8, BOX_TREE = 0x0c, SHOWN = 0x10, ANIMATED = 0x14, MESHES = 0x18, OBJECTS = 0x20, FRAMES = 0x24, ORIGIN = 0x30;
constexpr u32 FRAME_BYTES = 0x3c, FRAME_WINDOW = 0x30, FRAME_DEPTH = 0x38, OBJECT_BYTES = 0x20, DOORWAY_BYTES = 0x40, CORNERS = 8;

// State of a section: how many doorways away it is seen (0 not seen, below 0 looked at and not visible), a flag, and the window it is seen through
constexpr u32 STATE_BYTES = 10, SEEN_AT = 0, WINDOW = 2; enum : u32 { Loaded = 0x100, LoadedBits = 0xf00 };
// Doorway: +0 the section behind it, +2 the same while it is open, -2 while it is closed; -1 ends the list
enum : s32 { Closed = -2, End = -1 };

// Object that stands still in a section, 32 bytes
constexpr u32 PLACE = 4, TILT = 0x10, HEADING = 0x14, OBJECT_FLAGS = 0x16, CENTRE = 0x1a, RADIUS = 0x1c, MODEL = 0x1e; enum ObjectFlags : u32 { OneMesh = 1, OwnPicture = 4 };

// Mesh: +0 flags, +0xc its corners and +0x1c how they move (linked), the next one to draw close by and far away
constexpr u32 VERTICES = 0x0c, MOVEMENTS = 0x1c, NEXT_NEAR = 0x24, NEXT_FAR = 0x28;
enum MeshFlags : u32 { HasFar = 8, NearAndFar = 0xc, LitByLamps = 0x200, OwnLight = 0x1000, Lit = 0x2000 };

// Scratchpad words by which the drawing functions talk to each other
constexpr u32 NOW_FILE = 0x1f800004, NOW_DATA = 0x1f800008, NOW_TINT = 0x1f800014, OBJECT_ORDER = 0x1f80002c, DRAW_ORDER = 0x1f800034, NOW_WINDOW = 0x1f800040, NOW_NEAR_END = 0x1f800050, NOW_FAR_END = 0x1f800052;
}
}
