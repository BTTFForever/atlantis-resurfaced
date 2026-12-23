#include "reader.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace gfx {
namespace {
constexpr int Screen = 512;                             // left of this is the two screen buffers, right of it textures
int s11(uint32_t v) { return int(v << 21) >> 21; }
uint32_t between(uint32_t a, uint32_t b, float t) {     // two colours, each part by itself
    if (a == b) return b;
    uint32_t c = 0; for (int k = 0; k < 24; k += 8) { const int from = a >> k & 255, to = b >> k & 255; c |= uint32_t(from + int(std::lround(float(to - from) * t))) << k; } return c;
}
void set_limits(Vertex* v, int count) {
    uint32_t a = 255, b = 255, c = 0, d = 0; for (int i = 0; i < count; ++i) { a = std::min<uint32_t>(a, v[i].u); b = std::min<uint32_t>(b, v[i].v); c = std::max<uint32_t>(c, v[i].u); d = std::max<uint32_t>(d, v[i].v); }
    for (int i = 0; i < count; ++i) v[i].limits = a | b << 8 | std::min(c, 255u) << 16 | std::min(d, 255u) << 24;
}
}

void Reader::take(rec::Type t, const void* data, size_t bytes) {
    const auto* b = static_cast<const uint8_t*>(data); rec::Rect r{}; std::memcpy(&r, b, std::min(bytes, sizeof r));
    switch (t) {
    case rec::Memory: std::memcpy(store.data(), data, std::min<size_t>(bytes, 0x100000)); out.textures({0, 0, 1024, 512}); out.show_store({0, 0, Screen, 512}); break;
    case rec::Faces: faces.resize(bytes / sizeof(rec::Face)); std::memcpy(faces.data(), data, faces.size() * sizeof(rec::Face)); was.clear(); break;
    case rec::Was: was.resize(bytes / sizeof(rec::Place)); std::memcpy(was.data(), data, was.size() * sizeof(rec::Place)); if (was.size() != faces.size() * 4) was.clear(); break;
    case rec::Step: break;
    case rec::List: place(0); list(static_cast<const uint32_t*>(data), bytes / 4); faces.clear(); was.clear(); break;
    case rec::Upload: upload(r, reinterpret_cast<const uint16_t*>(b + sizeof r)); break;
    case rec::Move: { int16_t to[2]; std::memcpy(to, b + sizeof r, 4); move(r.x, r.y, to[0], to[1], r.w, r.h); break; }
    case rec::Clear: { uint32_t c; std::memcpy(&c, b + sizeof r, 4); fill(r.x, r.y, r.w, r.h, c); break; }
    case rec::Display: { rec::Display_ d; std::memcpy(&d, data, sizeof d); if (shut) out.stone(d.area.y); out.picture({d.area.x, d.area.y, d.area.w, d.area.h}, d.rgb24, on); fresh(); break; }
    case rec::Show: { uint32_t v; std::memcpy(&v, data, 4); on = v != 0; break; }
    case rec::Side: { rec::Side_ s; std::memcpy(&s, data, sizeof s); side = s.side; above = s.above; lines = s.lines; wide = s.wide != 0; out.width(side, above, lines, wide); out.wall(s.wall < 0 || s.was < 0 ? s.wall : s.was + (s.wall - s.was) * blend); shut = s.shut != 0; break; }
    case rec::Keep: out.keep({r.x, r.y, r.w, r.h}); break;
    case rec::Copy: { int16_t to[2]; std::memcpy(to, b + sizeof r, 4); out.copy({r.x, r.y, r.w, r.h}, to[0], to[1]); break; }
    case rec::Kept: { uint32_t c; std::memcpy(&c, b + 4, 4); out.kept(r.x, r.y, c); break; }
    }
}

float Reader::moved_by(int as) const {
    const int layer = as & rec::Layers, line = as >> 8 & 255; if (!wide || above <= 0) return 0;
    if (layer == rec::HudLayer) return as & rec::PinBottom ? above : -above;
    return layer != rec::TextLayer ? 0 : line >= 160 ? above : line <= 80 ? -above : 0;        // the menus stay in the middle
}
// Pinned things keep their distance to their corner; everything else its distance to the middle.
void Reader::place(int as) {
    pin = as; map = {}; const int layer = as & rec::Layers, sides = as & rec::PinSides; const float s = layer == rec::MenuLayer ? menu_scale : layer ? hud_scale : 1, e = wide ? side : 0;
    map.ax = s * (stretched ? (512 + 2 * e) / 512 : 1); map.bx = sides == 1 ? -e : sides == 2 ? 512 + e - 512 * map.ax : 256 - 256 * map.ax;
    map.ay = s; map.by = layer == rec::TextLayer ? float(as >> 8) * (1 - s) : as & rec::PinBottom ? 240 - 240 * s : layer == rec::MenuLayer ? 120 - 120 * s : 0; map.by += moved_by(as);
}

// The game scrolls a texture by moving it up or down in the store, with what leaves at one end coming back at the other (scroll in src/native/screens.cpp). Between two steps it is drawn part of the way.
void Reader::find_slides(const uint32_t* w, size_t n) {
    for (size_t i = 0; i + 2 <= n; i += 2 + w[i + 1]) {
        if (w[i + 1] > 14 || i + 2 + w[i + 1] > n) continue;
        for (size_t k = i + 2; k + 4 <= i + 2 + w[i + 1]; ++k) if (w[k] >> 24 == 0x80) {
            const int sx = w[k + 1] & 1023, sy = w[k + 1] >> 16 & 511, tx = w[k + 2] & 1023, ty = w[k + 2] >> 16 & 511, wide = w[k + 3] & 0xffff, high = int(w[k + 3] >> 16), by = ty - sy, whole = high + std::abs(by);
            const int least = std::abs(by) <= high ? by : by > 0 ? by - whole : by + whole;      // the short way round
            // What flows moves an eighth of its height a step at most. More is a flicker (the radio's static: 10 lines of 64), which has to jump.
            if (sx == tx && sx >= Screen && by && high > 0 && whole <= 256 && std::abs(least) * 7 <= whole) slides.push_back({sx, std::min(sy, ty), wide, whole, least});
            break;
        }
    }
}
uint32_t Reader::slide(const rec::Face& f) const {
    if (slides.empty() || !(f.flags & rec::Textured) || blend >= 1) return 0;
    int u = 255, v0 = 255, v1 = 0; for (int i = 0; i < f.count; ++i) { u = std::min<int>(u, f.c[i].u); v0 = std::min<int>(v0, f.c[i].v); v1 = std::max<int>(v1, f.c[i].v); }
    const int x = int(f.page & 15) * 64 + (u >> (2 - std::min<int>(f.page >> 7 & 3, 2))), top = int(f.page >> 4 & 1) * 256;
    for (const Slide& s : slides) if (x >= s.x && x < s.x + s.w && top + v0 >= s.y && top + v1 <= s.y + s.h) {
        const float off = again && !moved ? -blend * s.by : (1 - blend) * s.by; return uint32_t(s.y - top) | uint32_t(s.h) << 8 | uint32_t(int(std::lround(off * 64))) << 17;
    }
    return 0;
}

void Reader::list(const uint32_t* w, size_t n) {
    if (blend < 1) find_slides(w, n);
    size_t f = 0; const auto face = [&](const rec::Face& q) { this->face(q, was.empty() ? nullptr : &was[size_t(&q - faces.data()) * 4]); };
    for (size_t i = 0; i + 2 <= n;) { while (f < faces.size() && faces[f].word <= i) face(faces[f++]); const size_t k = w[i + 1]; if (i + 2 + k > n) break; packet(w + i + 2, k); i += 2 + k; }
    while (f < faces.size()) face(faces[f++]);
}

void Reader::face(const rec::Face& f, const rec::Place* old) {
    if (f.count < 2 || f.count > 4) { ++unknown; return; }
    if (f.flags & rec::Gone && (!old || blend >= 1)) return;
    const Map m = moves(f.flags & rec::Flat) ? map : Map{}; ++native; if (!(f.flags & rec::NoPage)) page = f.page;       // as a packet would have done, for what follows
    const uint32_t flags = (f.flags & rec::SeeThrough ? uint32_t(SeeThrough) : 0) | (page >> 5 & 3) << ModeShift | (f.flags & rec::Textured ? uint32_t(Textured) : 0) | (f.flags & rec::Raw ? uint32_t(Raw) : 0) | filter[f.flags & rec::Flat ? Flat : f.flags & rec::Effect ? Effects : World] << FilterShift; Vertex v[4];
    for (int i = 0; i < f.count; ++i) {
        rec::FaceCorner c = f.c[i]; if (old && blend < 1) { c.x = old[i].x + (c.x - old[i].x) * blend; c.y = old[i].y + (c.y - old[i].y) * blend; c.z = old[i].z + (c.z - old[i].z) * blend; c.colour = between(old[i].colour, c.colour, blend); c.amount = old[i].amount + (c.amount - old[i].amount) * blend; if (old[i].u != 0xffff) { c.u = uint16_t(std::lround(old[i].u + (c.u - old[i].u) * blend)); c.v = uint16_t(std::lround(old[i].v + (c.v - old[i].v) * blend)); } }
        v[i] = {c.x * m.ax + (dx + m.bx) * c.z, c.y * m.ay + (dy + m.by) * c.z, c.z, c.colour, c.u, c.v, f.page | uint32_t(f.palette) << 16, flags, c.fog, c.amount};
        if (!exact) { if (c.z <= 0) return; v[i].x = std::round(c.x / c.z) * m.ax + m.bx + dx; v[i].y = std::round(c.y / c.z) * m.ay + m.by + dy; v[i].w = 1; }
    }
    if (f.flags & rec::OneSided && old && blend < 1) {  // turned away, or not turned to us yet
        const auto wound = [&](const Vertex& a, const Vertex& b, const Vertex& c) { return double(a.x) * (double(b.y) * c.w - double(c.y) * b.w) - double(a.y) * (double(b.x) * c.w - double(c.x) * b.w) + double(a.w) * (double(b.x) * c.y - double(c.x) * b.y) < 0; };
        const bool shows = (f.flags & rec::Wind) != 0; if (wound(v[0], v[1], v[2]) != shows && (f.count != 4 || wound(v[1], v[2], v[3]) == shows)) return;
    }
    if (f.flags & rec::Deep && depth && exact) {        // 1 / distance, as a number the card can carry over the whole shape. Where two lie in the same plane the one drawn later wins, by a hair
        float far = 1, near = 1e9f; for (int i = 0; i < f.count; ++i) { far = std::max(far, v[i].w); near = std::min(near, v[i].w); } const float hair = 1 + float(++rank) * 3e-7f;
        // An icon or a figure of a menu ("Front") lies before the whole world, but is in order within itself: 65536 times as near. Its push can be far more than its distance.
        const bool small = f.push >= 0 ? f.flags & (rec::Small | rec::Front) || f.push > near / 2 : f.flags & rec::Small && near > 32 + std::abs(f.push); const float range = f.flags & rec::Front ? 1 / 16.f : 1 / 1048576.f;
        for (int i = 0; i < f.count; ++i) { v[i].depth = range * hair * (small ? v[i].w / (v[i].w + f.push) : 1 - f.push * v[i].w / (far * far)); v[i].flags |= f.flags & rec::SeeThrough ? DepthTest : DepthTest | DepthWrite; }
    }
    if (show_depth) { if (!(v[0].flags & DepthWrite)) return; for (int i = 0; i < f.count; ++i) v[i].flags |= ShowDepth; }
    if (shut && (f.flags & (rec::Whole | rec::SeeThrough | rec::Textured)) == (rec::Whole | rec::SeeThrough)) { out.stone(dy); shut = false; }     // before a fade darkens them
    if (f.flags & rec::Whole && wide) for (int i = 0; i < f.count; ++i) v[i].x = f.c[i].x <= 0 ? float(-extra()) : float(512 + extra());
    if (f.flags & rec::Whole && higher()) { float y0 = 1e9f, y1 = -1e9f; for (int i = 0; i < f.count; ++i) { y0 = std::min(y0, f.c[i].y); y1 = std::max(y1, f.c[i].y); } if (y0 <= 0 && y1 >= lines - 4) for (int i = 0; i < f.count; ++i) v[i].y = float(dy) + (f.c[i].y <= 0 ? -above - 1 : lines + above + 1); }
    if (const uint32_t s = slide(f)) for (int i = 0; i < f.count; ++i) v[i].slide = s;
    if (f.u1 | f.v1) for (int i = 0; i < f.count; ++i) v[i].limits = f.u0 | f.v0 << 8 | f.u1 << 16 | uint32_t(f.v1) << 24; else set_limits(v, f.count);
    if (f.count == 2) { if (v[0].w <= 0 || v[1].w <= 0) return; if (exact) for (int i = 0; i < 2; ++i) { v[i].x /= v[i].w; v[i].y /= v[i].w; v[i].depth /= v[i].w; v[i].w = 1; } line(v[0], v[1]); return; }
    emit(v, 3, clip()); if (f.count == 4) emit(v + 1, 3, clip());
}

void Reader::packet(const uint32_t* w, size_t n) {
    const auto edge = [](uint32_t c) { return c >> 21 & 1 ? Edge{int(c >> 10 & 1023) - 512, int(c >> 22 & 1)} : Edge{int(c >> 10 & 511), -1}; };
    for (size_t i = 0; i < n;) {
        const uint32_t c = w[i], op = c >> 24; const uint32_t* q = w + i;
        auto need = [&](size_t k) { if (i + k > n) { ++unknown; i = n; return false; } i += k; return true; };
        const uint32_t blend = op & 2 ? uint32_t(SeeThrough) : 0;
        if (op >= 0x20 && op < 0x40) {                  // triangle or four-cornered
            const int count = op & 8 ? 4 : 3; const bool gouraud = op & 16, textured = op & 4;
            if (!need(1 + count + (textured ? count : 0) + (gouraud ? count - 1 : 0))) return;
            Vertex pt[4]; uint32_t colour = c & 0xffffff, palette = 0; const uint32_t* p = q + 1;
            for (int k = 0; k < count; ++k) {
                if (gouraud && k) colour = *p++ & 0xffffff;
                Vertex& v = pt[k]; v = {float(s11(*p) + dx), float(s11(*p >> 16) + dy), 1, colour, 0, 0, 0, 0}; ++p;
                if (textured) { v.u = *p & 255; v.v = *p >> 8 & 255; if (k == 0) palette = *p >> 16; if (k == 1) page = *p >> 16 & 0x1ff; ++p; }
            }
            const uint32_t flags = blend | (page >> 5 & 3) << ModeShift | (textured ? uint32_t(Textured) | (op & 1 ? uint32_t(Raw) : 0) : 0), tex = page | palette << 16;
            set_limits(pt, count); for (int k = 0; k < count; ++k) { pt[k].tex = tex; pt[k].flags = flags | filter[Flat] << FilterShift; }
            bool over = false; if (wide && !textured && count == 4) {                          // a plain box over the whole width (tints, fades): over all of ours
                bool all = true; for (Vertex& k : pt) all &= k.x <= 0 || k.x >= 511; const auto [x0, x1] = std::minmax({pt[0].x, pt[1].x, pt[2].x, pt[3].x});
                if (all && x0 <= 0 && x1 >= 511) { over = true; const auto [y0, y1] = std::minmax({pt[0].y, pt[1].y, pt[2].y, pt[3].y}); const bool high = y0 <= dy && y1 >= dy + lines - 4; const float m = (y0 + y1) / 2; for (Vertex& k : pt) { k.x += k.x <= 0 ? -extra() : extra(); if (high) k.y += k.y < m ? -higher() : higher(); } }
            }
            if (!over && moves(true)) for (int k = 0; k < count; ++k) { Vertex& v = pt[k]; v.x = (v.x - dx) * map.ax + map.bx + dx; v.y = (v.y - dy) * map.ay + map.by + dy; }
            triangle(pt[0], pt[1], pt[2]); if (count == 4) triangle(pt[1], pt[2], pt[3]);
        } else if (op >= 0x40 && op < 0x60) {           // lines
            const bool gouraud = op & 16, many = op & 8; Vertex a{}, b{}; b.w = 1; size_t k = 1; uint32_t colour = c & 0xffffff;
            for (int count = 0;; ++count) {
                if (count && many && i + k < n && (q[k] & 0xf000f000) == 0x50005000) { ++k; break; }
                if (count && gouraud) { if (i + k >= n) { ++unknown; break; } colour = q[k++] & 0xffffff; }
                if (i + k >= n) { ++unknown; break; }
                b.x = float(s11(q[k])); b.y = float(s11(q[k] >> 16)); if (moves(true)) { b.x = b.x * map.ax + map.bx; b.y = b.y * map.ay + map.by; } b.x += dx; b.y += dy; ++k; b.colour = colour; b.flags = blend | (page >> 5 & 3) << ModeShift;
                if (count) line(a, b);
                a = b; if (!many && count) break;
            }
            i += k;
        } else if (op >= 0x60 && op < 0x80) {           // upright rectangles
            const bool textured = op & 4; const int fixed = op >> 3 & 3;
            if (!need(2 + (textured ? 1 : 0) + (fixed ? 0 : 1))) return;
            int x = s11(q[1]) + dx, y = s11(q[1] >> 16) + dy; const uint32_t uv = textured ? q[2] : 0, size = fixed ? 0 : q[textured ? 3 : 2];
            int ww = fixed ? (fixed == 1 ? 1 : fixed * 8 - 8) : int(size & 1023), hh = fixed ? ww : int(size >> 16 & 511); if (!ww || !hh) continue;
            if (!textured && x <= 0 && x + ww >= 511 && !(y & 255) && hh == int(lines) - 1) ++hh;      // likewise: the game empties the picture with a box as well
            const bool over = wide && !textured && x <= 0 && x + ww >= 511; if (over) { x -= extra(); ww += 2 * extra(); if (y <= dy && y + hh >= dy + lines - 4) { y -= higher(); hh += 2 * higher(); } }
            const uint32_t flags = blend | (page >> 5 & 3) << ModeShift | (textured ? uint32_t(Textured) | (op & 1 ? uint32_t(Raw) : 0) : 0) | filter[Flat] << FilterShift; Vertex v[4];
            const uint32_t u0 = uv & 255, v0 = uv >> 8 & 255, limits = u0 | v0 << 8 | std::min(u0 + ww - 1, 255u) << 16 | std::min(v0 + hh - 1, 255u) << 24;
            for (int k = 0; k < 4; ++k) {
                const int ox = k & 1 ? ww : 0, oy = k & 2 ? hh : 0;
                v[k] = {float(x + ox), float(y + oy), 1, c & 0xffffff, uint16_t((uv & 255) + ox), uint16_t((uv >> 8 & 255) + oy), page | (uv >> 16) << 16, flags, 0, 0, limits};
            }
            if (!over && moves(true)) for (Vertex& a : v) { a.x = (a.x - dx) * map.ax + map.bx + dx; a.y = (a.y - dy) * map.ay + map.by + dy; }
            const Vertex six[6] = {v[0], v[1], v[2], v[1], v[2], v[3]}; emit(six, 6, clip());
        } else if (op >= 0x80 && op < 0xa0) { if (!need(4)) return; move(q[1] & 1023, q[1] >> 16 & 511, q[2] & 1023, q[2] >> 16 & 511, q[3] & 0xffff, q[3] >> 16);
        } else if (op == 0x02) { if (!need(3)) return; fill(q[1] & 0x3f0, q[1] >> 16 & 511, ((q[2] & 1023) + 15) & ~15, q[2] >> 16 & 511, c & 0xffffff);
        } else {
            ++i;
            if (op == 0xe1) page = c & 0x1ff;
            else if (op == 0xe8) place(int(c & 0xffff));
            else if (op == 0xe3) { left = int(c & 1023) - (c >> 20 & 1 ? 1024 : 0); up = edge(c); shift = int(std::lround(moved_by(pin))); }
            else if (op == 0xe4) { right = int(c & 1023) - (c >> 20 & 1 ? 1024 : 0); down = edge(c); }
            else if (op == 0xe5) { dx = s11(c); dy = s11(c >> 11); }
            else if (op == 0xe2 ? (c & 0xfffff) != 0 : op == 0xe6 ? (c & 3) != 0 : op > 1) ++unknown;   // never seen in this game
        }
    }
}

void Reader::triangle(const Vertex& a, const Vertex& b, const Vertex& c) {
    const auto [x0, x1] = std::minmax({a.x, b.x, c.x}); const auto [y0, y1] = std::minmax({a.y, b.y, c.y});
    if (x1 - x0 > 1023 || y1 - y0 > 511) return;        // the console leaves these out, and the game counts on it
    const Vertex v[3] = {a, b, c}; emit(v, 3, clip());
}

void Reader::emit(const Vertex* v, int count, const Box& box) {
    if (box.w <= 0 || box.h <= 0 || box.x >= Screen) return;
    const uint32_t f = v[0].flags;
    if (!(f & SeeThrough) || (f >> ModeShift & 3) != 2) { out.draw(v, count, box, false); return; }
    if (!(f & Textured)) { out.draw(v, count, box, true); return; }
    Vertex t[6];
    for (uint32_t part : {SolidPart, DarkPart}) { for (int i = 0; i < count; ++i) { t[i] = v[i]; t[i].flags |= part; } out.draw(t, count, box, part == DarkPart); }
}

void Reader::line(Vertex a, Vertex b) {                 // one unit thick, both ends included
    const bool flat = std::abs(b.x - a.x) >= std::abs(b.y - a.y);
    if (flat ? a.x > b.x : a.y > b.y) std::swap(a, b);
    Vertex c = a, d = b;
    if (flat) { b.x += 1; d.x += 1; c.y += 1; d.y += 1; } else { b.y += 1; d.y += 1; c.x += 1; d.x += 1; }
    const Vertex v[6] = {a, b, c, b, c, d}; emit(v, 6, clip());
}

void Reader::upload(rec::Rect r, const uint16_t* p) {
    for (int y = 0; y < r.h; ++y) for (int x = 0; x < r.w; ++x) store[((r.y + y) & 511) * 1024 + ((r.x + x) & 1023)] = *p++;
    const Box b{r.x, r.y, std::min<int>(r.w, 1024 - r.x), std::min<int>(r.h, 512 - r.y)}; out.textures(b);
    if (r.x < Screen) out.show_store({b.x, b.y, std::min(b.w, Screen - b.x), b.h});
}

// The game shifts its moving textures through a corner of the screen, and mends the corner afterwards from the next part of the
// picture. Here only the store takes part in that, so the picture itself is never damaged and needs no mending.
void Reader::move(int sx, int sy, int tx, int ty, int w, int h) {
    if (again) return;
    w = ((w - 1) & 1023) + 1; h = ((h - 1) & 511) + 1;
    std::vector<uint16_t> t(size_t(w) * h);
    for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) t[y * w + x] = store[((sy + y) & 511) * 1024 + ((sx + x) & 1023)];
    for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) store[((ty + y) & 511) * 1024 + ((tx + x) & 1023)] = t[y * w + x];
    out.textures({tx, ty, std::min(w, 1024 - tx), std::min(h, 512 - ty)});
}

void Reader::fill(int x, int y, int w, int h, uint32_t colour) {
    w = std::min(w, 1024 - x); h = std::min(h, 512 - y); if (w <= 0 || h <= 0) return;
    const uint16_t c = uint16_t((colour >> 3 & 31) | (colour >> 11 & 31) << 5 | (colour >> 19 & 31) << 10);
    if (!again) { for (int j = 0; j < h; ++j) std::fill_n(&store[(y + j) * 1024 + x], w, c); out.textures({x, y, w, h}); }
    if (x >= Screen) return;
    if (x == 0 && w >= Screen && !(y & 255) && h == int(lines) - 1) ++h;     // the game empties all but the last line of the picture, as it draws all but that one: see clip()
    if (y < 256 && y + h > 256) { if (again) { fill(x, y, w, 256 - y, colour); fill(x, 256, w, y + h - 256, colour); } else { again = true; fill(x, y, w, 256 - y, colour); fill(x, 256, w, y + h - 256, colour); again = false; } return; }
    const int in = y >= 256, more = x == 0 && w >= Screen && y == in * 256 && h >= 240 ? int(above + 0.999f) : 0;      // a whole buffer: with what lies above and below
    Vertex v[6]; const bool all = x == 0 && w >= Screen; const int e = all ? int(side + 0.999f) : 0; const float x0 = float(x - e), y0 = float(y - more), x1 = float(std::min(x + w, Screen) + e), y1 = float(y + h + more);
    const float at[6][2] = {{x0, y0}, {x1, y0}, {x0, y1}, {x1, y0}, {x0, y1}, {x1, y1}};
    for (int i = 0; i < 6; ++i) v[i] = {at[i][0], at[i][1], 1, show_depth ? 0 : colour, 0, 0, 0, 0};
    out.draw(v, 6, {-e, y - in * 256 - more, Screen + 2 * e, h + 2 * more, in}, false);
}
}
