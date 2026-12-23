// The pause screen's background: our own last picture, grey and tinted, at our resolution. The console read its picture back from the graphics
// chip, turned it into 256 greys and sent it back in strips.
#include "draw.h"

namespace atl {
namespace {
constexpr u32 Buffer = at(0x800964c8, 0x8009684c), Drawing = at(0x8008a2a0, 0x8008a610), Later = at(0x8008a2f0, 0x8008a660), Tints = at(0x800961a4, 0x80096510);   // which of the two screen buffers; pointers to the drawing settings of the first two views

u32 grab() {
    const bool second = r8(Buffer) != 0;
    const rec::Rect r{0, s16(second ? 0 : 256), 512, 256}; pass_on(rec::Keep, &r, sizeof r);
    const struct { rec::Rect r; s16 x, y; } c{{0, s16(second ? 256 : 0), 512, 240}, 0, s16(second ? 0 : 256)}; pass_on(rec::Copy, &c, sizeof c); return 0;   // both buffers show the same from here on
}
u32 background() {
    world_drawn = true; const u32 other = r8(Buffer) == 0, tint = Tints + arg(0) * 3;
    w8(r32(Later) + other * 0x5c + 0x18, 0); guest(at(0x8006c32c, 0x8006c628), r32(Drawing) + other * 0x5c);
    const struct { s16 x, y; u32 colour; } k{0, s16(other * 256), r8(tint) | u32(r8(tint + 1)) << 8 | u32(r8(tint + 2)) << 16}; pass_on(rec::Kept, &k, sizeof k); return 0;
}
}
void add_pause() {
    add("pause", "pause_grab_screen", at(0x8005b180, 0x8005b430), grab);
    add("pause", "pause_draw_background", at(0x8005b320, 0x8005b5d0), background);
}
}
