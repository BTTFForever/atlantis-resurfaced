// The frame record: what the game asked to be drawn, in order. Made by src/native/draw.cpp, read by the renderer (reader.h).
#pragma once
#include <cstdint>
#include <cstddef>

namespace rec {
enum Type : uint32_t {
    Memory = 1,      // 1024x512 16-bit video memory as it is now: after a saved state is loaded
    List = 2,        // drawing packets in drawing order: u32 address, u32 words, then the words; repeated
    Upload = 3,      // Rect, then w*h 16-bit pixels
    Move = 4,        // Rect from, then s16 x, y
    Clear = 5,       // Rect, then u32 colour 0xBBGGRR
    Display = 6,     // the game's display settings (Display_): the picture is finished
    Show = 7,        // u32 0 or 1: screen off or on
    Faces = 10,      // Face[]: polygons of the next List that native code drew in 3D, each before the packet at "word"
    Keep = 12,       // Rect: put a copy of this part of the picture aside (pause screen)
    Copy = 13,       // Rect from, then s16 x, y: copies a part of the picture. The game's video memory is left alone
    Kept = 14,       // s16 x, y, u32 colour 0xBBGGRR: draws what was put aside, as greys in this tint
    Side = 15,       // Side_: how much wider than the console's the picture is
    Was = 16,        // Place[4] for each of the Faces just before: where their corners were at the last drawn step, and how they looked
    Step = 17,       // Step_: all of this picture's Lists have been sent
};
struct Rect { int16_t x, y, w, h; };
struct Display_ { Rect area, screen; uint8_t interlaced, rgb24, pad[2]; };   // Sony's DISPENV
struct Side_ { float side; uint32_t wide; float wall = -1, was = -1; uint32_t shut = 0; float above = 0, lines = 240; };      // console units added left and right (above: lines added above and below the picture's own "lines"); wide 0: this picture (menu, movie) stays 4:3. wall: how bright the wall round a menu page is, below 0: none; was: at the last step. shut: only the closed stone doors are seen
static_assert(sizeof(Rect) == 8 && sizeof(Display_) == 20);
struct Place { float x, y, z; uint32_t colour; float amount; uint16_t u = 0xffff, v = 0xffff; };      // x, y on the screen times z; z is the distance; colour and amount of fog as in FaceCorner; u, v: only for reflections, which slide over their texture
struct Step_ { uint32_t smooth, steps; float rate; };    // smooth: the picture may be drawn between the last step and this one; steps: of the game since the last picture; rate: steps a second
enum Pin { PinLeft = 1, PinRight = 2, PinSides = 3, HudLayer = 4, MenuLayer = 8, TextLayer = 12, Layers = 12, PinBottom = 16 };   // packet 0xe8000000 | this: what follows belongs there. TextLayer: message boxes, with the line that stays where it is << 8
// Deep: hidden where something else is clearly nearer (docs/DEPTH.md). Small: part of a thing, not of the level.
// For pictures between two steps. Gone: no longer to be seen at the end of this one. OneSided: only seen from the side where its first three corners are wound as Wind says.
enum FaceFlag : uint16_t { Textured = 1, SeeThrough = 2, Raw = 4, NoPage = 8, Effect = 16, Flat = 32, Whole = 64, Deep = 128, Small = 256, Front = 512,
                         OneSided = 2048, Wind = 4096, Gone = 8192 };
                                                         // NoPage: leaves the page for what follows as it was. Effect: smoke, lights; Flat: 2D. Whole: from the left edge of the picture to the right, however wide it is.
struct FaceCorner { float x, y, z; uint32_t colour; uint16_t u, v; uint32_t fog = 0; float amount = 0; };   // position as in Place; colours 0xBBGGRR; amount of fog: 0 none, 1 all, may go beyond
struct Face { uint32_t word; uint16_t count, page, palette, flags; uint8_t u0, v0, u1, v1; FaceCorner c[4]; float push = 0, spare[3] = {}; };   // two (a line), three or four corners, in strip order; page and palette as in Sony's packets
                                                         // u0 to v1: the part of the page the texture is in, when the corners show only a piece of it; else 0
                                                         // push: the game wants it drawn as if it were this much further away (or nearer, below 0)
static_assert(sizeof(Face) == 144);
// In a List, the made-up command 0xE8000000 | 0, 1 or 2: what follows stays put, or moves out to the left or right side of a wide picture.
// A clip edge (0xE3, 0xE4) with bit 20 set is 1024 less: left of the console's picture. With bit 21 set its line is 512 more than meant, counted from the top of the first buffer, or with bit 22 the second:
// above or below the console's picture.
}
