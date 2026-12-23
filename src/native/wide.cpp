// Widescreen: the 3D view gets wider, nothing is stretched. The game decides what is in view with one rectangle, handed from section to section
// through the doorways between them; a wider first one widens everything that follows. The HUD's items are pinned to the picture's sides.
// A picture higher than 4:3 gets more above and below in the same way: "above", in lines; the zoom stays that of 4:3.
// "side" is what is added left and right, in the console's units (its picture is 512 across). 0: the game's own view, to the byte.
#include "menu.h"
#include "calls.h"
#include "motion.h"
#include <algorithm>

namespace atl {
int side = 0, above = 0, pin = 0; bool world_drawn = false;
namespace {
constexpr u32 Zone = at(0x80049878, 0x80049a38), Marks = at(0x800967a8, 0x80096b28);
constexpr int Tall = at(0xf0, 0x100); struct Window { int l, t, r, b; };
Window window(u32 a) { return {s16(r16(a)), s16(r16(a + 2)), s16(r16(a + 4)), s16(r16(a + 6))}; }
void widen(u32 a) {
    if (r32(a) || r16(a + 4) != 0x1ff) return;
    if (side) { w16(a, u32(-side)); w16(a + 4, u32(0x1ff + side)); } if (above && r16(a + 6) == Tall - 1) { w16(a + 2, u32(-above)); w16(a + 6, u32(Tall - 1 + above)); }
}

u32 visit() { world_drawn = true; if (arg(2) == 1) widen(arg(1)); return wrapped(); }      // section, window, how many doorways away

// A window through which a section's sky shows: a new one, or an earlier one of the same sky made larger. At most four.
void sky_window(u32 zone, u32 whole, const Window& w) {
    const u32 count = at(0x80095fb8, 0x80096324), n = r32(count); u32 a = at(0x800998c0, 0x80099c40);
    for (u32 i = 0; s32(i) < s32(n); ++i, a += 24) if (r16(a + 12) == r16(zone + 0x10)) {
        if (r16(a + 14)) return;
        const Window o = window(a); w16(a, u32(std::min(o.l, w.l))); w16(a + 2, u32(std::min(o.t, w.t))); w16(a + 4, u32(std::max(o.r, w.r))); w16(a + 6, u32(std::max(o.b, w.b))); return;
    }
    if (s32(n) >= 4) return;
    w16(a, u32(w.l)); w16(a + 2, u32(w.t)); w16(a + 4, u32(w.r)); w16(a + 6, u32(w.b)); w16(a + 12, r16(zone + 0x10)); w16(a + 14, whole); w32(a + 20, u32(s32(s16(r16(zone + 12))))); w32(count, n + 1);
}

// project_portal(doorway, window it is seen through, resulting window, doorways away): what can be seen through it, or 0
u32 portal() {
    const u32 door = arg(0), out = arg(2), away = arg(3), here = r32(at(0x800968b8, 0x80096c38)); u32 from = arg(1);
    const u32 there = guest(Zone, u32(s16(r16(door)))), zone = guest(Zone, here); const int far = std::max(r16(there + 6), r16(zone + 6)) >> 1;
    const u32 whole = at(0x80096c60, 0x80096fe0), o[3] = {r32(whole), r32(whole + 4), r32(whole + 8)}; u32 v[4][2]; int at_eye[4][3], front = 4, close = 4, most = 0;
    for (int i = 0; i < 4; ++i) {
        const u32 a = door + 8 + i * 12, x = r32(a) - o[0], y = r32(a + 4) - o[1]; v[i][0] = (x & 0xffff) | y << 16; v[i][1] = (r16(a + 8) - o[2]) & 0xffff;
        if (std::abs(s64(s32(x))) > 0x7fff || std::abs(s64(s32(y))) > 0x7fff) return 0;
        cpu->gte_data[0] = v[i][0]; cpu->gte_data[1] = u32(s32(s16(v[i][1]))); vector_unit(0x480012); for (int k = 0; k < 3; ++k) at_eye[i][k] = s32(cpu->gte_data[25 + k]);
        const int z = at_eye[i][2]; front -= z < 0; close -= far < z; most = std::max(most, z);
    }
    if (!front || !close) return 0;
    if (front == 4) {
        Window w{0x200 + side, Tall + above, -side, -above};
        for (auto& c : v) {
            cpu->gte_data[0] = c[0]; cpu->gte_data[1] = u32(s32(s16(c[1]))); vector_unit(0x180001); const u32 p = cpu->gte_data[14]; const int x = s16(p), y = s16(p >> 16);
            w.l = std::min(w.l, x); w.r = std::max(w.r, x); w.t = std::min(w.t, y); w.b = std::max(w.b, y);
        }
        vector_unit(0x1400006); if (s32(cpu->gte_data[24]) > 0) return 0;          // seen from behind
        if (const u32 d = to::section_data(here); d && r32(d + 0x24)) {                        // frames in this section that hide what is beyond them
            const u32 list = d + 0x24 + r32(d + 0x24); for (u32 i = 0, n = r32(list); i < n; ++i) { const u32 f = list + 4 + i * 0x3c; if (const int z = s32(r32(f + 0x38)); z < most) { from = f + 0x30; most = z; } }
        }
        const Window in = window(from); w = {std::max(in.l, w.l), std::max(in.t, w.t), std::min(in.r, w.r), std::min(in.b, w.b)};
        w16(out, u32(w.l)); w16(out + 2, u32(w.t)); w16(out + 4, u32(w.r)); w16(out + 6, u32(w.b)); if (w.l >= w.r || w.t >= w.b) return 0;
    } else {                                            // partly behind the camera: open unless all of it is beyond the same side
        int l = 0, r = 0, u = 0, d = 0; const int across = 3 + (3 * side + 255) / 256, down = 3 + (3 * above + 119) / 120;
        for (auto& e : at_eye) { const s64 z = e[2]; l += e[0] < -across * z; r += e[0] > across * z; u += e[1] < -down * z; d += e[1] > down * z; }
        for (u32 i = 0; i < 8; i += 2) w16(out + i, r16(from + i));
        if (l == 4 || r == 4 || u == 4 || d == 4) { const u32 mark = u32(s16(r16(door)) * 10) + r32(Marks); if (!r8(mark)) w8(mark, u32(-s32(away))); return 0; }
    }
    if (s16(r16(door + 2)) == -2) return 1;
    if (s16(r16(there + 0x10)) != -1) sky_window(there, 0, window(out));
    const u32 lit = at(0x800961c0, 0x8009652c); if (r32(lit)) return 1;
    for (u32 i = 0; i < 3; ++i) w8(at(0x8008a2c0, 0x8008a630) + i, r8(zone + 0x14 + i));
    w32(lit, 1); return 1;
}

// HUD: an item is a picture and then its number. The picture's place says which side it belongs to; the number goes along.
bool hud = false, fresh = false; int line = 0;
int place_of(int x) { return x < 140 ? 1 : x > 372 ? 2 : 0; }
int hud_at(int x, int y) { return rec::HudLayer | place_of(x) | (y >= 120 ? rec::PinBottom : 0); }
u32 layer(int which) { return in_layer(which, wrapped); }
u32 hud_draw() { motion_flat(); hud = layered(); hud_running = true; const u32 v = layer(rec::HudLayer); hud = hud_running = false; return v; }
u32 message() { return layer(message_place()); }
u32 icon() { if (hud) { pin = hud_at(s32(arg(1)), s32(arg(2))); fresh = true; } return wrapped(); }
}
u32 in_layer(int which, Fn draw) { if (!layered()) return draw(); pin = which; const u32 v = draw(); pin = 0; return v; }
int message_place() {                                   // a message and its box shrink toward the box's own edge nearest the top or bottom
    const u32 edges = at(0x80096028, 0x80096394); const int y0 = s32(r32(edges + 4)) >> 10, y1 = s32(r32(edges + 12)) >> 10; return rec::TextLayer | std::clamp(y0 + y1 >= 240 ? y1 : y0, 0, 255) << 8;
}
void hud_picture(u32 id, int x, int y) {
    if (!hud) return;
    if (id >> 24 == 5 && id != 0x5000007) { pin = hud_at(x, y); fresh = true; }
    else { if (!fresh && y != line) pin = hud_at(x, y); fresh = false; line = y; }
}
void add_wide() {
    add("wide", "visit_section_portals", at(0x8005c578, 0x8005c828), visit);
    add("wide", "sky_add_window", at(0x8004f628, 0x8004f7e8), by_table<to::sky_add_window>);
    add("wide", "project_portal", at(0x8005c048, 0x8005c2f8), portal);
    add("wide", "hud_draw", at(0x800597ec, 0x800599e4), hud_draw);
    add("wide", "message_draw", at(0x80029c90, 0x80029db4), message);
    add("wide", "icon_draw_model", at(0x8005ae84, 0x8005b134), icon);
    add("wide", "icon_draw_animated", at(0x8005afb8, 0x8005b268), icon);
}
}

// For the other files: calls.h.
namespace atl::to {
void sky_add_window(u32 a0, u32 a1, u32 a2) { widen(a2); sky_window(a0, a1, window(a2)); }
}
