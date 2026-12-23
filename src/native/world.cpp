// The level map: zones and sections, which of them can be seen through the doorways, and the drawing of the world down to its meshes.
// Drawing a picture goes: view matrices, underwater_order, start_section, clear_visibility, find_visible, then draw_world:
//   draw_world: draw_sections (far meshes, lamps, near meshes, water), draw_static_objects, draw_sky, weather
// What the drawing functions below them need to know lies in the scratchpad (world.h). Every mesh, sky and clip window goes through "Drawing", at the top.
#include "world.h"
#include "calls.h"
#include "collision.h"
#include "maths.h"
#include "motion.h"
#include <algorithm>

namespace atl::world {
namespace {
using coll::Frame; using coll::h16; using coll::linked;
constexpr u32 Player = at(0x80095c24, 0x80095f94), Camera = at(0x80095c28, 0x80095f98), Control = at(0x80095c2c, 0x80095f9c), LevelMode = at(0x80095c17, 0x80095f87), GameMode = at(0x800956ad, 0x80095a1d), Steps = at(0x80095c0c, 0x80095f7c);
constexpr u32 ViewRotation = at(0x80096b60, 0x80096ee0), ViewShift = ViewRotation + 0x14, FacingRotation = at(0x80096bc8, 0x80096f48), Colours = at(0x80096be8, 0x80096f68), EyeFine = at(0x80096c50, 0x80096fd0), Eye = at(0x80096c60, 0x80096fe0);
constexpr u32 PadMode = 0x69, InWater = 0x78, OfSection = 0x6c;     // control: the camera's mode; body: depth in water, section
constexpr u32 SeenFrom = at(0x80096960, 0x80096ce0), SeenFromSection = at(0x80096928, 0x80096ca8), EyeHeading = at(0x8009607c, 0x800963e8);
constexpr u32 WaterOrder = at(0x80096b50, 0x80096ed0), EyeUnder = at(0x80095f84, 0x800962f0), BothUnder = at(0x80095f85, 0x800962f1), WasUnder = at(0x80095f86, 0x800962f2);
constexpr u32 Voices = at(0x80096f78, 0x800972f8), VoiceBytes = 0x28, UnderwaterSound = 0x1c2;
constexpr u32 View = at(0x80096018, 0x80096384), MainView = at(0x8008a2a4, 0x8008a614), BackColour = MainView + 0x1c, ColourChosen = at(0x800961c0, 0x8009652c), NextWord = at(0x80096c48, 0x80096fc8);
constexpr u32 LevelHasWeather = at(0x80095ede, 0x8009624a), WeatherOf = at(0x800967d4, 0x80096b54), WeatherDoorway = at(0x800967d8, 0x80096b58), WeatherKind = at(0x800967fe, 0x80096b7e);
constexpr u32 Lamps = at(0x80095f80, 0x800962ec), Movers = at(0x80095f5c, 0x800962c8), ShadesOwn = at(0x80095f88, 0x800962f4);
constexpr u32 SkyWindows = at(0x800998c0, 0x80099c40), SkyWindowCount = at(0x80095fb8, 0x80096324), SkySlot = at(0x80095fbc, 0x80096328);
constexpr u32 SearchFrom = at(0x800968b8, 0x80096c38);  // the section whose doorways are looked through
constexpr u32 Tall = at(240, 256), Across = 512;

// Code of other parts
constexpr u32 far_mesh = at(0x80045df0, 0x80045fb0), near_mesh = at(0x800460dc, 0x8004629c), add_clip_window = at(0x800508a4, 0x80050a78), view_select = at(0x80050d80, 0x80050f54), weather_draw_all = at(0x8005018c, 0x8005034c),
              mesh_draw = at(0x8004c848, 0x8004ca08), draw_state_defaults = at(0x8004ee78, 0x8004f038), set_light_matrix = at(0x8004cd6c, 0x8004cf2c),
              light_model = at(0x80045974, 0x80045b34), light_meshes = at(0x80048e74, 0x80049034),
              stream_sections = at(0x80049e50, 0x8004a010), sfx_play = at(0x8002869c, 0x800287c0), join_free = at(0x80069ea4, 0x8006a1a0), memset_ = at(0x8007c744, 0x8007ca70),
              set_rotation = at(0x8006eba4, 0x8006eea0), set_colours = at(0x8006ec04, 0x8006ef00);
// Of this part, but with a wide-screen or distance version in front: always called by their addresses
constexpr u32 zone_of = at(0x80049878, 0x80049a38), project_doorway = at(0x8005c048, 0x8005c2f8), visit_section = at(0x8005c578, 0x8005c828), sections_hook = at(0x80045018, 0x800451d8), objects_hook = at(0x800453bc, 0x8004557c), movers_hook = at(0x80048a78, 0x80048c38);

s8 signed8(u32 a) { return s8(r8(a)); }
u32 state_of(u32 section) { return r32(STATES) + section * STATE_BYTES; }
u32 doorways(u32 section) { return linked(coll::section_record(section) + DOORWAYS); }
u32 map_in(u32 data) { return r32(data + FILE_MAP) ? linked(data + FILE_MAP) : 0; }
u32 map_of_file(u32 file) { const u32 data = file ? r32(file + FILE_DATA) : 0; return s32(data) < 0 ? map_in(data) : 0; }     // a file still being loaded has a small number there

// ---- The maths unit
enum Op : u32 { Project = 0x180001, ToEye = 0x480012, TurnRest = 0x49e012, Shade = 0x780010 };
void run(Op op) { vector_unit(op); }
u32 wide(u32 v) { return u32(s32(s16(v))); }
void corner(u32 x, u32 y, u32 z) { cpu->gte_data[0] = (x & 0xffff) | y << 16; cpu->gte_data[1] = wide(z); }
void short_vector(u32 x, u32 y, u32 z) { cpu->gte_data[9] = wide(x); cpu->gte_data[10] = wide(y); cpu->gte_data[11] = wide(z); }
void rotation(u32 a) { for (u32 i = 0; i < 4; ++i) cpu->gte_ctrl[i] = r32(a + i * 4); cpu->gte_ctrl[4] = wide(r32(a + 16)); }
void shift(u32 a) { for (u32 i = 0; i < 3; ++i) cpu->gte_ctrl[5 + i] = r32(a + i * 4); }
s32 eye(int i) { return s32(cpu->gte_data[25 + i]); }   // the last point as the camera sees it
struct Point { s32 x, y; }; Point on_screen() { const u32 p = cpu->gte_data[14]; return {s16(p), s16(p >> 16)}; }
void fade_to(u16 colour) { cpu->gte_ctrl[21] = (colour & 0x1fu) << 7; cpu->gte_ctrl[22] = (colour & 0x3e0u) << 2; cpu->gte_ctrl[23] = colour >> 3 & 0xf80; }

// ---- Windows on the screen: left, top, right, bottom, 16 bits each
struct Window { s32 l, t, r, b; };
Window window(u32 a) { return {h16(a), h16(a + 2), h16(a + 4), h16(a + 6)}; }
void put(u32 a, const Window& w) { w16(a, u32(w.l)); w16(a + 2, u32(w.t)); w16(a + 4, u32(w.r)); w16(a + 6, u32(w.b)); }
Window common(const Window& a, const Window& b) { return {std::max(a.l, b.l), std::max(a.t, b.t), std::min(a.r, b.r), std::min(a.b, b.b)}; }
Window around(const Window& a, const Window& b) { return {std::min(a.l, b.l), std::min(a.t, b.t), std::max(a.r, b.r), std::max(a.b, b.b)}; }

// ---- Drawing: the only places where this part draws. All in the main view; the meshes sort their polygons by distance, the sky lies behind them.
void advance(u32 next) { w32(NextWord, next); }         // the next free word of drawing memory
void draw_far(u32 meshes) { advance(guest(far_mesh, meshes, r32(NextWord))); }
void draw_near(u32 meshes) { advance(guest(near_mesh, meshes, r32(NextWord))); }
void draw_sky_model(u32 model) { advance(to::sky_draw_mesh(model)); }
bool clip(const Window& w, s32 slot) { return coll::guest5(add_clip_window, u32(w.l), u32(w.t), u32(w.r), u32(w.b), r32(r32(View) + 0x44) + u32(slot) * 4) != 0; }      // for everything in the list from this slot on; no: nothing of it is in the picture

// ---- Level maps
u32 refresh_worlds() { for (u32 i = 0; i < MOST_WORLDS; ++i) { const u32 a = WORLDS + i * WORLD_BYTES; w32(a + 4, map_of_file(r32(a))); } return 0; }

// refresh_section_flags(level file's data): which sections are in memory
void find_loaded(u32 data) {
    if (const u32 map = map_in(data)) for (u32 i = 0; i < r16(map); ++i) {
        const u32 bank = r8(map + RECORDS + i * RECORD_BYTES + BANK), state = state_of(i); const bool there = !bank || r16(data + BANKS + bank * BANK_BYTES + BANK_STATE) == BankLoaded;
        w16(state, (r16(state) & ~u32(LoadedBits)) | (there ? Loaded : 0u));
    }
    refresh_worlds();
}

bool add_level(u32 file, u32 owner) {
    const u32 map = map_of_file(file);
    for (u32 i = 0; i < MOST_WORLDS; ++i) if (const u32 a = WORLDS + i * WORLD_BYTES; !r32(a)) {
        w32(a, file); w32(a + OWNER, owner); to::allocate_memory(a + 8, r16(map) * STATE_BYTES, 2, 0); guest(memset_, r32(a + 8), 0, r16(map) * STATE_BYTES);
        find_loaded(r32(file + FILE_DATA)); return true;
    }
    return false;
}
u32 world_add() { return add_level(arg(0), arg(1)); }

// world_setup_zones(level file): its distances are brought into the form the drawing wants

// resolve_section(level file's data, section): where its data is in memory, 0 if its bank is not there
void free_pictures(u32 objects) { for (u32 i = 0; i < r32(objects); ++i) if (const u32 kept = r32(objects + 4 + i * OBJECT_BYTES)) to::free_memory_later(kept); }    // the packets an object keeps ready
// section_free_object_data(level file's data, bank)

u32 section_zone() { return coll::section_zone(arg(0)); }

u32 section_in(s32 x, s32 y, s32 z) {                   // whole units. As coll::section_at, for numbers that do not fit there
    const s32 p[3] = {x, z, y}; const u32 planes = linked(r32(MAP) + PLANES); s32 n = 0;
    do {
        const u32 plane = planes + u32(n) * PLANE_BYTES; u32 side = r32(plane + 12); for (u32 i = 0; i < 3; ++i) side += u32(s64(p[i]) * s32(r32(plane + i * 4)) >> 18);
        n = h16(plane + (s32(side) < 0 ? 0x12 : 0x10));
    } while (n > 0);
    return u32(-n);
}

// find_level_marker(number, where to copy it)

// ---- Doorways
void open_doorway(s32 number, bool open) { const u32 a = doorways(0) + u32(number) * 4; w16(a + 2, open ? r16(a) : u32(Closed)); }      // numbers count words from the first doorway of all
u32 set_portal_open() { open_doorway(s32(arg(0)), arg(1) != 0); return 0; }
u32 set_door_portals_open() { const u32 placement = arg(0); const bool open = arg(1) != 0; open_doorway(h16(placement + 0x48), open); open_doorway(h16(placement + 0x4a), open); return 0; }

// The doorway a door stands in is there twice, once for each side: the nearest one and the last other at the same distance.
void find_door(u32 position, u32 placement) {
    const u32 sections = r16(r32(MAP)); u32 first = 0, second = 0, nearest = 0x40000000;
    for (u32 i = 0; i < sections; ++i) for (u32 door = doorways(i); h16(door) != End; door += DOORWAY_BYTES) {
        u32 far = 0;
        for (u32 k = 0; k < 3; ++k) { u32 sum = 0; for (u32 c = 0; c < 4; ++c) sum += r32(door + CORNERS + c * 12 + k * 4); const u32 off = u32(coll::sub(s32(sum) / 4, s32(r32(position + k * 4)) >> 10) / 2); far += off * off; }
        if (far < nearest) { nearest = far; first = door; }
        if (first && far == nearest) second = door;
    }
    if (!first) return;
    const u32 from = doorways(0); w16(placement + 0x48, u32(s32(first - from) >> 2)); w16(placement + 0x4a, u32(s32(second - from) >> 2));
}
u32 find_door_portals() { find_door(arg(0), arg(1)); return 0; }
u32 attach_to_portal() { const u32 e = arg(0); if (r8(e + 0xa6) == 4 && r32(e) & 0x40) find_door(r32(e + 0x0c), r32(e + 0x18)); return 0; }

// ---- What can be seen
// Water is moved back in the drawing order by which side of its surface the camera is on: four numbers a mesh chooses from.
u32 underwater_order() {
    const bool under = r8(r32(Camera) + InWater) == 2, both = under && r8(r32(Player) + InWater) == 2;
    for (u32 i = 0; i < 4; ++i) w16(WaterOrder + i * 2, i == (under ? 0u : 2u) ? 0xc0 : 0);
    w8(EyeUnder, under); w8(BothUnder, both); if (!r8(LevelMode)) to::stream_sections(); return 0;
}

// The section of a point 300 units behind the camera, or of the player if that one is not loaded; and the sounds below water.
u32 start_section() {
    const u32 control = r32(Control); s32 from[3]; for (u32 i = 0; i < 3; ++i) from[i] = s32(r32(EyeFine + i * 4));
    if (signed8(control + PadMode) != 1) {
        u32 flat = 0; for (u32 i = 0; i < 2; ++i) { const s64 d = coll::mag(coll::sub(s32(r32(control + 0x28 + i * 4)), from[i])); flat += u32(d * d >> 12); }
        const s32 pitch = s16(math::angle_of(math::square_root_12(s32(flat)), coll::sub(s32(r32(r32(Camera) + 8)), s32(r32(control + 0x30))))), heading = s32(r32(EyeHeading));
        auto part = [](s32 a, s32 b) { return math::multiply_16_16_symmetric(a, b); }; constexpr s32 Behind = 300 << 16; const s32 flat_part = coll::sine(u32(pitch)) << 4;
        from[0] = coll::sub(from[0], part(part(coll::sine(u32(heading)) << 4, Behind), flat_part) >> 6);
        from[1] = coll::sub(from[1], part(part(coll::cosine(u32(heading)) << 4, Behind), flat_part) >> 6);
        from[2] = coll::sub(from[2], part(coll::cosine(u32(pitch)) << 4, Behind) >> 6);
    }
    for (u32 i = 0; i < 3; ++i) w32(SeenFrom + i * 4, u32(from[i]));
    const u32 section = section_in(from[0] >> 10, from[1] >> 10, from[2] >> 10) & 0xffff; w16(SeenFromSection, section);
    if (!(r16(state_of(section)) & LoadedBits)) { const u32 player = r32(Player); move(SeenFrom, player, 12); w16(SeenFromSection, r16(player + OfSection)); }
    if (r8(WasUnder) == r8(EyeUnder)) return 0;
    if (r8(EyeUnder)) { coll::guest5(sfx_play, UnderwaterSound, 0, 255, 0x2000, 0x8000); if (r8(GameMode) != 11) to::set_music_mute_view(1); }
    else {
        for (u32 v = Voices; v < Voices + 16 * VoiceBytes; v += VoiceBytes) if (r8(v + 3) && r16(v + 0x14) == UnderwaterSound) { w8(v + 3, 3); w8(v + 5, 4); }      // it fades out
        to::set_music_mute_view(0);
    }
    w8(WasUnder, r8(EyeUnder)); return 0;
}

u32 clear_visibility() { for (u32 i = 0, n = r16(r32(MAP)); i < n; ++i) { const u32 a = state_of(i); w16(a, r16(a) & 0xf00); } return 0; }

// find_box_tree_leaf(boxes): the smallest box with the camera in it. visit_section_portals gets it and does not use it.
u32 find_leaf() {
    const u32 boxes = arg(0); s32 p[3]; for (u32 i = 0; i < 3; ++i) p[i] = coll::sub(s32(r32(EyeFine + i * 4)) >> 10, s32(r32(Eye + i * 4)));
    s16 later[32]; u32 depth = 0; s32 n = 0;
    for (;;) {
        const u32 box = boxes + u32(n) * 16; bool inside = true; for (u32 i = 0; i < 3 && inside; ++i) inside = p[i] <= h16(box + i * 4 + 2) && p[i] >= h16(box + i * 4);
        if (inside) {
            const s32 in = h16(box + 12); if (in <= 0) return in < 0 && depth ? boxes + u32(s32(later[depth - 1])) * 16 : box;
            later[depth++ & 31] = s16(r16(box + 14)); n = in; continue;
        }
        if (!depth) return boxes;
        n = later[--depth];
    }
}

// project_section_window(frame, window of its section): the part of the picture a frame leaves open, and its greatest depth. No depth: it is not fully in front of the camera, or empty.
void frame_window(u32 frame, u32 within) {
    w32(frame + FRAME_DEPTH, 0x7fffffff); u16 v[4][3]; int front = 4; s32 deepest = 0;
    for (u32 i = 0; i < 4; ++i) {
        for (u32 k = 0; k < 3; ++k) v[i][k] = u16(r16(frame + i * 12 + k * 4) - r16(Eye + k * 4));
        corner(v[i][0], v[i][1], v[i][2]); run(ToEye); front -= eye(2) < 0; deepest = std::max(deepest, eye(2));
    }
    if (front != 4) return;
    Window w{s32(Across), s32(Tall), 0, 0}; for (auto& c : v) { corner(c[0], c[1], c[2]); run(Project); const Point p = on_screen(); w = around(w, {p.x, p.y, p.x, p.y}); }
    w = common(window(within), w); put(frame + FRAME_WINDOW, w); if (w.l < w.r && w.t < w.b) w32(frame + FRAME_DEPTH, u32(deepest));
}
u32 project_section_window() { frame_window(arg(0), arg(1)); return 0; }

// visit_section_portals(section, window it is seen through, doorways away): marks it and everything that can be seen through its open doorways
void visit(u32 section, u32 through, s32 away) {
    if (away > 8) return;
    w32(SearchFrom, section); const u32 mine = state_of(section);       // not set back after a deeper section: the doorways looked at after it count as that one's, for the distance and the frames
    if (r8(mine)) put(mine + WINDOW, around(window(mine + WINDOW), window(through)));
    else {
        put(mine + WINDOW, window(through)); const u32 data = r32(r32(MAP) + section * RECORD_BYTES + RECORDS);
        if (data && r32(data + FRAMES)) { const u32 frames = linked(data + FRAMES); for (u32 i = 0; i < r32(frames); ++i) frame_window(frames + 4 + i * FRAME_BYTES, mine + WINDOW); }
    }
    w8(mine, u32(away));
    const Frame beyond(16); put(beyond.a, {0x7fff, 0x7fff, -0x8000, -0x8000});   // a doorway too far away leaves this as it was. The original then took what was left on its stack
    for (u32 door = doorways(section);; door += DOORWAY_BYTES) {
        const s32 to = h16(door + 2); if (to == End) return;
        if (to == s32(section)) continue;
        if (to == Closed) {                             // nothing behind it is seen; a door that moves needs the windows of both sides
            const u32 other = state_of(u32(h16(door)));
            if (!r8(other)) { w8(other, u32(-away)); guest(project_doorway, door, through, beyond.a, u32(away)); put(other + WINDOW, window(beyond.a)); }
            else if (signed8(other) > 0) { const Window both = around(window(mine + WINDOW), window(other + WINDOW)); put(mine + WINDOW, both); put(other + WINDOW, both); }
            continue;
        }
        const s32 seen = signed8(state_of(u32(to))); if (seen && s8(coll::mag(seen)) < away) continue;      // already reached by a shorter way
        if (!guest(project_doorway, door, through, beyond.a, u32(away))) continue;
        if (!r8(WeatherKind)) {
            const bool there = r8(coll::section_zone(u32(to)) + ZONE_FLAGS) & Weather, here = r8(coll::section_zone(section) + ZONE_FLAGS) & Weather;      // seen from inside, or from outside
            if (there || (here && to == h16(r32(Player) + OfSection))) { w32(WeatherDoorway, door); w8(WeatherKind, there ? 2 : 3); }
        }
        if (coll::section_data(u32(to))) visit(u32(to), beyond.a, away + 1);
    }
}
u32 visit_section_portals() { visit(arg(0), arg(1), s32(arg(2))); return 0; }

u32 find_visible() {
    guest(set_rotation, ViewRotation); shift(ViewShift);
    const s32 section = h16(r32(Camera) + OfSection); if (!(r16(state_of(u32(section))) & LoadedBits)) return 0;
    const u32 players = coll::section_zone(u32(h16(r32(Player) + OfSection))), zone = coll::section_zone(u32(section)); w8(WeatherKind, 0);
    if (r8(players + ZONE_FLAGS) & r8(zone + ZONE_FLAGS) & Weather) { w8(WeatherKind, 1); w32(WeatherOf, r32(signed8(r32(Control) + PadMode) ? Camera : Player)); }
    const Frame whole(16); put(whole.a, {0, 0, s32(Across) - 1, s32(Tall) - 1}); w32(SkyWindowCount, 0);
    if (r16(zone + SKY) != 0xffff) to::sky_add_window(zone, 1, whole.a);
    for (u32 i = 0; i < 3; ++i) w8(BackColour + i, r8(zone + BACKGROUND + i));
    w32(ColourChosen, 1); guest(visit_section, u32(section), whole.a, 1); return 0;
}

// ---- Drawing the world
u32 draw_world() {
    const u32 file = r32(WORLDS); w32(NOW_FILE, file); w32(NOW_DATA, r32(file + FILE_DATA)); for (u32 i = 0; i < 8; i += 2) w16(DRAW_ORDER + i, r16(WaterOrder + i));
    guest(set_rotation, ViewRotation); shift(ViewShift); guest(set_colours, Colours);
    guest(sections_hook); guest(objects_hook); to::sky_draw_all(); to::weather_draw_all();
    const u32 lamps = r32(Lamps); w32(Lamps, u32(s32(lamps) >> 16) | (lamps & 0xffff0000)); to::view_select(MainView); return 0;     // the lamps of this picture go out in the next, unless they are lit again
}

// project_bounding_box(box, window): 0 if it cannot be seen, else its nearest depth and its farthest << 16
u32 box_depths(u32 box, u32 within) {
    const Window w = window(within); const u32 size[3] = {r32(box), r32(box + 4), r32(box + 8)}; auto load = [&](u32 i) { corner(size[0] >> (i & 1) * 16, size[1] >> (i >> 1 & 1) * 16, size[2] >> (i >> 2 & 1) * 16); };
    s32 nearest = 0x7fff, farthest = 0; int l = 0, t = 0, r = 0, b = 0; load(0);
    for (u32 i = 0; i < 8; ++i) {
        run(Project); load(i + 1); const Point p = on_screen(); l += p.x < w.l; t += p.y < w.t; r += p.x > w.r; b += p.y > w.b;
        const s32 z = s32(cpu->gte_data[19] & 0xffff); nearest = std::min(nearest, z); farthest = std::max(farthest, z);
    }
    if (farthest < 0x30 || nearest > r16(NOW_FAR_END) >> 1 || l == 8 || t == 8 || r == 8 || b == 8) return 0;
    return u32(nearest) | u32(farthest) << 16;
}
u32 project_bounding_box() { return box_depths(arg(0), arg(1)); }

void distances(u32 zone) { w16(NOW_NEAR_END, r16(zone + NEAR_END)); w16(NOW_FAR_END, r16(zone + FAR_END)); }

void draw_section(u32 section, u32 data) {
    const Frame f(0x40); const u32 place = f.a, seen = f.a + 16, through = f.a + 32;
    for (u32 i = 0; i < 12; i += 4) w32(place + i, r32(data + ORIGIN + i) - r32(Eye + i));
    to::ApplyMatrixLV(ViewRotation, place, seen); for (u32 i = 0; i < 12; i += 4) w32(seen + i, r32(seen + i) + r32(ViewShift + i)); shift(seen);
    const u32 zone = guest(zone_of, section), meshes = linked(data + MESHES), boxes = linked(data + MESH_BOXES); distances(zone); put(through, window(state_of(section) + WINDOW));
    u32 near = 0, far = 0, moving = 0;
    for (u32 a = linked(data + SHOWN), n; (n = r16(a)) != 0xffff; a += 2) {
        const u32 box = boxes + n * 16, mesh = linked(meshes + u32(s32(r32(box + 12) << 3) >> 19) * 4), flags = r32(mesh), depths = box_depths(box, through); if (!depths) continue;
        // Two bits for each of 16 cases: draw the near version, draw the far one. Case: begins beyond the near distance, ends beyond it, has a far version (2 bits).
        const s32 end = r16(NOW_NEAR_END); const u32 which = (end < s16(depths) ? 1 : 0) | (end < s32(depths) >> 16 ? 2 : 0) | (flags & NearAndFar), draw = 0xb9aa5100u >> which * 2;
        if (draw & 1) { w32(mesh + NEXT_NEAR, near); near = mesh; }
        if (draw & 2) { w32(mesh + NEXT_FAR, far); far = mesh; }
        if (flags & LitByLamps) moving |= to::box_touches_lights(mesh, box, data);
        if (flags & OwnLight) moving = 1;
    }
    if (far) draw_far(far);
    if (near) { if (moving) moving = to::light_section_meshes(near, data, u32(h16(zone + LIGHT))); draw_near(near); }
    if (moving) to::animate_section_meshes(data);
}
u32 draw_sections() {
    w32(NOW_TINT, r32(BackColour));
    for (u32 i = 0, n = r16(r32(MAP)); i < n; ++i) if (const u32 state = state_of(i); signed8(state) > 0 && r16(state) & LoadedBits) if (const u32 data = coll::section_data(i)) draw_section(i, data);
    return 0;
}

// An object that stands still: is the ball around it in the window its section is seen through? If so it is drawn.
void static_object(u32 object, u32 number, u32 through) {
    rotation(ViewRotation); s32 p[3]; for (u32 i = 0; i < 3; ++i) p[i] = coll::sub(s32(r32(object + PLACE + i * 4)), s32(r32(EyeFine + i * 4)) >> 10);
    u32 radius = r16(object + RADIUS); if (!radius) radius = 0x40;
    short_vector(u32(p[0]), u32(p[1]), u32(p[2] + h16(object + CENTRE))); run(TurnRest); for (int i = 0; i < 3; ++i) cpu->gte_ctrl[5 + i] = u32(eye(i));
    cpu->gte_ctrl[28] = 0; cpu->gte_ctrl[27] = radius >> 3; corner(0, 0, 0); run(Project);       // the unit's number for fog gives the radius on the screen
    const s32 round = s32(cpu->gte_data[8]), z = eye(2), size = s32(radius); if (z < -size || z < -round || z - size > r16(NOW_FAR_END) >> 1) return;
    const Window w = window(through); const Point m = on_screen(); if (m.x < w.l - round || m.x > w.r + round || m.y < w.t - round / 2 || m.y > w.b + round / 2) return;

    const Frame f(0x40); const u32 turned = f.a, seen = f.a + 0x20; short_vector(u32(p[0]), u32(p[1]), u32(p[2])); run(TurnRest); for (u32 i = 0; i < 3; ++i) w32(seen + i * 4, u32(eye(int(i))));
    if (r32(object + TILT)) to::RotMatrixZXY(object + TILT, turned);
    else { const u32 a = r16(object + HEADING), sine = u32(coll::sine(a)), cosine = u32(coll::cosine(a)) & 0xffff; w32(turned, cosine - (sine << 16)); w32(turned + 4, sine << 16); w32(turned + 8, cosine); w32(turned + 12, 0); w32(turned + 16, 4096); }
    to::draw_state_defaults(); w32(NOW_WINDOW, through); const u32 flags = r16(object + OBJECT_FLAGS), model = r16(object + MODEL);
    if (!(flags & OneMesh)) { to::MulRotMatrix(turned); to::model_draw_animated_standalone(r32(NOW_FILE), model, turned, 0xffffffff); return; }
    const u32 data = r32(NOW_DATA), mesh = data + r32(data + 0x28) + model * 0x28, how = r32(mesh + 4); shift(seen);
    FinePlace fine; double own[9]; const double at_[3] = {double(s32(r32(object + PLACE))), double(s32(r32(object + PLACE + 4))), double(s32(r32(object + PLACE + 8)))}; for (u32 i = 0; i < 9; ++i) own[i] = h16(turned + i * 2) / 4096.0;
    const bool exact = !(how & 0x100) && motion_fine_still(own, at_, fine);      // not one that keeps facing the camera
    if (how & 0x100) rotation(FacingRotation);          // keeps facing the camera
    for (u32 c = 0; c < 6; c += 2) { short_vector(r16(turned + c), r16(turned + c + 6), r16(turned + c + 12)); run(TurnRest); for (u32 i = 0; i < 3; ++i) w16(turned + c + i * 6, cpu->gte_data[9 + i]); }
    rotation(turned); if (how & 0x10) to::set_light_matrix(turned, ViewRotation);
    if (exact) motion_exact(&fine);
    to::mesh_draw(mesh, object, model, flags & OwnPicture ? ~number : 0); motion_exact(nullptr);
}
u32 draw_static_objects() {
    const u32 map = r32(MAP); if (!map) return 0;
    for (u32 i = 0, n = r16(map); i < n; ++i) if (const u32 state = state_of(i); r16(state) & LoadedBits) if (const u32 data = coll::section_data(i); data && r32(data + OBJECTS)) {
        const u32 objects = linked(data + OBJECTS); if (signed8(state) <= 0) { free_pictures(objects); continue; }
        distances(guest(zone_of, i)); for (u32 k = 0; k < r32(objects); ++k) static_object(objects + 4 + k * OBJECT_BYTES, k, state + WINDOW);
    }
    return 0;
}

// draw_static_model(model, object it belongs to): one that is made like the sections' meshes. Where it changes from near to far both are drawn.
u32 draw_static_model() {
    const u32 model = arg(0), kept = arg(1), mesh = r32(model + 0x0c); w32(mesh + NEXT_NEAR, 0); w32(mesh + NEXT_FAR, 0); const s32 z = s32(cpu->gte_ctrl[7]); bool near = true, far = false;
    if (r32(mesh) & HasFar) { s32 both = h16(model + 0x1e) / 2; if (!both) both = 0x400; const s32 end = r16(NOW_NEAR_END); near = z < end + both; far = end - both < z; }
    const u32 order = r16(OBJECT_ORDER); for (u32 i = 0; i < 8; i += 2) w16(DRAW_ORDER + i, order);
    if (near) {
        if (r32(mesh) & Lit) to::light_model(mesh);
        if (r32(mesh) & OwnLight && guest(light_meshes, mesh)) guest(movers_hook, mesh);
        if (r32(NextWord)) draw_near(mesh);
    }
    if (far && r32(NextWord)) draw_far(mesh);
    if (const u32 old = r32(kept)) to::free_memory_later(old);      // packets from before it was drawn this way
    return 0;
}

// The skies, each in the windows it was seen through, one behind the other from the third place from the end of the depth list

// ---- Fog on the corners of a polygon. (corners in the mesh or the layer's record, fog colours, packet, flags: 0x100 four corners.) The depths are still in the maths unit.
s32 fogged(u32 i) { return coll::shl(s32((cpu->gte_data[16 + i] & 0xffff) - r16(NOW_NEAR_END) + 0x600), 2); }
u32 fog_vertex_colours() {
    u32 corners = arg(0), fog = arg(1), packet = arg(2) + 4; s32 z[4]; for (u32 i = 0; i < 4; ++i) z[i] = fogged(i);
    for (u32 i = arg(3) & 0x100 ? 0 : 1; i < 4; ++i, corners += 12, fog += 2, packet += 12) {
        cpu->gte_data[8] = u32(std::clamp(z[i], 0, 0x1000)) & ~0x7fu; cpu->gte_data[6] = r32(corners + 8) & 0xfff8f8f8; fade_to(r16(fog)); run(Shade); w32(packet, cpu->gte_data[22] + 0x40404);
    }
    return 0;
}
u32 fog_layer_colours() {
    const u32 layer = arg(0), first = arg(3) & 0x100 ? 0 : 1; u32 fog = arg(1), packet = arg(2) + 4; s32 z[4]; for (u32 i = 0; i < 4; ++i) z[i] = fogged(i);
    for (u32 i = first; i < 4; ++i, fog += 2, packet += 12) {       // a triangle's colours are taken one place further on, a slip of the original
        const u32 c = r16(layer + 2 + i * 2); cpu->gte_data[8] = wide(u32(std::min(z[i], 0x1000))); cpu->gte_data[6] = (c & 31) << 3 | (c & 0x3e0) << 6 | (c >> 10) << 19 | u32(r8(layer + 1)) << 24;
        fade_to(r16(fog)); run(Shade); w32(packet, cpu->gte_data[22]);
    }
    return 0;
}

// ---- Meshes that move by themselves (water): records of 8 bytes: +0 which corner, +2 its height, +4 its place. Both return the end of the records.
template <bool Height> u32 move_corners() {
    u32 a = arg(0); const u32 corners = arg(1); const s32 n = s32(arg(2)), time = s32(r32(Steps) << 6); auto phase = [&](s32 v) { return u32(v * 2 + time); };
    for (s32 i = 0; i < n; ++i, a += 8) {
        const s32 x = h16(a + 4), y = h16(a + 6), z = h16(a + 2), to = x + (coll::cosine(phase(x)) >> 7); const u32 out = corners + r16(a);
        w32(out, (u32(to) & 0xffff) | u32(y + (coll::sine(phase(y)) >> 7)) << 16); if (Height) w16(out + 4, u32(z + (coll::sine(phase(to)) >> 7)));
    }
    return a;
}
void move_mesh(u32 mesh) {
    const u32 list = linked(mesh + MOVEMENTS), n = r8(list + 2); if (!n) return;
    u32 a = linked(list + 4); const u32 corners = linked(mesh + VERTICES);
    for (u32 i = 0; i < n; ++i) { const u32 mover = r32(Movers + r16(a + 2) * 4u); if (!mover) return; a = guest(mover, a + 4, corners, r16(a)); }
}
u32 run_mesh_animators() { move_mesh(arg(0)); return 0; }

// world_mesh_lookup(records, light, corners, how many): a light with a strength of its own shines on corners of a mesh. Record: +0 which corner, +3 how much; +4 the corner's colour without light
u32 light_corners() {
    u32 a = arg(0); const u32 light = arg(1), corners = arg(2), colour = r32(light + 0x1c); const s32 n = s32(arg(3)), strength = h16(light + 2); const bool again = r32(ShadesOwn) != 0;    // on top of another light
    for (u32 k = 0; k < 3; ++k) cpu->gte_ctrl[21 + k] = (colour >> k * 8 & 255) << 4;
    auto from = [&](u32 record, u32 which) { return again ? r32(corners + (which & 0xffff)) : r32(record + 4); }; u32 which = r32(a), now = from(a, which);
    for (s32 i = 0; i < n; ++i) {
        cpu->gte_data[6] = now; cpu->gte_data[8] = wide(u32(s32(which >> 24) * strength >> 4)); const u32 out = corners + (which & 0xffff);
        a += 8; which = r32(a) & ~3u; now = from(a, which); run(Shade); w32(out, cpu->gte_data[22]);
    }
    return 0;
}
}
}

namespace atl {
void add_world() {
    using namespace world; const auto on = [](const char* name, u32 usa, u32 eu, Fn fn) { add("world", name, at(usa, eu), fn); };
    on("entity_attach_to_portal", 0x8002b738, 0x8002b92c, attach_to_portal);
    on("world_setup_zones", 0x800408f8, 0x80040ab8, by_table<to::world_setup_zones>);
    on("underwater_draw_order", 0x80041630, 0x800417f0, underwater_order);
    on("camera_start_section", 0x80041700, 0x800418c0, start_section);
    on("section_free_object_data", 0x8004217c, 0x8004233c, by_table<to::section_free_object_data>);
    on("draw_world", 0x80044c74, 0x80044e34, draw_world);
    on("project_bounding_box", 0x80044e84, 0x80045044, project_bounding_box);
    on("draw_sections", 0x80045018, 0x800451d8, draw_sections);
    on("draw_static_objects", 0x800453bc, 0x8004557c, draw_static_objects);
    on("draw_static_model", 0x80045c64, 0x80045e24, draw_static_model);
    on("fog_vertex_colours", 0x800467e0, 0x800469a0, fog_vertex_colours);
    on("fog_layer_colours", 0x800487f0, 0x800489b0, fog_layer_colours);
    on("mesh_animator_a", 0x800488f4, 0x80048ab4, move_corners<false>);
    on("mesh_animator_b", 0x800489a0, 0x80048b60, move_corners<true>);
    on("run_mesh_animators", 0x80048a78, 0x80048c38, run_mesh_animators);
    on("animate_section_meshes", 0x80048b28, 0x80048ce8, by_table<to::animate_section_meshes>);
    on("mesh_light", 0x80048c54, 0x80048e14, light_corners);
    on("section_at_point", 0x8004957c, 0x8004973c, by_table<to::section_at_point>);
    on("section_at_position", 0x80049658, 0x80049818, by_table<to::section_at_position>);
    on("resolve_section", 0x80049790, 0x80049950, by_table<to::resolve_section>);
    on("section_record", 0x8004981c, 0x800499dc, by_table<to::section_record>);
    on("section_data", 0x80049848, 0x80049a08, by_table<to::section_data>);
    on("section_zone", 0x80049878, 0x80049a38, section_zone);
    on("find_level_marker", 0x80049db0, 0x80049f70, by_table<to::find_level_marker>);
    on("refresh_section_flags", 0x8004a064, 0x8004a224, by_table<to::refresh_section_flags>);
    on("worlds_clear", 0x8004a11c, 0x8004a2dc, by_table<to::worlds_clear>);
    on("worlds_refresh", 0x8004a13c, 0x8004a2fc, refresh_worlds);
    on("world_add", 0x8004a198, 0x8004a358, world_add);
    on("world_remove", 0x8004a280, 0x8004a440, by_table<to::world_remove>);
    on("sky_draw_all", 0x8004f3ec, 0x8004f5ac, by_table<to::sky_draw_all>);
    on("clear_section_visibility", 0x8005bc54, 0x8005bf04, clear_visibility);
    on("find_box_tree_leaf", 0x8005bcbc, 0x8005bf6c, find_leaf);
    on("project_section_window", 0x8005be0c, 0x8005c0bc, project_section_window);
    on("visit_section_portals", 0x8005c578, 0x8005c828, visit_section_portals);
    on("find_visible_sections", 0x8005ca00, 0x8005ccb0, find_visible);
    on("set_portal_open", 0x8005cbb4, 0x8005ce64, set_portal_open);
    on("set_door_portals_open", 0x8005cc14, 0x8005cec4, set_door_portals_open);
    on("find_door_portals", 0x8005cc54, 0x8005cf04, find_door_portals);
}
}

// For the other files: calls.h.
namespace atl::to {
using namespace world;
u32 resolve_section(u32 a0, u32 a1) {
    const u32 data = a0, map = map_in(data); if (!map) return 0;
    const u32 record = map + RECORDS + a1 * RECORD_BYTES, from = r32(record + STARTS), number = r8(record + BANK); if (!number) return data + from;
    const u32 bank = data + BANKS + number * BANK_BYTES; return r16(bank + BANK_STATE) == BankLoaded ? r32(r32(bank + BANK_MEMORY)) + from - r32(bank + BANK_START) : 0;
}
u32 section_at_position(u32 a0, u32 a1) { const u32 p = a0; return section_in(s32(r32(p)) >> 10, s32(r32(p + 4)) >> 10, coll::add(s32(r32(p + 8)) >> 10, s32(a1))); }
u32 section_data(u32 a0) { return coll::section_data(a0); }
u32 find_level_marker(u32 a0, u32 a1) {
    const u32 map = r32(MAP), number = a0 & 0xffff, out = a1; if (!map) return 0;
    const u32 list = linked(map + MARKERS); for (u32 i = 0; i < r32(list); ++i) if (const u32 marker = list + 4 + i * MARKER_BYTES; r16(marker + 0x18) == number) { move(out, marker, MARKER_BYTES); return 1; }
    return 0;
}
u32 section_at_point(u32 a0, u32 a1, u32 a2) { return section_in(s32(a0), s32(a1), s32(a2)); }
u32 section_free_object_data(u32 a0, u32 a1) {
    const u32 bank = a1, map = map_in(a0); if (!map) return 0;
    for (u32 i = 0; i < r16(map); ++i) { const u32 record = map + RECORDS + i * RECORD_BYTES; if (r8(record + BANK) == bank) if (const u32 data = r32(record)) if (r32(data + OBJECTS)) free_pictures(linked(data + OBJECTS)); }
    return 0;
}
void refresh_section_flags(u32 a0) { find_loaded(a0); }
u32 world_remove(u32 a0, u32 a1) {
    const u32 file = a0, owner = a1;
    for (u32 i = 0; i < MOST_WORLDS; ++i) if (const u32 a = WORLDS + i * WORLD_BYTES; r32(a) == file && r32(a + OWNER) == owner) { w32(a, 0); w32(a + 4, 0); to::free_memory(r32(a + 8)); guest(join_free); return 1; }
    return 0;
}
u32 section_record(u32 a0) { return coll::section_record(a0); }
u32 world_setup_zones(u32 a0) {
    const u32 file = a0; add_level(file, 0); for (u32 i = 0; i < 3; ++i) w8(BackColour + i, 0);
    w8(LevelHasWeather, 0); const u32 map = map_of_file(file), zones = linked(map + ZONES);
    for (u32 i = 0; i < r16(map + ZONE_COUNT); ++i) {
        const u32 zone = zones + i * ZONE_BYTES, flags = r8(zone + ZONE_FLAGS); u32 end = r16(zone + FAR_END) >> 1; end = end ? std::min(end, 0x3f40u) : 0xc00;
        w16(zone + NEAR_END, u32(h16(zone + NEAR_END) >> 1)); w16(zone + FAR_END, end << 1 | (flags & FarFlag ? 1 : 0)); if (flags & Weather) w8(LevelHasWeather, 1);
    }
    return 0;
}
void worlds_clear() { for (u32 i = 0; i < MOST_WORLDS; ++i) w32(WORLDS + i * WORLD_BYTES, 0); }
void sky_draw_all() {
    const u32 file = r32(WORLDS), data = file ? r32(file + FILE_DATA) : 0; if (s32(data) >= 0 || !r32(NextWord)) return;
    to::draw_state_defaults(); w32(NOW_FILE, file); w32(NOW_DATA, data); w32(SkySlot, r16(r32(world::View) + 0x18) - 3u);
    for (u32 i = 0; s32(i) < s32(r32(SkyWindowCount)); ++i) {
        const u32 sky = SkyWindows + i * 0x18; const Window w = window(sky); if (w.r < w.l || w.b < w.t || !clip(w, s32(r32(SkySlot)))) continue;
        const Frame f(0x20); const u32 up = f.a, seen = f.a + 16; w32(SkySlot, r32(SkySlot) - 1); const u32 height = r32(sky + 0x14);
        w32(up, 0); w32(up + 4, 0); w32(up + 8, height ? (height - u32(s32(r32(EyeFine + 8)) >> 10)) / 24 : 0);       // it moves a little against the camera's height
        motion_sky(height ? (height - s32(r32(EyeFine + 8)) / 1024.0) / 24 : 0);
        to::ApplyMatrixLV(ViewRotation, up, seen); shift(seen); guest(set_rotation, ViewRotation);
        const u32 mesh = data + r32(data + 0x28) + r16(sky + 0x0c) * 0x28u;
        if (const u32 model = r32(mesh + 0x0c)) { draw_sky_model(model); w32(SkySlot, r32(SkySlot) - 4); }
        if (r32(mesh + 4) & 0x20000) break;             // covers everything
    }
    clip({0, 0, s32(Across), s32(Tall)}, s32(r32(SkySlot)) - 1); w32(SkyWindowCount, 0); }
void animate_section_meshes(u32 a0) {                          // by its address, for the water's corners in the smooth motion
    const u32 data = a0; if (!r32(data + ANIMATED)) return;
    const u32 list = linked(data + ANIMATED), meshes = linked(data + MESHES); for (u32 i = 0; i < r16(list); ++i) guest(movers_hook, linked(meshes + r16(list + 2 + i * 2) * 4u)); }
}
