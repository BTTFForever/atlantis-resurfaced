// The player character (Milo or whoever is played), translated exactly: control on land, on ledges, walls and bars, in water, damage, death,
// weapons and the choice of hero. Units: positions and speeds are 22.10 fixed point, angles 4096 a turn.
#pragma once
#include "native.h"

namespace atl {
void add_milo();                                        // family "milo"

namespace milo {
// Entity: the parts the player's code uses. The four blocks it points to: script state, body, definition, control.
constexpr u32 FLAGS = 0, FLAGS2 = 4, SCRIPT = 8, BODY = 0x0c, CONTROL = 0x14, DEFINITION = 0x18, SOLID_STATE = 0x18, PATH_STATE = 0x20, LISTED = 0x9e, HERO = 0xa7, STEP_SOUND = 0xaa;
// Flags: 1 off, 4 falls, 0x80 drawn, 0x100 just made, 0x200 finished, 0x8000 dead or falling to it. Flags 2: 0x80 can't be hurt, 0x100000 dies.
// Script state: +4 animation now, +8 the one before, +0xc animation wanted.
constexpr u32 NOW = 4, PREVIOUS = 8, WANTED = 0x0c, FRAME = 0x20, FRAME_BEFORE = 0x24, TIME = 0x28, TIME_BEFORE = 0x2c;
// Body: +0 position, +0x18 speed
constexpr u32 SPEED = 0x18, TIRED = 0x24, ROLL = 0x28, PITCH = 0x2a, HEADING = 0x2c, ROLL_SPEED = 0x30, PITCH_SPEED = 0x34, TURN = 0x38, SCALE = 0x48, TINT = 0x50, FILE_ = 0x58, FALL = 0x66,
              DRAG = 0x68, OPACITY = 0x6a, PUSHED = 0x6e, TAKEN = 0x70, BODY_FLAGS = 0x74, GROUND = 0x77, WATER = 0x78, ACTION = 0x79, STEP = 0x7a, SHADOW = 0x80, FLOOR_SECTION = 0x82,
              FLOOR = 0x84, SURFACE = 0x88, POLY = 0x8c, RECORD = 0x90, STANDS_ON = 0x94, HIT_BY = 0xa0, TOUCHES = 0xa4, SIZE = 0xa8, CENTRE = 0xaa;
// Control: +0 the point held on to, +0xc the direction the wall faces, then:
constexpr u32 GRIP_FACING = 0x0c, GRIP_OWNER = 0x18, AIM_AT = 0x28, FOLLOWS = 0x4c, CAMERA_HEADING = 0x60, CAMERA_MODE = 0x69, HAND = 0x6c, HAND_BEFORE = 0x70, IDLE_SCRIPT = 0x74, PUSHES = 0x78,
              ABILITIES = 0x80, REACHED_WITH = 0x90, REACH_STEPS = 0x94, SINK_SPEED = 0x98, SCRIPT_MARK = 0x9c, SCRIPT_MARK2 = 0x9e, AIR = 0xa0, UNHURT = 0xa2, JUMP_BOOST = 0xa3, WET_STEPS = 0xa4,
              LANDED = 0xa5, STEPS_IN_AIR = 0xa6, PUSH_STEPS = 0xa8, DUST = 0xa9, SPLASHED = 0xab;
enum Abilities : u32 { CanClimb = 1, CanSwing = 2 };
enum InWater : u8 { Dry, Wading, Swimming };
enum FullAir : u32 { AIR_FULL = 1485 };                 // 15 to one mark of the meter

// The states are the animations; the script state holds the one now and the one wanted next.
enum Animation : u32 {
    Stand = 0x4000002, IdleLast = 0x4000006, Walk = 0x4000007, Run = 0x4000008, StartRun = 0x400000a,
    Jump = 0x400000b, JumpUp = 0x400000c, JumpDown = 0x400000d, RunJump = 0x400000e, RunJumpDown = 0x400000f, RunJumpLast = 0x4000010,
    Land = 0x4000011, LandRunning = 0x4000012, InScene = 0x4000013, Die = 0x4000016, DieRestart = 0x4000017,
    Attack1 = 0x4000018, Attack2 = 0x4000019, Attack3 = 0x400001a, TurnFrom = 0x400001e, TurnTo = 0x4000021,
    Hang = 0x4000022, PullUp = 0x4000025, ClimbUpB = 0x4000026, SwimFirst = 0x4000029, SwimStroke = 0x400002a, SwimEnter = 0x400002b, SwimUse = 0x400002c, SwimDead = 0x400002e, Drown = 0x400002f, Float = 0x4000030,
    StopRunning = 0x4000036, Fall = 0x4000038, LetGo = 0x4000039, UseItem = 0x400003b, Search = 0x400003c,
    ClimbHoldA = 0x400003d, ClimbUpA = 0x400003e, ClimbHoldB = 0x400003f, PushRight = 0x4000040, PushLeft = 0x4000041, StuckRight = 0x4000042, StuckLeft = 0x4000043, PushReady = 0x4000044,
    ClimbDownB = 0x4000045, ClimbDownA = 0x4000046, ClimbLeft = 0x4000047, ClimbRight = 0x4000048, SwingHoldA = 0x4000049, SwingB = 0x400004a, Aim = 0x400004e, FallToDeath = 0x4000052, PushRest = 0x400005e,
    SwingA = 0x4000060, SwingHoldB = 0x4000061,
};
enum ScriptClass : u32 { UsesItem = 3, Pushes = 4, Moves = 6, Attacks = 7, Hurts = 8, Blinks = 11, Hides = 12, Dies = 14, Swings = 2, Untouchable = 100 };
// What the body is busy with
enum Action : u8 {
    None = 0, Stroke = 2, Tread = 3, Attacking = 5, SwingMoves = 0x0a, SwingRests = 0x0b, HangsFromMap = 0x0d, PullsUpOnMap = 0x0e, Dives = 0x18, FallsToDeath = 0x21, Held = 0x25, Jumps = 0x29,
    Climbs = 0x2b, HangsFromObject = 0x2c, PullsUpOnObject = 0x2d, SwingsOnBar = 0x2e, Rides = 0x30, PushesObject = 0x33, PushWaits = 0x34, Scene = 0x35, SceneStep = 0x36,
};
// Edges, bars and walls to hold on to, as the search leaves them: +0 place, +0xc direction, +0x18 the object, +0x1c distance, +0x20 kind
constexpr u32 EDGE_FACING = 0x0c, EDGE_OWNER = 0x18, EDGE_DISTANCE = 0x1c, EDGE_KIND = 0x20, NO_EDGE = 79992;
enum Edge : s8 { MapEdge = 1, Bar = 2, Wall = 3, ObjectEdge = 4 };
// Markers in the models
enum Marker : u32 { Hands = 0x6000010, SwingReach = 0x6000011, ReachLeft = 0x6000016, ReachRight = 0x6000017, SwingHand = 0x7000000, ClimbHand = 0x7000001, Feet = 0x7000006, RideSeat = 0x7000016, LedgeOfObject = 0x700001b };
// Pad words of this step: +0 stick x and y (16 bits each, -64 to 64), +4 its strength, +0x10 buttons held, +0x14 buttons just pressed
enum Button : u32 { ButtonJump = 1, ButtonDrop = 2, ButtonAttack = 2, ButtonUse = 4, ButtonWeapon = 8, ButtonDive = 8, ButtonSwim = 0x10, ButtonAim = 0x20, ButtonSearch = 0x200, ButtonAny = 0xf000 };
}
}
