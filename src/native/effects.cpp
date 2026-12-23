// Draws the sky, trails, flat sprites (lights, smoke, bubbles) and weather.
#include "motion.h"
#include "calls.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <vector>

namespace atl {
namespace {
constexpr u32 Rotation = at(0x80096b60, 0x80096ee0), CameraFine = at(0x80096c50, 0x80096fd0), CameraWhole = at(0x80096c60, 0x80096fe0);
constexpr u32 SetRotMatrix = at(0x8006eba4, 0x8006eea0), RotMatrixZXY = at(0x8006ef34, 0x8006f230), Waves = at(0x8008cb9c, 0x8008cf0c);
constexpr u32 SkySlot = at(0x80095fbc, 0x80096328);     // place of the sky in the depth list
template <class Do> u32 draw(Do native) { native(); return r32(Next); }

void camera_rotation(bool place) {
    guest(SetRotMatrix, Rotation); for (int i = 0; i < 3; ++i) cpu->gte_ctrl[5 + i] = place ? r32(Rotation + 0x14 + i * 4) : 0;
}
u32 packed(int x, int y) { return u32(x & 0xffff) | u32(y) << 16; }

// Sky: strips of shaded triangles, behind everything else.
u32 strips(u32 v, const Past* past) {
    Camera cam; motion_fine_turn(cam, true); const u32 lists = r32(r32(View) + 0x44) + r32(SkySlot) * 4;
    auto see = [&](u32 w) { return cam.see(s32(w << 21) >> 23, s32(w << 10) >> 22, s32(w) >> 22); };
    auto old = [&](u32 w, const Seen& s) { return past ? past->cam.see(s32(w << 21) >> 23, s32(w << 10) >> 22, s32(w) >> 22) : s; };
    for (u32 w; (w = r32(v)) != 0xffffffff;) {
        bool wind = w & 1; const u32 second = r32(v + 8), slot = lists - (second & 3) * 4;
        Seen c[3] = {see(w), see(second)}, o[3] = {old(w, c[0]), old(second, c[1])}; u32 colour[3] = {r32(v + 4), r32(v + 12)}; v += 16;
        do {
            w = r32(v); c[2] = see(w); o[2] = old(w, c[2]); colour[2] = r32(v + 4); v += 8;
            if (negative(c[0], c[1], c[2]) == wind && !(off_screen(c, 3) && off_screen(o, 3)) && room()) {
                put(slot, {colour[0], pixel(c[0]), colour[1], pixel(c[1]), colour[2], pixel(c[2])}, {c, 3, rec::Effect, o});
            }
            if (w & 1) { c[0] = c[2]; o[0] = o[2]; colour[0] = colour[2]; } else { c[0] = c[1]; o[0] = o[1]; colour[0] = colour[1]; c[1] = c[2]; o[1] = o[2]; colour[1] = colour[2]; wind = !wind; }
        } while (w & 2);
    }
    return v;
}
Past sky; const Past* sky_past(u32 mesh, const Camera& cam) { const u32 o = motion_object(SkyOwner); const Past* p = motion_past(mesh, cam); motion_object(o); if (!p) return nullptr; sky = *p; return &sky; }
u32 sky_strips() { const u32 v = arg(0); return draw([&] { Camera cam; motion_fine_turn(cam, true); strips(v, sky_past(v, cam)); }); }

// Trails: a ribbon behind a moving thing, fading with age.
void trail(u32 node) {
    if (!r32(node) || !s16(r16(node + 0x32)) || !(r8(node + 0x2c) & 0x80)) return;
    Camera cam; motion_fine_world(cam); const u32 kind = at(0x80088dd4, 0x80089144) + r8(node + 0x2d) * 16u, slots = r32(0x1f800024); const int most = r16(0x1f800028), o[3] = {s32(r32(CameraWhole)), s32(r32(CameraWhole + 4)), s32(r32(CameraWhole + 8))};
    int r = r8(kind + 2), g = r8(kind + 3), b = r8(kind + 4); if (r8(node + 0x2c) & 0x40) { b = (r + g + b) / 3; r >>= 2; g >>= 2; }
    auto tint = [&](int k) { return u32(r * k >> 16 & 0xff) | u32(g * k >> 8 & 0xff00) | u32(b * k & 0xff0000); };
    const int life = s16(r16(node + 0x32)), each = 0x8000 / life, fade = s16(r16(kind + 6));
    u32 page = 0, entry = 0;                            // its texture, if it has one
    if (r32(kind + 8)) {
        const u32 file = to::find_file(r32(kind + 8)); if (!file || s32(r32(file + 4)) >= 0) return;
        const u32 n = to::texture_index(file, r32(kind + 12)), t = r32(file + 4) + r32(r32(file + 4) + 0x18);
        entry = t + 0x1c + n * 0x18; page = t + 0x14 + r32(t + 0x14) + r16(entry + 10) * 16;
    }
    auto side = [&](u32 n, u32 at) {                    // the places are 65536 to a unit; at: the whole units
        if (!motion_wanted()) return cam.see(s16(r16(n + at) - o[0]), s16(r16(n + at + 4) - o[1]), s16(r16(n + at + 8) - o[2]));
        return cam.at(float(s32(r32(n + at - 2)) / 65536.0 - o[0]), float(s32(r32(n + at + 2)) / 65536.0 - o[1]), float(s32(r32(n + at + 6)) / 65536.0 - o[2]));
    };
    // A piece may have moved since the last step. When a new one was added in front, each takes the place of the one behind it: the ribbon flows out of its owner.
    float gone[3]; u32 last = 0; auto place_of = [&](u32 n, u32 at) { const s32 w[3] = {s32(r32(n + at - 2)) >> 6, s32(r32(n + at + 2)) >> 6, s32(r32(n + at + 6)) >> 6}; return motion_place(n + at, w, gone, s16(r16(n + 0x32))); };       // more life than before: another piece in the memory of one that ended
    // It narrows with age, so it is the shape that one had in the last picture, not what it has become.
    const bool added = motion_wanted() && !place_of(node, 6) && r32(node); auto before_now = [&](u32 n, u32 at) { const bool known = place_of(n, at); return motion_still(side(n, at), known ? gone : nullptr); };
    auto old = [&](u32 n, u32 at) { if (!motion_wanted()) return Seen{}; const Seen own = before_now(n, at); if (!added) return own;
        if (r32(n)) return before_now(r32(n), at);
        if (!last || s16(r16(n + 0x32)) > 0) return own;                                                    // still growing: the end comes out of the piece before it
        const Seen p = before_now(last, at); return Seen{2 * own.x - p.x, 2 * own.y - p.y, 2 * own.z - p.z}; };          // the piece that was behind the last one has just gone
    Seen a_was = old(node, 6), z_was = old(node, 0x12);
    Seen a = side(node, 6), z = side(node, 0x12); u32 colour = tint(std::min(each * life, 0x6000));
    // Its colour comes from the piece behind it as well.
    auto faded = [&](u32 n, u32 now) { const u32 behind = added && r32(n) ? motion_colour_before(r32(n), now) : now, own = motion_colour(n, now); return added && r32(n) ? behind : own; };
    last = node; u32 colour_was = motion_wanted() ? faded(node, colour) : colour;
    for (node = r32(node); node && room(); last = node, node = r32(node)) {
        const Seen c[4] = {side(node, 0x12), side(node, 6), z, a}, before[4] = {old(node, 0x12), old(node, 6), z_was, a_was}; const u32 now = tint(each * s16(r16(node + 0x32)) * fade >> 10);
        auto reach = [&](float to) { const int far = depth(to); return far >= 1 && far <= most ? place_in(slots, far, 0, 0x1000) : 0; };
        u32 slot = reach(z.z), gone_by = 0; if (!slot && motion_wanted() && (slot = reach(z_was.z))) gone_by = rec::Gone;      // passed the camera in this step
        const u32 now_was = motion_wanted() ? faded(node, now) : now, glow[4] = {now_was, now_was, colour_was, colour_was}; const Exact exact{c, 4, rec::Effect | rec::Deep | gone_by, before, -16, glow};
        if (entry) {
            const int u = r8(page), v = r8(page + 1), u1 = (u + r8(entry + 12) - 1) & 255, v1 = v + s16(r16(entry + 14)) - 1;
            const u32 uv[4] = {u32(u | v << 8) | u32(r16(page + 12)) << 16, u32(u1 | v << 8) | u32(r16(page + 2) | 0x20) << 16, u32(u + v1 * 256) & 0xffff, u32(u1 + v1 * 256) & 0xffff};
            if (slot) put(slot, {now | 0x3e000000, pixel(c[0]), uv[0], now, pixel(c[1]), uv[1], colour, pixel(c[2]), uv[2], colour, pixel(c[3]), uv[3]}, exact);
        } else if (slot) put(slot, {0xe1000220, 0, now | 0x3a000000, pixel(c[0]), now, pixel(c[1]), colour, pixel(c[2]), colour, pixel(c[3])}, exact);
        colour = now; colour_was = now_was; a = c[1]; z = c[0]; a_was = before[1]; z_was = before[0];
    }
}

// Sprites: facing the camera, lying flat, or turned any way. One that can't be seen ends, unless it is marked to stay.
bool sprite(u32 s, const Camera& cam) {                 // false: not to be seen
    const u16 how = r16(s + 0x42); int p[3]; for (int i = 0; i < 3; ++i) p[i] = s32(r32(s + 8 + i * 4) - r32(CameraFine + i * 4)) >> 10;
    cpu->gte_data[0] = packed(p[0], p[1]); cpu->gte_data[1] = u32(p[2] & 0xffff); vector_unit(0x180001);   // the game's own rule, so with the game's own numbers
    const u32 z = cpu->gte_data[19] & 0xffff, middle = cpu->gte_data[14], file = r32(s + 0x20), slots = r32(0x1f800024); const int mx = s16(middle), my = s16(middle >> 16);
    if (z - 1 > r32(at(0x800963e8, 0x8009676c)) - 1 || u32(mx + 0x40 + side) > u32(0x280 + 2 * side) || u32(my + 0x20 + above) > at(0x130, 0x140) + 2 * above || !file || s32(r32(file + 4)) >= 0 || !room()) return false;
    const u32 t = r32(file + 4) + r32(r32(file + 4) + 0x18), entry = t + 0x1c + r16(s + 0x2e) * 0x18u; int w = r16(entry + 12), h = r16(entry + 14); const int size = s16(r16(s + 0x44));
    if (size != 0x400) { w = w * size >> 10; h = h * size >> 10; }
    const s32 at_[3] = {s32(r32(s + 8)), s32(r32(s + 12)), s32(r32(s + 16))}; float gone[3]; const float* moved = motion_place(s, at_, gone) ? gone : nullptr;
    Seen c[4], o[4]; u32 xy[4]; int tall = h; u32 bright = r16(s + 0x4a), op = 0x2c000000;        // 0x100 is full: its spare bits then ask for the plain texture
    Shape2D shape{}, old{}; auto recall = [&] { shape.what = file ^ r16(s + 0x2e) << 1 | 1; if (!motion_wanted() || !motion_shape(s, shape, old) || !moved) old = shape; };      // as large, and turned, as a step ago
    float e[3]; for (int i = 0; i < 3; ++i) e[i] = motion_wanted() ? float((double(at_[i]) - s32(r32(CameraFine + i * 4))) / 1024) : float(p[i]);
    if (!(how & 0x180)) {
        if (!(how & 0x10)) w = w * 7 / 4;
        const int lens = s16(r16(r32(View) + 12)), scale = (lens << 16) / int(z), pw = int(s64(w) * scale >> 16), ph = int(s64(h) * scale >> 16); if (pw < 1 || ph < 1) return true;
        const Seen m = cam.at(e[0], e[1], e[2]), mo = motion_still(m, moved); tall = ph; for (int i = 0; i < 4; ++i) { shape.off[i][0] = float(i & 1 ? w : -w); shape.off[i][1] = float(i & 2 ? h : -h); shape.off[i][2] = 0; } recall();
        for (int i = 0; i < 4; ++i) { c[i] = {m.x + float(i & 1 ? w : -w) * lens, m.y + float(i & 2 ? h : -h) * lens, m.z}; o[i] = {mo.x + old.off[i][0] * lens, mo.y + old.off[i][1] * lens, mo.z}; xy[i] = packed(i & 1 ? mx + pw - 1 : mx - pw, i & 2 ? my + ph - 1 : my - ph); }
    } else {
        s16 m[9] = {4096, 0, 0, 0, 4096, 0, 0, 0, 4096};
        if (how & 0x100) { cpu->gpr[29] -= 0x40; const u32 out = cpu->gpr[29] + 0x10; to::RotMatrixZXY(s + 0x28, out); copy_out(m, out, sizeof m); cpu->gpr[29] += 0x40; }
        for (int i = 0; i < 4; ++i) for (int k = 0; k < 3; ++k) shape.off[i][k] = (m[k * 3] * float(i & 1 ? w : -w) + m[k * 3 + 1] * float(i & 2 ? h : -h)) / 4096;
        recall();
        for (int i = 0; i < 4; ++i) {
            const float *p_ = shape.off[i], *q = old.off[i]; c[i] = cam.at(e[0] + p_[0], e[1] + p_[1], e[2] + p_[2]);
            o[i] = motion_still(cam.at(e[0] + q[0], e[1] + q[1], e[2] + q[2]), moved); xy[i] = pixel(c[i]);
        }
    }
    if (bright != 0x100) { const int near = int(z) - 0x20; if (near < 0) return true; if (near < 16) bright = bright * near >> 4; bright = bright * 3 >> 3; op = 0x2e000000; }
    const u32 colour = how & 8 ? (r8(s + 0x24) * bright >> 8 | (r8(s + 0x25) * bright & 0xffffff00) | (r8(s + 0x26) * bright >> 8) << 16) : bright | bright << 8 | bright << 16;
    const u32 seen = bright == 0x100 && !(how & 8) ? 0x808080 : colour & 0xffffff, before = motion_wanted() ? motion_colour(s, seen) : seen, glow[4] = {before, before, before, before};
    u32 frame = r16(entry + 8); if (const int frames = r8(entry + 16)) frame += u32(s32(r32(at(0x800963d8, 0x8009675c))) % frames);
    const u32 page = t + 0x14 + r32(t + 0x14) + frame * 16; const int u = r8(page), v = r8(page + 1), u1 = (u + r16(entry + 12) - 1) & 255, high = r16(entry + 14), v1 = v + (high - 1 < tall ? high - 2 : high - 1);
    const u32 uv[4] = {u32(u | v << 8) | u32(r16(page + 12)) << 16, u32(u1 | v << 8) | u32(r16(page + 2) | ((how & 0x60) ^ 0x20)) << 16, u32(u + v1 * 256) & 0xffff, u32(u1 + v1 * 256) & 0xffff};
    if (const u32 slot = place_in(slots, int(z), 0, 0x1000)) put(slot, {colour | op, xy[0], uv[0], xy[1], uv[1], xy[2], uv[2], xy[3], uv[3]}, {c, 4, rec::Effect | rec::Deep | rec::Small, o, -std::min({how & 0x180 ? 24 : std::max(w, h), int(z) / 3, 200}), glow});
    return true;
}
u32 sprites() {
    return draw([] {
        camera_rotation(false); if (!r32(Next)) return; Camera cam; motion_fine_turn(cam);
        for (u32 s = r32(at(0x800966c8, 0x80096a48)); s; s = r32(s)) if (const u16 how = r16(s + 0x42); !(how & 0x2002) && !sprite(s, cam) && !(how & 0x200)) w16(s + 0x42, 2);
    });
}

// Weather: rain, snow and drifting specks as short lines, wrapping round in a box about the camera or a place.
void weather(u32 w) {
    camera_rotation(true); const u32 slots = r32(0x1f800024), of = r32(w + 4), points = r32(w); const u8 kind = r8(w + 0x2e);
    int nearest = 0x40, furthest = 0x7fff, up = 0, c[3]; const int o[3] = {s32(r32(CameraWhole)), s32(r32(CameraWhole + 4)), s32(r32(CameraWhole + 8))};
    if (kind == 4) {
        const int section = s16(r16(w + 0x2c)); if (section >= 0 && !r8(r32(at(0x800967a8, 0x80096b28)) + section * 10)) return;
        for (int i = 0; i < 3; ++i) c[i] = s32(r32(w + 0x20 + i * 4)) >> 10;
    } else if (kind == 1) {
        for (int i = 0; i < 3; ++i) c[i] = s32(r32(of + i * 4)) >> 10;
        if (r8(of + 0x78)) c[2] = s32(r32(of + 0x88)) >> 10;
        else { up = 0x100; if (r32(of + 0x74) & 0x80000) up = std::clamp(s32(r32(of + 8) - r32(of + 0x84)) >> 10, -0x1000, 0x200); }
    } else {
        const u32 q = r32(w + 8); c[0] = c[1] = 0; c[2] = s32(r32(q + 0x10));
        for (int i = 0; i < 4; ++i) {
            const u32 a = q + 8 + i * 12; cpu->gte_data[0] = packed(r16(a) - o[0], r16(a + 4) - o[1]); cpu->gte_data[1] = u32((r16(a + 8) - o[2]) & 0xffff); vector_unit(0x480012);
            const int z = s32(cpu->gte_data[27]); nearest = std::max(nearest, z); furthest = std::min(furthest, z); c[0] += s32(r32(a)); c[1] += s32(r32(a + 4)); c[2] = std::min(c[2], s32(r32(a + 8)));
        }
        if (kind == 2) furthest = 0x7fff; else if (kind == 3) nearest = 0x40;
        c[0] /= 4; c[1] /= 4;
    }
    const int wide = r16(w + 0x14), high = r16(w + 0x16), x0 = c[0] - o[0] - (wide >> 1), y0 = c[1] - o[1] - (wide >> 1), z0 = c[2] - o[2] - up, turn = (s16(r16(w + 0xe)) & 0xfff) * 4;
    const int sine = s16(r16(Waves + turn)), cosine = s16(r16(Waves + 2 + turn)), length = r8(w + 0x10), speed = r8(w + 0x11), fall = cosine * speed >> 12; const u32 sway = 12u - r16(w + 0x12);
    if (!r32(Next)) return;
    cpu->gte_data[6] = r32(w + 0x1c) | 0x50000000; const u32 tail = r32(w + 0x18); Camera cam; motion_fine_world(cam);
    for (int i = 0, n = std::clamp<int>(s16(r16(w + 12)), 0, 0x80); i < n; ++i) {
        const u32 a = points + i * 8; int x = x0 + ((s16(r16(a)) - x0) & (wide - 1)), y = y0 + ((s16(r16(a + 2)) - y0) & (wide - 1)); const int z = z0 + ((s16(r16(a + 4)) - z0) & (high - 1));
        if (sway) { x += s16(r16(Waves + 2 + ((z + i) * 64 & 0x3fc0))) >> (sway & 31); y += s16(r16(Waves + ((z - i) * 64 & 0x3fc0))) >> (sway & 31); }
        const Seen head = cam.see(s16(x), s16(y), s16(z)), end = cam.see(s16(x + (sine * length >> 12)), s16(y), s16(z + (cosine * length >> 12)));
        w16(a, u16(r16(a) - (sine * speed >> 12))); if (fall) w16(a + 4, u16(r16(a + 4) - (fall + (i & 1))));
        const int far = depth(end.z); if (far < nearest || far > furthest || !room()) continue;
        cpu->gte_data[8] = u32(far >> 1); vector_unit(0x780010);   // paler with distance
        const Seen line[2] = {end, head};
        if (const u32 slot = place_in(slots, far, 0, 0x1000)) { const float gone[3] = {float(sine * speed >> 12), 0, fall ? float(fall + (i & 1)) : 0}; const Seen o[2] = {motion_still(end, gone), motion_still(head, gone)}; put(slot, {cpu->gte_data[22], pixel(end), tail, pixel(head)}, {line, 2, rec::Effect | rec::Deep, o}); }
    }
}
}

void add_effects() {
    add("effects", "sky_draw_strips", at(0x8004eed0, 0x8004f090), sky_strips);
    add("effects", "sky_draw_mesh", at(0x8004f160, 0x8004f320), by_table<to::sky_draw_mesh>);
    add("effects", "draw_trail", at(0x80060ef0, 0x800611a0), by_table<to::draw_trail>);
    add("effects", "sprites_draw_all", at(0x80051cac, 0x80051ea4), sprites);
    add("effects", "weather_draw", at(0x8004fb38, 0x8004fcf8), by_table<to::weather_draw>);
}
}

// For the other files: calls.h.
namespace atl::to {
u32 draw_trail(u32 a0) { const u32 node = a0; return draw([&] { trail(node); }); }
void weather_draw(u32 a0) {
    const u32 w = a0; if (!r8(w + 0x2e)) return;
    draw([&] { weather(w); }); }
u32 sky_draw_mesh(u32 a0) {
    const u32 table = a0 + 12 + r32(a0 + 12);
    return draw([&] {
        Camera cam; motion_fine_turn(cam, true); const Past* past = sky_past(table, cam);
        for (u32 a = table; a < table + 0x100; a += 4) if (const u32 part = a + r32(a); part != a) {
            Seen c[4], o[4]; for (int i = 0; i < 4; ++i) { const u32 xy = r32(part + 4 + i * 4), z = r32(part); const auto from = [&](const Camera& eye) { return eye.see(s16(xy), s16(xy >> 16), i < 2 ? s16(z) : s16(z >> 16)); }; c[i] = from(cam); o[i] = past ? from(past->cam) : c[i]; }
            if (!(off_screen(c, 4) && off_screen(o, 4))) strips(part + 20, past);
        }
    });
}
}
