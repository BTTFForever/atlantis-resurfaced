// Animation, translated exactly: the scripts in the model files and their commands, how poses are unpacked and blended, where bones and markers are.
// Not the drawing of models. Units: positions are 22.10 fixed point, angles 4096 a turn, scales 1024 for full size.
#pragma once
#include "maths.h"

namespace atl {
void add_animation();                                   // family "animation"

namespace anim {
struct FineBone { s16 turned[3]; s32 at[3]; double turn[3], place[3]; };      // what the game was given, and the pose before it was rounded: 4096 to a turn, 1024 to a unit
const FineBone* fine_bone(u32 bone);                     // null: something else has moved it since
// Entity
constexpr u32 FLAGS = 0, FLAGS2 = 4, SCRIPT = 8, BODY = 0x0c, MIND = 0x10, CONTROL = 0x14, TRIGGER = 0x18, SCRATCH = 0x1c, PARTICLES = 0x28, PARENT = 0x38, NEXT_IN_ALL = 0x40, NEXT_ANIMATED = 0x48,
              LISTED = 0x9e, CLASS = 0xa4, SIDE = 0xa6, KIND = 0xa7;
enum Flags : u32 { Off = 1, Falls = 4, HasDoor = 0x40, Drawn = 0x80, JustMade = 0x100, Finished = 0x200, Animated = 0x4000, MovesFreely = 0x40000, TrailsFromFrame = 0x80000, Trail1 = 0x100000, Trail2 = 0x200000 };
enum Flags2 : u32 { CanBeHit = 0x40, StaysBelowSurface = 0x400, FacesCamera = 0x4000000 };
enum Hero : u8 { Milo, Mole, Audrey, Vinny = 4, Kida };

// Script state: where the script is (counted from the start of the file's data), the script now, before and wanted, then the frames
constexpr u32 AT = 0, NOW = 4, BEFORE = 8, WANTED = 0x0c, WHEN_HIT = 0x10, WAIT = 0x14, FIRST = 0x18, LAST = 0x1c, FRAME = 0x20, FRAME_BEFORE = 0x24, ANIM = 0x28, ANIM_BEFORE = 0x2c,
              BLEND_LEFT = 0x30, BLEND_STEPS = 0x34;    // the blend counts down from 0x400
enum ScriptClass : u32 { Swings = 7, Hurts = 13, Dies = 14, Fixed = 100 };
enum Script : u32 { Idle = 0x4000002 };                 // the kind of number is in the top byte: 1 file, 3 animation, 4 script, 6 marker in the frames, 7 marker in a model

// Body
constexpr u32 SPEED = 0x18, RUN_SPEED = 0x24, ROLL = 0x28, PITCH = 0x2a, HEADING = 0x2c, ON_FLOOR = 0x3c, SCALE = 0x48, TINT = 0x50, TINT_WANTED = 0x54, FILE_ = 0x58, SKELETON = 0x5c, PART = 0x64, FALL = 0x66, HEALTH = 0x68,
              OPACITY = 0x6a, SECTION = 0x6c, DAMAGE = 0x6e, ON_BONE = 0x70, VARIANT = 0x72, GROUND = 0x77, WATER = 0x78, ACTION = 0x79, STEP = 0x7a, TRAIL_LENGTH = 0x7b, FLOOR = 0x84, SURFACE = 0x88, STANDS_ON = 0x94,
              HIT_WITH = 0x9c, SIZE = 0xa8, CENTRE = 0xaa, MODEL_CENTRE = 0xac, MODEL_RADIUS = 0xb0;

// Data of a loaded model file: offsets of its tables
constexpr u32 SKINS = 0x1c, ANIMS = 0x20, SCRIPTS = 0x24, MODELS = 0x28, MODEL_COUNT = 0x30;
constexpr u32 MODEL_BYTES = 40, MODEL_FLAGS = 4, MODEL_MARKERS = 0x14;
// An animation: +0 id, then:
constexpr u32 ANIM_BYTES = 24, FRAME_COUNT = 4, SKIN = 6, SKIN_CHOSEN = 7, FRAMES = 8, FAR_ANIM = 0x14, FAR_FROM = 0x16;

// Skeleton: u16 number of bones, +4 its skin, then the bones. One made by a script has as many again: how fast each bone moves, turns, grows and fades.
constexpr u32 MadeByScript = 0x2000000, BONES = 8, BONE_BYTES = 32;
constexpr u32 TURNED = 0x0c, GROWN = 0x12, GROW_STEPS = 0x14, MOVE_STEPS = 0x15, FADE_STEPS = 0x16, FADED = 0x17, BONE_FLAGS = 0x18, BONE_MODEL = 0x1a, BONE_HIDDEN = 0x1b;
enum BoneFlags : u32 { TurnsXyz = 1, TurnKind = 3, NoModel = 4, HasChildren = 8, LastChild = 0x10 };    // the flags from 0x100 up hide a bone from some searches

struct Marker { s16 x, y, z; u32 word; };               // word: what the model's maker noted with it

// What other parts may call directly
u32 find_animation(u32 file, u32 number, s32 distance, u32 variant);   // and chooses its skin; 0 if there is none
u32 find_script(u32 file, u32 id);                      // counted from the start of the file's data; 0 if there is none
s32 model_index(u32 file, u32 id);                      // below 0 if there is none
bool script_is(u32 script, u32 kind);
void set_script(u32 e, u32 again, u32 blend, u32 steps); // starts the script that is wanted; not again: only if it is more important than the one now
void update(u32 e);                                     // one step
bool find_marker(u32 e, u32 marker, u32 flags, math::Vector& out, u32& word);  // flags: 1 the body's own angles, 2 as in a model without bones, 8 fine units. Not found: the place of the body
}
}
