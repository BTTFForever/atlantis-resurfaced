// The floor and water under a body, edges and walls to hold on to, and points on monsters' paths.
#include "collision.h"
#include "calls.h"
#include <algorithm>
#include <vector>

namespace atl::coll {
// Results of the last look at the floor and at edges, read by other code too.
constexpr u32 FLOOR_POLY = at(0x800968f0, 0x80096c70), FLOOR_RECORD = at(0x800968c8, 0x80096c48), WATER_RECORD = at(0x800968cc, 0x80096c4c),
              ABOVE_RECORD = at(0x800968c0, 0x80096c40), ABOVE_POLY = at(0x800968c4, 0x80096c44), SEEN = at(0x800968d0, 0x80096c50);
constexpr u32 SEARCH_AT = at(0x800968f8, 0x80096c78), SEARCH_BEST = at(0x80096904, 0x80096c84), SEARCH_RADIUS = at(0x80096908, 0x80096c88), SEARCH_FLAGS = at(0x8009690c, 0x80096c8c),
              ALONG_EDGE = at(0x80096910, 0x80096c90), SEARCH_ENTITY = at(0x80096914, 0x80096c94);
constexpr u32 MOST_SECTIONS = 16, MOST_LEAVES = 48; constexpr s32 NO_FLOOR = -0x40000000, NOTHING_ABOVE = 0x40000000, NOT_FOUND = 9999 * 9999;

// ---- Floors
static std::vector<s16> leaves_at(s32 x, s32 y, u32 boxes) {
    std::vector<s16> found;
    walk_boxes(boxes, 32, [&](Box b) { return b.high(0) >= x && x >= b.low(0) && b.high(1) >= y && y >= b.low(1); },
        [&](Box, s32 n) { found.push_back(s16(n)); return found.size() < MOST_LEAVES; });
    return found;
}
static u32 collect_box_leaves() { const auto f = leaves_at(s32(arg(0)), s32(arg(1)), arg(3)); for (u32 i = 0; i < f.size(); ++i) w16(arg(2) + i * 2, u32(f[i])); return u32(f.size()); }

static bool in_portal(u32 door, u32 body, bool below) {
    const V3 p = v3(body); const s32 centre = h16(body + CENTRE); V3 low = v3(door + 8), high = low;
    for (u32 c = 1; c < 4; ++c) { const V3 v = v3(door + 8 + c * 12); for (int i = 0; i < 3; ++i) { low[i] = std::min(low[i], v[i]); high[i] = std::max(high[i], v[i]); } }
    for (int i = 0; i < 2; ++i) if (p[i] >> 10 < low[i] || p[i] >> 10 > high[i]) return false;
    return below ? p.z >> 10 >= sub(low.z, centre) : p.z >> 10 <= add(high.z, centre);
}
static u32 actor_in_portal_bounds() { return in_portal(arg(0), arg(1), arg(2) != 0); }
static void add_neighbours(u32 section, u32 body, u32& count, bool below) {
    for (u32 door = linked(section_record(section) + 8); h16(door + 2) != -1 && count < MOST_SECTIONS; door += 0x40) {
        bool seen = false; for (u32 i = 0; i < count && !seen; ++i) seen = s32(r16(SEEN + i * 2)) == h16(door);
        if (!seen && in_portal(door, body, below)) w16(SEEN + count++ * 2, r16(door));
    }
}

static void floor_below(u32 body) {
    u32 section = r16(body + SECTION), count = 1; s32 best = NO_FLOOR;
    w32(FLOOR_POLY, 0); w32(WATER_RECORD, 0); w32(FLOOR_RECORD, 0); w32(body + SURFACE, u32(NO_FLOOR)); w16(SEEN, section);
    for (u32 look = 0; look < count; ++look) {
        const u32 here = r16(SEEN + look * 2); if (!loaded(s32(here))) return;
        const u32 data = section_data(here), meshes = linked(data + 0x18), boxes = linked(data + 8); const V3 p = v3(body); const s32 bottom = s32(r32(data + 0x38));
        if (!look) w32(body + FLOOR, u32(shl(add(h16(boxes + 8), bottom), 10)));
        const s32 x = s16((p.x >> 10) - r16(data + 0x30)), y = s16((p.y >> 10) - r16(data + 0x34)), z = add(sub(p.z, shl(bottom, 10)), shl(h16(body + CENTRE), 10));
        for (const s16 leaf : leaves_at(x, y, boxes)) {
            const Box b{boxes + u32(leaf) * 16}; if (best >> 10 > b.high(2) || b.low(2) > z >> 10) continue;
            const u32 mesh = linked(meshes + u32(b.number()) * 4); if ((r32(mesh) & 0x8004) != 0x8004) continue;
            u32 record = mesh + r32(mesh + 8) + 8;
            for (u32 poly = mesh + r32(mesh + 12) + 12;;) {
                u32 flags = r16(poly + P_FLAGS); const u32 other = r16(poly + CORNER + P_FLAGS); const bool quad = flags & P_QUAD; bool two_planes = false;
                if (flags & P_FLOOR) {
                    two_planes = quad && (other & P_NORMAL2);
                    if (in_polygon(poly, x, y, quad && !two_planes)) {
                        const s32 h = plane_height(poly, record + (flags & P_NORMAL2 ? R_NORMAL2 : R_NORMAL), x, y);
                        if (h <= z && best <= h) {
                            if (r8(record + R_KIND) & 1) { w32(body + SURFACE, u32(h)); w32(WATER_RECORD, record); }
                            else { section = here; best = h; w32(FLOOR_RECORD, record); w32(FLOOR_POLY, poly); w32(body + BODY_FLAGS, r32(body + BODY_FLAGS) | 0x80000); }
                        }
                    }
                }
                if (!two_planes) { if (quad) { poly += CORNER; flags = other; } if (flags & P_RECORD) record += (flags & P_RECORD) + 8; }
                if (!(flags & P_END_STRIP)) poly += CORNER; else if (flags & P_END) break; else poly += CORNER * 3;
            }
        }
        if (best == NO_FLOOR) add_neighbours(here, body, count, true);
    }
    const s32 bottom = shl(s32(r32(section_data(section) + 0x38)), 10);
    if (best != NO_FLOOR) w32(body + FLOOR, u32(add(bottom, best)));
    if (s32(r32(body + SURFACE)) != NO_FLOOR) w32(body + SURFACE, u32(add(s32(r32(body + SURFACE)), bottom)));
    w16(body + FLOOR_SECTION, section); w32(body + RECORD, r32(FLOOR_RECORD)); w32(body + POLY, r32(FLOOR_POLY));
}
static void note_stack() { w32(SAVED_STACK, cpu->gpr[29] - 8); w32(SAVED_STACK + 4, cpu->gpr[31]); }   // see collision.cpp

static s32 surface_above(u32 body) {
    u32 section = r16(body + SECTION), count = 1; s32 best = NOTHING_ABOVE;
    w32(ABOVE_POLY, 0); w32(ABOVE_RECORD, 0); w16(SEEN, section);
    for (u32 look = 0; look < count; ++look) {
        const u32 here = r16(SEEN + look * 2); if (!loaded(s32(here))) return best;
        const u32 data = section_data(here), meshes = linked(data + 0x18), boxes = linked(data + 8); const V3 p = v3(body);
        const s32 x = s16((p.x >> 10) - r16(data + 0x30)), y = s16((p.y >> 10) - r16(data + 0x34)), z = add(sub(p.z, shl(s32(r32(data + 0x38)), 10)), 0x800);
        for (const s16 leaf : leaves_at(x, y, boxes)) {
            const Box b{boxes + u32(leaf) * 16}; if (b.low(2) > best >> 10 || z >> 10 > b.high(2)) continue;
            const u32 mesh = linked(meshes + u32(b.number()) * 4); if ((r32(mesh) & 0x8004) != 0x8004) continue;
            u32 record = mesh + r32(mesh + 8) + 8;
            for (u32 poly = mesh + r32(mesh + 12) + 12;;) {
                const u32 flags = r16(poly + P_FLAGS);
                if ((flags & P_FLOOR) && in_polygon(poly, x, y, false)) {
                    const s32 h = plane_height(poly, record + (flags & P_NORMAL2 ? R_NORMAL2 : R_NORMAL), x, y);
                    if (z <= h && h <= best && (r8(record + R_KIND) & 3)) { section = here; best = h; w32(ABOVE_RECORD, record); w32(ABOVE_POLY, poly); }
                }
                if (!(flags & P_QUAD) && (flags & P_RECORD)) record += (flags & P_RECORD) + 8;
                if (!(flags & P_END_STRIP)) poly += CORNER; else if (flags & P_END) break; else poly += CORNER * 3;
            }
        }
        if (best == NOTHING_ABOVE) add_neighbours(here, body, count, false);
    }
    return best == NOTHING_ABOVE ? best : add(best, shl(s32(r32(section_data(section) + 0x38)), 10));
}

// Texture 24 bytes: +4 floor flags (8 and 0x10 moving floor), +0x12 its speed.
static u32 texture(u32 number) { const u32 set = r32(TEXTURES), t = set ? r32(set + 4) : 0; return s32(t) < 0 ? t + r32(t + 0x18) + number * 0x18 + 0x1c : 0; }
static u32 polygon_texture(u32 poly, u32 record, u32 otherwise) {
    const u32 flags = r16(poly + P_FLAGS); u32 layer = record + (r16(poly + (flags & P_QUAD ? 3 : 2) * CORNER + 6) & P_NORMAL2 ? 0x1c : 0x14);
    const u32 end = record + (flags & P_RECORD ? (flags & P_RECORD) + 8 : 0);
    for (int i = 0; layer < end; ++i) {
        if (i == 6) return 0;
        const u32 kind = r8(layer);
        if (kind & 2) layer += 12; else if (kind & 1) { otherwise = r8(layer + 0x13); layer += 0x14; } else return 0;
    }
    return otherwise;
}
static u32 get_polygon_texture() { return polygon_texture(arg(0), arg(1), arg(2)); }
u32 floor_flags(u32 body) {
    const s32 section = h16(body + FLOOR_SECTION); const u32 poly = r32(body + POLY); if (section < 0 || !poly || !loaded(section)) return 0;
    const u32 record = r32(body + RECORD); u32 number = r8(record + R_TEXTURE) & 0x7f; if (r16(poly + P_FLAGS) & P_LAYERS) number = polygon_texture(poly, record, number);
    return number ? r16(texture(number - 1) + 4) : 0;
}

static u32 conveyor(u32 body, u32 poly, u32 record) {
    const u32 word = r32(record + 8), number = word >> 24 & 0x7f; if (!number) return 0;
    const u32 set = r32(r32(TEXTURES) + 4), t = set + r32(set + 0x18) + number * 0x18 + 4; if (!(r16(t + 4) & 0x18) || !r8(t + 0x12)) return 0;
    if ((word >> 16 & 0x80) && !(r16(poly + P_FLAGS) & P_QUAD)) record += 2;
    s32 x = shl(h16(poly + 12) - h16(poly), 10), y = shl(h16(poly + 14) - h16(poly + 2), 10), u = shl(s8(r8(record + 2)) - s8(r8(record)), 10), v = shl(s8(r8(record + 3)) - s8(r8(record + 1)), 10);
    const auto px = [&](u32 i) { return s64(h16(poly + i * CORNER)); }; const auto py = [&](u32 i) { return s64(h16(poly + i * CORNER + 2)); };
    if (s32(px(0) * (py(1) - py(2)) + px(1) * (py(2) - py(0)) + px(2) * (py(0) - py(1))) >= 0) { x = -x; y = -y; u = -u; v = -v; }
    const u32 angle = ((u32(angle_of(v, u)) & 0xfff) + (u32(angle_of(x, y)) & 0xfff)) & 0xfff;
    const auto length = [](s32 a, s32 b) { return root_of(add(mul(a >> 10, a >> 10), mul(b >> 10, b >> 10))); };
    const s32 on_map = length(x, y), on_texture = length(u, v); s32 speed = -s32(r8(t + 0x12)); if (on_texture) speed = quot(mul(speed, on_map), on_texture);
    w32(body, r32(body) + u32(mul(cosine(angle) * 4, speed) >> 4)); w32(body + 4, r32(body + 4) + u32(mul(sine(angle) * 4, speed) >> 4)); return 1;
}
static u32 move_on_conveyor_floor() { return conveyor(arg(0), arg(1), arg(2)); }

static u32 volume_flags(u32 body) {                     // the leaves' flags, else those of the nearest box around them, else the section's
    const u32 data = section_data(u32(h16(body + SECTION))); if (!data) return 0;
    const u32 boxes = linked(data + 8); const V3 p = v3(body), o = section_origin(data); const s32 at[3] = {sub(p.x >> 10, o.x), sub(p.y >> 10, o.y), add(sub(p.z >> 10, o.z), h16(body + CENTRE))};
    s16 later[33]; int depth = 0; u32 leaves = 0, around = 0; s32 n = 0;
    for (;;) {
        const Box b{boxes + u32(n) * 16}; bool in = true; for (int i = 0; i < 3; ++i) in = in && at[i] <= b.high(i) && b.low(i) <= at[i];
        if (in) {
            const s32 inside = b.inside(); if (inside > 0) { later[depth++] = s16(b.number()); n = inside; if (depth == 32) break; continue; }
            if (!inside) leaves |= r32(b.a + 12) >> 29;
        }
        if (!depth) break;
        n = later[--depth]; if (!around) around = r32(boxes + u32(n) * 16 + 12) >> 29;
    }
    return leaves ? leaves : around ? around : r32(boxes + 12) >> 29;
}

static void actor_floor(u32 entity, u32 body, bool always) {
    
    const bool here = loaded(h16(body + SECTION)), asleep = r32(entity) & 0x1000;
    if (!here || always || !asleep) {
        if (here && (always || !(s8(r8(body + GROUND)) == 1 && (r16(entity + LISTED) & 0x80)))) { if (r8(body + GROUND)) w8(body + GROUND, 1); floor_below(body); }
        else { w32(WATER_RECORD, 0); w32(body + FLOOR, r32(body + 8)); w32(FLOOR_POLY, r32(body + POLY)); w32(FLOOR_RECORD, r32(body + RECORD)); }
        if (const u32 record = r32(FLOOR_RECORD)) {
            const s32 floor = s32(r32(body + FLOOR)); const auto stays = [&] { return !(r32(entity + FLAGS2) & 2); };
            const auto head = [&] { const u32 size = r32(body + SIZE); return add(s32(r32(body + 8)), shl((radius(s32(size)) >> (size >> 1 & 1)) + h16(body + CENTRE), 10)); };
            s32 water = 0, state = 0;                   // 0 dry, 1 in water, 2 under water
            if (r8(record + R_KIND) & 2) {
                if (!r32(WATER_RECORD)) {
                    water = surface_above(body); const u32 above = r32(ABOVE_RECORD);
                    if (above) state = (r8(above + R_KIND) & 2) || head() <= water ? 2 : 1;
                } else if (water = s32(r32(body + SURFACE)); water >= head()) { state = 2; w32(ABOVE_POLY, 0); }
            }
            w8(body + WATER, u32(state));
            if (state) {
                if (r32(ABOVE_POLY) && stays()) conveyor(body, r32(ABOVE_POLY), r32(ABOVE_RECORD));
                w32(body + SURFACE, u32(std::max(water, floor)));
            } else {
                w32(body + SURFACE, u32(floor));
                if (r32(FLOOR_POLY) && r8(body + GROUND) && stays()) conveyor(body, r32(body + POLY), r32(body + RECORD));
            }
        }
    }
    if (asleep && (r32(entity) & 0x1000)) w32(body + BODY_FLAGS, r32(body + BODY_FLAGS) | 0x80000);
    if (const u32 poly = r32(body + POLY); poly && s32(r32(entity + FLAGS2)) >= 0 && sub(s32(r32(body + 8)), s32(r32(body + FLOOR))) < 0x80000) to::light_from_floor_colour(poly, body);
}

// ---- Edges and walls to hold on to
static V3 minus(const V3& a, const V3& b) { return {sub(a.x, b.x), sub(a.y, b.y), sub(a.z, b.z)}; }
static s32 square(const V3& v) { return squares(v.x, v.y, v.z); }
s32 closest_on_segment(const V3& p, const V3& a, const V3& b, V3& out) {
    const auto dot = [](const V3& u, const V3& v) { s32 n = 0; for (int i = 0; i < 3; ++i) n = add(n, mul16(shl(u[i], 8), shl(v[i], 8))); return n; };
    if (dot(minus(a, b), minus(a, p)) < 1) { out = a; w32(ALONG_EDGE, 0); return square(minus(p, a)); }
    const s32 length = root(square(minus(a, b)));
    if (dot(minus(b, a), minus(b, p)) < 1) { out = b; w32(ALONG_EDGE, u32(shl(length, 4))); return square(minus(p, b)); }
    const s32 away = length ? root(square(minus(a, p))) : 0; if (!away) return 10000;
    const V3 way = minus(b, a); const s32 both = mul(length, away) >> 2, slant = both ? mul16(dot(way, minus(p, a)), quot(0x40000000, both)) : 0;
    const u32 angle = r16(ARCCOS + u32(std::clamp((((slant >> 4) - (slant >> 31)) >> 1) + 0x800, 0, 0xfff)) * 2);
    const s32 along = quot(mul(away, cosine(angle)), length);
    for (int i = 0; i < 3; ++i) out[i] = add(mul12(way[i], along), a[i]);
    w32(ALONG_EDGE, u32(along)); return square(minus(p, out));
}

static bool reaches(s32 c, s32 r, s32 a, s32 b) { const s32 high = add(c, r), low = sub(c, r); return (sub(a, high) | sub(b, high)) < 1 && (sub(low, a) | sub(low, b)) < 1; }
static bool reaches(s32 c, s32 r, s32 a, s32 b, s32 d) { const s32 high = add(c, r), low = sub(c, r); return (sub(a, high) | sub(b, high) | sub(d, high)) < 1 && (sub(low, a) | sub(low, b) | sub(low, d)) < 1; }
template <class... P> static bool all_reach(const V3& c, s32 r, const P&... p) { for (int i = 0; i < 3; ++i) if (!reaches(c[i], r, p[i]...)) return false; return true; }

// A grip: +0 place, +0xc along the edge or out of the wall, +0x18 entity, +0x1c distance * 8, +0x20 kind (0 and 1 map edges, 2 and 3 walls, 4 an object's edge).
static u32 test_part_edges() {
    constexpr u32 MARKER = 0x700001b, marker_size = at(0x800963dc, 0x80096760);
    const u32 part = arg(0), out = arg(1), mesh = r32(part + 12); if (!mesh) return 0;
    const V3 p = v3(SEARCH_AT); u32 marker = 0; const u32 list = linked(mesh + 0x14);
    for (u32 i = 0, edge = list + 4; i < r32(list); ++i, edge += 12) {      // x y z, z of the other end, its x y
        const V3 a = to_place(r32(edge), r16(edge + 4)), b = to_place(r32(edge + 8), r16(edge + 6)); V3 at;
        if (!all_reach(p, s32(r32(SEARCH_RADIUS)), a, b)) continue;
        const s32 d = closest_on_segment(p, a, b, at); if (d >= s32(r32(SEARCH_BEST))) continue;
        put(out, {shl(at.x, 10), shl(at.y, 10), shl(at.z, 10)}); put(out + 12, minus(a, b)); w32(SEARCH_BEST, u32(d)); w8(out + 32, 4); w32(out + 24, r32(SEARCH_ENTITY));
        if (!(r32(SEARCH_FLAGS) & 4)) continue;
        if (!marker) marker = to::find_part_marker(part, MARKER);
        if (!marker) continue;
        const s32 along = s32(r32(ALONG_EDGE)); const auto between = [&](u32 from, u32 to) { return u32(mul(h16(edge + to) - h16(edge + from), along) >> 12) + r16(edge + from); };
        w16(marker + 4, between(0, 8)); w16(marker + 6, between(2, 10)); w32(marker + 8, r32(marker_size)); w16(marker + 2, between(4, 6));
    }
    return 0;
}
static s32 object_edge(u32 from, s32 best, s32 reach, u32 out, u32 flags) {
    constexpr u32 callback = at(0x80061cd8, 0x80061f88); const V3 p = v3(from);
    put(SEARCH_AT, {p.x >> 10, p.y >> 10, p.z >> 10}); w32(SEARCH_BEST, u32(best)); w32(SEARCH_RADIUS, u32(root_of(best))); w32(SEARCH_FLAGS, flags);
    for (u32 e = first(SOLIDS); e; e = next(e, SOLIDS)) {
        if (r32(e) & HIDDEN) continue;
        const u32 body = r32(e + BODY); const V3 q = v3(body); const s32 r = h16(body + (r32(body + ANGLES) ? 0 : 2) + MODEL_RADIUS); const V3 d = {sub(p.x, q.x), sub(p.y, q.y), sub(p.z, add(q.z, shl(r, 10)))};
        if (mag(d.x >> 10) > add(reach, r) || mag(d.y >> 10) > add(reach, r) || mag(d.z >> 10) > add(reach, r)) continue;
        w32(SEARCH_ENTITY, e); guest5(for_each_bone_part, e, callback, out, 0x800, 0x40);
    }
    const s32 found = s32(r32(SEARCH_BEST)); if (found == best) return best;
    w32(out + 28, u32(shl(root_of(found), 3))); return NOT_FOUND;
}
static u32 find_object_edge() { return u32(object_edge(arg(0), s32(arg(1)), s32(arg(2)), arg(3), r32(cpu->gpr[29] + 16))); }

static void edge_or_wall(u32 from, u32 reach, u32 out, u32 flags) {
    s32 best = NOT_FOUND; u32 data = 0, chosen = 0, kind = 0; V3 at{};
    w32(out + 24, 0); w32(out + 28, 9999 * 8); w8(out + 32, 0); const s32 r = s32(reach >> 3);
    if (flags & 1) {
        const V3 p = v3(from); data = section_data(section_at(p));
        if (data && r32(data + 0x1c)) {
            const V3 o = section_origin(data), c = {sub(p.x >> 10, o.x), sub(p.y >> 10, o.y), sub(p.z >> 10, o.z)};
            const auto point = [](u32 a) { return V3{h16(a), h16(a + 2), h16(a + 4)}; };
            const u32 list = linked(data + 0x1c); const s32 edges = h16(list), first_kind = h16(list + 2), walls = h16(list + 4); u32 v = list + 8; s32 n = 0;
            for (u32 pass = 0; pass < 2; ++pass)
                for (; n < (pass ? edges : first_kind); ++n, v += 12) {
                    const V3 a = point(v), b = point(v + 6); V3 near; if (!all_reach(c, r, a, b)) continue;
                    if (const s32 d = closest_on_segment(c, a, b, near); d < best) { best = d; at = near; kind = pass ^ 1; chosen = v; }
                }
            s32 w[2] = {};
            for (n = 0; walls && n < walls; ++n, v += 24) {                 // three corners, then the plane; its lowest bit is the kind
                const V3 a = point(v), b = point(v + 6), d = point(v + 12); if (!all_reach(c, r, a, b, d)) continue;
                const V3 e = minus(b, a), f = minus(d, a); const s32 far = add(closest_on_triangle({shl(c.x, 16), shl(c.y, 16), shl(c.z, 16)}, {shl(a.x, 16), shl(a.y, 16), shl(a.z, 16)}, e, f, w), 0x20);
                if (far >= best) continue;
                for (int i = 0; i < 3; ++i) at[i] = upper(add(add(add(shl(a[i], 16), mul(w[0], e[i])), mul(w[1], f[i])), 0x8000));
                best = far; kind = (r16(v + 22) & 1) + 2; chosen = v;
            }
        }
    }
    if (flags & 2) best = object_edge(from, best, r, out, flags);
    if (best == NOT_FOUND) return;
    const V3 o = section_origin(data); put(out, {shl(add(at.x, o.x), 10), shl(add(at.y, o.y), 10), shl(add(at.z, o.z), 10)});
    w32(out + 28, u32(shl(root_of(best), 3))); w8(out + 32, kind);
    if (kind < 2) put(out + 12, {h16(chosen) - h16(chosen + 6), h16(chosen + 2) - h16(chosen + 8), h16(chosen + 4) - h16(chosen + 10)});
    else put(out + 12, {h16(chosen + 18), h16(chosen + 20), h16(chosen + 22) >> 1});
}
static u32 find_nearest_edge_or_wall() { edge_or_wall(arg(0), arg(1), arg(2), arg(3)); return 0; }

// ---- Monsters' paths: number of points, then from +0xc points of 24 bytes in whole units
static u32 path_of(u32 number) { const u32 level = r32(LEVEL); return linked(level + r32(level + 0x10) + 0x14 + number * 4); }
static u32 nearest_node(u32 path, const V3& p) {
    u32 best = 0xffffffff; s32 least = -1; if (!path) return best;      // the original stopped the game here
    for (u32 i = 0; (i & 0xff) < r32(path); ++i) {
        s32 d = 0; for (int k = 0; k < 3; ++k) d = add(d, mag(sub(p[k] >> 10, s32(r32(path + 12 + (i & 0xff) * 24 + u32(k) * 4)))));
        if (least == -1 || d < least) { least = d; best = i & 0xff; }
    }
    return best;
}
static u32 rejoin_nearest_path_point() {
    constexpr u32 project = at(0x80027eb4, 0x80027fd8); const u32 monster = arg(0), from = arg(1), state = arg(2), body = r32(monster + 0x20), path = path_of(r32(body + PATH));
    V3 p; { Frame f(24); guest5(project, body, from, f.a, f.a + 12, f.a + 16, f.a + 20, monster); p = v3(f.a); }
    put(state + 0x28, p); put(state + 0x1c, p); put(state + 4, p);
    const u32 node = nearest_node(path, v3(from)), before = r32(body + NODE); w32(body + NODE, node); w32(body + LAST_NODE, before); return 0;
}

void add_paths() {
    const auto on = [](const char* name, u32 usa, u32 eu, Fn fn) { atl::add("coll", name, at(usa, eu), fn); };
    on("collect_box_leaves", 0x8005dac0, 0x8005dd70, collect_box_leaves);
    on("actor_in_portal_bounds", 0x8005e7e0, 0x8005ea90, actor_in_portal_bounds);
    on("find_floor_below", 0x8005df64, 0x8005e214, by_table<to::find_floor_below>);
    on("find_floor_below_fast_stack", 0x8005e3d8, 0x8005e688, by_table<to::find_floor_below_fast_stack>);
    on("find_surface_above", 0x8005e420, 0x8005e6d0, by_table<to::find_surface_above>);
    on("get_polygon_texture", 0x8005d2d8, 0x8005d588, get_polygon_texture);
    on("get_floor_surface_flags", 0x8005d38c, 0x8005d63c, by_table<to::get_floor_surface_flags>);
    on("move_on_conveyor_floor", 0x8005d050, 0x8005d300, move_on_conveyor_floor);
    on("get_volume_flags_at", 0x8005d43c, 0x8005d6ec, by_table<to::get_volume_flags_at>);
    on("update_actor_floor", 0x8005e924, 0x8005ebd4, by_table<to::update_actor_floor>);
    on("update_all_actor_floors", 0x8005ebf4, 0x8005eea4, by_table<to::update_all_actor_floors>);
    on("init_actor_floor", 0x8005d684, 0x8005d934, by_table<to::init_actor_floor>);
    on("clear_stale_floors", 0x80069378, 0x80069674, by_table<to::clear_stale_floors>);
    on("nearest_point_on_segment", 0x800616ec, 0x8006199c, by_table<to::nearest_point_on_segment>);
    on("test_part_edges", 0x80061cd8, 0x80061f88, test_part_edges);
    on("find_object_edge", 0x80062024, 0x800622d4, find_object_edge);
    on("find_nearest_edge_or_wall", 0x800621e0, 0x80062490, find_nearest_edge_or_wall);
    on("find_nearest_edge_or_wall_fast_stack", 0x80062838, 0x80062ae8, by_table<to::find_nearest_edge_or_wall_fast_stack>);
    on("level_get_path", 0x8004a2f4, 0x8004a4b4, by_table<to::level_get_path>);
    on("path_nearest_node", 0x80027dcc, 0x80027ef0, by_table<to::path_nearest_node>);
    on("rejoin_nearest_path_point", 0x80013a74, 0x80013a74, rejoin_nearest_path_point);
    on("point_in_polygon", 0x8005dcdc, 0x8005df8c, [] { return u32(in_polygon(arg(0), h16(arg(1)), h16(arg(1) + 2), s32(arg(2)) > 0)); });
    on("plane_height_at", 0x8005dbb4, 0x8005de64, [] { return u32(plane_height(arg(0), arg(1), h16(arg(2)), h16(arg(2) + 2))); });
}
}

// For the other files: calls.h.
namespace atl::to {
using namespace coll;
u32 find_surface_above(u32 a0) { return u32(surface_above(a0)); }
void update_actor_floor(u32 a0, u32 a1, u32 a2) { actor_floor(a0, a1, a2 != 0); }
u32 get_volume_flags_at(u32 a0) { return volume_flags(a0); }
void find_floor_below(u32 a0) { floor_below(a0); }
u32 level_get_path(u32 a0) { return path_of(a0); }
u32 path_nearest_node(u32 a0, u32 a1) { return nearest_node(a0, v3(a1)); }
u32 nearest_point_on_segment(u32 a0, u32 a1, u32 a2, u32 a3) { V3 out = v3(a3); const s32 d = closest_on_segment(v3(a0), v3(a1), v3(a2), out); put(a3, out); return u32(d); }
void init_actor_floor(u32 a0) {
    const u32 e = a0, body = r32(e + BODY); if (!body) return;
    const s32 section = h16(body + SECTION); if (!loaded(section)) return;
    if (!(r16(e + LISTED) & 4)) {
        if (const u32 volume = volume_flags(body)) {
            if (volume == 2) w8(body + WATER, 2); else if (volume == 4) w8(body + WATER, 0);
            else { actor_floor(e, body, true); w32(body + RECORD, 0); w32(body + POLY, 0); }
        }
        to::update_actor_light(e, body, 1);
    }
    if (r8(section_zone(u32(section)) + 15) & 2) {
        if (!(r16(e + LISTED) & 4)) {
            w16(e + LISTED, r16(e + LISTED) | 4); w32(e, r32(e) | 0x1000); w32(e + FLAGS2, r32(e + FLAGS2) & 0x7fffffff);
            to::entity_lists_relink(e); w16(body + 0x80, 0);
        }
        w32(body + BODY_FLAGS, r32(body + BODY_FLAGS) & ~0x80000u);
    }
    w32(e, r32(e) & ~0x800u); }
void find_floor_below_fast_stack(u32 a0) { note_stack(); floor_below(a0); }
u32 get_floor_surface_flags(u32 a0) { return floor_flags(a0); }
void find_nearest_edge_or_wall_fast_stack(u32 a0, u32 a1, u32 a2, u32 a3) { note_stack(); edge_or_wall(a0, a1, a2, a3); }
u32 clear_stale_floors(u32 a0) {                       // links into level data that has moved
    constexpr u32 which = at(0x80096418, 0x8009679c); const bool check = a0 != 0;
    for (u32 i = 0; i < 2; ++i) {
        const u32 list = r8(which + i);
        for (u32 e = first(list); e; e = next(e, list)) {
            const u32 body = r32(e + BODY); if (!body) continue;
            const s32 a = h16(body + SECTION), b = h16(body + FLOOR_SECTION); const bool known = check && r32(LEVEL);
            if (known && a >= 0 && b >= 0 && loaded(a) && loaded(b)) continue;
            if (check && !(known && (a < 0 || b < 0)) && (r32(e) & 0x1000) && (r8(section_zone(u32(a)) + 15) & 2)) w32(e, r32(e) | 0x800);
            w32(body + POLY, 0); w32(body + RECORD, 0); w16(body + FLOOR_SECTION, 0xffff); w32(body + BODY_FLAGS, r32(body + BODY_FLAGS) & ~0x80000u);
        }
    }
    return 0;
}
u32 update_all_actor_floors() {
    if (!r32(TEXTURES) || s32(r32(r32(TEXTURES) + 4)) >= 0) return 0;
    for (u32 e = first(ACTIVE); e; e = next(e, ACTIVE)) {
        if (r32(e) & HIDDEN) continue;
        const u32 body = r32(e + BODY); actor_floor(e, body, !(r32(body + BODY_FLAGS) & 0x80000));
        if (loaded(h16(body + SECTION))) to::update_actor_light(e, body, 0);
        if (r16(body + 0x80)) to::tilt_shadow_to_floor(body, body + 0x3c);
    }
    return 0;
}
}
