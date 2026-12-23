// The things in a level, translated exactly from the console's code. The names and layouts are in entities.h.
// Code of other parts is called with guest(), in the original's order: it sees the same memory at each call.
#include "entities.h"
#include "calls.h"
#include "collision.h"
#include <algorithm>

namespace atl {
namespace entities {
namespace {
using math::plus; using math::difference; using math::Vector; using math::load_vector; using math::store_vector;
#ifdef ATLANTIS_EU
constexpr bool Europe = true;                           // the later version of the game: triggers can be cancelled
#else
constexpr bool Europe = false;
#endif
constexpr u32 Player = at(0x80095e84, 0x800961f0), Camera = at(0x80095e88, 0x800961f4), GameMode = at(0x800956ad, 0x80095a1d), Lists = at(0x800966d8, 0x80096a58), SectionStates = at(0x800967a8, 0x80096b28),
              CommonFile = at(0x800967a0, 0x80096b20), Falling = at(0x8009671c, 0x80096a9c), LastMade = at(0x80096758, 0x80096ad8), NoMonsters = at(0x800956b6, 0x80095a26), NoLoading = at(0x800956b7, 0x80095a27),
              CameraMode = at(0x80095a49, 0x80095db9);
// The level's placements: the file (+0 where the records start, +4 the sorts, +8 how many), the table, and the copy of the records for a restart
constexpr u32 Placements = at(0x80096694, 0x80096a14), Rows = at(0x80096690, 0x80096a10), StartCopy = at(0x80096674, 0x800969f4), StartCopyBytes = at(0x8009668c, 0x80096a0c), Sorts = at(0x80089348, 0x800896b8),
              Definitions = at(0x80095780, 0x80095af0), Models = at(0x800948b4, 0x80094c24), Updates = at(0x80095df0, 0x80096160), PartBytes = at(0x80095ea8, 0x80096214);
constexpr u32 SORT_CLASS = 0, SORT_KIND = 1, SORT_RANGE = 2, SORT_MOVES = 4, SORT_BYTES = 6;
// Spawning
constexpr u32 SpawnTurn = at(0x8009594c, 0x80095cbc), SpawnAll = at(0x80095950, 0x80095cc0), SpawnDistance = at(0x80095948, 0x80095cb8), SpawnAnyway = at(0x8009592c, 0x80095c9c), SpawnInPlace = at(0x80095940, 0x80095cb0),
              OnlyOnce = at(0x80095934, 0x80095ca4), MusicHeld = at(0x800a1380, 0x800a17d0), LastStart = at(0x80095e8d, 0x800961f9);
// What a level starts with. CountedPickups: how many of kind 24 there are. Marks, Radios and Kind95: the numbers of placements that other code looks for.
// Unnamed...: cleared here, used only by other parts.
constexpr u32 CountedPickups = at(0x8009593c, 0x80095cac), Restarting = at(0x80095880, 0x80095bf0), Unnamed944 = at(0x80095944, 0x80095cb4), Unnamed930 = at(0x80095930, 0x80095ca0), Unnamed8e1 = at(0x800958e1, 0x80095c51),
              Unnamed878 = at(0x80095878, 0x80095be8), Unnamed879 = at(0x80095879, 0x80095be9), Unnamed5ec = at(0x800965ec, 0x8009696c), LevelWords = at(0x80099920, 0x80099ca0), Marks = at(0x80096740, 0x80096ac0),
              Radios = at(0x80096728, 0x80096aa8), Kind95 = at(0x8009666c, 0x800969ec), Health = at(0x80096762, 0x80096ae2), HealthSeen = at(0x80096778, 0x80096af8), Unnamed780 = at(0x80096780, 0x80096b00),
              Unnamed76a = at(0x8009676a, 0x80096aea), ReplayedLevel = at(0x80095c1f, 0x80095f8f);
constexpr u32 LEVEL_WORDS_BYTES = 152, MARK_COUNT = 10, KIND95_COUNT = 3;
// The part of the saved game this code uses. VALUES: number and "is set", 8 bytes each, for counters that last.
constexpr u32 Saved = at(0x80098eb8, 0x80099238), SAVED_OPTIONS = 0x84, SAVED_NEXT = 0x9e, SAVED_NOW = 0xa0, SAVED_BC = 0xbc, SAVED_D8 = 0xd8, SAVED_VALUES = 0xdc, SAVED_RESTORED = 0x11c;
// Triggers
constexpr u32 ObjectKinds = at(0x80095954, 0x80095cc4), LevelFiles = at(0x8008a0f4, 0x8008a464), TriggerSounds = at(0x800959b8, 0x80095d28), MachineVoice = at(0x800a2a4c, 0x800a2df8);

constexpr u32 item_heap_alloc = at(0x8003f500, 0x8003f6c0), item_heap_free = at(0x8003f55c, 0x8003f71c), copy_memory = at(0x800615f8, 0x800618a8),
              force_idle_animation = at(0x80039d68, 0x80039fb0), request_animation = at(0x80039e00, 0x8003a048), set_animation_script = at(0x80039e24, 0x8003a06c), find_file = at(0x80043660, 0x80043820),
              file_load = at(0x80042a74, 0x80042c34), skin_anim_index = at(0x800445c0, 0x80044780), find_script = at(0x800447ac, 0x8004496c), model_index = at(0x80044558, 0x80044718), texture_index = at(0x800444d8, 0x80044698),
              find_texture = at(0x8004444c, 0x8004460c), script_id_at = at(0x80044840, 0x80044a00), particles_kill_by_pack = at(0x800376ec, 0x8003792c), particles_clear = at(0x80036c10, 0x80036e50),
              particles_owner_removed = at(0x800373a4, 0x800375e4), movie_pieces_init = at(0x80021c58, 0x80021d40), music_play_for_checkpoint = at(0x8002b5dc, 0x8002b7d0), entity_attach_to_portal = at(0x8002b738, 0x8002b92c),
              path_follow_init = at(0x800274b0, 0x800275d4), stream_command = at(0x80066044, 0x8006631c), camera_trigger_update = at(0x8002f274, 0x8002f488), trigger_set_light_effect = at(0x8001da94, 0x8001db54),
              sfx_play = at(0x8002869c, 0x800287c0), sfx_play_on_entity = at(0x80028564, 0x80028688), sfx_is_playing_on_entity = at(0x80028a9c, 0x80028bc0), sfx_release_entity = at(0x800288f8, 0x80028a1c),
              init_actor_floor = at(0x8005d684, 0x8005d934), copy_actor_light = at(0x8005d614, 0x8005d8c4), set_actor_shadow = at(0x8005ece8, 0x8005ef98), colour_cycle_update = at(0x800266e0, 0x80026810),
              colour_cycle_start = at(0x800265d8, 0x80026708), update_script_bones = at(0x8003f080, 0x8003f240), spark_between_points = at(0x8001f644, 0x8001f718), timed_shooter_pattern = at(0x8001f76c, 0x8001f848),
              ride_platform = at(0x80057f74, 0x8005816c), select_hero_model = at(0x8003f9ec, 0x8003fbac), hero_init = at(0x80040698, 0x80040858), trail_release_entity = at(0x8002ad28, 0x8002af1c),
              object_free_model_memory = at(0x8004d27c, 0x8004d43c), objects_free_models = at(0x8004d3b4, 0x8004d574);

s32 word(u32 a) { return s32(r32(a)); }
s32 half(u32 a) { return s16(r16(a)); }
s32 byte(u32 a) { return s8(r8(a)); }
void add_to(u32 a, s32 v) { w32(a, plus(r32(a), u32(v))); }
void set_bits(u32 a, u32 v) { w32(a, r32(a) | v); }
void clear_bits(u32 a, u32 v) { w32(a, r32(a) & ~v); }
void set_half_bits(u32 a, u32 v) { w16(a, r16(a) | v); }
void clear_half_bits(u32 a, u32 v) { w16(a, r16(a) & ~v); }
bool has(u32 a, u32 bits) { return (r32(a) & bits) != 0; }
bool option(u32 placement, u32 bits) { return (r16(placement + OPTIONS) & bits) != 0; }
s32 fine(s32 whole) { return s32(u32(whole) << 10); }
s32 whole(s32 v) { return v >> 10; }
struct Block { u32 a, n; explicit Block(u32 bytes) : n(bytes) { a = cpu->gpr[29] -= n; } ~Block() { cpu->gpr[29] += n; } Block(const Block&) = delete; operator u32() const { return a; } };     // on the game's stack
u32 call5(u32 fn, u32 a, u32 b, u32 c, u32 d, u32 e) { Block room(0x40); w32(room - 0x20 + 0x10, e); return guest(fn, a, b, c, d); }      // the fifth argument goes where guest() will leave it
u32 stacked(int i) { return r32(cpu->gpr[29] + u32(i) * 4); }                                // an argument after the fourth

u32 player_body() { return r32(r32(Player) + BODY); }
u32 first(u32 list) { return r32(Lists + list * 4); }
u32 next(u32 entity, u32 list) { return r32(entity + LINKS + 4 + list * 8); }
u32 row_of(s32 number) { return r32(Rows) + u32(number) * ROW_BYTES; }
u32 place_of(u32 entity) { const u32 body = r32(entity + BODY); return body ? body : r32(entity + SPOT); }
s32 section_state(u32 body) { return byte(r32(SectionStates) + u32(half(body + SECTION)) * 10); }       // above 0: in use; -1: loaded but out of sight
u32 section_at(Vector whole_units) { return coll::section_at({fine(whole_units.x), fine(whole_units.y), fine(whole_units.z)}); }
u32 section_at(u32 body, s32 above) { const Vector v = load_vector(body); return section_at({whole(v.x), whole(v.y), whole(v.z) + above}); }
template <class Do> void each(u32 list, Do what) { for (u32 e = first(list), after; e; e = after) { after = next(e, list); what(e); } }      // the next one is read first: this one may go

// ---- Lists
void clear_lists() { for (u32 n = 0; n < ListCount; ++n) w32(Lists + n * 4, 0); }
void suspend(u32 e) { const u32 lists = r16(e + LISTED); w16(e + LISTED, bit(Suspended)); w16(e + LISTED_BEFORE, lists); relink(e); }
void resume(u32 e) { w16(e + LISTED, r16(e + LISTED_BEFORE)); relink(e); }
void default_lists(u32 e) {
    const u32 lists = r16(e + LISTED), sort = r8(e + CLASS); if (sort == Camera_ || lists & bit(Triggers)) return;
    w16(e + LISTED, lists | (sort == Trigger ? bit(Triggers) : bit(Active)));
}

// ---- Making and removing an entity
bool alloc_parts(u32 e) {                               // the parts it should have and does not have yet
    const u32 have = r16(e + HAS_PARTS), wanted = r16(e + PARTS);
    for (u32 n = 0; n < PART_COUNT; ++n) if ((wanted & ~have) >> n & 1) {
        const u32 part = to::item_heap_alloc(u32(half(PartBytes + n * 2)), 1, 0); w32(e + FIRST_PART + n * 4, part); if (!part) return false;
        set_half_bits(e + HAS_PARTS, 1u << n);
    }
    return true;
}
void free_parts(u32 e) {
    if (r32(e + BODY)) to::object_free_model_memory(e);
    for (u32 n = PART_COUNT; n--;) if (const u32 part = r32(e + FIRST_PART + n * 4)) to::item_heap_free(part);
}
u32 alloc() {
    const u32 e = to::item_heap_alloc(ENTITY_BYTES, 0, 0); if (!e) return 0;
    w16(e + HAS_PARTS, 0); for (u32 n = 0; n < PART_COUNT; ++n) w32(e + FIRST_PART + n * 4, 0);
    w16(e + IN_LISTS, 0); w32(e + HANDLER, 0); w32(e + OWNER, 0); w8(e + FAR_CHECKS, 0);
    w8(e + CHECK_IN, (math::gameplay_random() & 15) - 56); w8(e + SOUNDS, 0);               // so that not all look in the same step how far the player is
    return e;
}
void remove(u32 e) {
    if (r32(LastMade) == e) w32(LastMade, 0);
    if (r8(e + SOUNDS)) to::sfx_release_entity(e);
    to::trail_release_entity(e); w16(e + LISTED, 0); relink(e); free_parts(e); to::item_heap_free(e);
}
// The look the level gives this one placement, from the file all levels share
bool own_look(u32 e, u32 placement) {
    const u32 script = r32(e + SCRIPT), body = r32(e + BODY), picture = r16(placement + PICTURE);
    switch (r16(placement + STORED) & HasPicture) {
    case 1: w32(body + FILE_, r32(CommonFile)); w16(body + MODEL, picture); return true;
    case 0x8000: to::force_idle_animation(e); w32(body + FILE_, r32(CommonFile)); w32(script + WANTED, 0); w32(script + FRAME, r16(placement + PICTURE)); return true;
    case 0x8001: w32(body + FILE_, r32(CommonFile)); w32(script + PREVIOUS, picture); w32(script + WANTED, picture); to::request_animation(e, 1); return true;
    }
    return false;
}
// 1: done. 0: no memory. -1: its files are missing.
s32 setup(u32 e, u32 placement, const Vector* place, bool now, s32 section) {
    const u32 definition = r32(r32(Definitions + r8(e + CLASS) * 4) + r8(e + KIND) * 4u);
    w16(e + PARTS, r16(definition + 10)); if (!alloc_parts(e)) return 0;
    const u32 body = r32(e + BODY), mind = r32(e + MIND), script = r32(e + SCRIPT);
    w32(e + FLAGS, r32(definition) | JustMade); w32(e + FLAGS2, r32(definition + 4)); w16(e + LISTED, r16(definition + 8));
    if (has(e + FLAGS, HasHandler)) { const u32 handler = r32(definition + 12); w32(e + HANDLER, handler); if (!handler) clear_bits(e + FLAGS, HasHandler); }
    const u32 commands = r32(definition + 20); if (commands && mind) w32(mind + 0x60, commands); else clear_bits(e + FLAGS, Thinks);
    if (!body) return 0;                                // the original stops here for ever
    w16(body + DAMAGE, 4); w16(body + HEALTH, r16(definition + 18));
    if (place) { store_vector(body, *place); store_vector(body + BEFORE, *place); }
    w16(body + SECTION, section == -1 ? section_at(body, 8) : u32(section));
    for (u32 i = 0; i < 6; i += 2) w16(body + SCALE + i, 0x400);
    if (placement) {
        if ((r16(placement + STORED) & HasPicture) == HasPicture && r16(placement + PICTURE) == 0xffff) return -1;
        if (own_look(e, placement)) return 1;
    }
    const s32 look = half(definition + 16); if (!look) return 1;
    const u32 model = r32(Models + r8(e + CLASS) * 4) + u32(look) * 12;          // file, what in it, size
    const u32 file = to::find_file(r32(model)); w32(body + FILE_, file);
    if (!file || word(file + 4) >= 0) {
        if (byte(NoLoading) == 2 && r8(e + CLASS) != Player_) return -1;
        to::file_load(r32(body + FILE_), now ? 1 : 5);
    }
    u32 id = r32(model + 4); const u32 type = id & 0xff000000;
    if (script) {
        to::force_idle_animation(e);
        if (type == 0x3000000) { w32(script + FRAME, to::skin_anim_index(r32(body + FILE_), id)); w32(script + WANTED, 0); }
        else if (type == 0x4000000) {
            if ((id & 0x4100000) == 0x4100000) id ^= 0x4100000;
            if (!to::find_script(r32(body + FILE_), id)) return -1;
            w32(script + PREVIOUS, id); w32(script + WANTED, id); to::request_animation(e, 1);
        }
    } else if (type == 0x2000000 || type == 0x5000000) {
        const s32 found = s32(guest(type == 0x2000000 ? model_index : texture_index, r32(body + FILE_), id)); if (found < 0) return -1;
        w16(body + MODEL, u32(type == 0x2000000 ? found : ~found));             // below zero: a texture
    }
    w32(body + SIZE, r32(model + 8));
    return 1;
}
void init_brain(u32 e, u32 placement) {
    const u32 mind = r32(e + MIND), body = r32(e + BODY);
    if (r16(e + LISTED) & bit(Shaded)) to::set_actor_shadow(body, 0x20002bf, 0x400);
    if (!mind) return;
    if (r8(e + CLASS) == Monster && has(e + FLAGS2, SeesFromPlacement) && placement) {
        const u32 how = r16(placement + VALUE_D); w32(mind + 0x80, u32(half(placement + VALUE_C) * 128 / 10));                      // how far it sees, given in tenths of 128
        w16(mind + 0x84, r16(mind + 0x84) | (how & 1 ? 2 : 0) | (how & 2 ? 8 : 0) | (how & 4 ? 0x20 : 0));            // goes back and forth, follows the player, sees only what is near
    }
    w32(mind + 0x4c, 0x4000003); w32(mind + 0x50, 0x4000007); w32(mind + 0x54, 0x4000018); w32(mind + 0x58, 0x4000013); w32(mind + 0x5c, 0x4000016);    // walk, run, attack, hidden, death
    w32(mind + 0x64, r32(mind + 0x60)); w32(mind + 0x68, r32(mind + 0x60)); w32(mind + 0x6c, 0); w32(mind + 0x78, 0x40000000); w32(mind + 0x7c, 0xffffffff);
    w16(mind + 0x8e, 50); w16(mind + 0x96, 0x400); w16(mind + 0xa0, 0x200); w16(mind + 0xa2, 3);
    const Vector home = load_vector(body); store_vector(mind + 4, home); store_vector(mind + 0x10, home); w32(mind, r32(Player));
}
// The owner is marked: what belongs to it must learn when it goes
u32 create_owned(Vector place, u32 which_class, u32 kind, u32 owner) {
    const u32 body = r32(owner + BODY), e = create(place, which_class, kind, 0, body ? half(body + SECTION) : -1);
    if (e) { w32(e + OWNER, owner); set_bits(owner + FLAGS, OwnsOthers); }
    return e;
}
u32 lit_like(u32 e, u32 body) { if (e) to::copy_actor_light(e, body); return e; }

// ---- Placements
struct Number { u16 flag; u8 to; };                     // each number a record may hold, in order
constexpr Number numbers[] = {{HasOptions, OPTIONS}, {4, LINK1}, {8, LINK1 + 2}, {0x10, LINK1 + 4}, {0x20, LINK1 + 6}, {0x40, WHAT}, {0x80, VALUE_A}, {0x100, VALUE_B}, {0x200, VALUE_C}, {0x800, VALUE_D}, {0x1000, COUNTDOWN}, {0x2000, SIGNAL}, {0x4000, 0x28}};
constexpr u8 angles[] = {ANGLES, ANGLES + 4, ANGLES + 2};

u32 sort_of(u32 placement) { const u32 table = r32(Placements) + 4; return Sorts + u32(half(table + r32(table) + u32(half(placement + SORT)) * 4)) * SORT_BYTES; }
u32 class_of(u32 placement) { return r8(sort_of(placement) + SORT_CLASS); }
u32 kind_of(u32 placement) { return r8(sort_of(placement) + SORT_KIND); }
u32 first_record() { const u32 file = r32(Placements); return file + r32(file); }
s32 placement_count() { return word(r32(Placements) + 8); }

u32 record_size(u32 record) {
    const u32 flags = r16(record); u32 bytes = 12; for (const Number& n : numbers) if (flags & n.flag) bytes += 2;
    if (flags & HasAngles) bytes += 6;
    if (flags & HasOptions && r16(record + 12) & OnPath) bytes += 4;
    return flags & HasPicture ? bytes + 2 : bytes;
}
void set_spawn_range(u32 placement, u32 row, s32 which_class, s32 kind) {
    const u32 sort = sort_of(placement), range = r16(sort + SORT_RANGE);
    if (!half(sort + SORT_MOVES) || which_class == Trigger || (which_class == Monster && kind != 23)) set_half_bits(row + ROW_FLAGS, StaysPut);
    w16(row + RANGE, u32(s16(range) * 128 / 10));       // given in tenths of 128
    if (byte(GameMode) == 3 && half(row + RANGE) > 6400) w16(row + RANGE, 6400);
    if (option(placement, SeenFromAfar)) w16(row + RANGE, 11520);
    w32(row + LAST_STATE, 0);
}
s32 far(s32 fine_place, u32 packed) { return math::magnitude(difference(whole(fine_place), half(packed) * 32)); }
bool in_spawn_range(u32 row, u32 eye) {                 // only the records' upper bits count: 32 units are near enough
    if (r16(row + ROW_FLAGS) & Present) return false;
    const u32 record = r32(row); const s32 away = std::max({far(word(eye), record + 2), far(word(eye + 4), record + 6), far(word(eye + 8), record + 4)});
    w32(SpawnDistance, u32(away)); if (away < half(row + RANGE)) return true;
    set_half_bits(row + ROW_FLAGS, WasFar); return false;
}
void fire_links(u32 e);

// Makes the entity of a placement. 0: it does not come now, or there was no room.
u32 spawn(u32 which_class, u32 kind, u32 placement, u32 number) {
    const u32 row = row_of(s32(number)); u32 e = 0;
    if (which_class == Object && kind == 12 && half(placement + VALUE_B) == 1) { if (r32(OnlyOnce)) return 0; w32(OnlyOnce, 1); }
    if (!r32(SpawnInPlace) && !r32(SpawnAnyway)) {
        const u32 flags = r16(row + ROW_FLAGS); if (flags & Present) return 0;
        if (flags & UsedUp && (!option(placement, ComesBack) || (!(flags & WasFar) && !r32(SpawnAll)))) return 0;       // what comes back does so once the player has been away
    }
    clear_half_bits(row + ROW_FLAGS, WasFar); if (option(placement, SwitchedOff)) return 0;
    const Vector place{fine(word(placement + X)), fine(word(placement + Y)), fine(word(placement + HEIGHT))};
    if (r32(SpawnInPlace) && (which_class == Player_ || which_class == Camera_)) {               // a restart: these two are still there and only move
        if (which_class == Camera_) e = r32(Camera);
        else { e = r32(Player); if (byte(GameMode) != 5 || !r32(MusicHeld)) to::music_play_for_checkpoint(u32(half(placement + COUNTDOWN))); }
        store_vector(r32(e + BODY), place);
    } else {
        set_half_bits(row + ROW_FLAGS, Present);
        e = create(place, which_class & 0xff, kind & 0xff, placement, r8(row + ROW_SECTION));
        clear_half_bits(row + ROW_FLAGS, Present); if (!e) return 0;
        set_half_bits(e + PARTS, option(placement, OnPath) ? HasPlacement | HasRoute : HasPlacement);
        if (!alloc_parts(e)) { remove(e); return 0; }
    }
    if (option(placement, OnPath)) {
        const u32 route = r32(e + ROUTE); w32(route + PATH, u32(half(placement + PATH_NUMBER))); w32(route + POINT, u32(half(placement + PATH_POINT))); to::path_follow_init(route);
    }
    const u32 own = r32(e + PLACED), body = r32(e + BODY), spot = r32(e + SPOT);
    move(own, placement, PLACEMENT_BYTES); w32(row + MADE, e); set_half_bits(row + ROW_FLAGS, Present); w16(own + NUMBER, number); w32(own + STATE, r32(row + LAST_STATE));
    if (const u32 to = body ? body + ROLL : spot ? spot + SPOT_ANGLES : 0) for (u32 i = 0; i < 3; ++i) w16(to + i * 2, r16(own + angles[i]));
    if (option(own, FiresAtOnce) && !has(e + FLAGS, Finished)) { fire_links(e); clear_half_bits(own + OPTIONS, FiresAtOnce); }
    guest(entity_attach_to_portal, e);
    if (option(placement, StaysAwake)) set_bits(e + FLAGS2, NeverSuspended);
    if (option(placement, WaitsOutOfSight)) set_bits(e + FLAGS2, SuspendedOutOfSight);
    if (option(placement, StaysHere)) set_bits(e + FLAGS2, NeverLeaves);
    if (has(own + STATE, Sleeps)) clear_bits(e + FLAGS, Works);
    return e;
}
u32 spawn_number(s32 number) {                          // even if it is switched off
    const u32 row = row_of(number); Block placement(0x50); unpack(r32(row), placement, row); clear_half_bits(placement + OPTIONS, SwitchedOff);
    return spawn(class_of(placement), kind_of(placement), placement, u32(number));
}
u32 respawn(s32 number) {                               // even if it is there already or used up
    clear_half_bits(row_of(number) + ROW_FLAGS, Present | UsedUp); const u32 e = spawn_number(number);
    if (e) set_half_bits(r32(e + PLACED) + OPTIONS, SwitchedOff);
    return e;
}
u32 entity_of(s32 number) { if (number == -1) return 0; const u32 e = r32(row_of(number) + MADE); return e ? e : spawn_number(number); }

// player, camera: only the one with this number, wherever it is; otherwise everything else that is near the camera
void spawn_near(bool all, bool player, bool camera, s32 number) {
    w32(SpawnAll, all); const s32 count = placement_count(); s32 from = 0, to = count;
    if (all) w32(SpawnTurn, 0);
    else {                                              // a thirtieth of them in each step
        const s32 turn = word(SpawnTurn); from = math::times(count / 30, turn); if (turn != 29) to = from + count / 30;
        w32(SpawnTurn, turn + 1 >= 30 ? 0 : u32(turn + 1));
    }
    const u32 eye = r32(r32(Camera) + BODY); Block placement(0x50);
    for (s32 n = from; n < to; ++n) {
        const u32 row = row_of(n); if (!player && !camera && !in_spawn_range(row, eye)) continue;
        unpack(r32(row), placement, row); const u32 which_class = class_of(placement), kind = kind_of(placement);
        if (!player && which_class == Player_) continue;
        if (!camera && which_class == Camera_) continue;
        auto is_start = [&](u32 wanted) {
            if (which_class != wanted) return false;
            const s32 start = half(placement + WHAT); if (byte(LastStart) < start) w8(LastStart, u32(start));
            return start == number;
        };
        if ((player && !is_start(Player_)) || (camera && !is_start(Camera_))) continue;
        spawn(which_class, kind, placement, u32(n));
    }
}

// ---- State and signals
void keep_place(u32 e, u32 own, u32 row, u32 place) {   // what the level remembers of it
    w32(row + LAST_STATE, r32(own + STATE)); const Vector v = load_vector(place); w32(own + X, u32(whole(v.x))); w32(own + Y, u32(whole(v.y))); w32(own + HEIGHT, u32(whole(v.z)));
    if (const u32 route = r32(e + ROUTE)) { w16(own + PATH_NUMBER, r16(route + PATH)); w16(own + PATH_POINT, r16(route + POINT)); }
    write_back(r32(row), own, row);
}
void apply_state(u32 e) {
    const u32 own = r32(e + PLACED); if (!own) return;
    if (option(own, FiresAtOnce)) { fire_links(e); clear_half_bits(own + OPTIONS, FiresAtOnce); }
    if (has(own + STATE, Sleeps)) clear_bits(e + FLAGS, Works); else set_bits(e + FLAGS, Works);
    if (has(own + STATE, SwitchOff)) {
        const u32 row = row_of(half(own + NUMBER)), place = place_of(e);
        set_bits(e + FLAGS, Finished); set_half_bits(own + OPTIONS, SwitchedOff); clear_half_bits(row + ROW_FLAGS, Present);
        keep_place(e, own, row, place); set_bits(e + FLAGS2, NotUsedUp | NeverSuspended);
        if (r16(e + LISTED) == bit(Suspended)) resume(e);
    }
    if (has(own + STATE, Ends)) set_bits(e + FLAGS, Finished);
}
void count_down_state(u32 e) {
    const u32 own = r32(e + PLACED); w16(own + DELAY, u32(r16(own + DELAY)) - 1);
    if (!r16(own + DELAY)) { w32(own + STATE, r32(own + NEXT_STATE)); apply_state(e); }
}
u32 send(s32 number, u32 state) {
    u32 e = r32(row_of(number) + MADE); if (!e && !(e = entity_of(number))) return 0;
    const u32 own = r32(e + PLACED); if (!own) return e;                        // the original stops here for ever
    w32(own + STATE, state); apply_state(e);
    if (r8(e + CLASS) == Trigger && r8(e + KIND) == 2) {                        // counts its signals down to zero, then passes one on
        w16(own + WHAT, u32(r16(own + WHAT)) - 1); if (!r16(own + WHAT)) { fire_links(e); set_bits(e + FLAGS, Finished); }
        const s32 left = half(own + WHAT); if (byte(GameMode) == 14 && left > 0) to::stream_command(0x41, u32(0x74 - left), r32(MachineVoice), 32);     // says how many are left
        if (const s32 kept = half(own + VALUE_A)) w16(Saved + SAVED_VALUES + u32(kept) * 8, r16(own + WHAT));
    }
    if (has(own + STATE, PassesOn)) { clear_bits(own + STATE, PassesOn); fire_links(e); }
    return e;
}
u32 fire(u32 own, u32 link) { const s32 number = half(own + LINK1 + link * 2); return number == -1 ? 0 : send(number, u32(half(own + SIGNAL))); }
void fire_links(u32 e) { const u32 own = r32(e + PLACED); for (u32 link = 0; link < 4; ++link) fire(own, link); }
u32 fire_one_link(u32 e, s32 which) { return fire(r32(e + PLACED), which >= 2 && which <= 4 ? u32(which) - 1 : 0); }

// ---- Leaving
void owner_removed(u32 e, u32 owner) {
    if (r32(e + OWNER) == owner) {
        set_bits(e + FLAGS, Finished); w32(e + OWNER, r32(Player)); set_bits(e + FLAGS2, NotUsedUp);
        if (r16(e + LISTED) & bit(Suspended)) resume(e);
    }
    if (r8(e + CLASS) == Monster) if (const u32 mind = r32(e + MIND); r32(mind) == owner) w32(mind, r32(Player));    // it was after the one that is gone
}
void clear_references(u32 e) {
    if (has(e + FLAGS, OwnsOthers)) for (u32 list : {Everything, Suspended}) for (u32 other = first(list); other; other = next(other, list)) owner_removed(other, e);
    if (has(e + FLAGS, OwnsParticles)) to::particles_owner_removed(e);
}
void removed(u32 e) {
    const u32 own = r32(e + PLACED); clear_references(e); if (!own) return;
    { const u32 row = row_of(half(own + NUMBER)); w32(row + MADE, 0); clear_half_bits(row + ROW_FLAGS, Present); }
    if (has(e + FLAGS2, NotUsedUp)) return;
    set_half_bits(row_of(half(own + NUMBER)) + ROW_FLAGS, UsedUp); if (option(own, FiresWhenGone)) fire_links(e);
}
void despawn(u32 e, u32 own, u32 place) {               // it goes, but the level remembers it
    if (own) {
        const u32 row = row_of(half(own + NUMBER));
        if (half(own + DELAY)) { w16(own + DELAY, 1); count_down_state(e); }                 // what it waited for happens now
        w32(row + MADE, 0); clear_half_bits(row + ROW_FLAGS, Present); keep_place(e, own, row, place);
    }
    set_bits(e + FLAGS2, NotUsedUp | NeverSuspended); set_bits(e + FLAGS, Finished);
    if (r16(e + LISTED) == bit(Suspended)) resume(e);
}
void despawn_if_far(u32 e) {
    const u32 own = r32(e + PLACED); if (has(e + FLAGS2, NeverLeaves) || has(e + FLAGS, Finished)) return;
    if (!r8(e + FAR_CHECKS)) { w8(e + CHECK_IN, r8(e + CHECK_IN) - 1u); if (r8(e + CHECK_IN)) return; w8(e + CHECK_IN, 16); }      // every 16 steps, every step once it is far
    const s32 range = own ? half(row_of(half(own + NUMBER)) + RANGE) + 384 : 3200; const u32 place = place_of(e); const Vector here = load_vector(place);
    const s32 away = std::min(math::largest_axis(here, load_vector(player_body())), math::largest_axis(here, load_vector(r32(r32(Camera) + BODY))));
    if (whole(away) < range) { w8(e + FAR_CHECKS, 0); return; }
    w8(e + FAR_CHECKS, r8(e + FAR_CHECKS) + 1u); if (r8(e + FAR_CHECKS) >= 45) despawn(e, own, place);
}
void check(u32 e) {                                     // after each update
    if (const u32 own = r32(e + PLACED); own && r16(own + DELAY)) count_down_state(e);
    if (!has(e + FLAGS2, NeverSuspended) && !has(e + FLAGS, Finished)) {
        const u32 body = r32(e + BODY);
        const bool stays = has(e + FLAGS2, SuspendedOutOfSight) ? half(body + SECTION) > 0 || section_state(body) == -1 : section_state(body) > 0;
        if (!stays) { suspend(e); return; }
    }
    despawn_if_far(e);
}
void check_suspended() {
    each(Suspended, [](u32 e) { const s32 state = section_state(r32(e + BODY)); if (state > 0 || (state == -1 && has(e + FLAGS2, SuspendedOutOfSight))) resume(e); despawn_if_far(e); });
}
bool may_go(u32 e) { return r8(e + CLASS) != Player_ && r8(e + CLASS) != Camera_; }
void store_all() { for (u32 list : {Everything, Suspended}) each(list, [](u32 e) { if (may_go(e) && !has(e + FLAGS2, NeverLeaves)) despawn(e, r32(e + PLACED), place_of(e)); }); }
void remove_users_of_pack(u32 pack) {
    for (u32 list : {Everything, Suspended}) each(list, [=](u32 e) { if (const u32 body = r32(e + BODY)) if (const u32 file = r32(body + FILE_); file && r32(file + 8) == pack) despawn(e, r32(e + PLACED), body); });
    to::particles_kill_by_pack(pack);
}
void remove_finished() {
    each(Everything, [](u32 e) {
        if (!has(e + FLAGS, Finished)) return;
        if (const u32 owner = r32(e + OWNER)) {
            int others = 0; for (u32 other = first(Everything); other && others < 2; other = next(other, Everything)) others += r32(other + OWNER) == owner;
            if (others < 2) clear_bits(owner + FLAGS, OwnsOthers);              // this was its last
        }
        removed(e); remove(e);
    });
}
void remove_owned(u32 owner) { for (u32 e = first(Everything); e; e = next(e, Everything)) if (r32(e + OWNER) == owner) set_bits(e + FLAGS, Finished); remove_finished(); }

// ---- A level starts, or starts again
void clear_row(u32 row) { w16(row + ROW_FLAGS, 0); w32(row + MADE, 0); w8(row + ROW_KEPT, 0); }
void reset_level() {
    for (u32 list : {Everything, Suspended}) each(list, [](u32 e) { if (may_go(e)) { despawn(e, r32(e + PLACED), place_of(e)); remove(e); } });
    to::particles_clear();
    to::copy_memory(first_record(), r32(StartCopy), r32(StartCopyBytes));
    Block placement(0x58); for (s32 n = 0; n < placement_count(); ++n) { const u32 row = row_of(n); unpack(r32(row), placement, row); const u32 which = class_of(placement); if (which != Player_ && which != Camera_) clear_row(row); }
}
// Numbers and counters that last beyond the level; true: the placement has changed
bool apply_saved(u32 placement, u32 which_class, u32 kind) {
    const s32 kept = half(placement + VALUE_A); const u32 value = Saved + SAVED_VALUES + u32(kept) * 8; bool changed = false;
    if (which_class == Trigger && kind == 2 && kept) { if (!r32(value + 4)) { w32(value + 4, 1); w16(value, r16(placement + WHAT)); } w16(placement + WHAT, r16(value)); changed = true; }
    if (which_class == Object && kind == 12 && kept) { w8(placement + KEPT, r8(value)); changed = true; }
    if (option(placement, OnPath)) { w16(placement + PATH_POINT, u32(r16(placement + PATH_POINT)) + 1); changed = true; }      // the level counts points from 0
    return changed;
}
void note_object(u32 placement, u32 kind, u32 number) { // things other code asks for by number
    const s32 a = half(placement + WHAT), c = half(placement + VALUE_B);
    if (kind == 2 && a == 24) add_to(CountedPickups, 1);
    if (kind == 90) w16(Marks + u32(a) * 2, number);
    if (kind == 9) { w16(Radios + u32(c) * 2, number); if (byte(LastStart) < c) w8(LastStart, u32(c)); }
    if (kind == 95) for (u32 i = 0; i < KIND95_COUNT; ++i) if (half(Kind95 + i * 2) == -1) { w16(Kind95 + i * 2, number); break; }
}
void init_level(u32 file) {
    for (u32 a : {CountedPickups, Restarting, Unnamed944, Unnamed5ec}) w32(a, 0);
    for (u32 a : {Unnamed8e1, Unnamed8e1 + 1, Unnamed8e1 + 2, Unnamed878, Unnamed879}) w8(a, 0);
    for (u32 i = 0; i < LEVEL_WORDS_BYTES; i += 4) w32(LevelWords + i, 0);
    auto swims = [](u32 level) { return level == 6 || level == 7; };           // the two halves of one level
    const s32 mode = byte(GameMode);
    if (r16(Saved + SAVED_NEXT) == mode || (!has(Saved + SAVED_OPTIONS, 0x100) && swims(r16(Saved + SAVED_NEXT)) && mode >= 5 && mode <= 7)) w32(Saved + SAVED_D8, 1);
    to::movie_pieces_init();
    { const s32 now = byte(GameMode); const bool restored = r8(Saved + SAVED_RESTORED) != 0;
      w32(OnlyOnce, (now == 9 && r32(Saved + SAVED_BC)) || (now == 5 && swims(r16(Saved + SAVED_NOW))) || restored || r8(ReplayedLevel));
      w8(Unnamed879, 0); w32(Unnamed930, 0); w16(Saved + SAVED_NOW, u32(now));
      for (u32 i = 0; i < MARK_COUNT * 2; i += 2) { w16(Marks + i, 0xffff); w16(Radios + i, 0xffff); }
      if (!restored) { w16(HealthSeen, 50); w16(Health, 50); w16(Unnamed780, 0); w16(Unnamed76a, 0); } }
    const s32 count = word(file + 8); w32(Placements, file); if (!count) return;
    w32(Rows, to::item_heap_alloc(u32(count) * ROW_BYTES, 0, 2));
    u32 copy_bytes = 0, record = first_record();        // twice what the records need: the original's mistake, but a restart then also restores what lies behind them
    for (s32 n = 0; n < placement_count(); ++n) { const u32 bytes = record_size(record); copy_bytes += bytes * 2; record += bytes; }
    record = first_record(); for (s32 n = 0; n < placement_count(); ++n) { const u32 row = row_of(n); w32(row, record); clear_row(row); record += record_size(record); }
    w8(LastStart, 0); for (u32 i = 0; i < KIND95_COUNT; ++i) w16(Kind95 + i * 2, 0xffff);
    { Block placement(0x50);
      for (s32 n = 0; n < placement_count(); ++n) {
          const u32 row = row_of(n); unpack(r32(row), placement, row); const u32 which_class = class_of(placement), kind = kind_of(placement);
          if (which_class == Object) note_object(placement, kind, u32(n));
          if (apply_saved(placement, which_class, kind)) write_back(r32(row), placement, row);
          set_spawn_range(placement, row, s32(which_class), s32(kind)); w8(row + ROW_SECTION, section_at({word(placement + X), word(placement + Y), word(placement + HEIGHT)}));
      } }
    const s32 now = byte(GameMode);
    if (now == 4 || now == 5 || now == 8 || now == 13 || now == 14) {           // the levels that can start again without loading
        const u32 copy = to::item_heap_alloc(copy_bytes, 0, 2); w32(StartCopy, copy); to::copy_memory(copy, first_record(), copy_bytes); w32(StartCopyBytes, copy_bytes);
    }
    for (u32 i = 1; i < KIND95_COUNT; ++i) if (half(Kind95 + i * 2) == -1) w16(Kind95 + i * 2, r16(Kind95));
}

// ---- Triggers
bool within(Vector place, u32 body, s32 range) {        // in a box, then in a ball
    const Vector other = load_vector(body); const s32 most = fine(range), least = difference(0, most);
    for (s32 d : {difference(place.x, other.x), difference(place.y, other.y), difference(place.z, other.z)}) if (d > most || d < least) return false;
    return math::distance(place, other) < range;
}
u32 find_object(Vector place, s32 range, u32 kind) {    // kind -1: any
    for (u32 e = first(Active); e; e = next(e, Active)) if (r8(e + CLASS) == Object && (kind == 0xffffffff || r8(e + KIND) == kind) && has(e + FLAGS2, TripsTriggers) && within(place, r32(e + BODY), range)) return e;
    return 0;
}
u32 find_character(Vector place, s32 range) { for (u32 e = first(Characters); e; e = next(e, Characters)) if (within(place, r32(e + BODY), range)) return e; return 0; }
bool camera_near(Vector place, s32 range) { return within(place, r32(r32(Camera) + BODY), range); }
enum Doing : s32 { UsesWeapon = 1, JumpsOrFalls = 2, Never1 = 5, Turns = 9, Never2 = 10, HasSaved = 14 };
bool player_does(u32 player, s32 what) {                // everything else: just being there is enough
    const u32 now = r32(r32(player + SCRIPT) + NOW);
    switch (what) {
    case UsesWeapon: return now == 0x4000018 || now == 0x400002c;
    case JumpsOrFalls: return now == 0x400000b || now == 0x400000c || (now >= 0x400000e && now <= 0x4000010) || now == 0x4000038;
    case Never1: case Never2: return false;
    case Turns: return now >= 0x400001e && now <= 0x4000021;
    case HasSaved: return r32(Saved + SAVED_BC) != 0;
    }
    return true;
}
bool player_near(Vector place, s32 range, s32 doing) { return within(place, player_body(), range) && player_does(r32(Player), doing); }

enum Near : s32 { NearCharacter = 3, NearPlayerOrCharacter = 4, NearPlayerOrCamera = 6, NearAnyone = 7, NearObject = 8, Nothing1 = 10, NearCamera = 11, Always = 12, Nothing2 = 13, NearMilo = 15, NearKida = 16, NearVinny = 17 };
enum Hero : u32 { Milo = 0, Vinny = 4, Kida = 5 };
// Does it go off? player: the player did it. other: who else.
bool tripped(u32 own, Vector place, u32& player, u32& other) {
    const s32 range = s16(math::magnitude(half(own + VALUE_A))), what = half(own + WHAT);
    auto by_player = [&] { if (!player_near(place, range, what)) return false; player = r32(Player); return true; };
    auto by_character = [&] { other = find_character(place, range); return other != 0; };
    auto by_camera = [&](u32& who) { if (!camera_near(place, range)) return false; who = r32(Player); return true; };
    auto by_object = [&](u32 kind) { other = find_object(place, range, kind); return other != 0; };
    auto by_hero = [&](u32 hero) { return (r8(r32(Player) + KIND) & 31u) == hero && by_player(); };
    switch (what) {
    case 0: case 1: case 2: case 5: case 9: case 14: return by_player();
    case NearCharacter: return by_character();
    case NearPlayerOrCharacter: return by_player() || by_character();
    case NearPlayerOrCamera: return by_player() || by_camera(other);
    case NearAnyone: return by_player() || by_character() || by_camera(other);
    case NearObject: {
        const s32 which = half(own + VALUE_D); if (!which || which > 9) return by_object(0xffffffff);
        if (by_object(u32(half(ObjectKinds + u32(which) * 2)))) return true;
        if (which == 1) return by_object(0x20) || by_object(0x21);             // some come in several shapes
        return which == 6 && (by_object(0x23) || by_object(0x24) || by_object(0x25));
    }
    case NearCamera: return by_camera(player);
    case Always: return true;
    case NearMilo: return by_hero(Milo);
    case NearKida: return by_hero(Kida);
    case NearVinny: return by_hero(Vinny);
    }
    return false;
}
constexpr u8 OnSlide = 0x30;
constexpr u32 Standing = 0x4000002, Riding = 0x400004e, InScene = 0x4000013, Dying = 0x4000016;
void leave_slide(u32 e) {
    u32 player = r32(Player); const u32 script = r32(player + SCRIPT); if (r32(script + NOW) != Riding) return;
    const u32 body = r32(player + BODY); w8(CameraMode, 0); set_bits(player + FLAGS, Moves | Falls); set_half_bits(player + LISTED, bit(Riders)); relink(player);
    w8(body + STEP, 0); w32(script + WANTED, Standing); to::set_animation_script(r32(Player), 1, 1, 16);
    player = r32(Player); clear_bits(player + FLAGS, 0x100000); w32(r32(e + CONTROL) + 0x74, InScene);       // a trigger has no control block: this lands in the console's low memory, where nothing reads it
}
void enter_slide(u32 e, u32 own, u32 place) {
    const u32 player = r32(Player), body = r32(player + BODY); if (r8(body + STEP) == OnSlide) return;
    const u32 script = r32(player + SCRIPT), route = r32(e + ROUTE); clear_bits(player + FLAGS, Moves | Falls); clear_half_bits(player + LISTED, bit(Riders)); relink(player);
    w8(body + STEP, OnSlide); w32(script + WANTED, Riding); to::set_animation_script(r32(Player), 1, 0, 4);
    const u32 slide = create(load_vector(place), Object, 19, 0, -1), its_route = r32(slide + ROUTE); w16(r32(slide + BODY) + DAMAGE, half(own + VALUE_B) != 1);
    if (!its_route || !route) return;                   // the original stops here for ever
    move(its_route, route, ROUTE_BYTES); set_bits(r32(Player) + FLAGS, 0x180000); w8(body + 0x7b, 6); w32(r32(e + CONTROL) + 0x74, Riding);       // as above
}
void act(u32 e, u32 own, u32 place, u32 player, u32 other) {
    switch (half(own + VALUE_B)) {
    case 1: case 7: enter_slide(e, own, place); break;
    case 2: leave_slide(e); break;
    case 3: {
        const u32 file = to::find_file(r32(LevelFiles + u32(byte(GameMode)) * 16));
        if (const u32 texture = to::find_texture(file, 0x5000000u + u32(half(own + VALUE_C)))) w8(texture + 0x12, 0);
        break;
    }
    case 5: {                                           // whoever set it off dies
        if (!other) other = player;
        const u32 body = r32(other + BODY), script = r32(other + SCRIPT);
        if (body) w16(body + HEALTH, 0); else set_bits(other + FLAGS, Finished);
        if (script) w32(script + WANTED, Dying);
        break;
    }
    case 6: call5(sfx_play, r32(TriggerSounds + u32(half(own + VALUE_C)) * 4), place, 255, 0x2000, 0x8000); break;
    case 8: move(r32(r32(Player) + ROUTE), r32(e + ROUTE), ROUTE_BYTES); break;
    }
}
void update_trigger(u32 e) {
    const u32 own = r32(e + PLACED), place = r32(e + SPOT);
    switch (r8(e + KIND)) {
    case 0: break;
    case 1:                                             // a timer
        if (has(e + FLAGS, JustMade)) w16(own + COUNTDOWN, r16(own + WHAT));
        { const s32 left = half(own + COUNTDOWN); w16(own + COUNTDOWN, u32(left) - 1); if (left > 0) return; }
        w16(own + SIGNAL, r16(own + STATE)); fire_links(e);
        if (half(own + VALUE_A)) { set_bits(own + STATE, SwitchOff); apply_state(e); } else set_bits(e + FLAGS, Finished);
        return;
    case 2: if (!half(own + WHAT)) { fire_links(e); set_bits(e + FLAGS, Finished); } return;        // a counter that starts at zero
    case 3: case 4: to::camera_trigger_update(e); return;
    case 6: to::trigger_set_light_effect(place, own, e); return;
    default: return;
    }
    if (Europe && option(own, Cancelled)) { set_bits(e + FLAGS, Finished); return; }
    u32 player = 0, other = 0; if (!tripped(own, load_vector(place), player, other)) { w8(own + INSIDE, 0); return; }
    // It goes off once for each visit: INSIDE says who is still there, 1 the player, 4 someone else
    const u32 hero = r32(Player); const s32 inside = byte(own + INSIDE); if ((inside == 1 && hero && player == hero) || inside == 4) return;
    if (!option(own, FiresAlways)) w8(own + INSIDE, hero && player == hero ? 1 : 4);
    act(e, own, place, player, other); fire_links(e);
}

// ---- The step
void move_body(u32 e, u32 body) {
    if (has(e + FLAGS, Falls)) add_to(body + SPEED + 8, difference(0, word(body + GRAVITY)));
    if (has(e + FLAGS, Moves)) {
        if (!has(e + FLAGS, Carried)) for (u32 i = 0; i < 12; i += 4) add_to(body + i, word(body + SPEED + i));
        if (!body) return;                              // some entities have none
        if (r8(body + GROUND) && r8(e + CLASS) != Object) {                      // on the ground it straightens up
            add_to(body + ROLL_SPEED, -(math::sine(half(body + ROLL)) >> 4)); add_to(body + PITCH_SPEED, -(math::sine(half(body + PITCH)) >> 4));
        }
        for (u32 i = 0; i < 3; ++i) w16(body + ROLL + i * 2, u32(r16(body + ROLL + i * 2)) + r16(body + ROLL_SPEED + i * 4));
    }
    if (!body) return;
    const Vector now = load_vector(body), before = load_vector(body + BEFORE); const s32 x = s16(whole(difference(before.x, now.x))), y = s16(whole(difference(before.y, now.y)));
    w32(body + MOVED, u32(x * x) + u32(y * y)); store_vector(body + BEFORE, now);
    if (!has(e + FLAGS2, KeepsTurning)) { w32(body + ROLL_SPEED, 0); w32(body + PITCH_SPEED, 0); w16(body + TURN, 0); }
    if (has(e + FLAGS, Slows)) for (u32 i = 0; i < 12; i += 4) w32(body + SPEED + i, u32(math::times(word(body + SPEED + i), half(body + DRAG)) >> 10));
}
void apply_motion(u32 e) {
    const u32 body = r32(e + BODY); move_body(e, body);
    if (!has(e + FLAGS2, KeepsSection)) w16(body + SECTION, section_at(body, half(body + CENTRE)));
}
void update(u32 e) {
    const u32 body = r32(e + BODY); if (has(e + FLAGS, NeedsFloor)) to::init_actor_floor(e);
    const u32 flags = r32(e + FLAGS); w32(e + FLAGS, flags & ~WasHurt);
    if (flags & (JustMade | Works)) {
        if (const u32 update_class = r32(Updates + r8(e + CLASS) * 4)) guest(update_class, e);
        if (has(e + FLAGS, HasHandler)) { const u32 c = r8(e + CLASS); if (c == Monster || c == Object || c == Player_) guest(r32(e + HANDLER), e, body, r32(e + MIND)); else guest(r32(e + HANDLER), e); }
    }
    const u32 after = r32(e + FLAGS); w32(e + FLAGS, after & ~JustMade);
    if (after & Works) { apply_motion(e); if (r16(e + PARTS) & HasColours) to::colour_cycle_update(e); }
}
void update_and_check(u32 e) { update(e); check(e); }
void update_active() { each(Active, [](u32 e) { if (!(r16(e + LISTED) & (bit(Platforms) | bit(Extras))) && !has(e + FLAGS, Finished)) update_and_check(e); }); }
void update_platforms() { each(Platforms, [](u32 e) { if (!(r16(e + LISTED) & bit(Extras)) && !has(e + FLAGS, Finished)) update_and_check(e); }); }
void update_extras() {                                  // missiles, effects and machines, some with sounds or sparks of their animation
    each(Extras, [](u32 e) {
        const u32 script = r32(e + SCRIPT); if (!script) { update_and_check(e); return; }
        if (has(e + FLAGS, Finished)) return;
        update_and_check(e); to::update_script_bones(e); if (!has(e + FLAGS, HasSounds)) return;
        const u32 body = r32(e + BODY), mind = r32(e + MIND);
        auto hum = [=](u32 sound) { if (!(to::sfx_is_playing_on_entity(e, sound) & 0xff)) call5(sfx_play_on_entity, sound, e, 120, 0x1800, 0x4000); };
        switch (to::script_id_at(r32(body + FILE_), r32(script + NOW))) {
        case 0x4008015: to::spark_between_points(e); break;
        case 0x4008076: to::timed_shooter_pattern(e, body); break;
        case 0x4008078: hum(0x6bd); break;
        case 0x400808d: hum(0x6c6); break;
        }
    });
}
void update_triggers() {
    each(Triggers, [](u32 e) {
        if ((r32(e + FLAGS) & (Finished | Works)) == Works) { if (r8(e + CLASS) == Trigger) update_trigger(e); else guest(r32(e + HANDLER), e); clear_bits(e + FLAGS, JustMade); }
        check(e);
    });
}
void carry_riders() { for (u32 e = first(Riders); e; e = next(e, Riders)) if (const u32 platform = r32(r32(e + BODY) + STANDS_ON)) to::ride_platform(e, platform); }

// ---- The arguments, as the game passes them
template <void (*F)()> u32 plain() { F(); return 0; }
template <void (*F)(u32)> u32 plain() { F(arg(0)); return 0; }
Vector place_args() { return {s32(arg(0)), s32(arg(1)), s32(arg(2))}; }
Vector fine_args() { return {fine(s32(arg(0))), fine(s32(arg(1))), fine(s32(arg(2)))}; }
Vector fine_vector(u32 a) { const Vector v = load_vector(a); return {fine(v.x), fine(v.y), fine(v.z)}; }
u32 kept(u32 found, u32 to) { if (found) w32(to, found); return found != 0; }
u32 h_create() { return create(place_args(), arg(3) & 0xff, stacked(4) & 0xff, stacked(5), s32(stacked(6))); }
}

void relink(u32 e) {                                    // makes the lists it is in agree with LISTED
    const u32 wanted = r16(e + LISTED), changed = wanted ^ r16(e + IN_LISTS); if (!changed) return;
    for (u32 n = 0; n < ListCount; ++n) if (changed >> n & 1) {
        const u32 head = Lists + n * 4, links = LINKS + n * 8;
        if (wanted >> n & 1) { const u32 old = r32(head); w32(e + links, 0); w32(e + links + 4, old); if (old) w32(old + links, e); w32(head, e); }
        else { const u32 before = r32(e + links), after = r32(e + links + 4); w32(before ? before + links + 4 : head, after); if (after) w32(after + links, before); }
    }
    w16(e + IN_LISTS, r16(e + LISTED));
}
u32 create(Vector place, u32 which_class, u32 kind, u32 placement, s32 section) {
    if (byte(NoMonsters) == 2 && which_class == Monster) return 0;
    if (which_class == Player_) { kind = to::select_hero_model() & 0xff; if (r32(Player)) return 0; }          // a second player: the original stops here for ever
    const u32 e = alloc(); if (!e) return 0;
    w16(e + LISTED, bit(Everything)); w8(e + CLASS, which_class); w8(e + KIND, kind);
    if (which_class == Trigger) {
        w16(e + PARTS, HasSpot); if (!alloc_parts(e)) { remove(e); return 0; }
        w32(e + FLAGS, Works); w32(e + FLAGS2, NeverSuspended);
    } else if (setup(e, placement, &place, false, section) < 1) { remove(e); return 0; }
    set_bits(e + FLAGS, JustMade | NeedsFloor);
    if (const u32 body = r32(e + BODY)) {
        const u32 falling = r32(Falling);
        w32(body + GRAVITY, u32(half(falling))); w16(body + DRAG, r16(falling + 2)); w16(body + OPACITY, 255); w16(body + 0x7e, 0xffff); w16(body + 0x82, 0xffff); w16(body + SHADOW, 0x400);
        w32(body + 0x8c, 0); w32(body + 0x90, 0); w16(body + 0x74, 50); w32(body + TINT, 0x80404040); w32(body + TINT + 4, 0x80404040); if (!r16(body + HEALTH)) w16(body + HEALTH, 140);
    }
    if (const u32 spot = r32(e + SPOT)) store_vector(spot, place);
    init_brain(e, placement);
    if (r16(e + PARTS) & HasColours) { to::colour_cycle_start(e, 0, 0); set_bits(e + FLAGS2, ColoursChange); }
    if (r8(e + CLASS) == Camera_) w32(Camera, e);
    if (r8(e + CLASS) == Player_) to::hero_init(e);
    default_lists(e); relink(e); w32(LastMade, e);
    return e;
}
void unpack(u32 record, u32 to, u32 row) {
    const u32 flags = r16(record), low = r16(record + 8); w16(to + STORED, flags);
    for (u32 i = 0; i < 3; ++i) w32(to + i * 4, u32(half(record + 2 + i * 2) * 32 + s32(low >> i * 5 & 31)));
    w16(to + SORT, r16(record + 10)); record += 12;
    auto take = [&] { const u32 v = r16(record); record += 2; return v; };
    for (const Number& n : numbers) w16(to + n.to, flags & n.flag ? take() : n.to >= LINK1 && n.to < WHAT ? 0xffff : 0);   // no link: -1
    for (u8 angle : angles) w16(to + angle, flags & HasAngles ? take() : 0);
    if (option(to, OnPath)) { w16(to + PATH_NUMBER, take()); w16(to + PATH_POINT, take()); }
    w16(to + PICTURE, flags & HasPicture ? take() : 0xffff); w8(to + KEPT, r8(row + ROW_KEPT));
}
void write_back(u32 record, u32 from, u32 row) {        // only numbers the record has room for, whatever the flags say now
    if (option(from, NotWritten)) return;
    const u32 flags = r16(record); const bool stays = (r16(row + ROW_FLAGS) & StaysPut) != 0; w16(record, r16(from + STORED));
    if (!stays) {
        const Vector v{word(from + X), word(from + Y), word(from + HEIGHT)}; const s32 packed[] = {v.x, v.z, v.y}; u32 low = 0;
        for (u32 i = 0; i < 3; ++i) { w16(record + 2 + i * 2, u32(packed[i] >> 5)); low |= (u32(packed[i]) & 31) << i * 5; }
        w16(record + 8, low); w8(row + ROW_SECTION, section_at(v));
    }
    w16(record + 10, r16(from + SORT)); record += 12;
    auto put = [&](u32 v) { w16(record, v); record += 2; };
    for (const Number& n : numbers) if (flags & n.flag) put(r16(from + n.to));
    if (flags & HasAngles) for (u8 angle : angles) put(r16(from + angle));
    if (option(from, OnPath)) { if (stays) record += 4; else { put(r16(from + PATH_NUMBER)); put(r16(from + PATH_POINT)); } }
    if (flags & HasPicture) put(r16(from + PICTURE));
    w8(row + ROW_KEPT, r8(from + KEPT));
}
}

void add_entities() {
    using namespace entities;
    auto on = [](const char* name, u32 usa, u32 eu, Fn fn) { add("entities", name, at(usa, eu), fn); };
    on("entity_setup_from_definition", 0x80028cf8, 0x80028e1c, by_table<to::entity_setup_from_definition>);
    on("destroy_entities_using_pack", 0x80029128, 0x8002924c, plain<remove_users_of_pack>);
    on("placement_get_class", 0x8002b788, 0x8002b97c, by_table<to::placement_get_class>);
    on("placement_get_type", 0x8002b7d0, 0x8002b9c4, by_table<to::placement_get_type>);
    on("placement_set_spawn_range", 0x8002b818, 0x8002ba0c, [] { set_spawn_range(arg(0), arg(1), s32(arg(2)), s32(arg(3))); return 0u; });
    on("level_entities_reset", 0x8002b938, 0x8002bb2c, plain<reset_level>);
    on("level_entities_init", 0x8002bf94, 0x8002c188, plain<init_level>);
    on("placement_record_size", 0x8002c5d4, 0x8002c7c8, [] { return record_size(arg(0)); });
    on("placement_unpack", 0x8002c6c0, 0x8002c8b4, by_table<to::placement_unpack>);
    on("placement_write_back", 0x8002c940, 0x8002cb34, by_table<to::placement_write_back>);
    on("entities_spawn_near", 0x8002cc54, 0x8002ce48, by_table<to::entities_spawn_near>);
    on("placement_spawn", 0x8002cf38, 0x8002d12c, [] { return spawn(arg(0), arg(1), arg(2), arg(3)); });
    on("placement_respawn", 0x8002d360, 0x8002d554, by_table<to::placement_respawn>);
    on("placement_get_entity", 0x8002d414, 0x8002d608, by_table<to::placement_get_entity>);
    on("entity_apply_state_flags", 0x8002d4b0, 0x8002d6a4, plain<apply_state>);
    on("entity_delayed_state", 0x8002d66c, 0x8002d860, plain<count_down_state>);
    on("entity_send_signal", 0x8002d6b4, 0x8002d8a8, by_table<to::entity_send_signal>);
    on("entity_fire_links", 0x8002d814, 0x8002da08, plain<fire_links>);
    on("entity_fire_one_link", 0x8002d8b0, 0x8002daa4, [] { return fire_one_link(arg(0), s32(arg(1))); });
    on("entity_on_removed", 0x8002d940, 0x8002db34, plain<removed>);
    on("entity_owner_removed", 0x8002da0c, 0x8002dc00, [] { owner_removed(arg(0), arg(1)); return 0u; });
    on("clear_references_to_entity", 0x8002dab4, 0x8002dca8, plain<clear_references>);
    on("trigger_update", 0x8002db70, 0x8002dd64, plain<update_trigger>);
    on("trigger_find_object", 0x8002e37c, 0x8002e590, by_table<to::trigger_find_object>);
    on("trigger_find_character", 0x8002e4c4, 0x8002e6d8, [] { return kept(find_character(load_vector(arg(0)), s32(arg(1))), arg(2)); });
    on("trigger_camera_near", 0x8002e5c4, 0x8002e7d8, [] { const bool is = camera_near(load_vector(arg(0)), s32(arg(1))); if (is) w32(arg(2), r32(Player)); return u32(is); });
    on("trigger_player_near", 0x8002e6a4, 0x8002e8b8, [] { const bool is = player_near(load_vector(arg(0)), s32(arg(1)), s32(arg(2))); if (is) w32(arg(3), r32(Player)); return u32(is); });
    on("player_action_matches", 0x8002e7b8, 0x8002e9cc, [] { return u32(player_does(arg(0), s32(arg(1)))); });
    on("static_entities_despawn_check", 0x8002e89c, 0x8002eab0, plain<check_suspended>);
    on("entity_despawn_check", 0x8002e97c, 0x8002eb90, plain<check>);
    on("entity_despawn_store", 0x8002ea80, 0x8002ec94, by_table<to::entity_despawn_store>);
    on("entity_despawn_if_far", 0x8002eba8, 0x8002edbc, plain<despawn_if_far>);
    on("entities_spawn_near_now", 0x8002f15c, 0x8002f370, by_table<to::entities_spawn_near_now>);
    on("entities_store_all", 0x8002f188, 0x8002f39c, plain<store_all>);
    on("entity_lists_clear", 0x8003e220, 0x8003e468, plain<clear_lists>);
    on("entity_lists_relink", 0x8003e240, 0x8003e488, plain<relink>);
    on("entity_suspend", 0x8003e2f8, 0x8003e540, plain<suspend>);
    on("entity_resume", 0x8003e324, 0x8003e56c, plain<resume>);
    on("entity_update", 0x8003e738, 0x8003e8f8, plain<update>);
    on("update_active_entities", 0x8003e858, 0x8003ea18, plain<update_active>);
    on("update_misc_entities", 0x8003e8d8, 0x8003ea98, plain<update_extras>);
    on("update_triggers", 0x8003ea74, 0x8003ec34, plain<update_triggers>);
    on("update_platforms_first", 0x8003eb24, 0x8003ece4, plain<update_platforms>);
    on("carry_riders", 0x8003ec98, 0x8003ee58, plain<carry_riders>);
    on("entity_apply_motion", 0x8003ecf4, 0x8003eeb4, plain<apply_motion>);
    on("delete_finished_entities", 0x8003ef3c, 0x8003f0fc, plain<remove_finished>);
    on("spawn_entity_units", 0x8003fad8, 0x8003fc98, by_table<to::spawn_entity_units>);
    on("spawn_entity_wrap", 0x8003fb18, 0x8003fcd8, by_table<to::spawn_entity_wrap>);
    on("spawn_entity_like", 0x8003fb4c, 0x8003fd0c, by_table<to::spawn_entity_like>);
    on("spawn_entity_above", 0x8003fbb8, 0x8003fd78, by_table<to::spawn_entity_above>);
    on("spawn_entity_wrap2", 0x8003fc08, 0x8003fdc8, by_table<to::spawn_entity_wrap2>);
    on("spawn_owned_units", 0x8003fc3c, 0x8003fdfc, by_table<to::spawn_owned_units>);
    on("spawn_owned_like", 0x8003fc78, 0x8003fe38, by_table<to::spawn_owned_like>);
    on("spawn_owned_at_joint", 0x8003fcdc, 0x8003fe9c, by_table<to::spawn_owned_at_joint>);
    on("spawn_owned_entity", 0x8003fd20, 0x8003fee0, by_table<to::spawn_owned_entity>);
    on("create_entity", 0x8003fd94, 0x8003ff54, h_create);
    on("entity_default_lists", 0x8003fffc, 0x800401bc, plain<default_lists>);
    on("entity_init_brain", 0x80040040, 0x80040200, [] { init_brain(arg(0), arg(1)); return 0u; });
    on("entities_drop_draw_data", 0x80040208, 0x800403c8, by_table<to::entities_drop_draw_data>);
    on("entity_alloc", 0x80040228, 0x800403e8, [] { return alloc(); });
    on("entity_free_parts", 0x800402a8, 0x80040468, plain<free_parts>);
    on("entity_delete", 0x80040318, 0x800404d8, plain<remove>);
    on("entity_alloc_parts", 0x80040388, 0x80040548, by_table<to::entity_alloc_parts>);
    on("delete_owned_entities", 0x80040470, 0x80040630, plain<remove_owned>);
}
}

// For the other files: calls.h.
namespace atl::to {
using namespace entities;
void entity_lists_relink(u32 a0) { relink(a0); }
u32 spawn_entity_units(u32 a0, u32 a1, u32 a2, u32 a3, u32 a4) { return create(Vector{fine(s32(a0)), fine(s32(a1)), fine(s32(a2))}, a3 & 0xff, a4 & 0xff, 0, -1); }
u32 spawn_owned_units(u32 a0, u32 a1, u32 a2, u32 a3, u32 a4, u32 a5) { return create_owned(Vector{fine(s32(a0)), fine(s32(a1)), fine(s32(a2))}, a3 & 0xff, a4 & 0xff, a5); }
u32 entities_spawn_near_now() { spawn_near(true, false, false, 0); return 0u; }
u32 spawn_owned_entity(u32 a0, u32 a1, u32 a2, u32 a3, u32 a4, u32 a5) { return create_owned(Vector{s32(a0), s32(a1), s32(a2)}, a3 & 0xff, a4 & 0xff, a5); }
u32 spawn_owned_at_joint(u32 a0, u32 a1, u32 a2, u32 a3) { return create_owned(fine_vector(a0), a1 & 0xff, a2 & 0xff, a3); }
void entity_fire_links(u32 a0) { fire_links(a0); }
u32 spawn_entity_like(u32 a0, u32 a1, u32 a2) { const u32 body = a0; return lit_like(create(load_vector(body), a1 & 0xff, a2 & 0xff, 0, -1), body); }
u32 placement_get_entity(u32 a0) { return entity_of(s32(a0)); }
void entity_delete(u32 a0) { remove(a0); }
void static_entities_despawn_check() { check_suspended(); }
void entity_apply_state_flags(u32 a0) { apply_state(a0); }
u32 spawn_entity_wrap(u32 a0, u32 a1, u32 a2, u32 a3, u32 a4) { return create(Vector{s32(a0), s32(a1), s32(a2)}, a3 & 0xff, a4 & 0xff, 0, -1); }
u32 entity_despawn_store(u32 a0, u32 a1, u32 a2) { despawn(a0, a1, a2); return 0u; }
u32 entity_alloc_parts(u32 a0) { return u32(alloc_parts(a0)); }
u32 trigger_find_object(u32 a0, u32 a1, u32 a2, u32 a3) { return kept(find_object(load_vector(a0), s32(a1), a3), a2); }
u32 spawn_owned_like(u32 a0, u32 a1, u32 a2, u32 a3) { const u32 body = a0; return lit_like(create_owned(load_vector(body), a1 & 0xff, a2 & 0xff, a3), body); }
void destroy_entities_using_pack(u32 a0) { remove_users_of_pack(a0); }
u32 entity_setup_from_definition(u32 a0, u32 a1, u32 a2, u32 a3, u32 a4) { Vector place{}; if (a2) place = load_vector(a2); return u32(setup(a0, a1, a2 ? &place : nullptr, a3 != 0, s32(a4))); }
void delete_owned_entities(u32 a0) { remove_owned(a0); }
void entity_default_lists(u32 a0) { default_lists(a0); }
void entity_update(u32 a0) { update(a0); }
u32 entity_send_signal(u32 a0, u32 a1) { return send(s16(a0), a1); }
u32 placement_respawn(u32 a0) { return respawn(s32(a0)); }
u32 spawn_entity_wrap2(u32 a0, u32 a1, u32 a2, u32 a3, u32 a4, u32 a5) { return create(Vector{s32(a0), s32(a1), s32(a2)}, a3 & 0xff, a4 & 0xff, 0, s32(a5)); }
u32 spawn_entity_above(u32 a0, u32 a1, u32 a2, u32 a3) { const u32 body = a0; Vector v = load_vector(body); v.z = s32(plus(u32(v.z), u32(fine(s32(a1))))); return create(v, a2 & 0xff, a3 & 0xff, 0, half(body + SECTION)); }
u32 placement_unpack(u32 a0, u32 a1, u32 a2, u32 a3) { unpack(a0, a1, a3); return 0u; }
u32 placement_get_class(u32 a0) { return class_of(a0); }
u32 placement_get_type(u32 a0) { return kind_of(a0); }
u32 placement_write_back(u32 a0, u32 a1, u32 a2) { write_back(a0, a1, a2); return 0u; }
u32 entities_spawn_near(u32 a0, u32 a1, u32 a2, u32 a3) { spawn_near(a0, a1, a2, s32(a3)); return 0u; }
void level_entities_reset() { reset_level(); }
void entities_store_all() { store_all(); }
void delete_finished_entities() { remove_finished(); }
void update_platforms_first() { update_platforms(); }
void carry_riders() { entities::carry_riders(); }
void update_active_entities() { update_active(); }
void update_misc_entities() { update_extras(); }
void update_triggers() { entities::update_triggers(); }
u32 entities_drop_draw_data() { to::objects_free_models(0); return 0u; }
void level_entities_init(u32 a0) { init_level(a0); }
void entity_lists_clear() { clear_lists(); }
}
