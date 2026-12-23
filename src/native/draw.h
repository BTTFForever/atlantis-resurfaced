// Shared by the native drawing code: hands finished 3D faces to our renderer in the game's own drawing order.
#pragma once
#include "native.h"
#include "../render/record.h"
#include <cmath>
#include <cstddef>
#include <initializer_list>
#include <string>

namespace atl {
struct Seen { float x, y, z; };                         // x and y on the screen times z, as in rec::FaceCorner
struct Tone { u32 colour; float amount; };              // colour 0xBBGGRR, amount of fog
u32 put_face(const rec::Face& f, u32 place, u32 memory, const Seen* was = nullptr, const Tone* tone = nullptr);      // tone: its colours and fog a step ago. was: where the corners were a step ago (motion.h); not given: it stands still in the world. memory: free drawing memory; returns what is left of it
// Everything that is drawn goes through these, into our own depth lists.
struct Exact { const Seen* c = nullptr; u32 count = 0, kind = rec::Effect; const Seen* was = nullptr; int push = 0; const u32* glow = nullptr; u32 nth = 0; };       // push: as in rec::Face; the corners as they really are, and a step ago; glow: their colours then, if not the same; nth: of a mesh's triangles; kind: rec::Effect, rec::Flat or 0
void put(u32 place, std::initializer_list<u32> packet, const Exact& exact = {}); // packet: as Sony's graphics library makes it, without its first word.
void put_mesh(u32 place, u32 packet, u32 words, const Exact& exact);                                             // a triangle of a model, which the game keeps as a packet
void put_settings(u32 place, u32 packet);               // the window, offset and background with which a list starts, as SetDrawEnv makes them
bool room();                                            // has the game made itself drawing memory? Nothing is drawn before
void pass_on(rec::Type t, const void* data, size_t bytes);   // straight to the renderer
std::string setting(const char* name, const char* variable);
bool full_detail();                                     // nothing simplified in the distance (level.cpp)
void add_level(); void add_models(); void add_effects(); void add_text(); void add_pause(); void add_wide();
extern int above;                                       // as side: lines added above and below, when the picture is higher than 4:3
extern int side, pin;                                   // widescreen (wide.cpp): added left and right of the console's 512; which layer is drawn now, and where it is pinned: rec::Pin
extern bool hud_running;                                // what is drawn now lies over the whole world, whatever its distance
extern bool menu_page, doors_shut;                      // this picture is a page of the menus, so a wall stands round it (settings.ini: menu_border, not "black"); of which only the closed doors are seen
extern bool nothing_new;                                // the game draws nothing on this step (another mode begins): the last picture stays, and so does its shape
extern bool world_drawn;                                // this picture shows the 3D world, so it may be wide
int message_place(); void hud_picture(u32 id, int x, int y);
float view_above();                                     // the same above and below; only one of the two is ever more than 0
float view_side();                                      // added left and right of the picture by the shape the player chose
struct Pinned { int before; explicit Pinned(int as) : before(pin) { pin = as; } ~Pinned() { pin = before; } };       // what is put in the meantime belongs there
int low_menu(int y);                                    // the pin for something at this height: the buttons a menu names stay at the bottom
bool layered();                                         // the picture is wide, or the HUD or menus have another size

struct Camera {                                         // the maths unit's settings, made by the caller
    float m[3][3], t[3], ox, oy, h;
    explicit Camera(std::nullptr_t) : m{}, t{}, ox(0), oy(0), h(0) {}
    Camera() {
        const u32* c = cpu->gte_ctrl; const s16 r[9] = {s16(c[0]), s16(c[0] >> 16), s16(c[1]), s16(c[1] >> 16), s16(c[2]), s16(c[2] >> 16), s16(c[3]), s16(c[3] >> 16), s16(c[4])};
        for (int i = 0; i < 9; ++i) m[i / 3][i % 3] = r[i] / 4096.0f;
        for (int i = 0; i < 3; ++i) t[i] = float(s32(c[5 + i]));
        ox = s32(c[24]) / 65536.0f; oy = s32(c[25]) / 65536.0f; h = float(c[26] & 0xffff);
    }
    Seen see(int x, int y, int z) const { return at(float(x), float(y), float(z)); }
    Seen at(float x, float y, float z) const {
        float q[3]; for (int i = 0; i < 3; ++i) q[i] = m[i][0] * x + m[i][1] * y + m[i][2] * z + t[i];
        return {q[0] * h + ox * q[2], q[1] * h + oy * q[2], q[2]};
    }
};
inline u32 pixel(const Seen& p) {                             // as the maths unit would have rounded it
    const float z = p.z < 1 ? 1 : p.z; auto r = [](float v) { return v < -1024 ? -1024 : v > 1023 ? 1023 : int(std::floor(v)); };
    return u32(r(p.x / z) & 0xffff) | u32(r(p.y / z)) << 16;
}
inline int depth(float z) { return z <= 0 ? 0 : z >= 65535 ? 65535 : int(z); }
inline u32 place_in(u32 slots, int z, int least, int most) { const int d = z - 0x4000, slot = d * d >> 16; return slot > 0x1000 || slot < least || slot > most ? 0 : slots - u32(slot) * 4; }     // the place in the depth list for this distance, or 0
inline bool off_screen(const Seen* c, int count) {      // all of it beyond one edge, or behind the camera
    int all = 31; for (int i = 0; i < count; ++i) all &= (c[i].x < -side * c[i].z) | (c[i].x >= (512 + side) * c[i].z) << 1 | (c[i].y < -above * c[i].z) << 2 | (c[i].y >= (256 + above) * c[i].z) << 3 | (c[i].z <= 0) << 4; return all;
}
constexpr u32 Next = at(0x80096c48, 0x80096fc8), Limit = at(0x80096b58, 0x80096ed8), View = at(0x80096018, 0x80096384);   // drawing memory: next free word, end; the view being drawn
// Which way a triangle is wound on the screen. Right even when a corner is behind the camera.
template <class P> bool negative(const P& a, const P& b, const P& c) {
    return double(a.x) * (double(b.y) * c.z - double(c.y) * b.z) - double(a.y) * (double(b.x) * c.z - double(c.x) * b.z) + double(a.z) * (double(b.x) * c.y - double(c.x) * b.y) < 0;
}
}
