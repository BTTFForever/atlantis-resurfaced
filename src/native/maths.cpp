// The game's mathematics and the parts of Sony's geometry library it uses. See maths.h.
#include "maths.h"
#include "calls.h"
#include <utility>

namespace atl {
namespace math {
extern const u32 gameplay = at(0x8009585c, 0x80095bcc), visual = gameplay + 8;
namespace {
constexpr u32 sines = at(0x8008cb9c, 0x8008cf0c), roots = at(0x8008ca1c, 0x8008cd8c), arcs = at(0x80088f44, 0x800892b4),
              player = at(0x80095e84, 0x800961f0), frame = at(0x80095c08, 0x80095f78), demo = at(0x80095c1f, 0x80095f8f),
              demo_frame = at(0x80095c20, 0x80095f90);
constexpr s32 TOO_FAR = 100000;

// The vector unit. Where a function takes "bool unit", true also leaves the unit's registers as the original did.
struct Product { s32 mac[3]; s16 ir[3]; u32 flag; };    // full results, results held to 16 bits, and what had to be held
Product settle(s64 a, s64 b, s64 c, s32 lowest = -32768) {
    const s64 v[3] = {a, b, c}; Product p; p.flag = 0;
    for (int i = 0; i < 3; ++i) {
        const s32 m = s32(v[i]), held = m < lowest ? lowest : m > 32767 ? 32767 : m;
        p.mac[i] = m; p.ir[i] = s16(held);
        if (held != m) p.flag |= 1u << (24 - i);
    }
    return p;
}
u32 pair(s16 low, s16 high) { return u16(low) | u32(u16(high)) << 16; }
u32 wide(s16 v) { return u32(s32(v)); }
void leave(const Product& p) {
    u32* d = cpu->gte_data; u32 packed = 0;
    for (int i = 0; i < 3; ++i) {
        d[25 + i] = u32(p.mac[i]); d[9 + i] = wide(p.ir[i]);
        packed |= p.ir[i] <= 0 ? 0 : u32(p.ir[i] >> 7 > 31 ? 31 : p.ir[i] >> 7) << i * 5;
    }
    d[28] = d[29] = packed;
    cpu->gte_ctrl[31] = p.flag | (p.flag & 0x7f87e000 ? 0x80000000 : 0);
}
void leave_scaled(Product p) {                          // scaling also makes a colour
    u32* d = cpu->gte_data; u32 colour = d[6] & 0xff000000;
    for (int i = 0; i < 3; ++i) {
        const s32 c = p.mac[i] >> 4, held = c < 0 ? 0 : c > 255 ? 255 : c;
        colour |= u32(held) << i * 8;
        if (held != c) p.flag |= 1u << (21 - i);
    }
    d[20] = d[21]; d[21] = d[22]; d[22] = colour;
    leave(p);
}
void leave_matrix(int first, const Matrix& m) {
    u32* c = cpu->gte_ctrl + first;
    for (int i = 0; i < 4; ++i) c[i] = pair(m.m[i * 2], m.m[i * 2 + 1]);
    c[4] = wide(m.m[8]);
}
Matrix unit_matrix() {
    Matrix m; const u32* c = cpu->gte_ctrl;
    for (int i = 0; i < 9; ++i) m.m[i] = s16(c[i / 2] >> (i & 1) * 16);
    return m;
}
void leave_short(const Angles& v) { cpu->gte_data[0] = pair(v.x, v.y); cpu->gte_data[1] = wide(v.z); }

template <bool unit> u32 leading(u32 v) {               // how many top bits are the same
    const u32 bits = v >> 31 ? ~v : v, n = bits ? u32(__builtin_clz(bits)) : 32;
    if (unit) { cpu->gte_data[30] = v; cpu->gte_data[31] = n; }
    return n;
}
Product apply(const Matrix& m, s32 x, s32 y, s32 z, int shift) {
    auto row = [&](const s16* r) { return (s64(r[0]) * x + s64(r[1]) * y + s64(r[2]) * z) >> shift; };
    return settle(row(m.m), row(m.m + 3), row(m.m + 6));
}
template <bool unit> Product scale_row(s16 by, s16 x, s16 y, s16 z) {
    const Product p = settle(by * x >> 12, by * y >> 12, by * z >> 12);
    if (unit) { cpu->gte_data[8] = wide(by); leave_scaled(p); }
    return p;
}

// Square roots from a table of 192, after moving the number's top bits into place
u32 root_entry(s32 v, u32 even) { const u32 top = even >= 24 ? u32(v) << (even - 24) : u32(v >> (24 - even)); return wide(s16(r16(roots + (top - 64) * 2))); }
template <bool unit> s32 root(s32 v) {
    const u32 n = leading<unit>(u32(v)), even = n & ~1u;
    return n == 32 ? 0 : s32(root_entry(v, even) << ((31 - even) >> 1) >> 12);
}
template <bool unit> s32 root_12(s32 v) {
    const u32 n = leading<unit>(u32(v)), even = n & ~1u;
    if (n == 32) return 0;
    const u32 t = root_entry(v, even); const int shift = (19 - s32(even)) >> 1;
    return s32(shift < 0 ? t >> -shift : t << shift);
}
template <bool unit> s32 root_16_16(s32 v) { return v >> 4 > 0 ? times(root_12<unit>(v >> 4), 16) : 0; }

// Lengths. The unit squares 16-bit numbers.
template <bool unit> s32 measure(s32 x, s32 y, s32 z, s32 if_negative) {
    const s16 a = s16(x), b = s16(y), c = s16(z);
    const Product p = settle(a * a, b * b, c * c, 0);
    if (unit) leave(p);
    const s32 sum = s32(u32(p.mac[0]) + u32(p.mac[1]) + u32(p.mac[2]));
    return sum > 0 ? root<unit>(sum) : sum < 0 ? if_negative : 0;
}
template <bool unit> s32 length_of(Vector v, s32 if_negative) { return measure<unit>(v.x >> 10, v.y >> 10, v.z >> 10, if_negative); }
template <bool unit> s32 flat_root(s32 x, s32 y) {      // the same with 32-bit squares
    const s32 sum = s32(u32(times(x, x)) + u32(times(y, y)));
    return sum > 0 ? root<unit>(sum) : 0;
}
template <bool unit> s32 approximate(s32 x, s32 y, s32 z) {
    s32 a = magnitude(x), b = magnitude(y), c = magnitude(z);
    if (a > 32767 || b > 32767 || c > 32767) return 0x10000;
    if (a < b) std::swap(a, b);
    if (a < c) std::swap(a, c);
    if (b < c) std::swap(b, c);
    const Matrix weights = {{30795, 0, 0, 0, 25513, 0, 0, 0, 19575}};
    const Product p = apply(weights, s16(a), s16(b), s16(c), 0);
    if (unit) { leave_matrix(0, weights); leave(p); }
    return ((p.mac[0] >> 3) + (p.mac[1] >> 4) + (p.mac[2] >> 4)) >> 12;
}
template <bool unit> Vector normalised(Vector v) {
    s32 sum = 0; for (s32 c : {v.x, v.y, v.z}) sum = s32(plus(u32(sum), u32(times(c >> 10, c >> 10))));
    s32 n = sum > 0 ? root<unit>(sum) : 0; if (!n) n = 1;
    return {v.x / n, v.y / n, v.z / n};
}
template <bool unit> Vector normalised_16_16(Vector v) {
    u32 sum = 0; for (s32 c : {v.x, v.y, v.z}) sum += u32(s64(c) * c >> 16);
    const s32 n = root_16_16<unit>(s32(sum)) >> 2;
    if (!n) return {0, 0, 0};
    const s32 k = 0x40000000 / n;
    return {multiply_16_16(v.x, k), multiply_16_16(v.y, k), multiply_16_16(v.z, k)};
}

s32 twelve_bits(s32 v) { return s32(u32(v) << 20) >> 20; }   // -2048 to 2047
template <bool unit> Angles looking(Vector from, Vector to) {
    const Vector d = minus(from, to); const s32 x = d.x >> 10, y = d.y >> 10, flat = flat_root<unit>(x, y);
    return {0, s16(-angle_of(d.z >> 10, flat)), s16(angle_of(x, y))};
}
template <bool unit> s32 pitch_to(Vector d, s32 now) { return twelve_bits(s16(angle_of(flat_root<unit>(d.x >> 10, d.y >> 10), d.z >> 10)) - 1024 - now); }
s32 heading_to(Vector d, s32 now) { return twelve_bits(s16(angle_of(d.x >> 10, d.y >> 10)) - now); }

// Matrices
template <bool unit> Matrix product(const Matrix& a, const Matrix& b) {
    Matrix out;
    for (int c = 0; c < 3; ++c) {
        const Product p = apply(a, b.m[c], b.m[c + 3], b.m[c + 6], 12);
        for (int r = 0; r < 3; ++r) out.m[r * 3 + c] = p.ir[r];
        if (unit && c == 2) { leave_short({b.m[2], b.m[5], b.m[8]}); leave(p); }
    }
    return out;
}
template <bool unit> Vector transformed(const Matrix& m, Vector v) {
    const Product high = apply(m, s16(v.x / 32768), s16(v.y / 32768), s16(v.z / 32768), 0), low = apply(m, v.x % 32768, v.y % 32768, v.z % 32768, 12);
    if (unit) leave(low);
    auto join = [&](int i) { return s32(u32(high.mac[i]) * 8 + u32(low.mac[i])); };
    return {join(0), join(1), join(2)};
}
template <bool unit> Matrix fast_rotation(Angles a) {
    const s16 sx = s16(sine(a.x)), cx = s16(cosine(a.x)), sy = s16(sine(a.y)), cy = s16(cosine(a.y)), sz = s16(sine(a.z)), cz = s16(cosine(a.z));
    const Product c = scale_row<unit>(cx, sy, sz, cz), s = scale_row<unit>(sx, sy, sz, cz),
                  p = scale_row<unit>(cz, cy, s.ir[0], c.ir[0]), q = scale_row<unit>(sz, cy, s.ir[0], c.ir[0]);
    return {{p.ir[0], s16(-q.ir[0]), sy, s16(p.ir[1] + c.ir[1]), s16(c.ir[2] - q.ir[1]), s16(-(cy * sx >> 12)),
             s16(s.ir[1] - p.ir[2]), s16(s.ir[2] + q.ir[2]), s16(cy * cx >> 12)}};
}
template <bool unit> void scale_rows(Matrix& m, s16 x, s16 y, s16 z) {
    const s16 by[3] = {x, y, z};
    for (int r = 0; r < 3; ++r) {
        s16* v = m.m + r * 3; const Product p = scale_row<unit>(by[r], v[0], v[1], v[2]);
        for (int c = 0; c < 3; ++c) v[c] = p.ir[c];
    }
}
s16 part(s32 v) { return s16(v >> 12); }
}

Vector load_vector(u32 a) { return {s32(r32(a)), s32(r32(a + 4)), s32(r32(a + 8))}; }
void store_vector(u32 a, Vector v) { w32(a, u32(v.x)); w32(a + 4, u32(v.y)); w32(a + 8, u32(v.z)); }
Angles load_angles(u32 a) { return {s16(r16(a)), s16(r16(a + 2)), s16(r16(a + 4))}; }
Matrix load_matrix(u32 a) { Matrix m; for (u32 i = 0; i < 9; ++i) m.m[i] = s16(r16(a + i * 2)); return m; }
void store_matrix(u32 a, const Matrix& m) { for (u32 i = 0; i < 9; ++i) w16(a + i * 2, u16(m.m[i])); }

s32 multiply_16_16_symmetric(s32 a, s32 b) {
    const s32 v = multiply_16_16(magnitude(a), magnitude(b));
    return (a ^ b) < 0 && a && b ? difference(0, v) : v;
}
s32 multiply_20_12_symmetric(s32 a, s32 b) {
    const s32 v = multiply_20_12(magnitude(a), magnitude(b));
    return (a ^ b) < 0 ? difference(0, v) : v;
}
s32 square_root(s32 v) { return root<false>(v); }
s32 square_root_12(s32 v) { return root_12<false>(v); }
s32 square_root_16_16(s32 v) { return root_16_16<false>(v); }
s32 lerp_1024(s32 a, s32 b, s32 weight) { return (times(a, difference(1024, weight)) >> 10) + (times(b, weight) >> 10); }
s32 step_towards(s32 value, s32 target, s32 step) {
    if (value == target) return value;
    const bool up = value < target; const s32 next = s32(up ? u32(value) + u32(step) : u32(value) - u32(step));
    return (up ? target < next : next < target) ? target : next;
}
u32 blend_colours(u32 a, u32 b, s32 amount) {
    amount = amount < 0 ? 0 : amount > 255 ? 255 : amount;
    u32 out = 0;
    for (int i = 0; i < 32; i += 8) {
        const s32 from = a >> i & 255, to = b >> i & 255;
        out |= ((u32(from) + (u32((to - from) * amount) >> 8)) & 255) << i;
    }
    return out;
}

s32 sine(s32 angle) { return s16(r16(sines + u32(angle & 0xfff) * 4)); }
s32 cosine(s32 angle) { return s16(r16(sines + u32(angle & 0xfff) * 4 + 2)); }
s32 angle_of(s32 x, s32 y) {
    if (!x && !y) return 0;
    const s32 nx = difference(0, x), ny = difference(0, y);
    s32 base, sign, small, big;                         // an eighth of a turn from the table, counted up or down from base
    if (x >= 0 && y >= 0) { if (y < x) { base = 1024; sign = -1; small = y; big = x; } else { base = 0; sign = 1; small = x; big = y; } }
    else if (x >= 0)      { if (x < ny) { base = 2048; sign = -1; small = nx; big = y; } else { base = 1024; sign = 1; small = ny; big = x; } }
    else if (y < 0)       { if (ny < nx) { base = -1024; sign = -1; small = ny; big = nx; } else { base = -2048; sign = 1; small = nx; big = ny; } }
    else                  { if (y < nx) { base = -1024; sign = 1; small = y; big = nx; } else { base = 0; sign = -1; small = x; big = ny; } }
    u32 slot = 0;
    if (big) {
        const s32 top = s32(u32(small) << 9);
        slot = u32(s64(magnitude(top)) / big);          // the smallest number stays negative, as on the PS1
        if (top < 0) slot = 0 - slot;
    }
    const s32 arc = s16(r16(arcs + slot * 2));
    return sign < 0 ? base - arc : base + arc;
}
s32 heading_between(Vector from, Vector to) { return s16(angle_of(difference(from.x, to.x), difference(from.y, to.y))); }
Angles look_at(Vector from, Vector to) { return looking<false>(from, to); }
Polar angles_to(Vector from, Vector to, Angles now) {
    const Vector d = minus(from, to);
    return {s16(pitch_to<false>(d, now.y)), s16(heading_to(d, now.z))};
}
void rotate_2d(s32 angle, s32 x, s32 y, s32& out_x, s32& out_y) {
    const s32 s = sine(-angle) * 4, c = cosine(-angle) * 4;
    const u32 a = u32(times(x, c)) - u32(times(y, s)), b = u32(times(x, s)) + u32(times(y, c));
    out_x = s32(0 - a) >> 14; out_y = s32(0 - b) >> 14;
}
Vector rotate_by_pitch_yaw(Angles a, Vector v) {
    Vector out; s32 y, z;
    rotate_2d(a.y, v.y, v.z, y, z); rotate_2d(a.z, v.x, y, out.x, out.y);
    out.z = -z; return out;
}

s32 length(Vector v) { return length_of<false>(v, 0); }
s32 length_flat(Vector v) { return length_of<false>({v.x, v.y, 0}, 0); }
s32 distance(Vector a, Vector b) { return length_of<false>(minus(a, b), TOO_FAR); }
s32 distance_flat(Vector a, Vector b) { return length_of<false>({difference(a.x, b.x), difference(a.y, b.y), 0}, TOO_FAR); }
s32 largest_axis(Vector a, Vector b) {
    const Vector d = minus(a, b); s32 most = magnitude(d.x);
    for (s32 v : {magnitude(d.y), magnitude(d.z)}) if (most < v) most = v;
    return most;
}
s32 approximate_length(s32 x, s32 y, s32 z) { return approximate<false>(x, y, z); }
Vector normalise(Vector v) { return normalised<false>(v); }
Vector normalise_16_16(Vector v) { return normalised_16_16<false>(v); }

Matrix multiply(const Matrix& a, const Matrix& b) { return product<false>(a, b); }
Matrix transpose(const Matrix& m) { Matrix out; for (int i = 0; i < 9; ++i) out.m[i] = m.m[i % 3 * 3 + i / 3]; return out; }
Vector transform(const Matrix& m, Angles v) { const Product p = apply(m, v.x, v.y, v.z, 12); return {p.mac[0], p.mac[1], p.mac[2]}; }
Vector transform(const Matrix& m, Vector v) { return transformed<false>(m, v); }
Matrix rotation_xyz(Angles a) {
    const s32 sx = sine(a.x), cx = cosine(a.x), sy = sine(a.y), cy = cosine(a.y), sz = sine(a.z), cz = cosine(a.z),
              c = cz * -sy >> 12, s = sz * -sy >> 12;
    return {{part(cz * cy), part(-(sz * cy)), s16(sy),
             s16((sz * cx >> 12) - (c * sx >> 12)), s16((cz * cx >> 12) + (s * sx >> 12)), part(-(cy * sx)),
             s16((sz * sx >> 12) + (c * cx >> 12)), s16((cz * sx >> 12) - (s * cx >> 12)), part(cy * cx)}};
}
Matrix rotation_xyz_fast(Angles a) { return fast_rotation<false>(a); }
Matrix rotation_zxy(Angles a) {
    const s32 sx = sine(a.x), cx = cosine(a.x), sy = sine(a.y), cy = cosine(a.y), sz = sine(a.z), cz = cosine(a.z),
              s = sx * sy >> 12, c = sx * cy >> 12;
    return {{s16((cz * cy >> 12) - (s * sz >> 12)), part(-(sz * cx)), s16((cz * sy >> 12) + (c * sz >> 12)),
             s16((sz * cy >> 12) + (s * cz >> 12)), part(cz * cx), s16((sz * sy >> 12) - (c * cz >> 12)),
             part(-(cx * sy)), s16(sx), part(cx * cy)}};
}
Matrix rotation_yzx(Angles a) {
    const s32 sx = sine(a.x), cx = cosine(a.x), sy = sine(a.y), cy = cosine(a.y), sz = sine(a.z), cz = cosine(a.z),
              s = sz * sx >> 12, c = sz * cx >> 12;
    return {{part(cz * cy), s16((sx * sy >> 12) - (c * cy >> 12)), s16((s * cy >> 12) + (sy * cx >> 12)),
             s16(sz), part(cx * cz), part(-(sx * cz)),
             part(-(cz * sy)), s16((c * sy >> 12) + (cy * sx >> 12)), s16((cx * cy >> 12) - (s * sy >> 12))}};
}
Matrix rotation_game(s32 x, s32 y, s32 z) {
    const s32 sx = sine(x), cx = cosine(x), sy = sine(y), cy = cosine(y), sz = sine(z), cz = cosine(z), s = sx * sy >> 6, c = cx * sy >> 6;
    return {{part(cy * cz), part((s * cz >> 6) - cx * sz), part((c * cz >> 6) + sx * sz),
             part(cy * sz), part((s * sz >> 6) + cx * cz), part((c * sz >> 6) - sx * cz),
             s16(-sy), part(sx * cy), part(cx * cy)}};
}
bool invert(const s16* m, s16* out, s32 smallest) {     // stores as it goes, for a matrix inverted in place
    auto minor = [&](int to, int a, int b, int c, int d) { out[to] = s16((m[a] * m[b] >> 12) - (m[c] * m[d] >> 12)); };
    minor(0, 4, 8, 5, 7); minor(1, 2, 7, 1, 8); minor(2, 1, 5, 2, 4);
    minor(3, 5, 6, 3, 8); minor(4, 0, 8, 2, 6); minor(5, 2, 3, 0, 5);
    minor(6, 3, 7, 4, 6); minor(7, 1, 6, 0, 7); minor(8, 0, 4, 1, 3);
    const s32 size = (m[0] * out[0] >> 12) + (m[1] * out[3] >> 12) + (m[2] * out[6] >> 12);
    if (magnitude(size) <= smallest) return false;
    const s32 by = size ? 0x1000000 / size : 0;
    for (int i = 0; i < 9; ++i) out[i] = s16(multiply_20_12(out[i], by));
    return true;
}
void scale(Matrix& m, s16 x, s16 y, s16 z) { scale_rows<false>(m, x, y, z); }

u32 random(u32 generator) {
    const u32 a = r32(generator) + r32(generator + 4);
    w32(generator, a); w32(generator + 4, r32(generator + 4) + a - (a >> 31));
    return a >> 16;
}
u32 gameplay_random() { return r8(demo) ? r32(demo_frame) : random(gameplay); }
s32 below(u32 number, s32 limit) {
    if (!limit) return 0;
    if (limit > 0 && !(limit & (limit - 1))) return s32(number & u32(limit - 1));
    return s32(s64(s32(number)) % limit);
}
void seed() { for (u32 g : {gameplay, visual}) { w32(g, 0xbc4ff2); w32(g + 4, 0xc83e33); } }

// The game's functions
namespace {
Vector vector(int i) { return load_vector(arg(i)); }
Vector flat_at(u32 a) { return {s32(r32(a)), s32(r32(a + 4)), 0}; }
Vector flat_vector(int i) { return flat_at(arg(i)); }
s32 number(int i) { return s32(arg(i)); }
u32 player_position() { return r32(r32(player) + 12); }
s32 apart(Vector a, Vector b) { return length_of<true>(minus(a, b), TOO_FAR); }

u32 staggered_frame() { const u32 n = r32(frame) + u32(number(0) >> 7), by = arg(1); return by ? n % by : n; }
u32 vector_normalise() { store_vector(arg(1), normalised<true>(vector(0))); return 0; }
u32 random_visual() { return random(visual); }
u32 random_gameplay_range() { const u32 limit = arg(0); if (!limit) return 0; leading<true>(limit); return u32(below(gameplay_random(), s32(limit))); }
u32 random_visual_range() { const u32 limit = arg(0); if (!limit) return 0; leading<true>(limit); return u32(below(random(visual), s32(limit))); }

u32 angles_to_point(u32 out, u32 now) {
    const Vector d = minus(vector(0), vector(1));
    w16(out + 8, u32(heading_to(d, s16(r16(now + 4)))));
    const u32 pitch = u32(pitch_to<true>(d, s16(r16(now + 2)))); w32(out + 4, pitch); return pitch;
}
u32 angle_difference_to_point() { return angles_to_point(arg(2), arg(3)); }
u32 scaled_angle_to_point() {
    const u32 out = arg(2), by = r32(cpu->gpr[29] + 16);
    angles_to_point(out, arg(3));
    for (u32 a : {out, out + 4}) w32(a, u32(times(s32(r32(a)), s32(by)) >> 10));
    return 0;
}
u32 distance_largest_axis() { return u32(largest_axis(vector(0), vector(1))); }
void rotate_at(u32 out, s32 angle, u32 x, u32 y) { s32 a, b; rotate_2d(angle, s32(x), s32(y), a, b); w32(out, u32(a)); w32(out + 4, u32(b)); }
u32 rotate_2d_hook() { rotate_at(arg(0), s16(arg(1)), arg(2), arg(3)); return 0; }
u32 rotate_by_pitch_yaw_hook() {                        // also changes the y of the vector it was given
    const u32 out = arg(0), angles = arg(1), v = arg(2);
    rotate_at(out, s16(r16(angles + 2)), r32(v + 4), r32(v + 8));
    w32(v + 4, r32(out)); w32(out + 8, 0 - r32(out + 4));
    rotate_at(out, s16(r16(angles + 4)), r32(v), r32(v + 4));
    return 0;
}
u32 vector_length() { return u32(length_of<true>(vector(0), 0)); }
u32 vector_length_flat() { return u32(length_of<true>(flat_vector(0), 0)); }
u32 look_at_angles() {
    const u32 out = arg(2); const Angles a = looking<true>(vector(0), vector(1));
    w16(out + 4, u16(a.z)); w16(out + 2, u16(a.y)); w16(out, 0); return 0;
}
u32 distance_3d() { return u32(apart(vector(0), vector(1))); }
u32 distance_flat_hook() { return u32(apart(flat_vector(0), flat_vector(1))); }
u32 distance_to_player() { return u32(apart(vector(0), load_vector(player_position()))); }
u32 distance_to_player_or_zero() { return r32(player) && player_position() ? distance_to_player() : 0; }
u32 distance_to_player_flat() { const u32 p = player_position(); return u32(apart(flat_vector(0), {s32(r32(p)), s32(r32(p + 4)), 0})); }
u32 heading_between_hook() { return u32(heading_between(flat_vector(0), flat_vector(1))); }
u32 heading_off_target() { return u32(s16(r16(arg(0) + 44)) - heading_between(flat_vector(0), flat_vector(1))); }
u32 distance_body_centres() {
    const Vector a = vector(0), b = vector(1);
    const s32 up = (a.z >> 10) + s16(r16(arg(0) + 170)) - ((b.z >> 10) + s16(r16(arg(1) + 170)));
    return u32(measure<true>(difference(a.x, b.x) >> 10, difference(a.y, b.y) >> 10, up, 0));
}
u32 atan2_hook() { return u32(angle_of(number(0), number(1))); }

u32 lerp_hook() { return u32(lerp_1024(number(0), number(1), number(2))); }
u32 approximate_distance() { return u32(approximate<true>(number(0), number(1), number(2))); }
u32 step_towards_hook() { return u32(step_towards(number(0), number(1), number(2))); }
u32 normalise_vector() { store_vector(arg(0), normalised_16_16<true>(vector(0))); return 0; }
u32 blend_colours_hook() { return blend_colours(arg(0), arg(1), number(2)); }
u32 sqrt_16_16() { return u32(root_16_16<true>(number(0))); }
u32 multiply_16_16_hook() { const s64 p = s64(number(0)) * number(1); cpu->gpr[3] = u32(p >> 48); return u32(p >> 16); }
u32 multiply_16_16_symmetric_hook() { return u32(multiply_16_16_symmetric(number(0), number(1))); }
u32 multiply_20_12_symmetric_hook() { return u32(multiply_20_12_symmetric(number(0), number(1))); }
u32 multiply_20_12_hook() { const s64 p = s64(number(0)) * number(1); cpu->gpr[3] = u32(p >> 44); return u32(p >> 12); }

// Memory. Blocks that overlap must come out as the original left them: 32 bytes are read before they are written.
void words(u32 to, u32 from, s32 bytes) {
    if (to == from) return;
    s32 n = s32(u32(bytes) + 3) >> 2;
    for (; n >= 8; n -= 8, to += 32, from += 32) { u32 v[8]; for (u32 i = 0; i < 8; ++i) v[i] = r32(from + i * 4); for (u32 i = 0; i < 8; ++i) w32(to + i * 4, v[i]); }
    for (; n > 0; --n, to += 4, from += 4) w32(to, r32(from));
}
void fill(u32 to, u32 value, u32 bytes) { for (; bytes; --bytes) w8(to++, value); }
u32 copy_words() { words(arg(0), arg(1), number(2)); return 0; }
u32 fill_bytes() { fill(arg(0), arg(1), arg(2)); return 0; }

// Matrices. Sony's multiplications also write the two bytes after the ninth number.
u32 store_product(u32 a, const Matrix& m) { store_matrix(a, m); w16(a + 18, m.m[8] < 0 ? 0xffff : 0); return a; }
u32 multiply_at(u32 a, u32 b, u32 out) { const Matrix m = load_matrix(a); leave_matrix(0, m); return store_product(out, product<true>(m, load_matrix(b))); }
u32 matrix_from_angles() { store_matrix(arg(0), rotation_game(number(1), number(2), number(3))); return 0; }
u32 scale_at(u32 a, u32 x, u32 y, u32 z) { Matrix m = load_matrix(a); scale_rows<true>(m, s16(x), s16(y), s16(z)); store_matrix(a, m); return 0; }
u32 scale_matrix() { return scale_at(arg(0), arg(1), arg(1), arg(1)); }
u32 scale_matrix_rows() { return scale_at(arg(0), arg(1), arg(2), arg(3)); }

// Sony's library
u32 kept() { return cpu->gpr[2]; }                      // for functions without a result
u32 SquareRoot12() { return u32(root_12<true>(number(0))); }
u32 SetMulRotMatrix() { leave_matrix(0, product<true>(unit_matrix(), load_matrix(arg(0)))); return arg(0); }
u32 ApplyRotMatrixLV() { store_vector(arg(1), transformed<true>(unit_matrix(), vector(0))); return arg(1); }
u32 ApplyMatrix() {
    const Matrix m = load_matrix(arg(0)); const Angles v = load_angles(arg(1)); const Product p = apply(m, v.x, v.y, v.z, 12);
    leave_matrix(0, m); leave_short(v); leave(p); store_vector(arg(2), {p.mac[0], p.mac[1], p.mac[2]}); return arg(2);
}
u32 ReadRotMatrix() { for (u32 i = 0; i < 8; ++i) w32(arg(0) + i * 4, cpu->gte_ctrl[i]); return kept(); }
u32 SetRotMatrix() { leave_matrix(0, load_matrix(arg(0))); return kept(); }
u32 SetLightMatrix() { leave_matrix(8, load_matrix(arg(0))); return kept(); }
u32 SetColorMatrix() { leave_matrix(16, load_matrix(arg(0))); return kept(); }
u32 SetGeomOffset() { cpu->gte_ctrl[24] = arg(0) << 16; cpu->gte_ctrl[25] = arg(1) << 16; return kept(); }
u32 SetGeomScreen() { cpu->gte_ctrl[26] = wide(s16(arg(0))); return kept(); }
u32 TransposeMatrix() { store_matrix(arg(1), transpose(load_matrix(arg(0)))); return arg(1); }
u32 RotMatrix() { store_matrix(arg(1), rotation_xyz(load_angles(arg(0)))); return arg(1); }
u32 RotMatrixYZX() { store_matrix(arg(1), rotation_yzx(load_angles(arg(0)))); return arg(1); }
u32 RotMatrix_gte() { store_matrix(arg(1), fast_rotation<true>(load_angles(arg(0)))); return arg(1); }
}
}

void add_math() {
    using namespace math;
    add("math", "distance_to_player_or_zero", at(0x80012634, 0x80012634), distance_to_player_or_zero);
    add("math", "staggered_frame_modulo", at(0x8001399c, 0x8001399c), staggered_frame);
    add("math", "vector_normalise", at(0x80029210, 0x80029334), vector_normalise);
    add("math", "random_gameplay", at(0x800292e0, 0x80029404), by_table<to::random_gameplay>);
    add("math", "random_gameplay_range", at(0x80029334, 0x80029458), random_gameplay_range);
    add("math", "random_visual", at(0x800293d8, 0x800294fc), random_visual);
    add("math", "random_visual_range", at(0x80029404, 0x80029528), random_visual_range);
    add("math", "random_seed", at(0x80029484, 0x800295a8), by_table<to::random_seed>);
    add("math", "scaled_angle_to_point", at(0x8002a10c, 0x8002a300), scaled_angle_to_point);
    add("math", "angle_difference_to_point", at(0x8002a16c, 0x8002a360), angle_difference_to_point);
    add("math", "distance_largest_axis", at(0x8002a268, 0x8002a45c), distance_largest_axis);
    add("math", "rotate_2d", at(0x8002a2d8, 0x8002a4cc), rotate_2d_hook);
    add("math", "rotate_by_pitch_yaw", at(0x8002a364, 0x8002a558), rotate_by_pitch_yaw_hook);
    add("math", "vector_length", at(0x8002a3dc, 0x8002a5d0), vector_length);
    add("math", "vector_length_flat", at(0x8002a448, 0x8002a63c), vector_length_flat);
    add("math", "look_at_angles", at(0x8002a4ac, 0x8002a6a0), look_at_angles);
    add("math", "distance_3d", at(0x8002a578, 0x8002a76c), distance_3d);
    add("math", "distance_flat", at(0x8002a60c, 0x8002a800), distance_flat_hook);
    add("math", "distance_to_player", at(0x8002a724, 0x8002a918), distance_to_player);
    add("math", "distance_to_player_flat", at(0x8002a750, 0x8002a944), distance_to_player_flat);
    add("math", "heading_between", at(0x8002a77c, 0x8002a970), heading_between_hook);
    add("math", "heading_off_target", at(0x8002a7b4, 0x8002a9a8), heading_off_target);
    add("math", "distance_body_centres", at(0x8002aae8, 0x8002acdc), distance_body_centres);
    add("math", "atan2", at(0x8002adc8, 0x8002afbc), atan2_hook);
    add("math", "lerp_1024", at(0x8004f78c, 0x8004f94c), lerp_hook);
    add("math", "copy_memory", at(0x800615f8, 0x800618a8), by_table<to::copy_memory>);
    add("math", "fill_bytes", at(0x80061650, 0x80061900), fill_bytes);
    add("math", "fill_memory", at(0x80061670, 0x80061920), by_table<to::fill_memory>);
    add("math", "approximate_distance", at(0x800628a8, 0x80062b58), approximate_distance);
    add("math", "step_towards", at(0x80062998, 0x80062c48), step_towards_hook);
    add("math", "normalise_vector", at(0x800629d0, 0x80062c80), normalise_vector);
    add("math", "blend_colours", at(0x80062bd0, 0x80062e80), blend_colours_hook);
    add("math", "sqrt_16_16", at(0x80063f00, 0x800641b0), sqrt_16_16);
    add("math", "multiply_16_16", at(0x80063f34, 0x800641e4), multiply_16_16_hook);
    add("math", "multiply_16_16_symmetric", at(0x80063f54, 0x80064204), multiply_16_16_symmetric_hook);
    add("math", "multiply_20_12_symmetric", at(0x80063fb4, 0x80064264), multiply_20_12_symmetric_hook);
    add("math", "multiply_20_12", at(0x80064000, 0x800642b0), multiply_20_12_hook);
    add("math", "copy_words", at(0x8006a20c, 0x8006a508), copy_words);
    add("math", "multiply_matrices", at(0x8006af90, 0x8006b28c), by_table<to::multiply_matrices>);
    add("math", "matrix_from_angles", at(0x8006b010, 0x8006b30c), matrix_from_angles);
    add("math", "invert_matrix", at(0x8006b1ac, 0x8006b4a8), by_table<to::invert_matrix>);
    add("math", "scale_transposed_matrix", at(0x8006b470, 0x8006b76c), by_table<to::scale_transposed_matrix>);
    add("math", "scale_matrix", at(0x8006b4d4, 0x8006b7d0), scale_matrix);
    add("math", "scale_matrix_rows", at(0x8006b59c, 0x8006b898), scale_matrix_rows);

    add("math", "SquareRoot0", at(0x8006e334, 0x8006e630), by_table<to::SquareRoot0>);
    add("math", "SquareRoot12", at(0x8006e3c4, 0x8006e6c0), SquareRoot12);
    add("math", "MulMatrix0", at(0x8006e464, 0x8006e760), by_table<to::MulMatrix0>);
    add("math", "MulRotMatrix", at(0x8006e574, 0x8006e870), by_table<to::MulRotMatrix>);
    add("math", "ApplyMatrixLV", at(0x8006e664, 0x8006e960), by_table<to::ApplyMatrixLV>);
    add("math", "ReadRotMatrix", at(0x8006e7c4, 0x8006eac0), ReadRotMatrix);
    add("math", "SetMulMatrix", at(0x8006e814, 0x8006eb10), by_table<to::SetMulMatrix>);
    add("math", "ApplyRotMatrixLV", at(0x8006e924, 0x8006ec20), ApplyRotMatrixLV);
    add("math", "SetMulRotMatrix", at(0x8006ea64, 0x8006ed60), SetMulRotMatrix);
    add("math", "ApplyMatrix", at(0x8006eb54, 0x8006ee50), ApplyMatrix);
    add("math", "SetRotMatrix", at(0x8006eba4, 0x8006eea0), SetRotMatrix);
    add("math", "SetLightMatrix", at(0x8006ebd4, 0x8006eed0), SetLightMatrix);
    add("math", "SetColorMatrix", at(0x8006ec04, 0x8006ef00), SetColorMatrix);
    add("math", "SetGeomOffset", at(0x8006ec34, 0x8006ef30), SetGeomOffset);
    add("math", "SetGeomScreen", at(0x8006ec54, 0x8006ef50), SetGeomScreen);
    add("math", "TransposeMatrix", at(0x8006ec64, 0x8006ef60), TransposeMatrix);
    add("math", "RotMatrix", at(0x8006eca4, 0x8006efa0), RotMatrix);
    add("math", "RotMatrixZXY", at(0x8006ef34, 0x8006f230), by_table<to::RotMatrixZXY>);
    add("math", "RotMatrixYZX", at(0x8006f1c4, 0x8006f4c0), RotMatrixYZX);
    add("math", "RotMatrix_gte", at(0x8006f454, 0x8006f750), RotMatrix_gte);
}
}

// For the other files: calls.h.
namespace atl::to {
using namespace math;
u32 RotMatrixZXY(u32 a0, u32 a1) { store_matrix(a1, rotation_zxy(load_angles(a0))); return a1; }
u32 copy_memory(u32 a0, u32 a1, u32 a2) {
    u32 to = a0, from = a1, bytes = a2;
    if ((to | from | bytes) & 3) for (; bytes; --bytes) w8(to++, r8(from++));
    else words(to, from, s32(bytes));
    return 0;
}
u32 random_gameplay() { return gameplay_random(); }
u32 scale_transposed_matrix(u32 a0, u32 a1, u32 a2) {
    for (u32 r = 0; r < 3; ++r) for (u32 c = 0; c < 3; ++c) w16(a1 + r * 6 + c * 2, u32(times(s16(r16(a0 + c * 6 + r * 2)), s32(a2)) >> 12));
    return 0;
}
u32 invert_matrix(u32 a0, u32 a1, u32 a2) {
    Matrix m = load_matrix(a0), out; const bool same = a0 == a1;
    const bool ok = invert(m.m, same ? m.m : out.m, s32(a2));
    store_matrix(a1, same ? m : out); return ok;
}
u32 multiply_matrices(u32 a0, u32 a1, u32 a2, u32 a3) {
    const u32 out = a2, turned = a3; multiply_at(a0, a1, out);
    if (turned) for (u32 r = 0; r < 3; ++r) for (u32 c = 0; c < 3; ++c) w16(turned + r * 6 + c * 2, r16(out + c * 6 + r * 2));
    return 0;
}
u32 MulMatrix0(u32 a0, u32 a1, u32 a2) { return multiply_at(a0, a1, a2); }
u32 SetMulMatrix(u32 a0, u32 a1) { const Matrix m = load_matrix(a0), b = load_matrix(a1); leave_matrix(0, product<true>(m, b)); return a0; }
void fill_memory(u32 a0, u32 a1, u32 a2) {
    u32 to = a0, bytes = a2; const u32 value = a1 & 0xff;
    if (!(to & 3)) for (; bytes >= 4; bytes -= 4, to += 4) w32(to, value * 0x01010101);
    fill(to, value, bytes); }
void random_seed() { seed(); }
u32 SquareRoot0(u32 a0) { return u32(root<true>(s32(a0))); }
u32 ApplyMatrixLV(u32 a0, u32 a1, u32 a2) { const Matrix m = load_matrix(a0); leave_matrix(0, m); store_vector(a2, transformed<true>(m, load_vector(a1))); return a2; }
u32 MulRotMatrix(u32 a0) { return store_product(a0, product<true>(unit_matrix(), load_matrix(a0))); }
}
