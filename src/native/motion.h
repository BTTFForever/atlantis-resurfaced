// Smooth motion: where things were one drawn step ago (docs/SMOOTH_MOTION.md). The renderer moves every corner from there to where it is now.
#pragma once
#include "draw.h"
#include <vector>

namespace atl {
struct Past { Camera cam{nullptr}; s32 frame = 0; std::vector<s16> corners; };       // a mesh's last step: its place, its picture of a flip-book, its corners if they move by themselves
enum : u32 { SkyOwner = 1 };

void add_motion();
bool motion_wanted();                                   // settings.ini: frame_rate is not "original"
void motion_shown();                                    // the game shows a finished picture; what it draws next is another one
void motion_ready();                                    // draw.cpp: the picture being made shows the world, so it can be smooth
void motion_flat();                                     // from here on this picture is HUD: nothing in it stands still in the world
u32 motion_object(u32 owner);                           // the game draws this character, object or shadow now; 0: the level itself. Returns the one before
void motion_fine(Camera& c);                            // the game places the camera and things on whole units, which trembles between steps: this mesh's exact place
struct FinePlace { double m[9], t[3]; };                 // rows first; as the camera sees it, 1.0 and whole units
void motion_exact(const FinePlace* p);                  // the next meshes are drawn with this place, which the game rounded; null: no more
void motion_fine_turn(Camera& c, bool sky = false);      // only the camera's exact direction
void motion_fine_world(Camera& c);                      // the same for points given from the camera's section (trails, weather)
const Past* motion_past(u32 mesh, const Camera& now, s32 frame = 0);   // null: new, or it jumped
void motion_corners(u32 mesh, const std::vector<s16>& corners);                     // of the mesh just asked about, for the next step
bool motion_waves(u32 mesh);                            // the game moves this mesh's corners by itself (water)
Seen motion_still(const Seen& now, const float* moved = nullptr);                   // a step ago, for something that stands still in the world, or came from there by "moved"
bool motion_place(u32 thing, const s32* at, float* moved);                          // a sprite at this place (1024 to a unit): how far away it was a step ago
}
