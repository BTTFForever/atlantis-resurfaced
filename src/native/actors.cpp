// Drawing of characters and objects, and light. See actors.h.
//   draw_all -> draw_entity (in view?) -> draw_bones, or draw_mesh for a thing without bones -> the strips (models.cpp)
#include "actors.h"
#include "calls.h"
#include "animation.h"
#include "collision.h"
#include "motion.h"
#include <cmath>
#include <algorithm>

namespace atl::actors {
namespace {
using namespace math;
using coll::h16; using coll::linked;
using anim::BODY; using anim::SCRIPT; using anim::TRIGGER; using anim::FLAGS; using anim::FLAGS2; using anim::NEXT_ANIMATED; using anim::ROLL; using anim::PITCH; using anim::HEADING; using anim::SCALE; using anim::FILE_; using anim::SKELETON;
using anim::PART; using anim::OPACITY; using anim::SECTION; using anim::WATER; using anim::RUN_SPEED; using anim::MODEL_CENTRE; using anim::MODEL_RADIUS; using anim::BONES; using anim::BONE_BYTES; using anim::BONE_FLAGS; using anim::BONE_MODEL;
using anim::TURNED; using anim::GROWN; using anim::GROW_STEPS; using anim::FADED; using anim::MODELS; using anim::MODEL_BYTES;
// Body, as the drawing uses it: the light where it stands (top byte: how strong the floor makes it) and the light on it now, other textures (which, by what), how see-through, its shadow's memory
constexpr u32 LIGHT_THERE = 0x50, LIGHT_NOW = 0x54, BRIGHTNESS = 0x53, OTHER_TEXTURES = 0x60, FADE = 0x7d, SHADOW = 0x98;
constexpr u32 BONE_TRIANGLES = 0x1c, NO_MODEL = 0xffff;
enum : u32 { AnyBone = 0xffffffff, HasDoor = 0x40, ShownNow = 0x380, SeenNow = 0x80, IsFaded = 0x400, LightStands = 0x1000, CutAtWater = 0x10000000, DrawnInRadio = 0x8000000, KeepsTurn = 0x4000000, OwnLight = 0x40000000, Unlit = 0x80000000 };

constexpr u32 Active = coll::LISTS + 4, Half = at(0x800964c8, 0x8009684c), NoMemory = at(0x800963e2, 0x80096767), RadioOpen = at(0x800958e3, 0x80095c53), Steps = at(0x80095c0c, 0x80095f7c), Clock = at(0x80095c10, 0x80095f80);
constexpr u32 ViewTurn = at(0x80096b60, 0x80096ee0), ViewBack = at(0x80096b88, 0x80096f08), FacingView = at(0x80096bc8, 0x80096f48), Reflection = at(0x80096be8, 0x80096f68), BoneReflection = at(0x80096c08, 0x80096f88), LampView = at(0x80096c28, 0x80096fa8),
              EyeFine = at(0x80096c50, 0x80096fd0), WaterOrder = at(0x80096b50, 0x80096ed0), EyeUnder = at(0x80095f84, 0x800962f0);
constexpr u32 Nodes = at(0x80099680, 0x80099a00), NODE_BYTES = 32, NODE_FLAGS = 0x12, NODE_PLACE = 0x14, Corners = at(0x80099b38, 0x80099eb8); constexpr s32 Deepest = 18;
constexpr u32 Lamps = at(0x800994c0, 0x80099840), LampsOn = at(0x80095f80, 0x800962ec), PictureNumber = at(0x800963d8, 0x8009675c), Repaint = at(0x80095f88, 0x800962f4), OneColour = at(0x80095fa8, 0x80096314);
constexpr u32 FadeColours = at(0x80095fa0, 0x8009630c), WholeScreen = at(0x80095f98, 0x80096304), FadePalettes = at(0x80096ac8, 0x80096e48), ShinyPalettes = at(0x80096af8, 0x80096e78);

// Code of other parts. The first six are called by address even where they are in this file: a wide-screen, distance or motion version may stand in front.
constexpr u32 entity_draw = at(0x8004bfbc, 0x8004c17c), bones_draw = at(0x8004b6e8, 0x8004b8a8), distance_widen = at(0x8004a384, 0x8004a544), zone_of = at(0x80049878, 0x80049a38), draw_strips = at(0x8004b0b4, 0x8004b274), draw_shared_strips = at(0x8004b304, 0x8004b4c4),
              draw_level_mesh = at(0x80045c64, 0x80045e24), resolve_section = at(0x80049790, 0x80049950), texture_index = at(0x800444d8, 0x80044698), skin_record = at(0x80044b34, 0x80044cf4),
              file_block_freed = at(0x80042d48, 0x80042f08), bone_lamps = at(0x8004e7b0, 0x8004e970);

s32 word(u32 a) { return s32(r32(a)); }
s8 signed8(u32 a) { return s8(r8(a)); }
s16 low(u32 v) { return s16(v); }
s32 held(s32 v) { return std::clamp(v, -32768, 32767); }
bool seen(s32 section) { return signed8(r32(coll::SECTION_STATES) + u32(section) * 10) > 0; }

// ---- The maths unit: its settings are what the strips and the code below them work with
enum : u32 { Turn = 0, Place = 5, LampTurn = 8, Back = 13, Shine = 16, Towards = 21, SizeSlope = 27, SizeBase = 28, Third = 29, Quarter = 30 };
u32& setting(u32 n) { return cpu->gte_ctrl[n]; }
void set_matrix(u32 first, const Matrix& m) { for (u32 i = 0; i < 4; ++i) setting(first + i) = u16(m.m[i * 2]) | u32(u16(m.m[i * 2 + 1])) << 16; setting(first + 4) = u32(s32(m.m[8])); }
void set_vector(u32 first, Vector v) { setting(first) = u32(v.x); setting(first + 1) = u32(v.y); setting(first + 2) = u32(v.z); }
Matrix matrix_now(u32 first) { Matrix m; for (u32 i = 0; i < 9; ++i) m.m[i] = low(setting(first + i / 2) >> (i & 1) * 16); return m; }
Vector vector_now(u32 first) { return {s32(setting(first)), s32(setting(first + 1)), s32(setting(first + 2))}; }
Vector moved(Vector a, Vector b) { return {s32(plus(u32(a.x), u32(b.x))), s32(plus(u32(a.y), u32(b.y))), s32(plus(u32(a.z), u32(b.z)))}; }
Vector turned(const Matrix& m, Vector v) { return transform(m, Angles{low(u32(v.x)), low(u32(v.y)), low(u32(v.z))}); }       // only the low 16 bits count

struct OnScreen { s32 size, depth, x, y, sort; };           // where the thing's own origin is on the screen, and how large its sphere is there
OnScreen see(u32 xy, u32 z) {
    u32* d = cpu->gte_data; d[0] = xy; d[1] = u32(s32(low(z))); vector_unit(0x180001);
    return {s32(d[8]), s32(d[27]), low(d[14]), low(d[14] >> 16), s32(d[19] & 0xffff)};
}
bool in_window(const OnScreen& s, s32 radius, u32 window) {
    return s.depth >= -radius && s.depth >= -s.size && s.x >= h16(window) - s.size && s.x <= h16(window + 4) + s.size && s.y >= h16(window + 2) - s.size / 2 && s.y <= h16(window + 6) + s.size / 2;
}
s32 squared(s32 v) { const s32 k = held(v); return std::min(k * k >> 12, 32767); }

// ---- Colours: 8 bits each for red, green, blue; the top byte goes through unchanged
struct Colour { s32 c[3]; };                            // 16 is one step of 8 bits
constexpr s32 Darker = -0x6000;                         // far below black: a small amount of it takes much away
Colour colour_16(u32 c) { return {{s32(c & 255) << 4, s32(c >> 8 & 255) << 4, s32(c >> 16 & 255) << 4}}; }
void aim(const Colour& c) { for (u32 i = 0; i < 3; ++i) setting(Towards + i) = u32(c.c[i]); }
u32 joined(u32 like, const s32* v) { u32 out = like & 0xff000000; for (int i = 0; i < 3; ++i) out |= u32(std::clamp(v[i], 0, 255)) << i * 8; return out; }
u32 blend(u32 colour, s32 amount) {                     // towards the colour aimed at; 4096 is all the way
    s32 v[3]; for (int i = 0; i < 3; ++i) { const s32 from = s32(colour >> i * 8 & 255) << 4; v[i] = (from * 4096 + (s32(setting(Towards + u32(i))) - from) * low(u32(amount))) >> 16; }
    return joined(colour, v);
}
u32 dim(u32 colour, s32 r, s32 g, s32 b) { const s32 by[3] = {r, g, b}; s32 v[3]; for (int i = 0; i < 3; ++i) v[i] = s32(colour >> i * 8 & 255) * low(u32(by[i])) >> 12; return joined(colour, v); }
u32 wide(u16 c) { return (c & 0x1fu) << 3 | (c & 0x3e0u) << 6 | u32(c >> 10) << 19; }       // from 15 bits. Bit 15 ends up in the top byte, as in the original

u32 part_of(u32 data, u32 which) { return data + r32(data + which); }  // the parts of a model file count from its start, not from their own place

// ---- Textures of the file being drawn
struct Textures {
    u32 table, pictures;
    explicit Textures(u32 data) : table(part_of(data, 0x18)), pictures(table + 0x14 + r32(table + 0x14)) {}
    u32 record(u32 n) const { return table + 4 + n * 0x18; }       // counted from 1. +8 its first picture, +0xa the one it shows now, +0xc and +0xe its size, +0x10 how many it has
    u32 picture(u32 n) const { return pictures + n * 16; }         // +0 place in the page, +2 page, +0xc palette
    u32 now(u32 n) const { return picture(r16(record(n) + 10)); }
};

// ---- Everything that is written for the graphics chip. Two sorts: the ready triangles of a mesh (the strips in models.cpp put them into the depth list), and the squares of an upright picture.
struct Triangle {
    static constexpr u32 BYTES = 40; enum Look : u32 { Textured = 1, BothSides = 2, SeeThrough = 4 }; u32 a;
    Triangle next() const { return {a + BYTES}; }
    bool drawn() const { return r32(a) >> 24 != 0; }     // the strips leave its length there
    u32 base() const { return r16(a + 0x26); }          // where its texture starts in the page
    bool flat() const { return base() == 0xffff; }
    u32 place(u32 i) const { return a + 12 + i * 12; }
    u32 colour(u32 i) const { return flat() ? a + 12 + i * 8 : a + 4 + i * 12; }
    void set_base(u32 v) const { w16(a + 0x26, v); }
    void set_corners(u32 base, u32 u, u32 v, u32 w) const { w16(place(0), u + base); w16(place(1), v + base); w16(place(2), w + base); }
    void set_picture(u32 picture, u32 blend) const { w16(a + 14, r16(picture + 12)); w16(a + 26, r16(picture + 2) | blend); }
    // Another texture in the place of the one it has. "from": it is worked out from that one (the same triangle for the other picture)
    void change_picture(u32 picture, Triangle from) const {
        const u32 to = r16(picture), was = from.base(), page = (r16(picture + 2) & 0xff9f) | (r16(from.a + 26) & 0x60); const u32 u = r16(from.place(0)) - was, v = r16(from.place(1)) - was, w = r16(from.place(2)) - was;
        w16(a + 26, page); w16(a + 14, r16(picture + 12)); set_corners(to, u, v, w); set_base(to);
    }
    void set_palette(u32 v) const { w16(a + 14, v); }
    void start_flat(u32 blend) const { w32(a, 8u << 24); w32(a + 4, 0xe1000200 | blend << 5); w32(a + 8, 0); }        // it brings its own drawing mode, a textured one has it in its page
    u32 look() const { return r8(a + 0x1f); }
};
u32 any_place(s32 z) { const s32 d = low(u32(z - 0x4000)); return r32(DEPTH_LIST) - u32(d * d >> 16) * 4; }        // in the depth list; unlike place_in without a limit, as in the original
void square(u32 place, u32 picture, s32 x, s32 y) {     // 64 by 64 pixels, solid: the background picture of the menus is made of these
    put(place, {0xe1000200 | (r16(picture + 2) & 0x9ffu), 0, 0x64808080, (u32(x) & 0xffff) | u32(y) << 16, r16(picture) | u32(r16(picture + 12)) << 16, 64 | 64 << 16});
}

// ---- Lamps
u32 lamp(u32 n) { return Lamps + n * LAMP_BYTES; }
u32 lamps_lit() { return r32(LampsOn); }                // low half: the lamps of this picture. High half: those the game has lit or renewed

template <class Do> void each_lit_corner(u32 mesh, Do change) {    // corners of 12 bytes: place, flags, colour. Those that take light have a colour of their own in a list, behind the fog colours
    u32 a = linked(mesh + CORNERS), own = linked(mesh + BASE_COLOURS); own += r16(own) * 2 + 2;
    for (;; a += 12) { const u32 flags = r16(a + 6); if (flags & 0x800) { w32(a + 8, change(a, wide(r16(own)) | (r32(a + 8) & 0xff000000))); own += 2; } if (flags & 0x400) return; }
}
s32 distance_squared(u32 corner) {                      // to the lamp, scaled by its matrix
    const Vector d = moved(turned(matrix_now(LampTurn), {low(r16(corner)), low(r16(corner + 2)), low(r16(corner + 4))}), vector_now(Back)); return squared(d.x) + squared(d.y) + squared(d.z);
}
// A lamp without a colour takes darkness away: next to it corners have their full own colour. Not the first one on a mesh: the brighter of both
void light_white(u32 mesh, u32 lamp, u32 ambient, bool first) {
    aim({{Darker, Darker, Darker}}); const u32 size = r8(lamp + LAMP_SIZE) & 31;
    each_lit_corner(mesh, [&](u32 corner, u32 own) {
        u32 c = blend(own, std::min(s32(ambient & 0xffff), distance_squared(corner) * 16 >> size)); if (first) return c;
        const u32 before = r32(corner + 8); u32 out = c & 0xff000000; for (int i = 0; i < 24; i += 8) out |= std::max(c >> i & 255, before >> i & 255) << i; return out;
    });
}
void light_coloured(u32 mesh, u32 lamp, u32 ambient, bool first) {
    if (first) ambient_light(mesh, ambient);
    aim(colour_16(r32(lamp + LAMP_COLOUR))); const u32 size = r8(lamp + LAMP_SIZE) & 31;
    each_lit_corner(mesh, [&](u32 corner, u32) { return blend(r32(corner + 8), std::max(0, 0x1000 - (distance_squared(corner) * 256 >> size))); });
}
void light_by(u32 mesh, u32 n, u32 ambient, bool first) { (r32(lamp(n) + LAMP_COLOUR) ? light_coloured : light_white)(mesh, lamp(n), ambient, first); }
void mark_lamps(u32 mesh, u32 lamps) {                  // for light_model. The last lamp has gone: back to the light of the section
    if (!lamps && r32(mesh) & LitByLamps) { w32(mesh, r32(mesh) & ~u32(LitByLamps)); ambient_light(mesh, r16(NOW_AMBIENT)); }
    else w32(mesh, r32(mesh) | LitByLamps);
    w16(mesh + LAMPS_NEAR, lamps);
}
// Which lamps reach the thing. The matrix of the maths unit is lost if one does, unless the thing is a single model
u32 lamps_near(u32 body, u32 model) {
    u32 found = 0; const Matrix view = matrix_now(Turn), back = load_matrix(ViewBack);
    for (u32 n = 0; n < LAMP_COUNT; ++n) {
        if (!(lamps_lit() >> n & 1)) continue;
        const u32 l = lamp(n); const Vector p = load_vector(body), d = minus({p.x >> 10, p.y >> 10, p.z >> 10}, load_vector(l)); const s32 reach = s32(r32(l + LAMP_REACH) + u32(h16(body + MODEL_RADIUS)));
        if (magnitude(d.x) > reach || magnitude(d.y) > reach || magnitude(d.z) > reach) continue;
        store_vector(l + LAMP_AWAY, d); w16(l + LAMP_AMBIENT, r16(NOW_AMBIENT)); store_vector(l + LAMP_TURNED, transform(back, vector_now(Place))); set_matrix(Turn, back); found |= 1u << n;
    }
    if (const u32 mesh = model ? r32(model + MODEL_MESH) : 0) { mark_lamps(mesh, found); if (found) set_matrix(Turn, view); }
    return found;
}

// ---- Colours that change by themselves: entries of 8 bytes: which corner, when, how much; the colour it starts from
void paint_by_table(u32 entry, u32 corners, u32 effect, s32 count) {       // the table: 128 is no change
    const u32 table = r32(effect + 4); aim({{r8(effect + 12) << 4, r8(effect + 13) << 4, r8(effect + 14) << 4}});
    for (; count > 0; --count, entry += 8) { const u32 e = r32(entry); w32(corners + (e & 0xffff), blend(r32(entry + 4), s32((r8(table + (e >> 16 & 0x3ff)) - 0x80u) * (e >> 26)))); }
}
void paint_ripple(u32 entry, u32 corners, u32 effect, s32 count) {         // a wave that runs over the corners
    const s32 most = h16(effect + 2), least = h16(effect + 4), near = h16(effect + 6), level = h16(effect + 8), shift = h16(effect + 10) + 8, time = h16(effect + 12); const bool over = r32(Repaint) != 0;      // over: lamps have painted them first
    aim(colour_16(r32(effect + 0x1c)));
    const auto base = [&](u32 of) { return r32(over ? corners + (r32(of) & 0xffff) : of + 4); };
    if (count > 0) for (u32 from = base(entry); count > 0; --count, entry += 8) {
        const u32 e = r32(entry), now = from; s32 v = s32(e >> 24); if (count > 1) from = base(entry + 8);       // read before this one is written: both may be the same corner
        if (v < near) v = std::max(times(difference(h16(coll::SINES + 2 + (((e >> 16) + u32(time)) & 255) * 64), level), v) >> (shift & 31), least);
        w32(corners + (e & 0xffff), blend(now, times(v, most) >> 4));
    }
}

// ---- Ready triangles
// A corner's place in the texture; the triangles of a strip bring one new corner each
struct Strip { u32 u = 0, v = 0, w = 0; void take(u32 at, bool goes_on) { if (goes_on) { u = v; v = w; w = r16(at); } else { u = r16(at); v = r16(at + 2); w = r16(at + 4); } } };
struct Surface {                                        // of one triangle: +0 look, +1 texture (0xff none), then its corners
    u32 a; bool plain() const { return r8(a + 1) == 0xff; } bool goes_on() const { return r8(a) & 0x20; } u32 blend() const { return (r8(a) & 3u) << 5; }
    Surface next() const { return {a + (plain() ? 2 : goes_on() ? 4 : 8)}; }
};
void build_textures(u32 mesh, u32 triangles) {
    const Textures t(r32(NOW_DATA)); Surface s{linked(mesh + SURFACES)}; Triangle p{triangles}; Strip strip;
    for (u32 n = r16(mesh + TRIANGLES); n--; s = s.next(), p = p.next()) {
        if (s.plain()) { p.set_base(0xffff); continue; }
        const u32 id = r8(s.a + 1), picture = id & 0x80 ? t.now(id & 0x7f) : t.picture(id), base = r16(picture);
        strip.take(s.a + 2, s.goes_on()); p.set_picture(picture, s.blend()); p.set_corners(base, strip.u, strip.v, strip.w); p.set_base(base);
    }
}
void move_textures(u32 mesh, u32 triangles) {           // only textures with several pictures
    const Textures t(r32(NOW_DATA)); Surface s{linked(mesh + SURFACES)}; Triangle p{triangles}; Strip strip;
    for (u32 n = r16(mesh + TRIANGLES); n--; s = s.next(), p = p.next()) {
        if (s.plain()) continue;
        const u32 id = r8(s.a + 1) & 0x7f; if (r8(t.record(id) + 0x10) < 2) continue;
        const u32 picture = t.now(id), base = r16(picture); strip.take(s.a + 2, s.goes_on()); p.set_picture(picture, s.blend()); p.set_corners(base, strip.u, strip.v, strip.w); p.set_base(base);
    }
}
// Colours in runs: 15 bits of colour, then how a triangle looks, then for how many corners. Tinted by the light on the body; the top byte of the tint is how solid the thing is
struct Run { u32 a, now, left = 0, bits = 0; bool next() { if (left--) return false; bits = now; a += 4; now = r32(a); left = (bits >> 22) - 1; return true; } };
void build_colours(u32 mesh, u32 triangles) {
    const u32 tint = r32(NOW_TINT), solid = (tint >> 24) + 1, fading = solid < 0x100 ? 2 : 0, light = (dim(tint & 0xffffff, s32(solid * 16), s32(solid * 16), s32(solid * 16)) & 0xffffff) | (fading | 0x34) << 24;
    Run run{mesh + COLOUR_RUNS, r32(mesh + COLOUR_RUNS)}; Triangle p{triangles}; u32 c = 0, n = r16(mesh + TRIANGLES);
    const auto next_colour = [&](bool textured) {
        if (run.next()) c = dim(textured ? light | (run.bits & 0x20000) << 8 : light, s32(run.bits & 0x1f) << 9, s32(run.bits >> 5 & 0x1f) << 9, s32(run.bits >> 10 & 0x1f) << 9);
        return c;
    };
    for (; n && !p.flat(); --n, p = p.next()) {
        for (u32 i = 0; i < 3; ++i) w32(p.colour(i), next_colour(true));
        w8(p.colour(2) + 3, (run.bits >> 17 & 6) | Triangle::Textured);
    }
    for (; n; --n, p = p.next()) {                      // the flat ones come last
        const u32 first = p.a + 12; for (u32 i = 0; i < 3; ++i) w32(first + i * 8, next_colour(false));
        const u32 look = run.bits >> 17; p.start_flat(look >> 3 & 3); w8(first + 19, look & 6); w8(first + 3, fading | (look & 1) << 1 | 0x30);
    }
}
bool copy_other_half(u32 mesh, u32 to, u32 ready) {
    if (r32(mesh) & (OwnBuffers | ChangesShape)) return false;
    const u32 bytes = r16(ready + READY_COUNT) * Triangle::BYTES; move(to, r8(Half) ? to - bytes : to + bytes, r16(mesh + TRIANGLES) * Triangle::BYTES); return true;
}
void make_see_through(u32 mesh, u32 triangles, u32 ready) {        // all of it in one faded colour
    const u32 colour = r32(FadeColours + u32(signed8(NOW_FADE)) * 4); Triangle p{triangles}; w32(ready + READY_TINT, 0xffffffff); w32(ready + READY_TINT + 4, 0xffffffff);     // its own colours must be made again
    for (u32 n = r16(mesh + TRIANGLES); n--; p = p.next()) {
        const bool flat = p.flat(); if (!flat) p.set_palette(r16(FadePalettes + (p.look() & Triangle::SeeThrough ? 14 : 0)));
        w32(p.colour(0), colour | (flat ? 0x32u : 0x34u) << 24); w32(p.colour(1), colour); w32(p.colour(2), (r32(p.colour(2)) & 0xff000000) | colour);
    }
}
struct Groups {                                         // triangles that share a texture which can be changed: 8 bytes: a list (linked), how many, the texture's number
    u32 a; u32 list(u32 i) const { return linked(a + 4 + i * 8); } u32 count(u32 i) const { return r16(a + 8 + i * 8); }
    s32 find(u32 texture) const { for (u32 i = 0; i < r32(a); ++i) if (r16(a + 10 + i * 8) == texture) return s32(i); return -1; }
};
u32 picture_of(u32 file, const Textures& t, u32 texture) { return t.now(to::texture_index(file, texture | 0x5000000) + 1); }
void put_other_textures(u32 mesh, u32 triangles) {      // the ones this body wears
    const u32 wish = r32(NOW_TEXTURES); if (!wish) return;
    const Groups g{linked(mesh + TEXTURE_GROUPS)}; const Textures t(r32(NOW_DATA)); if (!r16(wish)) return;
    const s32 i = g.find(r16(wish)); if (i < 0) return;
    const u32 picture = picture_of(r32(NOW_FILE), t, r16(wish + 2)), list = g.list(u32(i));
    for (u32 k = 0; k < g.count(u32(i)); ++k) { const Triangle p{triangles + r16(list + k * 2) * Triangle::BYTES}; p.change_picture(picture, p); }
}
void swap_in_mesh(u32 file, u32 model, u32 half, u32 other, u32 from, u32 to) {
    const Textures t(r32(file + 4)); const u32 mesh = r32(model + MODEL_MESH); if (!mesh) return;
    const Groups g{linked(mesh + TEXTURE_GROUPS)}; const s32 i = g.find(from); if (i < 0) return;
    const u32 picture = picture_of(file, t, to), list = g.list(u32(i));
    for (u32 k = 0; k < g.count(u32(i)); ++k) { const u32 at = r16(list + k * 2) * Triangle::BYTES; const Triangle p{half + at}; Triangle{other + at}.change_picture(picture, p); p.change_picture(picture, p); }
}

// Reflections: textures and palettes from the direction of the surface, after the strips have been linked in. The mesh says how far its texture reaches.
void build_reflections(u32 mesh, u32 triangles) {
    const u32 stretch = r32(mesh + STRETCH); const s32 across = s32(stretch >> 8 & 15), down = s32(stretch >> 12 & 15); set_vector(Back, {0x100 << across, 0x100 << down, 0x100 << across});
    Surface s{linked(mesh + SURFACES)}; u32 normal = linked(mesh + NORMALS); const u32 counts = r32(normal), shaded = counts & 0xffff; normal += 4; Triangle p{triangles}; const Matrix shine = matrix_now(Shine); motion_reflects();
    if (shaded) {                                       // shaded by one of sixteen palettes
        const OnScreen o = see(0, 0); const s32 view = low(u32(angle_of((0x100 - o.x) / 2, o.y - 0x80)));
        for (u32 i = 0; i < shaded; ++i, normal += 4, s.a += 8, p = p.next()) {
            if (!p.drawn()) continue;
            const s32 n = word(normal); const Vector d = turned(shine, {s32(u32(n) << 20) >> 22, s32(u32(n) << 10) >> 22, n >> 22});
            p.set_palette(r16(ShinyPalettes) + (u32((view + low(u32(angle_of(held(d.x) * 4, held(d.y) * 7))) + 0x800) / 256) & 15));
        }
    }
    const Vector middle = vector_now(Back);
    const auto place = [&](u32 x, u32 y, u32 z) {
        const Vector d = moved(turned(shine, {s32(x), s32(y), s32(z)}), middle); const s32 u = std::clamp(d.x, 0, 32767) * 16 >> (across + 7), v = std::clamp(d.y, 0, 32767) * 16 >> (down + 7);
        return u32(std::min(u, 63) | std::min(v, 63) << 8);
    };
    for (u32 i = 0; i < counts >> 16; ++i, s.a += 8, p = p.next()) {
        const bool drawn = p.drawn(), one = r8(s.a) & 0x10; u32 first = 0; if (drawn) first = place(r16(s.a + 2), r16(s.a + 4), r16(s.a + 6));
        if (one) { if (drawn) p.set_corners(p.base(), first, first, first); continue; }       // one direction for all of it
        if (drawn) { const u32 a = r32(normal), z = r32(normal + 4), b = r32(normal + 8); p.set_corners(p.base(), first, place(a, a >> 16, z), place(b, b >> 16, z >> 16)); }
        normal += 12;
    }
}
u32 picture_now(u32 mesh, s32 from) {                   // of a mesh that is a flip-book
    const u32 count = r8(mesh + PICTURES); return count ? (u32(magnitude(s32(r32(Steps) + u32(from)))) >> 2) % count : 0;
}
u32 room_for_triangles(u32 model, u32 keep) {
    const u32 mesh = r32(model + MODEL_MESH); if (!mesh) return 0;
    const u32 count = r16(mesh + TRIANGLES), ready = to::allocate_memory(keep, count * 2 * Triangle::BYTES + READY_BYTES, 1, 1); if (!ready) { w8(NoMemory, 1); return 0; }
    w16(ready, 4); w16(ready + READY_COUNT, count); w32(ready + READY_TINT, 0xffffffff); w32(ready + READY_TINT + 4, 0xffffffff); return ready;
}

// ---- The same places without the console's rounding, for our renderer: otherwise a slowly moving limb goes in small jumps
FinePlace fine_root; bool fine_root_known = false;
void fine_multiply(const double* a, const double* b, double* out) { double r[9]; for (int i = 0; i < 9; ++i) r[i] = a[i / 3 * 3] * b[i % 3] + a[i / 3 * 3 + 1] * b[i % 3 + 3] + a[i / 3 * 3 + 2] * b[i % 3 + 6]; std::copy(r, r + 9, out); }
void fine_apply(const FinePlace& p, double x, double y, double z, double* out) { double r[3]; for (int i = 0; i < 3; ++i) r[i] = p.m[i * 3] * x + p.m[i * 3 + 1] * y + p.m[i * 3 + 2] * z + p.t[i]; std::copy(r, r + 3, out); }
void fine_copy(const Matrix& m, double* out) { for (int i = 0; i < 9; ++i) out[i] = m.m[i] / 4096.0; }
void fine_turn(const double* a, bool xyz, double* m) {  // as rotation_xyz_fast and rotation_yzx
    constexpr double Unit = 3.14159265358979 / 2048; const double sx = std::sin(a[0] * Unit), cx = std::cos(a[0] * Unit), sy = std::sin(a[1] * Unit), cy = std::cos(a[1] * Unit), sz = std::sin(a[2] * Unit), cz = std::cos(a[2] * Unit);
    const double x[9] = {cz * cy, -sz * cy, sy, sz * cx + cz * sy * sx, cz * cx - sz * sy * sx, -cy * sx, sz * sx - cz * sy * cx, cz * sx + sz * sy * cx, cy * cx},
                 y[9] = {cz * cy, sx * sy - sz * cx * cy, sz * sx * cy + sy * cx, sz, cx * cz, -sx * cz, -cz * sy, sz * cx * sy + cy * sx, cx * cy - sz * sx * sy};
    std::copy(xyz ? x : y, (xyz ? x : y) + 9, m);
}
void fine_bone_turn(u32 bone, const anim::FineBone* f, double* m) {
    const Angles t = load_angles(bone + TURNED); const double rough[3] = {double(t.x), double(t.y), double(t.z)}; fine_turn(f ? f->turn : rough, (r32(bone + BONE_FLAGS) & anim::TurnKind) == anim::TurnsXyz, m);
    const double size = h16(bone + GROWN) * 4 / 4096.0; for (int i = 0; i < 9; ++i) m[i] *= size;
}

// ---- Models with bones
u32 node(s32 n) { return Nodes + u32(n) * NODE_BYTES; }
u32 model_record(u32 data, u32 n) { return part_of(data, MODELS) + n * MODEL_BYTES; }
void push_node(u32 to) { for (u32 i = 0; i < 8; ++i) w32(to + i * 4, setting(i)); }
void turn_bone(u32 bone, u32 to) {
    const u32 size = u32(h16(bone + GROWN)) * 4;
    if (!r32(bone + TURNED) && !r16(bone + TURNED + 4)) { for (u32 i = 0; i < 20; i += 4) w32(to + i, i & 4 ? 0 : size); return; }
    const Angles a = load_angles(bone + TURNED); Matrix m = (r32(bone + BONE_FLAGS) & anim::TurnKind) == anim::TurnsXyz ? rotation_xyz_fast(a) : rotation_yzx(a);
    if (size != 0x1000) scale(m, low(size), low(size), low(size));
    store_matrix(to, m);
}
bool draw_bone_model(u32 bone, u32 turn, u32 word_, u32 tint, u32 lamps, FinePlace& fine) {      // false: stop drawing the whole thing
    u32 m; for (;; word_ = r16(m + SIMPLER)) { m = model_record(r32(NOW_DATA), word_ & 255); if (!r16(m + SIMPLER) || s32(r16(m + SIMPLER_FROM)) >= h16(NOW_DISTANCE)) break; }
    const u32 kind = r32(m + MODEL_KIND);
    if (kind & FacesCamera) { Matrix own = load_matrix(turn); scale(own, low(r16(NOW_SCALE)), low(r16(NOW_SCALE + 2)), low(r16(NOW_SCALE + 4))); store_matrix(turn, own); set_matrix(Turn, load_matrix(FacingView)); }
    const Matrix here = multiply(matrix_now(Turn), load_matrix(turn)); store_matrix(turn, here); set_matrix(Turn, here); if (kind & FacesCamera) fine_copy(here, fine.m);
    if (!(kind & SharesCorners)) {                      // those would leave holes in their neighbours
        const s32 z = word(m + SPHERE + 4); setting(SizeBase) = 0; setting(SizeSlope) = u32(z >> 18);
        if (!in_window(see(r32(m + SPHERE), u32(z)), z >> 16, r32(NOW_WINDOW))) return true;
    }
    if (const u32 mesh = r32(m + MODEL_MESH); mesh && kind & TakesLamps) mark_lamps(mesh, lamps);
    const s32 faded = signed8(bone + FADED); w32(NOW_TINT, faded == -1 ? tint : (tint & 0xffffff) | u32(faded * 2 | 1) << 24);
    if (kind & Shiny) shine_from(matrix_now(Turn), BoneReflection);
    motion_exact(&fine); const bool drawn = draw_mesh(m, bone + BONE_TRIANGLES, s32(word_ & 255), s32(word_) >> 8); motion_exact(nullptr); return drawn;
}
void draw_bones(u32 lamps) {
    const u32 tint = r32(NOW_TINT); u32 bone = r32(NOW_BONES); s32 depth = 0; w32(SHARED_CORNERS, Corners); set_matrix(Turn, load_matrix(Nodes));
    FinePlace fine[Deepest + 2]; if (fine_root_known) fine[0] = fine_root; else { fine_copy(load_matrix(Nodes), fine[0].m); const Vector p = load_vector(Nodes + NODE_PLACE); fine[0].t[0] = p.x; fine[0].t[1] = p.y; fine[0].t[2] = p.z; }
    fine_root_known = false;
    for (;; bone += BONE_BYTES) {
        const u32 flags = r32(bone + BONE_FLAGS), here = node(depth), next = node(depth + 1); w16(here + NODE_FLAGS, flags);
        if ((flags & (anim::NoModel | anim::HasChildren)) != anim::NoModel) {
            const Vector at = load_vector(bone); set_vector(Back, load_vector(here + NODE_PLACE)); set_vector(Place, moved(turned(matrix_now(Turn), {at.x >> 10, at.y >> 10, at.z >> 10}), vector_now(Back)));
            const anim::FineBone* f = anim::fine_bone(bone); const double rough[3] = {double(at.x), double(at.y), double(at.z)}, *p = f ? f->place : rough; FinePlace& mine = fine[depth + 1]; mine = fine[depth]; fine_apply(fine[depth], p[0] / 1024, p[1] / 1024, p[2] / 1024, mine.t);
            if (!(flags & anim::NoModel)) { double m[9]; fine_bone_turn(bone, f, m); fine_multiply(fine[depth].m, m, mine.m); }
            turn_bone(bone, next); if (!(flags & anim::NoModel) && !draw_bone_model(bone, next, u32(s32(flags) >> 16), tint, lamps, mine)) return;
            if (flags & anim::HasChildren) { push_node(next); if (++depth >= Deepest) return; continue; }
        }
        while (r16(node(depth) + NODE_FLAGS) & anim::LastChild) if (--depth < 0) return;
        set_matrix(Turn, load_matrix(node(depth)));
    }
}

// ---- Entities
void widen_distance(u32 entity) {                       // a thing in a doorway is drawn as far as the further of the two sections
    const u32 door = r32(entity + TRIGGER), doorways = linked(coll::section_record(0) + 8);
    for (u32 side : {0x48u, 0x4au}) {
        const s32 section = h16(doorways + u32(h16(door + side)) * 4); if (!seen(section)) continue;
        const u32 zone = guest(zone_of, u32(section)); w16(NOW_FAR_END, std::max(r16(zone + 6), r16(NOW_FAR_END))); w16(NOW_NEAR_END, h16(zone + 8) < s32(r16(NOW_NEAR_END)) ? r16(NOW_NEAR_END) : r16(zone + 8));
    }
}
s32 surface_on_screen(Vector place) { set_vector(Place, place); return see(0, 0).y; }
void draw_one_model(u32 entity, u32 body) {             // without bones
    u32 number = u32(h16(body + PART)); if (s32(number) < 0) return;
    const u32 data = r32(NOW_DATA); u32 m = model_record(data, number);
    if (!full_detail() && r16(m + SIMPLER) && s32(r16(m + SIMPLER_FROM)) < h16(NOW_DISTANCE)) { number = r16(m + SIMPLER); m = model_record(data, number); }
    const u32 kind = r32(m + MODEL_KIND); Matrix turn = load_matrix(Nodes); if (kind & Shiny) shine_from(turn, Reflection);
    if (r32(body + SCALE) != 0x4000400 || h16(body + SCALE + 4) != 0x400) scale(turn, low(r16(body + SCALE) * 4u), low(r16(body + SCALE + 2) * 4u), low(r16(body + SCALE + 4) * 4u));
    if (kind & FacesCamera) set_matrix(Turn, load_matrix(FacingView));
    if (!(kind & FacesCamera && r32(entity + FLAGS2) & KeepsTurn)) { turn = multiply(matrix_now(Turn), turn); set_matrix(Turn, turn); }
    store_matrix(Nodes, turn);
    const s32 size = h16(body + SCALE); const u32 middle = u32(h16(m + MIDDLE) * size >> 10), radius = u32(h16(m + RADIUS) * size >> 10);
    w16(body + MODEL_CENTRE + 2, middle); w16(body + MODEL_CENTRE, middle); w16(body + MODEL_RADIUS + 2, radius); w16(body + MODEL_RADIUS, radius);
    if (lamps_lit() && r32(m + MODEL_KIND) & TakesLamps) lamps_near(body, m);
    if (kind & FacesCamera) fine_copy(matrix_now(Turn), fine_root.m);
    motion_exact(&fine_root); draw_mesh(m, body + SKELETON, s32(number), 0); motion_exact(nullptr);
}
bool draw_entity(u32 entity, u32 body) {                // false: not in view, its triangles can go. The maths unit has the view's matrix
    const u32 file = r32(body + FILE_); if (!file || word(file + 4) >= 0 || !r16(body + OPACITY)) return false;
    const Vector p = minus(load_vector(body), load_vector(EyeFine)), at = {p.x >> 10, p.y >> 10, p.z >> 10}; const u32 tilted = r32(body + ROLL), upright = tilted ? 0 : 2; const s32 radius = h16(body + MODEL_RADIUS + upright);
    if (radius) {
        set_vector(Place, turned(matrix_now(Turn), {at.x, at.y, at.z + h16(body + MODEL_CENTRE + upright)})); setting(SizeBase) = 0; setting(SizeSlope) = u32(radius >> 3);
        const u32 section = u32(h16(body + SECTION)), window = r32(coll::SECTION_STATES) + section * 10 + 2; w32(NOW_WINDOW, window);
        const OnScreen s = see(0, 0); if (!in_window(s, radius, window)) return false;
        const u32 zone = guest(zone_of, section); w16(NOW_FAR_END, r16(zone + 6)); w16(NOW_NEAR_END, r16(zone + 8)); w16(NOW_AMBIENT, r16(zone + 10));
        if (r32(entity + FLAGS) & HasDoor) guest(distance_widen, entity);
        if (s.depth - radius > r16(NOW_FAR_END) >> 1) return false;
    }
    const Vector place = turned(matrix_now(Turn), at); store_vector(Nodes + NODE_PLACE, place); set_vector(Place, place);
    if (tilted) store_matrix(Nodes, rotation_zxy({low(0u - r16(body + PITCH)), low(0u - r16(body + ROLL)), low(0u - r16(body + HEADING))}));
    else {
        const u32 a = u32(-h16(body + HEADING)), s = u32(coll::sine(a)) & 0xffff, c = u32(coll::cosine(a)) & 0xffff;
        w32(Nodes, c + ((0 - s) << 16)); w32(Nodes + 4, s << 16); w32(Nodes + 8, c); w32(Nodes + 12, 0); w32(Nodes + 16, 0x1000);
    }
    w32(NOW_FILE, file); w32(NOW_DATA, r32(file + 4)); w32(NOW_TEXTURES, body + OTHER_TEXTURES); w16(NOW_DISTANCE, u32(place.z) * 2); w8(NOW_FADE, r32(entity + FLAGS) & IsFaded ? r8(body + FADE) : 0xff);
    w32(NOW_TINT, (r32(body + LIGHT_NOW) & 0xffffff) | u32(r16(body + OPACITY)) << 24); w16(NOW_SURFACE, r32(entity + FLAGS2) & CutAtWater ? u32(surface_on_screen(place)) : 0);
    const u32 water = r8(body + WATER); w16(NOW_ORDER, r16(WaterOrder + ((r8(EyeUnder) & water & 1) << 1 | (water & 2)) * 2));
    {
        double own[9]; if (tilted) fine_copy(rotation_zxy({low(0u - r16(body + PITCH)), low(0u - r16(body + ROLL)), low(0u - r16(body + HEADING))}), own);
        else { const double a = -h16(body + HEADING) * 3.14159265358979 / 2048, s = std::sin(a), c = std::cos(a), m[9] = {c, -s, 0, s, c, 0, 0, 0, 1}; std::copy(m, m + 9, own); }
        for (int i = 0; i < 9; ++i) own[i] *= h16(body + SCALE + u32(i / 3) * 2) / 1024.0;
        FinePlace eye{}; fine_copy(matrix_now(Turn), eye.m); fine_apply(eye, p.x / 1024.0, p.y / 1024.0, p.z / 1024.0, fine_root.t); fine_multiply(eye.m, own, fine_root.m); fine_root_known = true;
    }
    if (!r32(entity + SCRIPT)) { draw_one_model(entity, body); fine_root_known = false; return true; }
    const u32 bones = r32(body + SKELETON); if (!bones) { fine_root_known = false; return true; }
    Matrix turn = load_matrix(Nodes); scale(turn, low(r16(body + SCALE) * 4u), low(r16(body + SCALE + 2) * 4u), low(r16(body + SCALE + 4) * 4u)); store_matrix(Nodes, multiply(matrix_now(Turn), turn));
    for (u32 i = 0; i < 6; i += 2) w16(NOW_SCALE + i, r16(body + SCALE + i) * 4u);
    w32(NOW_BONES, bones + BONES); guest(bones_draw, lamps_lit() ? lamps_near(body, 0) : 0); return true;
}
void draw_all() {
    const Matrix view = load_matrix(ViewTurn); const bool playing = signed8(RadioOpen) < 15; const u32 doorways = linked(coll::section_record(0) + 8); bool changed = true;
    for (u32 e = r32(Active); e; e = r32(e + NEXT_ANIMATED)) {
        const u32 flags = r32(e + FLAGS), body = r32(e + BODY); if ((flags & ShownNow) != SeenNow || (!playing && !(r32(e + FLAGS2) & DrawnInRadio))) continue;
        if (flags & HasDoor) { const u32 door = r32(e + TRIGGER); if (!seen(h16(body + SECTION)) && !seen(h16(doorways + u32(h16(door + 0x48)) * 4)) && !seen(h16(doorways + u32(h16(door + 0x4a)) * 4))) continue; }
        else if (!seen(h16(body + SECTION)) || !r16(body + OPACITY)) continue;
        if (changed) set_matrix(Turn, view);
        changed = (guest(entity_draw, e, body) & 255) != 0; if (!changed) free_model_triangles(e);
    }
}
template <class Free> void each_bone_triangles(u32 bones, Free free) { for (u32 i = 0; i < r16(bones); ++i) if (const u32 t = r32(bones + BONES + i * BONE_BYTES + BONE_TRIANGLES)) free(t); }
void let_go(u32 entity, void (*of_bones)(u32)) {
    const u32 body = r32(entity + BODY); if (!body) return;
    if (const u32 t = r32(body + SKELETON)) { if (r32(entity + SCRIPT)) of_bones(body); else to::free_memory_later(t); }
    if (const u32 t = r32(body + SHADOW)) to::free_memory_later(t);
}
void rest_pose(u32 bones, u32 from) {                   // from the model file: 12 bytes a bone
    const u32 count = r16(bones); u32 b = bones + BONES;
    for (u32 i = 0; i < count; ++i, b += BONE_BYTES, from += 12) {
        store_vector(b, {h16(from + 4) * 1024, h16(from + 6) * 1024, h16(from + 8) * 1024}); w16(b + BONE_FLAGS, r16(from + 2)); w16(b + BONE_MODEL, r16(from + 10)); w16(b + GROWN, 0x400); w32(b + BONE_TRIANGLES, 0); w32(b + GROW_STEPS, 0xff000000);
    }
}
u32 blank_skeleton(u32 body, s32 bones, s32 more, u32 bytes, u32 script) {  // returns the extra bytes behind it
    const s32 all = bones + more; if (!all) return 0;
    const u32 s = to::item_heap_alloc(u32(all) * BONE_BYTES + bytes + BONES, 0, 1); w32(body + SKELETON, s); if (!s) return 0;
    w16(s, u32(bones)); w32(s + 4, script);
    for (s32 i = 0; i < all; ++i) { const u32 b = s + BONES + u32(i) * BONE_BYTES; for (u32 k = 0; k < 6; k += 2) w16(b + TURNED + k, 0); w16(b + BONE_FLAGS, anim::NoModel); w16(b + BONE_MODEL, NO_MODEL); w16(b + GROWN, 0x400); w32(b + BONE_TRIANGLES, 0); w32(b + GROW_STEPS, 0xff000000); }
    w16(s + BONES + u32(bones - 1) * BONE_BYTES + BONE_FLAGS, anim::NoModel | anim::LastChild); return s + BONES + u32(all) * BONE_BYTES;
}
void lamps_of_model(u32 model, u32 part) {              // the lamps in it, behind its markers: 12 bytes: +2 z, +4 x, y, +8 colour, +11 size. The maths unit has the bone's place in the world
    const u32 chosen = r32(OneColour), t = linked(model + MODEL_LAMPS), first = t + 4 + r16(t) * 12, owner = part << 20 | u32(r16(model)) << 4 | 0x80000000; const Matrix m = matrix_now(Turn);
    for (u32 i = 0; i < r16(t + 2); ++i) {
        const u32 l = first + i * 12; const Vector p = moved(transform(m, Angles{low(r16(l + 4)), low(r16(l + 6)), low(r16(l + 2))}), vector_now(Place));
        add_lamp(owner | i, {s32(u32(p.x) << 10), s32(u32(p.y) << 10), s32(u32(p.z) << 10)}, (chosen ? chosen : r32(l + 8)) & 0xffffff, r8(l + 11));
    }
}
void ambient_on_bank(u32 data, u32 bank) {              // the sections of a bank that has just been loaded
    if (!r32(data + 0x34)) return;
    const u32 map = linked(data + 0x34), zones = linked(map + 8);
    for (u32 i = 0; i < r16(map); ++i) {
        const u32 record = map + 0x2c + i * 0x1c; if (r8(record + 14) != bank) continue;
        const u32 ambient = r16(zones + r16(record + 12) * 0x20 + 10), section = to::resolve_section(data, i); if (!section) continue;
        u32 meshes = linked(section + 0x18); for (u32 k = 0; k < r16(section + 0x2c); ++k, meshes += 4) if (r32(linked(meshes)) & HasAmbient) ambient_light(linked(meshes), ambient);
    }
}
u32 first_effect(u32 map) { return linked(map + 12); }  // how many, then 40 bytes each: +0x10 place, +0x20 what moves it, +0x24 what paints it
void run_effects(u32 map) { const u32 t = first_effect(map); for (u32 i = 0; i < r32(t); ++i) { const u32 e = t + 4 + i * 0x28; if (const u32 f = r32(e + 0x20)) guest(f, e); } }
void copy_light(u32 entity, u32 from) {                 // to a thing just made by another
    if (r16(entity + anim::LISTED) & 4) return;
    const u32 body = r32(entity + BODY); w8(body + WATER, r8(from + WATER)); w32(body + LIGHT_NOW, r32(from + LIGHT_NOW)); w32(body + LIGHT_THERE, r32(from + LIGHT_THERE)); update_light(entity, body, true); w32(entity, r32(entity) & ~0x800u);
}
}

// ---- Drawing
void shine_from(const Matrix& from, u32 base) {         // the original also adds the place on the way, to every column
    const Matrix b = load_matrix(base); const Vector place = vector_now(Place); Matrix out;
    for (int c = 0; c < 3; ++c) { const Vector v = moved(transform(b, Angles{from.m[c], from.m[3 + c], from.m[6 + c]}), place); out.m[c] = s16(held(v.x)); out.m[3 + c] = s16(held(v.y)); out.m[6 + c] = s16(held(v.z)); }
    set_matrix(Shine, out);
}
void draw_picture(u32 mesh) {
    const Textures t(r32(NOW_DATA)); const OnScreen o = see(0, 0); const s32 z = o.sort + h16(NOW_ORDER); if (z <= 0) return;
    const u32 record = t.record(r16(mesh + 6)), place = any_place(z); u32 n = r16(record + 8); const s32 across = r16(record + 12) >> 6, down = r16(record + 14) >> 6;
    for (s32 i = 0; i < across; ++i) for (s32 k = 0; k < down; ++k, ++n) {
        const u32 picture = t.picture(n); if (r16(picture + 12)) square(place, picture, o.x + (i * 2 - across) * 32, o.y + (k * 2 - down) * 32);      // else an empty square
    }
}
bool draw_mesh(u32 model, u32 keep, s32 number, s32 picture) {
    const u32 mesh = r32(model + MODEL_MESH), kind = r32(model + MODEL_KIND); if (!mesh) return true;
    if (kind & LevelMesh) { guest(draw_level_mesh, model, keep); return true; }
    if (kind & NotDrawn) return false;
    if (kind & Facing) { w32(Next, to::mesh_draw_sprites(mesh, r32(Next))); return true; }
    if (!r16(mesh + TRIANGLES)) return true;
    u32 ready = r32(keep); if (ready && word(ready + READY_MODEL) != number) { to::free_memory_later(ready); ready = 0; }
    if (!ready) { ready = room_for_triangles(model, keep); if (!ready) return false; w32(ready + READY_MODEL, u32(number)); }
    const u32 half = u32(s32(signed8(Half))), tint = r32(NOW_TINT), made_for = ready + READY_TINT + half * 4, triangles = ready + READY_BYTES + (half ? r16(ready + READY_COUNT) * Triangle::BYTES : 0);
    if (r32(made_for) != tint) {
        if (r32(ready + READY_TINT + (half ? 0 : 4)) != tint || !copy_other_half(mesh, triangles, ready)) { if (r32(made_for) == 0xffffffff) build_textures(mesh, triangles); build_colours(mesh, triangles); }
        w32(made_for, tint);
    }
    if (kind & MovingTextures) move_textures(mesh, triangles);
    if (kind & OtherTextures) put_other_textures(mesh, triangles);
    if (signed8(NOW_FADE) >= 0) make_see_through(mesh, triangles, ready);
    setting(Third) = 0x555; setting(Quarter) = 0x400;   // for the average depth of three and four corners
    if (picture < 0) picture = kind & FlipBook ? s32(picture_now(mesh, picture)) : 0;
    guest(kind & SharesCorners ? draw_shared_strips : draw_strips, mesh, triangles, u32(picture)); if (kind & Shiny) build_reflections(mesh, triangles);
    return true;
}
void draw_state_defaults() {
    w32(NOW_TINT, 0xff404040); w32(NOW_TEXTURES, 0); w16(NOW_DISTANCE, 0); w16(NOW_ORDER, 0); w8(NOW_FADE, 0xff); w16(NOW_AMBIENT, 0); w16(NOW_SURFACE, 0); w32(NOW_WINDOW, WholeScreen);
}
s32 draw_standalone(u32 file, u32 animation, u32 matrix, s32 frame) {
    if (!file || word(file + 4) >= 0) return -1;
    if ((animation & 0xff000000) == 0x3000000) animation = to::skin_anim_index(file, animation);
    const u32 a = to::find_anim_lod(file, animation, 0, 0); if (!a) return -1;
    const coll::Frame body(0xc0); w32(body.a + FILE_, file); if (!new_skeleton(body.a, r8(a + 6))) return -1;       // a body for the time of this call
    if (frame < 0) { const u32 count = r16(a + 4), at = r32(Clock) * r16(a + 16) >> 8; frame = s32(count ? at % count : at); }
    const u32 bones = r32(body.a + SKELETON); to::anim_apply_frame(body.a, bones, to::anim_frame(a, u32(frame)));
    for (u32 i = 0; i < 6; i += 2) w16(NOW_SCALE + i, 0x1000);
    w32(NOW_BONES, bones + BONES); move(Nodes, matrix, NODE_BYTES); guest(bones_draw, 0); free_skeleton(body.a); return frame;
}

// ---- Memory of models
bool new_skeleton(u32 body, u32 skin) {
    const u32 record = to::skin_record(r32(body + FILE_), skin), count = r8(record + 4), pose = record + 8 + r32(record + 8); if (!count) return false;
    const u32 s = to::item_heap_alloc(count * BONE_BYTES | BONES, 0, 1); w32(body + SKELETON, s); if (!s) return false;
    w16(s, count); w32(s + 4, skin); rest_pose(s, pose); return true;
}
void free_triangles(u32 body) { if (const u32 s = r32(body + SKELETON)) each_bone_triangles(s, [](u32 t) { to::free_memory_later(t); }); }
void free_skeleton(u32 body) { if (const u32 s = r32(body + SKELETON)) { free_triangles(body); to::item_heap_free(s); w32(body + SKELETON, 0); } }
void free_model(u32 entity) { let_go(entity, free_skeleton); }
void free_model_triangles(u32 entity) { let_go(entity, free_triangles); }
void free_models(u32 file) { for (u32 e = r32(Active); e; e = r32(e + NEXT_ANIMATED)) if (!file) free_model(e); else if (r32(r32(e + BODY) + FILE_) == file) free_model_triangles(e); }
void swap_texture(u32 entity, u32 model, u32 from, u32 to, bool both) {
    const u32 body = r32(entity + BODY), file = r32(body + FILE_); if (!file) return;
    const u32 data = r32(file + 4); if (s32(data) >= 0) return;
    if (!model) { const u32 record = Textures(data).record(from & 0x7f); w16(record + 8, to); w16(record + 10, to); return; }
    const u32 bones = r32(body + SKELETON); if (!bones || !r32(entity + SCRIPT)) return;
    for (u32 i = 0, count = r16(bones); i < count; ++i) {
        const u32 bone = bones + BONES + i * BONE_BYTES, m = model_record(data, r16(bone + BONE_MODEL)), ready = r32(bone + BONE_TRIANGLES); if ((model != AnyBone && r16(m) != (model & 0xffff)) || !ready) continue;
        u32 a = ready + READY_BYTES, b = a + r16(ready + READY_COUNT) * Triangle::BYTES; if (!both) a = b = r8(Half) ? b : a;
        swap_in_mesh(file, m, a, b, from & 0xffff, to & 0xffff);
    }
}

// ---- Lamps and light
s32 add_lamp(u32 owner, Vector at, u32 colour, u32 size) {
    const u32 lit = lamps_lit(); const auto taken = [&](u32 n) { return (lit & 0x10001u << n) != 0; }; u32 n = 0;
    while (n < LAMP_COUNT && !(taken(n) && r32(lamp(n) + LAMP_OWNER) == owner)) ++n;
    if (n == LAMP_COUNT) { n = 0; while (n < LAMP_COUNT && taken(n)) ++n; if (n == LAMP_COUNT) return -1; }
    const u32 l = lamp(n); const s32 reach = s32(0x4000u << (size & 31)); w32(LampsOn, lit | 0x10000u << n);
    w32(l + LAMP_COLOUR, colour); w8(l + LAMP_SIZE, size); w32(l + LAMP_REACH, reach < 1 ? 0 : u32(square_root(reach)) * 2); w32(l + LAMP_OWNER, owner); w32(l + LAMP_SEEN, r32(PictureNumber)); store_vector(l, {at.x >> 10, at.y >> 10, at.z >> 10});
    return s32(n);
}
void clear_lamps() { for (u32 n = 0; n < LAMP_COUNT; ++n) { w32(lamp(n) + LAMP_OWNER, 0); w32(lamp(n) + LAMP_SEEN, r32(PictureNumber) - 1); } w32(LampsOn, 0); }
void age_lamps() {                                      // a lamp nobody renewed is drawn once more, for what it lit to be put back
    for (u32 n = 0; n < LAMP_COUNT; ++n) { const u32 lit = lamps_lit(); if (lit & 0x10001u << n && r32(lamp(n) + LAMP_SEEN) != r32(PictureNumber)) w32(LampsOn, (lit | u32(s32(lit) >> 16)) & ~(0x10000u << n)); }
}
bool lamps_reach(u32 mesh, u32 box, u32 section) {      // box: lowest and highest x, y, z
    const u32 lit = lamps_lit(); if (lit) {
        u32 found = 0;
        for (u32 n = 0; n < LAMP_COUNT; ++n) {
            if (!(lit >> 16 >> n & 1)) continue;
            const Vector d = minus(load_vector(lamp(n)), load_vector(section + 0x30)); const s32 reach = word(lamp(n) + LAMP_REACH), at[3] = {d.x, d.y, d.z}; bool in = true;
            for (u32 i = 0; i < 3; ++i) in &= s32(u32(at[i]) + u32(reach)) >= h16(box + i * 4) && difference(at[i], reach) <= h16(box + i * 4 + 2);
            if (in) found |= 1u << n;
        }
        if (found) { w16(mesh + LAMPS_NEAR, r16(mesh + LAMPS_NEAR) | found); w32(mesh, r32(mesh) | LitByLamps); }
    }
    return (r32(mesh) & LitByLamps) != 0;
}
void ambient_light(u32 mesh, u32 ambient) { aim({{Darker, Darker, Darker}}); each_lit_corner(mesh, [&](u32, u32 own) { return blend(own, s32(ambient)); }); }
void light_model(u32 mesh) {                            // the lamps that lamps_near found
    u32 lamps = r16(mesh + LAMPS_NEAR); if (!lamps) return;
    if (!lamps_lit()) { w16(mesh + LAMPS_NEAR, 0); return; }
    bool first = true; Vector place{};
    for (u32 n = 0; n < LAMP_COUNT; ++n) {
        if (!(lamps >> n & 1)) continue;
        if (first) { const Matrix back = load_matrix(ViewBack); set_matrix(LampTurn, multiply(back, matrix_now(Turn))); place = transform(back, vector_now(Place)); }
        set_vector(Back, moved(load_vector(lamp(n) + LAMP_AWAY), minus(place, load_vector(lamp(n) + LAMP_TURNED)))); light_by(mesh, n, r16(lamp(n) + LAMP_AMBIENT), first); first = false;
    }
}
u32 light_meshes(u32 meshes, u32 section, u32 ambient) {           // section 0: a model, its lamps are done. Returns which meshes have corners that move
    u32 moving = 0; const Matrix view = load_matrix(LampView); set_matrix(LampTurn, view);
    for (u32 mesh = meshes; mesh; mesh = r32(mesh + NEXT_MESH)) {
        const u32 flags = r32(mesh), lamps = r16(mesh + LAMPS_NEAR);
        if (flags & LitByLamps) {
            if (section && lamps) {
                bool first = true;
                for (u32 n = 0; n < LAMP_COUNT; ++n) if (lamps >> n & 1) { set_vector(Back, turned(view, minus(load_vector(section + 0x30), load_vector(lamp(n))))); light_by(mesh, n, ambient, first); first = false; }
            } else { if (section) ambient_light(mesh, ambient & 0xffff); w32(mesh, flags & ~u32(LitByLamps)); }      // the last lamp has gone
            w16(mesh + LAMPS_NEAR, 0);
        }
        if (!(flags & MovesColours)) continue;
        const u32 list = linked(mesh + MOVEMENTS), corners = linked(mesh + CORNERS), map = r32(coll::LEVEL); u32 a = list + 8; w32(Repaint, lamps); moving |= r8(list + 2);
        for (u32 i = 0; i < r8(list); ++i, a += 4 + r16(a) * 8) { const u32 effect = first_effect(map) + 4 + r16(a + 2) * 0x28; if (const u32 paint = r32(effect + 0x24)) guest(paint, a + 4, effect, corners, r16(a)); }
        for (u32 i = 0; i < r8(list + 1); ++i, a += 4 + r16(a) * 8) { const u32 table = part_of(r32(NOW_DATA), 0x18); paint_by_table(a + 4, corners, linked(table + 0x18) + r16(a + 2) * 16, r16(a)); }
    }
    return moving;
}
u32 nearest_effect(Vector at, u32 update, u32 paint) {
    const u32 map = r32(coll::LEVEL); if (!map) return 0;
    const u32 t = first_effect(map); u32 best = 0; s32 closest = 10000 * 1024;
    for (u32 i = 0; i < r32(t); ++i) { const u32 e = t + 4 + i * 0x28; const s32 d = distance(at, load_vector(e + 0x10)); if (d < closest) { best = e; closest = d; } }
    if (best) { w32(best + 0x20, update); w32(best + 0x24, paint); }
    return best;
}
void update_light(u32 entity, u32 body, bool at_once) {
    const u32 flags = r32(entity + FLAGS2), water = r8(body + WATER); u32 there, strength = 0x40;
    if (flags & OwnLight) there = r32(body + LIGHT_THERE);
    else { const bool under = water & 2 || (!at_once && r8(EyeUnder) & water & 1); there = r32(guest(zone_of, u32(h16(body + SECTION))) + (under ? 0x1c : 0x18)) & 0xffffff; }
    if (!(flags & Unlit)) { strength = r8(body + BRIGHTNESS); there = dim(there, s32(strength << 5), s32(strength << 5), s32(strength << 5)); }
    if (!(flags & OwnLight)) w32(body + LIGHT_THERE, there | strength << 24);
    if (at_once && !(r32(entity) & LightStands)) { w32(body + LIGHT_THERE, r32(body + LIGHT_NOW)); w32(body + LIGHT_NOW, there); return; }
    const s32 fast = std::min(coll::root_of(word(body + RUN_SPEED)), 0x20); aim(colour_16(r32(body + LIGHT_NOW))); w32(body + LIGHT_NOW, blend(there, fast * 12 + 0xccc));    // the faster it runs the more it keeps of the light before
}
void light_from_floor(u32 polygon, u32 body) {          // the brightest part of any corner's colour
    u32 most = 0; for (u32 i = 0; i < 12; ++i) if (i % 4 != 3) most = std::max<u32>(most, r8(polygon + 8 + i / 4 * 12 + i % 4));
    const u32 least = r16(polygon + 6) & 0x800 ? 0 : 0x30, limit = r8(body + WATER) == 2 ? 0x80 : 0xc0; w8(body + BRIGHTNESS, most < least ? least : std::min(most, limit));
}

namespace {
template <void (*F)()> u32 run() { F(); return 0; }
template <void (*F)(u32)> u32 run() { F(arg(0)); return 0; }
template <void (*F)(u32, u32)> u32 run() { F(arg(0), arg(1)); return 0; }
template <void (*F)(u32, u32, u32)> u32 run() { F(arg(0), arg(1), arg(2)); return 0; }
u32 on_stack(int n) { return r32(cpu->gpr[29] + u32(n) * 4); }      // the fifth argument is number 4
void on(const char* name, u32 usa, u32 eu, Fn fn) { add("actors", name, at(usa, eu), fn); }
}
void add_all() {
    on("light_random_flicker", 0x8001d9f8, 0x8001dab8, [] { w16(arg(0) + 2, random(visual) & 255); return 0u; });
    on("box_touches_lights", 0x80044d5c, 0x80044f1c, by_table<to::box_touches_lights>);
    on("light_model", 0x80045974, 0x80045b34, run<light_model>);
    on("animate_vertex_colours", 0x80048bbc, 0x80048d7c, [] { paint_by_table(arg(0), arg(1), arg(2), s32(arg(3))); return 0u; });
    on("ripple_vertex_colours", 0x80048d24, 0x80048ee4, [] { paint_ripple(arg(0), arg(2), arg(1), s32(arg(3))); return 0u; });
    on("light_section_meshes", 0x80048e74, 0x80049034, by_table<to::light_section_meshes>);
    on("light_mesh_white", 0x80049138, 0x800492f8, [] { light_white(arg(0), arg(1), arg(2), arg(3) != 0); return 0u; });
    on("light_mesh_coloured", 0x800493a4, 0x80049564, [] { light_coloured(arg(0), arg(1), arg(2), arg(3) != 0); return 0u; });
    on("light_mesh_ambient", 0x800494bc, 0x8004967c, run<ambient_light>);
    on("set_nearest_colour_effect", 0x800498bc, 0x80049a7c, by_table<to::set_nearest_colour_effect>);
    on("run_colour_effects", 0x800499a8, 0x80049b68, run<run_effects>);
    on("lights_clear", 0x80049a20, 0x80049be0, run<clear_lamps>);
    on("bank_apply_ambient", 0x80049a5c, 0x80049c1c, run<ambient_on_bank>);
    on("light_add", 0x80049b98, 0x80049d58, by_table<to::light_add>);
    on("lights_expire", 0x80049d14, 0x80049ed4, run<age_lamps>);
    on("model_widen_draw_distance", 0x8004a384, 0x8004a544, run<widen_distance>);
    on("mesh_prims_make_transparent", 0x8004a4e4, 0x8004a6a4, run<make_see_through>);
    on("mesh_envmap_uvs", 0x8004a5b8, 0x8004a778, run<build_reflections>);
    on("mesh_swap_textures_override", 0x8004a968, 0x8004ab28, run<put_other_textures>);
    on("mesh_update_animated_textures", 0x8004ab54, 0x8004ad14, run<move_textures>);
    on("mesh_build_prim_textures", 0x8004ac90, 0x8004ae50, run<build_textures>);
    on("mesh_build_prim_colours", 0x8004adb0, 0x8004af70, run<build_colours>);
    on("mesh_copy_other_buffer", 0x8004afa8, 0x8004b168, [] { return u32(copy_other_half(arg(0), arg(1), arg(2))); });
    on("mesh_alloc_prim_cache", 0x8004b034, 0x8004b1f4, [] { return room_for_triangles(arg(0), arg(1)); });
    on("skeleton_draw", 0x8004b6e8, 0x8004b8a8, run<draw_bones>);
    on("object_draw", 0x8004bfbc, 0x8004c17c, [] { return u32(draw_entity(arg(0), arg(1))); });
    on("mesh_draw", 0x8004c848, 0x8004ca08, by_table<to::mesh_draw>);
    on("objects_draw_all", 0x8004cb04, 0x8004ccc4, run<draw_all>);
    on("object_screen_y", 0x8004cd20, 0x8004cee0, [] { return u32(surface_on_screen({s32(cpu->gte_data[25]), s32(cpu->gte_data[26]), s32(cpu->gte_data[27])})); });
    on("set_light_matrix", 0x8004cd6c, 0x8004cf2c, by_table<to::set_light_matrix>);
    on("object_find_dynamic_lights", 0x8004ce8c, 0x8004d04c, [] { return lamps_near(arg(0), arg(1)); });
    on("mesh_flipbook_frame", 0x8004d0d4, 0x8004d294, [] { return picture_now(arg(0), s32(arg(1))); });
    on("set_light_matrix_from_current", 0x8004d11c, 0x8004d2dc, [] { shine_from(matrix_now(Turn), BoneReflection); return 0u; });
    on("object_free_model_memory", 0x8004d27c, 0x8004d43c, run<free_model>);
    on("object_free_prim_caches", 0x8004d2fc, 0x8004d4bc, run<free_model_triangles>);
    on("all_objects_free_on_reset", 0x8004d37c, 0x8004d53c, by_table<to::all_objects_free_on_reset>);
    on("objects_free_models", 0x8004d3b4, 0x8004d574, run<free_models>);
    on("skeleton_init_bones", 0x8004d430, 0x8004d5f0, run<rest_pose>);
    on("skeleton_create", 0x8004e1e8, 0x8004e3a8, by_table<to::skeleton_create>);
    on("skeleton_create_blank", 0x8004e280, 0x8004e440, by_table<to::skeleton_create_blank>);
    on("skeleton_free", 0x8004e360, 0x8004e520, run<free_skeleton>);
    on("skeleton_free_prim_caches", 0x8004e3f4, 0x8004e5b4, run<free_triangles>);
    on("mesh_swap_texture", 0x8004e470, 0x8004e630, [] { swap_in_mesh(arg(0), arg(1), arg(2), arg(3), on_stack(4) & 0xffff, on_stack(5) & 0xffff); return 0u; });
    on("object_swap_texture", 0x8004e61c, 0x8004e7dc, by_table<to::object_swap_texture>);
    on("bone_add_lights_callback", 0x8004e7b0, 0x8004e970, [] { lamps_of_model(arg(0), arg(1)); return 0u; });
    on("object_update_model_lights", 0x8004e8dc, 0x8004ea9c, by_table<to::object_update_model_lights>);
    on("model_draw_animated_standalone", 0x8004ecf4, 0x8004eeb4, by_table<to::model_draw_animated_standalone>);
    on("draw_state_defaults", 0x8004ee78, 0x8004f038, run<draw_state_defaults>);
    on("copy_actor_light", 0x8005d614, 0x8005d8c4, run<copy_light>);
    on("update_actor_light", 0x8005d7e4, 0x8005da94, by_table<to::update_actor_light>);
    on("light_from_floor_colour", 0x8005d9a4, 0x8005dc54, run<light_from_floor>);
}
}
namespace atl { void add_actors() { actors::add_all(); } }

// For the other files: calls.h.
namespace atl::to {
using namespace actors;
void skeleton_free(u32 a0) { free_skeleton(a0); }
u32 skeleton_create(u32 a0, u32 a1) { return u32(new_skeleton(a0, a1)); }
u32 skeleton_create_blank(u32 a0, u32 a1, u32 a2, u32 a3, u32 a4) { return blank_skeleton(a0, s32(a1), s32(a2), a3, a4); }
u32 object_swap_texture(u32 a0, u32 a1, u32 a2, u32 a3, u32 a4) { swap_texture(a0, a1, a2, a3, a4 != 0); return 0u; }
void copy_actor_light(u32 a0, u32 a1) { copy_light(a0, a1); }
void object_free_model_memory(u32 a0) { free_model(a0); }
void objects_free_models(u32 a0) { free_models(a0); }
u32 mesh_draw(u32 a0, u32 a1, u32 a2, u32 a3) { return u32(draw_mesh(a0, a1, s32(a2), s32(a3))); }
u32 model_draw_animated_standalone(u32 a0, u32 a1, u32 a2, u32 a3) { return u32(draw_standalone(a0, a1, a2, s32(a3))); }
void draw_state_defaults() { actors::draw_state_defaults(); }
u32 set_light_matrix(u32 a0, u32 a1) { shine_from(load_matrix(a0), a1); return 0u; }
u32 object_update_model_lights(u32 a0, u32 a1) { const u32 e = a0; w32(OneColour, a1); coll::guest5(coll::for_each_bone_part, e, bone_lamps, r32(e + BODY), 0x4000, 0x80); return 0u; }
u32 light_add(u32 a0, u32 a1, u32 a2, u32 a3) { return u32(add_lamp(a0, load_vector(a1), a2, a3)); }
u32 set_nearest_colour_effect(u32 a0, u32 a1, u32 a2) { return nearest_effect(load_vector(a0), a1, a2); }
void light_from_floor_colour(u32 a0, u32 a1) { light_from_floor(a0, a1); }
u32 update_actor_light(u32 a0, u32 a1, u32 a2) { update_light(a0, a1, a2 != 0); return 0u; }
void bank_apply_ambient(u32 a0, u32 a1) { ambient_on_bank(a0, a1); }
u32 all_objects_free_on_reset() { to::DrawSync(); free_models(0); to::for_blocks_with_tag(3, file_block_freed); return 0u; }
void lights_clear() { clear_lamps(); }
void run_colour_effects(u32 a0) { run_effects(a0); }
u32 box_touches_lights(u32 a0, u32 a1, u32 a2) { return lamps_reach(a0, a1, a2) ? u32(LitByLamps) : 0; }
u32 light_section_meshes(u32 a0, u32 a1, u32 a2) { return light_meshes(a0, a1, a2); }
void light_model(u32 a0) { actors::light_model(a0); }
}
