// Collision: shapes, rays against the map and objects, spheres against the map and objects, and who hits whom.
#include "collision.h"
#include "calls.h"
#include <algorithm>

namespace atl::coll {
// ---- Helpers of other parts, kept here so that these functions need no game code
s32 root(s32 v) {
    const u32 bits = u32(v < 0 ? ~v : v); if (!bits) return 0;
    const u32 zeros = u32(__builtin_clz(bits)) & ~1u;
    const s32 i = zeros >= 24 ? shl(v, int(zeros - 24)) : v >> (24 - zeros);
    return s32(u32(shl(h16(ROOTS + u32(i - 64) * 2), int(31 - zeros) >> 1)) >> 12);
}
s32 root12(s32 v) {
    const u32 bits = u32(v < 0 ? ~v : v); if (!bits) return 0;
    const u32 zeros = u32(__builtin_clz(bits)) & ~1u; const int up = s32(19 - zeros) >> 1;
    const s32 r = h16(ROOTS + u32(zeros >= 24 ? shl(v, int(zeros - 24)) : v >> (24 - zeros)) * 2 - 128);
    return up < 0 ? s32(u32(r) >> -up) : shl(r, up);
}
s32 angle_of(s32 x, s32 y) {
    if (!x && !y) return 0;
    s32 turn = 0, small = y, large = x; bool minus = false; const s32 nx = s32(0u - u32(x)), ny = s32(0u - u32(y));
    if (x < 0) {
        if (y < 0) { if (ny < nx) { turn = -0x400; small = ny; large = nx; minus = true; } else { turn = -0x800; small = nx; large = ny; } }
        else if (y < nx) { turn = -0x400; large = nx; }
        else { small = x; large = ny; minus = true; }
    } else if (y < 0) {
        if (x < ny) { turn = 0x800; small = nx; large = y; minus = true; } else { turn = 0x400; small = ny; }
    } else if (y < x) { turn = 0x400; minus = true; }
    else { small = x; large = y; }
    const s32 n = shl(small, 9), q = !large ? 0 : n < 0 ? s32(0u - u32(quot(mag(n), large))) : quot(n, large), a = h16(ARCTAN + u32(q) * 2);
    return minus ? turn - a : turn + a;
}
static M3 matrix_now() {
    const u32* c = cpu->gte_ctrl;
    return {{{s16(c[0]), s16(c[0] >> 16), s16(c[1])}, {s16(c[1] >> 16), s16(c[2]), s16(c[2] >> 16)}, {s16(c[3]), s16(c[3] >> 16), s16(c[4])}}};
}
V3 to_place(u32 xy, u32 z) {
    const M3 m = matrix_now(); const s32 v[3] = {s16(xy), s16(xy >> 16), s16(z)}; V3 r;
    for (int i = 0; i < 3; ++i) r[i] = s32(s64(s32(cpu->gte_ctrl[5 + i])) + ((s64(m.m[i][0]) * v[0] + s64(m.m[i][1]) * v[1] + s64(m.m[i][2]) * v[2]) >> 12));
    return r;
}
static V3 turn_back(const M3& m, const V3& v) {         // by the transposed matrix, long numbers in two halves
    s32 hi[3], lo[3]; V3 r;
    for (int i = 0; i < 3; ++i) { const s32 a = mag(v[i]); hi[i] = s16(v[i] < 0 ? -(a >> 15) : a >> 15); lo[i] = v[i] < 0 ? -(a & 0x7fff) : a & 0x7fff; }
    for (int i = 0; i < 3; ++i) {
        s64 h = 0, l = 0; for (int k = 0; k < 3; ++k) { h += s64(m.m[k][i]) * hi[k]; l += s64(m.m[k][i]) * lo[k]; }
        r[i] = add(shl(s32(h), 3), s32(l >> 12));
    }
    return r;
}
u32 guest5(u32 fn, u32 a, u32 b, u32 c, u32 d, u32 e, u32 f, u32 g) {
    const u32 more = cpu->gpr[29] - 0x20 + 0x10;        // guest() lowers the stack by 0x20
    w32(more, e); w32(more + 4, f); w32(more + 8, g); return guest(fn, a, b, c, d);
}
u32 section_record(u32 section) { const u32 level = r32(LEVEL); return level ? level + section * 0x1c + 0x2c : 0; }
u32 section_data(u32 section) { const u32 record = section_record(section); return record ? r32(record) : 0; }
u32 section_zone(u32 section) { const u32 level = r32(LEVEL); return level ? linked(level + 8) + r16(level + section * 0x1c + 0x38) * 0x20u : 0; }
u32 section_at(const V3& p) {                           // walks a tree of planes (stored x z y) down to a number below 1
    const V3 at = {p.x >> 10, p.z >> 10, p.y >> 10}; const u32 level = r32(LEVEL), planes = level + 4 + r32(level + 4); s32 n = 0;
    do {
        const u32 plane = planes + u32(n) * 0x14; u32 side = r32(plane + 12);
        for (int i = 0; i < 3; ++i) side += u32(s64(at[i]) * s32(r32(plane + u32(i) * 4)) >> 18);
        n = h16(plane + (s32(side) < 0 ? 0x12 : 0x10));
    } while (n > 0);
    return u32(-n);
}
bool script_is(u32 animation, u32 kind) { return (animation & 0xff000000) == 0x4000000 && r8(SCRIPT_CLASSES + (animation & 0xffffff)) == kind; }

// ---- Points and triangles
// Counts how often the outline crosses the line from 0 along the first number: odd means inside.
static u32 crossings(const s32 a[3], const s32 b[3]) {
    u32 n = 0;
    for (int i = 0; i < 3; ++i) {
        const int j = i == 2 ? 0 : i + 1;
        if ((b[i] < 0) == (b[j] < 0)) continue;
        if ((a[i] < 0) == (a[j] < 0)) n += a[i] >= 0;
        else n += sub(shl(a[i], 10), quot(shl(mul(b[i], sub(a[j], a[i])), 10), sub(b[j], b[i]))) > 0;
    }
    return n;
}
static bool around(const s32 v[3]) { return std::min({v[0], v[1], v[2]}) < 1 && std::max({v[0], v[1], v[2]}) >= 0; }

static V3 corner(u32 a) { return {h16(a), h16(a + 2), h16(a + 4)}; }
static bool in_triangle(const V3& a, const V3& b, const V3& c, const V3& p, const V3& normal) {   // along the main axis of the normal
    const s32 x = mag(normal.x), y = mag(normal.y), z = mag(normal.z);
    const int first = y < x && z < x ? 1 : 0, second = first || z < y ? 2 : 1;
    const s32 s[3] = {sub(a[first], p[first]), sub(b[first], p[first]), sub(c[first], p[first])}, t[3] = {sub(a[second], p[second]), sub(b[second], p[second]), sub(c[second], p[second])};
    return crossings(s, t) & 1;
}
static u32 point_in_triangle() { const u32 t = arg(0); return in_triangle(corner(t), corner(t + 12), corner(t + 24), v3(arg(1)), v3(arg(1) + 12)); }

bool in_polygon(u32 poly, s32 x, s32 y, bool quad) {
    u32 one = r32(poly); const u32 two = r32(poly + CORNER), three = r32(poly + CORNER * 2);
    for (;; quad = false) {
        const s32 b[3] = {upper(s32(one)) - y, upper(s32(two)) - y, upper(s32(three)) - y}, a[3] = {s16(one) - x, s16(two) - x, s16(three) - x};
        if (around(b) && around(a) && (crossings(a, b) & 1)) return true;
        if (!quad) return false;
        one = r32(poly + CORNER * 3);
    }
}

s32 plane_height(u32 poly, u32 normal, s32 x, s32 y) {
    const s32 up = h16(normal + 6) >> 2, over = up ? quot(0x40000000, up) : 0;
    const s32 a = up ? mul16(h16(normal), over) : 0, b = up ? mul16(h16(normal + 2), over) : 0;
    return add(add(mul16(shl(h16(poly) - x, 16), a), mul16(shl(h16(poly + 2) - y, 16), b)), shl(h16(poly + 4), 16)) >> 6;
}

// The point of a triangle (corner, edges e and f) nearest to a point, as weights of e and f in 16.16. Corner and point are 16.16, edges whole.
constexpr s32 ONE = 0x10000, FLAT = 0x1f40000;
s32 closest_on_triangle(const V3& from, const V3& base, const V3& e, const V3& f, s32 weights[2]) {
    u32* c = cpu->gte_ctrl; const auto pair = [](s32 a, s32 b) { return (u32(a) & 0xffff) | u32(b) << 16; };
    c[8] = pair(e.x, e.y); c[9] = pair(e.z, f.x); c[10] = pair(f.y, f.z);
    const auto dot = [](const V3& p, const V3& q) { return s32(u32(s16(p.x) * s16(q.x)) + u32(s16(p.y) * s16(q.y)) + u32(s16(p.z) * s16(q.z))); };
    const V3 d = {upper(sub(base.x, from.x)), upper(sub(base.y, from.y)), upper(sub(base.z, from.z))};
    const s32 ee = dot(e, e), ef = dot(e, f), ff = dot(f, f), area = sub(mul16(ee, ff), mul16(ef, ef));
    if (!area) return FLAT;
    const s32 de = dot(e, d), df = dot(f, d), dd = dot(d, d);
    c[8] = pair(d.x, d.y); c[9] = u32(d.z);
    const s32 over = area >> 2 ? quot(0x40000000, area >> 2) : 0;
    const auto part = [&](s32 v) { const s32 r = mul16(mag(over), mag(v)); return (v < 0) == (over < 0) ? r : s32(0u - u32(r)); };
    const auto share = [](s32 v, s32 of) { of >>= 2; return of ? mul16(v, quot(0x40000000, of)) : 0; };
    const auto minus = [](s32 v) { return s32(0u - u32(v)); };
    const auto clamp = [](s32 v) { return v < 0 ? 0 : v > ONE ? ONE : v; };
    s32 s = part(sub(mul16(ef, df), mul16(ff, de))), t = part(sub(mul16(ef, de), mul16(ee, df)));
    const auto on_e = [&] { t = 0; s = clamp(minus(share(de, ee))); };
    const auto on_f = [&] { s = 0; t = clamp(minus(share(df, ff))); };
    const s32 third = add(sub(ee, shl(ef, 1)), ff), far_f = add(sub(ef, ff), de);
    const auto on_third = [&] { s = clamp(share(sub(df, far_f), third)); t = ONE - s; };
    if (add(s, t) <= ONE) {
        if (s < 0 && t < 0) {
            s = t = 0;
            if (de < 0) s = std::min(minus(share(de, ee)), ONE); else if (df < 0) t = std::min(minus(share(df, ff)), ONE);
        } else if (s < 0) on_f(); else if (t < 0) on_e();
    } else if (s < 0) {
        if (sub(far_f, df) < 0) on_third(); else if (add(ff, df) > 0) on_f(); else { s = 0; t = ONE; }
    } else if (t < 0) {
        const s32 v = sub(add(sub(ee, ef), de), df);
        if (v >= 1) { t = clamp(share(v, third)); s = ONE - t; } else if (add(ee, de) > 0) on_e(); else { s = ONE; t = 0; }
    } else on_third();
    weights[0] = s; weights[1] = t;
    const s32 a = add(add(mul16(ee, s), mul16(ef, t)), shl(de, 1)), b = add(add(mul16(ef, s), mul16(ff, t)), shl(df, 1));
    return mag(add(add(mul16(s, a), mul16(t, b)), dd));
}
static u32 closest_point_triangle() {
    const u32 t = arg(1), out = arg(2); s32 w[2] = {s32(r32(out)), s32(r32(out + 4))};     // a flat triangle leaves them as they are
    const s32 d = closest_on_triangle(v3(arg(0)), v3(t), v3(t + 12), v3(t + 24), w);
    w32(out, u32(w[0])); w32(out + 4, u32(w[1])); return u32(d);
}

// ---- Rays. The ray stays in the GTE's control registers as the original left it: direction 0-2, start 16-18, their upper halves 8-10.
static void set_ray(const V3& o, const V3& d) {
    u32* c = cpu->gte_ctrl; const auto up = [](s32 v) { return u32(v) & 0xffff0000; }; const auto down = [](s32 v) { return u32(v) >> 16; };
    c[8] = down(d.x) | up(d.y); c[9] = down(d.z) | up(o.x); c[10] = down(o.y) | up(o.z);
    for (int i = 0; i < 3; ++i) { c[i] = u32(d[i]); c[16 + i] = u32(o[i]); }
}
// Results: 0 = the way is free, else where on the ray the hit is, 0x10000 = at its end. Of several hits the farthest counts.
template <class Corner> static s32 ray_triangle(Corner corner_of, u32 normal, s32 best, bool quad) {
    const u32* c = cpu->gte_ctrl; const V3 n = {h16(normal), h16(normal + 2), h16(normal + 6)};
    const s32 speed = s32(u32(s16(c[8]) * n.x) + u32(s16(c[8] >> 16) * n.y) + u32(s16(c[9]) * n.z));
    if (!speed) return best;
    const s32 start = s32(u32(s16(c[9] >> 16) * n.x) + u32(s16(c[10]) * n.y) + u32(s16(c[10] >> 16) * n.z));
    const s32 when = s32(0u - u32(mul16(add(shl(start, 2), s32(r32(normal + 4) << 16)), quot(0x40000000, speed))));
    if (when <= best || when > ONE) return best;
    V3 p; for (int i = 0; i < 3; ++i) p[i] = upper(add(s32(c[16 + i]), mul16(when, s32(c[i]))));
    const V3 one = corner_of(1), two = corner_of(2);
    return in_triangle(corner_of(0), one, two, p, n) || (quad && in_triangle(one, two, corner_of(3), p, n)) ? when : best;
}
static s32 ray_triangle_at(u32 poly, u32 normal, s32 best, bool quad) { return ray_triangle([&](int i) { return corner(poly + u32(i) * CORNER); }, normal, best, quad); }
static u32 ray_hit_triangle() { return u32(ray_triangle_at(arg(0), arg(1), s32(arg(2)), s32(arg(3)) > 0)); }

static s32 ray_strips(u32 poly, u32 record, s32 best, u32 kinds) {
    for (;;) {
        u32 flags = r16(poly + P_FLAGS); const u32 other = r16(poly + CORNER + P_FLAGS); const bool quad = flags & P_QUAD, two_planes = quad && (other & P_NORMAL2);
        const bool wanted = r8(record + R_KIND) & kinds;
        if (wanted) best = std::max(best, ray_triangle_at(poly, record + (flags & P_NORMAL2 ? R_NORMAL2 : R_NORMAL), best, quad && !two_planes));
        if (!(wanted && two_planes)) {                  // else the second half comes as a triangle of its own
            if (quad) { poly += CORNER; flags = other; }
            if (flags & P_RECORD) record += (flags & P_RECORD) + 8;
        }
        if (!(flags & P_END_STRIP)) { poly += CORNER; continue; }
        if (flags & P_END) return best;
        poly += CORNER * 3;
    }
}
static u32 ray_hit_strips() { return u32(ray_strips(arg(0), arg(1), s32(arg(2)), arg(3) & 0xff)); }

static s32 whole(s32 v) { return s16(upper(v < 0 ? add(v, 0xffff) : v)); }
static s32 ray_section(const V3& from, const V3& way, u32 section, u32 kinds) {
    const u32 data = section_data(section); if (!data) return 0;
    const V3 origin = section_origin(data); V3 o; s32 low[3], high[3];
    for (int i = 0; i < 3; ++i) {
        o[i] = shl(sub(from[i], shl(origin[i], 10)), 6); const s32 end = add(o[i], way[i]);
        low[i] = whole(std::min(o[i], end)); high[i] = whole(std::max(o[i], end));
    }
    set_ray(o, way);
    const u32 meshes = linked(data + 0x18); s32 best = 0;
    walk_boxes(linked(data + 8), 32, [&](Box b) { for (int i = 0; i < 3; ++i) if (b.high(i) < low[i] || high[i] < b.low(i)) return false; return true; },
        [&](Box b, s32) { const u32 mesh = linked(meshes + u32(b.number()) * 4); if (r32(mesh) & 4) best = ray_strips(mesh + r32(mesh + 12) + 12, mesh + r32(mesh + 8) + 8, best, kinds); return true; });
    return best;
}
static u32 ray_hit_map_section() { return u32(ray_section(v3(arg(0)), v3(arg(1)), arg(2), arg(3) & 0xff)); }

// Doorway, 64 bytes: +0 section behind it, +2 state (-1 ends the list, -2 closed), +8 four corners, +0x38 plane.
static s32 ray_doorways(u32 section, s32 best) {
    const u32 record = section_record(section); if (!record) return best;
    for (u32 door = linked(record + 8); h16(door + 2) != -1; door += 0x40) {
        if (h16(door + 2) != -2) continue;
        const u32 data = r32(record);
        const auto corner_of = [&](int i) {
            const u32 c = door + 8 + r8(DOOR_CORNERS + u32(i)) * CORNER; V3 v;
            for (u32 k = 0; k < 3; ++k) v[int(k)] = s16(r16(c + k * 4) - r16(data + 0x30 + k * 4));
            return v;
        };
        best = std::max(best, ray_triangle(corner_of, door + 0x38, best, true));
    }
    return best;
}
static u32 ray_hit_section_doorways() { return u32(ray_doorways(arg(0), s32(arg(1)))); }

struct RayBox { s32 low_high[6], best; V3 from, to; };  // whole units; the original's layout
static void ray_bounds(RayBox& b, const V3& from, const V3& way) {
    b.from = from;
    for (int i = 0; i < 3; ++i) { b.to[i] = add(from[i], way[i] >> 6); b.low_high[i * 2] = std::min(from[i], b.to[i]) >> 10; b.low_high[i * 2 + 1] = std::max(from[i], b.to[i]) >> 10; }
}
static u32 ray_make_bounds() {
    RayBox b; copy_out(&b, arg(0), sizeof b); ray_bounds(b, v3(arg(1)), v3(arg(2)));
    copy_in(arg(0), b.low_high, 24); put(arg(0) + 0x1c, b.from); put(arg(0) + 0x28, b.to); return 0;
}
// Part record of a model: +0xc mesh, +0x20 middle, +0x26 radius.
static void ray_bone(u32 part, RayBox& b) {
    const u32 mesh = r32(part + 12); if (!mesh || !(r32(mesh) & 0x40000)) return;
    const s32 r = h16(part + 0x26); const V3 c = to_place(r32(part + 0x20), r32(part + 0x24));
    for (int i = 0; i < 3; ++i) if (sub(c[i], r) > b.low_high[i * 2 + 1] || b.low_high[i * 2] > add(c[i], r)) return;
    const M3 m = matrix_now(); u32 keep[5]; std::copy_n(cpu->gte_ctrl, 5, keep);
    V3 o, end, way; for (int i = 0; i < 3; ++i) { const s32 place = shl(s32(cpu->gte_ctrl[5 + i]), 10); o[i] = sub(b.from[i], place); end[i] = sub(b.to[i], place); }
    o = turn_back(m, o); end = turn_back(m, end);
    for (int i = 0; i < 3; ++i) { way[i] = shl(sub(end[i], o[i]), 6); o[i] = shl(o[i], 6); }
    set_ray(o, way);
    if (const u32 own = r32(mesh + 0x18)) { const u32 v = mesh + 0x18 + own; b.best = ray_strips(v, v - 4 + r32(v - 4), b.best, 8); }
    else b.best = ray_strips(mesh + 12 + r32(mesh + 12), mesh + 8 + r32(mesh + 8), b.best, 8);
    std::copy_n(keep, 5, cpu->gte_ctrl);
}
static u32 ray_hit_bone() { RayBox b; copy_out(&b, arg(1), sizeof b); const s32 was = b.best; ray_bone(arg(0), b); if (b.best != was) w32(arg(1) + 0x18, u32(b.best)); return 0; }
constexpr u32 ray_hit_bone_callback = at(0x800564b0, 0x800566a8), sphere_vs_bone_callback = at(0x8005889c, 0x80058a94);

static u32 model_choice(u32 body) { return r32(body + ANGLES) ? 0 : 2; }   // an upright model has a smaller radius
static s32 ray_objects(const V3& from, const V3& way, s32 best) {
    RayBox b; ray_bounds(b, from, way); b.best = best; Frame box(sizeof b); copy_in(box.a, &b, sizeof b);
    for (u32 e = first(SOLIDS); e; e = next(e, SOLIDS)) {
        const u32 body = r32(e + BODY); if ((r32(e) & (0x8000000 | HIDDEN)) || !body) continue;
        const u32 choice = body + model_choice(body); const s32 r = h16(choice + MODEL_RADIUS); V3 c = v3(body); bool near = true;
        for (int i = 0; i < 3; ++i) { c[i] >>= 10; if (i == 2) c[i] += h16(choice + MODEL_CENTRE); near &= c[i] - r <= b.low_high[i * 2 + 1] && b.low_high[i * 2] <= c[i] + r; }
        if (near) guest5(for_each_bone_part, e, ray_hit_bone_callback, box.a, 0x40000, 0);
    }
    return s32(r32(box.a + 0x18));
}
static u32 ray_hit_objects() { return u32(ray_objects(v3(arg(0)), v3(arg(1)), s32(arg(2)))); }

s32 line_of_sight(const V3& from, const V3& to, V3* hit) {
    V3 way; for (int i = 0; i < 3; ++i) way[i] = shl(sub(to[i], from[i]), 6);
    s32 best = 0; u32 before = 0xffffffff;
    for (int i = 0; i < 2; ++i) {                       // the section of the start, then of the end
        const u32 section = section_at(i ? to : from); if (section == before) break;
        const s32 d = ray_objects(from, way, ray_doorways(section, ray_section(from, way, section, 12)));
        if (best < d && hit) for (int k = 0; k < 3; ++k) (*hit)[k] = add(from[k], mul16(way[k], d) >> 6);
        best = std::max(best, d); before = section;
    }
    return best;
}

// ---- Spheres
struct Sphere {                                         // the original's layout
    V3 at, speed, corner[3], away; u32 poly, record; s32 size; u32 flags, limit; s8 ground; u8 hit, state, spare;
    s32 r() const { return radius(size); }
    int flat() const { return size & 1; }
    int tall() const { return size >> 1 & 1; }
};
static_assert(sizeof(Sphere) == 0x60);
static Sphere sphere(u32 a) { Sphere s; copy_out(&s, a, sizeof s); return s; }
static void put(u32 a, const Sphere& s) { copy_in(a, &s, sizeof s); }

// Distance and direction from the nearest point. The original has two copies that differ for a length of zero.
static u32 sphere_distance(Sphere& s, const V3& base, const V3& e, const V3& f, bool at_least_one) {
    s32 w[2] = {}; const u32 d = u32(closest_on_triangle(s.away, base, e, f, w));
    if (d >= s.limit) return s.limit + 0x10000;
    V3 v; s32 length = 0, over = 0;
    for (int i = 0; i < 3; ++i) { v[i] = add(add(mul(w[0], e[i]), mul(w[1], f[i])), base[i]); length = add(length, s32(s64(mag(v[i])) * mag(v[i]) >> 16)); }
    if (length > 0) { s32 r = shl(root12(length >> 4), 2); if (at_least_one && r < 1) r = 1; if (r) over = quot(0x40000000, r); }
    for (int i = 0; i < 3; ++i) { const s32 a = mul16(mag(over), mag(v[i])); s.away[i] = !v[i] || !over ? 0 : (v[i] < 0) == (over < 0) ? a : s32(0u - u32(a)); }
    return d;
}
static u32 sphere_distance_map(Sphere& s) {
    V3 base, e, f;
    for (int i = 0; i < 3; ++i) {
        const int up = i == 2 ? s.tall() : s.flat();
        e[i] = sub(s.corner[1][i], s.corner[0][i]) >> (16 - up); f[i] = sub(s.corner[2][i], s.corner[0][i]) >> (16 - up);
        base[i] = shl(sub(s.corner[0][i], s.away[i]), up);
    }
    s.away = {}; return sphere_distance(s, base, e, f, false);
}
static u32 sphere_triangle_distance() { Sphere s = sphere(arg(0)); const u32 d = sphere_distance_map(s); put(arg(0), s); return d; }
static u32 sphere_triangle_distance_local() { Sphere s = sphere(arg(0)); const u32 t = arg(1), d = sphere_distance(s, v3(t), v3(t + 12), v3(t + 24), true); put(arg(0), s); return d; }

static s32 push_out(const Sphere& s, u32 d) {           // how deep, at most half the radius
    const s32 deep = sub(shl(s.r(), 16), shl(root12(shl(s32(d), 12)), 4)); return deep < 0 ? 0 : std::min(deep, shl(s.r(), 15));
}
static void resolve_map(u32 record, u32 poly, Sphere& s, u32 d) {
    s.hit = 1; bool low = false;
    if ((r8(record + R_KIND) & 0x10) && s.speed.z >= -0x400)
        low = s.at.z < add(std::max({s.corner[0].z, s.corner[1].z, s.corner[2].z}) >> 6, shl(s.size >> 16, 10));
    if (low) s.ground = 2;
    else {
        const u32 flags = r16(poly + P_FLAGS);
        if (flags & P_STAND) {
            const s32 x = s16(s.at.x >> 10), y = s16(s.at.y >> 10); const bool over = s.speed.z <= 0x800 && in_polygon(poly, x, y, false);
            if (over) {
                s.ground = 1;
                if (!(s.flags & 0x4000)) {
                    s.poly = poly; s.record = record;
                    s.speed.z = 0; s.at.z = add(plane_height(poly, record + (flags & P_NORMAL2 ? R_NORMAL2 : R_NORMAL), x, y), (shl(s.r(), 10) >> s.tall()) + 0x66);
                    return;
                }
            } else if (!(s.flags & 0x40000000)) return;
        }
        if (s.ground) s.ground = 2;
    }
    const s32 deep = push_out(s, d), x = mul16(s.away.x, deep) >> 6, y = mul16(s.away.y, deep) >> 6; s32 z = mul16(s.away.z, deep) >> 6;
    s.at.x = sub(s.at.x, x); s.at.y = sub(s.at.y, y);
    if (low) z = -mag(z) / 2; else { s.speed.x = sub(s.speed.x, x); s.speed.y = sub(s.speed.y, y); }
    s.at.z = sub(s.at.z, z); s.speed.z = sub(s.speed.z, z);
}
static u32 sphere_resolve_triangle() { Sphere s = sphere(arg(2)); resolve_map(arg(0), arg(1), s, arg(3)); put(arg(2), s); return 0; }

static bool reaches(s32 c, s32 r, s32 a, s32 b, s32 d) {   // all three on one side: too far
    const s32 high = add(c, r), low = sub(c, r); return (sub(a, high) | sub(b, high) | sub(d, high)) < 1 && (sub(low, a) | sub(low, b) | sub(low, d)) < 1;
}
static void sphere_strips(u32 mesh, Sphere& s) {
    if (!(r32(mesh) & 4)) return;
    u32 record = mesh + r32(mesh + 8) + 8, poly = mesh + r32(mesh + 12) + 12; const s32 r = shl(s.r(), 16); const u32 kinds = s.flags & 12;
    for (;;) {
        const u32 flags = r16(poly + P_FLAGS); V3 c; bool near = true;
        for (int i = 0; i < 3 && near; ++i) { c[i] = shl(s.at[i], 6); near = reaches(c[i], r, shl(h16(poly + u32(i) * 2), 16), shl(h16(poly + 12 + u32(i) * 2), 16), shl(h16(poly + 24 + u32(i) * 2), 16)); }
        if (near && (r8(record + R_KIND) & kinds)) {
            s.away = c; for (u32 k = 0; k < 3; ++k) for (u32 i = 0; i < 3; ++i) s.corner[k][int(i)] = shl(h16(poly + k * CORNER + i * 2), 16);
            if (const u32 d = sphere_distance_map(s); d < s.limit) resolve_map(record, poly, s, d);
        }
        if (!(flags & P_QUAD) && (flags & P_RECORD)) record += (flags & P_RECORD) + 8;
        if (!(flags & P_END_STRIP)) { poly += CORNER; continue; }
        if (flags & P_END) return;
        poly += CORNER * 3;
    }
}
static u32 sphere_vs_map_strips() { Sphere s = sphere(arg(1)); sphere_strips(arg(0), s); put(arg(1), s); return 0; }

// Contact of something thrown (flags 0x2000) with the map: it is spent. With flag 1 only if the way of the next three frames is blocked: 0 = it is not.
static u32 ledge_guard(u32 body, u32 flags) {
    const auto stop = [&] { if (h16(body + DAMAGE) > 0) w16(body + DAMAGE, 0xfffe); };
    if (!(flags & 1)) { stop(); return 1; }
    const V3 p = v3(body), v = v3(body + SPEED), to = {add(p.x, mul(v.x, 3)), add(p.y, mul(v.y, 3)), add(p.z, mul(v.z, 3))};
    if (!line_of_sight(p, to, nullptr)) return 0;
    stop(); put(body, v3(body + BEFORE)); return 2;
}
static u32 ledge_guard_check() { return ledge_guard(arg(0), arg(1)); }

static Sphere sphere_of(u32 body, u32 flags) {
    Sphere s{}; s.at = v3(body); s.speed = v3(body + SPEED); s.size = s32(r32(body + SIZE)); s.flags = flags; s.limit = u32(s.r() * s.r()); return s;
}
void sphere_vs_section(u32 body, u32 flags) {
    const u32 data = section_data(u32(h16(body + SECTION))); if (!data) return;
    const V3 origin = section_origin(data); Sphere s = sphere_of(body, flags); s.ground = s8(r8(body + GROUND));
    const s32 lift = shl(s.size >> 16, 10); s32 low[3], high[3];
    for (int i = 0; i < 3; ++i) { s.at[i] = sub(s.at[i], shl(origin[i], 10)); if (i == 2) s.at.z = add(s.at.z, lift); low[i] = s16((s.at[i] >> 10) - s.r()); high[i] = s16((s.at[i] >> 10) + s.r()); }
    const u32 meshes = linked(data + 0x18);
    walk_boxes(linked(data + 8), 64, [&](Box b) { for (int i = 0; i < 3; ++i) if (low[i] > b.high(i) || b.low(i) > high[i]) return false; return true; },
        [&](Box b, s32) { sphere_strips(linked(meshes + u32(b.number()) * 4), s); return true; });
    const u32 verdict = s.hit && (flags & 0x2000) ? ledge_guard(body, flags) : 1; if (!verdict) return;
    if (s.poly) { w32(body + POLY, s.poly); w32(body + RECORD, s.record); w16(body + FLOOR_SECTION, r16(body + SECTION)); }
    w8(body + GROUND, u32(s.ground)); w32(body + BODY_FLAGS, (r32(body + BODY_FLAGS) & 0xfffcffff) | (s.state & 1) << 16 | (s.hit & 1) << 17);
    if (verdict != 1) return;
    for (int i = 0; i < 3; ++i) w32(PUSH_TOTAL + u32(i) * 4, r32(PUSH_TOTAL + u32(i) * 4) + u32(sub(s.speed[i], s32(r32(body + SPEED + u32(i) * 4)))));
    for (int i = 0; i < 3; ++i) s.at[i] = add(s.at[i], shl(origin[i], 10));
    s.at.z = sub(s.at.z, lift); put(body, s.at); put(body + SPEED, s.speed);
}
static u32 push_total_clear() { for (u32 i = 0; i < 12; i += 4) w32(PUSH_TOTAL + i, 0); return 0; }

// The original moved its stack to the fast memory here and kept the old place in two variables.
static void note_stack(u32 room) { w32(SAVED_STACK, cpu->gpr[29] - room); w32(SAVED_STACK + 4, cpu->gpr[31]); }
static void object_map(u32 entity) { const u32 f = r32(entity + FLAGS2); sphere_vs_section(r32(entity + BODY), ((f & 0x6011) | 12) & ~(f & 4)); }

// A model's triangle in whole units, already in its place.
static s32 slope(const V3 t[3], bool front) {
    const V3 a = {sub(t[1].x, t[0].x), sub(t[1].y, t[0].y), sub(t[1].z, t[0].z)}, b = {sub(t[2].x, t[0].x), sub(t[2].y, t[0].y), sub(t[2].z, t[0].z)};
    const s32 x = sub(mul(a.y, b.z), mul(a.z, b.y)), y = sub(mul(a.z, b.x), mul(a.x, b.z)), z = sub(mul(a.x, b.y), mul(a.y, b.x));
    const s32 length = root(add(add(mul16(x, x), mul16(y, y)), mul16(z, z))); s32 up = shl(z, 4);
    if (length) up = quot(up, length);
    return front ? s32(0u - u32(up)) : up;
}
static bool over_triangle(const V3 t[3], const V3& p) {
    s32 a[3], b[3]; for (int i = 0; i < 3; ++i) { a[i] = sub(t[i].x, p.x >> 10); b[i] = sub(t[i].y, p.y >> 10); }
    return around(b) && around(a) && (crossings(a, b) & 1);
}
static void corners_at(u32 a, V3 t[3]) { for (u32 i = 0; i < 3; ++i) t[i] = v3(a + i * 16); }
static u32 triangle_slope() { V3 t[3]; corners_at(arg(0), t); return u32(slope(t, s32(arg(1)) >= 0)); }
static u32 point_over_triangle() { V3 t[3]; corners_at(arg(0), t); return over_triangle(t, v3(arg(1))); }

static void resolve_object(const V3 t[3], Sphere& s, u32 d, bool front) {
    if (slope(t, front) > 0xccc) {
        if (s.speed.z > 0x800 || !over_triangle(t, s.at)) return;
        s.ground = 1;
        if (!(s.flags & 0x4000)) { s.speed.z = 0; s.at.z = sub(s.at.z, mul16(s.away.z, push_out(s, d)) >> 6); return; }
    }
    if (s.ground) s.ground = 2;
    const s32 deep = push_out(s, d);
    for (int i = 0; i < 3; ++i) { const s32 m = mul16(s.away[i], deep) >> 6; s.at[i] = sub(s.at[i], m); s.speed[i] = sub(s.speed[i], m); }
}
static u32 sphere_resolve_object_triangle() { V3 t[3]; corners_at(arg(0), t); Sphere s = sphere(arg(1)); resolve_object(t, s, arg(2), s32(arg(3)) >= 0); put(arg(1), s); return 0; }

static void sphere_bone(u32 part, Sphere& s) {
    const u32 mesh = r32(part + 12); if (!mesh) return;
    const V3 c = to_place(r32(part + 0x20), r32(part + 0x24)); const s32 far = s.r() + h16(part + 0x26);
    for (int i = 0; i < 3; ++i) if (mag(sub(s.at[i] >> 10, c[i])) > far) return;
    const u32 own = r32(mesh + 0x18);
    for (u32 v = own ? mesh + 0x18 + own : mesh + 12 + r32(mesh + 12);; v += CORNER * 3) {
        const u32 head = r32(v + 4); bool back = head >> 31; V3 t[3] = {to_place(r32(v), head), to_place(r32(v + 12), r16(v + 16)), {}};
        for (;; v += CORNER, back = !back, t[0] = t[1], t[1] = t[2]) {
            t[2] = to_place(r32(v + 24), r16(v + 28));
            bool near = true; for (int i = 0; i < 3 && near; ++i) near = reaches(s.at[i] >> 10, s.r(), t[0][i], t[1][i], t[2][i]);
            const auto touch = [&] {
                V3 base, e, f; s.away = {};
                for (int i = 0; i < 3; ++i) { const int up = i == 2 ? s.tall() : s.flat(); base[i] = shl(shl(sub(t[0][i], s.at[i] >> 10), 16), up); e[i] = shl(sub(t[1][i], t[0][i]), up); f[i] = shl(sub(t[2][i], t[0][i]), up); }
                const u32 d = sphere_distance(s, base, e, f, true); if (d >= s.limit) return;
                if (!s.hit && (r32(mesh) & 0x40000) && (s.flags & 0x2001) == 0x2001) {   // only if it moves towards the mesh
                    RayBox b; ray_bounds(b, s.at, {mul(s.speed.x, 0xc0), mul(s.speed.y, 0xc0), mul(s.speed.z, 0xc0)}); b.best = 0; ray_bone(part, b); if (!b.best) return;
                }
                resolve_object(t, s, d, !back); s.hit = 1;
            };
            if (near) touch();
            const u32 flags = r16(v + P_FLAGS);
            if (!(flags & P_END_STRIP)) continue;
            if (flags & P_END) return;
            break;
        }
    }
}
static u32 sphere_vs_bone() { Sphere s = sphere(arg(1)); sphere_bone(arg(0), s); put(arg(1), s); return 0; }

static void mark_hit(u32 body, const Sphere& s, s32 lift) {
    put(body, V3{s.at.x, s.at.y, sub(s.at.z, lift)}); put(body + SPEED, s.speed); w32(body + BODY_FLAGS, r32(body + BODY_FLAGS) | 0x40000);
}
static bool within(s32 a, s32 b, s32 far) { return mag(sub(a, b) >> 10) <= far; }
static void objects(u32 entity, u32 body) {
    const s32 size = s32(r32(body + SIZE)), r = radius(size), lift = shl(size >> 16, 10); s8 ground = 0;
    w8(body + GROUND, 0); w32(body + STANDS_ON, 0); w32(body + BODY_FLAGS, r32(body + BODY_FLAGS) & ~0x40000u);
    const u32 flags = r32(entity + FLAGS2); const bool player = s8(r8(entity + KIND)) == K_PLAYER;
    if (player && r8(r32(entity + MILO) + 0xa8) < 4) w32(r32(entity + MILO) + 0x78, 0);
    Frame place(sizeof(Sphere));
    for (u32 e = first(SOLIDS); e; e = next(e, SOLIDS)) {
        const u32 other = r32(e + BODY); if ((r32(e) & HIDDEN) || other == body) continue;
        const u32 choice = other + model_choice(other); const s32 far = r + h16(choice + MODEL_RADIUS) + 0x10; const V3 p = v3(body), q = v3(other);
        if (!within(p.x, q.x, far) || !within(p.y, q.y, far) || mag((p.z >> 10) + (size >> 16) - ((q.z >> 10) + h16(choice + MODEL_CENTRE))) > far) continue;
        Sphere s = sphere_of(body, flags); s.at.z = add(s.at.z, lift); s.ground = ground; copy_in(place.a, &s, sizeof s);
        guest5(for_each_bone_part, e, sphere_vs_bone_callback, place.a, 0x8000, 0);
        s = sphere(place.a); ground = s.ground; if (!s.hit) continue;
        mark_hit(body, s, lift); w32(body + TOUCHES, e); w32(other + HIT_BY, entity);
        if (ground) { w16(body + FLOOR_SECTION, 0xffff); w32(body + STANDS_ON, e); w32(body + POLY, 0); w32(body + RECORD, 0); w8(body + GROUND, 1); }
        if (r32(e + FLAGS2) & 0x40) w32(body + HIT_ANIM, 0x4000033);
        if (!player) continue;
        if ((r32(e + FLAGS2) & 0x20) && mag(sub(add(s32(r32(body + 8)), shl(h16(other + CENTRE), 10)), s32(r32(other + 8)))) < shl(body_radius(other) + 4, 10)
            && script_is(r32(r32(r32(PLAYER) + SCRIPT) + 4), 4)) {                    // something to push
            const u32 milo = r32(entity + MILO); const V3 a = v3(body), b = v3(other); w32(milo + 0x78, e);
            w32(milo + 0x88, u32(s32(s16(angle_of(sub(a.x, b.x) >> 10, sub(a.y, b.y) >> 10)))));
            const s32 x = s16(sub(a.x, b.x) >> 10), y = s16(sub(a.y, b.y) >> 10), n = s32(u32(x * x) + u32(y * y)); w32(milo + 0x8c, u32(n < 0 ? 100000 : root_of(n)));
        }
        if ((r32(e + MODEL) & 0xffff0000) == 0x56040000) {                             // comes down on the player's head
            const u32 state = r32(e + 0x18);
            if (!h16(state + 0x1a) && add(s32(r32(body + 8)), 0x11800) < s32(r32(other + 8)) && s32(r32(other + SPEED + 8)) < -0x1000) {
                const u32 f = r32(state + 0x38); w32(state + 0x38, f & 0x10 ? (f & ~0x10u) | 0x20 : (f & ~0x20u) | 0x10);
            }
        }
    }
}

// Placed models, 32 bytes from +4: +4 position, +0x10 angles, +0x16 flags (1 solid, 2 gone), +0x1a middle, +0x1c radius, +0x1e part.
static void statics(u32 entity, u32 body) {
    constexpr u32 stand_in = at(0x80099bec, 0x80099f6c);    // a body for the placed model
    const u32 data = section_data(u32(h16(body + SECTION)));
    if (data && r32(data + 0x20)) {
        const s32 size = s32(r32(body + SIZE)), r = radius(size), lift = shl(size >> 16, 10); const u32 list = linked(data + 0x20), flags = r32(entity + FLAGS2); s8 ground = 0;
        Frame place(sizeof(Sphere)); w32(stand_in + FILE_, r32(TEXTURES));
        for (u32 i = 0, m = list + 4; i < r32(list); ++i, m += 0x20) {
            if ((r16(m + 0x16) & 3) != 1) continue;
            const s32 far = r + r16(m + 0x1c) + 0x20; const V3 p = v3(body); V3 q = v3(m + 4); for (int k = 0; k < 3; ++k) q[k] = shl(q[k], 10);
            if (!within(p.x, q.x, far) || !within(p.y, q.y, far) || mag((p.z >> 10) + (size >> 16) - ((q.z >> 10) + h16(m + 0x1a))) > far) continue;
            put(stand_in, q); w16(stand_in + ANGLES, 0u - r16(m + 0x12)); w16(stand_in + ANGLES + 2, 0u - r16(m + 0x10)); w16(stand_in + ANGLES + 4, 0u - r16(m + 0x14)); w16(stand_in + PART, r16(m + 0x1e));
            Sphere s = sphere_of(body, flags); s.at.z = add(s.at.z, lift); s.ground = ground; copy_in(place.a, &s, sizeof s);
            to::for_single_part(stand_in, sphere_vs_bone_callback, place.a, 0x8000);
            s = sphere(place.a); ground = s.ground; if (!s.hit) continue;
            mark_hit(body, s, lift);
            if (ground) { w16(body + FLOOR_SECTION, 0xffff); w32(body + POLY, 0); w32(body + RECORD, 0); w32(body + STANDS_ON, 0); w8(body + GROUND, 1); }
        }
    }
    if (entity && (r32(body + BODY_FLAGS) & 0x40000) && (r32(entity + FLAGS2) & 0x2000) && h16(body + DAMAGE) > 0) w16(body + DAMAGE, 0xfffe);
}
static void objects_and_statics(u32 entity, u32 body) { if (loaded(h16(body + SECTION))) { objects(entity, body); statics(entity, body); } }

// ---- Bodies against bodies
// Bodies may be flattened: the radius then changes with the direction.
s32 gap(u32 a, u32 b) {
    const V3 p = v3(a), q = v3(b); const s32 x = sub(p.x, q.x) >> 10, y = sub(p.y, q.y) >> 10, z = (p.z >> 10) + h16(a + CENTRE) - ((q.z >> 10) + h16(b + CENTRE));
    const s32 far = root_of(squares(x, y, z)); const u32 one = r32(a + SIZE), two = r32(b + SIZE);
    if (!((one | two) & 3)) return far - radius(s32(one)) - radius(s32(two));
    const s32 up = s16(mag(s16(angle_of(z, root_of(add(mul(x, x), mul(y, y)))))));
    const auto place = [](s32 v) { return u32(std::clamp(((v - (v >> 31)) >> 1) + 0x800, 0, 0xfff)); };
    const s32 side = r16(ARCCOS + place(sine(u32(up))) * 2), high = r16(ARCCOS + place(cosine(u32(up))) * 2);
    const auto reach = [&](u32 size) { const s32 r = radius(s32(size)); return size & 3 ? add(mul(r, side) >> ((size & 1) + 10), mul(r, high) >> ((size >> 1 & 1) + 10)) : r; };
    return sub(sub(far, reach(one)), reach(two));
}
static u32 body_gap() { return u32(gap(arg(0), arg(1))); }
static bool boxes_meet(u32 a, u32 b, s32 more = 0) {    // quick test before the gap
    const s32 far = shl(body_radius(a) + body_radius(b) + more, 10);
    return mag(sub(s32(r32(a)), s32(r32(b)))) <= far && mag(sub(s32(r32(a + 4)), s32(r32(b + 4)))) <= far && mag(sub(centre_z(a), centre_z(b))) <= far;
}
static V3 direction(u32 a, u32 b) {                     // from b to a, length 0x400
    const V3 p = v3(a), q = v3(b); V3 d = {(p.x >> 10) - (q.x >> 10), (p.y >> 10) - (q.y >> 10), (p.z >> 10) + h16(a + CENTRE) - ((q.z >> 10) + h16(b + CENTRE))};
    const s32 n = root_of(add(add(mul(d.x, d.x), mul(d.y, d.y)), mul(d.z, d.z)));
    for (int i = 0; i < 3; ++i) d[i] = quot(shl(d[i], 10), n ? n : 1);
    return d;
}
static u32 entity_direction() { put(arg(2), direction(arg(0), arg(1))); return 0; }

static void knock_back(u32 body, u32 angle) {
    s32 x = sine(angle) * 8, y = cosine(angle) * 8; if (!r8(body + GROUND)) { x >>= 1; y >>= 1; }
    w32(body + SPEED, r32(body + SPEED) - u32(x)); w32(body + SPEED + 4, r32(body + SPEED + 4) - u32(y));
}
static u32 apply_knockback() { knock_back(arg(0), arg(1)); return 0; }
static u32 heading(u32 from, u32 to) { return u32(s32(s16(angle_of(sub(s32(r32(from)), s32(r32(to))), sub(s32(r32(from + 4)), s32(r32(to + 4))))))); }

// ---- Hits
static void touch_item(u32 by, u32 item) {
    const u32 state = r32(by + SCRIPT), anim = state ? r32(state + 4) : 0, body = r32(item + BODY);
    if (state && (anim == 0x4000016 || anim == 0x400002f)) return;
    if (!h16(body + TAKEN) && s8(r8(item + KIND)) == K_ITEM) w16(body + TAKEN, 1);
}
static u32 mark_missile_touched() { touch_item(arg(0), arg(1)); return 0; }

constexpr u32 hurt_player = at(0x80013b98, 0x80013b98), hurt_player_full = at(0x80013bd4, 0x80013bd4);
static void melee_hit(u32 by, u32 victim) {
    const u32 mine = r32(by + BODY), body = r32(victim + BODY), state = r32(victim + SCRIPT); s32 damage = 0;
    if (r32(victim + FLAGS2) & 0x80) return;
    const u32 anim = r32(r32(by + SCRIPT) + 4); if (r32(body + HIT_ANIM) == anim) return;     // one hit per blow
    w32(body + HIT_ANIM, anim); w32(body + HIT_BY, by); const u32 angle = heading(mine, body);
    if (s8(r8(victim + KIND)) == K_PLAYER) {
        if (state) w32(state + 12, r32(r32(victim + MILO) + 0x74));
        damage = h16(mine + DAMAGE); if (damage < 1) damage = 4;
        guest5(hurt_player, u32(damage), victim, 1, 1, 1); w32(body + HIT_BY, by);
    }
    if (s8(r8(by + KIND)) == K_PLAYER) damage = h16(mine + DAMAGE);
    if (s8(r8(victim + KIND)) == K_ENEMY && (r32(by + FLAGS2) & 0x200)) w16(body + HEALTH, 0xffff);
    else if (!(r32(victim + FLAGS2) & 0x80000)) to::character_take_damage(victim, body, u32(damage));
    if (h16(body + HEALTH) <= 0) return;
    if (const u32 anims = r32(victim + ANIMS)) {
        if (state) w32(state + 12, r32(anims + 0x58));
        if ((r32(victim) & 0x8000) || r32(body + HIT_ANIM) != 0x400001a) return;
    } else if (r32(victim) & 0x8000) return;
    knock_back(body, angle);
}
static u32 apply_melee_hit() { melee_hit(arg(0), arg(1)); return 0; }

static void missile_hit(u32 victim, u32 missile) {
    const u32 mine = r32(missile + BODY), body = r32(victim + BODY), state = r32(victim + SCRIPT), milo = r32(r32(PLAYER) + MILO);
    const bool player = s8(r8(victim + KIND)) == K_PLAYER; const auto flags = [&] { return r32(victim + FLAGS2); };
    if (r32(missile) & SPENT) return;
    if (player && s8(r8(GAME_MODE)) != 4 && (script_is(r32(state + 4), 13) || script_is(r32(state + 4), 14))) return;
    if (h16(mine + DAMAGE) < 0) return;
    if (!(r32(victim) & 0x8000) && !(flags() & 0x80)) w32(body + SPEED + 8, r32(body + SPEED + 8) + 0x2800);
    const s32 damage = flags() & 0x80 ? 0 : h16(mine + DAMAGE); w32(body + HIT_BY, missile);
    const auto react = [&] {
        if (player) {
            if (!(flags() & 0x80)) {
                w32(state + 12, r32(milo + 0x74));
                if (!(flags() & 0x1000000)) {
                    if ((r32(missile + MODEL) & 0xffff0000) != 0x30020000) guest5(hurt_player, u32(damage), victim, 1, 1, 1);
                    if ((r32(missile + MODEL) & 0xffff0000) == 0x37040000) knock_back(body, heading(mine, body));
                    w32(body + HIT_BY, missile);
                }
            }
        } else {
            if (!(flags() & 0x1000000)) {
                if (s8(r8(victim + KIND)) == K_ENEMY && (r32(missile + FLAGS2) & 0x200)) w16(body + HEALTH, 0xffff);
                else if (!(flags() & 0x80000)) to::character_take_damage(victim, body, u32(damage));
            }
            w32(body + HIT_ANIM, 0x400001e);
        }
    };
    react();
    if (flags() & 0x1000000) { if ((r32(victim + MODEL) & 0xffff0000) == 0x30020000) w32(state + 12, r32(r32(victim + ANIMS) + 0x58)); }
    else if (h16(body + HEALTH) < 0) { w16(victim + LISTED, r16(victim + LISTED) & 0xfbff); to::entity_lists_relink(victim); }
    else if (const u32 anims = r32(victim + ANIMS); anims && state) w32(state + 12, r32(anims + 0x58));
    if (!(r32(missile + FLAGS2) & 0x100)) w16(mine + DAMAGE, 0xffff);
}
static u32 apply_missile_hit() { missile_hit(arg(0), arg(1)); return 0; }

// Particle: +8 position, +0x42 flags (1 harmless, 0x800 hurts the player, 0x1000 hurts characters), +0x4c radius, +0x50 damage.

// ---- Moving
void ground_effects(u32 entity, u32 body, u32 f) {
    constexpr u32 player_hazard = at(0x8003806c, 0x800382ac);
    const auto speed = [&](u32 i) { return s32(r32(body + SPEED + i * 4)); }; const bool player = s8(r8(entity + KIND)) == K_PLAYER;
    if (f & 2) w32(body + SPEED + 8, u32(speed(2)) + 0xc800);
    if (f & 4) w32(body + SPEED + 8, u32(speed(2)) + 0x19000);
    if (f & 0x60) w32(entity + FLAGS2, r32(entity + FLAGS2) | 0x4000);                // slides
    if (f & 0x780) {
        const u32 hazard = f & 0x80 ? 8 : (f >> 8 & 1) + (f >> 9 & 1) * 2 + (f >> 10 & 1) * 4;
        if (player) guest5(player_hazard, hazard, entity, body, r32(entity + SCRIPT), r32(entity + MILO)); else to::character_touch_hazard(hazard, entity, body, r32(entity + SCRIPT));
    }
    if (f & 0x800) for (u32 i = 0; i < 3; ++i) w32(body + SPEED + i * 4, u32(mul(speed(i), 0x3cc) >> 10));
    if (f & 0x1000) for (u32 i = 0; i < 3; ++i) w32(body + SPEED + i * 4, u32(mul(speed(i), 0x333) >> 10));
    if ((f & 0xe000) && player) { const u32 milo = r32(entity + MILO); w8(milo + 0xa7, r8(milo + 0xa7) + (f >> 13 & 1) + (f >> 14 & 1) * 2 + (f >> 15 & 1) * 4); }
}

}

namespace atl {
void add_collision() {
    using namespace coll; const auto on = [](const char* name, u32 usa, u32 eu, Fn fn) { add("coll", name, at(usa, eu), fn); };
    on("point_in_triangle", 0x800532f8, 0x800534f0, point_in_triangle);
    on("ray_hit_triangle", 0x800534f4, 0x800536ec, ray_hit_triangle);
    on("ray_hit_strips", 0x80053694, 0x8005388c, ray_hit_strips);
    on("ray_hit_map_section", 0x80053798, 0x80053990, ray_hit_map_section);
    on("ray_hit_section_doorways", 0x80053b30, 0x80053d28, ray_hit_section_doorways);
    on("camera_line_blocked", 0x80053c8c, 0x80053e84, by_table<to::camera_line_blocked>);
    on("line_of_sight", 0x800562e8, 0x800564e0, by_table<to::line_of_sight>);
    on("ray_hit_bone_callback", 0x800564b0, 0x800566a8, ray_hit_bone);
    on("ray_make_bounds", 0x80056794, 0x8005698c, ray_make_bounds);
    on("ray_hit_objects", 0x80056874, 0x80056a6c, ray_hit_objects);
    on("push_total_clear", 0x800569cc, 0x80056bc4, push_total_clear);
    on("ledge_guard_check", 0x80056b14, 0x80056d0c, ledge_guard_check);
    on("closest_point_triangle", 0x80056be8, 0x80056de0, closest_point_triangle);
    on("sphere_triangle_distance", 0x80057300, 0x800574f8, sphere_triangle_distance);
    on("sphere_resolve_triangle", 0x800575c0, 0x800577b8, sphere_resolve_triangle);
    on("sphere_vs_map_strips", 0x800578bc, 0x80057ab4, sphere_vs_map_strips);
    on("sphere_vs_map_section", 0x80057b44, 0x80057d3c, by_table<to::sphere_vs_map_section>);
    on("object_vs_map", 0x80057f10, 0x80058108, by_table<to::object_vs_map>);
    on("ride_platform", 0x80057f74, 0x8005816c, by_table<to::ride_platform>);
    on("triangle_slope", 0x800580d0, 0x800582c8, triangle_slope);
    on("point_over_triangle", 0x80058220, 0x80058418, point_over_triangle);
    on("sphere_resolve_object_triangle", 0x80058498, 0x80058690, sphere_resolve_object_triangle);
    on("sphere_triangle_distance_local", 0x800586b8, 0x800588b0, sphere_triangle_distance_local);
    on("sphere_vs_bone_callback", 0x8005889c, 0x80058a94, sphere_vs_bone);
    on("object_vs_objects", 0x80058d84, 0x80058f7c, by_table<to::object_vs_objects>);
    on("object_vs_objects_and_statics", 0x800591bc, 0x800593b4, by_table<to::object_vs_objects_and_statics>);
    on("object_vs_static_props", 0x80059258, 0x80059450, by_table<to::object_vs_static_props>);
    on("body_gap", 0x8002a800, 0x8002a9f4, body_gap);
    on("entity_direction", 0x80039c54, 0x80039e9c, entity_direction);
    on("apply_knockback", 0x8003831c, 0x8003855c, apply_knockback);
    on("collide_bodies_push_apart", 0x80038ad8, 0x80038d18, by_table<to::collide_bodies_push_apart>);
    on("collide_pickups", 0x80038378, 0x800385b8, by_table<to::collide_pickups>);
    on("mark_missile_touched", 0x800390d4, 0x80039314, mark_missile_touched);
    on("apply_melee_hit", 0x8003912c, 0x8003936c, apply_melee_hit);
    on("apply_missile_hit", 0x8003930c, 0x8003954c, apply_missile_hit);
    on("collide_missiles", 0x8003850c, 0x8003874c, by_table<to::collide_missiles>);
    on("collide_melee_attacks", 0x80038748, 0x80038988, by_table<to::collide_melee_attacks>);
    on("melee_hit_scan", 0x80038de0, 0x80039020, by_table<to::melee_hit_scan>);
    on("particle_hit_characters", 0x800373e8, 0x80037628, by_table<to::particle_hit_characters>);
    on("apply_ground_effects", 0x800377e8, 0x80037a28, by_table<to::apply_ground_effects>);
    on("move_and_collide_all", 0x80037a80, 0x80037cc0, by_table<to::move_and_collide_all>);
    add_paths();
}
}

// For the other files: calls.h.
namespace atl::to {
using namespace coll;
u32 melee_hit_scan(u32 a0, u32 a1) {                           // whom: 0 enemies, 1 enemies and items, 2 the player, above 2 all
    const u32 by = a0, whom = a1 & 0xffff, body = r32(by + BODY), state = r32(by + SCRIPT); u32 hit = 0;
    for (u32 e = first(BODIES), after; e; e = after) {
        after = next(e, BODIES); const u32 other = r32(e + BODY); const s8 kind = s8(r8(e + KIND));
        if (whom == 1 ? kind != K_ENEMY && kind != K_ITEM : whom == 2 ? kind != K_PLAYER || (r32(e + FLAGS2) & 0x80) : !whom && kind != K_ENEMY) continue;
        const s32 reach = r16(body + BODY_FLAGS); const u32 f = r32(e);
        if (!boxes_meet(body, other, reach) || (f & HIDDEN) || ((f & 0x4000) && script_is(r32(r32(e + SCRIPT) + 4), 14))) continue;
        if (s32(r32(body + 8)) > add(s32(r32(other + 8)), shl(h16(other + CENTRE) + body_radius(other), 10)) && !(r32(by) & 0x40000)) continue;
        if (!(f & 8) || e == by || (r32(by) & 2 & f) || gap(body, other) - reach >= 0) continue;
        if (((u32(h16(body + HEADING)) - heading(body, other)) & 0xfff) - 0x38e <= 0x8e4) continue;            // not in front
        melee_hit(by, e); hit = 1; const u32 anim = r32(state + 4); w32(other + HIT_BY, by); w32(other + HIT_ANIM, anim);
    }
    return hit;
}
u32 line_of_sight(u32 a0, u32 a1, u32 a2) {
    const u32 out = a2; const V3 none = {s32(0x80000000), 0, 0}; V3 hit = none;
    const s32 r = coll::line_of_sight(v3(a0), v3(a1), out ? &hit : nullptr); if (out && r > 0) put(out, hit); return u32(r);
}
void object_vs_objects(u32 a0, u32 a1) { objects(a0, a1); }
void object_vs_static_props(u32 a0, u32 a1) { statics(a0, a1); }
void sphere_vs_map_section(u32 a0, u32 a1) { sphere_vs_section(a0, a1); }
u32 camera_line_blocked(u32 a0, u32 a1) {
    if (r8(CAMERA_MODE) == 1) return 0;
    const V3 a = v3(a0), way = v3(a1), eye = v3(VIEW_FROM); V3 from, to;
    for (int i = 0; i < 3; ++i) { from[i] = add(a[i] >> 6, eye[i]); to[i] = add(from[i], way[i] >> 6); }
    const u32 section = section_at(to);
    if (const s32 d = ray_objects(from, way, ray_doorways(section, ray_section(from, way, section, 8)))) return u32(d);
    const u32 other = section_at(from); if (other == section) return 0;
    return u32(std::max(0, ray_section(from, way, other, 8)));
}
u32 ride_platform(u32 a0, u32 a1) {
    const u32 rider = a0, platform = a1; if (!rider || !platform) return 0;
    const u32 body = r32(rider + BODY), on = r32(platform + BODY); V3 p = v3(body); const V3 v = v3(on + SPEED);
    for (int i = 0; i < 3; ++i) p[i] = add(p[i], v[i]);
    put(body, p); const V3 c = v3(on);
    if (const s32 turn = h16(on + TURN)) {
        const s32 s = sine(u32(-turn)), k = cosine(u32(-turn)), x = sub(p.x, c.x), y = sub(p.y, c.y);
        p.x = add(c.x, add(mul12(y, -s), mul12(x, k))); p.y = add(c.y, add(mul12(y, k), mul12(x, s)));
        put(body, p); w16(body + HEADING, r16(body + HEADING) + u32(turn));
    }
    return 0;
}
void object_vs_map(u32 a0) { note_stack(8); object_map(a0); }
void object_vs_objects_and_statics(u32 a0, u32 a1) { if (loaded(h16(a1 + SECTION))) note_stack(0x10); objects_and_statics(a0, a1); }
void apply_ground_effects(u32 a0, u32 a1, u32 a2) { ground_effects(a0, a1, a2); }
u32 particle_hit_characters(u32 a0) {
    const u32 p = a0; if (!r16(p + 0x4c) || s8(r8(p + 0x50)) <= 0 || (r16(p + 0x42) & 1)) return 0;
    u32 hit = 0; bool player = true;
    for (u32 e = r32(PLAYER); e;) {
        const u32 body = r32(e + BODY), state = r32(e + SCRIPT);
        const auto busy = [&](u32 kind) { return script_is(r32(state + 4), kind) || script_is(r32(state + 12), kind); };
        if ((e != r32(PLAYER) || (r16(p + 0x42) & 0x800)) && !(r32(e + FLAGS2) & 0x80) && !busy(13) && !busy(14)) {
            const u32 size = r32(body + SIZE); const V3 a = v3(p + 8), b = v3(body); const s32 far = r16(p + 0x4c) + radius(s32(size));
            const s32 x = shl(sub(a.x, b.x) >> 10, int(size & 1)), y = shl(sub(a.y, b.y) >> 10, int(size & 1)), z = shl(sub(a.z, b.z) >> 10, int(size >> 1 & 1));
            if (mag(x) <= far && mag(y) <= far && mag(z) <= far && squares(x, y, z) < mul(far, far)) {
                if (player) {
                    const u32 milo = r32(PLAYER); w32(state + 12, r32(r32(milo + MILO) + 0x74)); to::request_animation(milo, 1);
                    guest5(hurt_player_full, u32(s32(s8(r8(p + 0x50)))), e, 1, 1, 1, 0); w16(p + 0x42, r16(p + 0x42) & 0xf7ff);
                } else { to::character_take_damage(e, body, u32(s32(s8(r8(p + 0x50))))); w16(p + 0x42, r16(p + 0x42) & 0xefff); }
                hit = 1; knock_back(body, heading(p + 8, body)); w8(p + 0x50, 0xff);
            }
        }
        if (!(r16(p + 0x42) & 0x1000)) break;
        e = player ? first(CHARACTERS) : next(e, CHARACTERS); player = false;
    }
    return hit;
}
u32 collide_pickups() {
    for (u32 a = first(COLLECTORS); a; a = next(a, COLLECTORS)) {
        if ((r32(a) & (0x1000000 | HIDDEN | SPENT)) != 0x1000000) continue;
        const u32 body = r32(a + BODY);
        for (u32 b = first(PICKUPS); b; b = next(b, PICKUPS)) {
            if (r32(b) & (HIDDEN | SPENT)) continue;
            const u32 item = r32(b + BODY); if (!h16(item + TAKEN) && boxes_meet(body, item) && gap(body, item) < 0) touch_item(a, b);
        }
    }
    return 0;
}
u32 collide_missiles() {
    for (int against_player = 0; against_player < 2; ++against_player)
        for (u32 m = first(MISSILES), after; m; m = after) {
            after = next(m, MISSILES);
            if (((r32(m) & 2) != 0) != (against_player != 0) || (r32(m) & HIDDEN)) continue;   // flag 2: an enemy's
            const u32 body = r32(m + BODY);
            for (u32 e = against_player ? r32(PLAYER) : first(CHARACTERS), then; e; e = then) {
                then = against_player ? 0 : next(e, CHARACTERS);
                if ((r32(e) & HIDDEN) || (r32(e + FLAGS2) & 0x20000)) continue;
                const u32 other = r32(e + BODY); if (boxes_meet(body, other) && gap(body, other) < 0) missile_hit(e, m);
            }
        }
    return 0;
}
u32 collide_bodies_push_apart() {
    for (u32 a = first(BODIES), after; a; a = after) {
        after = next(a, BODIES); if (r32(a) & (HIDDEN | 0x400000)) continue;
        const u32 one = r32(a + BODY);
        for (u32 b = after, then; b; b = then) {
            then = next(b, BODIES); if (r32(b) & (HIDDEN | 0x400000)) continue;
            const u32 two = r32(b + BODY); if (!boxes_meet(one, two)) continue;
            const bool heavy_a = r32(a + FLAGS2) & 0x100000, heavy_b = r32(b + FLAGS2) & 0x100000, fixed_a = r32(a) & FIXED, fixed_b = r32(b) & FIXED;
            const bool both = fixed_a && fixed_b && !heavy_a && !heavy_b; s32 deep = gap(one, two); if (deep >= 0) continue;
            deep = std::max(deep, -0x32); const V3 d = direction(one, two);
            const auto shift = [&](u32 body, s32 n) { V3 p = v3(body); for (int i = 0; i < 3; ++i) p[i] = add(p[i], mul(n, d[i])); put(body, p); };
            if ((!fixed_a && !heavy_a) || both) shift(one, -deep);
            if ((!fixed_b && !heavy_b) || both) shift(two, deep);
        }
    }
    return 0;
}
u32 collide_melee_attacks() {
    constexpr u32 spawn_effect = at(0x80025cb4, 0x80025de4), HAND = 0x7008002;
    Frame mark(16);
    for (u32 a = first(ATTACKS), after; a; a = after) {
        const u32 body = r32(a + BODY), state = r32(a + SCRIPT); after = next(a, ATTACKS);
        if ((r32(a) & SPENT) || !h16(body + DAMAGE)) continue;
        bool others = false;
        for (u32 e = r32(PLAYER), then; e; e = then) {
            const auto strike = [&] {
                if (e == r32(PLAYER) && !(r32(a) & 2)) return;
                const u32 other = r32(e + BODY), choice = body + model_choice(body); const V3 p = v3(other), q = v3(body); const s32 far = body_radius(other) + h16(choice + MODEL_RADIUS);
                if (!within(p.x, q.x, far) || !within(p.y, q.y, far) || mag((p.z >> 10) + h16(other + CENTRE) - ((q.z >> 10) + h16(choice + MODEL_CENTRE))) > far) return;
                if (to::get_marker_world_position_fast_stack(a, HAND, mark.a, 8) != HAND) return;
                const V3 h = v3(mark.a), o = v3(other); const s32 reach = h16(mark.a + 12) + body_radius(other), x = sub(h.x, o.x), y = sub(h.y, o.y);
                if (mag(x) > shl(reach, 10) || mag(y) > shl(reach, 10) || mag(sub(h.z, centre_z(other))) > shl(reach, 10)) return;
                if (root_of(squares(x >> 10, y >> 10, (h.z >> 10) - ((o.z >> 10) + h16(other + CENTRE)))) >= reach) return;
                missile_hit(e, a);
                if (!(r32(a + FLAGS2) & 0x100)) w16(body + DAMAGE, 0);
                if (!(r32(a) & 0x2000)) return;
                if (const u32 effect = r32(state + 16)) {
                    const u32 made = guest5(spawn_effect, u32(h.x), u32(h.y), u32(h.z), r32(r32(body + FILE_) + 8), effect, 0xffffffff, 1);
                    if (made) w16(r32(made + BODY) + HEADING, r16(body + HEADING));
                }
                w32(a, r32(a) | HIDDEN);
            };
            strike();
            if (others) then = next(e, CHARACTERS); else { others = r32(a) & 0x10000; then = others ? first(CHARACTERS) : 0; }
        }
    }
    return 0;
}
u32 move_and_collide_all() {
    
    for (u32 e = first(MOVERS); e; e = next(e, MOVERS)) {
        const u32 flags = r32(e), body = r32(e + BODY); const auto collide = [&] { objects_and_statics(e, body); object_map(e); };
        if (!(flags & SPENT)) push_total_clear();
        if (!(flags & 0x40000000)) collide();
        else {                                          // steps shorter than the body
            const V3 v = v3(body + SPEED); V3 step;
            const s32 steps = std::max(1, quot(root_of(squares(v.x >> 10, v.y >> 10, v.z >> 10)), std::max(1, body_radius(body) - 20)));
            for (int i = 0; i < 3; ++i) step[i] = quot(v[i], steps);
            if (r32(e) & 0x800000) for (int i = 0; i < 3; ++i) step[i] = quot(shl(step[i], 10), h16(body + SCALE));
            for (s32 i = 0; i < steps; ++i) { V3 p = v3(body); for (int k = 0; k < 3; ++k) p[k] = add(p[k], step[k]); put(body, p); collide(); if (r32(body + BODY_FLAGS) & 0x20000) break; }
        }
        if (!(flags & SPENT)) to::milo_update_ground_state(e);
        const bool player = s8(r8(e + KIND)) == K_PLAYER;
        if (r32(body + HIT_ANIM) == 0x4000033) {        // thrown back by an object
            w32(body + HIT_ANIM, 0);
            if (player && !(r32(e + FLAGS2) & 0x80)) if (const u32 state = r32(e + SCRIPT)) {
                const u32 milo = r32(e + MILO), wanted = r32(milo + 0x74);
                if (r32(state + 4) != wanted && r32(state + 12) != wanted) {
                    const u32 by = r32(r32(body + TOUCHES) + BODY), angle = r16(by + HEADING);
                    w32(body + SPEED, u32(sine(angle) * -8)); w32(body + SPEED + 8, 0x7800); w32(body + SPEED + 4, u32(cosine(angle) * -8));
                    w32(state + 12, r32(milo + 0x74)); to::damage_player_default_a(u32(h16(by + DAMAGE)), e, 1, 1);
                }
            }
        }
        if (s8(r8(e + KIND)) == K_PLAYER) w8(r32(e + MILO) + 0xa7, 0);
        if (!(r32(e + FLAGS2) & 2) && s32(r32(body + 8)) <= add(s32(r32(body + FLOOR)), 0x7800)) {
            w32(e + FLAGS2, r32(e + FLAGS2) & 0xffffbfff);
            if (const u32 f = floor_flags(body)) ground_effects(e, body, f);
        }
    }
    return 0;
}
}
