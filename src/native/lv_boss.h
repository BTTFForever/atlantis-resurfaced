// The levels' own code, blocks 22 and 28, translated exactly: Whitmore's Mansion with its lessons and the shooting range, and the last level,
// Save Kida, with its two bosses. Units: positions and speeds are 22.10 fixed point, angles 4096 a turn, times are steps of the game.
#pragma once
#include "native.h"

namespace atl {
void add_lv_boss();                                     // family "lv_boss"

namespace lv_boss {
// Entity and the blocks it points to: script state, body, a monster's mind, the player's control, its placement in the level, scratch words, its route
constexpr u32 FLAGS = 0, FLAGS2 = 4, SCRIPT = 8, BODY = 0x0c, MIND = 0x10, CONTROL = 0x14, PLACEMENT = 0x18, SCRATCH = 0x1c, ROUTE = 0x20, OWNER = 0x38, CLASS = 0xa4, SIDE = 0xa6, KIND = 0xa7;
enum Flags : u32 { Falls = 4, FacesPlayer = 8, Drawn = 0x80, JustMade = 0x100, Finished = 0x200, WasHurt = 0x400, Thinks = 0x20000 };
enum Flags2 : u32 { InScene = 4, CannotBeHurt = 0x80, NotATarget = 0x1000000 };
constexpr u32 NOW = 4, WANTED = 0x0c;                   // script state: the animation shown and the one wanted next

// Body: +0 position
constexpr u32 SPEED = 0x18, ROLL = 0x28, PITCH = 0x2a, HEADING = 0x2c, ROLL_SPEED = 0x30, PITCH_SPEED = 0x34, TURN = 0x38, FILE_ = 0x58, SKELETON = 0x5c, MODEL = 0x64, HEALTH = 0x68, SECTION = 0x6c,
              DAMAGE = 0x6e, GROUND = 0x77, BLINK = 0x7d, SHOT = 0x9c, HIT_BY = 0xa0, TOUCHES = 0xa4;      // HEALTH also counts steps for things that last a while
// Mind: +0 the entity it is after
constexpr u32 HOME = 4, AIM = 0x1c, AIM_NEXT = 0x28, SIGHT = 0x80, WAYS = 0x84, MODE = 0xac;
enum Ways : u32 { FollowsPlayer = 8, LooksFirst = 0x100 };
constexpr u32 CAMERA_MODE = 0x69;                       // control: 1 and 6 look through Milo's eyes

// Placement: +0 place, in whole units and with the height second; four links; numbers that mean something else for each kind; bits
constexpr u32 OPTIONS = 0x10, LINKS = 0x12, A = 0x1a, B = 0x1c, C = 0x1e, STATE = 0x38;
enum State : u32 { On = 1, Skipped = 8 };
constexpr u32 Hidden = 0x40;                            // in OPTIONS

// Route along a path: +0 place. The path: +0 how many points, then 24 bytes each, with the place at +0x0c.
constexpr u32 ROUTE_ANGLES = 0x30, ROUTE_SPEED = 0x48, SHARPEST = 0x4c, ROUTE_FLAGS = 0x50, ARRIVES = 0x54, PATH = 0x5c, POINT = 0x60, POINT_HEIGHT = 0x14, POINT_BYTES = 24;

// ---- The mansion
// What the player may do now. The lessons set it, and the numbers are the game's.
// START is always among them, so that the game can be paused.
enum Allowed : s16 { Everything = 0, NoWeapon = 1, OnlyStart = 2, JumpToo = 3, DuckToo = 4, PunchToo = 5, LookAround = 6, OnlyBackpack = 7, Frozen = 8, NoWeaponNorTriangle = 9, OnlyLook = 11, OnlyCross = 0x1d };

// The lessons are a list of pairs: a command and its number. The teacher works through it, and the backpack while it is open.
enum Command : u32 {
    Say, Pause, Act, Allow, AskJump, AskDuck, AskPunch, AskLook, AwaitItem, GoBack, EmptyBackpack, ShowThing, AskBackpack, Talk, AfterSpeech, AwaitUse, AwaitGone, ShowPicture, GiveItem, UseReminder, Goodbye,
    LookAtTeacher, Hush, HushInBackpack, OpenCabinet, HideThing, PictureWhileSpeaking, OnlyItem, AwaitDuck, Nothing, AwaitJump, AskSearch, AwaitBackpack
};
constexpr u32 EquippedBoomerang = 998, CombinedKey = 999;    // numbers of AwaitUse that are not items
// Scratch of the teacher
constexpr u32 TIMER = 4, REMINDED = 8, PRESSES = 0x0c, TALKS = 0x10;
// Scratch of the shooting range, and of a target
constexpr u32 STEPS_LEFT = 0, NEXT_TARGET = 4, LAST_SPOT = 8, COUNTDOWN = 0x0c;
enum Range : u8 { Open = 1, GetReady, Shooting, Over, Leaving };
constexpr u32 STAGE = 0, POINTS = 4, WAY = 8;
enum TargetStage : u32 { Lying, Rising, Standing, Falling };
enum TargetWay : u32 { Still = 1, Slides = 2, Bonus = 3 };
// Scoreboard: its placement keeps the best score in A, the last one in B, and whether a record was set in C
constexpr u32 PART_BYTES = 0x20, PART_HIDDEN = 0x10, PART_MODEL = 0x1a;     // counted from one digit's part of the model

// ---- Save Kida
constexpr s32 Ground = -6999000, AboveBoss = -6799000;  // heights of the floor, and where a bolt ends when it strikes the boss
// Scratch of the two things that let others fall at random
constexpr u32 NEAREST = 0, FARTHEST = 4, ONE_IN = 8, WIDTH = 0x0c, ACTIVE = 0x10;
// Scratch of the second boss
constexpr u32 FLYING = 4, SCENE_STEPS = 8, SPEECH = 0x0c, SPOKEN = 0x10, STAND_X = 0x14, STAND_Y = 0x18;             // while he comes in
constexpr u32 BLINKS = 4, STRIKES = 0x0c, STRUCK = 0x10, OPEN = 0x14, NEW_SCRIPT = 0x18;                             // in the fight; OPEN: steps in which he can be hurt
enum Stage : s32 { Waiting, Entrance, Fight };
// Scratch of the lightning machine
constexpr u32 TURNING = 0, POWERED = 4, TURNS = 8, FASTEST = 0x0c, TURN_SPEED = 0x10, STEPS = 0x14, REACHES = 0x18;
constexpr u32 TRAIL_FLAGS = 0x2c, TRAIL_LIFE = 0x32, TrailOff = 0x80;
enum Marker : u32 { FirstArm = 0x7000016, SecondArm = 0x7000017 };
}
}
