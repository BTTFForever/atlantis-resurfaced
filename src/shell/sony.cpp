// The few things the game still asks of Sony's library. They are added last, so everything the game code has of its own goes first.
#include "../native/native.h"
#include "shell.h"
#include <algorithm>
#include <cstdio>
#include <string>
namespace atl {
namespace {
u32 nothing() { return 0; }
u32 one() { return 1; }
u32 vsync() { return shell::wait_for_refresh(s32(arg(0))); }
s32 s(u32 a) { return s16(r16(a)); }
u32 corner(u32 command, s32 x, s32 y) { return command | u32(std::clamp(y, 0, 511)) << 10 | u32(std::clamp(x, 0, 1023)); }
u32 fill_draw_env(u32 to, u32 e) {                      // a packet of drawing settings from the game's description of them
    const s32 x = s(e), y = s(e + 2), w = s(e + 4), h = s(e + 6); u32 n = 6;
    w32(to + 4, corner(0xe3000000, x, y)); w32(to + 8, corner(0xe4000000, s16(x + w - 1), s16(y + h - 1))); w32(to + 12, 0xe5000000 | (r16(e + 10) & 0x7ff) << 11 | (r16(e + 8) & 0x7ff));
    w32(to + 16, 0xe1000000 | (r8(e + 0x16) ? 0x200 : 0) | (r8(e + 0x17) ? 0x400 : 0) | (r16(e + 0x14) & 0x9ff));
    w32(to + 20, 0xe2000000 | u32(r8(e + 14) >> 3) << 15 | u32(r8(e + 12) >> 3) << 10 | (u32(-s(e + 18)) & 255) >> 3 << 5 | (u32(-s(e + 16)) & 255) >> 3); w32(to + 24, 0xe6000000);
    if (r8(e + 0x18)) {                                 // and a rectangle that clears the area
        w32(to + 28, 0x60000000 | u32(r8(e + 0x1b)) << 16 | u32(r8(e + 0x1a)) << 8 | r8(e + 0x19)); w32(to + 32, u32(u16(y - s(e + 10))) << 16 | u16(x - s(e + 8)));
        w32(to + 36, u32(std::clamp(h, 0, 511)) << 16 | u32(std::clamp(w, 0, 1023))); n = 9;
    }
    w8(to + 3, n); return 0;
}
u32 set_draw_env() { return fill_draw_env(arg(0), arg(1)); }
u32 put_draw_env() { const u32 e = arg(0); fill_draw_env(e + 0x1c, e); w32(e + 0x1c, r32(e + 0x1c) | 0xffffff); return e; }
u32 set_display_env() {
    const u32 e = arg(0); w16(e, arg(1)); w16(e + 2, arg(2)); w16(e + 4, arg(3)); w16(e + 6, r32(cpu->gpr[29] + 16)); for (u32 i = 8; i < 20; i += 2) w16(e + i, 0); return e; }
u32 start_vector_unit() { u32* c = cpu->gte_ctrl; c[24] = c[25] = 0; c[26] = 1000; c[27] = 0xffffef9e; c[28] = 0x1400000; c[29] = 0x155; c[30] = 0x100; return 0; }
u32 fill_memory() { const u32 to = arg(0), n = arg(2); for (u32 i = 0; i < n; ++i) w8(to + i, arg(1)); return to; }
u32 clear_memory() { for (u32 i = 0; i < arg(1); ++i) w8(arg(0) + i, 0); return arg(0); }
u32 copy_memory() { for (u32 i = 0; i < arg(2); ++i) w8(arg(0) + i, r8(arg(1) + i)); return arg(0); }
u32 print_text() {                                      // sprintf: letters, whole numbers and text
    std::string out; u32 next = 2; const auto value = [&] { const u32 n = next++; return n < 4 ? arg(int(n)) : r32(cpu->gpr[29] + n * 4); };
    for (u32 a = arg(1); r8(a); ++a) {
        if (r8(a) != '%') { out += char(r8(a)); continue; }
        std::string how = "%"; char c; while ((c = char(r8(++a))) && std::string("-+ #0123456789.").find(c) != std::string::npos) how += c;
        while (c == 'l' || c == 'h') c = char(r8(++a));
        char b[64] = "";
        if (!c) break;
        if (c == 's') { std::string t; for (u32 p = value(); r8(p); ++p) t += char(r8(p)); if (how == "%") out += t; else { const int n = std::snprintf(nullptr, 0, (how + "s").c_str(), t.c_str()); std::string w(size_t(n) + 1, 0); std::snprintf(w.data(), w.size(), (how + "s").c_str(), t.c_str()); w.pop_back(); out += w; } }
        else if (c == 'c') out += char(value());
        else if (std::string("diuxX").find(c) != std::string::npos) { std::snprintf(b, sizeof b, (how + c).c_str(), value()); out += b; }
        else out += c;
    }
    copy_in(arg(0), out.c_str(), u32(out.size()) + 1); return u32(out.size());
}
u32 card_done() {                                       // how the last card work went: card.cpp has always finished it already
    constexpr u32 v = at(0x8009d270, 0x8009d5f0), busy = v + 0x10, finished = v + 0x18; const u32 what = arg(1), result = arg(2);
    if (!r32(finished)) { if (!r32(busy)) return u32(-1); if (what) w32(what, r32(busy)); if (result) w32(result, r32(v + 0x14)); return 0; }
    if (result) w32(result, r32(v + 4)); if (what) w32(what, r32(v)); w32(finished, 0); return 1;
}
u32 store_image() {                                     // from picture memory to the game's
    const s32 x = s(arg(0)), y = s(arg(0) + 2), w = s(arg(0) + 4), h = s(arg(0) + 6); const u16* from = shell::pictures; u32 to = arg(1);
    for (s32 j = 0; j < h; ++j) for (s32 i = 0; i < w; ++i, to += 2) w16(to, from[((y + j) & 511) * 1024 + ((x + i) & 1023)]);
    return 0;
}
}
void add_sony() {
    const auto f = [](const char* name, u32 usa, u32 eu, Fn fn) { add("sony", name, at(usa, eu), fn); };
    f("VSync", 0x8006fd98, 0x80070094, vsync); f("ResetGraph", 0x8006bbc0, 0x8006bebc, nothing); f("SetGraphDebug", 0x8006bd34, 0x8006c030, nothing);
    f("SetVideoMode", 0x80070a20, 0x80070d4c, nothing); f("ResetCallback", 0x8006ffc8, 0x800702c4, nothing); f("CdInit", 0x8007d568, 0x8007d894, one); f("CdReadyCallback", 0x8007fbf0, 0x8007ff1c, nothing);
    f("SetDrawEnv", 0x8006c8e4, 0x8006cbe0, set_draw_env); f("PutDrawEnv", 0x8006c32c, 0x8006c628, put_draw_env); f("SetDefDispEnv", 0x8006e204, 0x8006e500, set_display_env);
    f("StoreImage", 0x8006c09c, 0x8006c398, store_image); f("InitGeom", 0x8006e2ac, 0x8006e5a8, start_vector_unit); f("FlushCache", 0x8006fd38, 0x80070034, nothing);
    f("memset", 0x8007c744, 0x8007ca70, fill_memory); f("bzero", 0x8008342c, 0x80083758, clear_memory); f("memcpy", 0x8007c734, 0x8007ca60, copy_memory); f("sprintf", 0x8007c764, 0x8007ca90, print_text);
    f("MemCardSync", 0x80081bb8, 0x80081ee4, card_done);
}
}
