// Draws the level's meshes (sections, and rigid objects made the same way) natively: reads the game's mesh data, works out every corner in full
// precision and hands whole 3D faces to our renderer. Replaces draw_near_mesh, draw_subdivided_poly, draw_poly_layers and draw_far_mesh.
//   ATLANTIS_DISTANCE=original   instead of the "distance" line in settings.ini: full (default) or original
// The console saved work in the distance: half-size textures, level sections fading into plain colours, simpler model parts. Full draws everything
// as it is close by.
#include "menu.h"
#include "motion.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace atl {
bool full_detail() { static int seen = -1; static bool wanted; if (seen != settings_version) { seen = settings_version; wanted = setting("distance", "ATLANTIS_DISTANCE") != "original"; } return wanted; }
namespace {
// What the strips' flag bits mean (upper half of a corner's second word; the last corner of a polygon carries them).
enum : u32 { SlowSplit = 1, NeverSplit = 2, InfoSize = 0x3c, Drawn = 0x40, Layers = 0x80, FourCorners = 0x100, StripEnd = 0x200, MeshEnd = 0x400, LongInfo = 0x2000, Swap = 0x2000, BothSides = 0x4000 };

struct Corner { float x, y, z; u32 colour; int u, v; u32 fog = 0; float amount = 0; Seen was{}; u32 old = 0; float old_amount = 0; };  // x and y on the screen times z, as in rec::FaceCorner
struct Eye : Camera {
    const Past* past = nullptr; const bool smooth = motion_wanted(); std::vector<s16>* corners = nullptr; mutable size_t n = 0; mutable std::vector<u32> colours; u32 first = 0;      // corners: of a mesh that moves by itself, in the order they come; colours: by the corner's place in the mesh, from "first" on
    Corner see(u32 a) const {
        const u32 xy = r32(a); const s16 q[3] = {s16(xy), s16(xy >> 16), s16(r32(a + 4))}; const Seen s = Camera::see(q[0], q[1], q[2]); Corner c{s.x, s.y, s.z, r32(a + 8), 0, 0}; if (!smooth) return c; const size_t k = (a - first) / 12; if (k >= colours.size()) colours.resize(k + 1, None); colours[k] = c.colour; c.old = past && k < past->colours.size() && past->colours[k] != None ? past->colours[k] : c.colour;
        const s16* o = q; if (corners) { corners->insert(corners->end(), q, q + 3); if (past && n + 3 <= past->corners.size()) o = &past->corners[n]; n += 3; }
        c.was = past ? past->cam.see(o[0], o[1], o[2]) : motion_still(s); return c;
    }
    static constexpr u32 None = 0x1000000;              // no colour: its top byte is never 1
    void start(u32 mesh, u32 from, std::vector<s16>& store) {      // a mesh begins: where was it, and does it move by itself? from: its first corner
        n = 0; first = from; colours.clear(); corners = nullptr; past = nullptr; if (!smooth) return;
        if (motion_waves(mesh)) { store.clear(); corners = &store; }
        past = motion_past(mesh, *this);
    }
    void end(u32 mesh) { if (smooth) motion_corners(mesh, corners, colours); }
    template <class P> bool outside(const P* c, int n) const {        // all beyond the same edge of the picture, with some room
        int l = 0, r = 0, u = 0, d = 0, b = 0;
        for (int i = 0; i < n; ++i) { const float z = std::max(c[i].z, 0.0f); l += c[i].x < -(16 + side) * z; r += c[i].x > (2 * ox + 16 + side) * z; u += c[i].y < -(16 + above) * z; d += c[i].y > (2 * oy + 16 + above) * z; b += c[i].z <= 0; }
        return l == n || r == n || u == n || d == n || b == n;
    }
};
bool shows(const Corner* c, int n, bool wind, bool both) {
    return both || (n == 4 ? negative(c[0], c[1], c[2]) == wind || negative(c[1], c[2], c[3]) != wind : negative(c[0], c[1], c[2]) != wind);
}
int depth(float z) { return z <= 0 ? 0 : z >= 65535 ? 65535 : int(z); }
int clamp8(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }
u32 wide(u16 c) { return (c & 0x1fu) << 3 | (c & 0x3e0u) << 6 | u32(c >> 10) << 19; }          // 15-bit colour to 24
u32 toward(u32 colour, u16 fog, int amount) {           // amount 0 to 4096
    const int to[3] = {(fog & 31) << 3, (fog >> 5 & 31) << 3, (fog >> 10 & 31) << 3}; u32 out = colour & 0xff000000;
    for (int k = 0; k < 3; ++k) { const int c = colour >> (8 * k) & 255; out |= u32(clamp8(c + (((to[k] - c) * amount) >> 12))) << (8 * k); }
    return out;
}
Corner halfway(const Corner& a, const Corner& b) {
    return {(a.x + b.x) / 2, (a.y + b.y) / 2, (a.z + b.z) / 2, ((a.colour & 0xfefefe) + (b.colour & 0xfefefe)) >> 1, (a.u + b.u) >> 1, (a.v + b.v) >> 1, ((a.fog & 0xfefefe) + (b.fog & 0xfefefe)) >> 1, (a.amount + b.amount) / 2, {(a.was.x + b.was.x) / 2, (a.was.y + b.was.y) / 2, (a.was.z + b.was.z) / 2}, ((a.old & 0xfefefe) + (b.old & 0xfefefe)) >> 1, (a.old_amount + b.old_amount) / 2};
}

int own_near = 0;                                       // where the current section's plain version takes over on the console
struct Material { u32 page, palette, code; int u, v; u8 limits[4] = {}; };  // page: Sony's texture page bits; u, v: where the texture starts in it
struct Level {
    Eye cam; std::vector<s16> waves; const u32 slots = r32(0x1f800024); const int near_end = r16(0x1f800050), far_end = r16(0x1f800052) >> 1;
    u32 out, textures = 0, pages = 0;
    const bool full = full_detail();                    // then fog starts where the console's did and is complete at the end of the view, over full textures
    const float fog_start = float(std::min(own_near, far_end) - 0x600), fog_length = std::max(1024.0f, far_end - fog_start);
    explicit Level(u32 memory) : out(memory) { motion_fine(cam); }

    u32 extra = 0;                                      // more flags for the faces drawn now, from seen()
    // Is this shape seen, or was it at the start of this step? near: how far away it has to be
    bool seen(const Corner* c, int n, bool wind, bool both, float near = -1e9f) {
        const bool faces = shows(c, n, wind, both), now = faces && float(depth(most(c, n))) > near; extra = 0; if (!cam.smooth) return now;
        Corner w[4]; for (int i = 0; i < n; ++i) { w[i].x = c[i].was.x; w[i].y = c[i].was.y; w[i].z = c[i].was.z; }
        const bool faced = shows(w, n, wind, both);
        if (faces != faced) extra = rec::OneSided | ((n == 4) == wind ? rec::Wind : 0);       // turns in this step: the reader finds out when
        if (!now) extra |= rec::Gone;
        return now || (faced && float(depth(most(w, n))) > near);
    }
    void face(const Corner* c, int n, const Material& m, bool textured, int z, int push) {
        const int d = z - 0x4000, slot = d * d >> 16; if (slot > 0x1000) return;
        Seen was[4]; Tone tone[4]; for (int i = 0; i < n; ++i) { was[i] = c[i].was; tone[i] = {c[i].old & 0xffffff, c[i].old_amount}; }
        if (cam.outside(c, n) && (!cam.smooth || cam.outside(was, n))) return;
        rec::Face f{}; f.count = u16(n); f.page = u16(m.page & 0x1ff); f.palette = u16(m.palette); f.flags = u16((textured ? rec::Textured : rec::NoPage) | (m.code & 2 ? rec::SeeThrough : 0) | (textured && m.code & 1 ? rec::Raw : 0) | rec::Deep | extra); f.push = float(push);
        for (int i = 0; i < n; ++i) f.c[i] = {c[i].x, c[i].y, c[i].z, c[i].colour & 0xffffff, u16((c[i].u + m.u) & 255), u16((c[i].v + m.v) & 255), c[i].fog, c[i].amount};
        f.u0 = m.limits[0]; f.v0 = m.limits[1]; f.u1 = m.limits[2]; f.v1 = m.limits[3];
        out = put_face(f, slots - u32(slot) * 4, out, was, tone);
    }
    u32 texture(u32 n) const { if (n & 0x80) n = r16(textures + ((n & 0x7f) - 1) * 0x18 + 0x26); return pages + n * 16; }
    static void coordinates(Corner* c, int n, u32 at) { for (int i = 0; i < n; ++i) { c[i].u = r8(at + i * 2); c[i].v = r8(at + i * 2 + 1); } }
    static float most(const Corner* c, int n) { float z = c[0].z; for (int i = 1; i < n; ++i) z = std::max(z, c[i].z); return z; }

    // Near the camera a polygon is drawn in parts, each with its own place in the depth list. The console also needed that against warping;
    // ours only keeps the drawing order the same.
    void parts(const Corner* c, int n, const Material& m, int bias, bool wind, bool both, int again) {
        Corner p[4][4];
        if (n == 4) {
            const Corner mid = halfway(c[1], c[2]), ab = halfway(c[0], c[1]), ac = halfway(c[2], c[0]), cd = halfway(c[3], c[2]), bd = halfway(c[1], c[3]);
            const Corner q[4][4] = {{c[0], ab, ac, mid}, {ab, c[1], mid, bd}, {ac, mid, c[2], cd}, {mid, bd, cd, c[3]}}; std::copy(&q[0][0], &q[0][0] + 16, &p[0][0]);
        } else {
            const Corner ab = halfway(c[0], c[1]), bc = halfway(c[1], c[2]), ca = halfway(c[2], c[0]);
            const Corner q[4][3] = {{c[0], ab, ca}, {c[2], ca, bc}, {c[1], bc, ab}, {ab, bc, ca}}; for (int i = 0; i < 4; ++i) std::copy(q[i], q[i] + 3, p[i]);
        }
        for (auto& q : p) {
            if (again) { parts(q, n, m, bias, wind, both, again - 1); continue; }
            if (seen(q, n, wind, both, 0x30)) face(q, n, m, true, depth(most(q, n)) + bias, bias);
        }
    }

    void near_polygon(Corner* c, int n, u32 flags, bool wind, u32 info, u32 fog, bool fogged) {
        if (!(flags & Drawn)) return;
        float a = c[0].z, b = a; for (int i = 1; i < n; ++i) { a = std::min(a, c[i].z); b = std::max(b, c[i].z); }
        const int nearest = depth(a), farthest = depth(b); if (nearest > near_end) return;
        const bool split = nearest < 0x300 >> (flags & SlowSplit); if (split && farthest <= 0x2f && (!cam.smooth || std::none_of(c, c + n, [](const Corner& q) { return q.was.z > 0x2f; }))) return;
        const bool both = flags & BothSides; const u32 look = r32(info + 8); const u32 end = info + (flags & InfoSize ? (flags & InfoSize) + 8 : 0);
        const u32 layers = info + (flags & LongInfo ? 0x1c : 0x14); const int order = s8(look) * 4 + s16(r16(0x1f800034 + (look >> 15 & 6)));
        if (full && fogged) for (int i = 0; i < n; ++i) { c[i].fog = wide(r16(fog + i * 2)); c[i].amount = (c[i].z - fog_start) / fog_length; c[i].old_amount = (c[i].was.z - fog_start) / fog_length; }
        coordinates(c, n, info); const u32 code = c[0].colour >> 24;
        if (split && !(flags & NeverSplit)) near_parts(c, n, flags, wind, both, look, std::max(order, 0), code, layers, end, nearest);
        else if (seen(c, n, wind, both)) whole(c, n, flags, look, order, code, layers, end, farthest, fog, fogged);
    }

    static u32 fading(u32 colour, float z) { if (z >= 0x140) return colour; const int k = std::max(0, (depth(z) - 0xc0) * 32); u32 q = colour & 0xff000000; for (int j = 0; j < 24; j += 8) q |= ((colour >> j & 255) * u32(k) >> 12) << j; return q; }
    void near_parts(Corner* c, int n, u32 flags, bool wind, bool both, u32 look, int order, u32 code, u32 layer, u32 end, int nearest) {
        u32 id = look >> 24, blend = look >> 16 & 255; const u32 t = texture(id); u32 e = r32(t);
        Material m{(e >> 16) | (blend & 0x60), r16(t + 12), code, int(e & 255), int(e >> 8 & 255)};
        for (;;) {
            if ((blend & 0x21) == 0x21 && nearest < 0x140)       // see-through things fade out right in front of the camera
                for (int i = 0; i < n; ++i) { c[i].colour = fading(c[i].colour, c[i].z); if (cam.smooth) c[i].old = fading(c[i].old, c[i].was.z); }
            int least[2] = {255, 255}, most_[2] = {0, 0}; for (int i = 0; i < n; ++i) { least[0] = std::min(least[0], c[i].u); least[1] = std::min(least[1], c[i].v); most_[0] = std::max(most_[0], c[i].u); most_[1] = std::max(most_[1], c[i].v); }
            m.limits[0] = u8(least[0] + m.u); m.limits[1] = u8(least[1] + m.v); m.limits[2] = u8(most_[0] + m.u); m.limits[3] = u8(most_[1] + m.v);      // of the whole polygon: its parts must meet
            parts(c, n, m, order, wind, both, !(flags & SlowSplit) && nearest < 0x100);
            if (layer >= end) return;
            const u8 kind = r8(layer); if (!(kind & 3)) return;
            for (int i = 0; i < n; ++i) c[i].colour = c[i].old = wide(r16(layer + 2 + i * 2)) | 0x40404;
            m.code = r8(layer + 1);
            if (kind & 2) { m.palette = r16(at(0x80096ac8, 0x80096e48)); m.page += 0x20; layer += 12; continue; }
            coordinates(c, n, layer + 10); id = r8(layer + 19); blend = r8(layer + 18); const u32 q = texture(id); e = r32(q);
            m = {(e >> 16) | (blend & 0x60), r16(q + 12), m.code, int(e & 255), int(e >> 8 & 255)}; layer += 0x14;
        }
    }

    void whole(Corner* c, int n, u32 flags, u32 look, int order, u32 code, u32 layer, u32 end, int farthest, u32 fog, bool fogged) {
        const int away = farthest - near_end, step = (away >= 0 ? away / 96 : -((-away + 95) / 96)) + 16; int shade = 0;   // sixteen steps of fog, kept as sixteen palettes
        auto amount = [&](int i) { return std::min(0x1000, (depth(c[i].z) - near_end + 0x600) * 4); };
        if (step >= 1 && fogged && !full) {
            shade = std::min(step, 15) * 0x40;
            for (int i = 0; i < n; ++i) c[i].colour = c[i].old = std::min(0xffffffu, toward(c[i].colour & 0xf8f8f8, r16(fog + i * 2), std::max(0, amount(i)) & ~0x7f) + 0x40404);
        }
        const u32 id = look >> 24; int half = 0; if (!id) shade = 0; else if (farthest > 0x480 && !full) half = 1;   // the smaller copy of the texture
        const u32 t = texture(id), e = r32(t + half * 4); Material m{(e >> 16) | (look >> 16 & 0x60), u32(r16(t + 12)) + shade, code, int(e & 255), int(e >> 8 & 255)};
        for (int i = 0; i < n; ++i) { c[i].u >>= half; c[i].v >>= half; }
        const int z = std::max(farthest + order, 0); face(c, n, m, true, z, order);
        if (!(flags & Layers)) return;
        while (layer < end) {
            const u8 kind = r8(layer); if (!(kind & 3)) return;
            u32 next = layer + 12;
            if (kind & 2) { m.palette = r16(at(0x80096ac8, 0x80096e48)); m.page += 0x20; }
            else {
                const u32 q = texture(r8(layer + 19)), f = r32(q); m.page = (f >> 16) | (r8(layer + 18) & 0x60); m.palette = r16(q + 12) + shade; m.u = f & 255; m.v = f >> 8 & 255;
                coordinates(c, n, layer + 10); next = layer + 0x14;
            }
            m.code = r8(layer + 1); const int skip = shade && n == 3 ? 1 : 0;   // with fog, the console's code takes a triangle's colours one place further on
            for (int i = 0; i < n; ++i) { const u32 own = wide(r16(layer + 2 + (i + skip) * 2)); c[i].colour = c[i].old = shade ? toward(own, r16(fog + i * 2), amount(i)) : own | 0x40404; }
            face(c, n, m, true, z, order); layer = next;
        }
    }

    void near_mesh(u32 mesh) {
        textures = r32(0x1f800008); textures += r32(textures + 0x18); pages = textures + 0x14 + r32(textures + 0x14);
        for (; mesh; mesh = r32(mesh + 0x24)) {
            u32 v = mesh + 12 + r32(mesh + 12); cam.start(mesh, v, waves); const bool fogged = r32(mesh) & 0x400; u32 info = mesh + 8 + r32(mesh + 8), fog = mesh + 0x22 + r32(mesh + 0x20);
            for (u32 flags = 0; !(flags & MeshEnd);) {
                bool wind = r32(v + 4) >> 31; Corner c[4] = {cam.see(v), cam.see(v + 12)}; v += 24;
                do {
                    c[2] = cam.see(v); flags = r16(v + 6); v += 12; Corner d[4];
                    if (flags & FourCorners) {
                        c[3] = cam.see(v); flags = r16(v + 6) | FourCorners; v += 12;
                        std::copy(c, c + 4, d); near_polygon(d, 4, flags, wind, info, fog, fogged); c[0] = c[2]; c[1] = c[3]; fog += 4;
                    } else { wind = !wind; std::copy(c, c + 3, d); near_polygon(d, 3, flags, wind, info, fog, fogged); c[0] = c[1]; c[1] = c[2]; fog += 2; }
                    if (flags & InfoSize) info += (flags & InfoSize) + 8;
                } while (!(flags & StripEnd));
                fog += 4;
            }
            cam.end(mesh);
        }
    }

    void far_mesh(u32 mesh) {                           // distant: plain colours
        for (; mesh; mesh = r32(mesh + 0x28)) {
            u32 v = mesh + 16 + r32(mesh + 16); cam.start(mesh, v, waves); const int from = full && !(r32(mesh) & 4) ? own_near : near_end;   // some have no textured version
            for (u32 flags = 0; !(flags & MeshEnd);) {
                bool wind = r32(v + 4) >> 31; Corner c[4] = {cam.see(v), cam.see(v + 12)}; v += 24;
                do {
                    c[2] = cam.see(v); flags = r16(v + 6); v += 12; wind = !wind; int n = 3;
                    if (seen(c, 3, wind, flags & BothSides)) {
                        const int z = depth(most(c, 3));
                        if (z >= from && z <= far_end && (cam.smooth || !cam.outside(c, 3))) {
                            if (flags & FourCorners && !(extra & rec::Gone)) { c[3] = cam.see(v); flags = r16(v + 6); v += 12; n = 4; wind = !wind; }
                            face(c, n, {0, 0, c[0].colour >> 24, 0, 0}, false, z + 0x20, 0x20);
                        }
                    }
                    c[0] = c[n - 2]; c[1] = c[n - 1]; if (flags & Swap) { std::swap(c[0], c[1]); wind = !wind; }
                } while (!(flags & StripEnd));
            }
            cam.end(mesh);
        }
    }
};

u32 run(void (Level::*draw)(u32)) {
    Level l(arg(1)); (l.*draw)(arg(0)); return l.out;
}
// A level section's table entry: at 6 twice the distance it is drawn to, at 8 where its plain version takes over. While the game draws, the
// second is moved out to the first, so that the textured version is chosen all the way.
struct Far {
    static constexpr int Most = 128; static inline u32 now_where[Most]; static inline u16 now_was[Most]; static inline int now_n = 0; int first = now_n;
    Far() {
        const u32 level = r32(at(0x800967a4, 0x80096b24)); if (!level || !full_detail()) return;
        const int sections = std::min<int>(r16(level), Most); const u32 table = level + 8 + r32(level + 8);
        for (int i = 0; i < sections; ++i) {
            const u32 a = table + r16(level + u32(i) * 0x1c + 0x38) * 0x20 + 8; const u16 end = r16(a - 2) >> 1; if (r16(a) >= end) continue;
            if (now_n == Most) break;
            now_where[now_n] = a; now_was[now_n++] = r16(a); w16(a, end);
        }
    }
    ~Far() { while (now_n > first) { --now_n; w16(now_where[now_n], now_was[now_n]); } }
};
bool widening = false;
u32 section_zone() {
    const u32 v = wrapped(); if (!v || !full_detail()) return v;
    int own = r16(v + 8); for (int i = 0; i < Far::now_n; ++i) if (Far::now_where[i] == v + 8) own = Far::now_was[i];
    own_near = widening ? std::max(own_near, own) : own; return v;
}
u32 widen() { widening = true; const u32 v = wrapped(); widening = false; return v; }      // an object between two sections: the further of both
u32 with_distance() { const Far f; return wrapped(); }
u32 model() { const Far f; const u32 o = motion_object(arg(1)), v = wrapped(); motion_object(o); return v; }
u32 skeleton() { if (full_detail()) w16(0x1f80002a, 0); return wrapped(); }      // the depth that picks simpler model parts
u32 near_mesh() { return run(&Level::near_mesh); }
u32 far_mesh() { return run(&Level::far_mesh); }
}

void add_level() {
    add("level", "draw_near_mesh", at(0x800460dc, 0x8004629c), near_mesh);
    add("level", "draw_far_mesh", at(0x80045df0, 0x80045fb0), far_mesh);
    add("distance", "draw_sections", at(0x80045018, 0x800451d8), with_distance);
    add("distance", "draw_static_objects", at(0x800453bc, 0x8004557c), with_distance);
    add("distance", "draw_model", at(0x8004bfbc, 0x8004c17c), model);
    add("distance", "section_zone", at(0x80049878, 0x80049a38), section_zone);
    add("distance", "model_widen_draw_distance", at(0x8004a384, 0x8004a544), widen);
    add("distance", "skeleton_draw", at(0x8004b6e8, 0x8004b8a8), skeleton);
}
}
