// Smooth motion: where things were one drawn step ago (docs/SMOOTH_MOTION.md). The renderer moves every corner from there to where it is now.
#pragma once
#include "draw.h"
#include <array>
#include <vector>

namespace atl {
struct Past { Camera cam{nullptr}; s32 frame = 0; std::vector<s16> corners; std::vector<u32> colours; };       // a mesh's last step: its place, its picture of a flip-book, its corners if they move by themselves, its colours
enum : u32 { SkyOwner = 1 };

void add_motion();
bool motion_wanted();                                   // settings.ini: frame_rate is not "original"
void motion_shown();                                    // the game shows a finished picture; what it draws next is another one
void motion_flat();                                     // from here on this picture is HUD: nothing in it stands still in the world
u32 motion_object(u32 owner);                           // the game draws this character, object or shadow now; 0: the level itself. Returns the one before
void motion_fine(Camera& c);                            // the game places the camera and things on whole units, which trembles between steps: this mesh's exact place
struct FinePlace { double m[9], t[3]; };                 // rows first; as the camera sees it, 1.0 and whole units
void motion_exact(const FinePlace* p);                  // the next meshes are drawn with this place, which the game rounded; null: no more
void motion_fine_turn(Camera& c);                        // only the camera's exact direction
void motion_sky(double up);                              // the next sky's height above the eye, in units: the game takes whole ones, and a sky is so small that one is several pixels
void motion_fine_sky(Camera& c);                         // the exact place of that sky
bool motion_fine_still(const double* turned, const double* place, FinePlace& to);        // for motion_exact: an object that stands still in the level, turned (rows first, 1.0) at this place (whole units). The maths unit has its rounded place
void motion_fine_world(Camera& c);                      // the same for points given from the camera's section (trails, weather)
const Past* motion_past(u32 mesh, const Camera& now, s32 frame = 0);   // null: new, or it jumped
void motion_corners(u32 mesh, std::vector<s16>* corners, std::vector<u32>& colours);      // of the mesh just asked about, for the next step; takes them
// Colours glide too, unless they switch: a light passing by, a fade, a pulse; not a blow, a lamp switched on, another line chosen.
u32 motion_glides(u32 before, u32 now, int most = 96);  // the colour to start from: "before", or "now" if it is too far
u32 motion_colour(u32 thing, u32 now);                  // of a thing with an address of its own: its colour a step ago. Asked again in the same picture: the same answer
u32 motion_colour_before(u32 thing, u32 otherwise);     // the same without saying what it is now
u32 motion_mesh();                                      // a number for the mesh just asked about
void motion_reflects();                                 // the mesh just asked about is a mirror: its texture slides as it turns
void motion_model_colours(u32 mesh, u32 nth, const rec::Face& f, std::array<rec::Place, 4>& was);        // a triangle of a model, known by its mesh and its number in there
struct Shape2D { float off[4][3]; u32 colour, what; };  // a sprite's corners around its middle, its colour, its texture
bool motion_shape(u32 thing, const Shape2D& now, Shape2D& before);        // false: new, or it changed at once
// 2D: texts, pictures, boxes. Each piece belongs to an item, and starts where the same item's same piece was, if the item was there in the last picture and goes on
// gliding: from rest at most 6 units a step, else on in the same direction. Everything else jumps, as the game means it to.
void motion_item(u32 what, float x, float y);           // from here on: this item (its picture, or its letters), with its corner here
void motion_item_ends();
void motion_flat_face(const rec::Face& f, int layer, std::array<rec::Place, 4>& was);
struct Gliding { u32 before; bool ordered; explicit Gliding(u32 what, bool by_order = false); ~Gliding(); };       // what is drawn in here slides, turns and fades, however fast. by_order: 2D items are known by their order, as the digits of a counter
bool motion_waves(u32 mesh);                            // the game moves this mesh's corners by itself (water)
Seen motion_still(const Seen& now, const float* moved = nullptr);                   // a step ago, for something that stands still in the world, or came from there by "moved"
bool motion_place(u32 thing, const s32* at, float* moved, int left = 0);                          // a sprite at this place (1024 to a unit): how far away it was a step ago
}
