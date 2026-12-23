// The five commands of the console's vector unit that the game code still uses, with its limits and roundings.
// Registers and formulas: the unit's published description (psx-spx, "Geometry Transformation Engine").
#include "vector.h"
#include <algorithm>
namespace shell {
namespace {
using s32 = int32_t; using s64 = int64_t; using u32 = uint32_t; using s16 = int16_t; using u16 = uint16_t;
struct Unit {
    u32 *d, *c, flag = 0;
    s32 limit(s64 v, s32 low, s32 high, int bit) { if (v < low) { flag |= 1u << bit; return low; } if (v > high) { flag |= 1u << bit; return high; } return s32(v); }
    s64 wide(s64 v, int n) { if (v >= s64(1) << 43) flag |= 1u << (30 - n); else if (v < -(s64(1) << 43)) flag |= 1u << (27 - n); return s64(uint64_t(v) << 20) >> 20; }
    s64 sum(s64 v) { if (v > 0x7fffffffll) flag |= 1u << 16; else if (v < -0x80000000ll) flag |= 1u << 15; return v; }
    s32 turn(int row, int column) const { const int i = row * 3 + column; return s16(c[i / 2] >> (i & 1) * 16); }
    void keep(int n, s64 v, int shift, bool positive) { const s32 m = s32(v >> shift); d[25 + n] = u32(m); d[9 + n] = u32(limit(m, positive ? 0 : -0x8000, 0x7fff, 24 - n)); }
    s64 row(int n, const s32* v, bool place) {
        s64 t = place ? s64(s32(c[5 + n])) * 4096 : 0; for (int k = 0; k < 3; ++k) t = wide(t + s64(turn(n, k)) * v[k], n); return t; }
    void vertex(int which, s32* v) const { if (which == 3) for (int i = 0; i < 3; ++i) v[i] = s16(d[9 + i]); else { v[0] = s16(d[which * 2]); v[1] = s16(d[which * 2] >> 16); v[2] = s16(d[which * 2 + 1]); } }
    u32 quotient(u32 h, u32 z) {                        // h * 65536 / z, as the unit guesses and refines it
        if (h >= z * 2) { flag |= 1u << 17; return 0x1ffff; }
        const int s = __builtin_clz(z) - 16; const u32 n = h << s; u32 q = z << s; const s32 i = s32((q - 0x7fc0) >> 7), u = std::max(0, (0x40000 / (i + 0x100) + 1) / 2 - 0x101) + 0x101;
        q = (0x2000080 - q * u32(u)) >> 8; q = (0x80 + q * u32(u)) >> 8; return u32(std::min<uint64_t>(0x1ffff, (uint64_t(n) * q + 0x8000) >> 16));
    }
    void project() {
        s32 v[3]; vertex(0, v); s64 z = 0; for (int n = 0; n < 3; ++n) { const s64 t = row(n, v, true); if (n == 2) z = t >> 12; keep(n, t, 12, false); }
        d[16] = d[17]; d[17] = d[18]; d[18] = d[19]; d[19] = u32(limit(z, 0, 0xffff, 18));
        const s64 q = quotient(u16(c[26]), d[19]); const s32 x = limit(sum(q * s16(d[9]) + s32(c[24])) >> 16, -0x400, 0x3ff, 14), y = limit(sum(q * s16(d[10]) + s32(c[25])) >> 16, -0x400, 0x3ff, 13);
        d[12] = d[13]; d[13] = d[14]; d[14] = d[15] = u32(u16(x)) | u32(u16(y)) << 16;
        const s64 far = sum(q * s16(c[27]) + s32(c[28])); d[24] = u32(far); d[8] = u32(limit(far >> 12, 0, 0x1000, 12));
    }
    void shade(int shift, bool positive) {
        s64 v[3]; for (int n = 0; n < 3; ++n) {
            const s64 own = s64(d[6] >> n * 8 & 255) << 16, towards = wide(s64(s32(c[21 + n])) * 4096 - own, n); const s32 way = limit(s32(towards >> shift), -0x8000, 0x7fff, 24 - n);
            v[n] = wide(s64(way) * s16(d[8]) + own, n);
        }
        u32 colour = d[6] & 0xff000000; for (int n = 0; n < 3; ++n) { keep(n, v[n], shift, positive); colour |= u32(limit(s32(d[25 + n]) >> 4, 0, 255, 21 - n)) << n * 8; }
        d[20] = d[21]; d[21] = d[22]; d[22] = colour;
    }
};
}
bool vector_unit(uint32_t* data, uint32_t* control, uint32_t command) {
    Unit u{data, control}; const int shift = command >> 19 & 1 ? 12 : 0; const bool positive = command >> 10 & 1;
    switch (command & 63) {
    case 0x01: if (!shift || positive) return false; u.project(); break;
    case 0x06: { const auto x = [&](int i) { return s64(s16(data[12 + i])); }; const auto y = [&](int i) { return s64(s16(data[12 + i] >> 16)); };
                 data[24] = u32(u.sum(x(0) * y(1) + x(1) * y(2) + x(2) * y(0) - x(0) * y(2) - x(1) * y(0) - x(2) * y(1))); break; }
    case 0x10: u.shade(shift, positive); break;
    case 0x12: { const u32 add = command >> 13 & 3; if ((command >> 17 & 3) || (add != 0 && add != 3)) return false;       // the turning matrix; with its place or without
                 s32 v[3]; u.vertex(int(command >> 15 & 3), v); s64 t[3]; for (int n = 0; n < 3; ++n) t[n] = u.row(n, v, add == 0); for (int n = 0; n < 3; ++n) u.keep(n, t[n], shift, positive); break; }
    default: return false;
    }
    control[31] = u.flag | (u.flag & 0x7f87e000 ? 0x80000000u : 0); return true;
}
}
