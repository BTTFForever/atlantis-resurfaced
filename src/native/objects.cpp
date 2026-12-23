// Objects, first half, translated exactly from the console's code. The names and layouts are in objects.h.
// Code of other parts is called with guest(), in the original's order: it sees the same memory at each call.
#include "objects.h"
#include "maths.h"
#include <utility>

namespace atl {
namespace objects {
namespace {
using math::plus; using math::difference; using math::times; using math::magnitude; using math::Vector; using math::load_vector; using math::store_vector;
#ifdef ATLANTIS_EU
constexpr bool Europe = true;                           // the later version of the game: looks whether there was room for a new particle or object
#else
constexpr bool Europe = false;
#endif
constexpr u32 Player = at(0x80095e84, 0x800961f0), Camera = at(0x80095e88, 0x800961f4), LevelNow = at(0x800956ad, 0x80095a1d), Steps = at(0x80095c08, 0x80095f78), Pictures = at(0x80095c0c, 0x80095f7c),
              Beat = at(0x800963d8, 0x8009675c), Lists = at(0x800966d8, 0x80096a58), Sections = at(0x800967a8, 0x80096b28), Sines = at(0x8008cb9c, 0x8008cf0c), Voices = at(0x800872bc, 0x8008762c),
              Held = at(0x80096f28, 0x800972a8), Pressed = at(0x80096f2c, 0x800972ac), StickAcross = at(0x800969c8, 0x80096d48), LevelTextures = at(0x800967a0, 0x80096b20), Health = at(0x80096762, 0x80096ae2),
              Checkpoint = at(0x80095e8c, 0x800961f8), Busy = at(0x80095879, 0x80095be9), Speaking = at(0x800965f0, 0x80096970), HandMeter = at(0x800960a8, 0x80096414), WeaponChanged = at(0x800968b1, 0x80096c31),
              CameraSettings = at(0x80095c2c, 0x80095f9c), CameraKept = at(0x80096c70, 0x80096ff0), Followed = at(0x800a3c5c, 0x800a4000), Record = at(0x80098eb8, 0x80099238);
// Record is what a saved game keeps; per level: a bit mask of movie pieces in a byte, and the levels whose two special pick-ups have been taken as bits
constexpr u32 TakenA = Record + 0x88, TakenB = Record + 0x8c, MoviePieces = Record + 0xa2, HasItem2B = Record + 0xc8, HasItem2C = Record + 0xcc, HasItem2E = Record + 0xd0;

constexpr u32 script_is_class = at(0x8003e098, 0x8003e2e0), start_queued_animation = at(0x80039dc0, 0x8003a008), request_animation = at(0x80039e00, 0x8003a048), set_animation_script = at(0x80039e24, 0x8003a06c),
              update_animation = at(0x80039fd8, 0x8003a220), entity_lists_relink = at(0x8003e240, 0x8003e488), entity_update = at(0x8003e738, 0x8003e8f8), delete_owned_entities = at(0x80040470, 0x80040630),
              spawn_like = at(0x8003fb4c, 0x8003fd0c), spawn_owned_like = at(0x8003fc78, 0x8003fe38), spawn_owned_at = at(0x8003fcdc, 0x8003fe9c), spawn_owned = at(0x8003fd20, 0x8003fee0),
              spawn_effect_model = at(0x80025cb4, 0x80025de4), placement_respawn = at(0x8002d360, 0x8002d554), placement_get_entity = at(0x8002d414, 0x8002d608), entity_send_signal = at(0x8002d6b4, 0x8002d8a8),
              entity_fire_links = at(0x8002d814, 0x8002da08), trigger_find_object = at(0x8002e37c, 0x8002e590), hero_rebuild = at(0x8004054c, 0x8004070c), place_player_at_checkpoint = 0x800142ac;
constexpr u32 character_take_damage = at(0x80037734, 0x80037974), damage_player = 0x80013bd4, use_up_ammo = at(0x80016498, 0x800164e0), backpack_add = at(0x80019ffc, 0x8001a07c),
              backpack_remove = at(0x8001a6c8, 0x8001a748), backpack_count = at(0x8001b620, 0x8001b6e0), marker_position = at(0x8005fbc8, 0x8005fe78), section_at_point = at(0x8004957c, 0x8004973c),
              section_at_position = at(0x80049658, 0x80049818), find_floor = at(0x8005e3d8, 0x8005e688), floor_flags = at(0x8005d38c, 0x8005d63c), nearest_on_segment = at(0x800616ec, 0x8006199c),
              level_get_path = at(0x8004a2f4, 0x8004a4b4);
constexpr u32 play_on_entity = at(0x80028564, 0x80028688), play_at = at(0x8002869c, 0x800287c0), stop_on_entity = at(0x800289c0, 0x80028ae4), is_playing = at(0x80028a9c, 0x80028bc0),
              set_volume = at(0x80028bf4, 0x80028d18), sound_pause_all = at(0x80028b80, 0x80028ca4), update_sound = at(0x800650cc, 0x800653a4), stream_command = at(0x80066044, 0x8006631c),
              message_start = at(0x80029800, 0x80029924), speech_has_clip = at(0x800297d8, 0x800298fc), rumble = at(0x800688f4, 0x80068bcc), save_prompt_open = at(0x80026b60, 0x80026c90);
constexpr u32 particle_spawn = at(0x800370e4, 0x80037324), particle_at_body = at(0x800370bc, 0x800372fc), particle_xyz = at(0x80037088, 0x800372c8), trail_add = at(0x8002abf0, 0x8002ade4), trail_free = at(0x8002acc4, 0x8002aeb8),
              build_bolt = at(0x8001f194, 0x8001f268), bolt_from_object = at(0x800163e4, 0x8001642c), bolt_random_end = at(0x80018694, 0x800186f4), hud_show_items = at(0x800596bc, 0x800598b4),
              find_file = at(0x80043660, 0x80043820), model_index = at(0x80044558, 0x80044718), find_texture = at(0x8004444c, 0x8004460c), swap_texture = at(0x8004e61c, 0x8004e7dc), model_lights = at(0x8004e8dc, 0x8004ea9c),
              nearest_colour_effect = at(0x800498bc, 0x80049a7c), camera_set_mode = at(0x80055ad0, 0x80055cc8), camera_copy_state = at(0x80056278, 0x80056470), find_door_portals = at(0x8005cc54, 0x8005cf04),
              set_portals_open = at(0x8005cc14, 0x8005cec4);
// Callbacks for lights and coloured meshes: the game calls them by these addresses
constexpr u32 light_flicker = at(0x8001d9f8, 0x8001dab8), light_pulse = at(0x8001da24, 0x8001dae4), light_spin = at(0x8001da64, 0x8001db24), light_off = at(0x8001da80, 0x8001db40), light_on = at(0x8001da88, 0x8001db48),
              mesh_light = at(0x80048c54, 0x80048e14), mesh_ripple = at(0x80048d24, 0x80048ee4);

s32 word(u32 a) { return s32(r32(a)); }
s32 half(u32 a) { return s16(r16(a)); }
s32 byte(u32 a) { return s8(r8(a)); }
void add_to(u32 a, s32 v) { w32(a, plus(r32(a), u32(v))); }
void add_half(u32 a, s32 v) { w16(a, u32(r16(a)) + u32(v)); }
void add_byte(u32 a, s32 v) { w8(a, u32(r8(a)) + u32(v)); }
void set_bits(u32 a, u32 v) { w32(a, r32(a) | v); }
void clear_bits(u32 a, u32 v) { w32(a, r32(a) & ~v); }
bool has(u32 a, u32 bits) { return (r32(a) & bits) != 0; }
bool bit(s32 mask, u32 n) { return (mask >> (n & 31) & 1) != 0; }
s32 left(s32 a, int n) { return s32(u32(a) << n); }
s32 quotient(s32 a, s32 b) { return !b ? (a < 0 ? 1 : -1) : b == -1 ? s32(0u - u32(a)) : a / b; }     // the console divides by zero without a fault
s32 remainder(s32 a, s32 b) { return !b ? a : b == -1 ? 0 : a % b; }
s32 sine(s32 a) { return half(Sines + (u32(a) & 0xfff) * 4); }
s32 cosine(s32 a) { return half(Sines + 2 + (u32(a) & 0xfff) * 4); }
s32 direction(s32 x, s32 y) { return s16(math::angle_of(x, y)); }
s32 turn_between(s32 to, s32 from) { return left(difference(to, from), 20) >> 20; }     // -2048 to 2047
s32 root(s32 v) { return v <= 0 ? 0 : math::square_root(v); }
s32 chance(s32 limit) { return limit ? math::below(math::gameplay_random(), limit) : 0; }             // 0 to limit - 1
s32 visual_chance(s32 limit) { return limit ? math::below(math::random(math::visual), limit) : 0; }
s32 distance(u32 a, u32 b) { return math::distance(load_vector(a), load_vector(b)); }
u32 player_body() { return r32(r32(Player) + BODY); }
u32 character() { return r8(r32(Player) + KIND); }
s32 level() { return byte(LevelNow); }
s32 tenths(u32 a) { return left(half(a), 7) / 10; }     // distances in placements: 10 is 128 units
s32 radius(u32 body) { return s16(r32(body + SIZE)) >> 2; }
void set_radius(u32 body, s32 v) { w32(body + SIZE, (r32(body + SIZE) & 0xffff0003) | (u32(v) & 0x3fff) << 2); }
void set_scale(u32 body, s32 v) { for (u32 i = 0; i < 6; i += 2) w16(body + SCALE + i, u32(v)); }
void set_angles(u32 body, s32 roll, s32 pitch, s32 heading) { w16(body + ROLL, u32(roll)); w16(body + PITCH, u32(pitch)); w16(body + HEADING, u32(heading)); }
void stop(u32 body) { store_vector(body + SPEED, {0, 0, 0}); }
Vector middle_of(u32 body) { Vector v = load_vector(body); v.z = s32(plus(u32(v.z), u32(left(half(body + CENTRE), 10)))); return v; }
bool section_loaded(s32 section) { return byte(r32(Sections) + u32(section) * 10) > 0; }
void finish(u32 e) { set_bits(e, Finished); }
void hide(u32 e, bool hidden) { w16(e + LISTED, hidden ? r16(e + LISTED) & 0xffbf : r16(e + LISTED) | 0x40); }

struct Block { u32 a, n; explicit Block(u32 bytes) : n(bytes) { a = cpu->gpr[29] -= n; } ~Block() { cpu->gpr[29] += n; } Block(const Block&) = delete; operator u32() const { return a; } };     // on the game's stack
template <class... More> u32 call(u32 fn, u32 a, u32 b, u32 c, u32 d, More... more) {       // more than four arguments: the rest goes on the stack, where guest() will leave it
    const u32 rest[] = {u32(more)...}; Block room(0x40); u32 to = cpu->gpr[29] - 0x20 + 0x10; for (u32 v : rest) { w32(to, v); to += 4; } return guest(fn, a, b, c, d);
}
u32 stacked(int i) { return r32(cpu->gpr[29] + u32(i) * 4); }                                // an argument after the fourth

void sound(u32 id, u32 e) { call(play_on_entity, id, e, 255, 0x2000, 0x8000); }
void sound_from_near(u32 id, u32 e) { call(play_on_entity, id, e, 255, 0x1000, 0x4000); }
void menu_sound(u32 id) { call(play_at, id, 0, 255, 0x2000, 0x8000); }
void silence(u32 e, u32 fade, u32 id) { guest(stop_on_entity, e, fade, id); }
void say(u32 line) { guest(message_start, line); }
void show_weapon() { guest(hud_show_items, 0, 0x10); }
void relink(u32 e) { guest(entity_lists_relink, e); }
void start(u32 e, u32 again, u32 keep) { guest(set_animation_script, e, again, keep, 4); }
bool marker(u32 e, u32 which, u32 to, u32 kind = 8) { return guest(marker_position, e, which, to, kind) == which; }
u32 effect(u32 body, u32 model, u32 animation, u32 section) { return call(spawn_effect_model, r32(body), r32(body + 4), r32(body + 8), model, animation, section, 1); }
u32 effect_here(u32 body, u32 model, u32 animation) { return effect(body, model, animation, u32(half(body + SECTION))); }
void pickup_effect(u32 body) { effect(body, 0x1000024, 0x4008004, 0xffffffff); }
void tint(u32 body, u32 red, u32 green, u32 blue) { w8(body + TINT, red); w8(body + TINT + 1, green); w8(body + TINT + 2, blue); }
u32 linked(u32 placement, u32 n) { return guest(placement_get_entity, u32(half(placement + LINKS + n * 2))); }
bool allows(u32 placement, u32 who) { return bit(half(placement + C), who); }               // searching: which characters can do it

// ---- Missiles: aiming
s32 home_towards(Vector from, Vector to, u32 body, s32 rate) {      // sets how it turns, more the nearer it is; returns how far it is off
    const s32 x = difference(from.x, to.x) >> 10, y = difference(from.y, to.y) >> 10, z = difference(from.z, to.z) >> 10, far = root(s32(plus(u32(times(x, x)), u32(times(y, y)))));
    if (far < 250) rate = 1024; else if (far < 1000) rate = s32(plus(u32(rate), u32(times(difference(1024, rate), 1000 - far) / 1000)));
    const s32 error = turn_between(direction(x, y), half(body + HEADING));
    w16(body + TURN, u32(times(error, rate) >> 10)); w32(body + PITCH_SPEED, u32(times(turn_between(direction(far, z) - 0x400, half(body + PITCH)), rate) >> 10));
    return error;
}

bool is_special_target(u32 e) { return (r32(e + CLASS) & 0xffff0000) == 0xf020000; }        // a target although its flags say no

u32 find_target(u32 e, s32 nearest, s32 farthest, s32 angle) {      // farthest -1: any distance
    const u32 body = r32(e + BODY); u32 best = 0; s32 best_far = 500 << 10;
    for (u32 t = r32(Lists + Characters * 4); t; t = r32(t + NEXT + Characters * 8)) {
        if ((t == e || has(t + FLAGS2, NotATarget | CannotBeHurt)) && !is_special_target(t)) continue;
        const u32 other = r32(t + BODY);
        if (magnitude(turn_between(direction(difference(word(body), word(other)) >> 10, difference(word(body + 4), word(other + 4)) >> 10), half(body + HEADING))) >= angle) continue;
        if (const s32 far = distance(body, other); far < best_far && nearest < far && (far < farthest || farthest == -1)) { best = t; best_far = far; }
    }
    return best;
}
bool same_height(u32 a, u32 b) { return magnitude(difference(word(a + 8), word(b + 8))) < 500 << 10; }

void auto_aim(u32 e, u32 body) {                        // on the first step it turns to a monster ahead
    if (half(body + TOUCHED) == -1) { w16(body + DAMAGE, 0xffff); w16(body + COUNT, 0); }
    if (half(body + TOUCHED)) return;
    if (const u32 target = find_target(e, 1, 2000, 0x155)) {
        const u32 other = r32(target + BODY); if (magnitude(difference(word(body + 8), word(other + 8))) > 500 << 10) return;
        Vector to = load_vector(other); to.z = s32(plus(u32(to.z), u32(left(half(other + CENTRE) + s16(radius(body)) / 2, 10))));
        home_towards(load_vector(body), to, body, 1024);
        add_half(body + PITCH, word(body + PITCH_SPEED)); add_half(body + HEADING, half(body + TURN) / 2);
    }
    w32(body + ROLL_SPEED, 0); w32(body + PITCH_SPEED, 0); w16(body + TURN, 0);
}

void fly(u32 body, s32 speed) {                         // the speed, from heading and pitch
    const s32 heading = r16(body + HEADING), pitch = r16(body + PITCH), level = cosine(pitch);
    w32(body + SPEED, u32(times(times(sine(heading), -speed), level) * 4 >> 14)); w32(body + SPEED + 4, u32(times(times(cosine(heading), -speed), level) * 4 >> 14)); w32(body + SPEED + 8, u32(times(sine(pitch), speed)));
}

bool outside_level(u32 e, u32 body) {                   // the place where it will be
    const s32 section = s32(guest(section_at_point, u32(s32(plus(r32(body), r32(body + SPEED))) >> 10), u32(s32(plus(r32(body + 4), r32(body + SPEED + 4))) >> 10), u32(s32(plus(r32(body + 8), r32(body + SPEED + 8))) >> 10)));
    if (section_loaded(section)) return false;
    finish(e); return true;
}

void unseen_in_first_person(u32 e) { if (byte(r32(r32(Player) + CONTROL) + 0x69) == 1) set_bits(e + FLAGS2, UnseenByPlayer); }
bool has_hit(u32 body) { return half(body + DAMAGE) < 0 || r8(body + GROUND); }
bool last_step(u32 body) { const s32 left_ = half(body + COUNT); w16(body + COUNT, u32(left_ - 1)); return left_ == 1; }

void radius_from_speed(u32 body) { const s32 v = left(math::length(load_vector(body + SPEED)), 1); set_radius(body, v < 75 ? 75 : v); }

// Four sparks that fly back from where it goes
void sparks(u32 body, u32 red, u32 green, u32 blue, s32 speed, bool with_place) {
    for (int i = 0; i < 4; ++i) {
        if (with_place) for (int k = 0; k < 3; ++k) visual_chance(0x5000);                  // a place beside it, which is then not used
        const u32 p = guest(particle_spawn, 0x1c, body, 0xffffffff, 0); if (Europe && !p) continue;
        w8(p + 0x24, red); w8(p + 0x25, green); w8(p + 0x26, blue);
        const s32 heading = half(body + HEADING) + visual_chance(0x400) + 0x600;
        w32(p + 0x14, u32(times(sine(heading), -speed))); w32(p + 0x18, u32(times(cosine(heading), -speed))); w32(p + 0x1c, plus(r32(body + SPEED + 8), u32(visual_chance(0x5000) - 0x2800)));
    }
}

// ---- Missiles: each kind
void damage_monster(u32 e, u32 body) { w32(body + HIT_BY, r32(Player)); guest(character_take_damage, e, body, 100, 1); }
void show_hurt(u32 e) { w32(r32(e + SCRIPT) + WANTED, r32(r32(e + MIND) + HURT)); start(e, 0, 0); }
constexpr u32 Unhurt = 57;                              // a kind of monster that lightning does nothing to

void lightning_hits(Vector from, Vector to) {           // every monster near the line
    Block room(0x40); const u32 nearest = room, at_ = room + 0x10, a = room + 0x20, b = room + 0x30;
    store_vector(a, {from.x >> 10, from.y >> 10, from.z >> 10}); store_vector(b, {to.x >> 10, to.y >> 10, to.z >> 10});
    for (u32 t = r32(Lists + Characters * 4); t; t = r32(t + NEXT + Characters * 8)) {
        if ((has(t + FLAGS2, NotATarget) || r8(t + KIND) == Unhurt) && !is_special_target(t)) continue;
        const u32 body = r32(t + BODY), mind = r32(t + MIND), state = r32(t + SCRIPT);
        for (u32 i = 0; i < 12; i += 4) w32(at_ + i, u32(word(body + i) >> 10));
        if (s32(guest(nearest_on_segment, at_, a, b, nearest)) >> 10 > radius(body) * 4) continue;
        w32(state + WANTED, r32(mind + HURT)); start(t, 0, 0);
        if (!has(t + FLAGS2, NoDamage)) damage_monster(t, body);
    }
}

constexpr u32 BoltEndA = at(0x800964f8, 0x80096878), BoltEndB = at(0x80096508, 0x80096888);
void new_bolt(u32 e, u32 body, u32 spread, u32 end, bool silent) {  // strikes the floor somewhere below, wider each time
    add_to(spread, 0xcc);
    w32(end, plus(r32(body), u32(left(chance(word(spread)) - word(spread) / 2, 10)))); w32(end + 4, plus(r32(body + 4), u32(left(chance(word(spread)) - word(spread) / 2, 10)))); w32(end + 8, r32(body + FLOOR));
    const u32 which = u32(chance(4)) + 0x28; if (!silent) sound(which, e);
    lightning_hits(load_vector(body), load_vector(end));
}
void lightning_storm(u32 e, u32 body) {                 // flies out for 20 steps, hangs for 80 with two bolts of lightning, bursts
    const u32 skeleton = r32(body + SKELETON), scratch = r32(e + SCRATCH); add_half(skeleton + 0x18, 400);
    if (has(e, JustMade)) {
        w16(body + DAMAGE, 500); if (outside_level(e, body)) return;
        if (const u32 glow = guest(spawn_owned_like, body, 4, 0x1a, e)) tint(r32(glow + BODY), 0xff, 0x40, 0x40);
        unseen_in_first_person(e); guest(use_up_ammo, body); w16(body + COUNT, 100); clear_bits(e, Turns); guest(update_animation, e);
        w16(skeleton + 0x16, 0x400); w16(skeleton + 0x20, r16(skeleton + 0x20) | 1);
        const u32 a = call(trail_add, e, 0, 0x16, 10, 0), b = call(trail_add, e, 1, 0x16, 10, 0); w32(scratch + 4, b); w32(scratch + 8, 0xcc); w32(scratch, a);
        sound_from_near(0x1f, e);
    }
    const s32 steps = s16(half(body + COUNT) - 1); w16(body + COUNT, u32(steps)); const u32 a = r32(scratch), b = r32(scratch + 4), spread = scratch + 8;
    if (half(body + DAMAGE) >= 0) {
        if (steps > 80) { w32(body + SPEED, u32(sine(r16(body + HEADING)) * -16)); w32(body + SPEED + 4, u32(cosine(r16(body + HEADING)) * -16)); w32(body + SPEED + 8, 0x5000); return; }
        stop(body);
        if (half(body + COUNT) > 0) {
            add_half(skeleton + 0x18, 400); const u32 now = r32(Steps); set_bits(a + 0x2c, 0x80); set_bits(b + 0x2c, 0x80);
            if (now % 20 == 0 || half(body + COUNT) == 80) {
                if (half(body + COUNT) == 80) effect_here(body, 0x1000009, 0x40080d6);
                guest(find_floor, body); new_bolt(e, body, spread, BoltEndA, false);
            }
            if (r32(Steps) / 20 * 20 == r32(Steps) - 10 || half(body + COUNT) == 80) new_bolt(e, body, spread, BoltEndB, half(body + COUNT) == 80);
            if (a) call(bolt_from_object, e, body, a, r32(BoltEndA), r32(BoltEndA + 4), r32(BoltEndA + 8));
            if (b) call(bolt_from_object, e, body, b, r32(BoltEndB), r32(BoltEndB + 4), r32(BoltEndB + 8));
            return;
        }
    }
    effect_here(body, 0x1000009, 0x4008003); sound(0x20, e); finish(e); silence(e, 255, 0x1f);
    if (a) guest(trail_free, a);
    if (b) guest(trail_free, b);
}

enum BoomerangKind : u8 { Normal = 6, LongRange = 0x20, HighPower = 0x21 };
constexpr u32 QuietInFirstLevel = at(0x800a3dde, 0x800a4236);
void boomerang(u32 e, u32 body) {
    const u32 scratch = r32(e + SCRATCH); u32 skeleton = r32(body + SKELETON);              // scratch: steps it lives, steps before it may turn back
    add_half(skeleton + 0x18, -600); if (!byte(WeaponChanged)) show_weapon();
    if (has(e, JustMade)) {
        if (outside_level(e, body)) return;
        unseen_in_first_person(e); guest(use_up_ammo, body); guest(update_animation, e); skeleton = r32(body + SKELETON);     // it can get another one
        w16(skeleton + 0x16, 0x400); w16(skeleton + 0x20, r16(skeleton + 0x20) | 1); sound_from_near(0x1f, e);
        const u32 kind = r8(e + KIND);
        auto as = [&](u32 damage, u32 model, s32 steps, s32 out) {
            w16(body + DAMAGE, damage); clear_bits(e + FLAGS2, HitsMonsters); if (kind == HighPower) guest(spawn_owned_like, body, 4, 0x1b, e);
            w16(skeleton + 0x22, guest(model_index, r32(body + FILE_), model)); w32(scratch, u32(steps)); w32(scratch + 4, u32(out));
        };
        auto glow = [&](u32 red, u32 green, u32 blue) { if (const u32 g = guest(spawn_owned_like, body, 4, 0x1a, e)) tint(r32(g + BODY), red, green, blue); };
        if (kind == LongRange) { w8(body + MATERIAL, 3); set_bits(e, NoGroundEffect); glow(0, 0xff, 0xff); as(70, 0x2000163, 300, 40); }
        else if (kind == Normal) as(70, 0x2000129, 200, 20);
        else if (kind == HighPower) { glow(0xff, 0, 0xff); as(140, 0x2000164, 200, 20); }
        w16(body + COUNT, r32(scratch));
    }
    if (half(skeleton + 0x16) > 0x200) add_half(skeleton + 0x16, -25);
    if (r8(e + KIND) == Normal) guest(spawn_owned_like, body, 4, 7, e); else if (r8(e + KIND) == HighPower) sparks(body, 0xff, 0, 0xff, 8, true);
    if (has_hit(body)) {
        silence(e, 255, 0x1f); u32 burst = 0;
        switch (r8(e + KIND)) {
        case LongRange: burst = 0x4008009; break;
        case HighPower: burst = 0x400800a; break;
        case Normal: burst = 0x4008003; if (half(body + DAMAGE) == -2) sound(0x20, e); else if (level() != 2 || !byte(QuietInFirstLevel)) sound(0x25, e); break;
        }
        if (burst) effect_here(body, 0x1000009, burst);
        finish(e); silence(e, 255, 0x1f);
    }
    const u32 target = find_target(e, 1, -1, 0x100); const s32 steps = half(body + COUNT), lives = word(scratch), turns_back = difference(lives, word(scratch + 4));
    if (target && steps < lives - 5 && turns_back < steps) {
        const u32 other = r32(target + BODY); if (same_height(body, other)) home_towards(load_vector(body), middle_of(other), body, 100);
        add_half(body + HEADING, -10);
    } else if (steps < turns_back) {                    // back to the one who threw it
        const u32 thrower = r32(r32(e + OWNER) + BODY); add_half(body + HEADING, -10); home_towards(load_vector(body), middle_of(thrower), body, 0xc0);
        if (distance(thrower, body) < 0x100) { silence(e, 255, 0x1f); finish(e); }
    }
    fly(body, 16);
    if (last_step(body)) { silence(e, 255, 0x1f); finish(e); }
}

void follow_owner(u32 e, u32 body) { w16(body + COUNT, 100); store_vector(body, load_vector(r32(r32(e + OWNER) + BODY))); }

constexpr u32 PlayersFlare = 0x19;
void flare(u32 e, u32 body) {                           // of the flare gun: sticks to what it hits and burns on. Others burst
    if (has(e, JustMade)) {
        if (outside_level(e, body)) return;
        if (r8(e + KIND) == PlayersFlare) unseen_in_first_person(e);
        w16(body + DAMAGE, 70); w16(body + COUNT, 100); sound(0xaa, e); auto_aim(e, body); fly(body, 16);
    }
    if (half(body + COUNT) > 0 && level() != 5) {
        const s32 flicker = s32(math::random(math::visual) & 15), light = half(body + COUNT) * 8;
        guest(model_lights, e, math::blend_colours(1, 0x72ff, (light > 0x100 ? 0x100 : light) - flicker));
    }
    bool sticks = false;
    if (has_hit(body) || has(e, Off)) {
        if (r8(e + KIND) == PlayersFlare) {
            if (r8(body + GROUND)) w16(body + COUNT, 0);
            if (half(body + DAMAGE) == -2 && !has(e, Off)) {
                set_bits(e, Off); stop(body); w16(body + COUNT, 90); clear_bits(e + FLAGS2, Turns); w16(e + LISTED, r16(e + LISTED) & 0xfb77); relink(e); sound(0xaf, e);
            }
            const s32 steps = half(body + COUNT); stop(body); w16(body + COUNT, u32(steps - 1));
            if (steps < 1 || half(body + DAMAGE) == -1 || has(body + BODY_FLAGS, 0x40000)) { silence(e, 255, 0xaf); effect_here(body, 0x1000057, 0x4008003); sound(0xab, e); finish(e); return; }
            sticks = true;
        } else { effect_here(body, level() == 14 ? 0x1000045 : 0x1000057, 0x4008003); sound(0xab, e); silence(e, 255, 0xaf); finish(e); }
    }
    if (!sticks) { if (last_step(body)) { silence(e, 255, 0xaf); finish(e); } fly(body, 16); }
    if (r32(Steps) % 6 == 0) guest(particle_spawn, level() == 14 ? 0x23 : 0x19, body, 0xffffffff, 0);
    sparks(body, 0xff, 0x9b, 0x37, 4, false); show_weapon();
}

void enemy_flare(u32 e, u32 body) {
    if (has(e, JustMade)) { w16(body + DAMAGE, 70); w16(body + COUNT, 100); sound(0xaa, e); }
    if (half(body + DAMAGE) < 0) { silence(e, 255, 0xaf); effect_here(body, 0x1000045, 0x4008003); sound(0xab, e); finish(e); }
    if (last_step(body)) { silence(e, 255, 0xaf); finish(e); }
    fly(body, 16); if (r32(Steps) % 6 == 0) guest(particle_spawn, 0x23, body, 0xffffffff, 0);
    sparks(body, 0xff, 0x9b, 0x37, 4, false);
}

void grenade(u32 e, u32 body) {
    const u32 falls = r32(e + SCRATCH); add_half(body + ROLL, 600); radius_from_speed(body);
    if (has(e, JustMade)) {
        if (outside_level(e, body)) return;
        w16(body + DAMAGE, 140); w16(body + COUNT, 100); w16(body + CENTRE, 0); fly(body, 12); set_scale(body, 0x300);
        add_to(body + SPEED + 8, 0xa000); if (!has(Held, 8)) w32(body + SPEED + 8, u32(word(body + SPEED + 8) >> 2));       // only dropped when the button has been let go
        set_angles(body, s32(math::gameplay_random() & 0xfff), 0, 0);
        if (half(body + TOUCHED) == -1) { w16(body + DAMAGE, 0xffff); w16(body + COUNT, 0); }
        return;
    }
    if (!has(Pressed, 8) || half(body + COUNT) > 97) {  // the button again sets it off
        if (!r8(body + GROUND) && word(body + SPEED + 8) < 0) w32(falls, r32(body + SPEED + 8));
        s32 steps = half(body + COUNT); if (steps > 0) w16(body + COUNT, u32(--steps));
        if (steps > 0 && half(body + DAMAGE) >= 0) {
            if (r8(body + GROUND) && word(body + SPEED + 8) < 1) {
                if (guest(floor_flags, body, 0) & 0x700) w16(body + DAMAGE, 0xffff);
                if (word(falls) < -0x1fff) {
                    const s32 speed = times(word(falls), 0x3cc) >> 10; w32(falls, u32(speed)); w32(body + SPEED + 8, u32(difference(0, speed)));
                    call(play_at, math::random(math::visual) & 1 ? 0x7b : 0x7a, body, 255, 0x2000, 0x8000); w8(body + GROUND, 0);
                } else w16(body + DAMAGE, 0xffff);
            }
            show_weapon(); return;
        }
        if (half(body + DAMAGE) >= 0) {                 // time is up: up to 20 steps more until it is near the floor
            steps = half(body + COUNT); w16(body + COUNT, u32(steps - 1));
            if (steps > -21) { guest(find_floor, body); if (magnitude(difference(word(body + 8), word(body + FLOOR))) > 100 << 10) return; }
        }
    }
    sound(0x7c, e); guest(rumble, 0, 5, 150, 0); effect_here(body, 0x100001f, 0x4008055); finish(e);
}

void rock(u32 e, u32 body) {                            // one of a handful: COUNT says which, and where it goes
    if (has(e, JustMade)) {
        if (outside_level(e, body)) return;
        unseen_in_first_person(e); w16(body + DAMAGE, 40); add_half(body + COUNT, -1); if (half(body + TOUCHED) == -1) { w16(body + DAMAGE, 0xffff); w16(body + COUNT, 0); }
        add_half(body + HEADING, half(body + COUNT) * 0x38); fly(body, 0x1c);
        const s32 up = chance(0x2800); add_to(body + SPEED + 8, 0x1400 + times(up, s16(magnitude(half(body + COUNT)))));
        set_angles(body, s32(math::gameplay_random() & 0xfff), half(body + COUNT), 0); add_to(body + SPEED + 8, 0x7800); add_half(body + COUNT, 60);
        for (u32 i = 0; i < 6; i += 2) w16(body + SCALE + i, u32(chance(0x100) + 0x300));
    }
    if (last_step(body) || has_hit(body)) { if (!half(body + PITCH)) sound(0xdd, e); effect_here(body, 0x100001b, 0x400802a); finish(e); }
    else show_weapon();
}

constexpr u32 LeavesTrail = 0x10;                       // the kind of staff shot that does
void trail_behind(u32 body) { if (r32(Steps) % 3 == 0) guest(particle_spawn, 0x1a, body, 0xffffffff, 0); add_half(body + ROLL, 400); }
void staff_shot_bursts(u32 e, u32 body, u32 burst) { effect_here(body, 0x100001e, burst); finish(e); silence(e, 0x10, 0x47); sound(0x48, e); }

void bolt_staff(u32 e, u32 body) {
    if (has(e, JustMade)) {
        if (outside_level(e, body)) return;
        unseen_in_first_person(e); guest(use_up_ammo, body); w8(body + MATERIAL, 11); w8(body + MATERIAL + 1, 11); sound(0x47, e);
        w16(body + DAMAGE, 70); w16(body + COUNT, 30); auto_aim(e, body); w16(body + OPACITY, 0x40); fly(body, 16);
    }
    if (has_hit(body)) { staff_shot_bursts(e, body, 0x4008003); return; }
    if (last_step(body)) { finish(e); silence(e, 255, 0x47); }
    if (r8(e + KIND) == LeavesTrail) trail_behind(body);
    show_weapon();
}

void ring_of_light(u32 e, u32 body, u32 red, u32 green, u32 blue) {
    const u32 p = guest(particle_at_body, 0x26, body, e); if (Europe && !p) return;
    w8(p + 0x25, green); w8(p + 0x26, blue); w8(p + 0x24, red);
}
void guided_staff(u32 e, u32 body, bool power) {        // the Homing Staff and the Power Staff
    if (has(e, JustMade)) {
        if (outside_level(e, body)) return;
        unseen_in_first_person(e); guest(use_up_ammo, body);
        if (power) { sound(0x47, e); ring_of_light(e, body, 0xff, 0x80, 0xff); w8(body + MATERIAL, 20); w8(body + MATERIAL + 1, 20); }
        else { ring_of_light(e, body, 0x80, 0x80, 0xff); w8(body + MATERIAL, 19); w8(body + MATERIAL + 1, 19); sound(0x47, e); w16(body + DAMAGE, 70); }
        w16(body + COUNT, 100); auto_aim(e, body); w16(body + OPACITY, 0x40); fly(body, 16); if (power) w16(body + DAMAGE, 140);
    }
    if (half(body + COUNT) < 95) if (const u32 target = find_target(e, 1, -1, 0x400)) if (const u32 other = r32(target + BODY); same_height(body, other)) home_towards(load_vector(body), middle_of(other), body, power ? 200 : 100);
    fly(body, 16);
    if (has_hit(body)) { staff_shot_bursts(e, body, power ? 0x4008139 : 0x4008138); return; }
    if (last_step(body)) { silence(e, 255, 0x47); finish(e); }
    trail_behind(body); show_weapon();
}

void bolt_between(u32 trail, s32 x, s32 y, s32 z, s32 to_x, s32 to_y, s32 to_z, u32 width) { call(build_bolt, trail, u32(x), u32(y), u32(z), to_x, to_y, to_z, width); }
void firestorm_staff(u32 e, u32 body) {                 // two bolts of lightning to the nearest monster while it flies
    const u32 scratch = r32(e + SCRATCH);
    if (has(e, JustMade)) {
        unseen_in_first_person(e); ring_of_light(e, body, 0xff, 0x80, 0xff); guest(use_up_ammo, body);
        if (half(body + SECTION) == -1) w16(body + SECTION, guest(section_at_position, body, 8));
        if (!section_loaded(half(body + SECTION))) { finish(e); return; }
        const u32 a = call(trail_add, e, 0, 0x16, 5, 1), b = call(trail_add, e, 1, 0x16, 5, 1); w32(scratch, a); w32(scratch + 4, b);
        sound(0x47, e); w16(body + DAMAGE, 70); w16(body + COUNT, 30); set_bits(a + 0x2c, 0x80); set_bits(b + 0x2c, 0x80); auto_aim(e, body); w16(body + OPACITY, 0x40);
    }
    const u32 a = r32(scratch), b = r32(scratch + 4);
    auto free_bolts = [&] { if (a) guest(trail_free, a); if (b) guest(trail_free, b); };
    if (const u32 target = find_target(e, 1, 1000, 0x155)) {
        const u32 other = r32(target + BODY); const s32 x = word(body) >> 10, y = word(body + 4) >> 10; const Vector to = middle_of(other);
        auto bolt = [&](u32 trail, s32 side) { if (trail) { w16(trail + 0x32, 0x7f); bolt_between(trail, x, y, (word(body + 8) >> 10) + side * radius(body), to.x >> 10, to.y >> 10, to.z >> 10, 5); } };
        bolt(a, -1); bolt(b, 1); show_hurt(target);
        if ((!has(target + FLAGS2, NotATarget) && r8(target + KIND) != Unhurt && !has(target + FLAGS2, NoDamage)) || is_special_target(target)) damage_monster(target, other);
    } else { if (a) call(bolt_random_end, e, body, a, 5, 400); if (b) call(bolt_random_end, e, body, b, 5, 400); }
    if (has_hit(body)) { effect_here(body, 0x100001e, 0x4008137); finish(e); free_bolts(); silence(e, 0x10, 0x47); sound(0x48, e); return; }
    if (last_step(body)) { free_bolts(); silence(e, 255, 0x47); finish(e); }
    fly(body, 16); if (r8(e + KIND) == LeavesTrail) trail_behind(body);
    show_weapon(); sparks(body, 0xff, 0x9b, 0x37, 8, true);
}

// ---- The radio: a stand in the level, and the large radio with its dial that it opens
constexpr u32 RadioOpen = at(0x800958e3, 0x80095c53), RadioEntity = at(0x800958e4, 0x80095c54);     // open: counts up to 16 while it settles
constexpr u32 Closing = at(0x800949cc, 0x80094d3c), DialTo = at(0x800949d0, 0x80094d40), DialFrom = at(0x800949d4, 0x80094d44), NeedleTo = at(0x800949d8, 0x80094d48), Needle = at(0x800949dc, 0x80094d4c),
              NeedleShakes = at(0x800949e0, 0x80094d50), Portraits = at(0x800949e4, 0x80094d54), DialOrder = at(0x800949fc, 0x80094d6c), DialPlaces = at(0x80094a04, 0x80094d74), StickReleased = at(0x80094a0a, 0x80094d7a),
              RemarkSteps = at(0x80094a0c, 0x80094d7c), Greetings = at(0x80094ab0, 0x80094e20), NextRemark = at(0x80094ac8, 0x80094e38), Remarks = at(0x80094acc, 0x80094e3c);
constexpr s32 SavePlace = 5;                            // the sixth place on the dial saves the game
constexpr u32 LampOn = 0x1a, LampOff = 0x22, NeedleLit = 0x23, NeedleDark = 0x24;                    // textures
enum RadioSound : u32 { Hum = 0x1a4, DialClick = 0x1a5, Static = 0x1a6, Accepted = 0x1a7, Refused = 0x1a8 };
constexpr u32 REFUSED = A, LOST = B;                    // of the stand's placement: bits of the characters that answer no, and of those that give no signal: only shown, choosing one still works

void radio_stand(u32 e, u32 body) {
    const u32 state = r32(e + SCRIPT); if (has(e, JustMade)) w16(body + TOUCHED, 0);
    if (!has(e, Drawn)) return;
    if (distance(player_body(), body) < radius(body)) {
        clear_bits(e, Drawn); w8(Checkpoint, r8(r32(e + PLACEMENT) + C)); guest(sound_pause_all, 1);
        w32(RadioEntity, guest(spawn_owned_like, body, 4, 8, e)); w8(RadioOpen, 1);
        for (u32 t = r32(Lists + Movable * 4); t; t = r32(t + NEXT + Movable * 8)) if (r8(t + SIDE) == 4 && r32(t + OWNER)) finish(t);       // no missile goes on meanwhile
    }
    w32(state + WANTED, half(r32(e + PLACEMENT) + C) == byte(Checkpoint) ? 0x40080dd : 0x40080dc); guest(start_queued_animation, e);
}

void close_radio(u32 e, u32 stand) {                               // in two steps: the first gives the stand back, the second the player
    guest(sound_pause_all, 0); silence(e, 0x10, Hum); guest(stream_command, 4, 0, 255, 32);
    set_bits(stand, Drawn); w32(Pressed, 0);
    if (!byte(Closing)) { w8(Closing, 1); return; }
    w32(RadioEntity, 0); w8(RadioOpen, 0); finish(e); guest(entity_update, r32(Player)); guest(place_player_at_checkpoint, e);
    guest(camera_copy_state, r32(CameraSettings) + 0x1c, CameraKept); call(camera_set_mode, 0, CameraKept, r32(Player), 0, 10, 52); w8(Closing, 0);
}

s32 dial_angle(s32 place) { return place * 0xfff / 6 + 0x1b0; }
u32 on_dial(u32 body) { return r8(DialOrder + u32(half(body + DAMAGE))); }                  // DAMAGE holds the place on the dial
void put_texture(u32 e, u32 from, u32 to) { call(swap_texture, e, 0xffffffff, from, to, 0); }

void remark_later() { w16(RemarkSteps, u32(chance(72) + 150)); }

void radio(u32 e, u32 body) {
    const u32 stand = r32(e + OWNER); if (byte(Closing)) { close_radio(e, stand); return; }
    const u32 player = r32(Player), placement = r32(stand + PLACEMENT), hero_body = r32(player + BODY), place = body + DAMAGE;
    w32(r32(player + SCRIPT) + WANTED, 0x4000002); start(player, 1, 0);
    const u32 parts = r32(body + SKELETON) + 8;         // angles of its parts: +0x2e and +0x6e the dial, +0x4e the needle
    if (level() != 2) { w16(placement + REFUSED, r16(placement + REFUSED) & 0x77); w16(placement + LOST, r16(placement + LOST) & 0x20); }
    if (has(e, JustMade)) {
        w8(StickReleased, 0); guest(camera_copy_state, CameraKept, r32(CameraSettings) + 0x1c);
        const u32 heading = r16(r32(stand + BODY) + HEADING); w16(place, u32(-100)); w16(body + TOUCHED, 1); w16(body + COUNT, 0); set_scale(body, 0xc2); w16(body + HEADING, heading);
        guest(update_animation, e); sound(Hum, e);
        Block room(0x20); const u32 eye = room, look = room + 0x10; Vector v = load_vector(body); v.z = s32(plus(u32(v.z), 0xf800)); store_vector(look, v);
        v.x = difference(v.x, times(sine(r16(body + HEADING)), 0x9998) >> 10); v.y = difference(v.y, times(cosine(r16(body + HEADING)), 0x9998) >> 10); store_vector(eye, v);
        call(camera_set_mode, 3, eye, e, look, 5, 50); return;
    }
    w16(body + 0xb2, 0); w16(body + 0xb0, 0);
    if (half(place) == -100) {                          // the dial starts at the character of now
        const s32 now = byte(DialPlaces + character()), angle = dial_angle(now);
        w32(DialTo, u32(angle)); w16(place, u32(now)); w32(DialFrom, u32(angle)); w16(parts + 0x2e, u32(angle)); w16(parts + 0x6e, u32(angle));
    }
    guest(delete_owned_entities, r32(Player));
    w16(hero_body + OPACITY, r16(hero_body + OPACITY) < 17 ? 0 : r16(hero_body + OPACITY) - 16u);     // the player fades out

    const s32 off = difference(word(NeedleTo), word(Needle));
    if (magnitude(off) < 101) w32(Needle, r32(NeedleTo)); else add_to(Needle, off < 100 ? -100 : 100);
    add_to(NeedleShakes, 100); w16(parts + 0x4e, u32(half(Needle) + (cosine(s32(r32(NeedleShakes))) >> (word(NeedleTo) == -0x201 ? 7 : 5))));

    if (half(body + COUNT) > 0) {                       // the dial turns: ten steps
        add_half(body + COUNT, -1); const s32 turn = turn_between(word(DialTo), word(DialFrom)) / 10; add_half(parts + 0x2e, turn); add_half(parts + 0x6e, turn);
        put_texture(e, LampOff, LampOn); put_texture(e, LampOn, LampOff); return;
    }
    u32 lamp = LampOff, portrait = LampOn, needle = NeedleLit;
    if (const u32 who = on_dial(body); bit(half(placement + LOST), who)) w32(NeedleTo, u32(-0x201));
    else {
        if (bit(half(placement + REFUSED), who)) { lamp = LampOn; w32(NeedleTo, u32(-0x200)); } else { needle = NeedleDark; w32(NeedleTo, 0x200); }
        portrait = r16(Portraits + u32(half(place)) * 4);
    }
    put_texture(e, LampOff, portrait); put_texture(e, LampOn, lamp); put_texture(e, NeedleLit, needle);
    if (needle == NeedleLit) { if (!(guest(is_playing, e, Static) & 0xff)) { guest(set_volume, e, 0x80, Hum); sound(Static, e); } }
    else { guest(set_volume, e, 0xff, Hum); silence(e, 0x40, Static); }
    if (byte(RadioOpen) < 16) { add_byte(RadioOpen, 1); return; }

    bool moved = false;                                 // one place at a time: the stick must come back to the middle first
    if (s16(magnitude(half(StickAcross))) < 0x30) w8(StickReleased, 1);
    if (byte(StickReleased)) {
        if (has(Pressed, 0x800000) || half(StickAcross) > 0x30) { add_half(place, 1); moved = true; if (half(place) > SavePlace) w16(place, 0); }
        if (has(Pressed, 0x400000) || half(StickAcross) < -0x30) { add_half(place, -1); moved = true; if (half(place) < 0) w16(place, u32(SavePlace)); }
    }
    // The Europe version can refuse to save as well: bit 3, but above it is always taken away where saving is possible
    auto can_save = [&] { return level() != 2 && (!Europe || !(r16(placement + REFUSED) & 8)); };
    if (moved) {
        w8(StickReleased, 0); w16(body + COUNT, 10); w32(DialFrom, u32(half(parts + 0x2e))); w32(DialTo, u32(dial_angle(half(place)))); menu_sound(DialClick);
        if (half(place) == SavePlace) { if (can_save()) { say(0x9000235); remark_later(); } }
        else if (const u32 who = on_dial(body); character() != who && !bit(s16(r16(placement + REFUSED) | r16(placement + LOST)), who)) {        // the character answers: anything, or something for who is playing
            u32 line = math::gameplay_random() & 1; if (math::gameplay_random() & 1) line = character() + 2;
            say(r32(r32(Greetings + on_dial(body) * 4) + line * 4));
        }
    }
    if (half(place) == SavePlace && can_save()) {       // left there, it goes on to talk
        add_half(RemarkSteps, -1);
        if (half(RemarkSteps) < 0) { const u32 wait = u32(chance(72) + 150), line = r32(Remarks + r32(NextRemark) * 4); w16(RemarkSteps, wait); say(line); add_to(NextRemark, 1); if (word(NextRemark) > 7) w32(NextRemark, 0); }
    }
    if (!has(Pressed, 0x9000)) return;                  // 0x1000: choose. 0x8000: leave
    w16(body + TOUCHED, 0);
    if (has(Pressed, 0x1000)) {
        auto refuse = [&] { sound(Refused, e); say(0x90001be); };
        if (half(place) == SavePlace) { if (can_save()) guest(save_prompt_open); else refuse(); return; }
        const u32 who = on_dial(body); const bool other = character() != who; if (other && bit(half(placement + REFUSED), who)) { refuse(); return; }
        menu_sound(Accepted);
        if (other) { guest(update_sound); w8(r32(Player) + KIND, on_dial(body)); guest(hero_rebuild, r32(Player), 1); }
    }
    say(0x9000121); if (has(Pressed, 0x8000)) menu_sound(Accepted);
    close_radio(e, stand);
}

// ---- Things to pick up
// What can be carried, 28 bytes each: +0 file, +4 model, +0xe how it moves, +0x11 the most of it, +0x12 0x38d: does not go into the backpack, +0x14 what is said, +0x18 sound
constexpr u32 Items = at(0x8008757c, 0x800878ec), ShownItemFile = at(0x800965dc, 0x8009695c), ShownItemModel = at(0x800965fc, 0x8009697c), Lives = at(0x80096760, 0x80096ae0), Pieces = at(0x8009676a, 0x80096aea),
              AllPieces = at(0x8009593c, 0x80095cac), SpecialsFound = at(0x8009676c, 0x80096aec);
enum ItemMoves : u32 { ItemSpins = 0x80, ItemBobs = 0x100, ItemSways = 0x200, ItemSparkles = 0x400 };
enum ItemKind : s32 { Letter = 0, SmallPiece = 0x18, SpecialA = 0x3a, SpecialB = 0x3b };
u32 item(u32 body) { return Items + u32(half(body + DAMAGE)) * 28; }
constexpr s32 Bottom = -6800000;                        // where things that fall for ever stop

void pickup(u32 e, u32 body) {
    const u32 placement = r32(e + PLACEMENT), kind = body + DAMAGE, sway = body + SPEED, count = body + SPEED + 4, height = body + SPEED + 8;       // it has no speed: these hold where it was put
    if (has(e, JustMade)) {
        w32(count, 100); w8(body + STEP, 0); w32(sway, u32(half(body + HEADING))); w32(height, r32(body + 8)); if (placement) w16(kind, r16(placement + A));
        const s32 k = half(kind); if ((k == 0x2b && r32(HasItem2B)) || (k == 0x2c && r32(HasItem2C)) || (k == 0x2e && r32(HasItem2E))) w16(kind, 12);        // had already: something else instead
        if ((half(kind) == SpecialA && bit(word(TakenA), u32(level()))) || (half(kind) == SpecialB && bit(word(TakenB), u32(level())))) {
            if (const s32 l = level(); l == 13 || l == 8 || l == 14 || l == 2) { finish(e); return; }
            w16(kind, 25);
        }
        add_to(body + 8, 0xc800); w32(body + FILE_, guest(find_file, r32(item(body)))); w16(body + MODEL, guest(model_index, r32(body + FILE_), r32(item(body) + 4)));
        if (level() == 13 || level() == 8) { set_scale(body, 0x800); set_radius(body, radius(body) * 2); }
    }
    if (placement && has(placement + STATE, Stopped)) { if (r16(body + OPACITY) < 20) finish(e); add_half(body + OPACITY, -16); return; }
    if (!(r16(e + LISTED) & 0x10)) {                    // taken: shrinks and rises
        const s32 steps = half(body + COUNT); w16(body + COUNT, u32(steps - 1)); if (steps < 1) finish(e);
        add_half(body + SCALE + 2, -24); add_half(body + SCALE + 4, -16); add_half(body + SCALE, -24); add_half(body + HEADING, 0x80); add_to(body + 8, 0x1800); return;
    }
    if (level() == 14) { if (word(body + 8) <= Bottom) { w32(body + 8, u32(Bottom)); clear_bits(e, 0x2000004); } }
    else {
        const u32 moves = r16(item(body) + 0xe); if (moves & ItemSpins) add_half(body + HEADING, 32);
        if (moves & ItemSways) { w16(body + HEADING, u32(half(sway) + (cosine(s32((r32(count) & 127) * 32)) >> 2))); add_to(count, 1); }
        if (moves & ItemBobs) w32(body + 8, plus(r32(height), u32(cosine(s32((r32(Beat) & 63) * 64)) * 2 + 0xc800)));
    }
    if ((r16(item(body) + 0xe) & ItemSparkles) && section_loaded(half(body + SECTION))) {
        const u32 every = u32(chance(20) + 60); if ((r32(Steps) + u32(s32(placement) >> 7)) % every == 0) {
            const s32 reach = radius(body) / 4; Block spot(0x10);
            for (u32 i = 0; i < 12; i += 4) { const s32 away = left(chance(reach) + reach, 10), from = word(body + i); w32(spot + i, plus(u32(from), u32(math::gameplay_random() & 1 ? away : -away))); }
            const u32 p = guest(particle_spawn, 8, spot, u32(half(body + SECTION)), 0); if (!Europe || p) w32(p + 0x30, u32(half(kind)));
        }
    }
    const s32 carried = s32(guest(backpack_count, u32(half(kind)))); w16(body + OPACITY, byte(item(body) + 0x11) <= carried ? 0x30 : 0xff);         // nearly invisible when no more can be carried
    if (half(body + TOUCHED) != 1 && half(body + COUNT) >= 0) { w8(body + STEP, 0); return; }
    if (half(item(body) + 0x12) != 0x38d && !(guest(backpack_add, u32(half(kind)), 1) & 0xff)) {
        if (byte(body + STEP) != 2 && !byte(Busy)) say(0x90001bf);                          // the backpack is full. Said once
        w8(body + STEP, 2); w16(body + TOUCHED, 0); return;
    }
    pickup_effect(body); sound(u32(half(item(body) + 0x18)), e); w16(e + LISTED, r16(e + LISTED) & 0xffef); relink(e);
    w16(body + TOUCHED, 0); w16(body + COUNT, level() == 13 || level() == 8 ? 2 : 20);
    switch (half(kind)) {
    case SmallPiece: add_half(Pieces, 1); if (half(Pieces) % 15 == 0 || half(Pieces) == word(AllPieces)) add_half(Lives, 1); break;          // an extra life for every 15, and for all of them
    case SpecialB: add_half(Lives, 1); guest(backpack_remove, SpecialB, 1, 1); set_bits(TakenB, 1u << (level() & 31)); break;
    case SpecialA: add_half(SpecialsFound, 1); set_bits(TakenA, 1u << (level() & 31)); break;
    case Letter: say(u32(half(placement + B))); break;
    default: { const u32 line = r32(item(body) + 0x14); say(line == 0x9000082 ? 0x90001b7 : line == 0x9000083 ? 0x900001c : line); w32(ShownItemFile, r32(item(body))); w32(ShownItemModel, r32(item(body) + 4)); }
    }
}

void health_pickup(u32 e, u32 body) {
    if (has(e, JustMade)) { set_scale(body, 0xc00); add_to(body + 8, 200 << 10); set_radius(body, 100); }
    const bool well = half(Health) > 99; w16(body + OPACITY, !well ? 0xff : level() == 4 ? 0x2c : 0xc4); add_half(body + HEADING, 90);
    if (half(body + TOUCHED) != 1 || u32(r16(Health) - 1u) >= 99) return;
    add_half(Health, 5); if (half(Health) > 100) w16(Health, 100);
    finish(e); if (level() == 4) sound(0x2e1, r32(Player)); else { pickup_effect(body); sound(0x1ba, e); }
}

constexpr u32 MovieModels = at(0x800950ac, 0x8009541c), NewMoviePiece = at(0x8009510c, 0x8009547c);
void movie_piece(u32 e, u32 body) {
    const u32 placement = r32(e + PLACEMENT); auto taken = [] { return MoviePieces + u32(level()); };
    if (has(e, JustMade)) {
        if (const s32 larger = level() == 4 || level() == 13 ? 3 : level() == 8 ? 2 : 0) { set_radius(body, radius(body) * larger); set_scale(body, half(body + SCALE + 4) * larger); w16(body + CENTRE, u32(half(body + CENTRE) * larger)); }
        w16(body + MODEL, guest(model_index, r32(body + FILE_), r32(MovieModels + u32(half(placement + A)) * 4))); if (bit(r8(taken()), r16(placement + A))) finish(e);
    }
    add_half(body + HEADING, 90); if (half(placement + B) && word(body + 8) <= Bottom) { w32(body + 8, u32(Bottom)); clear_bits(e, 0x2000004); }
    if (half(body + TOUCHED) != 1) return;
    finish(e); pickup_effect(body); sound(0x1b9, e); w8(taken(), r8(taken()) | 1u << (r16(placement + A) & 31)); w32(NewMoviePiece, 1); w32(NewMoviePiece + 4, u32(half(placement + A)));
}

constexpr u32 RestartPlace = at(0x80096678, 0x800969f8), RestartAngles = at(0x80096684, 0x80096a04), RestartAt = at(0x80095930, 0x80095ca0), RestartRoute = at(0x800a24f0, 0x800a28f0);
void checkpoint(u32 e, u32 body) {
    add_half(body + ROLL, 0x40); const u32 placement = r32(e + PLACEMENT);
    if (math::distance(load_vector(body), load_vector(player_body())) >= 300) return;
    finish(e); if (has(e, JustMade)) return;
    store_vector(RestartPlace, load_vector(body)); w16(RestartAngles, 0); w16(RestartAngles + 2, r16(body + PITCH)); w16(RestartAngles + 4, r16(placement + PLACED_HEADING)); w32(RestartAt, u32(half(placement + B)));
    say(0x9000121); call(play_on_entity, 0x2d6, e, 255, 200 << 10, 200 << 10);
    if (level() == 8) { move(RestartRoute, r32(r32(Player) + ROUTE), 100); w32(RestartPlace + 8, r32(player_body() + 8)); }          // there the player follows a path
}

// ---- Searching, repairing, using things
constexpr u32 SearchLines = at(0x80094d50, 0x800950c0);
u32 use_item_trigger(u32 e, u32 what, u32 amount) {     // a trigger near enough that wants this. amount -1000: only look; -999: whatever it takes; else enough of it, and it is told how much was needed
    const u32 body = r32(e + BODY);
    for (u32 t = r32(Lists + Triggers * 4); t; t = r32(t + NEXT + Triggers * 8)) {
        if ((r32(t + CLASS) & 0xffff0000) != 0x50000) continue;
        const u32 placement = r32(t + PLACEMENT); if (half(placement + A) != 22 || half(placement + C) != s32(what) || distance(body, r32(t + MARK)) >= tenths(placement + B)) continue;
        const s32 have = word(amount); if (have == -1000) return t;
        if (half(placement + D) > have && have != -999) continue;
        if (have != -999) w32(amount, u32(half(placement + D)));
        finish(t); return t;
    }
    return 0;
}

u32 linked_action(u32 e) {                              // something linked to it that this character can work
    const u32 placement = r32(e + PLACEMENT);
    for (u32 i = 0; i < 4; ++i) if (const u32 t = linked(placement, i); t && (r32(t + CLASS) & 0xffff0000) == 0x5050000 && bit(half(r32(t + PLACEMENT) + A), character())) return t;
    return 0;
}

void reset_search(u32 body, u32 placement) { w16(body + DAMAGE, allows(placement, character()) ? r16(placement + B) : 33); }        // DAMAGE: steps of searching left

void reset_all_searches() {
    for (const u32 list : {u32(Near), u32(Others)}) for (u32 t = r32(Lists + list * 4); t; t = r32(t + NEXT + list * 8))
        if (r8(t + SIDE) == 4 && (r8(t + KIND) == 14 || r8(t + KIND) == 64) && r32(t + PLACEMENT)) reset_search(r32(t + BODY), r32(t + PLACEMENT));
}

void say_found(u32 line) { say(line); w32(Speaking, 1); }

void search(u32 e, u32 body) {
    const u32 player = r32(Player), placement = r32(e + PLACEMENT), state = r32(player + SCRIPT), hero_body = r32(player + BODY), at_spot = r32(player + CONTROL) + 0x9c, rest = body + COUNT, steps = body + DAMAGE, next_sound = body + TOUCHED;
    const u32 dig = 0x400005f;                          // the Mole's own animation
    if (!allows(placement, character()) && (r16(placement + C) & 0x40)) return;
    if (half(at_spot) != -1 && half(at_spot) != half(placement + NUMBER)) return;           // busy at another one
    const Vector place = {left(word(placement), 10), left(word(placement + 8), 10), left(word(placement + 4), 10)};
    const bool near = math::distance(load_vector(hero_body), place) < tenths(placement + A);
    if (!near) w16(at_spot, 0xffff); else if (half(at_spot) == -1) { w16(at_spot, r16(placement + NUMBER)); guest(particle_spawn, 0x24, body, 0xffffffff, 0); }
    if (!(guest(script_is_class, r32(state + NOW), 3) & 0xff) || half(rest) || byte(Busy)) { add_half(rest, -1); if (half(rest) < 0) w16(rest, 0); w16(next_sound, u32(half(steps) - 10)); return; }
    if (!near) return;
    if (const u32 now = r32(Player); r8(now + KIND) == Mole && r32(state + NOW) != dig && bit(half(placement + F), Mole)) {
        w32(state + WANTED, dig); start(now, 0, 1); if (character() == Mole) guest(spawn_like, hero_body, 4, 23);
    }
    add_half(steps, -1);
    if (half(steps) == half(next_sound)) if (const u32 id = r32(Voices + character() * 24 + 12); id != 0xffffffff) sound(id, r32(Player));
    if (half(steps) > 0) {
        const s32 all = allows(placement, r8(player + KIND)) ? half(placement + B) : 33, done = quotient(difference(all, half(steps)) * 30, all);
        if (const u32 meter = guest(find_texture, guest(find_file, 0x100001a), 0x5000046)) { w8(meter + 0x12, 0xff); w8(meter + 0x13, u32(0x40 - done)); }
        w8(HandMeter, 1); return;
    }
    w16(at_spot, 0xffff); reset_search(body, placement); w16(rest, 10);
    if (!allows(placement, r8(player + KIND)) && !guest(speech_has_clip, u32(half(placement + D)))) {       // the wrong character: complains, or says who could
        const u32 lines = SearchLines + r8(player + KIND) * 4u;
        if (!chance(2)) { const u32 which = u32(chance(3)); say_found(r32(r32(lines) + which * 4)); }
        else for (u32 who = 0; who < 6; ++who) if (allows(placement, who)) say_found(r32(r32(lines) + who * 4 + 12));
        return;
    }
    guest(entity_fire_links, e); w8(placement + USED, 1); if (half(placement + D)) say_found(u32(half(placement + D)));
    if (const u32 action = linked_action(e)) {
        const u32 control = r32(r32(Player) + CONTROL); w32(control + 0x7c, action); w8(control + 0xaa, r8(r32(action + PLACEMENT) + B));
        w32(state + WANTED, 0x4000035); guest(request_animation, r32(Player), 1);
    }
}

// The original writes a message and hangs when the level gives these no placement. The game's own levels never do that; here the step just ends.
void search_spot(u32 e, u32 body) {
    const u32 placement = r32(e + PLACEMENT); if (!placement) return;
    if (has(e, JustMade)) reset_search(body, placement);
    if (!r8(placement + USED) || half(placement + E) == 1) search(e, body);
}

void message_spot(u32 e, u32 body) {                    // says something when the player comes near, then can be searched
    const u32 player = r32(Player), placement = r32(e + PLACEMENT), hero_body = r32(player + BODY); if (!placement) return;
    if (has(e, JustMade)) { set_angles(body, 0, 0, 0); reset_search(body, placement); }
    clear_bits(e, Drawn);
    if (const s32 far = distance(hero_body, body); !r8(placement + USED) && far < tenths(placement + E)) {
        if (!allows(placement, r8(player + KIND))) return;
        const s32 line = half(placement + F);
        if (half(placement + LINKS) != -1) if (const u32 other = linked(placement, 0); other && line) w32(r32(other + SCRIPT) + WANTED, 0x4000004);
        if (line) { w8(placement + USED, 1); say_found(u32(line)); }
    }
    if (half(placement + LINKS) != -1) if (const u32 other = linked(placement, 0); other && r32(r32(other + SCRIPT) + NOW) != 0x4000003) return;
    search(e, body);
}

// ---- Lights, doors, textures
// How a light looks now: +2 its size, 256 = normal; +0xc its angle
void pulse_light(u32 light) { w16(light + 2, u32(cosine(s32((r32(Pictures) & 31) * 128)) / 16 + 0x100)); }
void spin_light(u32 light) { w16(light + 2, 0x200); w16(light + 0xc, r32(Pictures) << 3); }

u32 light_effect(u32 at_, u32 size, u32 mesh = mesh_light) { return guest(nearest_colour_effect, at_, size, mesh); }

void light_trigger(u32 at_, u32 placement, u32 e) {
    if (!has(placement + STATE, On) && !half(placement + B)) { light_effect(at_, 0); return; }
    w8(placement + USED, 1);
    switch (r16(placement + A)) {
    case 0: light_effect(at_, light_pulse); break;
    case 1: light_effect(at_, light_flicker); break;
    case 2: if (const u32 mesh = light_effect(at_, light_spin, mesh_ripple)) { w32(mesh + 4, 0xf00008); w32(mesh + 8, 0x40400); w32(mesh + 12, 0); } break;
    case 3: light_effect(at_, has(placement + STATE, On) ? light_off : light_flicker); return;                // this one stays and can be switched again
    case 4: light_effect(at_, light_on); break;
    default: return;
    }
    finish(e);
}

void clear_own_update(u32 e) { if (has(e, JustMade)) clear_bits(e, OwnUpdate); }
void door_surface(u32 e, u32 body) {
    if (has(e, JustMade) && has(e, NeedsDoor)) { const u32 placement = r32(e + PLACEMENT); w16(body + COUNT, 20); guest(find_door_portals, body, placement); guest(set_portals_open, placement, 0); }
    clear_own_update(e);
}
void set_material(u32 e, u32 body) { if (has(e, JustMade)) { w8(body + MATERIAL, 12); w8(body + MATERIAL + 1, 12); clear_bits(e, OwnUpdate); } }

void moving_texture(u32 e, u32 body) {                  // steps through a flip-book and scrolls: one way while off, another while on, for F steps or for ever (-1)
    const u32 steps = body + DAMAGE, on_for = body + COUNT; if (has(e, JustMade)) { w16(steps, 0); w16(on_for, 0); }
    const u32 placement = r32(e + PLACEMENT); if (!placement) return;                       // the original hangs
    const u32 texture = guest(find_texture, r32(LevelTextures), u32(half(placement + A)) | 0x5000000); if (!texture) return;
    auto show = [&](u32 speed) { add_half(steps, 1); w16(texture + 10, u32(half(texture + 8) + remainder(half(steps) * half(speed) >> 6, r8(texture + 16)))); };
    if (!has(placement + STATE, On)) { if (half(placement + B)) show(placement + B); w8(texture + 0x12, 0xff); add_byte(texture + 0x13, byte(placement + D)); }
    else if (half(on_for) < half(placement + F) || half(placement + F) == -1) { show(placement + C); w8(texture + 0x12, 0xff); add_byte(texture + 0x13, byte(placement + E)); add_half(on_for, 1); }
}

// ---- Traps
void burning_fuse(u32 e, u32 body) {                    // the sparks move over four markers in 60 steps
    if (has(e, JustMade)) { w16(body + COUNT, 60); sound(0x7e, e); sound(0x7d, e); }
    const s32 steps = half(body + COUNT); const u32 from = FirstOfFuse + (steps > 40 ? 0 : steps > 20 ? 1 : 2); Block room(0x30); const u32 a = room, b = room + 0x10, spot = room + 0x20;
    if (marker(e, from, a) && marker(e, from + 1, b)) {
        const s32 done = 21 - half(body + COUNT) % 20;
        for (u32 i = 0; i < 12; i += 4) w32(spot + i, plus(r32(a + i), u32(times(difference(word(b + i), word(a + i)) / 20, done))));
        guest(particle_spawn, 10, spot, 0xffffffff, 0);
    }
    add_half(body + COUNT, -1); if (half(body + COUNT) != -1) return;
    finish(e); effect(body, 0x100001f, 0x4008000, 0xffffffff); guest(entity_fire_links, r32(e + OWNER)); silence(e, 0x10, 0x7e); sound(0x7c, e);
}

void remove_after(u32 e, u32 body) { add_half(body + COUNT, -1); if (half(body + COUNT) == -1) finish(e); }

void arc_hits_player(u32 e, s32 x, s32 y, s32 z) {      // the arc goes from here 512 along x
    const u32 player = r32(Player), scratch = r32(e + SCRATCH), body = r32(player + BODY), state = r32(player + SCRIPT); if (has(player + FLAGS2, CannotBeHurt)) return;
    auto whole = [&](u32 a) { return left(word(a), 6) >> 16; };
    if (const s32 up = whole(body + 8); up > z + 256 || up < z - 256) return;
    if (const s32 along = whole(body + 4); along > y + 128 || along < y - 128) return;
    if (const s32 across = whole(body); across > x + 512 || across < x) return;
    if (const u32 now = r32(state + NOW); now == 0x4000016 || now == 0x4000013) return;     // dying or shaking already
    sound(0x27b, e); w32(state + WANTED, 0x4000013); w8(body + TINT + 2, 0xff); w8(body + TINT, 0x20); w8(body + TINT + 1, 0x20); w32(body + SPEED + 8, 0xa000); w32(scratch + 8, 15);
    w32(body + SPEED + 4, u32(y < word(body + 4) >> 10 ? 0xa000 : -0xa000)); guest(rumble, 0, 2, 200, body); call(damage_player, 10, player, 1, 1, 0, 0);
}

// Electric arcs at three heights; a table says when each of the two arcs strikes, how long and at which height
constexpr u32 ArcTimes = at(0x80094e50, 0x800951c0), ArcTrails = at(0x80094e70, 0x800951e0), ArcHeights = at(0x80096548, 0x800968c8), ArcSteps = at(0x80096554, 0x800968d4), ArcLine = at(0x80096556, 0x800968d6),
              ArcPlaces = at(0x80096558, 0x800968d8), ArcNow = at(0x80096588, 0x80096908), LevelBlock = at(0x80096610, 0x80096990), ArcsAgain = at(0x800971f8, 0x80097578);
void arc_trap(u32 e, u32 at_) {
    const u32 placement = r32(e + PLACEMENT), scratch = r32(e + SCRATCH), strike_again = scratch + 20;
    if (has(placement + STATE, Stopped)) {
        const u32 a = r32(ArcTrails), b = r32(ArcTrails + 4); clear_bits(a + 0x2c, 0x80); clear_bits(b + 0x2c, 0x80); finish(e); guest(trail_free, a); guest(trail_free, r32(ArcTrails + 4)); return;
    }
    if (has(e, JustMade) || r32(LevelBlock) == ArcsAgain) {
        light_effect(at_, light_flicker); w32(scratch, 0); w32(scratch + 4, 0); w32(strike_again, 0); w16(ArcSteps, 0); w16(ArcLine, 0); w32(ArcTrails, 0); w32(ArcTrails + 4, 0);
        for (u32 i = 0; i < 3; ++i) { const u32 p = ArcPlaces + i * 16; w32(p, r32(placement)); w32(p + 4, plus(r32(placement + 8), i * 512)); w32(p + 8, r32(placement + 4)); w32(ArcHeights + i * 4, p); }
        for (u32 i = 0; i < 2; ++i) { const u32 trail = call(trail_add, e, i, 4, 8, 0); w32(ArcTrails + i * 4, trail); if (!trail) return; }     // the original hangs
    }
    auto line = [] { return ArcTimes + u32(half(ArcLine)) * 6; };                           // +0 which arc, +2 the step, +4 how many steps, +5 height
    const s32 steps = half(ArcSteps); add_half(ArcSteps, 1);
    if (steps == r16(line() + 2)) {
        for (u32 i = 0; i < 2; ++i) if (r8(line()) == i + 1) { store_vector(ArcNow + i * 16, load_vector(r32(ArcHeights + r8(line() + 5) * 4u))); w32(scratch + i * 4, r8(line() + 4)); sound(0x277, e); }
        add_half(ArcLine, 1); if (!r16(line() + 2)) { w16(ArcSteps, 0); w16(ArcLine, 0); }
    }
    // Two steps out of three the original draws the bolts between places it has not set: whatever its stack held. So these two stay on the game's stack, where they were.
    Block frame(0x40); const u32 from = frame + 0x20, to = frame + 0x30;
    for (u32 i = 0; i < 2; ++i) {
        if (!r32(scratch + i * 4)) continue;
        if (i) add_to(scratch + 4, -1);                 // the first arc is never counted down: it goes on until the end
        const u32 now = ArcNow + i * 16;
        if (word(strike_again) < 1) {
            const Vector v = load_vector(now); store_vector(from, v); store_vector(to, {s32(plus(u32(v.x), 512)), v.y, v.z});
            for (u32 end = 0; end < 2; ++end) call(particle_xyz, 0x48, plus(u32(left(s32(plus(r32(now), end * 512)), 10)), 0x5000), r32(now + 4) << 10, r32(now + 8) << 10, 0xffffffff);
            set_bits(r32(ArcTrails + i * 4) + 0x2c, 0x80); arc_hits_player(e, word(now), word(now + 4), word(now + 8));
        }
        const u32 trail = r32(ArcTrails + i * 4); w16(trail + 0x32, 0x7f); set_bits(trail + 0x2c, 0x80);
        bolt_between(trail, word(from), word(from + 4), word(from + 8), word(to), word(to + 4), word(to + 8), 8);
    }
    const s32 wait = word(strike_again); w32(strike_again, u32(wait < 1 ? 2 : wait - 1));
}

// Jets of fire, steam or gas. Placement: A steps on, B steps off (0: for ever), C what comes out, D 1 swings, 2 with a light, E steps before the first time, F which sound
enum JetKind : s32 { Bubbles = 0, UntilCovered = 3, Fire = 4, Balls = 5, FireB = 6, FireLater = 7 };
constexpr u32 JET_ON = 0, JET_STEPS = 4, JET_HEADING = 8, JET_NEXT = 12, JET_TURNS = 16, JET_MIDDLE = 20;
u32 jet_sound(u32 placement) { if (level() == 7) return 0x389; const s32 which = half(placement + F); return level() == 3 && which >= 1 && which <= 4 ? 0x289 + u32(which) : 0; }
bool jet_roars(s32 kind) { return kind == FireLater || kind == UntilCovered || kind == Fire || kind == FireB; }

void jet(u32 e, u32 body) {
    u32 placement = r32(e + PLACEMENT), kind = placement + C; const u32 jet = r32(e + SCRATCH), hero_body = player_body();
    if (half(kind) == Bubbles && has(placement + STATE, Stopped)) { guest(entity_send_signal, u32(half(placement + NUMBER)), 2); silence(e, 10, 0x272); return; }
    if (has(e, JustMade)) {
        w32(jet + JET_NEXT, 3); w32(jet + JET_TURNS, 1); w32(jet + JET_HEADING, u32(half(placement + PLACED_HEADING))); w32(jet + JET_MIDDLE, u32(half(body + HEADING))); w32(jet + JET_STEPS, u32(half(placement + E)));
        if (half(kind) == FireLater) { w32(jet + JET_STEPS, 15); w32(jet + JET_ON, 1); }
    }
    if (half(placement + D) == 1) {                     // swings an eighth of a turn each way
        const bool onward = word(jet + JET_TURNS) == 1; add_half(body + HEADING, onward ? 10 : -10); add_to(jet + JET_HEADING, onward ? 10 : -10);
        if (onward) { if (half(body + HEADING) > word(jet + JET_MIDDLE) + 512) w32(jet + JET_TURNS, 0); } else if (half(body + HEADING) < word(jet + JET_MIDDLE) - 512) w32(jet + JET_TURNS, 1);
    }
    if (distance(hero_body, body) > 4096) return;
    Block room(0x40); const u32 found = room + 0x20, mouth = room + 0x10;
    w32(found, 0);
    if (half(kind) == UntilCovered) if (const u32 cover = linked(placement, 0)) {           // stops while something lies on it. The original keeps the place in the first words of memory
        const u32 there = r32(cover + PLACEMENT); w32(0, r32(there) << 10); w32(4, r32(there + 8) << 10); w32(8, r32(there + 4) << 10);
        if (guest(trigger_find_object, 0, 180, found, 88)) { if (r32(jet + JET_ON) == 1) silence(e, 10, 0x389); w32(jet + JET_ON, 0); w32(jet + JET_STEPS, 5); }
    }
    auto from_mouth = [&](u32 particle) { return call(particle_xyz, particle, r32(mouth) << 10, r32(mouth + 4) << 10, r32(mouth + 8) << 10, half(body + SECTION)); };
    if (r32(jet + JET_ON) == 1) {
        placement = r32(e + PLACEMENT); kind = placement + C; add_to(jet + JET_STEPS, -1);
        if (word(jet + JET_STEPS) < -1 && half(placement + B)) {
            w32(jet + JET_STEPS, u32(half(placement + B))); w32(jet + JET_ON, 0);
            if (jet_roars(half(kind))) if (const u32 id = jet_sound(placement)) silence(e, 10, id);
            if (half(kind) == Bubbles) silence(e, 10, 0x272);
            if (half(kind) == FireLater) { w32(jet + JET_STEPS, u32(half(placement + E))); w16(kind, Fire); }
            if (half(placement + D) == 2) light_effect(body, light_off);
        }
        marker(e, JetMouth, mouth, 0);
        const s32 what = half(kind);
        if (what == UntilCovered || what == Fire || what == FireLater) {
            add_to(jet + JET_NEXT, -1); if (word(jet + JET_NEXT) < 0) w32(jet + JET_NEXT, 7);
            if (r32(jet + JET_NEXT) & 1) return;
            marker(e, JetMouth, mouth, 0); const u32 p = from_mouth(0x41); if (Europe && !p) return;
            const s32 heading = half(jet + JET_HEADING) + chance(128) + 0x7c0; const bool slow = half(kind) == Fire || half(kind) == FireLater;
            w32(p + 0x14, u32(sine(heading) * 12)); w32(p + 0x1c, 0x1900); w32(p + 0x18, u32(cosine(heading) * 12));
            w16(p + 0x4a, u32(255 - chance(40))); w16(p + 0x44, u32(0x600 - chance(0x400))); w8(p + 0x24, u32(chance(20) - 36));
            if (slow) { w16(p + 0x46, 20); w32(p + 0x14, u32(sine(heading) * 8)); w16(p + 0x4c, 200); w32(p + 0x18, u32(cosine(heading) * 8)); }
            const u32 n = r16(body + COUNT); w16(body + COUNT, n + 1); if (n & 1) w16(p + 0x42, r16(p + 0x42) & 0xf7ff);
            return;
        }
        if (what == Balls) {
            add_to(jet + JET_NEXT, -1); if (word(jet + JET_NEXT) != -1 && word(jet + JET_NEXT) != 1) return;
            marker(e, JetMouth, mouth, 0); if (word(jet + JET_NEXT) == 1) return;
            const u32 ball = guest(spawn_owned_at, mouth, 4, 0x42, e); if (!ball) return;
            const u32 other = r32(ball + BODY); const s32 heading = half(jet + JET_HEADING) + 0x800; w16(other + OPACITY, u32(chance(64) + 80));
            w32(other + SPEED, u32(sine(heading) * 40)); w32(other + SPEED + 8, 0); w16(other + DAMAGE, 0); w16(other + COUNT, 26); w32(other + SPEED + 4, u32(cosine(heading) * 40));
            w32(jet + JET_NEXT, u32(chance(2) + 2)); return;
        }
        add_to(jet + JET_NEXT, -1); if (word(jet + JET_NEXT) < -1) w32(jet + JET_NEXT, 4);
        if (what == Bubbles) {
            if (const s32 n = word(jet + JET_NEXT); n == -1 || n == 0 || n == 2 || n == 3) return;
            const u32 p = from_mouth(0x42); if (Europe && !p) return;
            const s32 heading = chance(512) + 0x700 + half(jet + JET_HEADING); w32(p + 0x34, plus(r32(jet + JET_TURNS), 2));
            add_to(jet + JET_TURNS, chance(3) + 3); if (word(jet + JET_TURNS) > 16) add_to(jet + JET_TURNS, -17);
            w32(p + 0x14, u32(sine(heading) * 4)); w16(p + 0x4a, 60); w8(p + 0x26, 255); w32(p + 0x1c, 0); w8(p + 0x24, 180); w8(p + 0x25, 180); w32(p + 0x18, u32(cosine(heading) * 4));
            return;
        }
    }
    if (r32(jet + JET_ON)) return;
    add_to(jet + JET_STEPS, -1); if (word(jet + JET_STEPS) >= -1) return;
    placement = r32(e + PLACEMENT); kind = placement + C; w32(jet + JET_ON, 1); w32(jet + JET_STEPS, u32(half(placement + A)));
    if (jet_roars(half(kind)) && (level() == 3 || level() == 7)) sound_from_near(jet_sound(placement), e);
    if (half(kind) == Bubbles) sound_from_near(0x272, e);
    if (half(placement + D) == 2) light_effect(body, light_flicker);
}

constexpr u32 ShooterTimes = at(0x80094e78, 0x800951e8), ShooterRow = at(0x80094eb4, 0x80095224), ShooterBeat = at(0x80094eb8, 0x80095228);
void timed_shooter(u32 e, u32 body) {                   // five rows of a table, three shooters in each. Every 50 steps the next row or, twice of three times, the same again
    const u32 placement = r32(e + PLACEMENT); const s32 which = half(placement + B);
    if (word(Beat) % 50 == 0) {
        add_to(ShooterBeat, 1);
        if (r32(ShooterTimes + u32(word(ShooterRow) * 3 + which - 1) * 4) == 1) {
            Block mouth(0x10); if (!marker(e, Muzzle, mouth)) return;                       // the original hangs
            set_bits(placement + STATE, On); const u32 shot = call(spawn_owned, r32(mouth), r32(mouth + 4), r32(mouth + 8), 4, 0x7a, e);
            if (!Europe || shot) w16(r32(shot + BODY) + HEADING, r16(body + HEADING) + 0x400u);
        }
        if (word(ShooterBeat) % 3 == 0) add_to(ShooterRow, 1);
        if (word(ShooterRow) == 5) w32(ShooterRow, 0);
    }
    if (word(Beat) % 52 == 0) clear_bits(placement + STATE, On);
}

// ---- Things that follow a path
void path_event(u32 e) {                                // what the point just passed asks for
    const u32 route = r32(e + ROUTE), body = r32(e + BODY), point = guest(level_get_path, r32(route + PATH)) + r32(route + BEFORE) * POINT_BYTES, value = r16(point + POINT_VALUE), second = r16(point + POINT_SECOND);
    switch (r16(point + POINT_KIND)) {
    case 1: w32(route + SHARPEST, value); break;
    case 2: w32(route + ROUTE_SPEED, value << 10); break;
    case 3: w32(r32(Followed) + 0x50, value); break;
    case 4: w32(r32(Followed) + 0x5c, value * 102); break;
    case 5: w32(route + ROUTE_FLAGS, (r32(route + ROUTE_FLAGS) | value) & ~second); break;
    case 6: call(play_at, 0x407, body, 255, 0x2000, 0x6000); effect(body, 0x1000029, 0x400812c, 0xffffffff); break;
    case 8: finish(e); break;
    case 9: case 11: w16(route + EVENT, value); w16(route + EVENT_VALUE, second); break;
    case 10: say(value); break;
    case 12: if ((r32(e + CLASS) & 0xffff0000) == 0x76040000) w16(route + EVENT, 12); break;
    }
}

Vector point_place(u32 path, s32 n) { const Vector v = load_vector(path + u32(n) * POINT_BYTES + POINT_PLACE); return {left(v.x, 10), left(v.y, 10), left(v.z, 10)}; }

void init_route(u32 route) {                            // at the point before the one it is set to, facing that
    w32(route + ROUTE_SPEED, 0x7800); w32(route + SHARPEST, 100);
    const u32 path = guest(level_get_path, r32(route + PATH)); const s32 count = word(path);
    if (word(route + POINT) >= count) w32(route + POINT, 0);
    w32(route + BEFORE, u32(word(route + POINT) < 1 ? count - 1 : word(route + POINT) - 1));
    store_vector(route, point_place(path, word(route + BEFORE))); store_vector(route + GOAL, point_place(path, word(route + POINT)));
    const math::Polar turn = math::angles_to(load_vector(route), load_vector(route + GOAL), math::load_angles(route + ANGLES));
    add_half(route + ANGLES + 4, turn.heading); add_half(route + ANGLES + 2, turn.pitch); w32(route + ARRIVES, 50 << 10);
}

u32 follow_path(u32 route, u32 e) {                     // one step; 1 when it has passed a point. A speed below zero goes the path backwards, tail first. e: who follows, or 0
    const u32 path = guest(level_get_path, r32(route + PATH)), speed = route + ROUTE_SPEED, flags = route + ROUTE_FLAGS, next = route + POINT, before = route + BEFORE;
    if (!r32(speed)) return 0;
    auto aim = [&] { store_vector(route + GOAL, point_place(path, word(word(speed) < 1 ? before : next))); };
    u32 passed = 0; aim();
    if ((has(flags, AtEnd) && word(speed) < 0) || (has(flags, AtStart) && word(speed) > 0)) clear_bits(flags, AtEnd | AtStart);        // away from the end
    else {
        clear_bits(flags, AtEnd | AtStart);
        const Vector away = math::minus(load_vector(route + GOAL), load_vector(route)); auto square = [](s32 v) { return u32(times(v >> 10, v >> 10)); };
        const s32 far = s32(square(away.x) + square(away.y) + (has(flags, Flat) ? 0 : square(away.z)));
        if (far >= word(route + ARRIVES)) clear_bits(flags, JustPassed);
        else {
            const s32 count = word(path); auto step = [&](s32 by) { add_to(next, by); add_to(before, by); };
            auto end_at = [&](u32 last, u32 to, u32 from, u32 flag) { if (e) { w32(before, last); path_event(e); } w32(next, to); w32(speed, 0); set_bits(flags, flag); w32(before, from); return 0u; };
            if (word(speed) > 0) {
                step(1);
                if (has(flags, HasEnds)) { if (word(next) >= word(path)) return end_at(u32(count - 1), u32(count - 1), u32(count - 2), AtEnd); }
                else { if (word(next) >= count) w32(next, 0); if (word(before) >= count) w32(before, 0); }
            } else {
                step(-1);
                if (has(flags, HasEnds)) { if (word(before) < 0) return end_at(0, 1, 0, AtStart); }
                else { if (word(next) < 0) w32(next, u32(count - 1)); if (word(before) < 0) w32(before, u32(count - 1)); }
            }
            passed = 1; set_bits(flags, JustPassed); if (e) path_event(e);
        }
    }
    aim(); const u32 from = word(speed) < 1 ? route + GOAL : route, to = word(speed) < 1 ? route : route + GOAL, angles = route + ANGLES, turn = route + ROUTE_TURN, climb = route + ROUTE_PITCH_SPEED;
    const math::Polar off = math::angles_to(load_vector(from), load_vector(to), math::load_angles(angles));
    // It turns by the whole error, but no more than a seventh of it or the sharpest turn allowed. (The original first counts the turn of the step before up or down by one, which has no effect.)
    const s32 sharpest = word(route + SHARPEST);
    auto limit = [&](s32 v) { const s32 seventh = magnitude(v) / 7; return sharpest < seventh ? sharpest : seventh; };
    w16(turn, u32(s32(off.heading))); { const s32 most = limit(off.heading); if (half(turn) > most) w16(turn, u32(most)); if (half(turn) < -most) w16(turn, u32(-most)); }
    w32(climb, u32(s32(off.pitch))); { const s32 most = limit(off.pitch); if (word(climb) > most) w32(climb, u32(most)); if (word(climb) < -most) w32(climb, u32(-most)); }
    add_half(angles + 4, half(turn)); add_half(angles + 2, half(climb));
    const s32 heading = r16(angles + 4), pitch = r16(angles + 2), step = word(speed) >> 4, level = cosine(pitch) * 4;
    add_to(route + 8, times(times(step, sine(pitch)), 4) >> 10); add_to(route, times(step, sine(heading) * -4 * level >> 14) >> 10); add_to(route + 4, times(step, cosine(heading) * -4 * level >> 14) >> 10);
    auto lean = [&](s32 by) { const s32 roll = s16(half(angles) + by); w16(angles, u32(roll - (roll >> 4))); };
    if (has(flags, LeansIn)) lean(half(turn));
    if (has(flags, LeansOut)) lean(-half(turn));
    return passed;
}

// The speeds that bring the body to the place on the path, so that whoever stands on it is carried
void speed_to_route(u32 body, u32 route) { store_vector(body + SPEED, math::minus(load_vector(route), load_vector(body))); }
void turn_to_route(u32 body, u32 route) { w16(body + TURN, u32(turn_between(half(route + ANGLES + 4), half(body + HEADING)))); }
void pitch_to_route(u32 body, u32 route) { w32(body + PITCH_SPEED, u32(turn_between(half(route + ANGLES + 2), half(body + PITCH)))); }
void roll_to_route(u32 body, u32 route) { w32(body + ROLL_SPEED, u32(turn_between(half(route + ANGLES), half(body + ROLL)))); }

void path_mover(u32 e, u32 body) {
    if (has(e, JustMade)) w16(body + DAMAGE, 0);
    const u32 route = r32(e + ROUTE); if (!route) return;
    follow_path(route, e); speed_to_route(body, route); turn_to_route(body, route); pitch_to_route(body, route); roll_to_route(body, route);
}

constexpr u32 RollSounds = at(0x80094ebc, 0x8009522c);
void roll_by(u32 body, s32 steps) { if (steps) add_half(body + PITCH, -(0xfff / steps)); }  // steps for a whole turn

void rolling_hazard(u32 e, u32 body) {
    const u32 route = r32(e + ROUTE), state = r32(e + SCRIPT), placement = r32(e + PLACEMENT), playing = body + COUNT;
    if (has(e, JustMade)) {
        w32(route + ROUTE_SPEED, u32(half(placement + B)) << 10);
        { Block middle(0x20); if (marker(e, Middle, middle)) { w16(body + CENTRE, 0); set_radius(body, half(middle + 12)); } }
        w32(state + SHOWN_NEXT, u32(half(placement + A) + 0x4008001)); w16(body + DAMAGE, 10); w16(playing, 0);
    }
    const s32 far = distance(player_body(), body), noise = half(placement + C);
    if (noise) {
        if (far >= 4300) silence(e, 10, u32(half(playing)));
        else if (!half(playing) || !(guest(is_playing, e, u32(half(playing))) & 0xff)) {
            const s32 any = noise == 7 ? chance(3) : 0; const u32 id = RollSounds + u32(noise == 7 ? (any == 3 ? 9 : any + 7) : noise) * 4;
            call(play_on_entity, r32(id), e, 255, noise == 7 ? 0x1800 : 0x1000, noise == 7 ? 0x6000 : 0x4000); w16(playing, r16(id));
        }
    }
    if (route) { w32(route + ROUTE_SPEED, 0x8c00); follow_path(route, e); w16(body + HEADING, r16(route + ANGLES + 4)); w16(body + ROLL, r16(route + ANGLES)); store_vector(body, load_vector(route)); }
    add_to(body + 8, radius(body) * 1024);
    if (word(body + MOVED) > 0) roll_by(body, quotient(radius(body) * 6, math::square_root(word(body + MOVED))));
    if (has(e, Finished) && u32(half(placement + C) - 4) >= 3)
        if (const u32 pieces = effect_here(body, r32(r32(body + FILE_) + 8), r32(state + SHOWN_NEXT))) w16(r32(pieces + BODY) + HEADING, r16(body + HEADING));
}

constexpr u32 SwayAngle = at(0x80094f8c, 0x800952fc), SwayOnward = at(0x80094f90, 0x80095300);
void path_platform(u32 e, u32 body) {                   // B 1: goes up or down its path as its state asks, waits C steps at each end and sways on the way. A: which angles it takes from the path
    const u32 placement = r32(e + PLACEMENT), route = r32(e + ROUTE), wait = body + DAMAGE, speed = route + ROUTE_SPEED; const bool asked = half(placement + B) == 1;
    if (asked && has(e, JustMade)) { w32(speed, 0); set_bits(route + ROUTE_FLAGS, HasEnds); w16(wait, r16(placement + C)); }
    if (asked) {
        auto go = [&](u32 at_end, s32 by) {
            if (has(route + ROUTE_FLAGS, at_end)) { w32(SwayAngle, 0); w32(SwayOnward, by > 0); w16(wait, r16(placement + C)); w32(speed, 0); return; }
            if (half(wait) > 0) { add_half(wait, -1); return; }
            if (by < 0 ? word(speed) > -0x7800 : word(speed) < 0x7800) add_to(speed, by);
            if (r32(SwayOnward) == 1) { add_to(SwayAngle, 1); if (word(SwayAngle) == 30) w32(SwayOnward, 0); } else { add_to(SwayAngle, -1); if (word(SwayAngle) == -30) w32(SwayOnward, 1); }
            w16(body + PITCH, u32(sine(word(SwayAngle)) * 4 / 5));
        };
        if (has(placement + STATE, Down)) go(AtStart, -0x400);
        if (has(placement + STATE, Up)) go(AtEnd, 0x400);
        w16(body + PITCH, u32(half(body + PITCH) * 0x399 >> 10));
    }
    follow_path(route, e); speed_to_route(body, route); const u32 takes = r16(placement + A);
    if (takes & 1) turn_to_route(body, route);
    if (takes & 2) pitch_to_route(body, route);
    if (takes & 4) roll_to_route(body, route);
}

// ---- Lifts
constexpr u32 LiftSounds = at(0x80088024, 0x80088394);  // 24 bytes each: moving, arrived below, above, at the third height, then two distances
void lift(u32 e, u32 body) {                            // A 0: starts when the player steps on it; else it waits for its state to change. LINKS + 4, 6 and 2: marks at the heights
    const u32 placement = r32(e + PLACEMENT), scratch = r32(e + SCRATCH), state = placement + STATE, moving = body + DAMAGE, goal = scratch, ridden = scratch + 4, rests = scratch + 8;
    const s32 far = math::distance(load_vector(body), load_vector(player_body())); const bool waits = half(placement + A) != 0;
    if (has(e, JustMade)) { w16(moving, 0); set_radius(body, level() == 7 ? 800 : 1100); w32(rests, 0); }
    if (!has(state, Down | Up)) set_bits(state, Down);
    const s32 edge = radius(body) - 100 < 100 ? 100 : radius(body) - 100;
    if (!waits) {
        if (far > edge && !half(moving)) w32(ridden, 0);
        else if (far < edge / 2 && !r32(ridden)) { w32(ridden, 1); const bool down = has(state, Down); w32(state, (r32(state) | (down ? Up : Down)) & ~u32(down ? Down : Up)); }
    }
    bool known = false;
    for (const auto& [which, link] : {std::pair<u32, u32>{Down, 2}, {Up, 3}, {Third, 1}}) {
        if (!has(state, which)) continue;
        const u32 mark = half(placement + LINKS + link * 2) == -1 ? 0 : linked(placement, link); if (!mark || !r32(mark + MARK)) return;           // the original hangs
        w32(goal, r32(r32(mark + MARK) + 8)); known = true;
    }
    if (!known) return;                                 // the original hangs
    if (waits) {
        if (half(moving)) set_bits(e, Drawn);
        else if (r32(rests) && has(state, Down)) { if (far < 500) w32(rests, 180); else add_to(rests, -1); return; }
    }
    if (!r32(body + SPEED + 8)) w32(rests, 180);
    const s32 fastest = half(placement + B) == 3 ? 0x4000 : 0x8000; s32 speed = difference(word(goal), word(body + 8)) / 12; if (speed < -fastest) speed = -fastest; if (speed > fastest) speed = fastest;
    auto sounds = [&] { return LiftSounds + u32(half(placement + C)) * 24; };
    auto play = [&](u32 which) { const u32 s = sounds(); if (const u32 id = r32(s + which * 4)) call(play_on_entity, id, e, 255, r32(s + 20), r32(s + 16)); };
    if (magnitude(speed) > (waits ? 0xcc : 0xc00)) {
        if (!half(moving)) { w16(moving, 1); play(0); if (half(placement + C) == 8 && has(state, Up)) sound(0x422, r32(Player)); }
    } else {
        if (half(moving) == 1) {
            if (const u32 id = r32(sounds())) silence(e, 255, id);
            if (has(state, Down)) play(1); else if (has(state, Up)) play(2); else if (has(state, Third)) play(3);
        }
        w16(moving, 0);
    }
    if (!waits && r32(player_body() + STANDS_ON) == e && speed > 0xc00) {                   // the camera may not stay under a lift that goes up
        const s32 lowest = s32(plus(plus(r32(player_body() + 8), u32(speed * 4)), 140 << 10)); const u32 eye = r32(r32(Camera) + BODY), control = r32(r32(Player) + CONTROL);
        if (word(eye + 8) < lowest) { w32(eye + 8, u32(lowest)); w32(control + 0x24, u32(lowest)); }
    }
    w32(body + SPEED + 8, u32(speed)); if (waits && has(state, Down) && !speed) clear_bits(e, Drawn);
}

// ---- Things to push
constexpr u32 PushSounds = at(0x80094fe8, 0x80095358), Pushing = at(0x80094ff8, 0x80095368), PushesBack = at(0x80094ffc, 0x8009536c);
constexpr u32 PUSHES = 0x78, PUSH_ANGLE = 0x88, PUSH_DISTANCE = 0x8c, PUSH_STEPS = 0xa8;    // the player's control
void pushable(u32 e, u32 body) {                        // A 1: any way, 2: a path without ends, 3: keeps its heading. C 1: rolls. D 1: only forwards, 2: only backwards. E sound. F how far beside the middle it can be pushed, in degrees
    const u32 placement = r32(e + PLACEMENT), route = r32(e + ROUTE), player = r32(Player), hero_body = r32(player + BODY), control = r32(player + CONTROL), state = r32(player + SCRIPT), speed = route + ROUTE_SPEED;
    auto noise = [&] { return r32(PushSounds + u32(half(placement + E)) * 4); };
    if (has(e, JustMade)) {
        w32(speed, 0); w32(route + SHARPEST, 150); set_bits(route + ROUTE_FLAGS, Flat | HasEnds); w16(body + COUNT, 0); set_radius(body, 300); w16(body + CENTRE, 300);
        { Block middle(0x20); if (marker(e, Middle, middle)) { set_radius(body, half(middle + 12)); w16(body + CENTRE, r16(middle + 12)); } }
        if (half(placement + A) == 1) set_bits(e + FLAGS2, PushedFreely);
        w16(body + TOUCHED, half(placement + C) == 1); if (half(placement + A) == 2) clear_bits(route + ROUTE_FLAGS, HasEnds);
        store_vector(route, load_vector(body));
    }
    if (has(placement + STATE, Down | Up)) {            // moves by itself to an end of its path
        w32(speed, u32(has(placement + STATE, Down) ? -0x7800 : 0x7800)); follow_path(route, e); store_vector(body, load_vector(route));
        set_angles(body, half(route + ANGLES), half(route + ANGLES + 2), half(route + ANGLES + 4)); if (has(route + ROUTE_FLAGS, AtEnd | AtStart)) clear_bits(placement + STATE, Down | Up);
        w32(speed, 0); return;
    }
    if (r32(speed)) follow_path(route, e);
    store_vector(body, load_vector(route));
    if (has(e + FLAGS2, FallsOff) || half(body + TOUCHED) == 1) if (word(body + MOVED) > 0) {
        if (!byte(e + SOUNDS)) sound(noise(), e);
        const s32 steps = quotient(s16(radius(body)) / 2 * 6, root(word(body + MOVED))); roll_by(body, word(speed) < 0 ? -steps : steps);
    }
    if (half(route + EVENT) == 3 || has(e + FLAGS2, FallsOff)) {                            // over the edge
        if (!has(e + FLAGS2, FallsOff)) {
            set_bits(e + FLAGS2, FallsOff); w8(control + PUSH_STEPS, 0); w32(control + PUSHES, 0); w32(state + WANTED, 0x4000002); w32(state + 8, 0x4000002); guest(request_animation, r32(Player), 1);
            stop(hero_body); set_radius(body, 500); w16(body + CENTRE, 0); clear_bits(e, Solid); w16(e + LISTED, r16(e + LISTED) | 0x400u); relink(e); w16(body + DAMAGE, 500);
        }
        add_to(speed, (sine(-half(route + ANGLES + 2)) >> 8) * 25);
        if (half(placement + A) != 3) { w16(body + HEADING, r16(route + ANGLES + 4)); w16(body + ROLL, r16(route + ANGLES)); }
    } else {
        if (half(placement + A) != 3) w16(body + HEADING, r16(route + ANGLES + 4));
        const s32 beside = half(placement + F) ? half(placement + F) * 4096 / 360 : 512;
        if (r32(control + PUSHES) != e) w32(speed, 0);
        else if (w32(Pushing, 1); r8(control + PUSH_STEPS) < 4) {                           // four steps at the same side before it moves
            const s32 side = turn_between(half(body + HEADING), direction(difference(word(hero_body), word(body)) >> 10, difference(word(hero_body + 4), word(body + 4)) >> 10));
            if (side < beside && side > -beside) { w32(PushesBack, 0); add_byte(control + PUSH_STEPS, 1); }
            else if (side > 2048 - beside || side < beside - 2048) { w32(PushesBack, 1); add_byte(control + PUSH_STEPS, 1); }
            else w8(control + PUSH_STEPS, 0);
            if (half(placement + D) == 1 && r32(PushesBack)) w8(control + PUSH_STEPS, 0);
            if (half(placement + D) == 2 && !r32(PushesBack)) w8(control + PUSH_STEPS, 0);
        } else {
            if (const s32 moved = magnitude(word(body + MOVED)); moved > 0) {
                const s32 loud = times(moved, 5); s32 volume = loud < 256 ? loud : 255; const u32 id = noise();
                if (!byte(e + SOUNDS)) { sound(id, e); volume = 128; }
                guest(set_volume, e, u32(volume), id);
            }
            s32 push = r32(state + NOW) == 0x4000041 ? -0x2800 : r32(state + NOW) == 0x4000040 ? 0x2800 : 0; u32 facing = u32(half(body + HEADING));
            if (r32(PushesBack)) { push = -push; facing += 2048; }
            facing &= 0xfff; w32(control + PUSH_ANGLE, r32(control + PUSH_ANGLE) & 0xfff); w16(hero_body + HEADING, r16(hero_body + HEADING) & 0xfff);
            const s32 off = turn_between(word(control + PUSH_ANGLE), s32(facing));          // the player goes round to the right side first
            if (magnitude(off) < 35) { w32(control + PUSH_ANGLE, facing); w32(speed, u32(push)); } else add_to(control + PUSH_ANGLE, off < 1 ? 34 : -34);
            const u32 angle = r16(control + PUSH_ANGLE) & 0xfff; const s32 away = word(control + PUSH_DISTANCE) >> 4; w16(hero_body + HEADING, angle);
            w32(hero_body, plus(r32(body), u32(times(sine(s32(angle)) * 4, away)))); w32(hero_body + 4, plus(r32(body + 4), u32(times(cosine(s32(angle)) * 4, away))));
        }
        if (!r32(body + MOVED)) silence(e, 0x80, noise());
        w32(speed, u32(times(word(speed), 0x333) >> 10));
    }
    if (has(placement + STATE, Stopped)) { guest(entity_send_signal, u32(half(placement + NUMBER)), 2); silence(e, 0x80, noise()); }
}

// ---- Triggers
void timer_trigger(u32 e) {                             // C 0: every A steps; 1: whenever it is switched on; 2: A steps after that
    const u32 placement = r32(e + PLACEMENT), steps = r32(e + SCRATCH), state = placement + STATE; const u32 every = u32(half(placement + A));
    if (has(e, JustMade)) { const u32 now = r32(Steps); w32(steps, half(placement + C) == 2 ? 0 : (every ? now % every : now) + u32(half(placement + B))); }
    bool fires = false;
    if (half(placement + C) == 0) { add_to(steps, -1); if (word(steps) < 1) { fires = true; w32(steps, every); } }
    if (half(placement + C) == 1 && has(state, On)) { fires = true; clear_bits(state, On); }
    if (half(placement + C) == 2) {
        if (!r32(steps)) { if (has(state, On)) { w32(steps, every); clear_bits(state, On); } }
        else { add_to(steps, -1); if (word(steps) < 1) { fires = true; w32(steps, 0); } }
    }
    if (fires) for (u32 i = 0; i < 4; ++i) if (const s32 other = half(placement + LINKS + i * 2); other != -1) guest(placement_respawn, u32(other));
}

void show_when_near(u32 e, u32 body) {                  // only for the characters it is meant for: gone for the Mole and Audrey, except in level 3
    const u32 placement = r32(e + PLACEMENT); const s32 far = distance(player_body(), body); bool gone = true;
    if (!has(placement + STATE, On | Stopped)) { if (far >= tenths(placement + A)) return; gone = bit(level() == 3 ? 0 : 1 << Mole | 1 << Audrey, character()); }
    if (gone == !(r16(e + LISTED) & 0x40)) return;
    hide(e, gone); relink(e);
}

void player_near_flag(u32 e, u32 at_) {
    const u32 placement = r32(e + PLACEMENT);
    if (math::largest_axis(load_vector(at_), load_vector(player_body())) >> 10 >= tenths(placement + A)) { w16(placement + B, 0); return; }
    if (!half(placement + B)) { w16(placement + B, 1); set_bits(placement + STATE, On); }
}

// ---- Hooks
u32 h_home_towards() { return u32(home_towards(load_vector(arg(0)), load_vector(arg(1)), arg(2), s32(arg(3)))); }
u32 h_find_target() { return find_target(arg(0), s32(arg(1)), s32(arg(2)), s32(arg(3))); }
u32 h_set_material() { set_material(arg(0), arg(1)); return 0; }
u32 h_radio_stand() { radio_stand(arg(0), arg(1)); return 0; }
u32 h_radio() { radio(arg(0), arg(1)); return 0; }
u32 h_burning_fuse() { burning_fuse(arg(0), arg(1)); return 0; }
u32 h_pickup() { pickup(arg(0), arg(1)); return 0; }
u32 h_auto_aim() { auto_aim(arg(0), arg(1)); return 0; }
u32 h_outside_level() { return outside_level(arg(0), arg(1)); }
u32 h_radius_from_speed() { radius_from_speed(arg(0)); return 0; }
u32 h_lightning_hits() { lightning_hits({s32(arg(0)), s32(arg(1)), s32(arg(2))}, {s32(arg(3)), s32(stacked(4)), s32(stacked(5))}); return 0; }
u32 h_lightning_storm() { lightning_storm(arg(0), arg(1)); return 0; }
u32 h_boomerang() { boomerang(arg(0), arg(1)); return 0; }
u32 h_follow_owner() { follow_owner(arg(0), arg(1)); return 0; }
u32 h_flare() { flare(arg(0), arg(1)); return 0; }
u32 h_enemy_flare() { enemy_flare(arg(0), arg(1)); return 0; }
u32 h_grenade() { grenade(arg(0), arg(1)); return 0; }
u32 h_rock() { rock(arg(0), arg(1)); return 0; }
u32 h_bolt_staff() { bolt_staff(arg(0), arg(1)); return 0; }
u32 h_homing_staff() { guided_staff(arg(0), arg(1), false); return 0; }
u32 h_power_staff() { guided_staff(arg(0), arg(1), true); return 0; }
u32 h_firestorm_staff() { firestorm_staff(arg(0), arg(1)); return 0; }
u32 h_use_item() { return use_item_trigger(arg(0), arg(1), arg(2)); }
u32 h_linked_action() { return linked_action(arg(0)); }
u32 h_reset_search() { reset_search(arg(0), arg(1)); return 0; }
u32 h_reset_all_searches() { reset_all_searches(); return 0; }
u32 h_search_spot() { search_spot(arg(0), arg(1)); return 0; }
u32 h_search() { search(arg(0), arg(1)); return 0; }
u32 h_message_spot() { message_spot(arg(0), arg(1)); return 0; }
u32 h_pulse_light() { pulse_light(arg(0)); return 0; }
u32 h_spin_light() { spin_light(arg(0)); return 0; }
u32 h_light_off() { w16(arg(0) + 2, 0); return 0; }
u32 h_light_on() { w16(arg(0) + 2, 0x100); return 0; }
u32 h_light_trigger() { light_trigger(arg(0), arg(1), arg(2)); return 0; }
u32 h_door_surface() { door_surface(arg(0), arg(1)); return 0; }
u32 h_moving_texture() { moving_texture(arg(0), arg(1)); return 0; }
u32 h_nothing() { return 0; }
u32 h_remove_after() { remove_after(arg(0), arg(1)); return 0; }
u32 h_arc_trap() { arc_trap(arg(0), arg(1)); return 0; }
u32 h_jet() { jet(arg(0), arg(1)); return 0; }
u32 h_arc_hits_player() { arc_hits_player(arg(0), s32(arg(1)), s32(arg(2)), s32(arg(3))); return 0; }
u32 h_timed_shooter() { timed_shooter(arg(0), arg(1)); return 0; }
u32 h_rolling_hazard() { rolling_hazard(arg(0), arg(1)); return 0; }
u32 h_lift() { lift(arg(0), arg(1)); return 0; }
u32 h_timer_trigger() { timer_trigger(arg(0)); return 0; }
u32 h_path_platform() { path_platform(arg(0), arg(1)); return 0; }
u32 h_pushable() { pushable(arg(0), arg(1)); return 0; }
u32 h_health_pickup() { health_pickup(arg(0), arg(1)); return 0; }
u32 h_show_when_near() { show_when_near(arg(0), arg(1)); return 0; }
u32 h_checkpoint() { checkpoint(arg(0), arg(1)); return 0; }
u32 h_movie_piece() { movie_piece(arg(0), arg(1)); return 0; }
u32 h_clear_own_update() { clear_own_update(arg(0)); return 0; }
u32 h_path_mover() { path_mover(arg(0), arg(1)); return 0; }
u32 h_player_near_flag() { player_near_flag(arg(0), arg(1)); return 0; }
u32 h_path_event() { path_event(arg(0)); return 0; }
u32 h_init_route() { init_route(arg(0)); return 0; }
u32 h_follow_path() { return follow_path(arg(0), arg(1)); }
}
}

void add_objects() {
    using namespace objects;
    auto on = [](const char* name, u32 usa, u32 eu, Fn fn) { add("objects", name, at(usa, eu), fn); };
    on("missile_home_towards", 0x800124a8, 0x800124a8, h_home_towards);
    on("find_missile_target", 0x800127b0, 0x800127b0, h_find_target);
    on("object_reset_part_flags", 0x80014170, 0x80014170, h_set_material);
    on("checkpoint_or_entry_marker", 0x80014484, 0x80014484, h_radio_stand);
    on("object_type8_update", 0x8001464c, 0x8001464c, h_radio);
    on("burning_fuse", 0x80015128, 0x80015164, h_burning_fuse);
    on("pickup_update", 0x800153b0, 0x800153ec, h_pickup);
    on("missile_auto_aim", 0x800161c4, 0x8001620c, h_auto_aim);
    on("missile_delete_outside_level", 0x800162e4, 0x8001632c, h_outside_level);
    on("scale_radius_from_height", 0x8001638c, 0x800163d4, h_radius_from_speed);
    on("lightning_hit_monsters", 0x800165dc, 0x80016624, h_lightning_hits);
    on("missile_lightning_storm_boomerang", 0x80016758, 0x800167a0, h_lightning_storm);
    on("missile_boomerang", 0x80016cf4, 0x80016d3c, h_boomerang);
    on("effect_follow_owner", 0x8001757c, 0x800175cc, h_follow_owner);
    on("missile_flare", 0x80017674, 0x800176c4, h_flare);
    on("missile_enemy_flare", 0x80017ccc, 0x80017d24, h_enemy_flare);
    on("missile_grenade", 0x80017fac, 0x8001800c, h_grenade);
    on("missile_rock", 0x800183a0, 0x80018400, h_rock);
    on("missile_bolt_staff", 0x80018790, 0x800187f0, h_bolt_staff);
    on("missile_homing_staff", 0x80018a5c, 0x80018abc, h_homing_staff);
    on("missile_power_staff", 0x80018e94, 0x80018efc, h_power_staff);
    on("missile_firestorm_staff", 0x800192c8, 0x80019338, h_firestorm_staff);
    on("find_use_item_trigger", 0x8001a3b4, 0x8001a434, h_use_item);
    on("search_find_linked_action", 0x8001d09c, 0x8001d15c, h_linked_action);
    on("search_reset_timer", 0x8001d19c, 0x8001d25c, h_reset_search);
    on("search_reset_all", 0x8001d1d4, 0x8001d294, h_reset_all_searches);
    on("search_spot_update", 0x8001d2cc, 0x8001d38c, h_search_spot);
    on("search_progress", 0x8001d36c, 0x8001d42c, h_search);
    on("message_and_search_update", 0x8001d848, 0x8001d908, h_message_spot);
    on("size_pulse_wave", 0x8001da24, 0x8001dae4, h_pulse_light);
    on("size_double_spin", 0x8001da64, 0x8001db24, h_spin_light);
    on("size_zero", 0x8001da80, 0x8001db40, h_light_off);
    on("size_normal", 0x8001da88, 0x8001db48, h_light_on);
    on("trigger_set_light_effect", 0x8001da94, 0x8001db54, h_light_trigger);
    on("setup_nearest_door_surface", 0x8001dbc0, 0x8001dc80, h_door_surface);
    on("texture_anim_trigger", 0x8001dc4c, 0x8001dd0c, h_moving_texture);
    on("empty_handler_a", 0x8001de00, 0x8001dec0, h_nothing);
    on("empty_handler_b", 0x8001df80, 0x8001e044, h_nothing);
    on("timer_then_remove", 0x8001df88, 0x8001e04c, h_remove_after);
    on("electric_arc_trap", 0x8001dfc0, 0x8001e084, h_arc_trap);
    on("flame_jet_emitter", 0x8001e774, 0x8001e838, h_jet);
    on("empty_handler_c", 0x8001f184, 0x8001f258, h_nothing);
    on("empty_handler_d", 0x8001f18c, 0x8001f260, h_nothing);
    on("electric_arc_hit_player", 0x8001f4a8, 0x8001f57c, h_arc_hits_player);
    on("timed_shooter_pattern", 0x8001f76c, 0x8001f848, h_timed_shooter);
    on("path_rolling_hazard", 0x8001f938, 0x8001fa20, h_rolling_hazard);
    on("lift_update", 0x80020274, 0x8002035c, h_lift);
    on("timer_trigger_update", 0x800208cc, 0x800209b4, h_timer_trigger);
    on("path_platform_update", 0x80020a70, 0x80020b58, h_path_platform);
    on("pushable_path_object", 0x80021044, 0x8002112c, h_pushable);
    on("health_pickup_update", 0x80021848, 0x80021930, h_health_pickup);
    on("show_when_player_near", 0x800219c8, 0x80021ab0, h_show_when_near);
    on("checkpoint_update", 0x80021ae4, 0x80021bcc, h_checkpoint);
    on("movie_piece_pickup", 0x80021fec, 0x800220ec, h_movie_piece);
    on("entity_clear_update_flag", 0x80025c90, 0x80025dc0, h_clear_own_update);
    on("path_mover_update", 0x80025d9c, 0x80025ecc, h_path_mover);
    on("trigger_player_near_flag", 0x80026544, 0x80026674, h_player_near_flag);
    on("path_node_event", 0x80027314, 0x80027438, h_path_event);
    on("path_follow_init", 0x800274b0, 0x800275d4, h_init_route);
    on("path_follow_update", 0x80027648, 0x8002776c, h_follow_path);
}
}
