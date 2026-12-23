// Where the game's drawing meets our renderer: finished shapes go into our own depth lists (lists.h), and each finished list, texture change and
// picture goes to the renderer as a frame record (src/render/record.h).
#include "menu.h"
#include "calls.h"
#include "motion.h"
#include "lists.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <vector>

namespace atl {
void live(rec::Type t, const void* data, size_t bytes);   // live.cpp
namespace {
bool smooth = false;                                    // faces are also placed where they were a step ago
bool memory_changed = false;                            // a saved state was loaded: the pictures are not what the renderer last saw
std::vector<u32> words;                                 // one list, reused
std::vector<rec::Face> faces;
using Was = std::array<rec::Place, 4>; std::vector<Was> places;                          // the same faces a step ago, while motion is smooth
struct Shape { u32 count; int pin; u32 kind; rec::FaceCorner c[4]; Was was; int push = 0; };
u32 picture = 8;
void emit(rec::Type t, const void* p, size_t n) {
    if (memory_changed) { memory_changed = false; const u32 on = 1; live(rec::Memory, shell::pictures, 0x100000); live(rec::Show, &on, 4); }
    live(t, p, n);
}

// Turns a packet into faces, with exact corners where native code gave them. False: it is no shape.
int s11(u32 v) { return int(v << 21) >> 21; }
bool to_faces(const u32* w, u32 n, const Shape* s, std::vector<rec::Face>& out) {
    const u32* const end = w + n; rec::Face f{}; const bool paged = n && w[0] >> 24 == 0xe1;
    if (paged) { f.page = w[0] & 0x1ff; ++w; while (w < end && !*w) ++w; }
    if (w >= end) return false;
    const u32 op = *w >> 24; u32 colour = *w++ & 0xffffff; const bool textured = op & 4, gouraud = op & 16; const u16 kind = u16(s ? s->kind : u32(rec::Flat)); if (s) f.push = float(s->push);
    const auto flags = [&](bool has_texture) { return u16((has_texture ? rec::Textured : paged ? 0 : rec::NoPage) | (op & 2 ? rec::SeeThrough : 0) | (has_texture && op & 1 ? rec::Raw : 0) | kind); };
    const auto corner = [&](u32 i, u32 xy) { if (s) { f.c[i] = s->c[i]; f.c[i].colour = colour; } else f.c[i] = {float(s11(xy)), float(s11(xy >> 16)), 1, colour, 0, 0}; };
    const auto whole = [&] { f.flags |= rec::Whole; for (int i = 0; i < 4; ++i) if (f.c[i].x > 0 && f.c[i].x < 511) f.flags &= u16(~rec::Whole); if (std::max(f.c[1].x, f.c[2].x) <= 0) f.flags &= u16(~rec::Whole); };
    if (op >> 5 == 1) {                                 // three or four corners
        f.count = op & 8 ? 4 : 3; if (s && s->count != f.count) return false;
        if (w + f.count * (textured ? 2 : 1) + (gouraud ? f.count - 1 : 0) != end) return false;
        f.flags = flags(textured);
        for (u32 i = 0; i < f.count; ++i) {
            if (gouraud && i) colour = *w++ & 0xffffff;
            corner(i, *w++); if (textured) { const u32 t = *w++; f.c[i].u = t & 255; f.c[i].v = t >> 8 & 255; if (i == 0) f.palette = u16(t >> 16); if (i == 1) f.page = t >> 16 & 0x1ff; }
        }
        if (!s && !textured && f.count == 4) whole();
        out.push_back(f); return true;
    }
    if (op >> 5 == 2) {                                 // a line, or several joined
        f.count = 2; f.flags = u16(flags(false)); if (s && s->count != 2) return false;
        u32 last = 0, was = 0; for (u32 i = 0; w < end; ++i) {
            if (i && op & 8 && (*w & 0xf000f000) == 0x50005000) break;
            was = colour; if (i && gouraud) { colour = *w++ & 0xffffff; if (w >= end) return false; }
            const u32 xy = *w++; if (i) { const u32 now = colour; colour = was; corner(0, last); colour = now; corner(1, xy); out.push_back(f); }
            last = xy; if (i && !(op & 8)) break;
        }
        return true;
    }
    if (op >> 5 == 3) {                                 // an upright rectangle
        const u32 xy = *w++, uv = textured ? *w++ : 0, fixed = op >> 3 & 3, size = fixed ? 0 : w < end ? *w++ : 0; const int wide = fixed ? fixed == 1 ? 1 : int(fixed) * 8 - 8 : int(size & 1023), high = fixed ? wide : int(size >> 16 & 511);
        if (!wide || !high) return true;
        const int x = s11(xy), y = s11(xy >> 16), u = uv & 255, v = uv >> 8 & 255; f.count = 4; f.flags = flags(textured); f.palette = u16(uv >> 16);
        for (int i = 0; i < 4; ++i) { const int right = i & 1 ? wide : 0, down = i & 2 ? high : 0; f.c[i] = {float(x + right), float(y + down), 1, colour, u16(u + right), u16(v + down)}; }
        if (textured) { f.u0 = u8(u); f.v0 = u8(v); f.u1 = u8(std::min(u + wide - 1, 255)); f.v1 = u8(std::min(v + high - 1, 255)); } else whole();
        out.push_back(f); return true;
    }
    return false;
}
rec::Rect rect(u32 a) { return {s16(r16(a)), s16(r16(a + 2)), s16(r16(a + 4)), s16(r16(a + 6))}; }

// Our own list becomes the renderer's: shapes, and a few commands between them.
void send() {
    if (!faces.empty()) emit(rec::Faces, faces.data(), faces.size() * sizeof(rec::Face));
    if (!places.empty() && places.size() == faces.size()) emit(rec::Was, places.data(), places.size() * sizeof(Was));
    if (!words.empty() || !faces.empty()) emit(rec::List, words.data(), words.size() * 4);
}
void item_faces(const lists::Item& i, std::vector<rec::Face>& out) {
    if (i.sort == lists::Item::Face) { out.push_back(i.face); return; }
    Shape s{i.face.count, 0, i.face.flags, {}, {}, int(i.face.push)}; std::copy(i.face.c, i.face.c + 4, s.c); u32 w[14]; const u32 n = std::min<u32>(i.words, 14); for (u32 k = 0; k < n; ++k) w[k] = r32(i.packet + 4 + k * 4); to_faces(w, n, &s, out);
}
void draw_ours(u32 a) {
    static std::vector<const lists::Item*> items; if (!lists::draw(a, items)) return;
    words.clear(); faces.clear(); places.clear(); int now = 0;
    for (const lists::Item* i : items) {
        if (i->pin != now) { now = i->pin; words.insert(words.end(), {0, 1, 0xe8000000u | u32(now)}); }
        if (i->sort == lists::Item::Command) { words.push_back(0); words.push_back(i->words); words.insert(words.end(), i->word, i->word + i->words); continue; }
        const size_t first = faces.size(); if (i->sort == lists::Item::Face) faces.push_back(i->face);
        else item_faces(*i, faces);
        for (size_t k = first; k < faces.size(); ++k) { faces[k].word = u32(words.size()); if (smooth) { places.push_back(i->was); if (i->sort == lists::Item::Mesh) motion_model_colours(i->face.word, i->face.palette, faces[k], places.back()); } }
    }
    send();
}
void send_packet(u32 a) {                                // one by itself
    const u32 n = r32(a) >> 24; if (!n) return;
    words = {a, n}; for (u32 i = 1; i <= n; ++i) words.push_back(r32(a + i * 4)); emit(rec::List, words.data(), words.size() * 4);
}
constexpr int StoreWide = 1024, StoreHigh = 512;
u16& store(int x, int y) { return shell::pictures[(y & (StoreHigh - 1)) * StoreWide + (x & (StoreWide - 1))]; }
u32 put_draw_env() { const u32 env = arg(0), v = wrapped(); send_packet(env + 0x1c); return v; }   // the one underneath fills in the packet
}
void read_texture(int x, int y, int w, int h, u16* to) { for (int j = 0; j < h; ++j) for (int i = 0; i < w; ++i) *to++ = store(x + i, y + j); }
void write_texture(int x, int y, int w, int h, const u16* from) {
    const rec::Rect r{s16(x), s16(y), s16(w), s16(h)}; std::vector<u8> b(sizeof r + size_t(w * h) * 2); std::memcpy(b.data(), &r, sizeof r); std::memcpy(b.data() + sizeof r, from, b.size() - sizeof r); emit(rec::Upload, b.data(), b.size());
    for (int j = 0; j < h; ++j) for (int i = 0; i < w; ++i) store(x + i, y + j) = *from++;
}
namespace {
}
static bool wall_wanted() { static int seen = -1; static bool on = true; if (seen != settings_version) { seen = settings_version; on = setting("menu_border", "ATLANTIS_MENU_BORDER") != "black"; } return on; }
namespace {
void set_width() {                                       // between pictures: is the next one wide, and how wide are they now?
    static rec::Side_ said{0, 0}; static int shut = 0; static bool world = false, page = false; if (nothing_new && !world_drawn && !menu_page) { world_drawn = world; menu_page = page; } world = world_drawn; page = menu_page; const u8 dark = r8(at(0x8008a313, 0x8008a683)); shut = doors_shut ? shut + 1 : 0;      // the front view's fade, 255: black
    rec::Side_ now{view_side(), world_drawn}; if (menu_page && !world_drawn && wall_wanted()) { now.wall = float(255 - dark) / 255; now.was = said.wall < 0 ? now.wall : said.wall; now.shut = shut > 1; } now.above = view_above(); now.lines = at(240, 256);     // > 1: they have arrived, also between two steps
    world_drawn = menu_page = doors_shut = nothing_new = false; if (std::memcmp(&now, &said, sizeof now)) { said = now; emit(rec::Side, &said, sizeof said); }
    side = int(now.side + 0.999f); above = int(now.above + 0.999f);
}
u32 last_step = 0;
u32 flip() {                                            // everything of the picture just made is on its way
    const u32 v = wrapped(), step = r32(at(0x800963d8, 0x8009675c)); const rec::Step_ s{smooth, step - last_step, at(30, 25)}; last_step = step; emit(rec::Step, &s, sizeof s); smooth = motion_wanted(); return v;
}
}

static Was before(const rec::FaceCorner* c, u32 count, u32 kind, const Seen* was) {
    Was w{}; for (u32 i = 0; i < count; ++i) { const Seen n{c[i].x, c[i].y, c[i].z}, s = was ? was[i] : kind & rec::Flat ? n : motion_still(n); w[i] = {s.x, s.y, s.z, c[i].colour, c[i].amount}; } return w;
}
bool hud_running = false, menu_page = false, doors_shut = false, nothing_new = false;
bool room() { return r32(Next) != 0; }
static Shape shape(const Exact& e) { Shape s{e.count, pin, e.kind, {}, {}, e.push}; if (hud_running || ((pin & rec::Layers) != 0 && (pin & rec::Layers) != rec::MenuLayer)) s.kind |= rec::Front; for (u32 i = 0; i < e.count; ++i) { s.c[i].x = e.c[i].x; s.c[i].y = e.c[i].y; s.c[i].z = e.c[i].z; } if (smooth) s.was = before(s.c, e.count, e.kind, e.was); return s; }
static void own(u32 place, lists::Item::Sort sort, u32 packet, const rec::Face& f, const Was& was, const u32* w = nullptr, u32 n = 0) {
    lists::Item i{sort}; i.pin = pin; i.packet = packet; i.face = f; i.was = was; i.words = u8(w ? std::min(n, lists::Item::Most) : n); if (w) std::copy(w, w + i.words, i.word); lists::add(place, std::move(i));
}
u32 put_face(const rec::Face& f, u32 slot, u32 tag, const Seen* was, const Tone* tone) {
    Was w{}; if (smooth) { w = before(f.c, f.count, f.flags, was); if (tone) for (u32 i = 0; i < f.count; ++i) { w[i].colour = motion_glides(tone[i].colour, f.c[i].colour); w[i].amount = tone[i].amount; } }
    own(slot, lists::Item::Face, tag, f, w); return tag;
}
void put_mesh(u32 slot, u32 packet, u32 n, const Exact& e) {
    const Shape s = shape(e); rec::Face f{}; f.count = u16(e.count); f.flags = u16(s.kind); f.push = float(s.push); std::copy(s.c, s.c + 4, f.c); f.word = motion_mesh(); f.palette = u16(e.nth); own(slot, lists::Item::Mesh, packet, f, s.was, nullptr, n);
    if (!(e.kind & rec::Gone)) w32(packet, n << 24);    // the game asks whether it is drawn
}
void put(u32 slot, std::initializer_list<u32> packet, const Exact& e) {
    const Shape s = e.count ? shape(e) : Shape{}; const u32 p = r32(Next), n = u32(packet.size()); static std::vector<rec::Face> made; made.clear();
    if (to_faces(packet.begin(), n, e.count ? &s : nullptr, made)) for (auto f = made.rbegin(); f != made.rend(); ++f) {      // the last one put is drawn first
        Was w{}; if (smooth) { w = before(f->c, f->count, f->flags, e.count && !(e.kind & rec::Flat) ? e.was : nullptr); if (f->flags & rec::Flat) motion_flat_face(*f, pin, w); if (e.glow) for (u32 i = 0; i < f->count; ++i) w[i].colour = motion_glides(e.glow[i], f->c[i].colour); }
        own(slot, lists::Item::Face, p, *f, w);
    }
    else own(slot, lists::Item::Command, p, {}, {}, packet.begin(), n);
}
void put_settings(u32 place, u32 packet) {
    const u32 n = r32(packet) >> 24; u32 w[lists::Item::Most]; for (u32 i = 0; i < std::min(n, lists::Item::Most); ++i) w[i] = r32(packet + 4 + i * 4);
    own(place, lists::Item::Command, packet, {}, {}, w, n);
}
int low_menu(int y) { return pin == rec::MenuLayer && y >= 200 ? pin | rec::PinBottom : pin; }
void pass_on(rec::Type t, const void* p, size_t n) { emit(t, p, n); }

void add_draw() {
    add("draw", "DrawOTag", at(0x8006c2bc, 0x8006c5b8), by_table<to::DrawOTag>);
    add("draw", "ClearOTagR", at(0x8006c1b4, 0x8006c4b0), by_table<to::ClearOTagR>);
    add("draw", "DrawPrim", at(0x8006c260, 0x8006c55c), by_table<to::DrawPrim>);
    add("draw", "PutDrawEnv", at(0x8006c32c, 0x8006c628), put_draw_env);
    add("draw", "LoadImage", at(0x8006c03c, 0x8006c338), by_table<to::LoadImage>);
    add("draw", "MoveImage", at(0x8006c0fc, 0x8006c3f8), by_table<to::MoveImage>);
    add("draw", "ClearImage", at(0x8006bfac, 0x8006c2a8), by_table<to::ClearImage>);
    add("draw", "DrawSync", at(0x8006be28, 0x8006c124), by_table<to::DrawSync>);
    add("draw", "SetDispMask", at(0x8006bd90, 0x8006c08c), by_table<to::SetDispMask>);
    add("draw", "PutDispEnv", at(0x8006c3ec, 0x8006c6e8), by_table<to::PutDispEnv>);
    add("draw", "flip_screen", at(0x80069604, 0x80069900), flip);
    add_level(); add_models(); add_effects(); add_text(); add_pause(); add_wide(); add_menu(); add_motion();
}
void state_loaded() { memory_changed = true; picture += 8; speech_forget(); audio_forget(); lists::forget(); }
}

// For the other files: calls.h.
namespace atl::to {
u32 DrawSync() { return 0; }
u32 LoadImage(u32 a0, u32 a1) {
    static std::vector<u8> b; const rec::Rect r = rect(a0); if (r.w <= 0 || r.h <= 0) return 0;
    b.resize(sizeof r + size_t(r.w) * r.h * 2); std::memcpy(b.data(), &r, sizeof r); copy_out(b.data() + sizeof r, a1, u32(b.size() - sizeof r));
    emit(rec::Upload, b.data(), b.size());
    const u8* from = b.data() + sizeof r; for (int y = 0; y < r.h; ++y) for (int x = 0; x < r.w; ++x, from += 2) std::memcpy(&store(r.x + x, r.y + y), from, 2);
    return 0;
}
void DrawPrim(u32 a0) { send_packet(a0); }
u32 MoveImage(u32 a0, u32 a1, u32 a2) { struct { rec::Rect r; s16 x, y; } m{rect(a0), s16(a1), s16(a2)}; emit(rec::Move, &m, sizeof m);
    for (int y = 0; y < m.r.h; ++y) for (int x = 0; x < m.r.w; ++x) store(m.x + x, m.y + y) = store(m.r.x + x, m.r.y + y);
    return 0;
}
void SetDispMask(u32 a0) { const u32 on = a0; emit(rec::Show, &on, 4); }
void PutDispEnv(u32 a0) { rec::Display_ d; copy_out(&d, a0, sizeof d); emit(rec::Display, &d, sizeof d); motion_shown(); ++picture; set_width(); }
u32 ClearOTagR(u32 a0, u32 a1) {
    const u32 table = a0, length = a1; lists::clear(table, length);
    constexpr u32 End = at(0x8008c97c, 0x8008ccec); w32(End, at(0x0408c968, 0x0408ccd8)); if (!length) return 0;
    w32(table, End & 0xffffff); for (u32 i = 1; i < length; ++i) w32(table + i * 4, (table + i * 4 - 4) & 0xffffff); return 0;       // each entry leads to the one before: drawn from the far end
}
void DrawOTag(u32 a0) { draw_ours(a0); }
u32 ClearImage(u32 a0, u32 a1, u32 a2, u32 a3) { struct { rec::Rect r; u32 c; } m{rect(a0), (a1 & 255) | (a2 & 255) << 8 | (a3 & 255) << 16}; emit(rec::Clear, &m, sizeof m);
    const u16 c = u16((m.c >> 3 & 31) | (m.c >> 11 & 31) << 5 | (m.c >> 19 & 31) << 10); for (int y = 0; y < m.r.h; ++y) for (int x = 0; x < m.r.w; ++x) store(m.r.x + x, m.r.y + y) = c;
    return 0;
}
}
