// The three levels in a vehicle, translated exactly: the submarine and the Leviathan (code block 16), the truck chase (17), the flight in the Ketak (20).
// The player's vehicle is the player entity itself; each block has its own update for it, called once a step instead of Milo's.
// Units: positions and speeds are 22.10 fixed point, angles 4096 a turn, scales 1024 for full size. The models look backwards: a vehicle moves against its heading.
#pragma once
#include "native.h"

namespace atl {
void add_lv_ride();                                     // family "lv_ride"

namespace ride {
// Entity: the parts this code uses. The blocks it points to: script state, body, what a monster has in mind or the player's control, its placement in the level,
// scratch words of its own kind, its route along a path, the entity that made it.
constexpr u32 FLAGS = 0, FLAGS2 = 4, SCRIPT = 8, BODY = 0x0c, CONTROL = 0x14, PLACEMENT = 0x18, SCRATCH = 0x1c, ROUTE = 0x20, MARK = 0x24, OWNER = 0x38, LISTED = 0x9e, SIDE = 0xa6, KIND = 0xa7;
enum Flags : u32 { Drawn = 0x80, JustMade = 0x100, Finished = 0x200, Trails = 0x300000, Aims = 0x2000000 };
enum Flags2 : u32 { Blinks = 0x80, Skids = 0x4000 };
enum List : u32 { InShade = 4, OnFloor = 0x80 };        // bits of LISTED
constexpr u32 NOW = 4, WANTED = 0x0c;                   // script state: animations
// Body: +0 position
constexpr u32 SPEED = 0x18, MOVED = 0x24, ROLL = 0x28, PITCH = 0x2a, HEADING = 0x2c, ROLL_SPEED = 0x30, PITCH_SPEED = 0x34, TURN = 0x38, SCALE = 0x48, SKELETON = 0x5c, HEALTH = 0x68, OPACITY = 0x6a,
              SECTION = 0x6c, DAMAGE = 0x6e, TOUCHED = 0x70, BODY_FLAGS = 0x74, GROUND = 0x77, STEP = 0x7a, WATER = 0x78, ACTION = 0x79, TRAIL_LENGTH = 0x7b, FLOOR = 0x84, HIT_WITH = 0x9c, HIT_BY = 0xa0,
              SIZE = 0xa8, CENTRE = 0xaa;
enum BodyFlags : u32 { PushedByMap = 0x20000, PushedByObject = 0x40000, Pushed = 0x60000, Touching = 0x70000 };
// DAMAGE: what touching it costs; -1 and -2 once it has hit something or was hit, -99 set by the Leviathan on what hit it. HEALTH: steps left of a shot, 0 or less for a monster that dies.
constexpr u32 ROLL_OF_VIEW = 0x66, CAMERA_MODE = 0x69, IDLE_SCRIPT = 0x74, UNHURT = 0xa2;                               // the player's control
// Route along a path: +0 place, +0x30 roll, pitch and heading
constexpr u32 ROUTE_ANGLES = 0x30, ROUTE_TURN = 0x40, POINT_BEFORE = 0x44, ROUTE_SPEED = 0x48, SHARPEST = 0x4c, ROUTE_FLAGS = 0x50, EVENT = 0x58, EVENT_VALUE = 0x5a, PATH = 0x5c, POINT = 0x60, ROUTE_WORDS = 25;
constexpr u32 POINT_PLACE = 0x0c, POINT_BYTES = 24;
// Placement in the level: +0 place in whole units, the height second; links to others; A to F: numbers that mean something else for each kind
constexpr u32 LINKS = 0x12, OPT_A = 0x1a, OPT_B = 0x1c, OPT_C = 0x1e, OPT_D = 0x20, OPT_F = 0x24, PLACED_HEADING = 0x2c, STATE = 0x38;
enum State : u32 { Waits = 1, Leaves = 0x100 };         // signals to the vehicle: stands on its path until a scene is over; goes out through the gate

// Helm of the submarine, at r32(0x800a3c5c / 0x800a4000), 0x6c bytes. HELD: steps in which the stick does nothing. The points of the path change FIGHTS and PUSH_WANTED (path_node_event).
constexpr u32 SIDE_STICK = 0x20, UP_STICK = 0x24, SIDE_OFFSET = 0x28, UP_OFFSET = 0x30, UP_WAVE = 0x46, SIDE_WAVE = 0x48, AIM_ROLL = 0x4a, AIM_PITCH = 0x4c, AIM_HEADING = 0x4e, FIGHTS = 0x50, HELD = 0x54, PUSH = 0x58, PUSH_WANTED = 0x5c,
              ANGLES_A = 0x60, ANGLES_B = 0x66, HELM_BYTES = 0x6c;

// The truck, at r32(0x800a23bc / 0x800a27bc), 0x60 bytes. TRUCK_SPEED: 1024 is one unit a step.
constexpr u32 TRUCK_SPEED = 0, SPEED_BEFORE = 4, STEER = 8, TURNING = 0x0c, TRUCK_HEADING = 0x10, LEAN = 0x18, LEAN_SPEED = 0x1c, TURNING_STEPS = 0x28, FUEL_CLOCK = 0x2a, WOBBLE = 0x2c, BURNING = 0x2e, VIEW_PITCH = 0x32,
              VIEW_SWING = 0x34, VIEW_STEER = 0x3a, WAS_AT = 0x3c, IS_AT = 0x48, WENT = 0x54, TRUCK_BYTES = 0x60;
constexpr s32 FullTank = 60;                            // one is used every 30 steps
}
}
