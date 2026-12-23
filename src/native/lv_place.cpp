// The own code of eight levels, translated exactly from the console's. The names and layouts are in objects.h and enemies.h.
// Code of other parts is called with guest(), in the original's order: it sees the same memory at each call.
#include "lv_place.h"
#include "enemies.h"
#include "maths.h"
#include "controls.h"
#include "objects.h"

namespace atl {
namespace {
using namespace objects; using enemies::HEALTH;
using math::Vector; using math::load_vector; using math::magnitude; using math::plus; using math::store_vector; using math::times;
#ifdef ATLANTIS_EU
constexpr bool Europe = true;                           // the later version of the game: looks whether there was room for a new particle or object
#else
constexpr bool Europe = false;
#endif
constexpr u32 Player = at(0x80095e84, 0x800961f0), Tick = at(0x800963dc, 0x80096760), Steps = at(0x80095c08, 0x80095f78), Sines = at(0x8008cb9c, 0x8008cf0c), PlayerHealth = at(0x80096762, 0x80096ae2),
              Restarting = at(0x80095880, 0x80095bf0), Restarted = at(0x80095944, 0x80095cb4), Restarts = at(0x80095938, 0x80095ca8), Checkpoint = at(0x80095e8c, 0x800961f8), Speaking = at(0x80095879, 0x80095be9),
              MessageNow = at(0x800965e0, 0x80096960), Hiding = at(0x80096754, 0x80096ad4), Missiles = at(0x80096700, 0x80096a80), LevelFile = at(0x800967a0, 0x80096b20), WeatherSettings = at(0x800967d0, 0x80096b50),
              LevelView = at(0x8008a2a4, 0x8008a614), GameFlags = at(0x800999a8, 0x80099d28), StickAcross = at(0x80096f18, 0x80097298), Held = at(0x80096f28, 0x800972a8),
              CameraHeight = at(0x80096880, 0x80096c00), CameraDistance = CameraHeight + 4, CameraPitch = CameraHeight + 8;      // how the camera behind the player usually stands

constexpr u32 turn_yaw_towards = 0x80012308, turn_yaw_pitch_towards = 0x80012380, monster_set_script = 0x8001267c, nearest_ahead = 0x8001268c, lob_at_player = 0x8001331c, can_see_player = 0x80013510,
              choose_attack = 0x80013778, staggered_frame = 0x8001399c, damage_player = 0x80013b64, guard_caught_player = at(0x80022dc8, 0x80022ee0), spawn_effect_model = at(0x80025cb4, 0x80025de4),
              path_follow_update = at(0x80027648, 0x8002776c), path_project_position = at(0x80027eb4, 0x80027fd8), play_on_entity = at(0x80028564, 0x80028688), stop_on_entity = at(0x800289c0, 0x80028ae4),
              is_playing = at(0x80028a9c, 0x80028bc0), set_volume = at(0x80028bf4, 0x80028d18), camera_behind_player = at(0x8002b63c, 0x8002b830), placement_get_entity = at(0x8002d414, 0x8002d608),
              trigger_find_object = at(0x8002e37c, 0x8002e590), milo_update = at(0x800312e0, 0x800314fc), particle_xyz = at(0x80037088, 0x800372c8), particle_at_body = at(0x800370bc, 0x800372fc),
              particle_spawn = at(0x800370e4, 0x80037324), request_animation = at(0x80039e00, 0x8003a048), set_animation_script = at(0x80039e24, 0x8003a06c), script_is_class = at(0x8003e098, 0x8003e2e0),
              entity_lists_relink = at(0x8003e240, 0x8003e488), spawn = at(0x8003fb18, 0x8003fcd8), spawn_like = at(0x8003fb4c, 0x8003fd0c), spawn_owned = at(0x8003fd20, 0x8003fee0),
              script_id_at = at(0x80044840, 0x80044a00), section_at_position = at(0x80049658, 0x80049818), light_add = at(0x80049b98, 0x80049d58), model_lights = at(0x8004e8dc, 0x8004ea9c),
              weather_blend = at(0x8004f7bc, 0x8004f97c), weather_create = at(0x8004f9f0, 0x8004fbb0), view_get_top = at(0x800510b4, 0x80051284), object_vs_map = at(0x80057f10, 0x80058108),
              object_vs_objects = at(0x800591bc, 0x800593b4), set_shadow = at(0x8005ece8, 0x8005ef98), marker_position = at(0x8005fbc8, 0x8005fe78), play_music = at(0x80066664, 0x8006693c), rumble = at(0x800688f4, 0x80068bcc);

s32 word(u32 a) { return s32(r32(a)); }
s32 half(u32 a) { return s16(r16(a)); }
s32 byte(u32 a) { return s8(r8(a)); }
void add_to(u32 a, s32 v) { w32(a, plus(r32(a), u32(v))); }
void add_half(u32 a, s32 v) { w16(a, u32(r16(a)) + u32(v)); }
void add_byte(u32 a, s32 v) { w8(a, u32(r8(a)) + u32(v)); }
void set_bits(u32 a, u32 v) { w32(a, r32(a) | v); }
void clear_bits(u32 a, u32 v) { w32(a, r32(a) & ~v); }
bool has(u32 a, u32 bits) { return (r32(a) & bits) != 0; }
s32 left(s32 a, int n) { return s32(u32(a) << n); }
s32 quotient(s32 a, s32 b) { return !b ? (a < 0 ? 1 : -1) : b == -1 ? s32(0u - u32(a)) : a / b; }     // the console divides by zero without a fault
s32 remainder(s32 a, s32 b) { return !b ? a : b == -1 ? 0 : a % b; }
s32 sine(s32 a) { return half(Sines + (u32(a) & 0xfff) * 4) * 4; }      // 16384 for 1.0
s32 cosine(s32 a) { return half(Sines + 2 + (u32(a) & 0xfff) * 4) * 4; }
s32 chance(s32 limit) { return limit ? math::below(math::gameplay_random(), limit) : 0; }             // 0 to limit - 1
s32 distance(u32 a, u32 b) { return math::distance(load_vector(a), load_vector(b)); }
s32 distance_flat(u32 a, u32 b) { return math::distance_flat(load_vector(a), load_vector(b)); }
u32 player_body() { return r32(r32(Player) + BODY); }
void set_scale(u32 body, s32 v) { for (u32 i = 0; i < 6; i += 2) w16(body + SCALE + i, u32(v)); }
void set_radius(u32 body, s32 v) { w32(body + SIZE, (r32(body + SIZE) & 0xffff0003) | (u32(v) & 0x3fff) << 2); }
void stop(u32 body) { store_vector(body + SPEED, {0, 0, 0}); }
void move_by(u32 body, Vector v) { add_to(body, v.x); add_to(body + 4, v.y); add_to(body + 8, v.z); }
void copy_place(u32 to, u32 from) { store_vector(to, load_vector(from)); }
void copy_angles(u32 to, u32 from) { for (u32 i = 0; i < 6; i += 2) w16(to + i, r16(from + i)); }
void finish(u32 e) { set_bits(e, Finished); }
u32 now(u32 e) { return r32(r32(e + SCRIPT) + NOW); }
u32 wanted(u32 e) { return r32(r32(e + SCRIPT) + WANTED); }
void want(u32 e, u32 script) { w32(r32(e + SCRIPT) + WANTED, script); }
constexpr u32 script(u32 n) { return 0x4000000 + n; }

struct StackRoom { u32 a, n; explicit StackRoom(u32 bytes) : n(bytes) { a = cpu->gpr[29] -= n; } ~StackRoom() { cpu->gpr[29] += n; } StackRoom(const StackRoom&) = delete; operator u32() const { return a; } };     // on the game's stack
u32 call(u32 fn, u32 a, u32 b, u32 c, u32 d, u32 e, u32 f = 0, u32 g = 0) {       // more than four arguments: the others are on the stack, which guest() lowers by 0x20
    const u32 more = cpu->gpr[29] - 0x10; w32(more, e); w32(more + 4, f); w32(more + 8, g); return guest(fn, a, b, c, d);
}
void sound(u32 number, u32 e, u32 volume, u32 near, u32 far) { call(play_on_entity, number, e, volume, near, far); }
bool sounding(u32 e, u32 number) { return (guest(is_playing, e, number) & 0xff) != 0; }
u32 effect(Vector p, u32 file, u32 model) { return call(spawn_effect_model, u32(p.x), u32(p.y), u32(p.z), file, model, 0xffffffff, 1); }
u32 object(Vector p, u32 kind) { return call(spawn, u32(p.x), u32(p.y), u32(p.z), 4, kind); }
u32 owned_object(Vector p, u32 kind, u32 owner) { return call(spawn_owned, u32(p.x), u32(p.y), u32(p.z), 4, kind, owner); }
s32 turn_to_player(u32 body, u32 rate) { return s32(guest(turn_yaw_towards, body, player_body(), body, rate)); }
u32 linked(u32 placement, u32 which) { return guest(placement_get_entity, u32(half(placement + LINKS + which * 2))); }
void switch_on(u32 placement) { set_bits(placement + STATE, On); }
bool runs_out(u32 body) { const s32 steps = half(body + COUNT); add_half(body + COUNT, -1); return steps < 1; }
bool shot_ends(u32 body) { return runs_out(body) || half(body + DAMAGE) < 0; }        // below zero: it has hit something
void lob(u32 body, u32 speed, u32 scatter, u32 gravity, u32 drag, u32 leads) { call(lob_at_player, body, speed, scatter, gravity, drag, leads); }

// ---- Used by several levels
template <s32 Damage> void only_damage(u32, u32 body, u32) { w16(body + DAMAGE, u32(Damage)); }
// A monster that throws: which script it follows depends on how far the player is. The two lists of scripts are in the level's own data.
void thrower_starts(u32 e, u32 mind) { if (r32(e) & JustMade) { w8(mind + enemies::MODE, 1); w16(mind + enemies::WAYS, r16(mind + enemies::WAYS) | enemies::LooksFirst); } }
void thrower_chooses(u32 e, u32 body, u32 mind, u32 near, u32 far, u32 near_scripts, u32 far_scripts) {
    if (!guest(staggered_frame, r32(e + PLACEMENT), 10)) call(choose_attack, e, body, mind, near, far, near_scripts, far_scripts);
}
// A person who turns to the player, and talks while certain messages are spoken. The scripts: 2 and 3 waits, 4 begins, 5 and 6 talks.
void talks(u32 e) {
    if (now(e) == script(2) || now(e) == script(3)) want(e, script(4));
    if (wanted(e) == script(5)) want(e, script(6));
}
// A shot that flies straight ahead out of a statue, with sparks behind it. It hits the nearest thing that waits for that.
void statue_shot_flies(u32 body, u32 e) {
    if (r32(e) & JustMade) {
        const s32 back = half(body + HEADING) + 0x800; w16(body + DAMAGE, 5); add_to(body + 8, 0x32000);
        w32(body + SPEED, u32(sine(back) * 4)); w32(body + SPEED + 4, u32(cosine(back) * 4)); add_to(body, sine(back) * 16); add_to(body + 4, cosine(back) * 16);
    }
    if (r32(Tick) & 2) if (const u32 spark = call(particle_xyz, 0x41, r32(body), r32(body + 4), r32(body + 8), u32(half(body + SECTION)))) { w16(spark + 0x46, 8); add_half(spark + 0x44, 0x200); }      // its life and size
}
bool statue_fires(u32 body, s32 down, u32 kind) {
    const u32 shot = object({word(body), word(body + 4), s32(plus(r32(body + 8), u32(-down)))}, kind); if (!shot) return false;
    copy_angles(r32(shot + BODY) + ROLL, body + ROLL); return true;
}

// ---- Fire (block 18)
namespace fire {
constexpr u32 ThrowsNear = at(0x800a0e94, 0x800a122c), ThrowsFar = at(0x800a0f04, 0x800a129c), PlayerAngles = at(0x800a10c4, 0x800a145c);

s32 stepped(s32 speed, s32 goal, s32 step) { if (goal < speed) speed -= step; if (speed < goal) speed += step; return speed; }
s32 pushed(s32 speed, bool down, s32 step, s32 most) { return down ? (speed > -most ? speed - step : speed) : speed < most ? speed + step : speed; }
bool beyond(s32 at_, s32 middle, s32 far) { return magnitude(math::difference(at_, left(middle, 10))) > far; }
void turn_back(u32 speed, u32 goal) { w32(speed, 0u - r32(speed)); w32(goal, 0u - r32(goal)); }

// A cloud of glowing sparks: A is how many, B how far it goes from its place (10 is 128 units; 0: it hangs still). Wanders, and goes for the player when he comes near.
void swarm(u32 e, u32 body, u32) {
    const u32 placement = r32(e + PLACEMENT), goal = r32(e + SCRATCH);
    if (!sounding(e, 0x388)) sound(0x388, e, 255, 0x2000, 0x6000);
    if (r32(e) & JustMade) {
        set_radius(body, 100); w16(body + CENTRE, 0); copy_angles(PlayerAngles, player_body() + ROLL);
        for (s32 i = 0; i < half(placement + A); ++i) guest(particle_at_body, 0x40, body, e);
        w32(body + SPEED, u32(chance(0x3000) - 0x1800)); w32(body + SPEED + 4, u32(chance(0x3000) - 0x1800)); w32(body + SPEED + 8, u32(chance(0x800) - 0x400));
    }
    if (!half(placement + B)) { stop(body); return; }
    w16(body + DAMAGE, 3);
    const s32 range = half(placement + B) * 128 / 10; const u32 target = player_body();
    store_vector(0, {left(word(placement), 10), left(word(placement + 8), 10), left(word(placement + 4), 10)});      // the original measures from address 0, and leaves this there
    if (distance(target, 0) < range && !has(r32(Player) + FLAGS2, CannotBeHurt)) {
        w32(body + SPEED, u32(pushed(word(body + SPEED), word(target) < word(body), 0x1000, 0x4000)));
        w32(body + SPEED + 4, u32(pushed(word(body + SPEED + 4), word(target + 4) < word(body + 4), 0x1000, 0x4000)));
        w32(body + SPEED + 8, u32(pushed(word(body + SPEED + 8), s32(plus(r32(target + 8), 0x21c00)) < word(body + 8), 0x400, 0x1000)));
        return;
    }
    if (beyond(word(body + 8), word(placement + 4), range)) turn_back(body + SPEED + 8, goal + 8);        // the height is compared in fine units: it turns back at nearly every step
    if (chance(250) == 2) { w32(goal, u32(chance(0x4000) - 0x2000)); w32(goal + 4, u32(chance(0x4000) - 0x2000)); w32(goal + 8, u32(chance(0x1000) - 0x800)); }
    for (u32 i = 0; i < 12; i += 4) w32(body + SPEED + i, u32(stepped(word(body + SPEED + i), word(goal + i), i < 8 ? 0x400 : 0x33)));
    const s32 wide = left(half(placement + B), 17) / 10;
    if (beyond(word(body), word(placement), wide)) turn_back(body + SPEED, goal);
    if (beyond(word(body + 4), word(placement + 8), wide)) turn_back(body + SPEED + 4, goal + 4);
}

// The worm that lives in the lava. Scratch words: what it does, steps left. It is made out of sight under its place and looks for the player from there.
enum Worm : u32 { Rises = 0, Listens = 1, Hides = 2, Sinks = 3, Travels = 4 };
constexpr u32 STEPS_LEFT = 4; constexpr s32 FirstLook = 10000;       // in COUNT: it has looked before
Vector at_surface(u32 body, u32 placement) { return {word(body), word(body + 4), left(word(placement + 4), 10)}; }

void worm_rises(u32 e, u32 body, u32 placement, u32 mind) {
    if (word(mind + STEPS_LEFT) > 0) add_to(mind + STEPS_LEFT, -1);
    if (word(body + 8) < left(word(placement + 4), 10)) add_to(body + 8, 0x2800);
    if (half(body + SCALE + 4) < 0x400) add_half(body + SCALE + 4, 0x40);
    w32(body + SPEED, 0); w32(body + SPEED + 4, 0);
    if (wanted(e) == script(3)) {                       // up: spits if it sees the player from its mouth
        add_to(body + 8, 0xa0000); want(e, call(can_see_player, e, body, body, 400, 10) & 0xff ? script(0x1e) : script(0x13)); add_to(body + 8, -0xa0000);
    }
    if (wanted(e) == script(0x13)) { w32(mind, Sinks); w32(mind + STEPS_LEFT, 40); }
}
void worm_listens(u32 e, u32 body, u32 placement, u32 mind) {
    add_to(mind + STEPS_LEFT, -1); if (word(mind + STEPS_LEFT) != -1) return;
    w32(mind + STEPS_LEFT, 5); if (distance(player_body(), body) >= 3500) return;
    w32(mind + STEPS_LEFT, 10); want(e, script(0x18)); guest(set_animation_script, e, 1, 0, 4); set_bits(e, Drawn); w32(mind, Rises);
    const Vector p = at_surface(body, placement); effect(p, 0x1000019, 0x4008032);
    if (const u32 splash = effect(p, 0x100002c, 0x40080d3)) w16(r32(splash + BODY) + HEADING, r16(body + HEADING));
}
void worm_leaves(u32 body, u32 placement, u32 mind) {   // for another spot at most A units from its place
    const s32 steps = word(mind + STEPS_LEFT); w32(mind + STEPS_LEFT, u32(steps - 1)); if (steps > 0) return;
    const s32 way = chance(4096), far = chance(half(placement + A)), x = s32(plus(u32(left(word(placement), 10)), u32(times(sine(way), far)))), y = s32(plus(u32(left(word(placement + 8), 10)), u32(times(cosine(way), far))));
    const s32 across = math::difference(x, word(body)) / 40, along = math::difference(y, word(body + 4)) / 40;
    w32(mind + STEPS_LEFT, 40); w32(mind + 0x10, u32(across)); w32(body + SPEED, u32(across)); w32(mind + 0x14, u32(along)); w32(body + SPEED + 4, u32(along)); w32(mind, Travels);
}
void worm_sinks(u32 e, u32 body, u32 placement, u32 mind) {
    const s32 steps = word(mind + STEPS_LEFT); w32(mind + STEPS_LEFT, u32(steps - 1));
    if (steps < 25) { if (half(body + SCALE + 4) > 80) add_half(body + SCALE + 4, -80); else { w16(body + SCALE + 4, 0); add_to(body + 8, -0x2800); } }
    if (!r32(mind + STEPS_LEFT)) { w32(mind, Hides); clear_bits(e, Drawn); }
    if (r32(mind + STEPS_LEFT) != 20) return;
    const u32 ring = owned_object(at_surface(body, placement), 0x3f, e);
    if (Europe && !ring) return;
    const u32 b = r32(ring + BODY); w16(b + HEADING, r16(placement + PLACED_HEADING)); w16(b + SCALE, 0x200); w16(b + SCALE + 2, 0x200); w16(b + SCALE + 4, 0x533);
    effect(at_surface(body, placement), 0x1000019, 0x4008032);
}
void lava_worm(u32 e, u32 body, u32) {
    const u32 placement = r32(e + PLACEMENT), mind = r32(e + SCRATCH); w32(body + SPEED + 8, 0);
    if (r32(Restarting)) return;
    if (r32(e) & JustMade) { clear_bits(e, Drawn); want(e, script(2)); w32(mind, Hides); w32(mind + STEPS_LEFT, 80); w32(mind + 0x0c, 0x87000); }
    turn_to_player(body, 60);
    switch (r32(mind)) {
    case Rises: worm_rises(e, body, placement, mind); break;
    case Listens: worm_listens(e, body, placement, mind); break;
    case Hides: worm_leaves(body, placement, mind); break;
    case Sinks: worm_sinks(e, body, placement, mind); break;
    case Travels:
        add_to(mind + STEPS_LEFT, -1); if (word(mind + STEPS_LEFT) != -1) break;
        w32(mind, Listens); w32(body + SPEED, 0); w32(body + SPEED + 4, 0); w32(mind + STEPS_LEFT, half(body + COUNT) != FirstLook ? 150 : 80); w16(body + COUNT, FirstLook);
    }
}
// The ring in the lava above the worm: grows, goes with it, and disappears when it comes up
void worm_ring(u32 e, u32 body, u32) {
    const u32 worm = r32(e + OWNER), mind = r32(worm + SCRATCH), from = r32(worm + BODY);
    if (r32(mind) == Travels) { w32(body, r32(from)); w32(body + 4, r32(from + 4)); }
    if (half(body + SCALE) < 0x480) { add_half(body + SCALE, 0x30); add_half(body + SCALE + 2, 0x30); }
    else if (half(body + SCALE + 4) > 0x348) add_half(body + SCALE + 4, -0x20);
    if (r32(mind) == Rises && word(mind + STEPS_LEFT) < 1) finish(e);
}
// What the worm spits, and the puffs of fire behind it
void worm_shot(u32 e, u32 body, u32) {
    if (r32(e) & JustMade) { w16(body + DAMAGE, 4); add_to(body + 8, 0xa0000); lob(body, 125, 200, 0x2000, 400, 0); sound(0x7dd, e, 255, 0x2000, 0x8000); }
    add_half(body + HEADING, 90);
    if (shot_ends(body)) {
        const bool on_ground = byte(body + GROUND) != 0; if (on_ground) add_to(body + 8, -0x19000);
        effect(load_vector(body), 0x1000019, 0x4008033); if (on_ground) add_to(body + 8, -0x19000);
        sound(0x7de, e, 255, 0x2000, 0x8000); guest(stop_on_entity, e, 255, 0x7dd); finish(e);
    }
    if (r32(Tick) & 2) object(load_vector(body), 0x3e);
}
void worm_shot_puff(u32 e, u32 body, u32) {             // its colour goes from pink to dark, red first
    if (r32(e) & JustMade) { w8(body + TINT + 2, 0x18); w8(body + TINT, 0xfa); w8(body + TINT + 1, 0x40); w32(body + SPEED + 8, 0x5000); w16(body + OPACITY, 200); }
    if (runs_out(body)) finish(e);
    add_half(body + OPACITY, -22); for (u32 i = 0; i < 6; i += 2) add_half(body + SCALE + i, -0x60);
    if (r8(body + TINT) > 31) add_byte(body + TINT, -30);
}

// The spirits of fire: monsters that throw, the glow they leave behind, and what they throw
void spirit(u32 e, u32 body, u32 mind) {
    w16(body + DAMAGE, 7); if (r32(e) & JustMade) w16(body + HEALTH, 207); thrower_starts(e, mind);
    const u32 placement = r32(e + PLACEMENT); thrower_chooses(e, body, mind, 500, 3000, ThrowsNear, ThrowsFar);
    if (guest(staggered_frame, placement, 25)) return;
    Vector p = load_vector(body); p.z = s32(plus(u32(p.z), 0x5000)); const u32 glow = object(p, 0x46); if (glow || !Europe) w16(r32(glow + BODY) + HEADING, r16(body + HEADING));
}
void spirit_glow(u32 e, u32 body, u32) {                // cools down: blue and green go first, then it shrinks
    add_half(body + COUNT, -1); if (!r16(body + COUNT)) finish(e);
    for (u32 i = 1; i < 3; ++i) if (r8(body + TINT + i) > 2) add_byte(body + TINT + i, -1);
    if (r8(body + TINT) > 3) { add_byte(body + TINT, -1); return; }
    add_half(body + SCALE + 4, -10); add_half(body + SCALE, -10);
}
void spirit_shot(u32 e, u32 body, u32) {
    if (r32(e) & JustMade) { set_scale(body, 0x133); w16(body + DAMAGE, 4); lob(body, 100, 300, 0x1400, 3000, 0); }
    if (shot_ends(body)) { effect(load_vector(body), 0x1000019, 0x4008033); finish(e); }
}
void weaving_monster(u32 e, u32 body, u32 mind) { w16(body + DAMAGE, 3); if (r32(e) & JustMade) { w8(mind + enemies::WEAVE_SPEED, 50); w16(mind + enemies::WEAVE_WIDTH, 0xcc); } }

// A statue that turns to the player and fires when its trigger tells it to
void statue(u32 e, u32 body, u32) {
    const u32 placement = r32(e + PLACEMENT), wait = r32(e + SCRATCH); if (r32(e) & JustMade) w32(wait, 60);
    turn_to_player(body, 120); if (r32(wait)) add_to(wait, -1);
    if (!has(placement + STATE, On) || r32(wait)) return;
    if (statue_fires(body, 0xf000, 0x51)) sound(0x3a5, e, 255, 0x2000, 0x6800);
    w32(wait, 50); clear_bits(placement + STATE, On);
}
void statue_shot(u32 e, u32 body, u32) { statue_shot_flies(body, e); if (shot_ends(body)) { effect(load_vector(body), 0x1000019, 0x4008033); finish(e); guest(nearest_ahead, e, 11, 1, 0x1000); } }      // what it hit is looked for and not used
}

// ---- Ice (block 19)
namespace ice {
constexpr u32 ThrowsNear = at(0x800a0c8c, 0x800a100c), ThrowsFar = at(0x800a0cfc, 0x800a107c), HuntSpeed = at(0x800a0c88, 0x800a1008), WasSeen = at(0x800a0e48, 0x800a11c8), KeepsPlace = at(0x800a0e4c, 0x800a11cc),
              SnowLight = at(0x800a0b9c, 0x800a0f1c), SnowHeavy = at(0x800a0bb0, 0x800a0f30), SnowStart = at(0x800a0bc4, 0x800a0f44), Snow = at(0x800a0e58, 0x800a11d8);

// The beast that comes out of the ice and hunts the player along a path. What it does is kept in its placement, so that it goes on after a restart.
// A is 1 for the one that only runs past. Scratch words: 0 steps until it runs, 2 unused, 3 steps until it hunts.
enum Beast : u8 { Frozen = 0, RunsPast = 1, Roars = 4, Free = 5, Settles = 7, Hunts = 8, BreaksOut = 9, Stays = 10, Strikes = 11, HasStruck = 12 };
constexpr u32 STEPS_TO_RUN = 0, STEPS_TO_HUNT = 0x0c; constexpr s32 SlowHunt = 0x600, FastRun = 0x6c00;
constexpr u32 PutBack = 0x10, StaysPut = 0x20;          // more bits of the placement's STATE

void beast_put_back(u32 e, u32 body, u32 placement, u32 route, u32 scratch) {         // to its place on the path, to begin the hunt again
    if (!r32(KeepsPlace)) if (const u32 other = linked(placement, 0)) { const u32 p = r32(other + PLACEMENT); w8(p + USED, 0); w32(p + STATE, 0); finish(other); set_bits(other + FLAGS2, 0x1000); }
    w16(body + OPACITY, 255); set_scale(body, 0x400); w32(e, (r32(e) & ~0x20008u) | Drawn); w32(scratch + STEPS_TO_HUNT, 30); want(e, script(0x14)); w32(KeepsPlace, 0);
    w16(e + LISTED, r16(e + LISTED) | 0x40); guest(entity_lists_relink, e);
    copy_place(body, route); w16(body + HEADING, u32(-1798)); w8(placement + USED, Roars); w32(HuntSpeed, SlowHunt); clear_bits(placement + STATE, PutBack | On);
}
// False: that is all for this step
bool beast_starts(u32 e, u32 body, u32 mind, u32 placement, u32 route, u32 scratch) {
    w32(HuntSpeed, SlowHunt); guest(set_shadow, body, 0x20002bf, 0xc00); w32(route + ARRIVES, 0xc800); w32(KeepsPlace, 0); w32(WasSeen, 0); set_bits(route + ROUTE_FLAGS, Flat);
    if (r8(placement + USED)) {
        { const StackRoom more(0x10); call(path_project_position, route, body, body, more, more + 4, more + 8, e); }
        copy_place(route, body); w32(WasSeen, 1); set_bits(placement + STATE, PutBack); return false;
    }
    want(e, script(3)); w32(scratch + STEPS_TO_HUNT, 30);
    if (half(placement + A) == 1) { w16(body + DAMAGE, 100); w32(scratch + 8, 0); w8(placement + USED, Frozen); w32(route + ROUTE_SPEED, FastRun); w32(route + SHARPEST, 30); clear_bits(e, 0x20088); }
    else { w16(body + DAMAGE, 10); w16(mind + enemies::WAYS, r16(mind + enemies::WAYS) | enemies::BackAndForth); w8(placement + USED, Free); w32(route + ROUTE_SPEED, SlowHunt); w32(route + SHARPEST, 10); }
    clear_bits(placement + STATE, On); return true;
}
void beast_runs_past(u32 e, u32 body, u32 placement, u32 route) {
    if (word(route + ROUTE_SPEED) > FastRun) add_to(route + ROUTE_SPEED, -0x1400);
    if (now(e) != script(0x11)) want(e, script(9));
    clear_bits(placement + STATE, On);
    if (now(e) != script(9) && now(e) != script(0x11)) return;
    guest(path_follow_update, route, e); w32(body, r32(route)); w32(body + 4, r32(route + 4)); copy_angles(body + ROLL, route + ANGLES);
}
void beast_roars(u32 e, u32 body, u32 placement, u32 route, u32 scratch) {
    w32(body + SPEED, 0); w32(body + SPEED + 4, 0); copy_place(body, route); if (now(e) == script(0x14)) w16(route + EVENT, 0);
    if (has(placement + STATE, On)) {
        add_to(scratch + STEPS_TO_HUNT, -1); const s32 steps = word(scratch + STEPS_TO_HUNT);
        if (steps < -1) {
            if (now(e) != script(4)) { want(e, script(4)); guest(request_animation, e, 1); return; }
            if (steps >= -50) return;
            call(play_music, r32(r32(LevelFile) + 8), 3, 255, 0, 1); w8(placement + USED, Hunts); clear_bits(placement + STATE, On); w16(route + EVENT, 0); return;
        }
    }
    if (now(e) != script(0x15) && !chance(100)) want(e, script(0x15));
}
// Runs along the path, a little beside it to where the player is, or straight at him while its trigger is not on. Faster when it has fallen behind, but only while nothing covers the picture's top.
void beast_hunts(u32 e, u32 body, u32 placement, u32 route) {
    if (now(e) != script(8)) { want(e, script(8)); return; }
    const u32 target = player_body(); const StackRoom on_path(0x20); const u32 heading = on_path + 0x10; call(path_project_position, route, body, on_path, heading, on_path + 0x14, on_path + 0x18, e);
    auto part = [](s32 of, s32 speed) { return times(of, speed) >> 10; };
    if (has(placement + STATE, On)) {
        const s32 ahead = word(heading), speed = word(HuntSpeed), beside = distance_flat(on_path, body) / 2; w16(body + HEADING, u32(ahead));
        w32(body + SPEED, plus(u32(-part(sine(ahead), speed)), u32(part(sine(ahead - 1024), beside)))); w32(body + SPEED + 4, plus(u32(-part(cosine(ahead), speed)), u32(part(cosine(ahead - 1024), beside))));
    } else {
        turn_to_player(body, 0x200); const s32 way = r16(body + HEADING), speed = word(HuntSpeed);
        add_to(body, -part(sine(way), speed)); add_to(body + 4, -part(cosine(way), speed)); w32(body + 8, r32(on_path + 8));
    }
    const s32 away = distance(body, target);
    if (away < 350) { w16(e + LISTED, r16(e + LISTED) & 0xffbf); guest(entity_lists_relink, e); w8(placement + USED, Strikes); }
    else w32(HuntSpeed, u32(away < 1501 || guest(view_get_top, LevelView) ? SlowHunt : away * 16 - 0x5627));
}
void beast_strikes(u32 e, u32 body, u32 placement) {
    guest(turn_yaw_pitch_towards, body, player_body(), body, 0xcc); const u32 is = now(e);
    if (is == script(8) || is == script(9) || is == script(0x11)) { want(e, script(0x18)); guest(request_animation, e, 1); return; }
    if (is == script(3)) return;
    want(e, script(3));
    if (half(PlayerHealth) && !(guest(script_is_class, now(r32(Player)), 14) & 0xff)) { w32(Restarts, 1); guest(damage_player, 10, r32(Player), 0, 0); }
    w8(placement + USED, HasStruck);
}
void beast(u32 e, u32 body, u32 mind) {
    const u32 placement = r32(e + PLACEMENT), route = r32(e + ROUTE), scratch = r32(e + SCRATCH);
    if (half(body + SCALE) < 100) { w32(KeepsPlace, 1); set_bits(placement + STATE, PutBack); }
    if (has(placement + STATE, PutBack)) beast_put_back(e, body, placement, route, scratch);
    if (has(placement + STATE, StaysPut)) { w8(placement + USED, Stays); clear_bits(placement + STATE, StaysPut); }
    if (r32(e) & JustMade) if (!beast_starts(e, body, mind, placement, route, scratch)) return;
    if (r32(Restarted)) {
        const bool again = r8(placement + USED) != 0; if (again) w32(KeepsPlace, byte(Checkpoint) == 6 || byte(Checkpoint) == 8);
        w32(Restarted, 0); if (again) { set_bits(placement + STATE, PutBack); return; }
    }
    if (r32(body + HIT_BY) && half(placement + A) != 1) { clear_bits(e, 0x20000); w8(placement + USED, Hunts); want(e, script(8)); w32(route + ROUTE_SPEED, SlowHunt); w32(body + HIT_BY, 0); }
    if (half(route + EVENT) == 5 && !r32(WasSeen)) { w8(placement + USED, Roars); want(e, script(0x14)); w32(route + ROUTE_SPEED, FastRun); w32(scratch + STEPS_TO_HUNT, 30); w32(WasSeen, 1); }
    switch (r8(placement + USED)) {
    case Frozen:
        stop(body); copy_place(body, route); if (!has(placement + STATE, On)) break;
        clear_bits(placement + STATE, On); w8(placement + USED, BreaksOut); w32(scratch + STEPS_TO_RUN, 14); want(e, now(e) == script(0x13) ? script(9) : script(0x13)); set_bits(e, Drawn); break;
    case BreaksOut:
        stop(body); copy_place(body, route); add_to(scratch + STEPS_TO_RUN, -1); if (word(scratch + STEPS_TO_RUN) < -1) { w32(scratch + STEPS_TO_RUN, 30); w8(placement + USED, RunsPast); } break;
    case RunsPast: beast_runs_past(e, body, placement, route); break;
    case Roars: beast_roars(e, body, placement, route, scratch); break;
    case Settles:
        if (now(e) == script(8)) want(e, script(0x18)); else if (now(e) != script(3)) want(e, script(3));
        else { w8(placement + USED, Free); set_bits(e, 0x20000); w16(mind + enemies::WAYS, r16(mind + enemies::WAYS) | enemies::BackAndForth); }
        break;
    case Hunts: beast_hunts(e, body, placement, route); break;
    case Strikes: beast_strikes(e, body, placement); break;
    }
}

void thrower(u32 e, u32 body, u32 mind) { w16(body + DAMAGE, 7); if (r32(e) & JustMade) w16(body + HEALTH, 207); thrower_starts(e, mind); thrower_chooses(e, body, mind, 600, 5000, ThrowsNear, ThrowsFar); }
void ice_ball(u32 e, u32 body, u32) {                   // jumps up again three times
    const u32 jumps = r32(e + SCRATCH);
    if (r32(e) & JustMade) { w16(body + DAMAGE, 4); w8(body + MATERIAL, 5); w8(body + MATERIAL + 1, 5); lob(body, 160, 400, 0x1400, 5000, 1); w32(jumps, 3); }
    add_half(body + PITCH, -230); if (!shot_ends(body)) return;
    if (now(r32(Player)) != script(0x13) && r8(body + GROUND) && r32(jumps)) { w16(body + DAMAGE, 10); w32(body + SPEED + 8, 0x6c00); add_to(jumps, -1); return; }
    effect(load_vector(body), 0x100003c, 0x400803c); finish(e);
}
// Three things in one, by A: 1 turns to the player, 2 starts the falling snow, all others make it now heavier, now lighter
void snow_and_watcher(u32 e, u32 body, u32) {
    const s32 what = half(r32(e + PLACEMENT) + A);
    if (what == 1) { if (r32(e) & JustMade) set_bits(e, Drawn); turn_to_player(body, 240); return; }
    if (what == 2) { if (r32(e) & JustMade) { guest(weather_create, Snow, SnowStart); w16(Snow + 0x2e, 4); copy_place(Snow + 0x20, body); w16(Snow + 0x2c, r16(body + SECTION)); } return; }
    const s32 heavy = (cosine(s32(r32(Tick) & 0x1ff) * 8) >> 4) + 0x200; guest(weather_blend, SnowLight, SnowHeavy, u32(heavy < 0 ? 0 : heavy > 0x400 ? 0x400 : heavy), WeatherSettings);
}
// Ice that shakes when a boomerang hits it, and that a flare melts for good
void frozen_thing(u32 e, u32 body, u32) {
    const u32 placement = r32(e + PLACEMENT); const StackRoom from(8); w32(from, 0);
    if (r32(e) & JustMade && r8(placement + USED)) { want(e, half(placement + A) ? script(0x8149) : script(0x813b)); guest(set_animation_script, e, 1, 1, 4); }
    if (now(e) != script(0x8130)) return;
    static constexpr struct { u32 within, kind; } boomerangs[] = {{500, 6}, {500, 0x21}, {800, 0x20}};
    for (auto& b : boomerangs) if (guest(trigger_find_object, body, b.within, from, b.kind)) want(e, script(0x812f));
    if (guest(trigger_find_object, body, 700, from, 0x19)) { want(e, half(placement + A) ? script(0x8148) : script(0x8131)); guest(set_animation_script, e, 1, 1, 4); w8(placement + USED, 1); }
}
void charging_monster(u32 e, u32 body, u32 mind) {      // runs when the player is ahead of it and not too near, walks otherwise
    w16(body + DAMAGE, 5); if (guest(staggered_frame, r32(e + PLACEMENT), 10)) return;
    const u32 target = player_body(); const s32 away = distance_flat(body, target);
    const s32 to = s16(math::angle_of(math::difference(word(body), word(target)) >> 10, math::difference(word(body + 4), word(target + 4)) >> 10)), off = magnitude(left(to - half(body + HEADING), 20) >> 20);
    const bool runs = away > 400 && away < word(mind + enemies::SIGHT) && half(mind + enemies::STATE) == s32(enemies::Chase) && off <= 112;
    w32(mind + enemies::POWER, runs ? 0x5c00 : 0x3c00); w16(mind + enemies::TURN_RATE, runs ? 10 : 204); w32(mind + enemies::RUN, runs ? script(8) : script(7)); w16(mind + enemies::SLOWS, runs ? 0x66 : 0x200);
}
void shielding_monster(u32 e, u32 body, u32) {          // covers itself while something the player threw is in the air; nothing aims at it then
    w16(body + DAMAGE, 6); bool covers = false;
    if (now(e) != script(0x19) && wanted(e) != script(0x19) && !guest(staggered_frame, r32(e + PLACEMENT), 10))
        for (u32 m = r32(Missiles); m && !covers; m = r32(m + NEXT + Movable * 8)) covers = r32(m + OWNER) == r32(Player);
    if (covers) want(e, script(0x14));
    if (now(e) == script(0x14)) set_bits(e + FLAGS2, NotATarget); else clear_bits(e + FLAGS2, NotATarget);
}
}

// ---- Cove (block 21): the digger Milo drives, forwards along its path and later freely, pushing rocks out of the way
namespace cove {
constexpr u32 HideSteps = at(0x800a130c, 0x800a175c), Driving = at(0x800a1380, 0x800a17d0), Returns = Driving + 4, KeptBones = Driving + 8, Turned = at(0x800a1408, 0x800a1858), Bumpers = Turned + 0x28, BumperBodies = Turned + 0x30,
              TakenAt = Turned + 0x40, PushSteps = Turned + 0x4c, FollowsPath = Turned + 0x50, Forwards = Turned + 0x54, KeptPlace = Turned + 0x58, KeptAngles = Turned + 0x64, KeptScratch = Turned + 0x70, KeptRoute = Turned + 0x90,
              BumperPlaces = at(0x8009e604, 0x8009ea3c), DiggerStarted = at(0x80098f8c, 0x8009930c);       // the last one goes into a saved game
constexpr u32 SPEED_NOW = 0, SMOKE_CHANCE = 4, GRIND_VOLUME = 8, SCRATCH_BYTES = 0x20;                     // its scratch words
constexpr u32 SHAKE_LEFT = 0x4c, SHAKE_STEPS = 0x50, SHAKE_SIZE = 0x54, SHAKE_RAMP = 0x58, CAMERA_MODE = 0x69;              // of the player's control
constexpr u32 IdleSound = 0x34a, DriveSound = 0x349, GrindSound = 0x34c, SeatMarker = 0x7000017, PipeMarkerA = 0x7000019, PipeMarkerB = 0x700001a;
enum : u32 { ButtonGo = 0x1000, ButtonBack = 0x4000, NoControl = 1, Paused = 0x10, KeepsFar = 0x8000000, NewBones = 0x4000 };
constexpr s32 MostSpeed = 0xe00, MostBack = -0x600, SpeedStep = 0x66, FrontReach = 350, BackReach = 400, MostTurn = 341;    // MostTurn: away from the path
enum { FrontBumper = 0, BackBumper = 1 };

struct Digger { u32 e, body, placement, route, scratch, player, control, bones; s32 speed() const { return word(scratch + SPEED_NOW); } void speed(s32 v) const { w32(scratch + SPEED_NOW, u32(v)); } };

void hum(u32 e, u32 number) { if (!sounding(e, number)) sound(number, e, 0, 0x7d000, 0x96000); }
void shake(u32 control) { w32(control + SHAKE_LEFT, 20); w32(control + SHAKE_STEPS, 20); w32(control + SHAKE_SIZE, 10); w32(control + SHAKE_RAMP, 10); }
void camera_behind() { guest(camera_behind_player, 4); w32(CameraPitch, 0x6000000); w32(CameraDistance, 796); w32(CameraHeight, 853); }
void seat_player(const Digger& d) { copy_angles(d.player + ROLL, d.body + ROLL); copy_place(d.player, d.body); }
Vector bumper_place(const Digger& d, u32 which) {
    const Vector v = math::rotate_by_pitch_yaw(math::load_angles(d.body + ROLL), load_vector(BumperPlaces + which * 12));
    return {s32(plus(r32(d.body), u32(left(v.x, 10)))), s32(plus(r32(d.body + 4), u32(left(v.y, 10)))), 0};
}

// The player came back to a checkpoint while he was driving: as it was when he took the digger
void restore(const Digger& d) {
    move(d.scratch, KeptScratch, SCRATCH_BYTES); move(d.route, KeptRoute, 100); copy_place(d.body, KeptPlace); copy_angles(d.body + ROLL, KeptAngles);
    w32(FollowsPath, 1); w16(PushSteps, 0); w32(Forwards, 0); seat_player(d); set_bits(d.e, KeepsFar);
    camera_behind(); call(play_music, r32(r32(LevelFile) + 8), 1, 255, 0, 1); w32(Returns, 0);
}
void keep(const Digger& d) {
    set_bits(d.e, KeepsFar); copy_place(TakenAt, d.body); w32(Driving, 1); w8(Checkpoint, 0); w16(d.player + HEADING, r16(d.body + HEADING));
    move(KeptRoute, d.route, 100); move(KeptScratch, d.scratch, SCRATCH_BYTES); copy_angles(KeptAngles, d.body + ROLL); copy_place(KeptPlace, d.body);
}
// False: that is all for this step
bool begins(const Digger& d) {
    clear_bits(d.e, KeepsFar); w8(HideSteps, 0); if (r32(DiggerStarted)) w8(d.placement + USED, 1);
    for (u32 i = 0; i < 2; ++i) if (const u32 bumper = guest(spawn_like, d.body, 4, 0x77)) {      // invisible balls in front and behind that bump into things
        const u32 b = r32(bumper + BODY); w16(b + DAMAGE, 300); set_radius(b, 200); w32(Bumpers + i * 4, bumper); w32(BumperBodies + i * 4, b);
        const Vector p = bumper_place(d, i); w32(b, u32(p.x)); w32(b + 4, u32(p.y));
    }
    for (u32 i = 0; i < 36; i += 4) w32(Turned + i, 0);
    if (r32(Driving)) { w32(Returns, 1); seat_player(d); return false; }
    w16(PushSteps, 0); w32(FollowsPath, 1); d.speed(0); w32(d.scratch + GRIND_VOLUME, 0); w32(Driving, 0); w32(Forwards, 0); return true;
}
void smokes(const Digger& d, u32 marker) {
    const StackRoom p(0x10); if (guest(marker_position, d.e, marker, p, 8) != marker) return;
    const u32 smoke = guest(particle_spawn, 0x29, p, 0xffffffff, 0); if (smoke || !Europe) w16(smoke + 0x44, u32(d.speed() / 4));          // its size
}
// The turning parts are bones 1 to 3. Where they started is in KeptBones, how far each has turned in Turned: 12 bytes each, the sixth half of the last two moves a bone up. That stays 0.
void turn_bone(const Digger& d, u32 bone, u32 how, u32 angle, u32 up) { w16(d.bones + bone * 32 + angle, r16(KeptBones + bone * 32 + angle) - r16(Turned + how + angle - 0x0c)); w32(d.bones + bone * 32 + 8, plus(r32(KeptBones + bone * 32 + 8), u32(half(Turned + up)))); }
void engine_runs(const Digger& d, u32 idle_volume) {
    guest(model_lights, d.e, 0); guest(set_volume, d.e, idle_volume, IdleSound);
    add_half(Turned, -(s32(plus(u32(d.speed()), 0x1000)) / 204)); turn_bone(d, 1, 0, 0x0c, 0x16); turn_bone(d, 1, 0, 0x10, 0x16);
    w32(d.scratch + SMOKE_CHANCE, u32(6 - (d.speed() >> 10)));
    if (!chance(word(d.scratch + SMOKE_CHANCE))) smokes(d, PipeMarkerA);
    if (!chance(word(d.scratch + SMOKE_CHANCE))) smokes(d, PipeMarkerB);
}
void stands(const Digger& d, u32 idle_volume) {
    const u32 player = r32(Player);
    if (has(player + FLAGS2, CannotBeHurt)) { if (byte(HideSteps)) add_byte(HideSteps, -1); else { set_bits(d.e, Drawn); clear_bits(player + FLAGS2, CannotBeHurt); } }
    if (has(d.e, NewBones)) {
        clear_bits(d.e, NewBones);
        for (u32 i = 0; i < 128; i += 32) { w16(KeptBones + i + 0x0c, r16(d.bones + i + 0x0c)); w16(KeptBones + i + 0x0e, r16(d.bones + i + 0x0e)); w32(KeptBones + i + 8, r32(d.bones + i + 8)); }
    }
    if (r8(d.placement + USED)) engine_runs(d, idle_volume);
}
void tracks_turn(const Digger& d) {                     // the track on the outside of a bend faster; pushing the stick turns one of them back
    const s32 stick = half(StickAcross), slow = -(d.speed() / 100), fast = d.speed() / 50;
    add_half(Turned + 0x0e, stick < 0 ? fast : slow); add_half(Turned + 0x1a, stick > 0 ? fast : slow);
    turn_bone(d, 2, 0x0c, 0x0e, 0x16); turn_bone(d, 2, 0x0c, 0x0c, 0x16); turn_bone(d, 3, 0x18, 0x0e, 0x22); turn_bone(d, 3, 0x18, 0x0c, 0x22);
}
void lurch(u32 e) { const s32 n = chance(30); sound(n >= 20 ? 0x354 : n < 10 ? 0x352 : 0x353, e, 255, 0xf000, 0x32000); }
// A trigger pulled part of the way asks for that part of the top speed; above it the digger rolls out as if let go. Pulled all the way, or with a button, it is the original's.
void throttle(const Digger& d) {                        // no way back while it follows its path
    const bool lives = half(PlayerHealth) > 0; const s32 go = controls::push(controls::Go), back = controls::push(controls::Brake);
    if (has(Held, ButtonGo) && lives) {
        const s32 most = MostSpeed * go / 256; if (go < 256 && d.speed() > most) return d.speed(std::max(most, times(d.speed(), 993) >> 10));
        if (d.speed() >= most) return;
        d.speed(go < 256 ? std::min(d.speed() + SpeedStep, most) : d.speed() + SpeedStep); if (!r32(Forwards)) lurch(d.e); w32(Forwards, 1); return;
    }
    if (!r32(FollowsPath) && has(Held, ButtonBack) && lives && d.speed() > MostBack * back / 256) { d.speed(d.speed() - SpeedStep); if (r32(Forwards)) lurch(d.e); w32(Forwards, 0); }
    d.speed(times(d.speed(), 993) >> 10);
}
void hits_things(const Digger& d, bool on) {            // list 10: what can hurt monsters. Only while it moves
    auto put = [on](u32 e) { w16(e + LISTED, on ? r16(e + LISTED) | 0x400 : r16(e + LISTED) & 0xfbff); guest(entity_lists_relink, e); };
    put(d.e); for (u32 i = 0; i < 8; i += 4) put(r32(Bumpers + i));
}
void steers(const Digger& d, s32 path_heading) {
    if (magnitude(d.speed()) > 0x400) add_half(d.body + HEADING, half(StickAcross) / (d.speed() >> 10));
    const s32 off = r32(FollowsPath) ? left(half(d.body + HEADING) - path_heading, 20) >> 20 : 0;
    if (off < -MostTurn) add_half(d.body + HEADING, -(off + MostTurn)); if (off > MostTurn) add_half(d.body + HEADING, -(off - MostTurn));
}
void moves(const Digger& d) {
    const s32 heading = half(d.body + HEADING), level = cosine(half(d.body + PITCH)); w16(d.player + HEADING, u32(heading));
    auto along = [&](s32 way) { return times(times(-way, level) >> 14, d.speed()) >> 10; };
    const Vector v{along(sine(heading)), along(cosine(heading)), 0}; store_vector(d.body + SPEED, v); move_by(d.body, v);
    store_vector(d.player, {word(d.body), word(d.body + 4), s32(plus(r32(d.body + 8), u32(-0xc800)))});
}
// A bumper that cannot go where it belongs turns the digger, and when it leads, pushes the digger away from what is in its way
void bumper_hits(const Digger& d, u32 which, u32 b) {
    if (!sounding(d.e, 0x34d) && !sounding(d.e, 0x34e)) sound(chance(100) < 50 ? 0x34d : 0x34e, d.e, 255, 0xf000, 0x32000);
    guest(turn_yaw_towards, d.body, b, d.body, 0x400); const s32 turn = half(d.body + TURN) % 4096;
    if (d.speed() > 0 && which == BackBumper) add_half(d.body + HEADING, turn); else if (which == FrontBumper && d.speed() < 0) add_half(d.body + HEADING, turn - 0x800);
    w16(d.body + TURN, 0);
    const s32 away = distance_flat(b, d.body) - (which == FrontBumper ? FrontReach : BackReach), sign = which == FrontBumper ? 1 : -1;
    if (!away || (which == FrontBumper ? d.speed() >= 0 : d.speed() <= 0)) return;
    const s32 heading = half(d.body + HEADING); add_to(d.body, (times(sine(heading), away) >> 4) * sign); add_to(d.body + 4, (times(cosine(heading), away) >> 4) * sign);
}
void bumpers_follow(const Digger& d) {
    w16(d.e + LISTED, r16(d.e + LISTED) & 0xffbf); guest(entity_lists_relink, d.e);     // it must not bump into itself
    for (u32 i = 0; i < 2; ++i) {
        const u32 b = r32(BumperBodies + i * 4), bumper = Bumpers + i * 4; const Vector p = bumper_place(d, i); store_vector(b, {p.x, p.y, word(d.body + 8)});
        w16(b + SECTION, guest(section_at_position, b, 0)); guest(object_vs_map, r32(bumper)); guest(object_vs_objects, r32(bumper), b);
        if (magnitude(math::difference(p.x, word(b))) > 0x400 || magnitude(math::difference(p.y, word(b + 4))) > 0x400) bumper_hits(d, i, b);
    }
    w16(d.e + LISTED, r16(d.e + LISTED) | 0x40); guest(entity_lists_relink, d.e);
}
bool is_rock(u32 e) { return r8(e + SIDE) == 4 && (r8(e + KIND) == 12 || r8(e + KIND) == 15); }
void step_back(const Digger& d) { d.speed(0); move_by(d.body, {s32(0u - r32(d.body + SPEED)), s32(0u - r32(d.body + SPEED + 4)), s32(0u - r32(d.body + SPEED + 8))}); }
void grinds(const Digger& d) {                          // the drill is at the back bumper's end, where it goes forwards. After 181 steps the rock gives way
    const u32 b = r32(BumperBodies + BackBumper * 4), rock = r32(b + enemies::TOUCHES), volume = d.scratch + GRIND_VOLUME;
    if (!rock) { if (word(volume) > 0) add_to(volume, -0x33); guest(set_volume, d.e, r32(volume), GrindSound); return; }
    const u32 rock_placement = r32(rock + PLACEMENT); if (!is_rock(rock)) return;
    if (word(volume) < 255) add_to(volume, 0x33);
    guest(set_volume, d.e, r32(volume), GrindSound); if (r32(Steps) % 5 == 0) owned_object(load_vector(b), 0x7b, d.e);
    if (d.speed() > 0) step_back(d);
    guest(rumble, 0, 1, 500, d.body); if (r32(Steps) % 20 == 0) shake(d.control);
    const s32 steps = half(PushSteps); w16(PushSteps, u32(steps + 1)); if (steps > 180) { w16(PushSteps, 0); switch_on(rock_placement); }
    w32(r32(BumperBodies + BackBumper * 4) + enemies::TOUCHES, 0);
}
void drives(const Digger& d) {
    const StackRoom on_path(0x20); const u32 heading = on_path + 0x10; call(path_project_position, d.route, d.body, on_path, heading, on_path + 0x14, on_path + 0x18, d.e);
    if (half(d.route + EVENT) == 12) w32(FollowsPath, 0);          // the end of the path: from here on he drives where he likes
    throttle(d); hits_things(d, u32(d.speed()) + SpeedStep >= u32(SpeedStep) * 2 + 1); steers(d, word(heading)); moves(d); bumpers_follow(d); grinds(d);
    const u32 front = r32(BumperBodies), rock = r32(front + enemies::TOUCHES); if (rock && is_rock(rock)) { if (d.speed() < 0) step_back(d); w32(r32(BumperBodies) + enemies::TOUCHES, 0); }
}
void digger(u32 e, u32 body, u32) {
    const u32 player = r32(Player); const Digger d{e, body, r32(e + PLACEMENT), r32(e + ROUTE), r32(e + SCRATCH), r32(player + BODY), r32(player + CONTROL), r32(body + SKELETON) + 8};
    w16(body + SECTION, r16(d.player + SECTION));
    const s32 loud = left(times(magnitude(d.speed()), 255), 10) / MostSpeed >> 10; const u32 drive_volume = loud < 256 ? u32(loud) & 255 : 255; u32 idle_volume = 255 - drive_volume;
    for (u32 number : {IdleSound, DriveSound, GrindSound}) hum(e, number);
    if (!d.route) return;                               // the original stops here for ever
    if (r32(Returns)) restore(d);
    if (r32(e) & JustMade) { if (!begins(d)) return; } else stands(d, idle_volume);
    if (r32(Driving)) {
        if (byte(d.control + CAMERA_MODE) != 4) camera_behind();
        tracks_turn(d); if (!has(GameFlags, NoControl)) drives(d);
        w32(body + SPEED, 0); w32(body + SPEED + 4, 0);
        if ((r32(GameFlags) & (NoControl | Paused)) == NoControl) { idle_volume = 0; d.speed(times(d.speed(), 1003) >> 10); }
        guest(set_volume, e, idle_volume, IdleSound); guest(set_volume, e, drive_volume, DriveSound);
    } else if (r8(d.placement + USED)) {
        const StackRoom seat(0x10); if (guest(marker_position, e, SeatMarker, seat, 8) != SeatMarker) return;      // the original stops here for ever
        if (distance(d.player, seat) < 102) { seat_player(d); camera_behind(); }
    }
    if (!has(d.placement + STATE, On)) return;
    if (!r8(d.placement + USED)) { w8(d.placement + USED, 1); w32(DiggerStarted, 1); sound(0x347, e, 255, 0x7d000, 0x96000); guest(rumble, 0, 20, 500, body); shake(d.control); } else keep(d);
    clear_bits(d.placement + STATE, On);
}
void rock_chip(u32 e, u32 body, u32) { if (const u32 from = r32(e + OWNER)) w16(body + HEADING, r16(r32(from + BODY) + HEADING)); add_half(body + COUNT, -1); if (!r16(body + COUNT)) finish(e); }
void level_starts(u32, u32, u32) { w32(Driving, 0); }
void player_update(u32 e, u32, u32) {                   // the player is not seen and does nothing of his own while he drives
    if (r32(e) & JustMade && r32(Driving)) w32(Returns, 1);
    if (r32(Driving)) { if (r32(e) & Drawn) clear_bits(e, Drawn); return; }
    if (!(r32(e) & Drawn)) set_bits(e, Drawn);
    guest(milo_update, e);
}
}

// ---- Inner City (block 23)
namespace inner_city {
constexpr u32 ThrowsNear = at(0x800a0c28, 0x800a0fa8), ThrowsFar = at(0x800a0c94, 0x800a1014);
// The puzzle: a light jumps about over sixteen stones and stays over one; all the others fall. Four times, then the doors at its links open.
constexpr u32 Chosen = at(0x800a0c0c, 0x800a0f8c), Time = Chosen + 4, Round = Chosen + 8, LastChoice = Chosen + 0x0c, Begun = Chosen + 0x10, Jumping = Chosen + 0x14, HitSounds = Chosen + 0x18,
              Stones = at(0x800a0d18, 0x800a1098), Light = Stones + 0x40, LightEnds = Stones + 0x50, JumpTo = Stones + 0x60, LightAt = Stones + 0x70, JumpFrom = Stones + 0x80, Unused = Stones + 0x8c;
constexpr u32 FALLEN = 0x79, PHASE = 0x7a;              // in its body: how many stones have not come back, and what goes on
enum Phase : u8 { Waits = 0, LightJumps = 1, LightSettles = 2 };
constexpr s32 StoneCount = 16, Rounds = 4, StoneApart = 0x114400;

Vector over_stone(s32 i) { Vector p = load_vector(r32(r32(Stones + u32(i) * 4) + BODY)); p.z = s32(plus(u32(p.z), 0x19000)); return p; }
void light_nears(u32 goal, u32 from, s32 steps) { for (u32 i = 0; i < 12; i += 4) add_to(LightAt + i, quotient(math::difference(word(goal + i), word(from + i)), steps)); }
void doors(const u32 link[4], bool open) { w16(link[0] + C, open); w16(link[1] + C, open); }            // two show it, the other two are told
void tell(const u32 link[4]) { switch_on(link[2]); switch_on(link[3]); }

void puzzle_starts(u32 e, u32 body, u32 placement, const u32 link[4]) {
    if (r32(Begun)) { w32(Time, 0); w32(Round, 0); doors(link, true); w32(Begun, 0); w32(Light, 0); clear_bits(placement + STATE, On); }
    w8(body + PHASE, Waits); w8(body + FALLEN, 0);
    for (s32 i = 0; i < StoneCount; ++i) w32(Stones + u32(i) * 4, owned_object({s32(plus(r32(body), u32(i / 4 * -StoneApart))), s32(plus(r32(body + 4), u32(i % 4 * StoneApart))), word(body + 8)}, 0x79, e));
}
void round_starts(u32 body, const u32 link[4]) {
    doors(link, false); if (!r32(Begun)) { tell(link); w32(Begun, 1); }
    w32(Time, 0); if (word(Round) < 3) w32(Chosen, u32(chance(StoneCount))); else { w32(Chosen, r32(LastChoice)); w32(LastChoice, 10u - r32(LastChoice)); }
    store_vector(LightEnds, over_stone(word(Chosen))); w8(body + PHASE, LightJumps);
}
void light_jumps(u32 e, u32 body) {                     // faster in each round
    if (remainder(word(Time), 9 - word(Round)) == 0) {
        const s32 next = chance(StoneCount);
        if (r32(Jumping)) { copy_place(JumpFrom, JumpTo); copy_place(LightAt, JumpTo); }
        else { if (!r32(Round)) { copy_place(LightAt, r32(r32(Stones + u32(next) * 4) + BODY)); copy_place(JumpFrom, LightAt); } w32(Jumping, 1); }
        store_vector(JumpTo, over_stone(next));
    }
    light_nears(JumpTo, JumpFrom, 8 - word(Round));
    if (!r32(Light)) { const u32 light = owned_object(load_vector(LightAt), 0x83, e); w32(Light, light); if (light) sound(0x54b, light, 0xb4, 0x1400, 0xb400); }
    if (word(Time) > 150) w8(body + PHASE, LightSettles);
}
void light_settles(u32 e, u32 body, u32 placement, const u32 link[4]) {
    w32(Jumping, 0); if (r32(Time) == 230) sound(0x548, e, 255, 0x7800, 0x1e000);
    copy_place(JumpFrom, LightAt); light_nears(LightEnds, LightAt, 10); if (word(Time) <= 250) return;
    w8(body + FALLEN, StoneCount - 1); sound(0x549, e, 255, 0x7800, 0x1e000);
    for (s32 i = 0; i < StoneCount; ++i) if (i != word(Chosen)) { const u32 b = r32(r32(Stones + u32(i) * 4) + BODY); w32(b + SPEED + 8, u32((chance(30) + 30) * -0x400)); }
    add_to(Round, 1);
    if (r32(Round) == Rounds) {
        tell(link); w32(Time, 0); w32(Round, 0); doors(link, true); w32(Begun, 0); clear_bits(placement + STATE, On);
        if (const u32 light = r32(Light)) { guest(stop_on_entity, light, 255, 0x54b); const u32 l = r32(Light); w32(Light, 0); finish(l); }
    }
    w8(body + PHASE, Waits);
}
void stone_puzzle(u32 e, u32 body, u32) {
    const u32 placement = r32(e + PLACEMENT); u32 link[4]; for (u32 i = 0; i < 4; ++i) link[i] = linked(placement, i); for (u32& l : link) l = r32(l + PLACEMENT);
    if (r32(e) & JustMade) puzzle_starts(e, body, placement, link);
    if (byte(body + PHASE) == Waits && word(Round) < Rounds && has(placement + STATE, On) && !r8(body + FALLEN)) round_starts(body, link);
    if (byte(body + PHASE) == LightJumps) light_jumps(e, body);
    if (byte(body + PHASE) == LightSettles) light_settles(e, body, placement, link);
    if (r32(body + 0x78) & 0xffff00 && r32(Light)) { const u32 b = r32(r32(Light) + BODY); copy_place(b, LightAt); add_to(b + 8, 0x7d000); }     // while a phase runs or stones are down
    add_to(Time, 1);
}
void puzzle_stone(u32 e, u32 body, u32) {               // falls, turns round far below and comes back
    if (r32(e) & JustMade) w32(Unused, 0);
    const u32 puzzle = r32(e + OWNER); if (!puzzle || !r32(body + SPEED + 8)) return;
    const u32 home = r32(puzzle + BODY);
    if (word(body + 8) < s32(plus(r32(home + 8), u32(-0x271000)))) { const bool first = !r32(HitSounds); w32(body + SPEED + 8, 0u - r32(body + SPEED + 8)); if (first) { sound(0x54a, e, 255, 0x7800, 0x1e000); w32(HitSounds, 1); } }
    if (word(home + 8) < word(body + 8)) { w32(body + 8, r32(home + 8)); w32(body + SPEED + 8, 0); add_byte(home + FALLEN, -1); if (!r8(home + FALLEN)) w32(HitSounds, 0); }
}
void puzzle_light(u32 e, u32 body, u32) {
    if (r32(e) & JustMade) { for (int i = 0; i < 50; ++i) guest(particle_at_body, 0x37, body, e); for (int i = 0; i < 10; ++i) guest(particle_at_body, 0x38, body, e); }
    guest(light_add, 4, body, 0x46a0ff, 4);
}
void gate_guard(u32 e, u32 body, u32) {
    if (now(e) == script(2)) want(e, script(3));
    turn_to_player(body, 240); w32(body + SPEED + 8, 0); if (r8(Speaking) && r32(MessageNow) - 0x108 < 2) talks(e);
}
void falling_block(u32 e, u32 body, u32) {              // hangs for COUNT steps, then falls to a fixed height
    constexpr s32 Floor = 0x3d8858; if (half(body + COUNT) > 0) { add_half(body + COUNT, -1); return; }
    w32(body + FLOOR, Floor); if (half(body + DAMAGE) >= 0 && word(body + 8) > Floor) return;
    effect(load_vector(body), 0x1000033, 0x4008073); finish(e);
}
void player_update(u32 e, u32, u32) { guest(milo_update, e); guest(guard_caught_player, e); }
void thrower(u32 e, u32 body, u32 mind) { w16(body + DAMAGE, 3); thrower_starts(e, mind); thrower_chooses(e, body, mind, 700, 2500, ThrowsNear, ThrowsFar); }
void thrown(u32 e, u32 body, u32) {
    if (r32(e) & JustMade) { w16(body + DAMAGE, 4); lob(body, 40, 300, 0xc00, 2500, 1); }
    if (shot_ends(body)) { effect(load_vector(body), 0x100002a, 0x40080c6); finish(e); }
}
}

// ---- Ulysses (block 24): Commander Rourke gives his orders
namespace ulysses {
void rourke(u32 e, u32 body, u32) {
    const u32 placement = r32(e + PLACEMENT); w32(body + SPEED + 8, 0); if (now(e) == script(2)) want(e, script(3));
    turn_to_player(body, 240); if (!r8(Speaking)) return;
    switch (r32(MessageNow)) { case 5: case 11: case 12: case 13: case 16: break; default: return; }
    if (now(e) == script(2) || now(e) == script(3)) { want(e, script(4)); if (const u32 told = linked(placement, 1)) switch_on(r32(told + PLACEMENT)); }
    if (wanted(e) == script(0x50)) { const s32 n = chance(100); want(e, n > 66 ? script(0x4f) : n < 34 ? script(5) : script(6)); }      // one of three ways to talk
}
}

// ---- Outer City (block 26)
namespace outer_city {
void path_runner(u32 e, u32 body, u32) {                // runs round and round on its path
    const u32 route = r32(e + ROUTE); w16(body + DAMAGE, 8);
    if (r32(e) & JustMade) { w32(route + ROUTE_SPEED, 0x7800); w32(route + SHARPEST, 150); w32(route + ARRIVES, 0xc800); set_bits(route + ROUTE_FLAGS, Flat | LeansIn); want(e, script(7)); }
    guest(path_follow_update, route, e); copy_place(body, route); copy_angles(body + ROLL, route + ANGLES);
}
void guard_shot(u32 e, u32 body, u32) {
    if (r32(e) & JustMade) { set_scale(body, 0x133); w16(body + DAMAGE, 3); lob(body, 150, 300, 0x1800, 2000, 0); }
    if (shot_ends(body)) finish(e);
}
void guard(u32 e, u32 body, u32) {                      // lets Kida pass. A is how far he sees (10 is 128 units)
    if (now(e) == script(2)) want(e, script(3));
    if (r8(r32(Player) + KIND) % 32 == Kida) return;
    turn_to_player(body, 60); const StackRoom eyes(0x10); Vector p = load_vector(body); p.z = s32(plus(u32(p.z), 0x28000)); store_vector(eyes, p);
    if (call(can_see_player, e, eyes, body, u32(half(r32(e + PLACEMENT) + A)), 10) & 0xff) { want(e, script(0x1e)); guest(request_animation, e, 1); w16(Hiding, 15); }      // the others don't look for him in the meantime
}
}

// ---- Treachery (block 27)
namespace treachery {
constexpr u32 SwoopScript = at(0x800a047c, 0x800a07fc);
void helper(u32 e, u32 body, u32) {                     // turns to the player and talks; leaves for good when its trigger says so
    const u32 scratch = r32(e + SCRATCH), placement = r32(e + PLACEMENT), gone = scratch + 0x14; turn_to_player(body, 200);
    if (has(placement + STATE, Stopped) || r32(gone) || r8(placement + USED) == 1) {
        clear_bits(e, Drawn | Solid); w32(gone, 1); w8(placement + USED, 1); if (const u32 other = linked(placement, 0)) finish(other);
        if (r16(e + LISTED)) { w16(e + LISTED, 0); guest(entity_lists_relink, e); }
    }
    if (now(e) == script(2)) want(e, script(3));
    if (r32(e) & JustMade) { w32(scratch, 0); w16(body + DAMAGE, 0); w32(gone, 0); }
    const u32 message = r32(MessageNow); if (r8(Speaking) && (message - 0x86 < 2 || message == 0x10a)) talks(e);
}
void buzzing_monster(u32 e, u32 body, u32 mind) {       // weaves, and takes another script while it chases the player from afar
    w16(body + DAMAGE, 4); if (r32(e) & JustMade) { w8(mind + enemies::WEAVE_SPEED, 50); w16(mind + enemies::WEAVE_WIDTH, 0xcc); }
    if (!sounding(e, 0x875)) sound(0x875, e, 255, 0x2000, 0x8000);
    const s32 away = distance_flat(body, player_body());
    if (away > 1000 && away < word(mind + enemies::SIGHT) && half(mind + enemies::STATE) == s32(enemies::Chase) && r8(mind + enemies::MODE) != 4) { w8(mind + enemies::MODE, 4); guest(monster_set_script, mind, SwoopScript); }
}
}

// ---- Swim (block 29)
namespace swim {
void statue(u32 e, u32 body, u32) {                     // fires by itself, when it points at the player and he is not far
    const u32 wait = r32(e + SCRATCH); if (r32(e) & JustMade) w32(wait, 60);
    const s32 off = turn_to_player(body, 80); if (distance(body, player_body()) >= 4096) return;
    add_to(wait, -1); if (word(wait) >= 0) return;
    if (magnitude(off) < 100 && statue_fires(body, 0x19000, 0x4e)) sound(0x58e, e, 255, 0x1000, 0x4000);
    w32(wait, 70);
}
void statue_shot(u32 e, u32 body, u32) {
    statue_shot_flies(body, e); if (!shot_ends(body)) return;
    effect(load_vector(body), 0x1000052, 0x4008032); finish(e);
    const u32 hit = guest(nearest_ahead, e, 11, 1, 0x1000); if (!hit) return;
    const u32 b = r32(hit + BODY), is = guest(script_id_at, r32(b + FILE_), now(hit));
    if (is != script(0x813c) && r8(hit + SIDE) != 1 && s16(distance_flat(body, b)) < 256) switch_on(r32(hit + PLACEMENT));
}
void diving_monster(u32 e, u32 body, u32 mind) {        // swims with three strokes, then glides faster; the animation says when
    constexpr u32 STROKES = 0x70; w16(body + DAMAGE, 5);
    if (r32(e) & JustMade) { w8(mind + enemies::WEAVE_SPEED, 10); w16(mind + enemies::WEAVE_WIDTH, 0xcc); w16(mind + enemies::WAYS, r16(mind + enemies::WAYS) | enemies::KeepsLevel); w16(body + STROKES, 0); }
    if (r8(body + enemies::WATER) == 2 && s32(guest(staggered_frame, r32(e + PLACEMENT), 50)) < 10) {
        const StackRoom p(0x10); constexpr u32 Mouth = 0x7000006;
        if (guest(marker_position, e, Mouth, p, 8) == Mouth) { const u32 bubble = guest(particle_spawn, 9, p, 0xffffffff, 0); if (bubble || !Europe) w32(bubble + 0x38, r32(body + enemies::SURFACE)); }
    }
    auto swims = [&](bool glides) { w32(mind + enemies::POWER, glides ? 0x2800 : 0x1400); w32(mind + enemies::RUN, glides ? script(8) : script(7)); };
    if (r8(body + STEP) == 100) { add_half(body + STROKES, 1); swims(half(body + STROKES) >= 3); }
    if (r8(body + STEP) == 101) { swims(false); w16(body + STROKES, 0); }
}
}

using Handler = void (*)(u32 e, u32 body, u32 mind);
template <Handler H> u32 run() { H(arg(0), arg(1), arg(2)); return 0; }
template <Handler H> void on(int block, const char* name, u32 usa, u32 eu) { add("lv_place", name, at(usa, eu), run<H>, Block(block)); }
}

void add_lv_place() {
    on<fire::swarm>(18, "fire_swarm", 0x8009e6b0, 0x8009ea38);
    on<fire::worm_ring>(18, "fire_worm_ring", 0x8009eb70, 0x8009eef8);
    on<fire::worm_shot_puff>(18, "fire_worm_shot_puff", 0x8009ec24, 0x8009efac);
    on<fire::worm_shot>(18, "fire_worm_shot", 0x8009ecd0, 0x8009f058);
    on<fire::lava_worm>(18, "fire_lava_worm", 0x8009eea4, 0x8009f22c);
    on<fire::spirit_glow>(18, "fire_spirit_glow", 0x8009f3ec, 0x8009f77c);
    on<fire::spirit_shot>(18, "fire_spirit_shot", 0x8009f480, 0x8009f810);
    on<fire::spirit>(18, "fire_spirit", 0x8009f560, 0x8009f8f0);
    on<only_damage<6>>(18, "fire_monster_damage_6", 0x8009f660, 0x8009f9f8);
    on<fire::weaving_monster>(18, "fire_weaving_monster", 0x8009f66c, 0x8009fa04);
    on<fire::statue_shot>(18, "fire_statue_shot", 0x8009f69c, 0x8009fa34);
    on<fire::statue>(18, "fire_statue", 0x8009f820, 0x8009fbb8);

    on<ice::beast>(19, "ice_beast", 0x8009e5c8, 0x8009e948);
    on<ice::thrower>(19, "ice_thrower", 0x8009f010, 0x8009f390);
    on<ice::ice_ball>(19, "ice_ball", 0x8009f0c0, 0x8009f440);
    on<ice::snow_and_watcher>(19, "ice_snow_and_watcher", 0x8009f21c, 0x8009f59c);
    on<ice::frozen_thing>(19, "ice_frozen_thing", 0x8009f350, 0x8009f6d0);
    on<ice::charging_monster>(19, "ice_charging_monster", 0x8009f4c8, 0x8009f848);
    on<ice::shielding_monster>(19, "ice_shielding_monster", 0x8009f5f4, 0x8009f974);

    on<cove::rock_chip>(21, "cove_rock_chip", 0x8009e61c, 0x8009ea54);
    on<cove::level_starts>(21, "cove_level_starts", 0x8009e674, 0x8009eaac);
    on<cove::digger>(21, "cove_digger", 0x8009e680, 0x8009eab8);
    on<cove::player_update>(21, "cove_player_update", 0x8009fe0c, 0x800a025c);

    on<inner_city::puzzle_light>(23, "inner_puzzle_light", 0x8009e8e4, 0x8009ec64);
    on<inner_city::gate_guard>(23, "inner_gate_guard", 0x8009e988, 0x8009ed08);
    on<inner_city::falling_block>(23, "inner_falling_block", 0x8009ea60, 0x8009ede0);
    on<inner_city::stone_puzzle>(23, "inner_stone_puzzle", 0x8009eb08, 0x8009ee88);
    on<inner_city::puzzle_stone>(23, "inner_puzzle_stone", 0x8009f2a4, 0x8009f624);
    on<inner_city::player_update>(23, "inner_player_update", 0x8009f3a0, 0x8009f720);
    on<inner_city::thrower>(23, "inner_thrower", 0x8009f3cc, 0x8009f74c);
    on<inner_city::thrown>(23, "inner_thrown", 0x8009f474, 0x8009f7f4);

    on<ulysses::rourke>(24, "ulysses_rourke", 0x8009eaf8, 0x8009ee78);

    on<outer_city::path_runner>(26, "outer_path_runner", 0x8009e334, 0x8009e6b4);
    on<outer_city::guard_shot>(26, "outer_guard_shot", 0x8009e3ec, 0x8009e76c);
    on<outer_city::guard>(26, "outer_guard", 0x8009e498, 0x8009e818);
    on<only_damage<4>>(26, "outer_monster_damage_4", 0x8009e59c, 0x8009e91c);

    on<treachery::helper>(27, "treachery_helper", 0x8009e92c, 0x8009ecac);
    on<treachery::buzzing_monster>(27, "treachery_buzzing_monster", 0x8009ead0, 0x8009ee50);

    on<swim::statue_shot>(29, "swim_statue_shot", 0x8009e6d8, 0x8009ea58);
    on<swim::statue>(29, "swim_statue", 0x8009e8e4, 0x8009ec64);
    on<only_damage<4>>(29, "swim_monster_damage_4", 0x8009ea0c, 0x8009ed8c);
    on<swim::diving_monster>(29, "swim_diving_monster", 0x8009ea18, 0x8009ed98);
    on<only_damage<3>>(29, "swim_monster_damage_3", 0x8009eb64, 0x8009eef0);
    on<only_damage<5>>(29, "swim_monster_damage_5", 0x8009eb70, 0x8009eefc);
}
}
