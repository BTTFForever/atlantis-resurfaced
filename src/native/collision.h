// Collision, floors, paths and line of sight, translated exactly. collision.cpp: shapes, rays, spheres, hits.
// paths.cpp: floors, edges to hold on to, path points. Units: positions are 22.10 fixed point ("fine"), level data is whole units.
#pragma once
#include "native.h"

namespace atl::coll {
// ---- Where things are
constexpr u32 PLAYER = at(0x80095e84, 0x800961f0), LISTS = at(0x800966d8, 0x80096a58), TEXTURES = at(0x800967a0, 0x80096b20),
              LEVEL = at(0x800967a4, 0x80096b24), SECTION_STATES = at(0x800967a8, 0x80096b28), PUSH_TOTAL = at(0x80096890, 0x80096c10),
              SAVED_STACK = at(0x80096920, 0x80096ca0), VIEW_FROM = at(0x80096848, 0x80096bc8), CAMERA_MODE = at(0x80095a49, 0x80095db9),
              DOOR_CORNERS = at(0x80096080, 0x800963ec), GAME_MODE = at(0x800956ad, 0x80095a1d);
constexpr u32 SINES = at(0x8008cb9c, 0x8008cf0c), ARCCOS = at(0x8008a4b4, 0x8008a824), ARCTAN = at(0x80088f44, 0x800892b4),
              ROOTS = at(0x8008ca1c, 0x8008cd8c), SCRIPT_CLASSES = at(0x80089fc4, 0x8008a334);
// Code of other parts
constexpr u32 for_each_bone_part = at(0x8005fed4, 0x80060184), for_single_part = at(0x8005fd58, 0x80060008), take_damage = at(0x80037734, 0x80037974),
              request_animation = at(0x80039e00, 0x8003a048), relink_lists = at(0x8003e240, 0x8003e488);

// The object lists: head at LISTS + n * 4, the next one at entity + 0x40 + n * 8.
enum List { COLLECTORS = 1, ACTIVE = 2, BODIES = 3, PICKUPS = 4, CHARACTERS = 5, SOLIDS = 6, MOVERS = 7, MISSILES = 10, ATTACKS = 11 };
inline u32 first(u32 list) { return r32(LISTS + list * 4); }
inline u32 next(u32 entity, u32 list) { return r32(entity + 0x40 + list * 8); }

// Entity: +0 and +4 flags, +8 script state (+4 animation now, +0xc animation wanted), then:
constexpr u32 FLAGS2 = 4, SCRIPT = 8, BODY = 0x0c, ANIMS = 0x10, MILO = 0x14, LISTED = 0x9e, MODEL = 0xa4, KIND = 0xa6;
constexpr u32 HIDDEN = 0x200, SPENT = 0x100, FIXED = 1;
enum Who : s8 { K_PLAYER = 1, K_ENEMY = 2, K_ITEM = 4 };
// Body: +0 position, +0xc position before, +0x18 speed, +0x28 angles, then:
constexpr u32 BEFORE = 0x0c, SPEED = 0x18, ANGLES = 0x28, HEADING = 0x2c, TURN = 0x38, LAST_NODE = 0x44, FILE_ = 0x58, PATH = 0x5c, NODE = 0x60, PART = 0x64, SCALE = 0x66,
              HEALTH = 0x68, SECTION = 0x6c, DAMAGE = 0x6e, TAKEN = 0x70, BODY_FLAGS = 0x74, GROUND = 0x77, WATER = 0x78, FLOOR_SECTION = 0x82, FLOOR = 0x84, SURFACE = 0x88,
              POLY = 0x8c, RECORD = 0x90, STANDS_ON = 0x94, HIT_ANIM = 0x9c, HIT_BY = 0xa0, TOUCHES = 0xa4, SIZE = 0xa8, CENTRE = 0xaa, MODEL_CENTRE = 0xac, MODEL_RADIUS = 0xb0;
// Body flags: pushed by the map 0x10000 and 0x20000, by an object 0x40000, floor needs a new look 0x80000.
// Size: radius * 4, bit 0 = counts double sideways, bit 1 = counts double up and down.

// Polygon strips: corners of 12 bytes: x, y, z, flags, colour. The third corner of a triangle holds the flags of the triangle.
constexpr u32 P_RECORD = 0x3c, P_LAYERS = 0x80, P_QUAD = 0x100, P_END_STRIP = 0x200, P_END = 0x400, P_FLOOR = 0x1000, P_NORMAL2 = 0x2000, P_STAND = 0x8000, P_FLAGS = 0x1e, CORNER = 12;
// Surface record: texture places, then +0xa kind (1 water, 2 swim, 4 and 8 solid, 0x10 low wall), +0xb texture, +0xc and +0x14 normals.
constexpr u32 R_KIND = 10, R_TEXTURE = 11, R_NORMAL = 0x0c, R_NORMAL2 = 0x14;

// ---- Numbers as the console made them
struct V3 { s32 x, y, z; s32& operator[](int i) { return (&x)[i]; } s32 operator[](int i) const { return (&x)[i]; } };
inline V3 v3(u32 a) { return {s32(r32(a)), s32(r32(a + 4)), s32(r32(a + 8))}; }
inline void put(u32 a, const V3& v) { w32(a, u32(v.x)); w32(a + 4, u32(v.y)); w32(a + 8, u32(v.z)); }
inline s32 add(s32 a, s32 b) { return s32(u32(a) + u32(b)); }
inline s32 sub(s32 a, s32 b) { return s32(u32(a) - u32(b)); }
inline s32 mul(s32 a, s32 b) { return s32(u32(a) * u32(b)); }
inline s32 shl(s32 a, int n) { return s32(u32(a) << n); }
inline s32 mag(s32 a) { return a < 0 ? s32(0u - u32(a)) : a; }
inline s32 mul16(s32 a, s32 b) { return s32(s64(a) * b >> 16); }
inline s32 mul12(s32 a, s32 b) { return s32(s64(a) * b >> 12); }
inline s32 quot(s32 a, s32 b) { return !b ? (a < 0 ? 1 : -1) : b == -1 ? s32(0u - u32(a)) : a / b; }
inline s32 upper(s32 a) { return a >> 16; }
inline s32 h16(u32 a) { return s16(r16(a)); }
inline s32 radius(s32 size) { return s16(size) >> 2; }
inline s32 body_radius(u32 body) { return radius(s32(r32(body + SIZE))); }
inline s32 centre_z(u32 body) { return add(s32(r32(body + 8)), shl(h16(body + CENTRE), 10)); }
inline s32 squares(s32 x, s32 y, s32 z) { x = s16(x); y = s16(y); z = s16(z); return s32(u32(x * x) + u32(y * y) + u32(z * z)); }   // of 16-bit numbers
s32 root(s32 v);                                        // square root by table
s32 root12(s32 v);                                      // the same for 20.12
inline s32 root_of(s32 v) { return v > 0 ? root(v) : 0; }
s32 angle_of(s32 x, s32 y);                             // 4096 a turn
inline s32 sine(u32 a) { return h16(SINES + (a & 0xfff) * 4); }
inline s32 cosine(u32 a) { return h16(SINES + 2 + (a & 0xfff) * 4); }
struct M3 { s16 m[3][3]; };
V3 to_place(u32 xy, u32 z);                             // a model point through the matrix in the GTE

// Memory for a structure that the game's own code must see: on the game's stack.
struct Frame { u32 a, n; explicit Frame(u32 bytes) : n(bytes) { a = cpu->gpr[29] -= n; } ~Frame() { cpu->gpr[29] += n; } Frame(const Frame&) = delete; };
u32 guest5(u32 fn, u32 a, u32 b, u32 c, u32 d, u32 e, u32 f = 0, u32 g = 0);

// ---- Level data
inline bool loaded(s32 section) { return (r16(r32(SECTION_STATES) + u32(section) * 10) & 0xf00) != 0; }
inline u32 linked(u32 a) { return a + r32(a); }         // offsets count from their own place
u32 section_record(u32 section); u32 section_data(u32 section); u32 section_zone(u32 section); u32 section_at(const V3& at);
inline V3 section_origin(u32 data) { return v3(data + 0x30); }
bool script_is(u32 animation, u32 kind);
// Box of the section tree, 16 bytes: per axis high << 16 | low; then the child (above 0), leaf (0), sibling or mesh number << 16, volume flags << 29.
struct Box {
    u32 a;
    s32 low(int i) const { return s16(r32(a + i * 4)); }
    s32 high(int i) const { return s32(r32(a + i * 4)) >> 16; }
    s32 inside() const { return s16(r32(a + 12)); }
    s32 number() const { return s32(r32(a + 12) << 3) >> 19; }
};
template <class Meets, class Leaf> void walk_boxes(u32 boxes, u32 deepest, Meets meets, Leaf leaf) {
    s16 later[64]; u32 depth = 0; s32 n = 0;
    for (;;) {
        const Box b{boxes + u32(n) * 16};
        if (meets(b)) {
            const s32 in = b.inside();
            if (in > 0) { later[depth++] = s16(b.number()); if (depth == deepest) return; n = in; continue; }
            if (!in && !leaf(b, n)) return;
        }
        if (!depth) return;
        n = later[--depth];
    }
}

// ---- Shapes
bool in_polygon(u32 poly, s32 x, s32 y, bool quad);     // seen from above
s32 plane_height(u32 poly, u32 normal, s32 x, s32 y);
s32 closest_on_triangle(const V3& from, const V3& corner, const V3& e, const V3& f, s32 weights[2]);   // squared distance
s32 closest_on_segment(const V3& p, const V3& a, const V3& b, V3& out);
s32 line_of_sight(const V3& from, const V3& to, V3* hit);
void sphere_vs_section(u32 body, u32 flags);
s32 gap(u32 a, u32 b);
u32 floor_flags(u32 body);
void ground_effects(u32 entity, u32 body, u32 flags);
void add_paths();
}
namespace atl { void add_collision(); }
