// Text, flat pictures (icons, menu pieces), the message box, the fade and clip windows. The shapes are the original's to the byte;
// letters and pictures that are drawn at another size also give our renderer their exact edges.
#include "menu.h"
#include "calls.h"
#include "motion.h"
#include <algorithm>

namespace atl {
void prompt_picture(u32 page, int which, int wide, int high); void prompt_letters(u32 left, u32 right, int which);      // prompts.cpp
namespace {
u32 packed(int x, int y) { return u32(x & 0xffff) | u32(y) << 16; }

u32 pictures(u32 file) { return r32(file + 4) + r32(r32(file + 4) + 0x18); }
u32 find_picture(u32 file, u32 id) {                    // its entry in a loaded texture file, or 0
    if (s32(r32(file + 4)) >= 0) return 0;
    const u32 t = pictures(file); u32 n = id;
    if (id >> 24 == 5) { const u32 count = r16(t); for (n = 0; n < count && r32(t + 0x1c + n * 0x18) != id; ++n) {} if (n == count) return 0; }
    return t + 0x1c + n * 0x18;
}
// One letter or picture at its own size: an upright rectangle. At any other: four corners.
void plain(u32 slot, u32 page, u32 entry, u32 colour, int x, int y) {
    const Pinned here(low_menu(y)); put(slot, {(r16(page + 2) & 0x9ffu) | 0xe1000200, 0, colour, packed(x, y), r16(page) | u32(r16(page + 12)) << 16, r16(entry + 12) | u32(r16(entry + 14)) << 16});
}
void sized(u32 slot, u32 page, u32 entry, u32 colour, int x0, int y0, int x1, int y1, const float* e) {
    const Pinned here(low_menu(y0)); const int u = r8(page), v = r8(page + 1), u1 = (u + r8(entry + 12) - 1) & 255, v1 = v + s16(r16(entry + 14)) - 1; const Seen c[4] = {{e[0], e[1], 1}, {e[2], e[1], 1}, {e[0], e[3], 1}, {e[2], e[3], 1}};
    put(slot, {colour, packed(x0, y0), r16(page) | u32(r16(page + 12)) << 16, packed(x1, y0), u32(u1 | v << 8) | u32(r16(page + 2)) << 16, packed(x0, y1), u16(u + v1 * 256), packed(x1, y1), u16(u1 + v1 * 256)}, {c, 4, rec::Flat});
}

constexpr u32 SmallFont = 0x5000068; constexpr u8 Pairs[13] = "]^[#}|{&_*$%";      // the font with the buttons, and the two halves of each
u32 picture_2d() {
    const u32 view = arg(0), sp = cpu->gpr[29], file = r32(sp + 0x10); const int x = s32(arg(1)), y = s32(arg(2)), wide = s32(r32(sp + 0x1c)), high = s32(r32(sp + 0x20)); const u32 colour = r32(sp + 0x24);
    hud_picture(r32(sp + 0x14), x, y); if (!r32(view + 0x4c) || !room() || !file || s32(r32(file + 4)) >= 0) return 0;
    const u32 entry = find_picture(file, r32(sp + 0x14)), t = pictures(file), page = t + 0x14 + r32(t + 0x14) + (r16(entry + 8) + (r32(sp + 0x18) & 255)) * 16, slot = r32(view + 0x44) + arg(3) * 4; if (!r16(page + 12)) return 0;
    { const u32 id = r32(sp + 0x14); const int which = id == 0x50000bb ? 4 : id == 0x50000bc ? 5 : id >= 0x5000069 && id <= 0x500006c ? int(id - 0x5000069) : -1; if (which >= 0) prompt_picture(page, which, r16(entry + 12), r16(entry + 14)); }
    motion_item(file * 31 + r32(sp + 0x14), float(x), float(y)); const u32 op = colour >> 24 != 0xff ? 2 : 0; const int vx = s16(r16(view + 0x22)), vy = s16(r16(view + 0x24)), w = r16(entry + 12), h = r16(entry + 14);
    if (vx == 0x100 && vy == 0x100 && wide == 0x100 && high == 0x100) { plain(slot, page, entry, (colour & 0xffffff) | (0x64 | op) << 24, x, y); motion_item_ends(); return 0; }
    const int x0 = x * vx >> 8, y0 = y * vy >> 8; const float fx = x * vx / 256.0f, fy = y * vy / 256.0f, e[4] = {fx, fy, fx + float(w) * vx * wide / 65536, fy + float(h) * vy * high / 65536};
    sized(slot, page, entry, (colour & 0xffffff) | (0x2c | op) << 24, x0, y0, x0 + (w * vx * wide >> 16) - 1, y0 + (h * vy * high >> 16) - 1, e); motion_item_ends(); return 0;
}

// text(view, settings..., string): settings are words with their kind in the top byte. The string starts with the first word that has none.

u32 clip_window() {                                     // left, top, right, bottom, place in the list
    if (!room()) return 0;
    const u32 v = r32(View), slot = r32(cpu->gpr[29] + 0x10); auto s = [&](u32 o) { return int(s16(r16(v + o))); };
    const int e = s(0x10) == 0 && s(0x14) == 0x200 ? side : 0, x0 = std::max(s32(arg(0)) * s(0x22) >> 8, s(0x10) - e), top = s32(arg(1)) * s(0x24) >> 8, x1 = std::min(s32(arg(2)) * s(0x22) >> 8, s(0x10) + s(0x14) - 1 + e), bottom = s32(arg(3)) * s(0x24) >> 8;
    if (above && world_drawn) {                         // lines above the picture and below it, which the console's packets have no room for: see record.h
        const int up = std::max(top <= 0 ? std::min(top, -above) : top, s(0x12) - above), down = std::min(bottom >= int(at(240, 256)) ? bottom + above : bottom, s(0x12) + s(0x16) - 1 + above) - 1; if (down <= up) return 0;
        const u32 second = r8(at(0x800964c8, 0x8009684c)) ? 1u << 22 : 0; const auto corner = [&](int x, int y) { return u32(x & 0x3ff) | (x < 0 ? 1u << 20 : 0) | u32(y + 512) << 10 | second | 1u << 21; };
        put(slot, {corner(x0, up) | 0xe3000000, corner(x1, down) | 0xe4000000}); put(slot, {0x1000000}); return 1;
    }
    const int y0 = std::max(top, s(0x12)), low = std::min(bottom, s(0x12) + s(0x16) - 1);
    const int y1 = std::min(low - 1, 0xff), page = r8(at(0x800964c8, 0x8009684c)) ? 0x100 : 0; if (y0 >= 0x100 || y1 - 1 < y0) return 0;
    auto edge = [](int x) { return u32(x & 0x3ff) | (x < 0 ? 1u << 20 : 0); };       // see record.h
    put(slot, {edge(x0) | u32(y0 + page) * 0x400 | 0xe3000000, edge(x1) | u32(y1 + page) * 0x400 | 0xe4000000}); put(slot, {0x1000000});
    return 1;
}
}

// Our own writing, for the menus: any scale, letters at exact places. A font without a colon gets one made of two full stops.
namespace {
struct Letters {
    u32 font = 0, pages = 0, first = 0; const char* marks;
    Letters(const Font& f, u32 id) : marks(id == f.id ? f.marks : nullptr) { if (!id || !f.file || s32(r32(f.file + 4)) >= 0 || !(font = find_picture(f.file, id))) return; const u32 t = pictures(f.file); pages = t + 0x14 + r32(t + 0x14); first = r16(font + 8); }
    bool has(char c) const { const bool letter = (c | 32) >= 'a' && (c | 32) <= 'z', digit = c >= '0' && c <= '9'; return !marks || letter || std::strchr(marks, digit ? '0' : c); }
    u32 of(char c) const { if (!font || !has(c)) return 0; const u32 g = pages + (first + u8(u8(c) - 1)) * 16; return r16(g + 12) ? g : 0; }
};
}
// One letter at a time: from the font, or from its companion at a size to match, or a colon made of two full stops.
template <class Each> float each_letter(const Font& f, const std::string& s, float scale, Each draw) {
    const Letters own(f, f.id), other(f, f.other); if (!own.font) return 0; float x = 0; const float ratio = other.font ? float(f.high) / 16 : 1;
    for (char c : s) {
        if (c == ' ') { x += float(f.space) * scale; continue; }
        const Letters* l = &own; float k = scale; u32 g = own.of(c); bool colon = false;
        if (!g && (g = other.of(c))) { l = &other; k = scale * ratio; } else if (!g && c == ':' && (g = own.of('.'))) colon = true;
        if (!g) continue;
        if (c == '-') x -= 2 * k;                       // it stands far right in its box
        draw(l->font, g, x, k, false); if (colon) draw(l->font, g, x, k, true); x += float(2 + r8(g + 14) * 2) * k;
    }
    return x;
}
float text_width(const Font& f, const std::string& s, float scale) { return each_letter(f, s, scale, [](u32, u32, float, float, bool) {}); }
void text_write(u32 view, const Font& f, float x, int y, u32 colour, const std::string& s, float scale) {
    if (!r32(view + 0x4c) || !r32(Next)) return;
    const int d = f.away < 0x100 ? -0x4000 : f.away - 0x4100, deep = std::min(d * d >> 16, int(r16(view + 0x18)) - 1); if (deep > 0x1000) return;
    const u32 slot = r32(view + 0x48) - u32(deep) * 4; const float top = float(y) - float(f.high / 2) * scale;
    if (f.id == SmallFont) { const Letters own(f, f.id); for (int i = 0; i < 6; ++i) if (s.find(char(Pairs[i * 2])) != s.npos) if (const u32 l = own.of(char(Pairs[i * 2])), m = own.of(char(Pairs[i * 2 + 1])); l && m) prompt_letters(l, m, i); }
    u32 what = f.id ^ view; for (char c : s) what = (what ^ u8(c)) * 0x01000193; motion_item(what, x, float(y));
    each_letter(f, s, scale, [&](u32 font, u32 g, float at, float k, bool raised) {
        if (!room()) return;
        const float left = x + at, up = top - (raised ? 5 * k : 0);
        if (k == 1) { plain(slot, g, font, colour | 0x64000000, int(left), int(up)); return; }
        const float e[4] = {left, up, left + r16(font + 12) * k, up + r16(font + 14) * k}; sized(slot, g, font, colour | 0x2c000000, int(e[0]), int(e[1]), int(e[2]), int(e[3]), e);
    });
    motion_item_ends();
}
void flat_box(u32 view, int x0, int y0, int x1, int y1, u32 colour, bool see_through, int deep) {
    if (!r32(view + 0x4c) || !room()) return;
    const Pinned here(low_menu(y0)); put(r32(view + 0x48) - u32(deep) * 4, {0xe1000200, 0, colour | (see_through ? 0x2a000000u : 0x28000000u), packed(x0, y0), packed(x1, y0), packed(x0, y1), packed(x1, y1)});
}

void add_text() {
    add("text", "draw_sprite_2d", at(0x80050300, 0x800504c0), picture_2d);
    add("text", "text_draw_core", at(0x80051278, 0x80051448), by_table<to::text_draw_core>);
    add("text", "message_box_draw", at(0x80050714, 0x800508e8), by_table<to::message_box_draw>);
    add("text", "view_draw_fade", at(0x800510d4, 0x800512a4), by_table<to::view_draw_fade>);
    add("text", "add_clip_window", at(0x800508a4, 0x80050a78), clip_window);
}
}

// For the other files: calls.h.
namespace atl::to {
u32 text_draw_core() {
    u32 a = r32(at(0x80096804, 0x80096b84)); const u32 view = r32(a); a += 4; if (!view || !r32(view + 0x4c) || !r32(Next)) return 0;
    const u32 file = r32(view + 0x28); if (!file || s32(r32(file + 4)) >= 0) return 0;
    enum { Lines = 2, Own = 4, Middle = 0x100 };        // centre each line; letters have their own widths; centre the first letter
    int most = 0x7fff, x = s16(r16(view + 0x30)), y = s16(r16(view + 0x32)), far = s16(r16(view + 0x34)), centre = s16(r16(view + 8)); u32 how = r16(view + 0x38), colour = r32(view + 0x3c);
    const int vx = s16(r16(view + 0x22)), vy = s16(r16(view + 0x24)); int sx = vx, sy = vy; const u32 font = find_picture(file, r32(view + 0x2c));
    int w = how & 1 ? r16(font + 12) : r8(view + 0x3a), h = how & 1 ? r16(font + 14) : r8(view + 0x3b); u32 string;
    for (;; ) {
        const u32 v = r32(a); a += 4; const u32 kind = v >> 24; const int n = s16(v); if (kind >= 0x80 || !kind) { string = v; break; }
        if (kind == 1) x = centre = n; else if (kind == 2) y = n; else if (kind == 3) far = n; else if (kind == 4) how = (how | (v & 0xffff)) & 0xffff;
        else if (kind == 5) { w = s8(v); h = s8(v >> 8); } else if (kind == 6) colour = (v & 0xffffff) | 0x2c000000; else if (kind == 8) most = n;
        else if (kind & 7) { const int k = v & 0xfff, l = v >> 12 & 0xfff; w = w * k >> 8; h = h * l >> 8; sx = vx * k >> 8; sy = vy * l >> 8; }
    }
    if (how & Middle) { x -= w / 2; y -= h / 2; }
    const int d = far < 0x100 ? -0x4000 : far - 0x4100, last = int(r16(view + 0x18)) - 1, deep = std::min(d * d >> 16, last); if (deep > 0x1000) return 0;
    const u32 slot = r32(view + 0x48) - u32(deep) * 4, t = pictures(file), pages = t + 0x14 + r32(t + 0x14), letters = r16(font + 8);
    auto page = [&](u8 c) { return pages + (letters + u8(c - 1)) * 16; };
    const bool small_font = r32(view + 0x2c) == SmallFont;
    u32 s = string, ahead = string; int done = 0;
    u32 what = r32(view + 0x2c) ^ view; for (u32 i = string; const u8 c = r8(i); ++i) what = (what ^ c) * 0x01000193; motion_item(what, float(x), float(y)); const struct Ends { ~Ends() { motion_item_ends(); } } ends;      // a text is known by its letters
    for (;;) {                                          // a line
        int at = x;
        if (how & Lines) {
            int wide = 0;
            for (u8 c; (c = r8(ahead++)) != 0 && c != '\n' && c != '\r' && c != 0xff;) {
                if (c == '\t') wide += w * 4; else if (c == ' ' || !(how & Own)) wide += w; else if (r16(page(c) + 12)) wide += 2 + r8(page(c) + 14) * 2;
            }
            at = centre - wide / 2;
        }
        for (;;) {                                      // a letter
            u8 c; if (done++ >= most || !(c = r8(s++))) { w16(view + 0x30, u16(x)); w16(view + 0x32, u16(y)); return 1; }
            if (c == '\t') { at += w * 4; continue; }
            if (c == '\n') { y += h; break; }
            if (c == '\r' || c == 0xff) break;
            int step = w;
            if (c != ' ') {
                if (!room()) return 1;
                const u32 g = page(c); if (small_font) for (int i = 0; i < 6; ++i) if (c == Pairs[i * 2]) prompt_letters(g, page(Pairs[i * 2 + 1]), i);
                if (r16(g + 12)) {
                    if (sx == 0x100 && sy == 0x100) plain(slot, g, font, (colour & 0xffffff) | 0x64000000, at, y);
                    else {
                        const int gw = r16(font + 12), gh = r16(font + 14), x0 = at * vx >> 8, y0 = y * vy >> 8; const float fx = at * vx / 256.0f, fy = y * vy / 256.0f, e[4] = {fx, fy, fx + gw * sx / 256.0f, fy + gh * sy / 256.0f};
                        sized(slot, g, font, colour, x0, y0, x0 + (gw * sx >> 8), y0 + (gh * sy >> 8), e);
                    }
                }
                if (how & Own) step = r8(g + 14) * 2 + 2;
            }
            at += step;
        }
    }
}
u32 message_box_draw() {
    if (!r8(at(0x80096024, 0x80096390)) || !room()) return 0;
    auto edge = [](int i) { return s32(r32(at(0x80096028, 0x80096394) + i * 4)) >> 10; };
    const int x0 = edge(0), y0 = edge(1), x1 = edge(2), y1 = edge(3); const u32 slot = r32(at(0x8008a33c, 0x8008a6ac)) - 4; const Pinned here(layered() ? message_place() : pin);
    put(slot, {0x48202020, packed(x0 - 1, y0 - 1), packed(x1, y0 - 1), packed(x1, y1), 0x55555555}); put(slot, {0x48202020, packed(x1, y1), packed(x0 - 1, y1), packed(x0 - 1, y0 - 1), 0x55555555});
    put(slot, {0xe1000200, 0, 0x2a000000, packed(x0, y0), packed(x1, y0), packed(x0, y1), packed(x1, y1)}); return 0;
}
u32 view_draw_fade(u32 a0) {
    const u32 view = a0, dark = r8(view + 0x1f), before = motion_wanted() ? motion_colour(view, dark * 0x10101) : 0; if (!r32(view + 0x4c) || !room() || (!dark && !before)) return 0;      // smooth: also the last way from dark to clear
    const u32 glow[4] = {before, before, before, before};
    put(r32(r32(View) + 0x44), {0xe1000240, 0, dark * 0x10101 | 0x62000000, 0, at(0x00f00200, 0x01000200)}, {nullptr, 0, rec::Flat, nullptr, 0, motion_wanted() ? glow : nullptr}); return 0;       // the whole screen, taller in Europe
}
}
