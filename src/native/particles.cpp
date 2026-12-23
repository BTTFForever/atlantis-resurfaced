// Effects, translated exactly from the console's code. The names and layouts are in particles.h.
// Code of other parts is called with guest(), in the original's order: it sees the same memory at each call.
// Random numbers: chance() draws from the generator that steers the game, visual() from the one for looks. Each draw changes what later ones give,
// so their number and order are the original's. A limit of 0 draws nothing.
#include "particles.h"
#include "calls.h"
#include <algorithm>

namespace atl {
namespace particles {
namespace {
using math::plus; using math::difference; using math::times; using math::magnitude; using math::sine; using math::cosine; using math::Vector; using math::load_vector; using math::store_vector;
#ifdef ATLANTIS_EU
constexpr bool Europe = true;                           // the later version of the game: looks whether there was room for a new particle
#else
constexpr bool Europe = false;
#endif
// The game's memory
constexpr u32 Player = at(0x80095e84, 0x800961f0), Camera = at(0x80095e88, 0x800961f4), Sections = at(0x800967a8, 0x80096b28), Steps = at(0x80095c08, 0x80095f78), Clock = at(0x800963dc, 0x80096760), CommonFile = at(0x8009604c, 0x800963b8),
              LevelFile = at(0x800967a0, 0x80096b20), ActiveList = at(0x800966e0, 0x80096a60), DrawingMemory = at(0x80096c48, 0x80096fc8), View = at(0x80096b60, 0x80096ee0), CameraFine = at(0x80096c50, 0x80096fd0), ArcCosines = at(0x8008a4b4, 0x8008a824);
constexpr u32 Kinds_ = at(0x80089d04, 0x8008a074), Colours = at(0x80095bbc, 0x80095f2c), Gravity = at(0x8009671c, 0x80096a9c), FirstFree = at(0x800966c0, 0x80096a40), Oldest = at(0x800966c4, 0x80096a44), Newest = at(0x800966c8, 0x80096a48),
              Block_ = at(0x800966cc, 0x80096a4c), EffectModel = at(0x800948c4, 0x80094c34), OutOfItems = at(0x80095498, 0x80095808), HeldButtons = at(0x800999a8, 0x80099d28);
constexpr u32 TrailKinds = at(0x80088dd4, 0x80089144), FreePoints = at(0x80096610, 0x80096990), Points = at(0x800971f8, 0x80097578), TrailLists = at(0x80098bf8, 0x80098f78), Weathers = at(0x800967c0, 0x80096b40), WeatherAbout = at(0x80095c24, 0x80095f94);
constexpr u32 WEATHERS = 3, WEATHER_POINTS = 128;

// Code of other parts
constexpr u32 turn_towards = 0x80012308, stopped_for_ever = at(0x80025e84, 0x80025fb4), play_sound = at(0x8002869c, 0x800287c0), placement_get_entity = at(0x8002d414, 0x8002d608), update_animation = at(0x80039fd8, 0x8003a220), script_is_class = at(0x8003e098, 0x8003e2e0), item_heap_alloc = at(0x8003f500, 0x8003f6c0), spawn_owned_like = at(0x8003fc78, 0x8003fe38), file_load = at(0x80042a74, 0x80042c34), find_file = at(0x80043660, 0x80043820), texture_index = at(0x800444d8, 0x80044698),
              model_index = at(0x80044558, 0x80044718), section_at_position = at(0x80049658, 0x80049818), fill_memory = at(0x80061670, 0x80061920), allocate_memory = at(0x80069aac, 0x80069da8),
              free_memory = at(0x80069c4c, 0x80069f48), join_free_memory = at(0x80069ea4, 0x8006a1a0);
constexpr u32 mesh_draw = at(0x8004c848, 0x8004ca08), draw_state_defaults = at(0x8004ee78, 0x8004f038);
// These two are ours, but other files put themselves in between, so they too are called at their address
constexpr u32 weather_draw = at(0x8004fb38, 0x8004fcf8), draw_trail = at(0x80060ef0, 0x800611a0), draw_actor_shadow = at(0x8005ed24, 0x8005efd4);

// Entity and body: the parts this code uses
constexpr u32 E_FLAGS = 0, E_FLAGS2 = 4, SCRIPT = 8, BODY = 0x0c, CONTROL = 0x14, PLACEMENT = 0x18, SCRATCH = 0x1c, EMITTER = 0x28, ITEM = 0x2c, E_OWNER = 0x38, NEXT_ACTIVE = 0x50, LISTED = 0x9e;
enum EntityFlags : u32 { Solid = 4, Drawn = 0x80, JustMade = 0x100, Finished = 0x200, NoGroundEffect = 0x800000, HasParticles = 0x20000000 };
enum EntityFlags2 : u32 { FacesCamera = 0x4000000, HasFloorFlags = 0x20000000 };
constexpr u32 B_SPEED = 0x18, ROLL = 0x28, PITCH = 0x2a, HEADING = 0x2c, ON_FLOOR = 0x3c, SCALE = 0x48, TINT = 0x50, B_FILE = 0x58, SKELETON = 0x5c, LIGHT = 0x60, MODEL = 0x64, B_COUNT = 0x68, B_OPACITY = 0x6a, B_SECTION = 0x6c, B_DAMAGE = 0x6e,
              TOUCHES = 0x74, GROUND = 0x77, WATER = 0x78, STEP = 0x7a, TRAIL_LENGTH = 0x7b, SHADOW_MODEL = 0x7e, SHADOW = 0x80, FLOOR_SECTION = 0x82, FLOOR = 0x84, FLOOR_POLY = 0x8c, FLOOR_RECORD = 0x90, STANDS_ON = 0x94, B_SEEN = 0x98,
              B_SIZE = 0xa8, CENTRE = 0xaa, MODEL_RADIUS = 0xb0;
// Bones of a skeleton made by a script: place, then
constexpr u32 BONES = 8, BONE_BYTES = 32, BONE_PITCH = 0x0e, BONE_HEADING = 0x10, GROWN = 0x12, FADED = 0x17, BONE_FLAGS = 0x18, BONE_MODEL = 0x1a;
enum BoneFlags : u32 { TurnsXyz = 1, NoModel = 4 };

s32 word(u32 a) { return s32(r32(a)); }
s32 half(u32 a) { return s16(r16(a)); }
s32 byte(u32 a) { return s8(r8(a)); }
void add_to(u32 a, s32 v) { w32(a, plus(r32(a), u32(v))); }
void add_half(u32 a, s32 v) { w16(a, u32(r16(a)) + u32(v)); }
void set_bits(u32 a, u32 v) { w32(a, r32(a) | v); }
bool has(u32 a, u32 bits) { return (r32(a) & bits) != 0; }
s32 left(s32 a, int n) { return s32(u32(a) << n); }
s32 quotient(s32 a, s32 b) { return !b ? (a < 0 ? 1 : -1) : b == -1 ? s32(0u - u32(a)) : a / b; }     // the console divides by zero without a fault
s32 chance(s32 limit) { return limit ? math::below(math::gameplay_random(), limit) : 0; }             // 0 to limit - 1
s32 visual(s32 limit) { return limit ? math::below(math::random(math::visual), limit) : 0; }
s32 any_visual() { return s32(math::random(math::visual)); }                                         // 0 to 65535
s32 any_angle() { return any_visual() & 0xfff; }
s32 sine4(s32 a) { return sine(a) * 4; }                // 1 is 16384
s32 cosine4(s32 a) { return cosine(a) * 4; }
u32 player_body() { return r32(r32(Player) + BODY); }
void copy_place(u32 to, u32 from) { store_vector(to, load_vector(from)); }
bool just_made(u32 e) { return has(e + E_FLAGS, JustMade); }
void finish(u32 e) { set_bits(e + E_FLAGS, Finished); }
void set_radius(u32 body, s32 v) { w32(body + B_SIZE, (r32(body + B_SIZE) & 0xffff0003) | (u32(v) & 0x3fff) << 2); }
bool file_ready(u32 file) { return file && word(file + 4) < 0; }                                     // its data is in memory: an address
bool section_in_use(s32 section) { return byte(r32(Sections) + u32(section) * 10) > 0; }

struct Block { u32 a, n; explicit Block(u32 bytes) : n(bytes) { a = cpu->gpr[29] -= n; } ~Block() { cpu->gpr[29] += n; } Block(const Block&) = delete; operator u32() const { return a; } };     // on the game's stack
template <class... More> u32 call(u32 fn, u32 a, u32 b, u32 c, u32 d, More... more) {       // more than four arguments: the rest goes on the stack, where guest() will leave it
    const u32 rest[] = {u32(more)...}; Block room(0x40); u32 to = cpu->gpr[29] - 0x20 + 0x10; for (u32 v : rest) { w32(to, v); to += 4; } return guest(fn, a, b, c, d);
}
u32 stacked(int i) { return r32(cpu->gpr[29] + u32(i) * 4); }                                // an argument after the fourth
bool marker(u32 e, u32 id, u32 out) { return to::get_marker_world_position_fast_stack(e, id, out, 8) == id; }    // out: 16 bytes, the place and a word that goes with it

// ---- What the drawing goes through. Matrices for the model drawing and for trails go into the maths unit.
void set_matrix(const math::Matrix& m) {
    u32* c = cpu->gte_ctrl; for (int i = 0; i < 4; ++i) c[i] = u32(u16(m.m[i * 2])) | u32(u16(m.m[i * 2 + 1])) << 16; c[4] = u32(s32(m.m[8]));
}
void set_origin(Vector v) { cpu->gte_ctrl[5] = u32(v.x); cpu->gte_ctrl[6] = u32(v.y); cpu->gte_ctrl[7] = u32(v.z); }
void set_view() { set_matrix(math::load_matrix(View)); set_origin(load_vector(View + 0x14)); }        // the camera
void draw_shadow_model(u32 file, s32 number, u32 body, u32 opacity) {
    to::draw_state_defaults();
    w32(0x1f800004, file); w32(0x1f800008, r32(file + 4)); w32(0x1f800010, body + LIGHT); w32(0x1f800014, opacity << 24 | 0x808080);
    const u32 data = r32(file + 4); to::mesh_draw(data + r32(data + 0x28) + u32(number) * 40, body + B_SEEN, u32(number), 0);
}

// ---- The particles
u32 kind_record(s32 kind) { return r32(Kinds_ + u32(kind) * 4); }
void link_free_list() {
    const u32 first = r32(Block_); w32(Newest, 0); w32(Oldest, 0); w32(FirstFree, first);
    for (u32 i = 0; i < COUNT; ++i) { const u32 p = first + i * BYTES, after = p + BYTES; w32(p + NEXT, i == COUNT - 1 ? 0 : after); w32(p + NEWER, i ? after : 0); }
}
void alloc_all() { w32(Block_, to::item_heap_alloc(COUNT * BYTES, 1, 3)); link_free_list(); }
void clear_all() { to::fill_memory(r32(Block_), 0, COUNT * BYTES); link_free_list(); }

u32 set_up(s32 kind, u32 place, s32 section, u32 p, u32 owner) {      // 0: the file has no such texture. The particle then stays in the list as it was
    const u32 record = kind_record(kind); const u32 file = to::find_file(r32(record)); w32(p + FILE_, file); if (!file_ready(file)) to::file_load(file, 5);
    const s32 texture = s32(to::texture_index(r32(p + FILE_), r32(record + KIND_TEXTURE))); if (texture < 0) return 0;
    w16(p + TEXTURE, u32(texture)); w16(p + KIND, u32(kind)); w16(p + FLAGS, r16(record + KIND_FLAGS) | Fresh);
    if (const s32 colour = byte(record + KIND_COLOUR); colour > 0) { w32(p + COLOUR, r32(Colours + u32(colour) * 4)); w16(p + FLAGS, r16(p + FLAGS) | Coloured); }
    w16(p + SIZE, r16(record + KIND_SIZE)); w16(p + LIFE, r16(record + KIND_LIFE)); w16(p + DAMAGE, r16(record + KIND_DAMAGE)); w8(p + REACH, r8(record + KIND_REACH)); w8(p + IMPORTANCE, r8(record + KIND_IMPORTANCE));
    w32(p + HANDLER, r32(record + KIND_HANDLER)); copy_place(p + PLACE, place); w16(p + OPACITY, 255); store_vector(p + SPEED, {0, 0, 0}); store_vector(p + OWN_A, {0, 0, 0});
    for (u32 i = 0; i < 6; i += 2) { w16(p + HALF_A + i, 0); w16(p + ANGLES + i, 0); }
    w16(p + SECTION, section == -1 ? to::section_at_position(place, 0) : u32(section));
    if (owner) { w32(p + OWNER, owner); set_bits(owner + E_FLAGS, HasParticles); }
    return p;
}
u32 find_replaceable(s32 importance) { for (u32 p = r32(Oldest); p; p = r32(p + NEWER)) if (r8(p + IMPORTANCE) <= importance) return p; return 0; }
u32 spawn(s32 kind, u32 place, s32 section, u32 owner) {
    u32 p = r32(FirstFree);
    if (p) {
        const u32 newest = r32(Newest); w32(newest ? newest + NEWER : Oldest, p);
        const u32 after = r32(p + NEXT); w32(p + NEWER, 0); w32(Newest, p); w32(FirstFree, after); w32(p + NEXT, newest);
    } else if (p = find_replaceable(half(kind_record(kind) + KIND_IMPORTANCE)); !p) return 0;     // it keeps its place in the list
    return set_up(kind, place, section, p, owner);
}
u32 spawn_xyz(s32 kind, Vector v, s32 section) { Block place(16); store_vector(place, v); return spawn(kind, place, section, 0); }
u32 spawn_at_body(s32 kind, u32 body, u32 owner) { return spawn(kind, body, half(body + B_SECTION), owner); }
u32 spawn_whole_units(s32 kind, u32 at) { const Vector v = load_vector(at); return spawn_xyz(kind, {left(v.x, 10), left(v.y, 10), left(v.z, 10)}, -1); }
void spawn_burst(s32 kind, u32 middle, s32 spread, s32 count, s32 speed) {     // one less than the count
    auto either_way = [](s32 most) { return difference(visual(left(most, 1)), most); };
    for (s32 i = 1; i < count; ++i) {
        Vector v; v.x = s32(plus(r32(middle), u32(either_way(spread)))); v.y = s32(plus(r32(middle + 4), u32(either_way(spread)))); v.z = s32(plus(r32(middle + 8), u32(either_way(spread))));
        const u32 p = spawn_xyz(kind, v, -1); if (!p) return;
        for (u32 k = 0; k < 12; k += 4) w32(p + SPEED + k, u32(either_way(speed)));
        add_to(p + PLACE, left(word(p + SPEED), 2)); add_to(p + PLACE + 4, left(word(p + SPEED + 4), 2)); add_to(p + PLACE + 8, times(word(p + SPEED + 8), 3));
        if (half(p + LIFE) < 1) w16(p + LIFE, 1);
    }
}
void update_all() {
    u32 before = 0;
    for (u32 p = r32(Newest); p;) {
        add_half(p + LIFE, -1);
        if (!r16(p + LIFE) || r16(p + FLAGS) & Ends) {
            const u32 after = r32(p + NEXT); if (p == r32(Oldest)) w32(Oldest, r32(p + NEWER));
            w32(before ? before + NEXT : Newest, after); w32(after + NEWER, before);      // for the last one this writes to address 4, as the original does
            w32(p + NEXT, r32(FirstFree)); w32(FirstFree, p); p = after; continue;
        }
        if (r16(p + FLAGS) & Falls) add_to(p + SPEED + 8, -half(r32(Gravity)));
        if (r16(p + FLAGS) & SlowsDown) for (u32 i = 0; i < 12; i += 4) w32(p + SPEED + i, u32(times(word(p + SPEED + i), 1003) >> 10));
        for (u32 i = 0; i < 12; i += 4) add_to(p + PLACE + i, word(p + SPEED + i));
        if (const u32 handler = r32(p + HANDLER)) guest(handler, p);
        if (r16(p + FLAGS) & Hits) to::particle_hit_characters(p);
        w16(p + FLAGS, r16(p + FLAGS) & ~u32(Fresh)); before = p; p = r32(p + NEXT);
    }
}
void end_it(u32 p) { w16(p + FLAGS, r16(p + FLAGS) | Ends); }
void owner_removed(u32 owner) {                         // they end in the next step. Until then the player stands in: their handlers look at the owner
    const u32 player = r32(Player); for (u32 p = r32(Newest); p; p = r32(p + NEXT)) if (r32(p + OWNER) == owner) { w32(p + OWNER, player); end_it(p); }
}
void kill_by_pack(u32 pack) { for (u32 p = r32(Newest); p; p = r32(p + NEXT)) if (r32(r32(p + FILE_) + 8) == pack) end_it(p); }

// ---- What each kind of particle does in a step. Its speed has moved it already.
bool fresh(u32 p) { return r16(p + FLAGS) & Fresh; }
void fade(u32 p, s32 each) { w16(p + OPACITY, u32(half(p + LIFE) * each)); }       // by the steps left
void grow(u32 p, s32 by) { add_half(p + SIZE, by); }
void colour(u32 p, s32 r, s32 g, s32 b) { w8(p + COLOUR, u32(r)); w8(p + COLOUR + 1, u32(g)); w8(p + COLOUR + 2, u32(b)); }
u32 owner_body(u32 p) { return r32(r32(p + OWNER) + BODY); }
void use_ring(u32 p) { const u32 file = to::find_file(0x1000008); w32(p + FILE_, file); w16(p + TEXTURE, to::texture_index(file, 0x5000026)); }

void bubble_rise(u32 p) {                               // OWN_C: the height of the water surface
    if (fresh(p)) {
        w16(p + SIZE, u32(half(p + SIZE) * ((any_visual() & 3) + 4) / 8)); w16(p + HALF_B, u32(any_angle())); w16(p + OPACITY, 125); w32(p + OWN_A, r32(p + PLACE)); w32(p + OWN_B, r32(p + PLACE + 4));
    }
    w32(p + SPEED + 8, u32(half(p + SIZE) * 16));
    if (word(p + PLACE + 8) < word(p + OWN_C)) {
        const s32 turn = r16(p + HALF_B); w32(p + PLACE, plus(r32(p + OWN_A), u32(sine(turn) * 2))); w32(p + PLACE + 4, plus(r32(p + OWN_B), u32(cosine(turn) * 2))); w16(p + HALF_B, u32(turn + 256) & 0xfff);
        if (half(p + LIFE) < 25) fade(p, 5);
        return;
    }
    const u32 texture = r16(p + TEXTURE); if (texture != to::texture_index(r32(p + FILE_), 0x5000026) || r32(p + FILE_) != to::find_file(0x1000008)) { use_ring(p); w16(p + LIFE, 2); }
    w16(p + OPACITY, 125); w32(p + PLACE + 8, r32(p + OWN_C));
}
void bubble_small(u32 p) {
    if (fresh(p)) w16(p + SIZE, u32(half(p + SIZE) * ((any_visual() & 3) + 4) / 4));
    w32(p + SPEED + 8, u32(half(p + SIZE) * 4)); if (half(p + LIFE) < 25) fade(p, 5);
}
void puff_grow(u32 p) {
    if (fresh(p)) { w16(p + LIFE, u32(visual(5) + 5)); w32(p + SPEED + 8, u32((visual(5) + 1) * 1024)); }
    grow(p, 102); fade(p, 5);
}
// Thrown out before the player in a wide or narrow fan. On a floor of some kind it has the floor's colour and starts where it was made.
void surface_colour(u32 p) {
    const u32 surface = r8(r32(r32(Player) + CONTROL) + 0xaa);
    if (surface == 2) { const s32 v = visual(128) + 127; colour(p, v, v, 255); }
    else if (surface < 2) { const s32 v = visual(30); colour(p, v + 30, v + 20, 0); }
    else if (surface == 3) { const s32 v = visual(64); colour(p, v, v, v); }
}
void throw_from_player(u32 p, bool by_surface, bool grit) {
    const u32 body = player_body(), from = by_surface ? p + PLACE : body; const s32 fan = by_surface ? 0x800 : 0x400, turn = half(body + HEADING) + visual(fan) - fan / 2;
    w32(p + PLACE, plus(r32(from), u32(sine(turn) * 12))); w32(p + PLACE + 4, plus(r32(from + 4), u32(cosine(turn) * 12))); w32(p + SPEED, u32(sine4(turn))); w32(p + SPEED + 4, u32(cosine4(turn)));
    if (by_surface) surface_colour(p);
    w16(p + LIFE, u32(visual(5) + 15));
    if (!grit) { w32(p + SPEED + 8, u32(difference((visual(5) + 5) * 1024, word(body + B_SPEED + 8)))); return; }
    w32(p + SPEED + 8, u32(difference(visual(10) * 1024 + 0x7800, word(body + B_SPEED + 8)))); w16(p + OPACITY, by_surface ? 255 : 128); w16(p + SIZE, u32(visual(100) + 50));
}
void spray_at_player(u32 p) { if (fresh(p)) throw_from_player(p, false, false); grow(p, 204); fade(p, 7); }
void grit_at_player(u32 p) { if (fresh(p)) throw_from_player(p, false, true); }
void dust_by_surface(u32 p) { if (fresh(p)) throw_from_player(p, true, false); grow(p, 204); fade(p, 12); }
void grit_by_surface(u32 p) { if (fresh(p)) throw_from_player(p, true, true); }

void smoke_rise(u32 p) {
    if (fresh(p)) { const s32 by = (any_visual() & 3) + 4; w16(p + OPACITY, 50); w32(p + SPEED + 8, 0x1400); w16(p + SIZE, u32(half(p + SIZE) * by)); }
    grow(p, 20); if (half(p + LIFE) < 25) fade(p, 2);
}
void blue_sparkle(u32 p) {
    if (fresh(p)) { w16(p + SIZE, u32(visual(128) + 128)); w16(p + LIFE, u32(visual(10) + 16)); for (u32 i = 0; i < 12; i += 4) add_to(p + PLACE + i, visual(0x5000) - 0x2800); }
    const s32 v = visual(64) + 128; colour(p, v, v, 255); fade(p, 8);
}
void grow_fade(u32 p) { if (fresh(p)) w16(p + LIFE, u32(visual(10) + 5)); grow(p, 20); fade(p, 10); }
void footprint(u32 p) { fade(p, 6); }
void footprint_lasting(u32 p) { w16(p + LIFE, 90); }
void water_droplet(u32 p) {                             // OWN_A: the height it started from
    if (fresh(p)) {
        w32(p + OWN_A, r32(p + PLACE + 8)); const s32 turn = visual(0xfff); const bool small = half(p + KIND) == SmallDroplet;
        w32(p + SPEED, u32(sine(turn) * (small ? 2 : 4))); w32(p + SPEED + 4, u32(cosine(turn) * (small ? 2 : 4))); const s32 up = visual(0xa000) + 0x5000; w32(p + SPEED + 8, u32(small ? up / 2 : up));
    }
    if (word(p + PLACE + 8) > word(p + OWN_A) || word(p + SPEED + 8) >= 0) return;
    store_vector(p + SPEED, {0, 0, 0}); w16(p + LIFE, 1); w32(p + PLACE + 8, r32(p + OWN_A)); spawn(SmallRipple, p + PLACE, half(p + SECTION), 0);
}
void ripple_small(u32 p) { if (fresh(p)) w16(p + OPACITY, 125); if (half(p + LIFE) < 5) fade(p, 25); grow(p, 100); }
void ripple_swimmer(u32 p) { if (fresh(p)) { w16(p + OPACITY, 60); grow(p, 500); } if (half(p + LIFE) < 10) fade(p, 6); grow(p, 50); }

void start_spiral(u32 p) {
    w32(p + OWN_A, r32(p + PLACE)); w32(p + OWN_B, r32(p + PLACE + 4)); w32(p + OWN_C, 0x400); w16(p + HALF_B, u32(any_visual() % 0xfff)); w16(p + LIFE, u32(visual(32) + 32));
}
void move_on_spiral(u32 p) {                            // the further it has turned, the wider
    const s32 turn = half(p + HALF_B); add_to(p + PLACE + 8, 0x1400);
    w32(p + PLACE, plus(r32(p + OWN_A), 0u - u32(sine4(turn) * turn >> 11))); w32(p + PLACE + 4, plus(r32(p + OWN_B), 0u - u32(cosine4(turn) * turn >> 11))); add_half(p + HALF_B, 300);
}
void spiral_out(u32 p) { if (fresh(p)) start_spiral(p); fade(p, 2); move_on_spiral(p); add_to(p + OWN_C, 0x200); }
void spiral_fade(u32 p) {
    if (fresh(p)) { start_spiral(p); w16(p + OPACITY, u32(visual(48) + 95)); }
    move_on_spiral(p); if (r16(p + OPACITY) < 5) end_it(p); else add_half(p + OPACITY, -4);
}
void emit_spiral(u32 p) {                               // looks for "fresh" in the wrong place, the steps left: a spiral at every second step
    if (half(p + LIFE) & 1) spawn(Spiral, p + PLACE, -1, 0);
    w16(p + OPACITY, 0);
}
void above_player(u32 p) {                              // there is something to use here; not while the player does something else
    if (fresh(p)) w16(p + OPACITY, 0);
    const u32 control = r32(r32(Player) + CONTROL), near = control + 0x9c, thing = half(near) == -1 ? 0 : to::placement_get_entity(u32(half(near)));
    if (!thing || (r32(thing) & 0x220) != 0x20) { w16(near, 0xffff); end_it(p); return; }
    const u32 script = r32(r32(Player) + SCRIPT); auto does = [&](u32 what) { return (to::script_is_class(r32(script + 4), what) & 0xff) != 0; };
    const bool busy = !does(2) && !does(1), away = busy || byte(control + 0x69) == 1 || r32(HeldButtons) & 1; const s32 now = r16(p + OPACITY);
    w16(p + OPACITY, u32(away ? std::max(now - 32, 0) : std::min(now + 32, 255)));
    w16(p + FLAGS, r16(p + OPACITY) ? r16(p + FLAGS) & ~u32(Hidden) : r16(p + FLAGS) | Hidden); w16(p + LIFE, 100);
    Block head(16); if (marker(r32(Player), 0x7000006, head)) { copy_place(p + PLACE, head); add_to(p + PLACE + 8, 0x11800); } else copy_place(p + PLACE, player_body());
}
void glow_on_hands(u32 p) {                             // OWN_A: 0 and 1 are the hands, more than that the whole body
    const s32 hand = word(p + OWN_A);
    if (fresh(p)) { w16(p + OPACITY, 255); w16(p + SIZE, 0x1400); if (hand < 2) w16(p + LIFE, 60); colour(p, 128, 128, 255); }
    add_half(p + LIFE, -1);
    if (hand >= 2) { copy_place(p + PLACE, owner_body(p)); w16(p + SIZE, 0xc00); return; }
    Block out(16); if (marker(r32(p + OWNER), u32(hand) + 0x6000016, out)) copy_place(p + PLACE, out);
    w16(p + OPACITY, u32(half(p + LIFE) * 200 / 60)); w16(p + SIZE, u32(half(p + LIFE) * 0x1400 / 60));
}
void pickup_flash(u32 p) {                              // OWN_A: what was picked up
    if (fresh(p)) {
        const s32 what = word(p + OWN_A); w16(p + OPACITY, 255);
        if (what == 9) colour(p, 128, 255, 255); else if (what == 10) colour(p, 255, 255, 128); else if (what == 11) colour(p, 255, 128, 255);
    }
    grow(p, 81); if (half(p + LIFE) < 5) add_half(p + OPACITY, -51);
}
void glow_on_owner(u32 p) { copy_place(p + PLACE, owner_body(p)); w16(p + OPACITY, 125); w16(p + LIFE, 200); }
void random_size_fade(u32 p) { if (fresh(p)) grow(p, visual(0x1000)); w16(p + OPACITY, std::min(u32(half(p + LIFE) * 2) & 0xffff, 255u)); }
void arc_end(u32) {}
void jump_fall_fade(u32 p) {
    if (fresh(p)) { w16(p + OPACITY, 255); w32(p + SPEED + 8, u32((visual(8) + 14) * 1024)); }
    if (word(p + SPEED + 8) > -4000) add_to(p + SPEED + 8, -0x47c);
    if (r16(p + OPACITY) < 17) end_it(p); else add_half(p + OPACITY, -16);
}
void bubble_quick(u32 p) {
    if (fresh(p)) w32(p + SPEED + 8, 0x7800);
    if (half(p + LIFE) >= 10) return;
    grow(p, 61); if (const s32 v = r16(p + OPACITY); v > 10) w16(p + OPACITY, u32(v - v / 5));
}
void rise_steadily(u32 p) { add_to(p + PLACE + 8, 0x2000); }
void jet_flame(u32 p) { grow(p, 102); if (const s32 v = r16(p + OPACITY); half(p + LIFE) < 6 && v > 10) w16(p + OPACITY, u32(v - v / 3)); }
void jet_cloud(u32 p) {                                 // OWN_B: steps until it only rises
    const s32 seen = r16(p + OPACITY); if (half(p + LIFE) < 11) { if (seen < 21) end_it(p); else add_half(p + OPACITY, -10); } else if (seen < 150) add_half(p + OPACITY, 10);
    if (half(p + SIZE) < 0xa66) grow(p, 61);
    if (word(p + OWN_B) > 0) { const s32 n = word(p + OWN_B) - 1; w32(p + OWN_B, u32(n)); w32(p + SPEED + 8, u32((21 - n) / 6 * 1024)); }
    if (!r32(p + OWN_B)) store_vector(p + SPEED, {0, 0, 0x2400});
}
void swarm(u32 p) {                                     // OWN_A, OWN_B, OWN_C: where it is, from its owner
    const u32 body = owner_body(p); auto kick = [](s32 most) { return visual(most * 2) - most; }; constexpr s32 Far = 0x14000;
    if (fresh(p)) {
        w16(p + OPACITY, 255); w16(p + SIZE, u32(visual(0x400) + 409)); const s32 r = visual(56) + 188, g = visual(64) + 128; colour(p, r, g, 0);
        for (u32 i = 0; i < 12; i += 4) w32(p + SPEED + i, u32(kick(0x1800)));
        for (u32 i = 0; i < 12; i += 4) add_to(p + OWN_A + i, visual(0xfff) - 0x800);
    }
    w16(p + LIFE, 20);
    if (visual(500) > 490) { w32(p + SPEED, u32(kick(0x1800))); w32(p + SPEED + 4, u32(kick(0x1800))); w32(p + SPEED + 8, u32(kick(0xc00))); }
    auto back = [](s32 v) { return difference(0, v) / 24; };
    if (magnitude(word(p + OWN_C)) > Far) { add_to(p + OWN_C, word(p + SPEED + 8)); w32(p + SPEED + 8, u32(back(word(p + OWN_C)))); add_to(p + SPEED + 8, kick(0xc00)); }
    w16(p + SIZE, u32(visual(614) + 409));
    for (u32 i = 0; i < 12; i += 4) { add_to(p + OWN_A + i, word(p + SPEED + i)); w32(p + PLACE + i, plus(r32(body + i), r32(p + OWN_A + i))); }
    if (magnitude(word(p + OWN_B)) <= Far && magnitude(word(p + OWN_A)) <= Far) return;
    for (u32 i = 0; i < 8; i += 4) { s32 v = back(word(p + OWN_A + i)); v = s32(plus(u32(v), u32(kick(0x1800)))); w32(p + SPEED + i, plus(u32(v), v < 1 ? u32(-0x1000) : 0x1000)); }
}
void drip(u32 p) {                                      // OWN_A: where it lands. Its speed is 0 from then on
    if (fresh(p)) w32(p + SPEED + 8, u32(-0x7800));
    if (!r32(p + SPEED + 8)) { if (half(p + SIZE) < 0x400) grow(p, 307); if (r16(p + OPACITY) > 10) add_half(p + OPACITY, -24); return; }
    if (word(p + PLACE + 8) >= word(p + OWN_A)) return;
    call(play_sound, 0x276, p + PLACE, 255, 0x2000, 0x8000); w16(p + LIFE, 3); w32(p + SPEED + 8, 0); w32(p + PLACE + 8, r32(p + OWN_A)); w16(p + FLAGS, r16(p + FLAGS) | LiesFlat); use_ring(p);
}
void drift_up(u32 p) {
    if (fresh(p)) {
        const s32 size = half(p + SIZE) * ((any_visual() & 3) + 2) / 5; w16(p + SIZE, u32(size)); w32(p + OWN_A, u32(any_angle()));
        w32(p + OWN_C, r32(p + PLACE)); w16(p + HALF_A, r32(p + PLACE + 4)); add_to(p + SPEED + 8, s16(size) * 10);
    }
    const s32 turn = word(p + OWN_A); add_to(p + PLACE, sine4(turn) / 16); add_to(p + PLACE + 4, cosine4(turn) / 16); w32(p + OWN_A, plus(u32(turn), 256) & 0xfff);
    w16(p + OPACITY, 255);                              // the original works out a fade for the last steps and then overwrites it with this
}
void drift_sideways(u32 p) { if (fresh(p)) { w16(p + SIZE, 307); w16(p + OPACITY, 64); w32(p + SPEED + 4, 0x2000); } }
void rise_grow(u32 p) {
    if (fresh(p)) { w32(p + OWN_C, u32(any_angle())); w32(p + OWN_A, r32(p + PLACE)); w32(p + OWN_B, r32(p + PLACE + 4)); if (half(p + KIND) == HugeRiser) w16(p + SIZE, u32(chance(5) * 1024 + 1024)); }
    w32(p + SPEED + 8, u32(half(p + SIZE) * 16)); const s32 turn = word(p + OWN_C);
    w32(p + PLACE, plus(r32(p + OWN_A), u32(sine(turn) * 2))); w32(p + PLACE + 4, plus(r32(p + OWN_B), u32(cosine(turn) * 2))); w32(p + OWN_C, plus(u32(turn), 256) & 0xfff); fade(p, 6); grow(p, 100);
}
// The three angles are made as if out of 360, from numbers up to 4095
void random_directions(u32 p, s32 reach) { for (u32 i = 0; i < 12; i += 4) w32(p + OWN_A + i, u32(any_angle())); w16(p + HALF_A, u32(reach)); }
Vector towards(u32 p) { auto turn = [&](u32 i) { return word(p + OWN_A + i) * 4096 / 360; }; const s32 reach = half(p + HALF_A); return {sine4(turn(0)) * reach, cosine4(turn(4)) * reach, sine4(turn(8)) * reach}; }
void scatter_grow(u32 p) {
    if (fresh(p)) {
        const s32 kind = half(p + KIND); random_directions(p, kind == NearScatterA || kind == NearScatterB || kind == NearScatterC ? 3 : 10);
        const Vector to = towards(p); add_to(p + PLACE, to.x); add_to(p + PLACE + 4, to.y); add_to(p + PLACE + 8, to.z); w16(p + SIZE, u32(chance(2) * 1024 + 512)); w8(p + COLOUR + 1, u32(chance(255)));
    }
    fade(p, 6); grow(p, 100);
}
void burst_out(u32 p) {
    if (fresh(p)) { random_directions(p, 2); store_vector(p + SPEED, towards(p)); w16(p + SIZE, u32((any_visual() & 256) + 102)); w8(p + COLOUR + 1, u32(chance(255))); }
    fade(p, 6);
}
// Lights that circle a monster. HALF_A, HALF_B, HALF_C: three angles, each turning at its own speed. OWN_A: an angle for the distance.
// When the monster ends (its step is 100) they draw together for OWN_B steps, then fly apart.
s32 orbit_reach(u32 p, u32 body) {
    auto swing = [](s32 a) { return cosine4(a) / 1200; }; const s32 a = word(p + OWN_A), wait = word(p + OWN_B);
    if (r8(body + STEP) != 100) { w32(p + OWN_A, plus(u32(a), 33)); return swing(a) + 13; }
    if (wait < 1) { const s32 before = word(p + OWN_C); w32(p + OWN_A, plus(u32(a), a < before ? 66 : 33)); return s32(plus(u32(swing(a)), u32(times(quotient(a, before), 2)))) + 1; }
    w32(p + OWN_B, u32(wait - 1)); if (wait - 1 < 50 && a > 0x400) w32(p + OWN_A, u32(a - 56));
    return swing(word(p + OWN_A)) + 1;
}
void orbit(u32 p, bool large) {                         // the large ones go the other way round
    const u32 body = owner_body(p);
    if (fresh(p)) {
        const s32 kind = half(p + KIND); w16(p + OPACITY, large ? (kind == OrbitB ? 255 : 90) : kind == OrbitA ? 255 : 0); w16(p + SIZE, u32(large ? chance(0x2000) + 0x1400 : chance(0xc00) + 0x200));
        for (u32 i = 0; i < 6; i += 2) w16(p + HALF_A + i, u32(any_angle()));
        w32(p + OWN_A, u32(any_angle())); w32(p + OWN_B, 100); any_visual(); any_visual(); w8(p + COLOUR + 2, 0);       // two for a colour that is replaced below
        if (r8(body + STEP) == 100) { w32(p + OWN_C, r32(p + OWN_A)); w32(p + OWN_A, 0x78e); }
    }
    if (r16(p + OPACITY) < 255) add_half(p + OPACITY, 15);
    w16(p + LIFE, 20); const s32 a = half(p + HALF_A), b = half(p + HALF_B), c = half(p + HALF_C); w8(p + COLOUR, u32(cosine4(a) / 512 - (large ? 128 : 60))); w8(p + COLOUR + 1, u32(large ? sine4(a) / 512 + 56 : 196));
    const s32 reach = orbit_reach(p, body), up = (sine(large ? c + 1024 : c - 1024) + sine(c)) * 4; const Vector middle = load_vector(body);
    auto place = [&](u32 i, s32 from, s32 by) { w32(p + PLACE + i, plus(u32(from), u32(by))); };
    place(0, middle.x, times(large ? -sine4(a) : cosine4(a), reach)); place(4, middle.y, times(large ? -cosine4(b) : sine4(b), reach)); place(8, middle.z, s32(plus(u32(times(up, reach / 2)), large)));
    auto turn = [&](u32 angle, s32 odd, s32 even) { add_half(p + angle, r16(p + angle) & 1 ? odd : even); };
    turn(HALF_A, large ? 55 : 75, large ? 30 : 50); turn(HALF_B, large ? 55 : 75, large ? 90 : 100); turn(HALF_C, large ? 55 : 75, large ? 90 : 100);
}
void orbit_owner_a(u32 p) { orbit(p, false); }
void orbit_owner_b(u32 p) { orbit(p, true); }
void wander_near_owner(u32 p) {                         // its goals keep only 16 bits, and only the first is looked at: it goes to and fro about x = goal
    if (fresh(p)) { w16(p + OPACITY, 255); for (u32 i = 0; i < 3; ++i) w16(p + HALF_A + i * 2, plus(r32(p + OWN_A + i * 4), u32(chance(0x19000)))); colour(p, 0, 255, 0); }
    copy_place(p + OWN_A, owner_body(p)); w16(p + LIFE, 20); add_to(p + PLACE, word(p + PLACE) < half(p + HALF_A) + 0x1400 ? 0x1400 : -0x1400);       // so near to the goal it would choose another, but it never stops there
}
void blob_shadow(u32 p) {                               // flat below its owner, with the slope of the floor
    if (!r32(p + OWNER)) return;
    const u32 body = owner_body(p); w32(p + PLACE, r32(body)); w32(p + PLACE + 4, r32(body + 4)); w32(p + PLACE + 8, r32(body + (r32(body + STANDS_ON) ? 8 : FLOOR)));
    for (u32 i = 0; i < 6; i += 2) w16(p + ANGLES + i, r16(body + ON_FLOOR + i));
    w16(p + SIZE, u32(half(body + SCALE) * half(body + MODEL_RADIUS)) >> 8);
}

// ---- Trails: ribbons behind moving things. Beams and lightning use the same points.
u32 list_at(u32 n) { return TrailLists + n * 8; }
void trails_init() {
    for (u32 i = 0; i < POINTS; ++i) { const u32 p = Points + i * POINT_BYTES; w16(p + POINT_LIFE, 0xffff); w32(p, i == POINTS - 1 ? 0 : p + POINT_BYTES); }
    w32(FreePoints, Points); for (u32 n = 0; n < LISTS; ++n) { w32(list_at(n), 0); w32(list_at(n) + 4, 0); }
}
u32 allocate_point(u32 belongs) {                       // becomes the first of its trail
    const u32 p = r32(FreePoints); if (!p) return 0;
    w32(FreePoints, r32(p)); auto put_in = [&](u32 n, u32 after) { w32(p + POINT_FLAGS, (r32(p + POINT_FLAGS) & ~u32(ListNumber)) | n); w32(p, after); w32(list_at(n), p); return p; };
    for (u32 n = 0; n < LISTS; ++n) if (r32(list_at(n) + 4) == belongs) return put_in(n, r32(list_at(n)));
    for (u32 n = 0; n < LISTS; ++n) if (!r32(list_at(n))) { w32(list_at(n) + 4, belongs); return put_in(n, 0); }
    return 0;                                           // the original loses the point here
}
void free_points(u32 first) {                           // from this one to the end of the trail
    if (!first || first == r32(FreePoints)) return;
    u32 last = first; while (const u32 after = r32(last)) last = after;
    w32(last, r32(FreePoints)); w32(FreePoints, first); const u32 list = list_at(r8(last + POINT_FLAGS) & ListNumber); w32(list, 0); w32(list + 4, 0);
}
u32 add_points(u32 owner, u32 which, u32 kind, s32 count, u32 shown) {     // returns the last one, which is the first of the beam; 0 if there was no room for all
    const u32 belongs = owner << 8 | which | Beam; u32 last = 0;
    for (s32 i = 0; i < count; ++i) {
        const u32 p = allocate_point(belongs); if (!p) { free_points(last); return 0; }
        w16(p + POINT_LIFE, 127); w8(p + POINT_KIND, kind); w32(p + BELONGS, belongs); w32(p + POINT_FLAGS, (r32(p + POINT_FLAGS) & ~u32(Shown)) | (shown & 1) << 7); last = p;
    }
    return last;
}
void release_owner(u32 owner) {
    for (u32 n = 0; n < LISTS; ++n) { const u32 list = list_at(n), belongs = r32(list + 4); if ((belongs & 0xffffff00) == owner << 8) { if (belongs & Beam) free_points(r32(list)); else w32(list + 4, Orphan); } }
}
void add_segment(u32 e, u32 marker_a, u32 marker_b, u32 kind) {
    Block a(16), b(16); const u32 found_a = to::get_marker_world_position(e, marker_a, a, 1), found_b = to::get_marker_world_position(e, marker_b, b, 1); if (found_a == 0xffffffff || found_b == 0xffffffff) return;
    const u32 belongs = (e << 8) + (marker_a & 0xff), p = allocate_point(belongs); if (!p) return;
    const u32 life = r8(TrailKinds + kind * 16 + TRAIL_LIFE), body = r32(e + BODY); w8(p + POINT_KIND, kind); w32(p + BELONGS, belongs); w16(p + POINT_LIFE, life);
    w32(p + POINT_FLAGS, (r32(p + POINT_FLAGS) & ~u32(UnderWater)) | Shown | (body && r8(body + WATER) == 2 ? u32(UnderWater) : 0));
    const s32 each = life ? s32(0x40000000 / (life << 15)) : 0;       // 1 / (life / 2)
    for (u32 i = 0; i < 12; i += 4) {
        const u32 from = r32(a + i) << 16, to = r32(b + i) << 16; w32(p + EDGE_A + i, from); w32(p + EDGE_B + i, to); w32(p + SPREAD + i, u32(math::multiply_16_16(difference(s32(from), s32(to)), each)));
    }
    const u32 wave = times(word(Clock), 5); w16(p + WAVE_A, wave >> 1); w16(p + WAVE_B, wave >> 1);
}
void widen(u32 p, s32 a, s32 b) { for (u32 i = 0; i < 12; i += 4) { const s32 by = word(p + SPREAD + i); add_to(p + EDGE_A + i, times(by, -a)); add_to(p + EDGE_B + i, times(by, b)); } }
void smoke(u32 p) {                                     // rises, sways and widens
    const s32 up = (visual(10) + 1) << 16, life = half(p + POINT_LIFE), sway = std::min(18 - life, 3) * 16;
    const s32 x = sine((life * 20 + half(p + WAVE_A)) * 11) * sway, y = cosine((life * 20 + half(p + WAVE_B)) * 11) * sway;
    for (u32 edge : {EDGE_A, EDGE_B}) { add_to(p + edge, x); add_to(p + edge + 4, y); add_to(p + edge + 8, up); }
    widen(p, 2, 2);
}
void update_trails() {
    for (u32 n = 0; n < LISTS; ++n) {
        u32 p = r32(list_at(n)), before = 0; auto flags = [&] { return u32(r8(TrailKinds + r8(p + POINT_KIND) * 16u + TRAIL_FLAGS)); }; if (!p || flags() & NeverAges) continue;
        for (; p; before = p, p = r32(p)) {
            add_half(p + POINT_LIFE, -1);
            if (half(p + POINT_LIFE) < 0) {
                if (r32(p)) { free_points(p); break; }
                w32(p, r32(FreePoints)); w32(FreePoints, p); if (before) w32(before, 0); else { w32(list_at(n), 0); w32(list_at(n) + 4, 0); }
                break;
            }
            if (flags() & WidensOneSide) widen(p, 0, 2);
            if (flags() & WidensBothSides) widen(p, 1, 1);
            if (flags() & Smokes) smoke(p);
        }
    }
}
void draw_trails() {
    if (!r32(DrawingMemory)) return;
    set_view(); for (u32 n = 0; n < LISTS; ++n) if (const u32 first = r32(list_at(n))) to::draw_trail(first);
}

// ---- Lightning: a jagged line through the points of a beam. Whole units.
s32 bolt_height(u32 kind) { switch (kind) { case 7: return 80; case 10: return 8; case 13: return 60; case 17: return 70; case 22: return 32; } return 35; }
void build_bolt(u32 p, Vector from, Vector to, s32 count) {
    const s32 high = bolt_height(r8(p + POINT_KIND)); math::gameplay_random();     // the original works out a direction and draws a number, and uses neither
    const s32 a[3] = {left(from.x, 16), left(from.y, 16), left(from.z, 16)}, z[3] = {left(to.x, 16), left(to.y, 16), left(to.z, 16)};
    for (s32 i = 0; i < count; ++i, p = r32(p)) {
        w16(p + POINT_LIFE, 127); const bool first = i == 0, last = i == count - 1;
        if (first || last) { for (u32 k = 0; k < 3; ++k) { const s32 v = (last ? z : a)[k]; w32(p + EDGE_A + k * 4, u32(v)); w32(p + EDGE_B + k * 4, u32(v)); } continue; }
        const s32 loose = (i > count / 2 ? count - i : i) * 32;       // most in the middle
        for (u32 k = 0; k < 3; ++k) { const s32 v = s32(plus(plus(u32(a[k]), u32(times(difference(z[k], a[k]) / count, i))), u32(left(chance(loose) - loose / 2, 16)))); w32(p + EDGE_A + k * 4, u32(v)); w32(p + EDGE_B + k * 4, plus(u32(v), k == 2 ? u32(high) << 16 : 0)); }
    }
}
Vector whole(Vector v) { return {v.x >> 10, v.y >> 10, v.z >> 10}; }
void bolt_from_object(u32 body, u32 beam, Vector to) { if (beam) { w16(beam + POINT_LIFE, 127); build_bolt(beam, whole(load_vector(body)), whole(to), 10); } }
void bolt_random_end(u32 body, u32 beam, s32 count, s32 reach) {
    if (!beam) return;
    w16(beam + POINT_LIFE, 127); const Vector from = whole(load_vector(body)); Vector to; to.x = from.x + chance(reach) - reach / 2; to.y = from.y + chance(reach) - reach / 2; to.z = from.z + chance(reach) - reach / 2; build_bolt(beam, from, to, count);
}

// ---- Emitters. Their settings come from a command in the animation script.
s32 range(u32 settings, u32 from, u32 to) { const s32 a = r16(settings + from), b = r16(settings + to); return b < a ? left(b - a, 20) >> 20 : b - a; }     // through 0 when the end is the smaller number
s32 tenth(s32 v) { return v / 10; }
s32 a_speed(u32 s) {
    const s32 low = byte(s + SLOWEST); if (byte(s + FASTEST) < low) { w8(s + SLOWEST, r8(s + FASTEST)); w8(s + FASTEST, u32(low)); }
    const s32 least = byte(s + SLOWEST); return least + visual(byte(s + FASTEST) - least);
}
void item_changes(u32 s, u32 item) {                    // how much it fades and grows a step
    const s32 life = r8(s + EM_LIFE);
    if (const s32 n = r8(s + FADE_IN)) w16(item + ITEM_FADE_IN, u32(128 / n));
    if (const s32 n = r8(s + FADE_OUT)) w16(item + ITEM_FADE_OUT, u32(quotient(128, life - n)));
    if (const s32 n = r8(s + GROW)) { w16(item + ITEM_SIZE, 0); w16(item + ITEM_GROW, u32(1024 / n)); }
    if (const s32 n = r8(s + SHRINK)) w16(item + ITEM_SHRINK, life == n ? 0 : u32(1024 / (life - n)));
}
void nearly_done(u32 s, u32 body) { const s32 steps = r16(s + STEPS); if (steps && half(body + B_COUNT) >= steps - r8(s + EM_LIFE)) w8(s + GOES_ON, 0); }       // what it makes now would live too long
// The first sort: every thing is a bone of the emitter's own skeleton, which is made here
void emitter_update(u32 e, u32 body) {
    const u32 s = r32(e + EMITTER); s32 heading = r16(s + HEADING_FROM), pitch = r16(s + PITCH_FROM); const s32 radius = r8(s + START_RADIUS);
    if (has(e + E_FLAGS2, FacesCamera)) guest(turn_towards, body, r32(r32(Camera) + BODY), body, 0x400);
    if (just_made(e)) {
        const u32 most = r8(s + MOST), items = to::skeleton_create_blank(body, most, 0, most * ITEM_BYTES, r32(s)); w32(s + ITEMS, items);
        if (!items) { guest(stopped_for_ever, 1, OutOfItems); return; }       // the original then stops for ever
        const u32 skeleton = r32(body + SKELETON); for (u32 i = 0; i < r16(skeleton); ++i) { const u32 bone = skeleton + BONES + i * BONE_BYTES; w16(bone + GROWN, 1024); w8(bone + FADED, 0); w16(bone + BONE_MODEL, to::model_index(r32(body + B_FILE), r32(s))); }
        w16(body + B_COUNT, 0);
    }
    const u32 skeleton = r32(body + SKELETON), bones = skeleton + BONES; auto bone_at = [&](u32 i) { return bones + i * BONE_BYTES; }; auto item_at = [&](u32 i) { return r32(s + ITEMS) + i * ITEM_BYTES; };
    if (word(s + ALIVE) < r8(s + MOST) || byte(s + GOES_ON)) for (s32 made = 0; made < r8(s + EACH_STEP); ++made) {
        u32 i = 0; while (i < r16(skeleton) && !(r16(bone_at(i) + BONE_FLAGS) & NoModel)) ++i;
        if (i == r16(skeleton)) break;
        const u32 bone = bone_at(i), item = item_at(i); w16(bone + BONE_FLAGS, r16(bone + BONE_FLAGS) & ~u32(NoModel)); w8(bone + FADED, 127); w16(bone + GROWN, 1024); w32(item + ITEM_AGE, 0);
        const s32 speed = a_speed(s), headings = range(s, HEADING_FROM, HEADING_TO), pitches = range(s, PITCH_FROM, PITCH_TO);
        if (pitches) pitch = (r16(s + PITCH_FROM) + visual(pitches)) & 0xfff;
        if (headings) heading = (r16(s + HEADING_FROM) + visual(headings)) & 0xfff;
        item_changes(s, item); if (r8(s + FADE_IN)) w8(bone + FADED, 0); if (r8(s + GROW)) w16(bone + GROWN, 0);
        pitch += 1024;                                  // without a range of pitches each of a step goes a quarter turn further
        const s32 flat = cosine4(pitch); auto part = [&](s32 v) { return u32(tenth(times(-times(v, speed) >> 14, flat))); };
        w32(item + ITEM_SPEED, part(sine4(heading))); w32(item + ITEM_SPEED + 4, part(cosine4(heading))); w32(item + ITEM_SPEED + 8, u32(tenth(sine4(pitch) * speed)));
        w32(bone, u32(tenth(radius * sine4(heading)))); w32(bone + 4, u32(tenth(-(radius * cosine4(heading))))); w32(bone + 8, u32(tenth(radius * flat)));
        if (word(s + SPIN) < 0) w16(bone + BONE_PITCH, u32(visual(0xfff)));
        add_to(s + ALIVE, 1);
    }
    add_half(body + HEADING, half(s + TURN)); u32 seen = 0;
    for (u32 i = 0; i < r16(skeleton); ++i) {
        const u32 bone = bone_at(i), item = item_at(i); if (r16(bone + BONE_FLAGS) & NoModel) continue;
        const s32 age = word(item) + 1; w32(item, u32(age));
        if (age == r8(s + EM_LIFE)) { w16(bone + GROWN, 1024); w16(bone + BONE_FLAGS, r16(bone + BONE_FLAGS) | NoModel); if (byte(s + GOES_ON)) add_to(s + ALIVE, -1); continue; }
        ++seen;
        if (age < r8(s + GROW)) add_half(bone + GROWN, half(item + ITEM_GROW));
        if (const s32 n = r8(s + FADE_IN)) w8(bone + FADED, age < n ? r8(bone + FADED) + r8(item + ITEM_FADE_IN) : 127);
        if (const s32 n = r8(s + FADE_OUT); n && age > n) w8(bone + FADED, u32(r8(bone + FADED)) - r8(item + ITEM_FADE_OUT));
        if (const s32 n = r8(s + SHRINK); n && age > n) add_half(bone + GROWN, -half(item + ITEM_SHRINK));
        auto step = [&](u32 k, u32 ratio, u32 push) {   // the ratio works on the place here, not on the speed: it draws the cloud together or apart
            if (const s32 by = word(s + ratio); by != 1024) w32(bone + k, u32(times(word(bone + k), by) >> 10));
            add_to(item + ITEM_SPEED + k, left(word(s + push), 10)); add_to(bone + k, word(item + ITEM_SPEED + k));
        };
        step(0, RATIO_X, PUSH_X); step(4, RATIO_Y, PUSH_Y); step(8, RATIO_Z, PUSH_Z); add_half(bone + BONE_PITCH, magnitude(word(s + SPIN)));
    }
    if (!byte(s + GOES_ON) && !seen) { finish(e); return; }
    add_half(body + B_COUNT, 1); nearly_done(s, body);
}
// The second sort: every thing is an object of its own, which can touch the level. Each counts itself in ALIVE again in every step.
void object_emitter(u32 e, u32 body) {
    const u32 s = r32(e + EMITTER); const s32 radius = r8(s + START_RADIUS); if (just_made(e)) w16(body + B_COUNT, 0);
    const s32 room = difference(r8(s + MOST), word(s + ALIVE)); const bool goes_on = byte(s + GOES_ON) != 0;
    if ((room > 0 || goes_on) && half(body + B_COUNT) < r16(s + STEPS)) {
        for (s32 i = 0, count = std::min<s32>(room, r8(s + EACH_STEP)); i < count; ++i) {
            const u32 other = to::spawn_owned_like(body, 4, 5, e); if (!other) return;
            add_to(s + ALIVE, 1); const u32 b = r32(other + BODY), item = r32(other + ITEM), file = r32(body + B_FILE); w32(b + B_FILE, file); w16(b + MODEL, to::model_index(file, r32(s)));
            const s32 speed = a_speed(s), headings = range(s, HEADING_FROM, HEADING_TO), pitches = range(s, PITCH_FROM, PITCH_TO), pitch = r16(s + PITCH_FROM) + visual(pitches), heading = r16(s + HEADING_FROM) + visual(headings);
            w16(b + B_COUNT, 0); item_changes(s, item); if (r8(s + FADE_IN)) w16(b + B_OPACITY, 0); if (r8(s + GROW)) for (u32 k = 0; k < 6; k += 2) w16(b + SCALE + k, 0);
            w32(item + ITEM_SPEED, u32(tenth(speed * sine4(heading) >> 10))); w32(item + ITEM_SPEED + 4, u32(tenth(-(speed * cosine4(heading) >> 10)))); w32(item + ITEM_SPEED + 8, u32(tenth(speed * cosine4(pitch) >> 10)));
            w32(b, plus(r32(body), u32(tenth(radius * sine4(heading))))); w32(b + 4, plus(r32(body + 4), 0u - u32(tenth(radius * cosine4(heading))))); w32(b + 8, plus(r32(body + 8), u32(tenth(radius * cosine4(pitch)))));
        }
    } else {
        if (!goes_on && word(s + ALIVE) < 1) { finish(e); return; }
        nearly_done(s, body);
    }
    add_half(body + B_COUNT, 1); w32(s + ALIVE, 0);
}
u32 effect_model(Vector v, u32 file_id, u32 script, s32 section, bool only_in_use) {
    const u32 what = r32(EffectModel); w32(what + 0x3c, file_id); w32(what + 0x40, script); const u32 file = to::find_file(file_id); if (!file_ready(file)) to::file_load(file, 5);
    if (section == -1) { Block place(16); store_vector(place, v); section = s32(to::section_at_position(place, 8)); }
    return section_in_use(section) || !only_in_use ? to::spawn_entity_wrap2(u32(v.x), u32(v.y), u32(v.z), 4, 10, section) : 0;
}
void object_update(u32 e, u32 body) {
    const u32 item = r32(e + ITEM), s = r32(r32(e + E_OWNER) + EMITTER);
    if (just_made(e)) { w16(body + B_COUNT, 0); Block middle(16); set_radius(body, marker(e, 0x7008002, middle) ? half(middle + 12) : 50); }
    add_half(body + B_COUNT, 1); const s32 age = half(body + B_COUNT);
    if (age == r8(s + EM_LIFE)) { finish(e); return; }
    if (r8(body + GROUND) && age >= 6) { if (const u32 script = r32(s + END_EFFECT)) effect_model(load_vector(body), r32(r32(body + B_FILE) + 8), script, half(body + B_SECTION), true); finish(e); return; }
    auto grow_all = [&](s32 by) { for (u32 k = 0; k < 6; k += 2) add_half(body + SCALE + k, by); };
    if (const s32 n = r8(s + GROW); n && age <= n) grow_all(half(item + ITEM_GROW));
    if (const s32 n = r8(s + FADE_OUT); n && age > n) add_half(body + B_OPACITY, half(item + ITEM_FADE_OUT) * -2);
    if (const s32 n = r8(s + SHRINK); n && age > n) grow_all(-half(item + ITEM_SHRINK));
    const u32 x = item + ITEM_SPEED, z = x + 4, y = x + 8;           // the upright speed is the second one of these
    auto slow = [](u32 a, s32 by) { w32(a, u32(times(word(a), by) >> 10)); };
    slow(x, word(s + RATIO_X)); slow(z, word(s + RATIO_Z)); slow(y, word(s + RATIO_Y)); add_to(x, word(s + PUSH_X)); add_to(z, word(s + PUSH_Z)); add_to(y, word(s + PUSH_Y));
    if (has(body + TOUCHES, 0x70000)) { const s32 by = word(s + BOUNCE); for (u32 a : {x, z, y}) slow(a, by); for (u32 k = 0; k < 12; k += 4) slow(body + B_SPEED + k, by); }
    add_to(body, left(word(x), 10)); add_to(body + 4, left(word(y), 10)); add_to(body + 8, left(word(z), 10)); add_half(body + ROLL, half(s + SPIN)); add_to(s + ALIVE, 1);
}

// ---- Effects that are objects
void hit_effect(u32 e, u32 body) {                      // on the player, while the animation of being hurt runs
    const u32 script = r32(r32(Player) + SCRIPT); { Block out(16); if (marker(r32(Player), 0x6000016, out)) copy_place(body, out); }
    for (int i = 0; i < 4; ++i) { spawn_at_body(Dust, body, 0); spawn_at_body(Grit, body, 0); }
    auto hurt = [](u32 animation) { return animation == 0x4000035 || animation == 0x400005f; }; if (!hurt(r32(script + 4)) && !hurt(r32(script + 12))) finish(e);
}
void turn_like(u32 body, u32 other) { copy_place(body, other); for (u32 i = 0; i < 6; i += 2) w16(body + ROLL + i, r16(other + ROLL + i)); }
u32 like_boomerang(u32 body, u32 other) {               // one bone with the bright model. Returns it
    const u32 bone = r32(body + SKELETON) + BONES; w16(bone + BONE_PITCH, r16(r32(other + SKELETON) + BONES + BONE_PITCH)); w16(bone + BONE_FLAGS, r16(bone + BONE_FLAGS) | TurnsXyz); return bone;
}
void bright_model(u32 bone, u32 other) { w16(bone + BONE_MODEL, to::model_index(r32(other + B_FILE), 0x20001ec)); }
void boomerang_ghost(u32 e, u32 body) {
    const u32 other = r32(r32(e + E_OWNER) + BODY);
    if (just_made(e)) { turn_like(body, other); to::update_animation(e); const u32 bone = like_boomerang(body, other); w16(bone + BONE_HEADING, r16(r32(other + SKELETON) + BONES + BONE_HEADING)); bright_model(bone, other); }
    add_half(body + B_COUNT, -1); if (const s32 n = half(body + B_COUNT)) w16(body + B_OPACITY, u32(n * 40)); else finish(e);
}
void boomerang_glow(u32 e, u32 body) {
    const u32 other = r32(r32(e + E_OWNER) + BODY); w16(body + B_COUNT, 100); if (just_made(e)) w8(body + TRAIL_LENGTH, 15);
    turn_like(body, other); to::update_animation(e); const u32 bone = like_boomerang(body, other); w16(bone + BONE_HEADING, 0); bright_model(bone, other);
}
void dripping_place(u32 e, u32 body) {                  // DAMAGE: the height where the drops land; CENTRE: steps from one to the next
    const u32 placement = r32(e + PLACEMENT);
    if (just_made(e)) {
        w16(body + B_DAMAGE, r32(body + FLOOR)); w16(e + LISTED, r16(e + LISTED) & 0xfffb); to::entity_lists_relink(e);
        const u32 pause = r16(placement + 0x1c); w16(body + CENTRE, pause ? pause : u32(chance(25) + 15)); w16(body + B_COUNT, r16(placement + 0x1c));
    }
    const s32 left_ = half(body + B_COUNT); w16(body + B_COUNT, u32(left_ - 1)); if (left_ > 0) return;
    w16(body + B_COUNT, r16(body + CENTRE));
    const s32 turn = chance(4096), far = chance(half(placement + 0x1a) / 2);
    const u32 p = spawn_xyz(Drip, {s32(plus(u32(times(sine4(turn), far)), r32(body))), s32(plus(u32(times(cosine4(turn), far)), r32(body + 4))), word(body + 8)}, half(body + B_SECTION));
    if (!Europe || p) { w32(p + OWN_A, u32(half(body + B_DAMAGE))); w32(p + SPEED + 8, u32((chance(10) + 25) * -1024)); w16(p + SIZE, u32(chance(50) + 204)); }
    w16(body + B_COUNT, r16(body + CENTRE));
}
void smoke_puff(u32 e, u32 body) {
    if (just_made(e)) { w16(body + B_OPACITY, 128); const s32 size = half(body + B_DAMAGE) ? chance(256) + 1433 : chance(512) + 1024; w16(body + SCALE + 4, u32(size)); w16(body + SCALE, u32(size)); }
    add_half(body + SCALE, 30); add_half(body + SCALE + 4, 30); add_half(body + B_COUNT, -1); const s32 n = half(body + B_COUNT); if (n <= 0) finish(e);
    add_half(body + ROLL, -25); if (n < 17) add_to(body + B_SPEED + 8, 100);
    if (n < 10) { if (r16(body + B_OPACITY) < 15) finish(e); else add_half(body + B_OPACITY, -16); }
}
void spark_between(u32 e) {
    Block a(16), b(16), at_(16); if (!marker(e, 0x7000016, a) || !marker(e, (r32(Steps) & 1) + 0x7000018, b)) return;
    const s32 part = chance(1023); for (u32 i = 0; i < 12; i += 4) w32(at_ + i, plus(r32(a + i), u32(times(difference(word(b + i), word(a + i)), part) / 1024)));
    const u32 p = spawn(Bubble, at_, -1, 0); if (!Europe || p) { w32(p + SPEED, 0); w32(p + SPEED + 4, 0x11800); }
}
// Pieces of something broken. Scratch words: +0 sway, +4 speed when it bounces, +8 tumbling, +0xc and +0x10 speed, +0x14: 1 if it sinks slowly instead
void debris_piece(u32 e, u32 body) {
    const u32 m = r32(e + SCRATCH), speed = body + B_SPEED;
    if (just_made(e)) {
        w16(body + CENTRE, 0); set_radius(body, 50); w32(m + 0x14, u32(half(body + B_DAMAGE))); w32(speed + 8, u32(chance(0x1800) + 0xc800)); const s32 heading = half(body + HEADING);
        w32(speed + 4, u32(cosine(heading) * -2)); w32(speed, u32(sine(heading) * -2)); add_to(speed + 4, -cosine4(heading) * chance(10) / 100); add_to(speed, -sine4(heading) * chance(10) / 100);
        if (word(m + 0x14) == 1) { w32(speed, u32(word(speed) / 4)); w32(speed + 8, u32((chance(3) + 5) * -1024)); w32(e + E_FLAGS, r32(e + E_FLAGS) & ~u32(NoGroundEffect | Solid)); }
        w32(m + 0x0c, r32(speed)); w32(m + 0x10, r32(speed + 4)); w32(m + 4, r32(speed + 8)); w32(m, u32(s32(math::gameplay_random()) % 0xfff)); w32(m + 8, u32(chance(75) + 75)); w16(body + B_DAMAGE, 3); w16(body + B_COUNT, 60);
    }
    add_half(body + PITCH, -half(m + 8)); const bool sinks = word(m + 0x14) == 1;
    if (sinks) { add_to(m, 128); w32(speed, plus(r32(m + 0x0c), u32(cosine4(word(m))))); w32(speed + 4, plus(r32(m + 0x10), u32(cosine4(word(m))))); } else { w32(speed, r32(m + 0x0c)); w32(speed + 4, r32(m + 0x10)); }
    add_half(body + B_COUNT, -1); if (half(body + B_COUNT) < 1) w16(body + B_DAMAGE, 0);        // DAMAGE: bounces left
    if (!half(body + B_DAMAGE)) { add_half(body + B_OPACITY, -32); if (r16(body + B_OPACITY) < 32) finish(e); return; }
    if (!r8(body + GROUND)) return;
    if (sinks) { finish(e); return; }
    const u32 up = u32(left(word(m + 4), 2) / 5); w32(m + 4, up); w32(speed + 8, up); w8(body + GROUND, 0); add_half(body + B_DAMAGE, -1);
}
void debris(u32 e, u32 body) {                          // scratch words: the models of up to eight pieces. Two of them each step
    const u32 models = r32(e + SCRATCH); if (just_made(e)) w16(body + B_COUNT, 0);
    for (s32 from = half(body + B_COUNT), i = from; i < half(body + B_COUNT) + 2; ++i) {
        const u32 model = u32(i) < 8 ? r32(models + u32(i) * 4) : 0; if (!model) continue;
        const u32 piece = to::spawn_entity_above(body, u32(half(body + CENTRE)), 4, 1); if (!piece) continue;
        const u32 b = r32(piece + BODY); w16(b + HEADING, u32(r16(body + HEADING)) + u32(times(quotient(4096, half(b + B_DAMAGE)), i))); for (u32 k = 0; k < 12; k += 4) w32(b + TINT + k, r32(body + TINT + k));     // two colours and the file
        w16(b + MODEL, to::model_index(r32(body + B_FILE), model)); const bool sinks = (r32(body + B_SIZE) & 0xfffc) == 404; w16(b + B_DAMAGE, sinks); if (sinks) add_to(b + 8, 0x7800);       // radius 101 marks this kind
    }
    add_half(body + B_COUNT, 2); if (half(body + B_COUNT) >= 7) finish(e);
}

// ---- Weather: drawn by weather_draw as short lines. Up to three at once.
void weather_make(u32 w, u32 settings) {
    if (!r32(w)) {
        u32 n = 0; while (n < WEATHERS && r32(Weathers + n * 4)) ++n;
        if (n == WEATHERS || !to::allocate_memory(w, WEATHER_POINTS * 8, 2, 0)) return;
        w32(Weathers + n * 4, w);
    }
    for (u32 i = 0; i < WEATHER_POINTS; ++i) for (u32 k = 0; k < 6; k += 2) { const u32 v = u32(any_visual()); w16(r32(w) + i * 8 + k, v * i); }
    move(w + SETTINGS, settings, SETTING_BYTES); w8(w + WEATHER_KIND, 0); w16(w + WEATHER_SECTION, 0xffff); w32(w + ABOUT, r32(WeatherAbout));
}
void weather_end(u32 w) {
    if (const u32 points = r32(w)) { to::free_memory(points); guest(join_free_memory); }
    for (u32 n = 0; n < WEATHERS; ++n) if (r32(Weathers + n * 4) == w) w32(Weathers + n * 4, 0);
}
void weather_end_all() { for (u32 n = 0; n < WEATHERS; ++n) if (const u32 w = r32(Weathers + n * 4)) weather_end(w); }
void weather_draw_all() { for (u32 n = 0; n < WEATHERS; ++n) if (const u32 w = r32(Weathers + n * 4)) to::weather_draw(w); }
void weather_blend(u32 a, u32 b, s32 weight, u32 w) {
    if (!r32(w)) weather_make(w, a);
    weight = std::clamp(weight, 0, 1024); const u32 to = w + SETTINGS; auto between = [&](s32 x, s32 y) { return u32(math::lerp_1024(x, y, weight)); };
    for (u32 i : {NUMBER, DIRECTION}) w16(to + i, between(half(a + i), half(b + i)));
    for (u32 i : {LENGTH, FALL}) w8(to + i, between(r8(a + i), r8(b + i)));
    w16(to + SWAY, between(r16(a + SWAY), r16(b + SWAY))); for (u32 i : {BOX_FLAT, BOX_HIGH}) w16(to + i, r16(a + i));
    for (u32 n = 0; n < 8; ++n) if (n % 4 < 3) w8(to + COLOURS + n, between(r8(a + COLOURS + n), r8(b + COLOURS + n)));
    w32(w + ABOUT, r32(WeatherAbout));
}

// ---- Shadows of characters: a flat model on the floor
void tilt_shadow(u32 body, u32 angles) {                // three tenths of the way in each step
    s32 wanted[2] = {0, 0}; const u32 poly = r32(body + FLOOR_POLY);
    if (poly) {
        const s32 heading = half(body + HEADING) - 1024; const s16 s = s16(sine(heading)), c = s16(cosine(heading)); const math::Matrix turn{{c, s16(-s), 0, s, c, 0, 0, 0, 4096}};
        const u32 normal = r32(body + FLOOR_RECORD) + (r16(poly + 0x1e) & 0x2000 ? 0x14 : 0x0c); set_matrix(turn); const Vector v = math::transform(turn, math::Angles{s16(r16(normal)), s16(r16(normal + 2)), 0});
        auto slope = [](s32 n) { return r16(ArcCosines + u32(std::clamp(((n >> 2) + (n < 0) >> 1) + 2048, 0, 4095)) * 2) - 1024; }; wanted[0] = slope(v.x); wanted[1] = slope(v.y);
    }
    for (u32 i = 0; i < 2; ++i) { const s32 off = half(angles + i * 2) - wanted[i], by = math::multiply_16_16(magnitude(off), 0x4ccc); add_half(angles + i * 2, off < 0 ? by : -by); }
    w16(angles + 4, 0u - r16(body + HEADING));
}
void set_shadow(u32 body, u32 model, u32 strength) { w16(body + SHADOW_MODEL, to::model_index(r32(body + B_FILE), model)); w16(body + SHADOW, strength); }
u32 draw_shadow(u32 body) {
    s32 number = half(body + SHADOW_MODEL); u32 file = r32(body + B_FILE);
    if (number < 0) { number = s32(to::model_index(r32(CommonFile), 0x2000019)); if (number < 0) return 0; file = r32(CommonFile); }      // the round one
    if (!file_ready(file)) return 0;
    const math::Matrix view = math::load_matrix(View); set_matrix(view); const s32 floor = word(body + (r32(body + STANDS_ON) ? 8 : FLOOR));
    const s32 strength = std::clamp(256 - (difference(word(body + 8), floor) >> 10) / 8, 0, 256); if (!strength) return 1;                    // too high above it
    auto from_camera = [](s32 v, u32 i) { return s16(difference(v, word(CameraFine + i)) >> 10); };
    set_origin(math::transform(view, math::Angles{from_camera(word(body), 0), from_camera(word(body + 4), 4), from_camera(floor, 8)}));
    set_matrix(math::multiply(view, math::rotation_zxy(math::load_angles(body + ON_FLOOR)))); draw_shadow_model(file, number, body, u32(r16(body + B_OPACITY) * strength >> 8)); set_view(); return 1;
}
void draw_all_shadows() {
    if (!file_ready(r32(LevelFile))) return;
    set_view(); auto loaded = [](s32 section) { return byte(r32(Sections) + u32(section) * 10) != 0; };
    for (u32 e = r32(ActiveList); e; e = r32(e + NEXT_ACTIVE)) {
        if ((r32(e + E_FLAGS) & (Drawn | JustMade | Finished)) != Drawn) continue;
        const u32 body = r32(e + BODY); if ((!loaded(half(body + FLOOR_SECTION)) && !loaded(half(body + B_SECTION))) || !r16(body + B_OPACITY) || !r16(body + SHADOW)) continue;
        if (has(e + E_FLAGS2, HasFloorFlags) && to::get_floor_surface_flags(body) & 0x80) continue;
        guest(draw_actor_shadow, body);
    }
}

// ---- The hooks
void on(const char* name, u32 usa, u32 europe, Fn fn) { add("particles", name, at(usa, europe), fn); }
template <void (*F)()> u32 plain() { F(); return 0; }
template <void (*F)(u32)> u32 plain() { F(arg(0)); return 0; }
template <void (*F)(u32, u32)> u32 plain() { F(arg(0), arg(1)); return 0; }
Vector args(int first) { auto value = [](int i) { return s32(i < 4 ? arg(i) : stacked(i)); }; return {value(first), value(first + 1), value(first + 2)}; }
}
}

void add_particles() {
    using namespace particles;
    on("attached_player_hit_effect", 0x800141a4, 0x800141a4, plain<hit_effect>);
    on("draw_lightning_segment_from_object", 0x800163e4, 0x8001642c, by_table<to::draw_lightning_segment_from_object>);
    on("boomerang_ghost_trail", 0x8001746c, 0x800174bc, plain<boomerang_ghost>);
    on("boomerang_glow_overlay", 0x800175ac, 0x800175fc, plain<boomerang_glow>);
    on("draw_lightning_random_end", 0x80018694, 0x800186f4, by_table<to::draw_lightning_random_end>);
    on("falling_particles_emitter", 0x8001de08, 0x8001dec8, plain<dripping_place>);
    on("smoke_puff_update", 0x8001e660, 0x8001e724, plain<smoke_puff>);
    on("build_lightning_bolt", 0x8001f194, 0x8001f268, by_table<to::build_lightning_bolt>);
    on("spark_between_points", 0x8001f644, 0x8001f718, plain<spark_between>);
    on("debris_piece_update", 0x80022224, 0x80022324, plain<debris_piece>);
    on("debris_spawner", 0x80022600, 0x80022700, plain<debris>);
    on("particle_emitter_update", 0x80024a2c, 0x80024b5c, plain<emitter_update>);
    on("particle_object_emitter", 0x80025350, 0x80025480, plain<object_emitter>);
    on("particle_object_update", 0x8002585c, 0x8002598c, plain<object_update>);
    on("spawn_effect_model", 0x80025cb4, 0x80025de4, by_table<to::spawn_effect_model>);
    on("trails_init", 0x8002ab80, 0x8002ad74, plain<trails_init>);
    on("trail_add_points", 0x8002abf0, 0x8002ade4, by_table<to::trail_add_points>);
    on("trail_free", 0x8002acc4, 0x8002aeb8, plain<free_points>);
    on("trail_release_entity", 0x8002ad28, 0x8002af1c, plain<release_owner>);
    // Reached through the table of kinds
    on("particle_bubble_rise", 0x8003428c, 0x800344cc, plain<bubble_rise>);
    on("particle_bubble_small", 0x8003443c, 0x8003467c, plain<bubble_small>);
    on("particle_puff_grow", 0x800344c4, 0x80034704, plain<puff_grow>);
    on("particle_spray_at_player", 0x80034538, 0x80034778, plain<spray_at_player>);
    on("particle_grit_at_player", 0x8003464c, 0x8003488c, plain<grit_at_player>);
    on("particle_dust_by_surface", 0x8003475c, 0x8003499c, plain<dust_by_surface>);
    on("particle_grit_by_surface", 0x8003490c, 0x80034b4c, plain<grit_by_surface>);
    on("particle_smoke_rise", 0x80034ab4, 0x80034cf4, plain<smoke_rise>);
    on("particle_blue_sparkle", 0x80034b38, 0x80034d78, plain<blue_sparkle>);
    on("particle_grow_fade", 0x80034c04, 0x80034e44, plain<grow_fade>);
    on("particle_footprint", 0x80034c68, 0x80034ea8, plain<footprint>);
    on("particle_footprint_lasting", 0x80034c84, 0x80034ec4, plain<footprint_lasting>);
    on("particle_water_droplet", 0x80034ca8, 0x80034ee8, plain<water_droplet>);
    on("particle_ripple_small", 0x80034dd4, 0x80035014, plain<ripple_small>);
    on("particle_ripple_swimmer", 0x80034e24, 0x80035064, plain<ripple_swimmer>);
    on("particle_spiral_out", 0x80034e7c, 0x800350bc, plain<spiral_out>);
    on("marker_above_player", 0x80034fb4, 0x800351f4, plain<above_player>);
    on("glow_on_hands", 0x800351d4, 0x80035414, plain<glow_on_hands>);
    on("particle_pickup_flash", 0x80035348, 0x80035588, plain<pickup_flash>);
    on("particle_glow_on_owner", 0x800353f0, 0x80035630, plain<glow_on_owner>);
    on("particle_random_size_fade", 0x80035434, 0x80035674, plain<random_size_fade>);
    on("particle_arc_end", 0x800354a4, 0x800356e4, plain<arc_end>);
    on("particle_emit_spirals", 0x800354ac, 0x800356ec, plain<emit_spiral>);
    on("particle_jump_fall_fade", 0x800354f4, 0x80035734, plain<jump_fall_fade>);
    on("particle_spiral_fade", 0x80035584, 0x800357c4, plain<spiral_fade>);
    on("particle_bubble_quick", 0x800356dc, 0x8003591c, plain<bubble_quick>);
    on("particle_rise_steadily", 0x80035748, 0x80035988, plain<rise_steadily>);
    on("particle_jet_flame", 0x8003575c, 0x8003599c, plain<jet_flame>);
    on("particle_jet_cloud", 0x800357b0, 0x800359f0, plain<jet_cloud>);
    on("particle_swarm", 0x80035888, 0x80035ac8, plain<swarm>);
    on("particle_drip", 0x80035bbc, 0x80035dfc, plain<drip>);
    on("particle_drift_up", 0x80035cac, 0x80035eec, plain<drift_up>);
    on("particle_drift_sideways", 0x80035e04, 0x80036044, plain<drift_sideways>);
    on("particle_rise_grow", 0x80035e34, 0x80036074, plain<rise_grow>);
    on("particle_scatter_grow", 0x80035f40, 0x80036180, plain<scatter_grow>);
    on("particle_burst_out", 0x80036114, 0x80036354, plain<burst_out>);
    on("particle_orbit_owner_a", 0x8003628c, 0x800364cc, plain<orbit_owner_a>);
    on("particle_orbit_owner_b", 0x80036628, 0x80036868, plain<orbit_owner_b>);
    on("particle_wander_near_owner", 0x800369f8, 0x80036c38, plain<wander_near_owner>);
    on("particle_blob_shadow", 0x80036b48, 0x80036d88, plain<blob_shadow>);
    // The particles as a whole
    on("particles_alloc", 0x80036bdc, 0x80036e1c, plain<alloc_all>);
    on("particles_clear", 0x80036c10, 0x80036e50, plain<clear_all>);
    on("particles_link_free_list", 0x80036c40, 0x80036e80, plain<link_free_list>);
    on("particle_setup", 0x80036ca8, 0x80036ee8, [] { return set_up(s32(arg(0)), arg(1), s32(arg(2)), arg(3), stacked(4)); });
    on("particle_find_replaceable", 0x80036e80, 0x800370c0, [] { return find_replaceable(s32(arg(0))); });
    on("particles_spawn_burst", 0x80036ec4, 0x80037104, by_table<to::particles_spawn_burst>);
    on("particle_spawn_whole_units", 0x8003703c, 0x8003727c, by_table<to::particle_spawn_whole_units>);
    on("particle_spawn_xyz", 0x80037088, 0x800372c8, by_table<to::particle_spawn_xyz>);
    on("particle_spawn_at_body", 0x800370bc, 0x800372fc, by_table<to::particle_spawn_at_body>);
    on("particle_spawn", 0x800370e4, 0x80037324, by_table<to::particle_spawn>);
    on("particles_update", 0x800371c4, 0x80037404, plain<update_all>);
    on("particles_owner_removed", 0x800373a4, 0x800375e4, plain<owner_removed>);
    on("particles_kill_by_pack", 0x800376ec, 0x8003792c, plain<kill_by_pack>);
    on("weather_blend_settings", 0x8004f7bc, 0x8004f97c, by_table<to::weather_blend_settings>);
    on("weather_free_all", 0x8004f930, 0x8004faf0, plain<weather_end_all>);
    on("weather_free", 0x8004f984, 0x8004fb44, plain<weather_end>);
    on("weather_create", 0x8004f9f0, 0x8004fbb0, plain<weather_make>);
    on("weather_draw_all", 0x8005018c, 0x8005034c, plain<weather_draw_all>);
    on("tilt_shadow_to_floor", 0x8005ce40, 0x8005d0f0, plain<tilt_shadow>);
    on("set_actor_shadow", 0x8005ece8, 0x8005ef98, by_table<to::set_actor_shadow>);
    on("draw_actor_shadow", 0x8005ed24, 0x8005efd4, [] { return draw_shadow(arg(0)); });
    on("draw_all_shadows", 0x8005f05c, 0x8005f30c, plain<draw_all_shadows>);
    on("add_trail_segment", 0x8006071c, 0x800609cc, by_table<to::add_trail_segment_fast_stack>);
    on("add_trail_segment_fast_stack", 0x800609ac, 0x80060c5c, [] { add_segment(arg(0), arg(1), arg(2), arg(3)); return 0u; });
    on("allocate_trail_segment", 0x800609f4, 0x80060ca4, [] { return allocate_point(arg(0)); });
    on("update_trails", 0x80060ad0, 0x80060d80, plain<update_trails>);
    on("draw_trails", 0x80060e50, 0x80061100, plain<draw_trails>);
}
}

// For the other files: calls.h.
namespace atl::to {
using namespace particles;
u32 spawn_effect_model(u32 a0, u32 a1, u32 a2, u32 a3, u32 a4, u32 a5, u32 a6) { return effect_model(Vector{s32(a0), s32(a1), s32(a2)}, a3, a4, s32(a5), a6 != 0); }
u32 particle_spawn(u32 a0, u32 a1, u32 a2, u32 a3) { return spawn(s32(a0), a1, s32(a2), a3); }
u32 add_trail_segment_fast_stack(u32 a0, u32 a1, u32 a2, u32 a3) { add_segment(a0, a1, a2, a3); return 0u; }
u32 particle_spawn_at_body(u32 a0, u32 a1, u32 a2) { return spawn_at_body(s32(a0), a1, a2); }
void trail_release_entity(u32 a0) { release_owner(a0); }
u32 set_actor_shadow(u32 a0, u32 a1, u32 a2) { set_shadow(a0, a1, a2); return 0u; }
void particles_owner_removed(u32 a0) { owner_removed(a0); }
void particles_kill_by_pack(u32 a0) { kill_by_pack(a0); }
void particles_clear() { clear_all(); }
void spark_between_points(u32 a0) { spark_between(a0); }
u32 particle_spawn_xyz(u32 a0, u32 a1, u32 a2, u32 a3, u32 a4) { return spawn_xyz(s32(a0), Vector{s32(a1), s32(a2), s32(a3)}, s32(a4)); }
u32 build_lightning_bolt(u32 a0, u32 a1, u32 a2, u32 a3, u32 a4, u32 a5, u32 a6, u32 a7) { build_bolt(a0, Vector{s32(a1), s32(a2), s32(a3)}, Vector{s32(a4), s32(a5), s32(a6)}, s32(a7)); return 0u; }
u32 trail_add_points(u32 a0, u32 a1, u32 a2, u32 a3, u32 a4) { return add_points(a0, a1, a2, s32(a3), a4); }
u32 particles_spawn_burst(u32 a0, u32 a1, u32 a2, u32 a3, u32 a4) { spawn_burst(s32(a0), a1, s32(a2), s32(a3), s32(a4)); return 0u; }
void weather_create(u32 a0, u32 a1) { weather_make(a0, a1); }
u32 weather_blend_settings(u32 a0, u32 a1, u32 a2, u32 a3) { weather_blend(a0, a1, s32(a2), a3); return 0u; }
u32 particle_spawn_whole_units(u32 a0, u32 a1) { return spawn_whole_units(s32(a0), a1); }
u32 draw_lightning_segment_from_object(u32 a0, u32 a1, u32 a2, u32 a3, u32 a4, u32 a5) { bolt_from_object(a1, a2, Vector{s32(a3), s32(a4), s32(a5)}); return 0u; }
void trail_free(u32 a0) { free_points(a0); }
u32 draw_lightning_random_end(u32 a0, u32 a1, u32 a2, u32 a3, u32 a4) { bolt_random_end(a1, a2, s32(a3), s32(a4)); return 0u; }
void tilt_shadow_to_floor(u32 a0, u32 a1) { tilt_shadow(a0, a1); }
void particles_update() { update_all(); }
void update_trails() { particles::update_trails(); }
void particles_alloc() { alloc_all(); }
void trails_init() { particles::trails_init(); }
void weather_free_all() { weather_end_all(); }
void weather_draw_all() { particles::weather_draw_all(); }
}
