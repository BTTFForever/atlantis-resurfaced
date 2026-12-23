// The screen side of the game, translated exactly from the console's code. The names and layouts are in screens.h.
// Sony's library and code of other parts is called with guest(), in the original's order: it sees the same memory at each call.
#include "screens.h"
#include "calls.h"
#include "draw.h"
#include <algorithm>

namespace atl {
namespace screens {
namespace {
constexpr u32 FirstView = at(0x80096014, 0x80096380), ViewNow = at(0x80096018, 0x80096384), ListsRun = at(0x8009601c, 0x80096388), TableNow = at(0x80096020, 0x8009638c);       // ListsRun: 0 while the pause menu keeps its background
constexpr u32 PictureDrawn = at(0x80095c1a, 0x80095f8a), MovieDepth = at(0x80095c1b, 0x80095f8b), Page = at(0x800964c8, 0x8009684c), Clock = at(0x80095c0c, 0x80095f7c);      // Page: the buffer drawn into, 0 or 1. Clock: pictures
#ifdef ATLANTIS_EU
constexpr u32 ScreenX = 0x80099242, ScreenY = 0x80099243;                              // of the saved options: where the picture sits on the television
#endif
constexpr u32 Next = at(0x80096c48, 0x80096fc8), Limit = at(0x80096b58, 0x80096ed8), Start = at(0x80096b80, 0x80096f00), Memory = at(0x800964d0, 0x80096854), Primitives = at(0x800964ca, 0x8009684e),
              MostUsed = at(0x800964cc, 0x80096850), Undrawn = at(0x800963e0, 0x80096764), OverflowText = at(0x8009641c, 0x800967a0);       // Undrawn: this game step is not drawn
constexpr u32 FadeSpeed = at(0x800964d4, 0x80096858), FadeDark = at(0x800964d6, 0x8009685a);
constexpr u32 AreasUsed = at(0x80096b08, 0x80096e88), AreaOrder = at(0x80096b00, 0x80096e80), OrderList = at(0x8009645c, 0x800967e0), PartShapes = at(0x8008c6dc, 0x8008ca4c), PaletteRowsUsed = at(0x80096a80, 0x80096e00);
constexpr u32 DitherPalette = at(0x80096af0, 0x80096e70), GreyPalette = at(0x80096ae0, 0x80096e60), FlatPalettes = at(0x80096ac0, 0x80096e40), FlatColours = at(0x8009647c, 0x80096800), DitherRow = at(0x8009649c, 0x80096820);
constexpr u32 ClearRect = at(0x800964ac, 0x80096830), CopyRect = at(0x800964b4, 0x80096838);
constexpr u32 Borrowed = at(0x80095f48, 0x800962b4), OutsideTables = at(0x80095f0c, 0x80096278), NoMemoryText = at(0x80095f1c, 0x80096288);  // Borrowed: rectangle of the screen that scrolling used as a buffer
constexpr u32 CycleTables = at(0x80095668, 0x800959d8);
constexpr u32 ListScratch = 0x1f800020;                 // the current view's list, for the drawing code

constexpr u32 allocate_memory = at(0x80069aac, 0x80069da8), free_memory_by_tag = at(0x80069cd4, 0x80069fd0), error_print = at(0x800699e8, 0x80069ce4), debug_print = at(0x80044c5c, 0x80044e1c),
              for_each_loaded_file = at(0x800442a0, 0x80044460), animate_file_at = at(0x80044030, 0x800441f0), run_colour_effects = at(0x800499a8, 0x80049b68), view_draw_fade = at(0x800510d4, 0x800512a4),
              load_queue_update = at(0x80067d84, 0x8006805c);
constexpr u32 VSync = at(0x8006fd98, 0x80070094), DrawSync = at(0x8006be28, 0x8006c124), SetDispMask = at(0x8006bd90, 0x8006c08c), SetDefDispEnv = at(0x8006e204, 0x8006e500), PutDispEnv = at(0x8006c3ec, 0x8006c6e8),
              SetDrawEnv = at(0x8006c8e4, 0x8006cbe0), ClearOTagR = at(0x8006c1b4, 0x8006c4b0), DrawOTag = at(0x8006c2bc, 0x8006c5b8), LoadImage = at(0x8006c03c, 0x8006c338),
              ClearImage = at(0x8006bfac, 0x8006c2a8), MoveImage = at(0x8006c0fc, 0x8006c3f8), InitGeom = at(0x8006e2ac, 0x8006e5a8), SetGeomOffset = at(0x8006ec34, 0x8006ef30), SetGeomScreen = at(0x8006ec54, 0x8006ef50);

s32 half(u32 a) { return s16(r16(a)); }
s32 byte(u32 a) { return s8(r8(a)); }
u32 page() { return u32(byte(Page)); }
struct Block {                                          // room on the game's stack, for what the library reads or writes
    explicit Block(u32 bytes) : before(cpu->gpr[29]) { cpu->gpr[29] -= bytes; }
    ~Block() { cpu->gpr[29] = before; }
    Block(const Block&) = delete; Block& operator=(const Block&) = delete;
    u32 operator+(u32 offset) const { return cpu->gpr[29] + offset; }
private:
    u32 before;
};
u32 call(u32 fn, u32 a, u32 b, u32 c, u32 d, u32 fifth) { w32(cpu->gpr[29] - 0x10, fifth); return guest(fn, a, b, c, d); }     // the fifth argument goes where guest() will leave it
u32 stacked(int i) { return r32(cpu->gpr[29] + u32(i) * 4); }                                // an argument after the fourth
void copy_halves(u32 to, u32 from, u32 count) { for (u32 i = 0; i < count; ++i) w16(to + i * 2, r16(from + i * 2)); }
void set_rect(u32 a, u32 x, u32 y, u32 w, u32 h) { w16(a, x); w16(a + 2, y); w16(a + 4, w); w16(a + 6, h); }
}

// ---- All that makes packets or touches depth lists. A list is an array of links; each entry leads to the one before it, so the last entry is
// drawn first. A packet is put behind the entry it is given.
namespace {
void list_clear(u32 table, u32 length) { to::ClearOTagR(table, length); }
void list_send(u32 last, u32 environment) { put_settings(last, environment + ENV_PACKET); to::DrawOTag(last); }      // the window and offset come first, then everything from the far end
}

// Copies a rectangle of video memory to x, y before the current view is drawn; place 1 is the very first. The far left corner of the screen buffer
// serves as a buffer for scrolling textures, so its size is noted and animate_all_files puts the picture there right again.
static void queue_copy(u32 rect, u32 x, u32 y, u32 place) {
    constexpr u32 ForgetTextures = 0x01000000, CopyRectangle = 0x80000000;                  // the graphics chip may still hold the old picture
    if (!room()) return;
    if (r16(rect + 4) && r16(rect + 6)) put(r32(r32(ViewNow) + TABLE) + (r16(r32(ViewNow) + DEEP) - place) * 4, {ForgetTextures, CopyRectangle, r32(rect), y << 16 | (x & 0xffff), r32(rect + 4)});
    for (u32 i : {4u, 6u}) if (half(Borrowed + i) < half(rect + i)) w16(Borrowed + i, r16(rect + i));
    w16(Borrowed, 0); w16(Borrowed + 2, page() << 8);
}

// ---- Views
static void build_draw_env(u32 view, u32 which) {
    const u32 tables = r32(view + TABLES); if (!tables) return;
    auto scale = [](s32 whole, s32 part) { return part ? u32(whole / part) : 0xffffffffu; };                         // as the console's division does
    w16(view + SCALE_X, scale(Wide * 256, half(view + VIEW_W))); w16(view + SCALE_Y, scale(High * 256, half(view + VIEW_H)));
    const s32 w = half(view + WINDOW + 4), h = half(view + WINDOW + 6), x = std::clamp(half(view + WINDOW), 0, Wide), y = std::clamp(half(view + WINDOW + 2), 0, High);
    const u32 env = tables + which * ENVIRONMENT, top = u32(y) + which * 256;
    set_rect(env, u32(x), top, u32(w < 1 ? 1 : std::min(w, Wide - x)), u32((h < 1 ? 1 : std::min(h, High - y)) - 1));
    w16(env + ENV_OFFSET, u32(x)); w16(env + ENV_OFFSET + 2, top);
    for (u32 i = 0; i < 3; ++i) w8(env + ENV_BACK + i, r8(view + BACK + i));
    const u32 flags = r8(view + VIEW_FLAGS); w8(env + ENV_CLEARS, flags & ClearsWindow); w8(env + ENV_ON_SCREEN, (flags & DrawsOnScreen) / DrawsOnScreen); w8(env + ENV_DITHERS, (flags & Dithers) / Dithers);
    guest(SetDrawEnv, env + ENV_PACKET, env);
}
static void set_table(u32 view, u32 memory, u32 length) {
    const u32 table = memory + length * r32(TableNow) * 4 + FIRST_TABLE; w32(view + TABLE, table); w32(view + TABLE_END, table + r16(view + DEEP) * 4u);
}
static void clear_tables(u32 view) {
    const u32 memory = r32(view + TABLES); if (!memory) return;
    const u32 length = r16(memory + TABLE_LENGTH); list_clear(memory + FIRST_TABLE, length); list_clear(memory + length * 4 + FIRST_TABLE, length);
}
bool view_create(u32 view) {
    const u32 length = r16(view + DEEP) + 1u, memory = guest(allocate_memory, view + TABLES, length * 8 + FIRST_TABLE, 0x0c); if (!memory) return false;
    w16(memory + TABLE_LENGTH, length); set_table(view, memory, length);
    build_draw_env(view, 0); build_draw_env(view, 1);
    list_clear(memory + FIRST_TABLE, length); list_clear(memory + length * 4 + FIRST_TABLE, length);
    to::text_set_font_by_id(view, 0x1000001, 0x5000068); to::text_set_style(view, 9, 8, 0x808080, 0);
    w32(view + NEXT_VIEW, 0);
    u32 link = FirstView; while (r32(link)) link = r32(link) + NEXT_VIEW;                    // at the end: drawn last, in front
    w32(link, view); return true;
}
bool view_select(u32 view) {
    const u32 memory = r32(view + TABLES); w32(ViewNow, view); if (!memory) return false;
    const u32 table = r32(view + TABLE); w8(view + SELECTED, 1); w32(ListScratch, table); w32(ListScratch + 4, r32(view + TABLE_END)); w16(ListScratch + 8, r16(view + DEEP)); return true;
}
// The list just made goes to the graphics chip, and the other one is emptied for the next picture. TableNow has been set to that other one: it has
// the number of the buffer the finished list is drawn into, as the buffers were exchanged a moment ago.
static void begin_frame(u32 view) {
    const u32 memory = r32(view + TABLES); if (!memory) return;
    const u32 length = r16(memory + TABLE_LENGTH), last = r32(view + TABLE) + length * 4 - 4;
    set_table(view, memory, length); list_clear(r32(view + TABLE), length);
    if (r8(view + VIEW_FLAGS) & IsDrawn) { const u32 which = r32(TableNow); build_draw_env(view, which); list_send(last, memory + which * ENVIRONMENT); }
    w8(view + SELECTED, 0); w16(view + TEXT_X, 0); w16(view + TEXT_Y, 0); w16(view + TEXT_FAR, 0x100);
}
// Links the first of a run of empty entries straight to the last. It looks for whole addresses in the links, but ClearOTagR writes them without
// their top byte: on the console it never found any. It is kept as it is until the lists go.
static void shorten_table(u32 table, u32 length) {
    const u32 end = table + length * 4; u32 at = table, first = table;
    do {
        u32 run = 0, last; do { last = at; at += 4; ++run; } while (r32(at) == last);
        if (run >= 5) w32(last, first);
        first = at;
    } while (at < end);
}
static void compact_table(u32 view) {
    if (!r32(view + TABLES) || guest(VSync, 1) - 0x1f0 < 0x12) return;                      // the picture is late: no time left for it
    if (r8(view + VIEW_FLAGS) & SkipsEmpty) shorten_table(r32(view + TABLE), r16(view + DEEP));
}
template <class Each> static void every_view(Each each) { for (u32 v = r32(FirstView); v; v = r32(v + NEXT_VIEW)) each(v); }
static void begin_frames(u32 which) { w32(TableNow, which); every_view(begin_frame); }
static void clear_all_tables() { every_view(clear_tables); }
void view_set_borders(u32 view, s32 across, s32 down) {
    set_rect(view + WINDOW, u32(across), u32(down), u32(Wide) - u32(across) * 2, u32(High) - u32(down) * 2);
    w16(view + CENTRE_X, u32(Wide / 2) - u32(across)); w16(view + CENTRE_Y, u32(High / 2) - u32(down));
}
void view_set_fade(u32 view, u32 dark) { w8(view + FADE, dark); }

// ---- The two buffers and the drawing memory
static void build_display_env(u32 env, u32 drawn_into, u32 width) {                          // shows the buffer that is not drawn into
    call(SetDefDispEnv, env, 0, drawn_into ? 0 : 256, width, High);
#ifdef ATLANTIS_EU
    w16(env + 8, r8(ScreenX)); w16(env + 10, r8(ScreenY));
#else
    w16(env + 8, 0); w16(env + 10, 0);
#endif
    w16(env + 12, 0); w16(env + 14, High); w8(env + 16, 0); w8(env + 17, r8(MovieDepth));
}
void reset_primitive_memory() {                         // half of the memory for each buffer
    if (r8(Undrawn)) return;
    const u32 count = r16(Primitives), next = r32(Next), limit = r32(Limit);
    if (next && limit) {
        const u32 used = count - (limit - next) / PRIMITIVE_BYTES, most = std::max(r32(MostUsed), used); w32(MostUsed, most);
        if (count < most) guest(error_print, 1, OverflowText, most, count);
    }
    const u32 start = r32(Memory) + page() * count * PRIMITIVE_BYTES;
    w32(Next, start); w32(Limit, start + count * PRIMITIVE_BYTES - SPARE_BYTES); w32(Start, start);
}
static void reset_drawing() { to::DrawSync(); guest(VSync, 0); clear_all_tables(); }
static void flip_screen(bool load) {
    if (r8(PictureDrawn)) {
        Block room(0x28); build_display_env(room + 0x10, page(), u32(Wide)); to::PutDispEnv(room + 0x10);
        w8(Page, r8(Page) ^ 1);
    }
    view_select(WorldView); reset_primitive_memory();
    if (load) guest(load_queue_update);                 // while the graphics chip still has work
    if (r8(PictureDrawn)) {
        if (r32(ListsRun)) begin_frames(u32(s32(s8(r8(Page) ^ 1))));
        for (u32 i = 0; i < 3; ++i) w8(WorldView + BACK + i, 0);
    } else clear_all_tables();
    w8(PictureDrawn, 1);
}
static void clear_screen(u32 width) {
    w16(ClearRect + 4, width); w16(CopyRect + 4, width);
    to::DrawSync(); guest(VSync, 0); guest(ClearImage, ClearRect); to::MoveImage(CopyRect, 0, 256); to::DrawSync();
}

// ---- Video memory. The right half, 512 by 512, is 4 by 4 areas of 128 by 128; an area is 8 parts across and 4 down, a bit for each.
// Below the last two areas 32 lines are kept for palettes: 256 colours each, or 16 times 16.
bool allocate_texture_space(u32 bytes_wide, u32 high, u32 depth, bool empty_too, u32 out) {
    bytes_wide &= 0xffff; high &= 0xffff; depth &= 0xffff; if (!high) high = 1;
    const s32 across = s32(bytes_wide + 31) / 32 - 1, shape = across + (s32(high + 31) / 32 - 1) * 8;
    const u32 mask = r32(PartShapes + u32(shape) * 4), order = r32(AreaOrder);
    for (int round = 0; round < 2; ++round) for (u32 i = 0; i < 16; ++i) {                   // first only areas that already have something in them
        const s32 area = byte(order + i); const u32 used = r32(AreasUsed + u32(area) * 4);
        if (used == 0xffff || (!round && !empty_too && !used)) continue;
        for (u32 n = 0; n < 32; ++n) {
            const u32 part = n / 8 * 2 + (n & 6) * 4 + (n & 1);                              // down first, then to the right by two
            if (s32(part) >= 32 - shape || s32(part & 3) > (7 - across & 3) || (used & mask << part)) continue;
            w32(AreasUsed + u32(area) * 4, r32(AreasUsed + u32(area) * 4) | mask << part);
            const u32 x = (part & 7) * 16 + u32(area & 3) * 128 + 512, y = part / 8 * 32 + u32(area / 4) * 128;
            w16(out + PLACE_PART, u32(shape) | part << 8); w16(out + PLACE_AREA, u32(area)); set_rect(out, x, y, bytes_wide / 2, high);
            if (depth < 3) { w16(out + PLACE_PAGE, depth << 7 | (y & 0x100) >> 4 | x >> (6 + depth) << depth | (y & 0x200) << 2); w16(out + PLACE_CORNER, (x << (2 - depth) & 0xff) | y << 8); }
            return true;
        }
    }
    return false;
}
static void free_texture_space(u32 area, u32 part) { const u32 at = AreasUsed + area * 4; w32(at, r32(at) & ~(r32(PartShapes + (part & 0xff) * 4) << (part >> 8 & 31))); }
bool allocate_palette(u32 colours, u32 out) {           // 16, or a whole row for any other number
    for (u32 row = 0; row < 32; ++row) {
        const u32 at = PaletteRowsUsed + row * 2, used = r16(at); u32 place = 0, parts = 0xffff;
        if (colours == 16) { if (used == 0xffff) continue; while (used >> place & 1) ++place; parts = 1u << place; } else if (used) continue;
        w16(at, used | parts); const u32 x = place * 16 + 768, y = row + 480;
        set_rect(out, x, y, colours, 1); w16(out + PLACE_NUMBER, y << 6 | x >> 4); w16(out + PLACE_ROW, row); w16(out + PLACE_PARTS, parts); return true;
    }
    for (u32 i = 0; i < 14; i += 2) w16(out + i, 0);
    return false;
}
static void free_palette(u32 row, u32 parts) { w16(PaletteRowsUsed + row * 2, r16(PaletteRowsUsed + row * 2) & ~parts); }
static u32 grey(u32 v) { return v | v << 5 | v << 10 | 0x8000; }
static void init_vram() {                               // and the palettes that are always there: a dither pattern, a ramp from black to white, two of a single colour
    Block room(0x220); const u32 colours = room + 0x10, place = room + 0x210;
    for (u32 i = 0; i < 16; ++i) w32(AreasUsed + i * 4, i < 14 ? 0 : 0xff000000);           // the last row of the last two areas is for palettes
    for (u32 i = 0; i < 32; ++i) w16(PaletteRowsUsed + i * 2, 0);
    for (u32 i = 0; i < 256; ++i) w16(colours + i * 2, 0);
    w32(AreaOrder, OrderList); to::DrawSync();
    auto load = [&](u32 at) { allocate_palette(256, at); to::LoadImage(at, colours); to::DrawSync(); };
    for (u32 y = 0; y < 16; ++y) for (u32 x = 0; x < 8; ++x) w16(colours + (y * 16 + x + 1) * 2, grey(u32(byte(DitherRow + (x * 2 - y & 15)))));
    load(DitherPalette);
    for (u32 i = 0; i < 256; ++i) w16(colours + i * 2, grey(i >> 3));
    load(GreyPalette);
    for (u32 i = 0; i < 2; ++i) {
        const u32 at = FlatPalettes + i * 14; allocate_palette(16, at); copy_halves(place, at, 7); to::LoadImage(place, FlatColours); to::DrawSync();
        w16(FlatColours, 0xe318);                       // the first colour of the second one shows; of the first it is see-through
    }
}

// ---- Textures of a file
static u32 header_of(u32 file) { const u32 data = r32(file + 4); return data + r32(data + 0x18); }
static bool loaded(u32 file) { return file && s32(r32(file + 4)) < 0; }
static u32 part_of(u32 header, u32 offset) { return header + offset + r32(header + offset); }
u32 texture_index(u32 file, u32 id) {
    if (!loaded(file)) return u32(-1);
    if (id >> 24 != 5) return id;
    const u32 header = header_of(file), count = r16(header + TEXTURES);
    for (u32 i = 0; i < count; ++i) if (r32(header + FIRST_TEXTURE + i * TEXTURE_BYTES) == id) return i;
    return u32(-2);
}
u32 find_texture(u32 file, u32 id) {
    if (!loaded(file)) return 0;
    if (id >> 24 == 5 && s32(id = texture_index(file, id)) < 0) return 0;
    return header_of(file) + FIRST_TEXTURE + id * TEXTURE_BYTES;
}
// A frame's place in video memory, and that of its palette, in points of 16 bits
static bool texture_place(u32 file, u32 id, u32 frame, u32 out, u32 palette_out) {
    if (!loaded(file)) return false;
    const u32 texture = find_texture(file, id), header = header_of(file), piece = part_of(header, PIECES_AT) + (r16(texture + FIRST_PIECE) + (frame & 0xff)) * PIECE_BYTES;
    const u32 place = r32(part_of(header, BLOCKS_AT) + r8(piece + PIECE_BLOCK) * BLOCK_BYTES), corner = r32(piece + NEAR);
    set_rect(out, (place & 0xffc0) + ((corner & 0xff) >> 2), (place >> 16 & 0xff00) + (corner >> 8 & 0xff), r16(texture + WIDTH) >> 2, r16(texture + HEIGHT));
    const u32 palette = r16(piece + PIECE_PALETTE), rows = r8(texture + PALETTE_ROWS); set_rect(palette_out, (palette & 0x3f) << 4, palette >> 6, 16, rows ? rows : 1); return true;
}

// Unpacks a file's or a bank's pictures and palettes into video memory and fills in the tables that say where they are. The stream: four counts, a
// palette for the file's first piece, blocks, palettes, pieces. bank -1: the tables are still outside the file, which is being loaded in parts.
static void download(u32 file, u32 stream, u32 bank) {
    to::DrawSync();
    const Block room(0x90); const u32 block_place = room + 0x18, palette_place = room + 0x28, blocks_left = r16(stream), pieces_left = r16(stream + 2), palettes_left = r16(stream + 4), first_colours = r16(stream + 6);
    u32 from = stream + 8, blocks, palettes, pieces;
    if (bank == u32(-1)) { bank = 0; blocks = r32(OutsideTables); palettes = blocks + 0x1000; pieces = blocks + 0x2000; }
    else { const u32 header = header_of(file); blocks = part_of(header, BLOCKS_AT); palettes = part_of(header, PALETTES_AT); pieces = part_of(header, PIECES_AT); }
    auto keep_palette = [&](u32 palette) { w16(palette + PALETTE_ROW, r16(palette_place + PLACE_ROW)); w16(palette + PALETTE_PARTS, r16(palette_place + PLACE_PARTS)); };
    if (first_colours) {
        if (const u32 parts = r16(palettes + PALETTE_PARTS)) { free_palette(r16(palettes + PALETTE_ROW), parts); w16(palettes + PALETTE_PARTS, 0); }
        if (allocate_palette(256, palette_place)) { w16(palette_place + 4, first_colours); to::LoadImage(palette_place, from); keep_palette(palettes); }
        from += first_colours * 2;
        const u32 x = r16(palette_place), y = r16(palette_place + 2);                        // the first piece shows that palette as a picture
        w16(pieces + PIECE_PALETTE, 1); w32(pieces + NEAR, ((y & 0x100) >> 4 | 0x120 | (x & 0x300) >> 6 | (y & 0x200) << 2) << 16 | (y & 0xff) << 8); w8(pieces + PIECE_BANK, bank);
    }
    u32 buffer = r32(Next); if (!buffer) buffer = r32(Start);                                // unpacks into the drawing memory
    if (!buffer) guest(debug_print, 1, NoMemoryText);
    const u32 end = r32(Limit); u32 to = buffer;
    for (u32 i = 0; i < blocks_left; ++i) {
        const u32 wide = r16(from), high = r16(from + 2), what = r16(from + 4), depth = r16(from + 6), block = blocks + (what & 0xff) * BLOCK_BYTES; from += 8;
        u32 bytes = wide * high, picture = from; bool fits = true;
        if (what >> 8) if (const u32 packed = to::edl_first_size(from)) {                 // 0: not packed after all
            const u32 needed = to::edl_second_size(from); bytes = packed;
            if (to + needed >= end) { to::DrawSync(); to = buffer; fits = to + needed < end; }           // what was there has been sent by now
            if (fits) { to::edl_unpack_to(to, from); picture = to; to += needed; }
        }
        if (fits && allocate_texture_space(wide, high, depth, false, block_place)) {
            to::LoadImage(block_place, picture); w16(block + BLOCK_AREA, r16(block_place + PLACE_AREA)); w16(block + BLOCK_PART, r16(block_place + PLACE_PART));
        } else w16(block + BLOCK_PART, 0xffff);
        w32(block + BLOCK_PLACE, r32(block_place)); w16(block + BLOCK_CORNER, r16(block_place + PLACE_CORNER)); w16(block + BLOCK_BANK, bank); w16(block + BLOCK_PAGE, r16(block_place + PLACE_PAGE));
        from += u32(s32(bytes) / 2) * 2;
    }
    for (u32 i = 0; i < palettes_left; ++i) {
        const u32 what = r16(from), palette = palettes + (what & 0x7fff) * PALETTE_BYTES; from += 2;
        if (what & 0x8000) {
            const u32 colours = r16(from); from += 2;
            if (allocate_palette(colours, palette_place)) { to::LoadImage(palette_place, from); keep_palette(palette); w16(palette + PALETTE_NUMBER, r16(palette_place + PLACE_NUMBER)); }
            from += colours * 2;
        } else {                                        // it is a line of one of the blocks
            const u32 x = r16(from), y = r16(from + 2), block = r16(from + 4); from += 6; w16(palette + PALETTE_ROW, 0); w16(palette + PALETTE_PARTS, 0);
            const u32 place = r32(blocks + block * BLOCK_BYTES); w16(palette + PALETTE_NUMBER, (y + (place >> 16)) << 6 | ((x + (place & 0xffff)) >> 4 & 0x3f));
        }
        w16(palette + PALETTE_BANK, bank);
    }
    for (u32 i = 0; i < pieces_left; ++i, from += 8) {  // number, palette, frame, spacing and "far" bit, block, corner
        const u32 piece = pieces + (r16(from) + r8(from + 3)) * PIECE_BYTES, what = r16(from + 4), number = what >> 8, block = blocks + number * BLOCK_BYTES;
        const u32 corner = ((r8(from + 6) << 1 | r8(from + 7) << 8) + r16(block + BLOCK_CORNER)) | u32(r16(block + BLOCK_PAGE)) << 16;
        const u32 far = what & 1; w8(piece + SCROLLED + far, 0); w32(piece + (far ? FAR : NEAR), corner); w8(piece + PIECE_BLOCK + far, number);
        if (!far) { w8(piece + PIECE_BANK, bank); w16(piece + PIECE_PALETTE, r16(palettes + r8(from + 2) * PALETTE_BYTES + PALETTE_NUMBER)); w8(piece + HALF_SPACING, what >> 1 & 0x7f); }
    }
    w32(file + 0x0c, (r32(file + 0x0c) & 0x70ffffff) | 0x2000000);                           // the file is ready
    to::DrawSync();
}
static void free_textures(u32 file, u32 bank) {         // bank 0: all of it
    const u32 header = header_of(file); auto wanted = [bank](s32 of) { return !bank || u32(of) == bank; };
    u32 block = part_of(header, BLOCKS_AT), palette = part_of(header, PALETTES_AT), piece = part_of(header, PIECES_AT);
    for (u32 i = 0; i < r16(header + BLOCKS); ++i, block += BLOCK_BYTES) if (const u32 part = r16(block + BLOCK_PART); wanted(half(block + BLOCK_BANK)) && part != 0xffff) { free_texture_space(r16(block + BLOCK_AREA), part); w16(block + BLOCK_PART, 0xffff); }
    for (u32 i = 0; i < r16(header + PALETTES); ++i, palette += PALETTE_BYTES) if (const u32 parts = r16(palette + PALETTE_PARTS); wanted(half(palette + PALETTE_BANK)) && parts) { free_palette(r16(palette + PALETTE_ROW), parts); w16(palette + PALETTE_PARTS, 0); }
    for (u32 i = 0; i < r16(header + TEXTURES); ++i, piece += PIECE_BYTES) if (wanted(byte(piece + PIECE_BANK))) w16(piece + PIECE_PALETTE, 0);     // counts textures, not pieces, as the original does
}

// ---- Textures that move. Scrolling goes round within the picture in video memory: the part that leaves at one end is put away in the corner of the
// screen buffer, the rest moves along, and the first part comes back at the other end. Queued last first, as a list is drawn from its end.
static s32 around(s32 v, s32 whole) { v %= whole; return v < 0 ? v + whole : v; }
static void cycle_colours(u32 file, u32 number, u32 texture, u32 piece, u32 speed) {
    Block room(0x68); const u32 rect = room + 0x18, palette = room + 0x28; texture_place(file, number, 0, room + 0x20, palette);
    const s32 wide = half(palette + 4); const u32 still = r8(texture + FIRST_COLOUR) & u32(wide - 1); w16(palette, r16(palette) + still);
    const s32 moving = wide - s32(still), by = around(s8(r32(Clock) * speed >> 2) - s32(r8(piece + SCROLLED)), moving), rest = moving - by;
    w8(piece + SCROLLED, u32((r8(piece + SCROLLED) + by) % moving));
    const u32 x = r16(palette), y = r16(palette + 2), high = r16(palette + 6), sx = u32(half(palette)), sy = u32(half(palette + 2)), corner = page() << 8;
    set_rect(rect, 0, corner, u32(by), high); queue_copy(rect, sx, sy, 1);
    set_rect(rect, x, y, u32(rest), high); queue_copy(rect, sx + u32(by), sy, 1);
    set_rect(rect, x + u32(rest), y, u32(by), high); queue_copy(rect, 0, corner, 1);
}
static void scroll(u32 blocks, u32 texture, u32 piece, u32 speed) {
    Block room(0x68); const u32 rect = room + 0x18, corner = page() << 8;
    for (u32 far = 0; far < 2; ++far) if (const u32 at = r32(piece + far * 4)) {
        const s32 high = r16(texture + HEIGHT) >> far, now = r8(piece + SCROLLED + far), to = speed == ScrollsTo ? s32(r8(texture + SCROLL_TO)) : s8(r32(Clock) * speed >> far);
        if (!high) continue;                            // a texture one line high has no far picture that could scroll: the original would never end here
        const s32 by = around(to - now, high), rest = high - by; if (!by) continue;
        w8(piece + SCROLLED + far, u32((now + by) % high));
        const u32 place = r32(blocks + r8(piece + PIECE_BLOCK + far) * BLOCK_BYTES), x = (place & 0xffc0) + ((at & 0xff) >> 2), y = (place >> 16 & 0xff00) + (at >> 8 & 0xff), wide = r16(texture + WIDTH) >> (far + 2);
        set_rect(rect, 0, corner, wide, u32(by)); queue_copy(rect, x, y + u32(rest), 1);
        set_rect(rect, x, y + u32(by), wide, u32(rest)); queue_copy(rect, u32(s32(s16(x))), y, 1);
        set_rect(rect, x, y, wide, u32(by)); queue_copy(rect, 0, corner, 1);
    }
}
static void animate_textures(u32 file) {
    const u32 header = header_of(file), pieces = part_of(header, PIECES_AT), blocks = part_of(header, BLOCKS_AT), moving = r16(header + MOVING);
    if (moving & (SomeScroll | SomeHaveFrames)) for (u32 i = 0; i < r16(header + TEXTURES); ++i) {
        const u32 texture = header + FIRST_TEXTURE + i * TEXTURE_BYTES, frames = r8(texture + FRAMES), frame_speed = r8(texture + FRAME_SPEED), speed = r8(texture + SCROLL_SPEED);
        if (moving & SomeHaveFrames && frames > 1 && frame_speed) w16(texture + PIECE_NOW, r16(texture + FIRST_PIECE) + (r32(Clock) * frame_speed >> 6) % frames);
        if (!(moving & SomeScroll) || r16(texture + TEXTURE_FLAGS) & StandsStill || !speed) continue;
        const u32 piece = pieces + r16(texture + PIECE_NOW) * PIECE_BYTES; if (!r16(piece + PIECE_PALETTE)) continue;
        if (r8(texture + TEXTURE_KIND) == CyclesColours) cycle_colours(file, i, texture, piece, speed); else scroll(blocks, texture, piece, speed);
    }
    // Object animations: where the first frame is (from here), where the frame of now is, how many, which, bytes of one, speed
    u32 at = header + OBJECT_FRAMES_AT; at += r32(at);
    for (u32 i = 0; i < r16(header + OBJECT_FRAMES); ++i, at += 16) {
        if (const u32 frames = r8(at + 8); frames > 1) w8(at + 9, (r32(Clock) * r8(at + 15) >> 6) % frames);
        w32(at + 4, at + r32(at) + r8(at + 9) * r16(at + 10));
    }
}
static void animate_file(u32 file) {
    if (!loaded(file)) return;
    animate_textures(file);
    if (const u32 data = r32(file + 4), effects = r32(data + 0x34); effects) to::run_colour_effects(data + 0x34 + effects);
}
static void animate_all_files() {
    if (!r32(Next)) return;
    w16(Borrowed + 4, 0); to::for_each_loaded_file(animate_file_at);
    if (!half(Borrowed + 4)) return;
    const u32 x = r16(Borrowed) + 0x80u; w16(Borrowed, x); queue_copy(Borrowed, u32(s16(x) - 0x80), u32(half(Borrowed + 2)), 2);       // what is beside the corner goes over it
}

// ---- Fades of the whole screen, on the front view
static void start_fade(u32 speed, u32 dark) { w8(FadeSpeed, speed); w16(FadeDark, dark); view_set_fade(FrontView, dark); }
static void update_fade() {
    view_select(FrontView);
    if (const s32 speed = byte(FadeSpeed)) {
        const s32 dark = s16(r16(FadeDark) + speed); w16(FadeDark, u32(dark));
        if (dark < 1 || dark > 254) { w8(FadeSpeed, 0); w16(FadeDark, dark < 1 ? 0 : 255); }
        view_set_fade(FrontView, r16(FadeDark));
    }
    // The view behind everything is only wanted when the world leaves something of the screen free.
    const s32 x = half(WorldView + WINDOW), y = half(WorldView + WINDOW + 2); const bool covered = y < 1 && y + half(WorldView + WINDOW + 6) >= High && x < 1 && x + half(WorldView + WINDOW + 4) >= Wide;
    const u32 flags = r8(ClearView + VIEW_FLAGS); w8(ClearView + VIEW_FLAGS, covered ? flags & ~u32(IsDrawn) : flags | IsDrawn);
}

// ---- Colour cycles of an entity: colour now (3 bytes), next (3), how far from one to the other, step, next key. A key: colour, how many keys on
// the next one is (it can lead back), step.
constexpr u32 CYCLE = 0x30, COLOUR_NEXT = 3, WAY = 6, STEP = 8, KEY = 0x0c;
static void take_key(u32 colour, u32 key) { for (u32 i = 0; i < 3; ++i) w8(colour + i, r8(key + i)); }
static void next_key(u32 cycle) {
    const u32 key = r32(cycle + KEY); take_key(cycle, cycle + COLOUR_NEXT); take_key(cycle + COLOUR_NEXT, key);
    w32(cycle + KEY, key + u32(byte(key + 3) * 8)); w16(cycle + STEP, r16(key + 4));
}
static void update_cycle(u32 entity) {
    const u32 cycle = r32(entity + CYCLE), body = r32(entity + 0x0c); const s32 step = half(cycle + STEP);        // it blends by the step, not by the way: exact
    for (u32 i = 0; i < 3; ++i) { const s32 from = r8(cycle + i); w8(body + 0x54 + i, u32(from + ((r8(cycle + COLOUR_NEXT + i) - from) * step >> 10))); }
    const u32 way = r16(cycle + WAY) + r16(cycle + STEP); w16(cycle + WAY, way);
    if (s16(way) >= 0x400) { w16(cycle + WAY, way - 0x400); next_key(cycle); }
}
static void start_cycle(u32 entity, u32 table, s32 first) {
    const u32 cycle = r32(entity + CYCLE), key = r32(CycleTables + table * 4) + u32(first * 8), next = key + u32(byte(key + 3) * 8);
    take_key(cycle, key); w32(cycle + KEY, next); take_key(cycle + COLOUR_NEXT, next); w16(cycle + WAY, 0); w16(cycle + STEP, r16(next + 4));
    update_cycle(entity);
}

// ---- The hooks: arguments in, results out
namespace {
template <void (*F)()> u32 plain() { F(); return 0; }
template <void (*F)(u32)> u32 one() { F(arg(0)); return 0; }
template <void (*F)(u32, u32)> u32 two() { F(arg(0), arg(1)); return 0; }
template <void (*F)(u32, u32, u32)> u32 three() { F(arg(0), arg(1), arg(2)); return 0; }
void display_mask(u32 on) { guest(VSync, 0); to::SetDispMask(on); }
void reset_memory() { to::DrawSync(); to::free_memory_by_tag(u32(-1)); init_vram(); }
void init_projection() { guest(InitGeom); guest(SetGeomOffset, Wide / 2, High / 2); guest(SetGeomScreen, 96); w8(Page, 0); }
void clear_buffers() { clear_screen(u32(Wide)); }
void allocate_primitives() { reset_drawing(); if (!r32(Memory)) guest(allocate_memory, Memory, r16(Primitives) * PRIMITIVE_BYTES * 2, 0x0b); clear_all_tables(); reset_primitive_memory(); }
u32 on_queue_copy() { queue_copy(arg(0), arg(1), arg(2), arg(3)); return 0; }
u32 on_allocate_space() { return allocate_texture_space(arg(0), arg(1), arg(2), arg(3) & 0xffff, stacked(4)); }
u32 on_flip() { flip_screen(arg(0) != 0); return 0; }
}
}

void add_screens() {
    using namespace screens; auto on = [](const char* name, u32 usa, u32 eu, Fn fn) { add("screens", name, at(usa, eu), fn); };
    on("colour_cycle_start", 0x800265d8, 0x80026708, by_table<to::colour_cycle_start>);
    on("colour_cycle_next_key", 0x80026680, 0x800267b0, one<next_key>);
    on("colour_cycle_update", 0x800266e0, 0x80026810, one<update_cycle>);
    on("geo_download_gfx", 0x80042ea4, 0x80043064, three<download>);
    on("free_textures", 0x80043470, 0x80043630, two<free_textures>);
    on("queue_vram_copy", 0x8004399c, 0x80043b5c, on_queue_copy);
    on("animate_textures", 0x80043ad0, 0x80043c90, one<animate_textures>);
    on("animate_file", 0x80044030, 0x800441f0, one<animate_file>);
    on("animate_all_files", 0x800440a8, 0x80044268, plain<animate_all_files>);
    on("texture_vram_rect", 0x8004430c, 0x800444cc, by_table<to::texture_vram_rect>);
    on("find_texture", 0x8004444c, 0x8004460c, by_table<to::find_texture>);
    on("texture_index", 0x800444d8, 0x80044698, by_table<to::texture_index>);
    on("set_display_mask", 0x80050680, 0x80050840, one<display_mask>);
    on("build_display_env", 0x800506b0, 0x80050870, three<build_display_env>);
    on("view_build_draw_env", 0x80050aa0, 0x80050c74, two<build_draw_env>);
    on("view_create", 0x80050c34, 0x80050e08, by_table<to::view_create>);
    on("view_select", 0x80050d80, 0x80050f54, by_table<to::view_select>);
    on("view_begin_frame", 0x80050dc8, 0x80050f9c, one<begin_frame>);
    on("views_begin_frame", 0x80050eec, 0x800510c0, one<begin_frames>);
    on("view_compact_ordering_table", 0x80050f30, 0x80051104, one<compact_table>);
    on("views_compact_ordering_tables", 0x80050f9c, 0x80051170, by_table<to::views_compact_ordering_tables>);
    on("view_clear_tables", 0x80050fdc, 0x800511b0, one<clear_tables>);
    on("views_clear_tables", 0x80051030, 0x80051204, plain<clear_all_tables>);
    on("view_set_borders", 0x80051070, 0x80051244, by_table<to::view_set_borders>);
    on("view_get_top", 0x800510b4, 0x80051284, by_table<to::view_get_top>);
    on("view_set_fade", 0x800510c0, 0x80051290, two<view_set_fade>);
    on("view_get_fade", 0x800510c8, 0x80051298, by_table<to::view_get_fade>);
    on("views_draw_fades", 0x800511b4, 0x80051384, by_table<to::views_draw_fades>);
    on("reset_memory_and_vram", 0x80069310, 0x8006960c, plain<reset_memory>);
    on("init_projection", 0x80069340, 0x8006963c, plain<init_projection>);
    on("clear_screen_buffers", 0x800695b4, 0x800698b0, plain<clear_buffers>);
    on("reset_drawing", 0x800695d4, 0x800698d0, plain<reset_drawing>);
    on("flip_screen", 0x80069604, 0x80069900, on_flip);
    on("allocate_primitive_memory", 0x80069728, 0x80069a24, plain<allocate_primitives>);
    on("reset_primitive_memory", 0x80069790, 0x80069a8c, plain<reset_primitive_memory>);
    on("shorten_ordering_table", 0x80069984, 0x80069c80, two<shorten_table>);
    on("init_vram", 0x8006a2b8, 0x8006a5b4, plain<init_vram>);
    on("allocate_texture_space", 0x8006a4bc, 0x8006a7b8, on_allocate_space);
    on("free_texture_space", 0x8006a800, 0x8006aafc, two<free_texture_space>);
    on("allocate_palette", 0x8006a840, 0x8006ab3c, [] { return u32(allocate_palette(arg(0), arg(1))); });
    on("free_palette", 0x8006a9cc, 0x8006acc8, two<free_palette>);
    on("clear_screen_area", 0x8006a9ec, 0x8006ace8, one<clear_screen>);
    on("start_fade_in", 0x8006aa4c, 0x8006ad48, by_table<to::start_fade_in>);
    on("start_fade_out", 0x8006aa84, 0x8006ad80, by_table<to::start_fade_out>);
    on("get_fade_state", 0x8006aab4, 0x8006adb0, by_table<to::get_fade_state>);
    on("update_fade", 0x8006aadc, 0x8006add8, plain<update_fade>);
}
}

// For the other files: calls.h.
namespace atl::to {
using namespace screens;
u32 texture_index(u32 a0, u32 a1) { return screens::texture_index(a0, a1); }
void view_set_borders(u32 a0, u32 a1, u32 a2) { screens::view_set_borders(a0, s32(a1), s32(a2)); }
void view_set_fade(u32 a0, u32 a1) { screens::view_set_fade(a0, a1); }
u32 find_texture(u32 a0, u32 a1) { return screens::find_texture(a0, a1); }
void colour_cycle_update(u32 a0) { update_cycle(a0); }
void colour_cycle_start(u32 a0, u32 a1, u32 a2) { start_cycle(a0, a1, s16(a2)); }
u32 start_fade_out(u32 a0) { start_fade(a0, 0); return 0u; }
u32 start_fade_in(u32 a0) { start_fade(0u - a0, 255); return 0u; }
u32 get_fade_state() { const s32 v = byte(FadeSpeed); return u32(v > 0 ? 1 : v < 0 ? -1 : 0); }      // -1: coming in
void clear_screen_buffers() { clear_buffers(); }
u32 texture_vram_rect(u32 a0, u32 a1, u32 a2, u32 a3, u32 a4) { return texture_place(a0, a1, a2, a3, a4); }
u32 view_select(u32 a0) { return u32(screens::view_select(a0)); }
u32 view_get_top(u32 a0) { return u32(half(a0 + WINDOW + 2)); }
u32 view_get_fade(u32 a0) { return u32(r8(a0 + FADE)); }
void views_begin_frame(u32 a0) { begin_frames(a0); }
void set_display_mask(u32 a0) { display_mask(a0); }
void allocate_primitive_memory() { allocate_primitives(); }
u32 views_draw_fades() { every_view([](u32 v) { to::view_draw_fade(v); }); return 0u; }
void build_display_env(u32 a0, u32 a1, u32 a2) { screens::build_display_env(a0, a1, a2); }
void views_clear_tables() { clear_all_tables(); }
void reset_primitive_memory() { screens::reset_primitive_memory(); }
void free_textures(u32 a0, u32 a1) { screens::free_textures(a0, a1); }
void geo_download_gfx(u32 a0, u32 a1, u32 a2) { download(a0, a1, a2); }
void animate_all_files() { screens::animate_all_files(); }
void update_fade() { screens::update_fade(); }
u32 views_compact_ordering_tables() { every_view(compact_table); return 0u; }
void init_projection() { screens::init_projection(); }
void reset_memory_and_vram() { reset_memory(); }
u32 view_create(u32 a0) { return u32(screens::view_create(a0)); }
void clear_screen_area(u32 a0) { clear_screen(a0); }
}
