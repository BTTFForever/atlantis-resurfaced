// Objects, first half, translated exactly: missiles and weapons, the radio where the player changes character, pick-ups, traps, lifts, platforms,
// things to push or search, and what follows a path. Units: positions and speeds are 22.10 fixed point, angles 4096 a turn.
#pragma once
#include "native.h"

namespace atl {
void add_objects();                                     // family "objects"

namespace objects {
// Entity: the parts this code uses. The blocks it points to: script state, body, what a monster has in mind or the player's control, its placement in
// the level, scratch words of its own kind, its route along a path, the place of a mark without a body.
constexpr u32 FLAGS = 0, FLAGS2 = 4, SCRIPT = 8, BODY = 0x0c, MIND = 0x10, CONTROL = 0x14, PLACEMENT = 0x18, SCRATCH = 0x1c, ROUTE = 0x20, MARK = 0x24, OWNER = 0x38, NEXT = 0x40, LISTED = 0x9e,
              CLASS = 0xa4, SIDE = 0xa6, KIND = 0xa7, SOUNDS = 0xaa;        // SOUNDS: how many it is making. Of the player KIND is the character
enum Flags : u32 { Off = 1, Solid = 2, OwnUpdate = 0x10, NeedsDoor = 0x40, Drawn = 0x80, JustMade = 0x100, Finished = 0x200, NoGroundEffect = 0x100000 };
enum Flags2 : u32 { UnseenByPlayer = 1, CannotBeHurt = 0x80, HitsMonsters = 0x100, Turns = 0x2000, FallsOff = 0x4000, PushedFreely = 0x18000, NoDamage = 0x80000, NotATarget = 0x1000000 };
enum List : u32 { Near = 1, Characters = 5, Triggers = 8, Others = 9, Movable = 10 };
enum Character : u8 { Milo = 0, Mole = 1, Audrey = 2, Vinny = 4, Kida = 5 };

constexpr u32 NOW = 4, WANTED = 0x0c, SHOWN_NEXT = 0x10;                    // script state: animations
constexpr u32 HURT = 0x58;                              // mind: the animation of a monster that is hit

// Body: +0 position
constexpr u32 SPEED = 0x18, MOVED = 0x24, ROLL = 0x28, PITCH = 0x2a, HEADING = 0x2c, ROLL_SPEED = 0x30, PITCH_SPEED = 0x34, TURN = 0x38, SCALE = 0x48, TINT = 0x54, FILE_ = 0x58, SKELETON = 0x5c,
              MODEL = 0x64, COUNT = 0x68, OPACITY = 0x6a, SECTION = 0x6c, DAMAGE = 0x6e, TOUCHED = 0x70, BODY_FLAGS = 0x74, GROUND = 0x77, STEP = 0x7a, MATERIAL = 0x7b, FLOOR = 0x84,
              STANDS_ON = 0x94, HIT_BY = 0xa0, SIZE = 0xa8, CENTRE = 0xaa;
// MOVED: the square of the way it went in the last step. COUNT: steps left, mostly. DAMAGE: below zero when a missile has hit: -1 something hard, -2 a monster.
// Other kinds of object keep numbers of their own in DAMAGE, COUNT and TOUCHED.

// Placement in the level: +0 place, in whole units and with the height second; four links to others; numbers that mean something else for each kind of object
constexpr u32 LINKS = 0x12, A = 0x1a, B = 0x1c, C = 0x1e, D = 0x20, E = 0x22, F = 0x24, PLACED_HEADING = 0x2c, USED = 0x36, STATE = 0x38, NUMBER = 0x44;
enum State : u32 { On = 1, Stopped = 8, Down = 0x10, Up = 0x20, Third = 0x100 };

// Route along a path: +0 place, +0xc the point it goes to, +0x30 roll, pitch and heading. The path: +0 how many points, then 24 bytes each.
constexpr u32 GOAL = 0x0c, ANGLES = 0x30, ROUTE_PITCH_SPEED = 0x3c, ROUTE_TURN = 0x40, BEFORE = 0x44, ROUTE_SPEED = 0x48, SHARPEST = 0x4c, ROUTE_FLAGS = 0x50, ARRIVES = 0x54, EVENT = 0x58, EVENT_VALUE = 0x5a,
              PATH = 0x5c, POINT = 0x60;
constexpr u32 POINT_PLACE = 0x0c, POINT_KIND = 0x1c, POINT_VALUE = 0x1e, POINT_SECOND = 0x20, POINT_BYTES = 24;
enum RouteFlags : u32 { Flat = 1, JustPassed = 2, HasEnds = 4, AtEnd = 8, AtStart = 0x10, LeansIn = 0x20, LeansOut = 0x40 };     // Flat: the height does not count for arriving

// Markers in the models
enum Marker : u32 { FirstOfFuse = 0x7000016, Muzzle = 0x7000016, JetMouth = 0x7000004, Middle = 0x7008002 };                    // Middle also gives a radius, after its place
}
}
