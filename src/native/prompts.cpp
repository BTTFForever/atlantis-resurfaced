// The buttons in the game's texts and menus: those of the controller or keyboard in use, and what the player bound. Drawn here, in the 16 colours and
// the size of the original ones, over them in the texture memory. With a PlayStation controller and its usual buttons the original ones stay.
#include "menu.h"
#include "controls.h"
#include <algorithm>
#include <array>
#include <map>
#include <vector>

namespace atl {
void read_texture(int x, int y, int w, int h, u16* to); void write_texture(int x, int y, int w, int h, const u16* from);      // draw.cpp
namespace {
using controls::Mark;
constexpr int Wide = 32, High = 16; using Art = std::array<u8, Wide * High>;
// 5 by 7 dots, a row in 5 bits: 0 to 9, A to Z
constexpr u8 dots[36][7] = {{14, 17, 19, 21, 25, 17, 14}, {4, 12, 4, 4, 4, 4, 14}, {14, 17, 1, 6, 8, 16, 31}, {30, 1, 1, 14, 1, 1, 30}, {2, 6, 10, 18, 31, 2, 2}, {31, 16, 30, 1, 1, 17, 14}, {14, 16, 16, 30, 17, 17, 14}, {31, 1, 2, 4, 4, 4, 4}, {14, 17, 17, 14, 17, 17, 14}, {14, 17, 17, 15, 1, 1, 14},
    {14, 17, 17, 31, 17, 17, 17}, {30, 17, 17, 30, 17, 17, 30}, {15, 16, 16, 16, 16, 16, 15}, {30, 17, 17, 17, 17, 17, 30}, {31, 16, 16, 30, 16, 16, 31}, {31, 16, 16, 30, 16, 16, 16}, {15, 16, 16, 19, 17, 17, 15}, {17, 17, 17, 31, 17, 17, 17}, {14, 4, 4, 4, 4, 4, 14}, {1, 1, 1, 1, 1, 17, 14},
    {17, 18, 20, 24, 20, 18, 17}, {16, 16, 16, 16, 16, 16, 31}, {17, 27, 21, 21, 17, 17, 17}, {17, 25, 21, 19, 17, 17, 17}, {14, 17, 17, 17, 17, 17, 14}, {30, 17, 17, 30, 16, 16, 16}, {14, 17, 17, 17, 21, 18, 13}, {30, 17, 17, 30, 20, 18, 17}, {15, 16, 16, 14, 1, 1, 30}, {31, 4, 4, 4, 4, 4, 4},
    {17, 17, 17, 17, 17, 17, 14}, {17, 17, 17, 17, 17, 10, 4}, {17, 17, 17, 21, 21, 27, 17}, {17, 17, 10, 4, 10, 17, 17}, {17, 17, 10, 4, 4, 4, 4}, {31, 1, 2, 4, 8, 16, 31}};
constexpr u16 palette[16] = {0x0000, 0xe739, 0xd294, 0xc210, 0xb18c, 0x9ce7, 0x8c63, 0x8000, 0x82a6, 0x8160, 0x801a, 0x800e, 0xf96b, 0xf8a5, 0x82da, 0x818e};      // blue, green, red: 8 green, a red, c blue, e yellow

Art draw(const Mark& m, int wide, int high) {           // in a box of this size
    Art a{}; const double cx = (wide - 1) / 2.0, cy = (high - 1) / 2.0; const auto inside = [&](int x, int y) {
        if (x < 0 || y < 0 || x >= wide || y >= high) return false;
        if (m.round) { const double u = (x - cx) / (wide / 2.0), v = (y - cy) / (high / 2.0); return u * u + v * v <= 1.02; }
        return !((x < 2 || x >= wide - 2) && (y == 0 || y == high - 1));
    };
    for (int y = 0; y < high; ++y) for (int x = 0; x < wide; ++x) if (inside(x, y)) a[size_t(y * Wide + x)] = u8(!inside(x, y - 1) || !inside(x - 1, y) || !inside(x + 1, y) || !inside(x, y + 1) ? 6 : y == 1 || x + 3 > wide - (m.round ? 2 : 1) ? 5 : 6);
    const int n = int(m.text.size()), each = n == 1 ? 10 : (wide - 5 - (n - 1)) / std::max(n, 1), left = (wide - each * n - (n - 1)) / 2, top = (high - 7) / 2;
    for (int i = 0; i < n; ++i) {
        const char c = m.text[size_t(i)]; const int which = c >= '0' && c <= '9' ? c - '0' : c >= 'A' && c <= 'Z' ? c - 'A' + 10 : -1; if (which < 0) continue;
        for (int y = 0; y < 7; ++y) for (int x = 0; x < each; ++x) if (dots[which][y] >> (4 - x * 5 / each) & 1) a[size_t((top + y) * Wide + left + i * (each + 1) + x)] = u8(m.colour);
    }
    return a;
}

struct Place { int x, y, wide, high, colours_x, colours_y; bool operator<(const Place& o) const { return std::tie(x, y, wide) < std::tie(o.x, o.y, o.wide); } };      // x in words: four dots each
struct Known { std::vector<u16> original, ours; std::array<u16, 16> colours{}; std::string shows; };
std::map<Place, Known> known;
std::vector<u16> read(const Place& p) { std::vector<u16> v(size_t(p.wide / 4 * p.high)); read_texture(p.x, p.y, p.wide / 4, p.high, v.data()); return v; }
Known& look_at(const Place& p) {                        // what the game last loaded here
    Known& k = known[p]; std::vector<u16> now = read(p); if (k.original.empty() || now != k.ours) { k.original = k.ours = std::move(now); k.shows.clear(); read_texture(p.colours_x, p.colours_y, 16, 1, k.colours.data()); } return k;
}
void set(const Place& p, Known& k, const Art* art, int from, const std::string& shows) {
    if (k.shows == shows) return; k.shows = shows;
    if (art) for (int y = 0; y < p.high; ++y) for (int x = 0; x < p.wide; x += 4) { u32 w = 0; for (int i = 0; i < 4; ++i) w |= u32((*art)[size_t(y * Wide + from + x + i)]) << i * 4; k.ours[size_t(y * p.wide / 4 + x / 4)] = u16(w); }
    else k.ours = k.original;
    write_texture(p.x, p.y, p.wide / 4, p.high, k.ours.data()); write_texture(p.colours_x, p.colours_y, 16, 1, art ? palette : k.colours.data());
}
Place place(u32 page, int wide, int high) {             // the game's record of a piece of texture
    const u32 t = r16(page + 2), c = r16(page + 12); return {int(t & 15) * 64 + r8(page) / 4, int(t >> 4 & 1) * 256 + r8(page + 1), wide, high, int(c & 63) * 16, int(c >> 6)};
}
}

// Before one of them is drawn. which: 0 Cross, 1 Triangle, 2 Circle, 3 Square, 4 L1, 5 R1; as one picture, or as two letters
void prompt_picture(u32 page, int which, int wide, int high) {
    if (!controls::direct() || wide > Wide || high > High) return;
    const Mark m = controls::mark(which); const Place p = place(page, wide, high); Known& k = look_at(p); if (m.original) { set(p, k, nullptr, 0, ""); return; }
    Art a = draw(m, 23, 13); set(p, k, &a, 0, m.name());
}
void prompt_letters(u32 left, u32 right, int which) {
    if (!controls::direct()) return;
    const Mark m = controls::mark(which); const Place p = place(left, 16, 16), q = place(right, 16, 16); Known &k = look_at(p), &l = look_at(q);
    if (m.original) { set(p, k, nullptr, 0, ""); set(q, l, nullptr, 0, ""); return; }
    const Art small = draw(m, which < 4 ? 23 : 29, 13); Art a{}; std::copy(small.begin(), small.end() - Wide, a.begin() + Wide); set(p, k, &a, 0, m.name()); set(q, l, &a, 16, m.name());
}
}
