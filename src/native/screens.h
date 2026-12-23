// Views and their depth lists, drawing memory, the two screen buffers, the places of textures and palettes in video memory, moving
// textures, fades and colour cycles, translated exactly. Sony's graphics library is still called at its own addresses (draw.cpp listens there).
#pragma once
#include "native.h"

namespace atl {
void add_screens();                                     // family "screens"

namespace screens {
// View, 80 bytes. Four of them, always drawn in this order: CLEAR (behind everything), WORLD, FRONT (menus, HUD, text, fade), DEBUG.
constexpr u32 NAME = 0, VIEW_W = 4, VIEW_H = 6, CENTRE_X = 8, CENTRE_Y = 0x0a, WINDOW = 0x10, DEEP = 0x18, BACK = 0x1c, FADE = 0x1f, VIEW_FLAGS = 0x20, SELECTED = 0x21, SCALE_X = 0x22, SCALE_Y = 0x24,
              TEXT_X = 0x30, TEXT_Y = 0x32, TEXT_FAR = 0x34, NEXT_VIEW = 0x40, TABLE = 0x44, TABLE_END = 0x48, TABLES = 0x4c, VIEW_BYTES = 80;     // WINDOW: x, y, width, height. BACK: r, g, b. TABLE: the depth list of the picture being made
enum ViewFlags : u32 { ClearsWindow = 1, Dithers = 2, DrawsOnScreen = 4, IsDrawn = 8, SkipsEmpty = 0x10 };
// What TABLES points to: two drawing environments, then how long a depth list is, then two of them
constexpr u32 ENVIRONMENT = 0x5c, TABLE_LENGTH = 0xb8, FIRST_TABLE = 0xbc;
// Sony's drawing environment: window, offset, texture window, page, dithering, drawing while shown, clearing, colour, and the packet made from it
constexpr u32 ENV_OFFSET = 8, ENV_DITHERS = 0x16, ENV_ON_SCREEN = 0x17, ENV_CLEARS = 0x18, ENV_BACK = 0x19, ENV_PACKET = 0x1c;
constexpr s32 Wide = 512, High = at(240, 256);
constexpr u32 ClearView = at(0x8008a254, 0x8008a5c4), WorldView = ClearView + VIEW_BYTES, FrontView = WorldView + VIEW_BYTES;
constexpr u32 PRIMITIVE_BYTES = 40, SPARE_BYTES = 0x280;   // drawing memory is counted in textured four-cornered shapes; sixteen are kept back

// A file's textures. The header: how many textures, blocks, pieces, palettes; what moves; how many object animations; four offsets, each from itself.
constexpr u32 TEXTURES = 0, BLOCKS = 2, PIECES = 4, PALETTES = 6, MOVING = 8, OBJECT_FRAMES = 0x0a, BLOCKS_AT = 0x0c, PALETTES_AT = 0x10, PIECES_AT = 0x14, OBJECT_FRAMES_AT = 0x18, FIRST_TEXTURE = 0x1c;
enum Moving : u32 { SomeScroll = 1, SomeHaveFrames = 2 };
// Texture, 24 bytes. A frame of it is a piece.
constexpr u32 ID = 0, TEXTURE_FLAGS = 4, TEXTURE_KIND = 6, FIRST_PIECE = 8, PIECE_NOW = 0x0a, WIDTH = 0x0c, HEIGHT = 0x0e, FRAMES = 0x10, FRAME_SPEED = 0x11, SCROLL_SPEED = 0x12, SCROLL_TO = 0x13,
              PALETTE_ROWS = 0x14, FIRST_COLOUR = 0x15, TEXTURE_BYTES = 24;
enum : u32 { StandsStill = 0x10, CyclesColours = 4, ScrollsTo = 0xff };       // of TEXTURE_FLAGS, TEXTURE_KIND and SCROLL_SPEED
// Piece, 16 bytes: corner in the page and page number, for near and far; the block of each; how far each has scrolled; palette (0: not loaded), bank
constexpr u32 NEAR = 0, FAR = 4, PIECE_BLOCK = 8, SCROLLED = 0x0a, PIECE_PALETTE = 0x0c, HALF_SPACING = 0x0e, PIECE_BANK = 0x0f, PIECE_BYTES = 16;
// Block, 16 bytes: a rectangle of video memory. Place, page number, corner in the page; which of the 16 areas and which part of it (0xffff: none); bank
constexpr u32 BLOCK_PLACE = 0, BLOCK_PAGE = 4, BLOCK_CORNER = 6, BLOCK_AREA = 8, BLOCK_PART = 0x0a, BLOCK_BANK = 0x0c, BLOCK_BYTES = 16;
// Palette, 8 bytes: the packet's number for it; which row and which sixteenths of it (0: not its own); bank
constexpr u32 PALETTE_NUMBER = 0, PALETTE_ROW = 2, PALETTE_PARTS = 4, PALETTE_BANK = 6, PALETTE_BYTES = 8;
// What the two allocators fill in: rectangle, then for a block page, corner, area, part; for a palette number, row, parts
constexpr u32 PLACE_PAGE = 8, PLACE_CORNER = 0x0a, PLACE_AREA = 0x0c, PLACE_PART = 0x0e, PLACE_NUMBER = 8, PLACE_ROW = 0x0a, PLACE_PARTS = 0x0c;

bool view_create(u32 view);
bool view_select(u32 view);
void view_set_borders(u32 view, s32 across, s32 down);
void view_set_fade(u32 view, u32 dark);                 // 255: black
void reset_primitive_memory();
u32 texture_index(u32 file, u32 id);                    // id: 0x05...... or already the index; -1 no file, -2 not in it
u32 find_texture(u32 file, u32 id);                     // 0: not there
bool allocate_texture_space(u32 bytes_wide, u32 high, u32 depth, bool empty_too, u32 out);    // depth: 0, 1, 2 for 4, 8 and 16 bits a point
bool allocate_palette(u32 colours, u32 out);
}
}
