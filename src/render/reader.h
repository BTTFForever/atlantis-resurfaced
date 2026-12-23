// Turns the frame record into triangles, texture changes and finished pictures. Knows nothing about Vulkan.
#pragma once
#include "record.h"
#include <vector>

namespace gfx {
enum Flag : uint32_t { Textured = 1, Raw = 2, SeeThrough = 4, ModeShift = 3, SolidPart = 32, DarkPart = 64, FilterShift = 8, DepthTest = 4096, DepthWrite = 8192, ShowDepth = 16384 };
enum Filter : uint32_t { Original, Smooth, Sharp, Aniso2, Aniso4, Aniso8, Aniso16, Soft };  // as in scene.frag
enum Kind { World, Effects, Flat };
struct Vertex { float x, y, w; uint32_t colour; uint16_t u, v; uint32_t tex, flags; uint32_t fog = 0; float amount = 0; uint32_t limits = 0; float depth = 0; uint32_t slide = 0; };      // slide: this texture scrolls and is between two steps: where it begins (8 bits), its height (9), how far to look down, in 64ths (signed, 15)   // limits: the texels it may use, u and v from, u and v to, 8 bits each
struct Box { int x, y, w, h, in = -1; };                // in: y counts from the first line of this screen buffer (0, 1) and may lie above or below the console's picture; -1: from the first of all

struct Output {                                         // what the renderer has to do, in order
    virtual void draw(const Vertex* v, int count, const Box& clip, bool subtract) = 0;
    virtual void textures(const Box& changed) = 0;      // Reader::store changed here
    virtual void show_store(const Box& area) = 0;       // copy this part of the store to the screen picture as it is
    virtual void width(float side, float above, float lines, bool wide) = 0;     // the drawing area is this much wider, left and right, or higher, above and below a picture of so many lines; wide: so is the picture shown
    virtual void wall(float) {}                         // Side_::wall
    virtual void stone(int) {}                          // the closed doors stand in the picture that begins at this line, and nothing else yet
    virtual void keep(const Box& area) = 0;             // put this part of the screen picture aside
    virtual void copy(const Box& from, int x, int y) = 0;
    virtual void kept(int x, int y, uint32_t tint) = 0;  // draw what was put aside, grey and tinted
    virtual void picture(const Box& area, bool rgb24, bool on) = 0;
    virtual void new_depth() {}                         // what is drawn next has nothing to do with what was drawn before
    virtual ~Output() = default;
};

class Reader {
public:
    explicit Reader(Output& o) : out(o), store(1024 * 512) {}
    void take(rec::Type t, const void* data, size_t bytes);
    const uint16_t* pixels() const { return store.data(); }
    unsigned long unknown = 0, native = 0;
    uint32_t filter[3] = {Original, Original, Original};         // by Kind
    float hud_scale = 1, menu_scale = 1; bool stretched = false;     // sizes 0.5 to 1; stretched: the HUD and menus as wide as the picture
    float blend = 1;                                    // below 1: this far on the way from the last step to this one
    bool depth = true;                                  // false: only the game's drawing order decides what is in front
    bool show_depth = false;                            // the depth buffer itself: near is white, far is black
    bool moved = false;                                 // drawn once more, but the textures are already as they are after this step
    void fresh() { rank = 0; slides.clear(); out.new_depth(); }         // a picture begins, or is drawn once more
    int drawn_at() const { return dy; }                 // the line of the store where the picture drawn last begins
    bool again = false;                                 // the lists come once more: only draw, the textures have been seen to
    bool exact = true;                                  // false: whole-pixel corners and flat textures, as on the console
private:
    void list(const uint32_t* w, size_t n);
    void packet(const uint32_t* w, size_t n);
    void face(const rec::Face& f, const rec::Place* was);
    void triangle(const Vertex& a, const Vertex& b, const Vertex& c);
    void emit(const Vertex* v, int count, const Box& clip);
    void line(Vertex a, Vertex b);
    void find_slides(const uint32_t* w, size_t n);
    uint32_t slide(const rec::Face& f) const;
    struct Slide { int x, y, w, h, by; }; std::vector<Slide> slides;       // scrolling textures: their place in the store, and how many lines down they went in this step
    void upload(rec::Rect r, const uint16_t* p);
    void move(int sx, int sy, int dx, int dy, int w, int h);
    void fill(int x, int y, int w, int h, uint32_t colour);
    Output& out; std::vector<uint16_t> store; std::vector<rec::Face> faces; std::vector<rec::Place> was; uint32_t rank = 0;
    float side = 0, above = 0, lines = 240; struct Edge { int at = 0, in = -1; } up, down; bool wide = false, shut = false; struct Map { float ax = 1, bx = 0, ay = 1, by = 0; } map; int pin = 0;    // console units to where the layer drawn now goes
    int left = 0, right = 511, dx = 0, dy = 0; uint32_t page = 0; bool on = true;
    Box clip() const {                                  // the console's full width stands for all of ours
        // The game's own window ends a line above the last one. A television hid that; here it was a black line. What empties the picture goes as far: see fill().
        Edge down = this->down; if (left <= 0 && right >= 511 && down.at == int(lines) - 2 + (down.in >= 0 ? higher() : down.at >= 256 ? 256 : 0)) ++down.at;
        const int e = extra(), l = left == 0 ? -e : left, r = right == 511 || right == 512 ? 511 + e : right; if (!wide || above <= 0) return {l, up.at, r - l + 1, down.at - up.at + 1};
        if (up.in >= 0) return {l, up.at, r - l + 1, down.at - up.at + 1, up.in};
        const int in = up.at >= 256, a = up.at - in * 256, b = down.at - in * 256, more = higher(); const bool view = left <= 0 && right >= 511 && a < 60 && b >= 180;      // the whole view, or that of a cutscene, whose bars go to the outer edges
        return {l, view ? a - more : a + shift, r - l + 1, view ? b - a + 1 + 2 * more : b - a + 1, in};
    }
    void place(int as);
    bool moves(bool in2d) const { return pin || (in2d && stretched && wide); }
    int higher() const { return wide ? int(above + 0.999f) : 0; }
    float moved_by(int as) const;                       // how far what is pinned there goes up (below 0) or down with the edges of a higher picture
    int shift = 0;                                      // the same for the clip window now set
    int extra() const { return wide ? int(side + 0.999f) : 0; }
};
}
