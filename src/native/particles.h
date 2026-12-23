// Effects, translated exactly: particles and what each kind of them does, emitters, trails and lightning, debris, weather, shadows of characters.
// Nothing here makes drawing packets: trails, sprites and weather are drawn in effects.cpp, the shadow's model by the model drawing.
// Units: positions and speeds are 22.10 fixed point (trails: 16.16), angles 4096 a turn, sizes 1024 for full size.
#pragma once
#include "maths.h"

namespace atl {
void add_particles();                                   // family "particles"

namespace particles {
// Particle. The list runs from the newest to the oldest. The free ones hang together by NEXT.
constexpr u32 NEXT = 0, NEWER = 4, PLACE = 8, SPEED = 0x14, FILE_ = 0x20, COLOUR = 0x24, ANGLES = 0x28, TEXTURE = 0x2e, OWN_A = 0x30, OWN_B = 0x34, OWN_C = 0x38, HALF_A = 0x3c, HALF_B = 0x3e, HALF_C = 0x40,
              FLAGS = 0x42, SIZE = 0x44, LIFE = 0x46, SECTION = 0x48, OPACITY = 0x4a, DAMAGE = 0x4c, KIND = 0x4e, REACH = 0x50, IMPORTANCE = 0x51, HANDLER = 0x54, OWNER = 0x58, BYTES = 0x5c, COUNT = 200;
// OWN_... and HALF_...: numbers each kind uses in its own way. LIFE: steps left. OPACITY: 256 is full.
enum Flags : u32 { Fresh = 1, Ends = 2, Falls = 4, Coloured = 8, ThroughA = 0x20, ThroughB = 0x40, LiesFlat = 0x80, Turned = 0x100, StaysUnseen = 0x200, SlowsDown = 0x400, Hits = 0x1800, Hidden = 0x2000 };

// A kind, in the table: file and texture, flags, size, life, IMPORTANCE, colour, REACH, DAMAGE, handler
constexpr u32 KIND_TEXTURE = 4, KIND_FLAGS = 8, KIND_SIZE = 0x0c, KIND_LIFE = 0x10, KIND_IMPORTANCE = 0x12, KIND_COLOUR = 0x14, KIND_REACH = 0x15, KIND_DAMAGE = 0x16, KIND_HANDLER = 0x18;
// The kinds this code looks at or makes itself
enum Kinds : u32 { SmallRipple = 0x0c, Bubble = 0x0e, SmallDroplet = 0x0f, Dust = 0x15, Grit = 0x16, HugeRiser = 0x2b, NearScatterA = 0x2d, NearScatterB = 0x32, NearScatterC = 0x33, OrbitA = 0x34, OrbitB = 0x35, Drip = 0x3f, Spiral = 0x47 };

// Emitter settings. The upright number comes before the second flat one here. RATIO_...: 1024 keeps the speed.
constexpr u32 EM_MODEL = 0, PUSH_X = 4, RATIO_X = 8, PUSH_Z = 0x0c, RATIO_Z = 0x10, PUSH_Y = 0x14, RATIO_Y = 0x18, BOUNCE = 0x1c, END_EFFECT = 0x20, ALIVE = 0x24, SPIN = 0x28, TURN = 0x2c, STEPS = 0x30, HEADING_FROM = 0x32,
              HEADING_TO = 0x34, PITCH_FROM = 0x36, PITCH_TO = 0x38, FADE_IN = 0x3a, FADE_OUT = 0x3b, GROW = 0x3c, SHRINK = 0x3d, MOST = 0x3e, EACH_STEP = 0x3f, EM_LIFE = 0x40, START_RADIUS = 0x41, GOES_ON = 0x44,
              SLOWEST = 0x45, FASTEST = 0x46, ITEMS = 0x48;
// What an emitter remembers of each thing it made: age, speed, how much it fades and grows a step. FADE_IN and GROW: steps, FADE_OUT and SHRINK: from this age.
constexpr u32 ITEM_AGE = 0, ITEM_SPEED = 4, ITEM_SIZE = 0x10, ITEM_FADE_IN = 0x14, ITEM_FADE_OUT = 0x16, ITEM_GROW = 0x18, ITEM_SHRINK = 0x1a, ITEM_BYTES = 0x1c;

// Point of a trail: two places, the edges of the ribbon, the next (older) point. A list: its first point, and what it belongs to (owner << 8 | which one | Beam).
constexpr u32 EDGE_A = 4, EDGE_B = 0x10, SPREAD = 0x1c, BELONGS = 0x28, POINT_FLAGS = 0x2c, POINT_KIND = 0x2d, WAVE_A = 0x2e, WAVE_B = 0x30, POINT_LIFE = 0x32, POINT_BYTES = 0x34, POINTS = 128, LISTS = 32;
enum PointFlags : u32 { ListNumber = 0x3f, UnderWater = 0x40, Shown = 0x80 };
constexpr u32 Beam = 0x80, Orphan = 0xffffffff;         // a beam is made at once and goes with its owner; other trails fade out by themselves
// A kind of trail, 16 bytes: how long a point lives, its flags, the colour
constexpr u32 TRAIL_LIFE = 0, TRAIL_FLAGS = 1;
enum TrailFlags : u32 { WidensOneSide = 2, Smokes = 4, NeverAges = 8, WidensBothSides = 0x10 };

// Weather: +0 its 128 points, +4 the body it is about, then the settings, 20 bytes: number, direction, length, speed, sway, the box, two colours
constexpr u32 ABOUT = 4, SETTINGS = 0x0c, NUMBER = 0, DIRECTION = 2, LENGTH = 4, FALL = 5, SWAY = 6, BOX_FLAT = 8, BOX_HIGH = 10, COLOURS = 12, SETTING_BYTES = 20, WEATHER_SECTION = 0x2c, WEATHER_KIND = 0x2e;
}
}
