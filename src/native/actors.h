// Drawing of characters and objects, and everything about light, translated exactly: which entities are drawn, the walk along their bones, the triangles a
// mesh keeps ready, textures that change; lamps, the light of a section on characters, colours of corners that change by themselves.
// The strips themselves are drawn in models.cpp. Units: body positions 1024 to a unit, everything seen from the camera whole units, 4096 is 1.0 in a matrix.
#pragma once
#include "maths.h"

namespace atl {
void add_actors();                                      // family "actors"

namespace actors {
// A mesh. Offsets marked * are linked: counted from their own place.
constexpr u32 MESH_FLAGS = 0, LAMPS_NEAR = 6, SURFACES = 8 /* * */, CORNERS = 0x0c /* * */, STRETCH = 0x1c, MOVEMENTS = 0x1c /* * */, BASE_COLOURS = 0x20 /* * */, PICTURES = 0x21, NORMALS = 0x24 /* * */, NEXT_MESH = 0x24,
              TEXTURE_GROUPS = 0x28 /* * */, COLOUR_RUNS = 0x2c;
constexpr u32 TRIANGLES = 6;                            // the same place as LAMPS_NEAR, in meshes that keep their triangles ready; the number of its picture in one of upright squares
enum MeshFlags : u32 { ChangesShape = 0x40, HasAmbient = 0x200, MovesColours = 0x1000, LitByLamps = 0x2000, OwnBuffers = 0x10000 };

// A model's record, 40 bytes
constexpr u32 MODEL_KIND = 4, MODEL_MESH = 0x0c, MODEL_LAMPS = 0x14 /* * */, SIMPLER = 0x18, SIMPLER_FROM = 0x1a, MIDDLE = 0x1c, RADIUS = 0x1e, SPHERE = 0x20;
enum ModelKind : u32 { Facing = 1, NotDrawn = 2, LevelMesh = 4, Shiny = 0x10, SharesCorners = 0x20, MovingTextures = 0x40, FlipBook = 0x80, FacesCamera = 0x100, TakesLamps = 0x200, OtherTextures = 0x10000 };

// The triangles of one mesh, ready to be drawn: twice, because the picture before may still be drawn. +2 how many, +4 the model's number, +8 and +0xc the tint each half was made for
constexpr u32 READY_COUNT = 2, READY_MODEL = 4, READY_TINT = 8, READY_BYTES = 0x18;

// The eight lamps, 56 bytes each. Whole units. LAMP_AWAY and LAMP_TURNED: from the lamp to the thing being drawn, and the thing's place in the view turned back to the world.
constexpr u32 LAMP_AWAY = 0x0c, LAMP_TURNED = 0x18, LAMP_COLOUR = 0x24, LAMP_REACH = 0x28, LAMP_OWNER = 0x2c, LAMP_SEEN = 0x30, LAMP_AMBIENT = 0x34, LAMP_SIZE = 0x36, LAMP_BYTES = 0x38, LAMP_COUNT = 8;

// Scratchpad words by which the drawing functions talk to each other
constexpr u32 NOW_FILE = 0x1f800004, NOW_DATA = 0x1f800008, NOW_BONES = 0x1f80000c, NOW_TEXTURES = 0x1f800010, NOW_TINT = 0x1f800014, NOW_SCALE = 0x1f800018, DEPTH_LIST = 0x1f800024, NOW_DISTANCE = 0x1f80002a, NOW_ORDER = 0x1f80002c,
              NOW_AMBIENT = 0x1f80002e, NOW_SURFACE = 0x1f800030, NOW_FADE = 0x1f800033, SHARED_CORNERS = 0x1f80003c, NOW_WINDOW = 0x1f800040, NOW_NEAR_END = 0x1f800050, NOW_FAR_END = 0x1f800052;

// What other parts may call directly
void draw_picture(u32 mesh);                             // a mesh that is one upright picture of 64-pixel squares (r16(mesh + 6) != 0), into drawing memory
bool draw_mesh(u32 model, u32 keep, s32 number, s32 picture);   // keep: address of the word that holds its ready triangles; picture below 0: moves by itself. False: no memory, or nothing to draw
s32 draw_standalone(u32 file, u32 animation, u32 matrix, s32 frame);    // without an entity; frame below 0: by the clock. Returns the frame, -1 if it can't
void draw_state_defaults();
void shine_from(const math::Matrix& turned, u32 base);  // the maths unit's matrix for reflections
bool new_skeleton(u32 body, u32 skin);
void free_skeleton(u32 body); void free_triangles(u32 body);
void free_model(u32 entity); void free_model_triangles(u32 entity); void free_models(u32 file);     // file 0: of all entities
void swap_texture(u32 entity, u32 model, u32 from, u32 to, bool both);  // model 0: in the file itself, for everything; 0xffffffff: on all bones
s32 add_lamp(u32 owner, math::Vector at, u32 colour, u32 size);         // which of the eight, -1 if all are taken
void clear_lamps(); void age_lamps();
bool lamps_reach(u32 mesh, u32 box, u32 section);
void light_model(u32 mesh);
u32 light_meshes(u32 meshes, u32 section, u32 ambient);
void ambient_light(u32 mesh, u32 ambient);
u32 nearest_effect(math::Vector at, u32 update, u32 paint);             // hooks two functions to the closest colour effect of the level
void update_light(u32 entity, u32 body, bool at_once);  // towards the light of its section
void light_from_floor(u32 polygon, u32 body);
}
}
