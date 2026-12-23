// Enemies and companions, translated exactly: how they steer, patrol, notice, chase and attack, the scripts that drive them, the special
// handler of each kind, their shots, and what hurts them. Units: positions and speeds are 22.10 fixed point, angles 4096 a turn.
#pragma once
#include "native.h"

namespace atl {
void add_enemies();                                     // family "enemies"

namespace enemies {
// Entity: the parts this code uses. The blocks it points to: script state, body, mind, the trigger that made it, its own scratch words, its place on a path.
constexpr u32 FLAGS = 0, FLAGS2 = 4, SCRIPT = 8, BODY = 0x0c, MIND = 0x10, CONTROL = 0x14, TRIGGER = 0x18, SCRATCH = 0x1c, ROUTE = 0x20, OWNER = 0x38, NEXT = 0x40, LISTED = 0x9e, CLASS = 0xa4, SIDE = 0xa6, KIND = 0xa7;
// NEXT is the first of the list links; list n has its link at NEXT + n * 8
enum Flags : u32 { Off = 1, Falls = 4, Drawn = 0x80, JustMade = 0x100, Finished = 0x200, WasHurt = 0x400, Thinks = 0x20000, MovesFreely = 0x40000, FarAway = 0x10000000 };    // MovesFreely: swims or flies, steers up and down too
enum Flags2 : u32 { CannotBeHurt = 0x80, StaysBelowSurface = 0x400, IgnoresSurface = 0x40000, NoDamage = 0x80000 };

// Script state: the animation now and the one wanted next
constexpr u32 NOW = 4, WANTED = 0x0c;
enum ScriptClass : u32 { Stands = 2, Walks = 4, LandsOnRun = 5, Dodges = 12, Hurts = 13, Dies = 14 };

// Body: +0 position. HEALTH counts down the life of a shot. DAMAGE is what touching it costs; below zero when a shot has hit something.
constexpr u32 SPEED = 0x18, EXPECTED = 0x24, ROLL = 0x28, PITCH = 0x2a, HEADING = 0x2c, PITCH_SPEED = 0x34, TURN = 0x38, GRAVITY = 0x44, SCALE = 0x48, FILE_ = 0x58, SKELETON = 0x5c, FALL = 0x66,
              HEALTH = 0x68, OPACITY = 0x6a, SECTION = 0x6c, DAMAGE = 0x6e, STEPS_LEFT = 0x70, VARIANT = 0x72, RADIUS = 0x74, GROUND = 0x77, WATER = 0x78, ACTION = 0x79, STEP = 0x7a, SHADOW = 0x80,
              FLOOR = 0x84, SURFACE = 0x88, HIT_WITH = 0x9c, HIT_BY = 0xa0, TOUCHES = 0xa4, SIZE = 0xa8, CENTRE = 0xaa, REACH_X = 0xb0, REACH_Y = 0xb2;
enum SetByAnimation : u8 { BitesNow = 66, ActsNow = 100, LandedNow = 200 };              // values the animations and scripts leave in STEP

// Mind: +0 the entity it is after
constexpr u32 AFTER = 0, HOME = 4, LAST_PLACE = 0x10, AIM = 0x1c, AIM_NEXT = 0x28, AIM_BEFORE = 0x34, PUSH = 0x40,      // PUSH: across, along, up
              WALK = 0x4c, RUN = 0x50, ATTACK = 0x54, HIDDEN = 0x58, DEATH = 0x5c,         // animations; WALK is also the one to turn in
              COMMANDS = 0x60, MARK1 = 0x64, MARK2 = 0x68, AIM_HEIGHT = 0x6c, POWER = 0x74, AIM_DISTANCE = 0x78, THROW_FROM = 0x7c, SIGHT = 0x80,
              WAYS = 0x84, STYLE = 0x86, TURN_RATE = 0x88, BLEND = 0x8a, STATE = 0x8c, ATTACK_CHANCE = 0x8e, WEAVE = 0x90, WEAVE_WIDTH = 0x92, STUCK = 0x94, SLOWS = 0x96, BESIDE = 0x98,
              WAIT_DISTANCE = 0x9a, WAIT_STEPS = 0x9c, REACH = 0x9e, REACH_ANGLE = 0xa0, ATTACK_KIND = 0xa2, TARGET_DISTANCE = 0xa4, WEAVE_SPEED = 0xa6, LOOK_AGAIN = 0xa7, AIM_AGAIN = 0xa8,
              TRAIL_COUNT = 0xa9, TRAIL_STEPS = 0xaa, TRAIL_AT = 0xab, MODE = 0xac, TRAIL = 0xb0, STUCK_PLACE = 0xec;
// WAYS, bits: how it behaves
enum Ways : u32 { BackAndForth = 2, GoesBack = 4, FollowsPlayer = 8, Waiting = 0x10, Near = 0x20, LooksFirst = 0x100, KeepsLevel = 0x200, Still = 0x400, Watches = 0x800, AttacksFromAfar = 0x1000, StandsStill = 0x420, NotMoving = 0x430 };
// What it is doing: where the point it steers to comes from
enum State : u32 { Chase = 2001, AimLeft = 2002, AimRight = 2003, AimAhead = 2004, AimBehind = 2005, GoHome = 2006, OnPath = 2007, AnySide = 2008, Retrace = 2009, BackToPath = 2010, StateSlow = 2012, IgnorePlayer = 2013 };
enum Style : u32 { StyleFirst = 1001 };                 // forward, back, left, right, left and half forward, right and half forward, left and forward, right and forward, weaving, as set, as set, forward

// Trigger: what the level says about the entity
constexpr u32 TRIGGER_KIND = 0x1a, TRIGGER_A = 0x1c, TRIGGER_B = 0x1e, TRIGGER_C = 0x20, TRIGGER_D = 0x22, TRIGGER_ON = 0x38;
// Route: +0x44 the point before, +0x5c the number of the path, +0x60 the point it goes to. The path: +0 how many points, then 24 bytes each.
constexpr u32 POINT_BEFORE = 0x44, PATH_SPEED = 0x48, PATH_PAUSE = 0x58, PATH_PAUSE_STEPS = 0x5a, PATH_NUMBER = 0x5c, POINT = 0x60;
constexpr u32 POINT_PLACE = 0x0c, POINT_RANGE = 0x18, POINT_KIND = 0x1c, POINT_VALUE = 0x1e, POINT_BYTES = 24;

// A monster's script: words, the command first, then what it needs. Waiting ends it for this step.
enum Command : u32 {
    SetPower = 1, SetTurnRate, SetSlows, SetBeside, SetAttackChance, SetWalk = 8, SetRun, SetAttack, SetHidden, SetWays, ClearWays, SetReach, SetReachAngle, SetAttackKind,
    Mark1, Mark2, ToMark1, ToMark2, Jump, JumpByChance, JumpByTwo, JumpByThree, JumpByFour, JumpEven2, JumpEven3, JumpEven4, SetState = 31, SetStyle, WaitNear, WaitReach, Wait, Skip,
    SetAimHeight = 38, SetAction, SetStep, SetMode = 42,
};
}
}
