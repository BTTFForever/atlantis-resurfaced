// Draws characters and objects. Each mesh keeps its triangles ready as packets (colours, texture); only corners and depth change per picture.
#include "motion.h"
#include "calls.h"
#include "actors.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

namespace atl {
namespace {
struct Point : Seen { Seen was{}; };                    // a corner, and where it was a step ago
std::vector<Point> shared(0x2000);                      // corners that neighbouring bones share, by the console's address for them
constexpr int Nearer = 16;                              // things win against the level by this much: feet a little in the floor, a hand in the wall. The console went by whole polygons there

void strips(u32 mesh, u32 packet, s32 frame, bool jointed) {
    Camera cam; motion_fine(cam); const u32 slots = r32(0x1f800024); const int most = r16(0x1f800028), bias = s16(r16(0x1f80002c)) + s8(r8(mesh + 0x20)) * 4, shift = r8(mesh + 0x1c);
    const float third = (cpu->gte_ctrl[29] & 0xffff) / 4096.0f; const int surface = jointed ? s16(r16(0x1f800030)) : 0;
    u32 v = mesh + 12 + r32(mesh + 12); if (frame) v += u32(std::min<s32>(frame, r8(mesh + 0x21) - 1)) * r16(mesh + 0x22) * 4;
    const Past* past = motion_past(mesh, cam, frame); const bool smooth = motion_wanted(); s32 back = 0;       // back: from a corner to the same one in the flip-book picture before
    if (past && past->frame != frame) { const int most = r8(mesh + 0x21) - 1; back = (std::min<s32>(past->frame, most) - std::min<s32>(frame, most)) * r16(mesh + 0x22) * 4; }
    const u32 store = jointed ? r32(0x1f80003c) : 0; u32 next = store + (jointed ? r16(mesh + 0x1e) * 8 : 0);
    auto at = [&](u32 a) -> Point& { return shared[(a >> 3) & 0x1fff]; };
    auto see = [&](u32 where) {
        const u32 w = r32(where); const s32 x = s32(s32(w) >> 2 << 22) >> shift, y = s32(w << 10) >> shift, z = s32(w) >> shift; const bool share = jointed && (w & 2);
        if (share && s16(x) == 0x1ff && s16(y) == 0x1ff) return at(store + (z & 0xfffe) * 4);
        const Seen s = cam.see(s16(x), s16(y), s16(z)); Point p{s}; if (smooth) { if (past) { const u32 q = back ? r32(where + u32(back)) : w; p.was = past->cam.see(s16(s32(s32(q) >> 2 << 22) >> shift), s16(s32(q << 10) >> shift), s16(s32(q) >> shift)); } else p.was = motion_still(s); }
        if (share) { at(next) = p; next += 8; } return p;
    };
    const u32 start = packet;
    for (u32 w; (w = r32(v)) != 0xffffffff;) {
        bool wind = w & 1; Point c[3] = {see(v), see(v + 4)}; v += 8;
        for (;;) {
            w = r32(v); c[2] = see(v); v += 4; w32(packet, 0); const u8 kind = r8(packet + 0x1f);
            const bool shows = (kind & 2) || negative(c[0], c[1], c[2]) == wind, showed = smooth && ((kind & 2) || negative(c[0].was, c[1].was, c[2].was) == wind);      // showed: at the start of this step
            if (shows || showed) {
                const auto place = [&](float a, float b, float d) { const int z = int(float(depth(a) + depth(b) + depth(d)) * third) + bias; return z > 0 ? place_in(slots, z, jointed ? 8 : 0x18, most) : 0; };
                u32 slot = place(c[0].z, c[1].z, c[2].z); const bool gone = !shows || !slot; if (!slot && showed) slot = place(c[0].was.z, c[1].was.z, c[2].was.z);      // gone: turned away, or went past the camera
                if (slot && (!gone || showed)) {
                    Point p[3] = {c[0], c[1], c[2]}; if (surface) for (Point& q : p) for (Seen* s : {static_cast<Seen*>(&q), &q.was}) if (s->z > 0 && s->y > (surface + 1) * s->z) s->y = (surface + 1) * s->z;   // cut off at the water
                    const u32 first = packet + (kind & 1 ? 8 : 16), step = kind & 1 ? 12 : 8; Seen f[3];
                    for (int i = 0; i < 3; ++i) { u32 xy = pixel(p[i]); if (surface && s16(xy >> 16) > surface) xy = (xy & 0xffff) | u32(surface) << 16; if (!gone) w32(first + i * step, xy); f[i] = p[i]; }
                    const Seen before[3] = {p[0].was, p[1].was, p[2].was}; put_mesh(slot, packet, kind & 1 ? 9 : 8, {f, 3, rec::Deep | rec::Small | (shows == showed || !smooth ? 0u : u32(rec::OneSided)) | (wind ? u32(rec::Wind) : 0u) | (gone ? u32(rec::Gone) : 0u), before, bias - Nearer, nullptr, (packet - start) / 40});
                }
            }
            packet += 40; if (w & 1) c[0] = c[2]; else { c[0] = c[1]; c[1] = c[2]; wind = !wind; }
            if (jointed ? r32(v) == 0xffffffff : (w & 2) != 0) break;
        }
        if (jointed) v += 4;
    }
}

// Flat pieces that always face the camera, given as finished polygons.
u32 facing(u32 mesh, u32 packet) {
    Camera cam; motion_fine(cam); const Past* past = motion_past(mesh, cam); const bool smooth = motion_wanted(); const u32 slots = r32(0x1f800024), base = r32(0x1f800008); const int bias = s16(r16(0x1f80002c)); const u32 textures = base + r32(base + 0x18), pages = textures + 0x14 + r32(textures + 0x14);
    auto see = [&](u32 a) { const u32 xy = r32(a + 4); Point p{cam.see(s16(xy), s16(xy >> 16), s16(r32(a)))}; if (smooth) p.was = past ? past->cam.see(s16(xy), s16(xy >> 16), s16(r32(a))) : motion_still(p); return p; };
    const u32 start = packet; for (u32 v = mesh + 12 + r32(mesh + 12); r32(v) != 0xffffffff; v += 4) {
        Point c[3] = {see(v), see(v + 16)};
        for (v += 32; r32(v) != 0xffffffff; v += 16, packet += 40, c[0] = c[1], c[1] = c[2]) {
            c[2] = see(v); for (int i = 0; i < 3; ++i) w32(packet + 4 + i * 12, r32(v - 32 + i * 16 + 8));
            const u32 t = pages + (r16(textures + (r8(v + 12) - 1) * 0x18 + 0x26) + r8(v + 13)) * 16; if (!r16(t + 12)) continue;
            Seen f[3];
            for (int i = 0; i < 3; ++i) { w16(packet + 12 + i * 12, r16(v - 32 + i * 16 + 14) | r16(t)); w32(packet + 8 + i * 12, pixel(c[i])); f[i] = c[i]; }
            w16(packet + 14, r16(t + 12)); w16(packet + 26, r16(t + 2));
            const int z = depth(c[2].z) + bias; if (const u32 slot = z > 0 ? place_in(slots, z, 0, 0x1000) : 0) { const Seen before[3] = {c[0].was, c[1].was, c[2].was}; put_mesh(slot, packet, 9, {f, 3, rec::Deep | rec::Small, before, bias - Nearer, nullptr, (packet - start) / 40}); }
        }
    }
    return packet;
}

template <bool Jointed> u32 mesh_strips() {
    const u32 mesh = arg(0), packet = arg(1); const s32 frame = s32(arg(2)); strips(mesh, packet, frame, Jointed); return 0;
}
}

void add_models() {
    add("models", "mesh_draw_strips", at(0x8004b0b4, 0x8004b274), mesh_strips<false>);
    add("models", "mesh_draw_strips_skinned", at(0x8004b304, 0x8004b4c4), mesh_strips<true>);
    add("models", "mesh_draw_sprites", at(0x8004e914, 0x8004ead4), by_table<to::mesh_draw_sprites>);
}
}

// For the other files: calls.h.
namespace atl::to {
u32 mesh_draw_sprites(u32 a0, u32 a1) {
    const u32 mesh = a0, packet = a1; if (!packet) return 0;
    if (r16(mesh + 6)) { actors::draw_picture(mesh); return r32(Next); }               // a picture made of upright squares
    return facing(mesh, packet);
}
}
