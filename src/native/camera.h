// The game's camera, translated exactly: the camera that follows Milo, scripted shots, camera triggers in the levels, and the matrices of the view.
// Units: positions are 1024 to one unit of distance; 4096 = one full turn; "16.16" numbers have 65536 = 1.
#pragma once
#include "native.h"

namespace atl {
void add_camera();                                      // family "camera"

namespace camera {
// The camera's settings, one block at r32(player + 0x14). The camera's own place is a body like any other, at r32(camera entity + 0xc).
constexpr u32 GOAL_EYE = 0x1c, LOOK = 0x28, GOAL_LOOK = 0x34,   // where the camera should go; what it looks at, and what it should look at
              FIXED_PLACE = 0x40,                       // for Fixed: the given place; 0 0 0 once it has been taken over
              SHAKE_LEFT = 0x4c, SHAKE_STEPS = 0x50, SHAKE_SIZE = 0x54, SHAKE_RAMP = 0x58,
              GLIDE_STEPS = 0x5c, HEADING = 0x60,       // heading: from the player to the camera
              VIEW_HEADING = 0x62, VIEW_PITCH = 0x64,   // first person: where Milo looks
              ROLL = 0x66, VIEW_ANGLE = 0x68, MODE = 0x69;  // the angle of view is in degrees
enum Mode : s32 {
    Normal = 0,                                         // follows Milo and turns by the stick, or by itself to get behind him
    FirstPerson = 1,
    Fixed = 2,                                          // from a given place, or from around Milo while that place cannot be seen
    Glide = 3,                                          // to a given place, each step a part of the way that is left
    Behind = 4,                                         // turns quickly to get behind Milo
    Snap = 5                                            // at the given place at once
};

// The same as the game's functions, for native code. Places are addresses of three words in game memory; 0: not given.
void set_mode(s32 mode, u32 eye, u32 look, s32 steps, u32 view_angle);  // steps 0: also puts the camera there now
void jump_to(u32 eye, u32 look);
void snap_current();
struct Exact { double view[9], sky[9]; };               // rows first, 1.0: what build_view rounded to whole steps of 4096 to a turn, which shows as small jumps when the camera turns slowly
extern Exact exact;
void build_view();                                      // build_view_matrices, 80041278 / 80041438. Its hook belongs to motion.cpp, which can call this instead of original()
}
}
