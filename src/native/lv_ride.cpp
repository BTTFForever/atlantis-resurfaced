// The levels in a vehicle, translated exactly from the console's code: submarine, truck and flight. The names and layouts are in lv_ride.h.
// Code of other parts is called with guest(), in the original's order: it sees the same memory at each call.
#include "motion.h"
#include "lv_ride.h"
#include "maths.h"
#include "controls.h"
#include <algorithm>

namespace atl {
namespace ride {
namespace {
using math::plus; using math::difference; using math::times; using math::magnitude; using math::Vector; using math::Angles; using math::load_vector; using math::store_vector;
#ifdef ATLANTIS_EU
constexpr bool Europe = true;                           // the later version of the game: looks whether there was room for a new particle or object
#else
constexpr bool Europe = false;
#endif
constexpr u32 Player = at(0x80095e84, 0x800961f0), Camera = at(0x80095e88, 0x800961f4), Steps = at(0x80095c08, 0x80095f78), Sections = at(0x800967a8, 0x80096b28), Busy = at(0x80095879, 0x80095be9),
              Health = at(0x80096762, 0x80096ae2), Fuel = at(0x80096766, 0x80096ae6), BossHealth = at(0x80096772, 0x80096af2), FuelFull = at(0x8009677c, 0x80096afc), BossHealthFull = at(0x80096788, 0x80096b08),
              StickAcross = at(0x800969c8, 0x80096d48), StickUp = at(0x800969cc, 0x80096d4c), PadAcross = at(0x80096f18, 0x80097298), PadUp = at(0x80096f1a, 0x8009729a), Held = at(0x80096f28, 0x800972a8),
              Pressed = at(0x80096f2c, 0x800972ac), SceneFlags = at(0x800999a8, 0x80099d28), WorldView = at(0x8008a2a4, 0x8008a614), CameraPlace = at(0x80096c50, 0x80096fd0), EyeBehind = at(0x80096718, 0x80096a98), EyeAbove = EyeBehind + 8;
enum : u32 { SceneRuns = 1, SceneHolds = 0x11, Fire = 0x1000, Brake = 0x2000 };
// Code of other parts
constexpr u32 script_is_class = at(0x8003e098, 0x8003e2e0), request_animation = at(0x80039e00, 0x8003a048), update_animation = at(0x80039fd8, 0x8003a220), lists_relink = at(0x8003e240, 0x8003e488),
              spawn = at(0x8003fb18, 0x8003fcd8), spawn_units = at(0x8003fad8, 0x8003fc98), spawn_like = at(0x8003fb4c, 0x8003fd0c), spawn_owned = at(0x8003fd20, 0x8003fee0), spawn_effect_model = at(0x80025cb4, 0x80025de4),
              placement_get_entity = at(0x8002d414, 0x8002d608), restart_at_checkpoint = at(0x8002ed34, 0x8002ef48), damage_player = at(0x80013b64, 0x80013b64), marker_position = at(0x8005fbc8, 0x8005fe78);
constexpr u32 play_on_entity = at(0x80028564, 0x80028688), stop_on_entity = at(0x800289c0, 0x80028ae4), is_playing = at(0x80028a9c, 0x80028bc0), set_volume = at(0x80028bf4, 0x80028d18), set_pitch = at(0x80028c48, 0x80028d6c),
              message_start = at(0x80029800, 0x80029924), hud_show_items = at(0x800596bc, 0x800598b4);
constexpr u32 particle_spawn = at(0x800370e4, 0x80037324), particle_units = at(0x8003703c, 0x8003727c), particle_xyz = at(0x80037088, 0x800372c8), particles_burst = at(0x80036ec4, 0x80037104);
constexpr u32 path_project = at(0x80027eb4, 0x80027fd8), path_follow = at(0x80027648, 0x8002776c), path_nearest = at(0x80027dcc, 0x80027ef0), path_event = at(0x80027314, 0x80027438), level_get_path = at(0x8004a2f4, 0x8004a4b4);
constexpr u32 camera_set_mode = at(0x80055ad0, 0x80055cc8), camera_behind_player = at(0x8002b63c, 0x8002b830), view_set_borders = at(0x80051070, 0x80051244), world_to_screen = at(0x800501e0, 0x800503a0),
              draw_sprite = at(0x80050300, 0x800504c0), find_file = at(0x80043660, 0x80043820), light_add = at(0x80049b98, 0x80049d58), model_lights = at(0x8004e8dc, 0x8004ea9c);
constexpr u32 missile_home = 0x800124a8, turn_towards = 0x80012308, angle_to_point = at(0x8002a10c, 0x8002a300), find_floor = at(0x8005e3d8, 0x8005e688), floor_flags = at(0x8005d38c, 0x8005d63c), ground_effects = at(0x800377e8, 0x80037a28),
              section_at_position = at(0x80049658, 0x80049818), object_vs_map = at(0x80057f10, 0x80058108), object_vs_objects = at(0x800591bc, 0x800593b4), nearest_on_segment = at(0x800616ec, 0x8006199c);

s32 word(u32 a) { return s32(r32(a)); }
s32 half(u32 a) { return s16(r16(a)); }
void add_to(u32 a, s32 v) { w32(a, plus(r32(a), u32(v))); }
void add_half(u32 a, s32 v) { w16(a, u32(r16(a)) + u32(v)); }
void add_byte(u32 a, s32 v) { w8(a, u32(r8(a)) + u32(v)); }
void set_bits(u32 a, u32 v) { w32(a, r32(a) | v); }
void clear_bits(u32 a, u32 v) { w32(a, r32(a) & ~v); }
bool has(u32 a, u32 bits) { return (r32(a) & bits) != 0; }
s32 sum(s32 a, s32 b) { return s32(plus(u32(a), u32(b))); }
s32 left(s32 a, int n) { return s32(u32(a) << n); }
s32 quotient(s32 a, s32 b) { return !b ? (a < 0 ? 1 : -1) : b == -1 ? s32(0u - u32(a)) : a / b; }     // the console divides by zero without a fault
s32 sign(s32 v) { return (v > 0) - (v < 0); }
s32 within(s32 v, s32 most) { return magnitude(v) > most ? sign(v) * most : v; }
s32 sine(s32 a) { return math::sine(a); }
s32 cosine(s32 a) { return math::cosine(a); }
s32 sine4(s32 a) { return math::sine(a) * 4; }          // 16384 for 1
s32 cosine4(s32 a) { return math::cosine(a) * 4; }
s32 direction(s32 x, s32 y) { return s16(math::angle_of(x, y)); }
s32 turn_between(s32 to, s32 from) { return left(difference(to, from), 20) >> 20; }     // -2048 to 2047
s32 chance(s32 limit) { return math::below(math::gameplay_random(), limit); }           // 0 to limit - 1
s32 distance(u32 a, u32 b) { return math::distance(load_vector(a), load_vector(b)); }
u32 player_body() { return r32(r32(Player) + BODY); }
s32 distance_to_player_flat(u32 body) { return distance_flat(load_vector(body), load_vector(player_body())); }
s32 tenths(u32 a) { return left(half(a), 7) / 10; }     // distances in placements: 10 is 128 units
bool scene_runs() { return has(SceneFlags, SceneRuns); }
bool scene_holds() { return (r32(SceneFlags) & SceneHolds) == SceneRuns; }              // and the vehicle must not move
void set_radius(u32 body, u32 quarters) { w32(body + SIZE, (r32(body + SIZE) & 0xffff0003) | quarters); }
void set_scale(u32 body, u32 v) { for (u32 i = 0; i < 6; i += 2) w16(body + SCALE + i, v); }
void copy_angles(u32 to, u32 from) { const Angles a = math::load_angles(from); w16(to, u32(a.x)); w16(to + 2, u32(a.y)); w16(to + 4, u32(a.z)); }
void copy_vector(u32 to, u32 from) { store_vector(to, load_vector(from)); }
void set_speed(u32 body, Vector v) { store_vector(body + SPEED, v); }
void stop(u32 body) { set_speed(body, {0, 0, 0}); }
bool made_now(u32 e) { return has(e, JustMade); }
void finish(u32 e) { set_bits(e, Finished); }
Vector plus_vector(Vector a, Vector b) { return {sum(a.x, b.x), sum(a.y, b.y), sum(a.z, b.z)}; }
Vector scaled(Vector v, s32 by) { return {times(v.x, by), times(v.y, by), times(v.z, by)}; }
Vector shifted(Vector v, int by) { return {v.x >> by, v.y >> by, v.z >> by}; }
Vector from_body(u32 body, Vector offset) { return plus_vector(load_vector(body), scaled(math::rotate_by_pitch_yaw(math::load_angles(body + ROLL), offset), 1024)); }     // a point that turns with it; whole units
Vector level_part(s32 heading, s32 pitch, s32 way) { const s32 c = cosine4(pitch); return {times(way * sine4(heading), c) >> 14, times(way * cosine4(heading), c) >> 14, 0}; }   // 16384 long when it is level

struct Block { u32 a, n; explicit Block(u32 bytes) : n(bytes) { a = cpu->gpr[29] -= n; } ~Block() { cpu->gpr[29] += n; } Block(const Block&) = delete; operator u32() const { return a; } };     // on the game's stack
struct Spot : Block { Spot() : Block(16) {} explicit Spot(Vector v) : Spot() { store_vector(a, v); } Vector get() const { return load_vector(a); } };
template <class... More> u32 call(u32 fn, u32 a, u32 b, u32 c, u32 d, More... more) {       // more than four arguments: the rest goes on the stack, where guest() will leave it
    const u32 rest[] = {u32(more)...}; Block room(0x40); u32 to = cpu->gpr[29] - 0x20 + 0x10; for (u32 v : rest) { w32(to, v); to += 4; } return guest(fn, a, b, c, d);
}
void sound(u32 id, u32 e, u32 volume, u32 close, u32 far) { call(play_on_entity, id, e, volume, close, far); }
void sound(u32 id, u32 e) { sound(id, e, 255, 0x2000, 0x8000); }
void far_sound(u32 id, u32 e) { sound(id, e, 255, 0xf000, 0x32000); }
void silence(u32 e, u32 id) { guest(stop_on_entity, e, 255, id); }
bool playing(u32 e, u32 id) { return u8(guest(is_playing, e, id)) != 0; }
void volume(u32 e, u32 v, u32 id) { guest(set_volume, e, v, id); }
bool marker(u32 e, u32 which, u32 to, u32 kind = 8) { return guest(marker_position, e, which, to, kind) == which; }       // kind 8: 1024 to a unit, otherwise whole units
u32 particle(u32 kind, u32 spot) { return guest(particle_spawn, kind, spot, 0xffffffff, 0); }
u32 effect(u32 body, u32 model, u32 animation) { return call(spawn_effect_model, r32(body), r32(body + 4), r32(body + 8), model, animation, 0xffffffffu, 1); }
u32 make(Vector v, u32 which_class, u32 kind) { return call(spawn, u32(v.x), u32(v.y), u32(v.z), which_class, kind); }
u32 make_owned(Vector v, u32 which_class, u32 kind, u32 owner) { return call(spawn_owned, u32(v.x), u32(v.y), u32(v.z), which_class, kind, owner); }
bool is_class(u32 script, u32 which) { return u8(guest(script_is_class, script, which)) != 0; }
void hurt_player(u32 damage, u32 by, bool d) { guest(damage_player, damage, by, 0, d); }
void set_camera(u32 mode, u32 eye, u32 owner, u32 look, u32 steps) { call(camera_set_mode, mode, eye, owner, look, steps, 50); }
struct Rail {                                           // where the vehicle is along its path
    Vector at; s32 heading, wide, high;                 // the closest place on the path, and how far one may go from it, in whole units
    Rail(u32 route, u32 body, u32 e) { Block room(32); call(path_project, route, body, room, room + 16, room + 20, room + 24, e); at = load_vector(room); heading = word(room + 16); wide = word(room + 20); high = word(room + 24); }
};
void look_from(u32 body, Vector eye, Vector look) { const Spot from(from_body(body, eye)), to(from_body(body, look)); set_camera(3, from, r32(Player), to, 6); }

// What several shots and monsters do: gone once something hit them, or their health is out
void check_hit(u32 e, u32 body) { if (half(body + DAMAGE) == -1) w16(body + HEALTH, 0xffff); if (half(body + HEALTH) < 0) finish(e); }
u32 burst_if_finished(u32 e, u32 body, u32 animation) { return has(e, Finished) ? effect(body, 0x1000006, animation) : 0; }

// ==== Submarine (block 16)
constexpr u32 MessageWait = at(0x800a3bf4, 0x800a3f98), WayHeading = at(0x800a3bf8, 0x800a3f9c), TurnsOut = at(0x800a3bfc, 0x800a3fa0), Won = at(0x800a3c00, 0x800a3fa4), TorpedoSounds = at(0x800a3c2c, 0x800a3fd0),
              Helm = at(0x800a3c5c, 0x800a4000), Unread = at(0x800a3c60, 0x800a4004), EngineWait = at(0x800a3c64, 0x800a4008), Push = at(0x800a3c68, 0x800a400c), Wrecked = at(0x800a3c6c, 0x800a4010),
              ViewHeld = at(0x800a3c70, 0x800a4014), LeaveSteps = at(0x800a3c74, 0x800a4018), WreckSteps = at(0x800a3c78, 0x800a401c), ScrewAngle = at(0x800a3c80, 0x800a4024), IdleScripts = at(0x800a3c84, 0x800a4028),
              Strain = at(0x800a3c90, 0x800a4034), ScrapeWait = at(0x800a3c94, 0x800a4038), ScrapeOn = at(0x800a3c98, 0x800a403c), ScrapeSounds = at(0x800a3c9c, 0x800a4040), Reload = at(0x800a3cb4, 0x800a4058),
              SmokeAt = at(0x800a3e98, 0x800a4240), StartPlaces = at(0x800a3eb8, 0x800a4260), ChaserRoute = at(0x800a3ec4, 0x800a426c), ChaserWait = at(0x800a3cfc, 0x800a40a0), StartShift = at(0x800a3f40, 0x800a42e8),
              AheadAt = at(0x800a3f50, 0x800a42f8), DriftWay = at(0x800a3f60, 0x800a4308), AsideAt = at(0x800a3f70, 0x800a4318), ShotOffset = at(0x8009e400, 0x8009e780);
constexpr s32 TopSpeed = 0x107;
bool fights() { return r32(r32(Helm) + FIGHTS) != 0; }  // the Leviathan is there: the submarine stands and turns; otherwise it travels

void forget_way() { store_vector(DriftWay, {0, 0, 0}); w32(WayHeading, 0xd07); }

void prepare_helm() {
    const u32 route = r32(r32(Player) + ROUTE); store_vector(StartPlaces, {0, -1500, 250});
    w32(route + ROUTE_SPEED, 45 << 10); w32(route + SHARPEST, 30);
    const u32 helm = r32(Helm); for (u32 i = 0; i < HELM_BYTES; i += 4) w32(helm + i, 0);
    w32(helm + FIGHTS, 1); w32(helm + PUSH, 0xcc); w32(helm + PUSH_WANTED, 0xcc);
}
void prepare_submarine() { w32(Unread, 1); prepare_helm(); store_vector(StartShift, {0, 0, 500 << 12}); }

void submarine_starts(u32 body) {
    for (u32 a : {Wrecked, ViewHeld, LeaveSteps, TurnsOut, Won}) w32(a, 0);
    set_bits(r32(Player), Trails); set_scale(body, 0x133);
    const u32 helm = r32(Helm); copy_angles(helm + ANGLES_A, body + ROLL); copy_angles(helm + ANGLES_B, body + ROLL);
    w32(Push, 0); set_radius(body, 0x1d4); forget_way(); w32(EngineWait, 10);
    guest(camera_behind_player, 0);
}

// Four places far ahead of the submarine, straight on and to the sides, that turn slowly with the path. The drifting mines pick one of them, but nothing uses it.
void look_ahead() {
    const u32 body = player_body(); auto turned = [](s32 pitch, s32 heading, Vector v) { return math::rotate_by_pitch_yaw({0, s16(pitch), s16(heading)}, v); };
    const Vector way = turned(0, word(WayHeading), {0, 1024, 0}); Vector drift = load_vector(DriftWay);
    drift = shifted(scaled(plus_vector(drift, way), 0x3cc), 10); store_vector(DriftWay, drift);
    const Vector ahead = math::normalise(drift), from = load_vector(body); auto put = [&](u32 to, Vector v) { store_vector(to, plus_vector(from, scaled(v, 5000))); };
    put(AheadAt, ahead); put(AsideAt, turned(0, 0xe3, ahead)); put(AsideAt + 0x10, turned(0, -0xe3, ahead)); put(AsideAt + 0x20, turned(-0xe3, 0, ahead));
}

void mine_drifts(u32 body) {                            // towards the player, once it is behind him
    const u32 player = player_body();
    if (fights() || distance(player, body) > 10000) return;
    if (const s32 off = difference(half(player + HEADING), math::heading_between(load_vector(player), load_vector(body))); cosine(off) > 0) return;
    if (!r8(body + STEP)) w8(body + STEP, u32(chance(3) + 1));                          // which of the four places
    const u32 steps = r8(body + ACTION); w8(body + ACTION, steps < 20 ? steps + 1 : steps < 200 ? steps + 4 : 200);
    const Vector here = load_vector(body), there = load_vector(player), way = math::normalise(math::minus(there, here));
    store_vector(body, plus_vector(plus_vector(here, scaled(way, std::min(math::distance(there, here), 80))), load_vector(player + SPEED)));
}

// ---- Torpedoes of the submarine. Scratch: how fast it is, smoke every other step, +0x14 steps in which it still turns to where the submarine points
constexpr u32 TORPEDO_SPEED = 0, TORPEDO_SMOKES = 4, TORPEDO_TURNS = 0x14;
void torpedo(u32 e, u32 body) {
    const u32 scratch = r32(e + SCRATCH); const bool fight = fights();
    if (made_now(e)) {
        set_scale(body, 0x2cc); sound(r32(TorpedoSounds + u32(chance(12)) * 4), e);
        w16(body + DAMAGE, 100); w32(scratch + TORPEDO_SPEED, 2048); w32(scratch + TORPEDO_TURNS, fights() ? 10 : 0);
    }
    const u32 player = player_body(); const s32 heading = half(body + HEADING), pitch = half(body + PITCH), to_heading = half(player + HEADING) - 0x800, to_pitch = -half(player + PITCH);
    s32 turns = word(scratch + TORPEDO_TURNS); if (turns > 0) w32(scratch + TORPEDO_TURNS, u32(--turns));
    add_half(body + HEADING, times(turn_between(to_heading, heading), turns) / 10); add_half(body + PITCH, times(turn_between(to_pitch, pitch), turns) / 10);
    if (half(body + HEALTH) > 20) {
        const u32 smokes = 1 - r32(scratch + TORPEDO_SMOKES); w32(scratch + TORPEDO_SMOKES, smokes);
        if (Spot tail; smokes && marker(e, 0x7000006, tail)) if (const u32 p = particle(0x3a, tail)) copy_vector(p + 0x14, body + SPEED);
    }
    add_half(body + HEALTH, -1); add_half(body + ROLL, 400);
    if (half(body + HEALTH) <= 0) return finish(e);
    if (half(body + DAMAGE) == -99) effect(body, 0x1000006, 0x4008105);
    if (half(body + DAMAGE) < -1) return finish(e);
    if (half(body + DAMAGE) == -1) add_half(body + DAMAGE, -1);                         // gone in the next step
    if (const u32 target = r32(e + OWNER)) {
        if (half(body + HEALTH) < 35) guest(missile_home, body, r32(target + BODY), body, 64);
        if (has(target, Finished)) w32(e + OWNER, 0);
    }
    if (const s32 left_now = r16(body + HEALTH); left_now >= 16 && left_now < 35) add_to(scratch + TORPEDO_SPEED, 0x33);
    Vector v = level_part(half(body + HEADING), half(body + PITCH), -1); v.z = sine4(half(body + PITCH));
    set_speed(body, shifted(scaled(scaled(scaled(v, fight ? 1 : 4), word(scratch)), 2), 10));
}

// ---- The player's update: the submarine itself
struct Submarine {
    u32 e, body, route, placement, control;

    void engine_sound() {                               // the more the stick moves, the louder and higher
        if (!r32(Wrecked)) { if (r32(EngineWait)) add_to(EngineWait, -1); else if (!playing(e, 700)) sound(700, e); }
        const s32 strain = sum(word(Strain), sum(s16(magnitude(half(StickAcross))), s16(magnitude(half(StickUp))))), now = difference(strain, strain / 5); w32(Strain, u32(now));
        volume(e, u32(std::min(now / 8 + 60, 90)), 700); guest(set_pitch, e, u32(33000 + times(word(Strain), fights() ? 4 : 3)), 700);
    }
    void scrape() {                                     // along the walls or something else
        if (word(ScrapeWait) > 0) add_to(ScrapeWait, -1);
        if (!has(body + BODY_FLAGS, Touching)) { if (r32(ScrapeOn)) silence(e, 723); return; }
        if (Europe) w32(Push, TopSpeed / 2);
        if (!r32(ScrapeOn)) { w32(ScrapeOn, 1); sound(723, e); }
        if (!r32(ScrapeWait)) { w32(ScrapeWait, 15); sound(r32(ScrapeSounds + u32(chance(3)) * 4), e); }
        hurt_player(2, e, false);
    }
    void wreck() {
        silence(e, 700); w32(Wrecked, 1); clear_bits(e, Trails);
        for (u32 kind : {1u, 0x3au}) call(particles_burst, kind, body, 50 << 10, 50, 15 << 10);
        clear_bits(e, Drawn); w32(WreckSteps, 100);
        if (const u32 model = effect(body, 0x1000003, 0x40080ff)) { const u32 b = r32(model + BODY); set_scale(b, r16(body + SCALE + 4)); w16(b + HEADING, r16(body + HEADING)); }
        w32(Push, 0);
    }
    void leave_and_watch() {                            // the way out opens; the camera stays behind there, or where the wreck is
        if (has(placement + STATE, Leaves)) { w32(LeaveSteps, 25); clear_bits(placement + STATE, Leaves); guest(view_set_borders, WorldView, 0, 35); guest(placement_get_entity, u32(half(placement + LINKS + 2))); }
        if (word(LeaveSteps) > 1) add_to(LeaveSteps, -1);
        if ((!r16(Health) || r32(LeaveSteps) == 1) && !r32(ViewHeld)) { const u32 eye = r32(r32(Camera) + BODY); stop(eye); set_camera(3, eye, e, body, 120); w32(ViewHeld, 1); }
        stop(r32(r32(Camera) + BODY));
    }
    void sink() {
        add_to(WreckSteps, -1); add_to(body + 8, 100 << 10);
        if (word(WreckSteps) < 0) { guest(restart_at_checkpoint, 1); submarine_starts(body); }
    }
    void pass_points(Vector rail) {                     // tells the path which point is near now; that starts what belongs to it
        w32(route + POINT_BEFORE, r32(route + POINT));
        const u32 point = guest(path_nearest, guest(level_get_path, r32(route + PATH)), body), at = guest(level_get_path, r32(route + PATH)) + point * POINT_BYTES + POINT_PLACE;
        if (math::largest_axis(shifted(rail, 10), load_vector(at)) >= 600) return;
        const u32 before = r32(route + POINT_BEFORE); w32(route + POINT, point);
        if (before != point) { w32(route + POINT_BEFORE, point); guest(path_event, e); w32(route + POINT_BEFORE, before); }
    }
    static void settle(u32 angle, s32 to) {             // turns towards it, slower and slower, and at least 4 a step
        const s32 now = s16(half(angle) + turn_between(to, half(angle)) / 20), rest = turn_between(to, now);
        w16(angle, u32(magnitude(rest) < 5 ? to : now + sign(rest) * 4));
    }
    void turn_on_the_spot() {
        s32 up = half(PadUp), across = -half(PadAcross);
        if (const s32 won = word(Won)) {                // the stick lets go, then the submarine turns to the way out
            const s32 grip = left(won, 2) < 1024 ? cosine4(left(won, 2)) : 0; across = times(across, grip) >> 14; up = times(up, grip) >> 14;
            if (r32(TurnsOut)) settle(body + HEADING, half(placement + PLACED_HEADING));
            settle(body + PITCH, 0);
        }
        s32 pitch = half(body + PITCH); add_half(body + HEADING, -(across / 2)); if (pitch > 0x800) pitch -= 0x1000;
        const s32 steep = within(times(pitch, 0x600) >> 10, 1024);
        const s32 more = sign(steep) + sign(up) ? times(cosine4(steep), up) >> 14 : up;                    // harder the steeper it is, but not on the way back
        add_half(body + PITCH, more / 2);
        store_vector(body, {left(word(placement), 10), left(word(placement + 8), 10), sum(left(word(placement + 4), 10), 1000 << 10)});
        aim_and_fire(); look_from(body, {0, -700, 150}, {0, 0, 150});
    }
    void keep_height(const Rail& rail) {                // within the tunnel: the nose comes up or down in time
        constexpr s32 Soft = 300 << 10; const u32 pitch = body + PITCH, z = body + 8; const s32 high = left(rail.high, 10);
        if (!r32(LeaveSteps)) add_half(pitch, half(PadUp) / 2);
        w16(pitch, u32(std::clamp(half(pitch), -0x200, 0x200)));
        if (const s32 up = difference(word(z), rail.at.z); difference(high, Soft) <= up) {
            if (half(pitch) < 0) w16(pitch, u32(times(half(pitch), difference(high, up)) / Soft + 1));
            if (high <= up) w32(z, plus(u32(rail.at.z), u32(high)));
        }
        if (const s32 up = difference(word(z), rail.at.z); up <= Soft) {
            if (half(pitch) > 0) w16(pitch, u32(times(half(pitch), up) / Soft - 1));
            if (up < 1) w32(z, u32(rail.at.z));
        }
    }
    void keep_to_path(const Rail& rail, s32 way) {      // way: where the path leads, as the model looks
        const s32 far = distance_flat(load_vector(body), rail.at); s32 off = turn_between(half(body + HEADING), way); const s32 side = turn_between(math::look_at(load_vector(body), rail.at).z, way);
        if (const s32 stick = half(PadAcross); stick && !r32(LeaveSteps)) { add_half(body + HEADING, stick / 2); if (magnitude(half(body + ROLL)) < 1024) add_half(body + ROLL, -(stick / 2)); }
        const s32 roll = half(body + ROLL) * 0x399 >> 10; w16(body + ROLL, u32(roll)); w16(control + ROLL_OF_VIEW, u32(sine(roll) >> 4));
        if (off < -0x200) add_half(body + HEADING, -((off + 0x200) / 2));
        if (off > 0x200) add_half(body + HEADING, -((off - 0x200) / 2));
        if (rail.wide < far) { off += side < 1 ? -0x200 : 0x200; add_half(body + HEADING, -(off / 15)); }
    }
    void travel(const Rail& rail, s32 way) {
        keep_height(rail); keep_to_path(rail, way);     // the first changes only the pitch and the height, the second only the rest
        if (word(Push) < TopSpeed) add_to(Push, 7);
        const s32 pitch = half(body + PITCH), push = word(Push); Vector v = level_part(half(body + HEADING), pitch, 1);
        set_speed(body, {times(v.x, push) >> 6, times(v.y, push) >> 6, -times(sine4(pitch), push) >> 6});
        if (!r32(LeaveSteps)) aim_and_fire();
        const s32 moved = word(body + MOVED), slow = std::clamp(difference(1024, left(moved > 0 ? math::square_root(moved) : 0, 12) / TopSpeed), 0, 1024);
        look_from(body, {0, -((slow * 600 >> 10) + 100), 150}, {0, 0, 150});               // the camera falls back when something stops it
        if (word(LeaveSteps) <= 0) return;
        const u32 gate = guest(placement_get_entity, u32(half(placement + LINKS))); if (Europe && !gate) return;
        const Angles to = math::look_at(load_vector(r32(gate + MARK)), load_vector(body));
        add_half(body + HEADING, turn_between(to.z, half(body + HEADING)) / 5); add_half(body + PITCH, turn_between(to.y, half(body + PITCH)) / 5);
    }
    void sway(u32 helm) {                               // the stick, felt later and softer
        const s32 across = sum(word(helm + SIDE_STICK), half(PadAcross)), up = sum(word(helm + UP_STICK), half(PadUp));
        w32(helm + SIDE_STICK, u32(difference(across, across / 10))); w32(helm + UP_STICK, u32(difference(up, up / 10))); w16(helm + AIM_PITCH, 0); w16(helm + AIM_HEADING, 0);
        if (r32(helm + HELD)) {
            add_to(helm + HELD, -1); w32(helm + UP_STICK, 0); w32(helm + SIDE_STICK, 0);
            if (const s32 held = word(helm + HELD)) for (u32 a : {SIDE_OFFSET, UP_OFFSET}) add_to(helm + a, s32(0u - u32(quotient(word(helm + a), times(held, 30)))));
        }
        for (auto [wave, stick] : {std::pair{SIDE_WAVE, SIDE_STICK}, {UP_WAVE, UP_STICK}}) { add_half(helm + wave, word(helm + stick) / 10); add_half(helm + wave, -(turn_between(half(helm + wave), 0) / 10)); }
        add_to(helm + SIDE_OFFSET, sine4(half(helm + SIDE_WAVE)) / 500); add_to(helm + UP_OFFSET, -(sine4(half(helm + UP_WAVE)) / 500));
    }
    void crosshair() {
        const Spot aim(plus_vector(scaled(math::rotate_by_pitch_yaw(math::load_angles(body + ROLL), {0, 300, 0}), 1024), load_vector(CameraPlace))), seen;
        const u32 file = guest(find_file, 0x1000003); guest(world_to_screen, aim, seen, WorldView);
        const Gliding here(1);                          // smooth motion: only ever one, so it always comes from where it was
        call(draw_sprite, WorldView, u32(half(seen) - 16), u32(half(seen + 2) + 1), 300, file, 0x5000053, 0, 0x199, 0x100, 0x80808080);
    }
    void aim_and_fire() {
        const u32 helm = r32(Helm); add_to(helm + PUSH, difference(word(helm + PUSH_WANTED), word(helm + PUSH)) / 20);
        if (Spot spot; !fights() && marker(e, 0x6000006, spot)) {
            const u32 p = particle(0x3a, spot); const Vector here = load_vector(body), went = math::minus(here, load_vector(SmokeAt));
            store_vector(SmokeAt, here); if (p) store_vector(p + 0x14, went);
        }
        set_bits(e, Aims); sway(helm);
        const s32 roll = half(body + ROLL) + half(helm + AIM_ROLL); crosshair(); w32(Unread, 0);
        if ((fights() && r8(Busy)) || word(MessageWait) >= 0) return;
        if (const s32 wait = word(Reload)) { w32(Reload, u32(std::max(wait - (has(Pressed, Fire) ? 3 : 1), 0))); return; }
        if (!has(Held, Fire)) return;
        w32(Reload, 7); const u32 shot = make(load_vector(body), 4, 0x69); if (Europe && !shot) return;
        const u32 b = r32(shot + BODY); w16(b + ROLL, u32(roll)); w16(b + HEADING, r16(body + HEADING) + 0x800u); w16(b + PITCH, u32(-half(body + PITCH)));
    }
    void update() {
        guest(update_animation, e); add_to(ScrewAngle, 256); w16(r32(body + SKELETON) + 0x36, r32(ScrewAngle));
        w32(control + IDLE_SCRIPT, r32(IdleScripts + u32(chance(3)) * 4)); clear_bits(e + FLAGS2, Blinks); w8(control + UNHURT, 0);
        const Rail rail(route, body, e); const s32 way = rail.heading + 0x800; w32(WayHeading, u32(way));
        if (made_now(e)) submarine_starts(body);
        engine_sound(); look_ahead(); scrape();
        if (!r16(Health) && !r32(Wrecked)) wreck();
        leave_and_watch();
        if (r32(Wrecked)) return sink();
        if (r32(ViewHeld)) return;
        if (!has(e, Drawn)) return stop(body);
        pass_points(rail.at);
        if (fights()) turn_on_the_spot(); else travel(rail, way);
    }
};

// ---- What the Leviathan throws
void fireball(u32 e, u32 body) {                        // comes for the player until it is close. Scratch: 1, has been close
    const u32 scratch = r32(e + SCRATCH), player = r32(Player) ? player_body() : r32(BODY);
    add_half(body + HEADING, -0x800); w16(body + PITCH, u32(-half(body + PITCH)));
    if (made_now(e)) { set_scale(body, 0xcc); w16(body + HEALTH, 200); w16(body + DAMAGE, 2); sound(728, e); }
    add_half(body + HEALTH, -1); const s32 steps = half(body + HEALTH);
    if (steps < 1) return finish(e);
    if (r32(Player) && !r32(scratch)) { if (steps < 995) guest(missile_home, body, player, body, 400); if (distance(body, player) < 600) w32(scratch, 1); }
    Vector v = level_part(half(body + HEADING), half(body + PITCH), -1); v.z = sine4(half(body + PITCH)); set_speed(body, scaled(v, 4));
    const s32 roll = r16(body + ROLL) - half(body + TURN) * 2; w16(body + ROLL, u32(roll - s16(roll) / 15));
    add_half(body + HEADING, 0x800); w16(body + PITCH, u32(-half(body + PITCH))); w32(body + PITCH_SPEED, 0 - r32(body + PITCH_SPEED));
    if (Spot spot; marker(e, 0x6000006, spot)) particle(0x3a, spot);
}
bool fight_over() { return !r16(BossHealth) || r8(Busy); }

// Shots that turn to the player and go off by themselves after a while. Scratch: steps left. Class 2: 0x23 comes from the Leviathan and grows, 0x26 from its escort; the mine that wakes up uses it too.
void seeker(u32 e, u32 body) {
    const u32 script = r32(e + SCRIPT), scratch = r32(e + SCRATCH), kind = r8(e + KIND);
    if (made_now(e)) {
        set_scale(body, kind == 0x23 ? 0x66 : 0x200); w32(scratch, 227); w16(body + DAMAGE, 4);
        if (kind == 0x26) set_scale(body, r16(body + SCALE + 4) << 1);
    }
    if (kind == 0x23 && half(body + SCALE) < 0x200) set_scale(body, r16(body + SCALE) + 0x33u);
    if (fight_over()) finish(e);
    if (script) w32(script + WANTED, 0x4000007);
    { const Spot there(load_vector(player_body())); call(angle_to_point, body, there, body + ROLL_SPEED, body + ROLL, 0x66); }
    const s32 roll = r16(body + ROLL) - r16(body + TURN); w16(body + ROLL, u32(roll - s16(roll) / 10));
    set_speed(body, scaled(math::rotate_by_pitch_yaw(math::load_angles(body + ROLL), {word(ShotOffset), -20, word(ShotOffset + 8)}), 1024));
    const s32 steps = word(scratch); w32(scratch, u32(steps - 1)); if (steps < 0) w16(body + HEALTH, 0xffff);
    check_hit(e, body);
    if (has(e, Finished)) { if (kind == 0x68) effect(body, 0x1000080, 0x40080fb); else effect(body, 0x1000006, 0x40080e8); }
}
void lightning_ball(u32 e, u32 body) {                  // straight for the player. Scratch: steps left
    const u32 scratch = r32(e + SCRATCH), player = player_body();
    if (made_now(e)) { w32(scratch, 227); w16(body + DAMAGE, 4); set_scale(body, 0x200); }
    if (fight_over()) finish(e);
    const Vector way = math::normalise(math::minus(load_vector(player), load_vector(body))); set_speed(body, scaled(way, std::min(distance(player, body), 20)));
    const s32 steps = word(scratch); w32(scratch, u32(steps - 1)); if (steps < 0) w16(body + HEALTH, 0xffff);
    check_hit(e, body);
    if (has(e, Finished)) if (const u32 model = effect(body, 0x1000080, 0x40080fb)) set_scale(r32(model + BODY), 0x200);
}

// ---- The Leviathan: circles around the submarine, turns to sweep past, throws things from its mouth and claws; every seventh hit costs it one of twelve lives
constexpr u32 ShotClock = at(0x800a3cd4, 0x800a4078), HitsLeft = at(0x800a3cd8, 0x800a407c), Anger = at(0x800a3cdc, 0x800a4080), SweepClock = at(0x800a3ce0, 0x800a4084), BobClock = at(0x800a3ce4, 0x800a4088),
              SweepTo = at(0x800a3ce8, 0x800a408c), HeightTo = at(0x800a3cec, 0x800a4090), HeightNow = at(0x800a3cf0, 0x800a4094), Sweeps = at(0x800a3cf4, 0x800a4098), Middle = at(0x800a3ea8, 0x800a4250);
struct Leviathan {
    u32 e, body;
    bool calm() const { return !r8(Busy) && word(MessageWait) < 1; }                    // nobody speaks: the fight goes on

    void appear() {
        w32(MessageWait, 30); for (u32 a : {Anger, SweepClock, BobClock, TurnsOut, Won, HeightNow, Sweeps}) w32(a, 0);
        const u32 player = player_body(); copy_vector(body, player); copy_vector(Middle, body); set_scale(body, 0x1200);
        w16(BossHealthFull, 12); w16(BossHealth, 12); w32(HitsLeft, 6); set_radius(body, 0xa46);
    }
    void spit() {                                       // lightning, from its mouth, once it is angry
        const s32 anger = word(Anger); if (r8(Busy) || anger <= 0 || word(MessageWait) >= 1) return;
        if (r32(Sweeps) || word(ShotClock) % (anger == 1 ? 67 : 40)) return;
        const u32 ball = guest(spawn_like, body, 4, 0x68); if (Europe && !ball) return;
        const u32 b = r32(ball + BODY); const Spot spot;
        marker(e, 0x600001a, spot); store_vector(b, spot.get()); copy_angles(b + ROLL, body + ROLL);
        marker(e, 0x600001c, spot); set_speed(b, math::normalise(math::minus(spot.get(), load_vector(b))));
    }
    void take_hits() {
        if (const u32 by = r32(body + HIT_BY)) {
            if (calm()) { w32(body + HIT_WITH, 0); add_to(HitsLeft, -1); w16(r32(by + BODY) + DAMAGE, u32(-99)); }
            w32(body + HIT_BY, 0);
        }
        if (word(HitsLeft) < 0 && half(BossHealth) > 0) {
            if (Spot spot; marker(e, 0x6000016, spot, 0)) call(spawn_units, r32(spot), r32(spot + 4), r32(spot + 8), 4, 0x6a);
            w32(HitsLeft, 6); add_half(BossHealth, -1);
            if (half(BossHealth) == 8) { guest(message_start, 0x90001d5); w32(Anger, 1); }
            if (half(BossHealth) == 4) { guest(message_start, 0x90001d6); w32(Anger, 2); }
            if (half(BossHealth)) return;
            guest(message_start, 0x900012a);
        }
        if (!half(BossHealth) && word(TurnsOut) > 1023) { w32(r32(Helm) + FIGHTS, 0); finish(e); }
    }
    void bubbles(u32 from) { if (Spot spot; marker(e, from, spot, 0)) guest(particle_units, 0x3d, spot); }
    void sweep() {
        add_to(SweepClock, -13 - times(word(Anger), 10));
        if (word(SweepClock) < 0) {
            add_to(SweepClock, 4096); const s32 way = chance(2) ? -1 : 1, by = chance(1024) + 1024; w32(SweepTo, u32(half(body + HEADING) + way * by));
            w32(HeightTo, u32((chance(2000) - 1000) * 1024));
        }
        const s32 now = (sine(word(SweepClock)) >> 2) - 512; if (now < 1) { w32(Sweeps, 0); return; }
        w32(Sweeps, chance(2) != 0);                    // it holds its fire, but only in every other step
        const s32 hard = sine(now * 2) >> 2;
        w16(body + TURN, u32(-(within(turn_between(half(body + HEADING), word(SweepTo)), 22) * hard >> 10)));
        add_to(HeightNow, times(within(difference(word(HeightTo), word(HeightNow)), 100 << 10), hard) >> 10);
    }
    void move() {
        add_to(BobClock, 7 + times(word(Anger), 7));
        if (!r16(BossHealth)) { if (word(Won) < 1024) add_to(Won, 8); if (word(Won) >= 1024) add_to(TurnsOut, 16); }
        if (word(TurnsOut) > 1024) w32(TurnsOut, 1024);
        if (r8(Busy) || word(MessageWait) > 0 || r32(Won)) add_half(body + HEADING, turn_between(half(player_body() + HEADING), half(body + HEADING)) / 20);
        const s32 roll = r16(body + ROLL) + r16(body + TURN); w16(body + ROLL, u32(roll - s16(roll) / 10));
        const s32 won = word(Won), heading = half(body + HEADING) - 1024, pitch = half(body + PITCH), away = cosine(won * 2) * 140 >> 12, height = cosine(std::min(won * 4, 1024)) >> 2;     // beaten, it swims towards the player and sinks
        const s32 flat = cosine4(pitch), x = times(times(cosine4(heading), flat) >> 14, away), y = times(times(sine4(heading), flat) >> 14, away);
        const s32 z = times(sum(sine(pitch) * 560 + cosine(word(BobClock)) * 128, word(HeightNow)), height) >> 10;
        store_vector(body, {sum(word(Middle), x), difference(word(Middle + 4), y), difference(sum(word(Middle + 8), z), sine(won) * 256)});
    }
    void launch() {                                     // seekers, from one claw and then the other
        if (half(BossHealth) < 1) w32(ShotClock, 1); else add_to(ShotClock, 1);
        const s32 clock = word(ShotClock); if (clock != 100 && clock != 90) return;
        if (!r32(Sweeps) && calm()) {
            Vector from = load_vector(body); if (Spot claw; marker(e, clock == 90 ? 0x6000018 : 0x6000019, claw)) from = claw.get();
            if (const u32 shot = make(from, 2, 0x23)) copy_angles(r32(shot + BODY) + ROLL, body + ROLL);
        }
        if (clock > 99) w32(ShotClock, 0);
    }
    void update() {
        if (!fights()) { w16(BossHealthFull, 0); w16(BossHealth, 0); return finish(e); }
        if (made_now(e)) appear();
        add_to(MessageWait, -1); if (word(MessageWait) == -1) guest(message_start, 0x9000129);
        if (half(BossHealth) > 0) guest(hud_show_items, 0, 4);
        spit(); take_hits(); bubbles(0x6000017); sweep(); move();
        if (r32(Won)) for (u32 from : {0x6000016u, 0x6000018u, 0x6000019u, 0x600001au}) bubbles(from);
        launch();
    }
};

// ---- Its escort, and what drifts in the tunnels
void follow_chaser(u32 body, u32 angles, u32 e) {       // the escort's own route
    guest(path_follow, r32(ChaserRoute), e); const u32 route = r32(ChaserRoute);
    copy_vector(body, route); w16(angles + 4, r16(route + ROUTE_ANGLES + 4)); w16(angles + 2, r16(route + ROUTE_ANGLES + 2));
    const s32 roll = r16(angles) + half(route + ROUTE_TURN) * 2; w16(angles, u32(roll - s16(roll) / 20));
}
void chaser(u32 e, u32 body) {
    const u32 route = r32(e + ROUTE); w16(body + PITCH, 0x80);
    if (made_now(e)) { w32(ChaserRoute, route); set_scale(body, 0xc00); w32(route + ROUTE_SPEED, 85 << 10); w32(route + SHARPEST, 40); }
    follow_chaser(body, body + ROLL, e); add_to(ChaserWait, -1);
    if (word(ChaserWait) >= 0) return;
    w32(ChaserWait, 88); if (const u32 shot = guest(spawn_like, body, 2, 0x26)) copy_angles(r32(shot + BODY) + ROLL, body + ROLL);
}
void path_gunner(u32 e, u32 body) {                     // swims along a path; at some of its points it stops and shoots. Scratch: steps to the next shot
    const u32 script = r32(e + SCRIPT), route = r32(e + ROUTE), scratch = r32(e + SCRATCH);
    if (made_now(e)) {
        w16(body + DAMAGE, 10); w32(route + SHARPEST, 150); w32(route + ROUTE_SPEED, 80 << 10); set_bits(route + ROUTE_FLAGS, 0x24);
        if (const u32 kind = r8(e + KIND); kind == 0x24) set_scale(body, 0x1000); else if (kind == 0x25) set_scale(body, 0xc00);
    }
    auto want = [&](u32 animation) { if (r32(script + NOW) != 0x4000013) w32(script + WANTED, animation); };
    auto shoot = [&] {
        const u32 shot = guest(spawn_like, body, 4, 0x62); if (Europe && !shot) return;
        const u32 b = r32(shot + BODY), player = player_body(); const Vector way = math::normalise(math::minus(load_vector(player), load_vector(b)));
        set_speed(b, scaled(way, std::min(distance(player, b), 40))); w32(scratch, u32(chance(22) + 44));
    };
    if (r16(route + EVENT) == 1) {
        add_half(route + EVENT_VALUE, -1); if (!r16(route + EVENT_VALUE)) w16(route + EVENT, 0);
        want(0x4000018); add_to(scratch, -1); if (word(scratch) < 0) shoot();
    } else { guest(path_follow, route, e); copy_vector(body, route); copy_angles(body + ROLL, route + ROUTE_ANGLES); stop(body); want(0x4000007); }
    check_hit(e, body); burst_if_finished(e, body, 0x40080e8);
}
void drifting_mine(u32 e, u32 body) {
    const u32 scratch = r32(e + SCRATCH);
    if (made_now(e)) {
        set_scale(body, 0xcc); w32(scratch, 187); w16(body + DAMAGE, 8); w32(scratch + 4, u32(chance(4096)));
        set_radius(body, (r32(body + SIZE) & 0x3ffc) << 2); w16(body + CENTRE, r16(body + CENTRE) << 2);
    }
    mine_drifts(body); w16(body + TURN, u32(-100)); check_hit(e, body); burst_if_finished(e, body, 0x40080e7);
}
void still_mine(u32 e, u32 body) { if (made_now(e)) w16(body + DAMAGE, 5); check_hit(e, body); burst_if_finished(e, body, 0x40080e8); }
bool near_its_place(u32 placement, u32 body) {          // B: how near, 0 for never
    return half(placement + OPT_B) && math::distance({left(word(placement), 10), left(word(placement + 8), 10), left(word(placement + 4), 10)}, load_vector(body)) < tenths(placement + OPT_B);
}
void waking_mine(u32 e, u32 body) {                     // A: how near the player comes. B: is awake
    const u32 placement = r32(e + PLACEMENT);
    if (made_now(e)) { set_scale(body, 0xcc); w32(r32(e + SCRATCH), 227); w16(body + DAMAGE, 6); }
    if (distance_to_player_flat(body) < tenths(placement + OPT_A)) w16(placement + OPT_B, 1);
    if (r16(placement + OPT_B)) seeker(e, body);
}
void sinking_mine(u32 e, u32 body) {                    // A: how near the player comes. F: sinks. B: how near its place it goes off
    const u32 placement = r32(e + PLACEMENT);
    if (made_now(e)) { set_scale(body, 0xcc); w16(body + DAMAGE, 10); }
    check_hit(e, body); burst_if_finished(e, body, 0x40080e7);
    if (distance_to_player_flat(body) < tenths(placement + OPT_A)) w16(placement + OPT_F, 1);
    w16(body + TURN, 100); if (!r16(placement + OPT_F)) return;
    if (near_its_place(placement, body)) w16(body + HEALTH, 0xffff);
    w32(body + SPEED + 8, u32(std::max(difference(word(body + SPEED + 8), 4096), -(40 << 10))));
}
// Hangs in the water. A: 0 bobs, 1 rises when the player comes near, 2 as well but only for a while, 3 moves by how far aside he is (not how far above: the original reads the wrong axis). B: how near.
// Scratch: angle of the bobbing, height at the start, steps left
void hanging_mine(u32 e, u32 body) {
    const u32 placement = r32(e + PLACEMENT), scratch = r32(e + SCRATCH), z = body + 8; const s32 way = half(placement + OPT_A);
    if (made_now(e)) { w16(body + DAMAGE, 3); set_scale(body, 0x800); w16(body + OPACITY, 128); w32(scratch, 0); w32(scratch + 8, 200); w32(scratch + 4, r32(z)); }
    if (way == 0) { add_to(scratch, 100); w32(z, u32(sum(word(scratch + 4), cosine(word(scratch)) * 8))); }
    if (way >= 1 && way <= 3 && distance_to_player_flat(body) < tenths(placement + OPT_B)) {
        if (way > 1) { const s32 steps = word(scratch + 8); w32(scratch + 8, u32(steps - 1)); if (steps < 0) finish(e); }
        add_to(z, way < 3 ? 0x5000 : within(difference(word(player_body() + 4), word(body + 4)), 0x5000));
    }
    check_hit(e, body); burst_if_finished(e, body, 0x40080e8);
}

// ==== Truck (block 17)
constexpr u32 TruckAt = at(0x800a23bc, 0x800a27bc), PursuerRoute = at(0x800a23c0, 0x800a27c0), Shell = at(0x800a23c4, 0x800a27c4), Stopped = at(0x800a23c8, 0x800a27c8), InAir = at(0x800a23d0, 0x800a27d0), Slide = at(0x800a23d4, 0x800a27d4),
              TruckViewHeld = at(0x800a23d8, 0x800a27d8), Rise = at(0x800a23dc, 0x800a27dc), RocketAngles = at(0x800a23e0, 0x800a27e0), Dust = at(0x800a23e8, 0x800a27e8), Wheels = at(0x800a23f0, 0x800a27f0),
              Eye = at(0x800a2400, 0x800a2800), UnusedByte = at(0x800a241c, 0x800a281c), FireVolume = at(0x800a241d, 0x800a281d), SkidVolume = at(0x800a241e, 0x800a281e), RiseBefore = at(0x800a2420, 0x800a2820),
              RouteAtStart = at(0x800a24f0, 0x800a28f0), WheelOffsets = at(0x8009e338, 0x8009e6b8);
constexpr u32 Crushed = 0x4000015, Dead = 0x4000017;    // animations

void fuel_can(u32 e, u32 body) {
    if (made_now(e)) { set_radius(body, 400); add_to(body + 8, 200 << 10); }
    w16(body + OPACITY, half(Fuel) < 100 ? 255 : 196); add_half(body + HEADING, 90);
    if (half(body + TOUCHED) != 1 || half(Fuel) < 1) return;
    add_half(Fuel, 5); finish(e); effect(body, 0x1000024, 0x4008004); sound(1115, e); if (half(Fuel) > 100) w16(Fuel, 100);
}
void path_follower(u32 e, u32 body) { const u32 route = r32(e + ROUTE); guest(path_follow, route, e); copy_angles(body + ROLL, route + ROUTE_ANGLES); copy_vector(body, route); }
void debris(u32 e, u32 body) {                          // torn off the side of the truck
    const u32 truck = player_body();
    if (made_now(e)) {
        copy_angles(body + ROLL, truck + ROLL); add_half(body + PITCH, 0x800);
        const s32 way = half(truck + HEADING) + (half(body + TURN) < 0 ? 1024 : -1024); w32(body + SPEED + 8, math::gameplay_random() + 0x5000); w32(body + SPEED, u32(sine4(way))); w32(body + SPEED + 4, u32(cosine4(way)));
        w16(body + SCALE + 4, u32(chance(10) * 0x66));
    }
    const s32 steps = half(body + HEALTH); add_half(body + HEALTH, -1); if (steps == 1) finish(e);
}
void dust(u32, u32 body) { copy_vector(body, player_body()); copy_angles(body + ROLL, player_body() + ROLL); }         // under the wheels, drawn only while the truck skids

// Comes over the truck from behind in an arc and strikes ahead of it. Scratch: behind the truck, steps at which it comes down, height, angle of its weaving, floor, height to keep
void rocket(u32 e, u32 body) {
    const u32 behind = r32(e + SCRATCH), comes_down = behind + 4, height = behind + 8, weave = behind + 12, floor = behind + 16, keep = behind + 20, route = r32(e + ROUTE), truck = player_body();
    if (made_now(e)) {
        far_sound(1170, e); guest(find_floor, body); w32(behind, u32(-100)); w32(comes_down, u32(chance(10) + 10)); w32(height, 1200); w32(weave, u32(-100)); w32(keep, 1200); w32(floor, r32(body + FLOOR));
        copy_angles(RocketAngles, truck + ROLL);
        for (int i = 0; i < 65; ++i) guest(particle_spawn, i < 50 ? 0x34 : 0x35, body, u32(half(truck + SECTION)), e);
    }
    const Vector from = load_vector(truck); store_vector(body, from);
    for (u32 a : {4u, 2u}) add_half(RocketAngles + a, turn_between(half(truck + ROLL + a), half(RocketAngles + a)) / 10);
    const s32 swing = word(weave); const Vector offset{sine4(swing) / 60, -word(behind), sum(word(height), cosine4(times(swing, 3)) / 30)};
    store_vector(body, plus_vector(from, scaled(math::rotate_by_pitch_yaw(math::load_angles(RocketAngles), offset), 1024)));
    if (route) {
        const Rail rail(route, body, e); const s32 far = distance_flat(load_vector(body), rail.at);
        if (rail.wide < far) { const s32 way = math::look_at(load_vector(body), rail.at).z, by = s16((far - rail.wide) / 10); add_to(body, -(sine4(way) * by)); add_to(body + 4, -(cosine4(way) * by)); }
    }
    if (half(body + HEALTH) > 64) add_to(behind, 50);
    w32(floor, r32(body + FLOOR)); w16(body + SECTION, guest(section_at_position, body, 0)); guest(find_floor, body);
    if (sum(word(body + FLOOR), 1500 << 10) < word(floor)) w32(body + FLOOR, r32(floor));       // not into a pit
    if (half(body + HEALTH) > word(comes_down)) { add_to(weave, 50); add_to(height, difference(word(keep), difference(word(body + 8), word(body + FLOOR)) >> 10)); } else add_to(height, -100);
    if (word(keep) > 600) add_to(keep, -10);
    add_half(body + HEALTH, -1);
    { Vector lamp = load_vector(body); lamp.z = std::max(difference(lamp.z, 50 << 10), word(body + FLOOR)); const Spot spot(lamp); guest(light_add, 4, spot, 0x46a0ff, 3); }
    if (const s32 steps = half(body + HEALTH)) { if (word(floor) < word(body + 8)) return; if (steps > 0) w32(body + 8, r32(floor)); }
    effect(body, 0x100000e, 0x40080f5); silence(e, 1170); far_sound(1113, e); finish(e);
}

// ---- The player's update: the truck. Its shell, a second object ahead of it, feels the walls; three more feel the floor under the wheels: 0 and 1 at the sides, 2 at the other end.
struct Truck {
    u32 e, body, route, placement, control, script, truck = r32(TruckAt);
    bool scorches = false;                              // the floor under it does harm

    u32 now() const { return r32(script + NOW); }
    static bool runs() { return half(Fuel) > 0 && half(Health) > 0; }
    s32 speed() const { return word(truck + TRUCK_SPEED); }
    void set_animation(u32 a) { w32(script + WANTED, a); guest(request_animation, e, 1); }
    bool alive() { return !is_class(now(), 13) && !is_class(now(), 14); }               // no animation of dying yet
    void kill(u32 animation) { w16(Health, 1); hurt_player(1, r32(Player), false); set_animation(animation); }
    void smoke(s32 above) { if (const u32 p = particle(0x33, body); !Europe || p) add_to(p + 0x10, above); }

    void start() {
        w32(TruckViewHeld, 0); w32(Stopped, 0); w32(InAir, 0); w16(e + LISTED, r16(e + LISTED) | InShade); guest(lists_relink, e);
        for (u32 i = 0; i < ROUTE_WORDS; ++i) w32(RouteAtStart + i * 4, r32(route + i * 4));
        w32(Slide, 0); w8(SkidVolume, 0); w8(FireVolume, 0); w8(UnusedByte, 0);
        w32(Shell, make_owned(load_vector(body), 4, 0x55, e)); if (const u32 shell = r32(Shell)) { const u32 b = r32(shell + BODY); set_radius(b, 0x280); w16(b + CENTRE, 80); }
        for (u32 i = 0; i < TRUCK_BYTES; i += 4) w32(truck + i, 0);
        w32(truck + TRUCK_HEADING, u32(half(body + HEADING))); add_half(body + HEADING, -0x800);
        w32(Dust, make_owned(load_vector(body), 4, 0x6e, e));
        copy_vector(truck + WAS_AT, body); w16(body + CENTRE, 160); w16(body + DAMAGE, 0); set_radius(body, 0x280); w16(truck + FUEL_CLOCK, 30); w16(Fuel, FullTank); w16(FuelFull, FullTank); w16(truck + TURNING_STEPS, 0);
        for (u32 i = 0; i < 3; ++i) { const u32 b = r32(guest(spawn_like, body, 4, 0x54) + BODY); set_radius(b, 200); w32(Wheels + i * 4, b); }        // the later version stops for good if there is no room
        set_camera(4, 0, e, 0, 0);
    }
    void wait_on_path() {                               // a scene shows it from outside
        guest(model_lights, e, 0); volume(e, 0, 1116);
        copy_vector(body, Spot(Rail(route, body, e).at)); add_to(body, -(sine(half(body + HEADING)) >> 7)); add_to(body + 4, -(cosine(half(body + HEADING)) >> 7));
        const Rail rail(route, body, e); store_vector(route, rail.at); w16(body + ROLL, 0); w16(body + PITCH, r16(route + ROUTE_ANGLES + 2)); w16(body + HEADING, u32(rail.heading));
    }
    void slide(s32 side) {
        const s32 way = half(body + HEADING) + side * 1024, by = word(Slide);
        add_to(body, times(sine4(way), by) >> 10); add_to(body + 4, times(cosine4(way), by) >> 10);
    }
    void skid() {
        const u32 cloud = r32(Dust); if (!Europe || cloud) set_bits(cloud, Drawn);
        w8(SkidVolume, 255); volume(e, 255, 1111);
    }
    void feel_floor() {                                 // kinds: 8 and 0x10 slope to a side, 0x20 rough or down to one side, 0x40 to the other, 0x80 does harm
        clear_bits(e + FLAGS2, Skids); const u32 cloud = r32(Dust); if (!Europe || cloud) clear_bits(cloud, Drawn);
        u32 kinds = guest(floor_flags, body, 0);
        if (!kinds) {
            w32(Slide, 0); if (r16(body + DAMAGE)) add_half(body + DAMAGE, -10);
            if (r8(SkidVolume)) add_byte(SkidVolume, -15);
            return volume(e, r8(SkidVolume), 1111);
        }
        for (u32 slope : {0x10u, 8u}) {
            if (!(kinds & slope)) continue;
            if (slope == 8) skid();
            if (kinds & 0x20) { slide(1); kinds &= ~0x20u; }
            if (kinds & 0x40) { slide(-1); kinds &= ~0x40u; }
            if (word(Slide) < 4096) add_to(Slide, 0x199);
            kinds &= ~slope;
        }
        if (kinds & 0x20) { skid(); kinds &= ~0x20u; set_bits(e + FLAGS2, Skids); }
        if (kinds & 0x80) { scorches = true; kinds &= ~0x80u; add_half(body + DAMAGE, 10); } else kinds &= ~0x100u;
        guest(ground_effects, e, body, kinds);
    }
    bool crushed() {                                    // against a wall or something solid, while it burns up or falls
        const u32 shell = r32(Shell); if ((!r16(body + DAMAGE) && now() != Crushed) || !shell) return false;
        const u32 b = r32(shell + BODY); if (now() != Crushed) guest(object_vs_objects, shell, b);
        if (!has(b + BODY_FLAGS, Pushed)) return false;
        stop(body); if (alive()) { kill(Crushed); if (!playing(e, 1117)) far_sound(1117, e); }
        if (word(Steps) % 5 == 0) smoke(200 << 10);
        return true;
    }
    bool lost() {                                       // it fell or burnt for too long: it rolls out while the camera stays
        if (half(body + DAMAGE) < 150 && !r32(Stopped)) return false;
        w32(Stopped, 1); for (u32 list : {u32(InShade), u32(OnFloor)}) if (r16(e + LISTED) & list) { w16(e + LISTED, r16(e + LISTED) & ~list); guest(lists_relink, e); }
        if (alive()) kill(Dead);
        add_half(truck + WOBBLE, 1); for (u32 a : {0u, 4u}) w32(body + SPEED + a, u32(times(word(body + SPEED + a), 0x3e1) >> 10));
        for (u32 a : {0u, 2u, 4u}) w16(body + SCALE + a, u32(half(body + SCALE + a) * 0xf3 >> 8));
        if (chance(3) == 0 && half(truck + WOBBLE) > 10) particle(0x28, body);
        if (!r32(TruckViewHeld)) { w32(TruckViewHeld, 1); set_camera(3, r32(r32(Camera) + BODY), e, body, 120); }
        return true;
    }
    void burn() {                                       // hit by fire, bullets of kind 10 or 12
        if (const u32 by = r32(body + HIT_BY)) {
            if (r8(by + SIDE) == 4 && r8(r32(by + BODY) + STEP) == 100 && (r8(by + KIND) == 12 || r8(by + KIND) == 10)) w16(truck + BURNING, 120);
            w32(body + HIT_BY, 0);
        }
        if (!r16(truck + BURNING)) { if (r8(FireVolume)) add_byte(FireVolume, -51); return volume(e, r8(FireVolume), 1116); }
        if (r8(FireVolume) != 255) add_byte(FireVolume, 51);
        volume(e, r8(FireVolume), 1116); add_half(truck + BURNING, -1);
        if (half(truck + BURNING) % 20 == 0) hurt_player(1, r32(Player), false);
        if (!(r16(truck + BURNING) & 1)) smoke(300 << 10);
    }
    bool steer() {                                      // whether the driver has it in his hands
        const bool drives = !r16(body + DAMAGE) && runs(); const u32 steering = truck + STEER;
        const s32 stick = (drives ? half(PadAcross) : 0) * 0x133 >> 8; w32(steering, u32(times(stick, 1024 - std::min(magnitude(speed() / 100), 0x333)) >> 10));
        if (route) {                                    // never more than 40 degrees off the road
            constexpr s32 Most = 0x1c7; const Rail rail(route, body, e); const s32 off = turn_between(half(body + HEADING), rail.heading);
            if (off < -Most) { add_half(body + HEADING, -(off + Most)); if (word(steering) < 0) w32(steering, 0); }
            if (off > Most) { add_half(body + HEADING, -(off - Most)); if (word(steering) > 0) w32(steering, 0); }
        }
        w32(truck + SPEED_BEFORE, u32(speed())); const s32 turning = times(word(steering), speed()) / (50 << 10); w32(truck + TURNING, u32(turning));
        const s32 lean_speed = sum(word(truck + LEAN_SPEED), times(turning, 200)), lean = sum(word(truck + LEAN), lean_speed); w32(truck + LEAN, u32(lean));
        w32(truck + LEAN_SPEED, u32(times(difference(lean_speed, times(lean, 0x66) >> 10), 0x333) >> 10));
        if (has(e + FLAGS2, Skids)) add_half(truck + WOBBLE, 1);
        if (!has(e + FLAGS2, Skids) || half(truck + WOBBLE) > 359) w16(truck + WOBBLE, 0);
        return drives;
    }
    void roll_on(bool drives) {
        s32 aside = 0; const s32 turning = word(truck + TURNING);
        if (magnitude(turning) > 30 && half(truck + TURNING_STEPS) > 5) { aside = sine(turning - sign(turning) * 30) * 20 >> 8; w32(truck, u32(times(speed(), 0x3eb) >> 10)); }       // the back swings out
        aside += sine(half(truck + WOBBLE) * 60) >> 8;
        const Vector v = math::rotate_by_pitch_yaw({0, 0, s16(0u - r16(truck + TRUCK_HEADING))}, {aside, -(speed() >> 10), 0}); w32(body + SPEED, u32(left(v.x, 10))); w32(body + SPEED + 4, u32(times(v.y, -1024)));
        const s32 slowest = half(placement + OPT_B) * 1024, push = half(placement + OPT_C), fastest = half(placement + OPT_D) * 1024, pitch = half(body + PITCH);
        if (runs() && drives) { if (has(Held, Brake) && slowest < speed()) add_to(truck, -(push * controls::push(controls::Brake) / 256)); if (has(Held, Fire) && speed() < slowest + (fastest - slowest) * controls::push(controls::Go) / 256) add_to(truck, push); }      // a trigger part of the way: a softer brake, a speed in between
        w32(truck, u32(times(speed(), drives ? 0x3e1 : 0x3f5) >> 10));
        if (pitch < 0 && runs()) add_to(truck, -sine4(pitch));                          // downhill
        if (speed() < slowest && runs()) add_to(truck, push);
    }
    void place_eye() {                                  // of the camera behind the truck: it swings out in a bend
        const s32 pitch = half(body + PITCH), turning = word(truck + TURNING); const u32 swing = truck + VIEW_SWING, tilt = truck + VIEW_PITCH, view_roll = control + ROLL_OF_VIEW; auto fade = [](u32 a) { w16(a, u32(half(a) * 0x399 >> 10)); };
        if (half(tilt) != pitch) add_half(tilt, pitch / 10);
        fade(tilt); add_half(truck + VIEW_STEER, s32(r32(truck + STEER))); fade(truck + VIEW_STEER);
        const s32 way = half(swing) + half(truck + VIEW_STEER) + 0x800; const Angles angles{s16(r16(body + ROLL)), s16(-half(tilt)), s16(r16(truck + TRUCK_HEADING))};
        const Vector eye{times(sine4(way), word(EyeBehind)) >> 14, times(cosine4(way), word(EyeBehind)) >> 14, word(EyeAbove)};
        if (!turning) { w16(truck + TURNING_STEPS, 0); fade(swing); if (!scene_runs()) fade(view_roll); }
        else {
            add_half(truck + TURNING_STEPS, 1);
            if (magnitude(half(swing)) < 200 && half(truck + TURNING_STEPS) > 7) { add_half(swing, -(times(turning, 0x2cc) >> 10)); if (!scene_runs()) add_half(view_roll, times(turning, 0xcc) >> 10); }
        }
        store_vector(Eye, plus_vector(scaled(math::rotate_by_pitch_yaw(angles, eye), 1024), load_vector(body)));
    }
    void keep_pace() {
        w32(r32(PursuerRoute) + ROUTE_SPEED, distance(r32(PursuerRoute), body) <= 2000 ? 0 : 100 << 10);
        copy_vector(truck + IS_AT, body); for (auto [a, by] : {std::pair{0u, 0x3fa}, {4u, 0x3fa}, {8u, 0x3e1}}) w32(body + SPEED + a, u32(times(word(body + SPEED + a), by) >> 10));
        store_vector(truck + WENT, math::minus(load_vector(truck + IS_AT), load_vector(truck + WAS_AT))); copy_vector(truck + WAS_AT, body);
    }
    static u32 wheel(u32 i) { return r32(Wheels + i * 4); }
    static s32 under(u32 i) { return word(wheel(i) + FLOOR); }
    void feel_wheels() {
        const Angles turned = math::load_angles(body + ROLL);
        for (u32 i = 0; i < 3; ++i) {
            const u32 w = wheel(i); store_vector(w, plus_vector(load_vector(body), scaled(math::rotate_by_pitch_yaw(turned, load_vector(WheelOffsets + i * 12)), 1024))); add_to(w + 8, 200 << 10);
            w16(w + SECTION, guest(section_at_position, w, 0)); if (r16(r32(Sections) + u32(half(w + SECTION) * 10)) & 0xf00) guest(find_floor, w); else w32(w + FLOOR, r32(body + 8));
        }
    }
    void lie_on_floor() {                               // turns nose and sides to it, unless it just dropped away
        w32(RiseBefore, r32(Rise)); const s32 rise = difference(under(2), word(body + 8)), changed = made_now(e) ? 0 : difference(rise, word(Rise)); w32(Rise, u32(rise));
        if (magnitude(changed) >= 20 << 10) return;
        auto soft = [](s32 off) { return u32(magnitude(off) < 0x133 ? off : off / 10); };
        w32(body + PITCH_SPEED, soft(turn_between(1024 - half(body + PITCH), direction(200, difference(under(2), under(0)) >> 10))));
        w32(body + ROLL_SPEED, soft(turn_between(direction(100, difference(under(0), under(1)) >> 10), half(body + ROLL) + 1024)));
    }
    void fall_or_land() {
        const s32 drop = difference(under(0), word(body + 8)); const u32 fall = body + SPEED + 8;
        if (drop < -(70 << 10)) {
            w32(InAir, 1); volume(e, 0, 1100); if (!playing(e, 1103)) sound(1103, e, 255, 0x7800, 0x1e000);
            if (!scorches) w16(body + DAMAGE, 20);
            add_to(fall, drop < (half(body + CENTRE) + 50) * -2048 ? -4096 : -0x2400); return;
        }
        w32(fall, u32(drop)); volume(e, 255, 1100);
        if (r32(InAir)) { if (playing(e, 1103)) silence(e, 1103); sound(1104, e, 255, 0x7800, 0x1e000); w32(InAir, 0); }
    }
    void turn_and_use_fuel() {
        add_to(truck + TRUCK_HEADING, word(truck + TURNING)); for (u32 a : {ROLL_SPEED, PITCH_SPEED}) w32(body + a, u32(times(word(body + a), 0x3f5) >> 10));
        const u32 clock = truck + FUEL_CLOCK; if (!scene_runs()) add_half(clock, -1);
        if (!r16(clock)) w16(clock, 30);
        if (half(clock) % 30 == 0 && half(Fuel) > 0) add_half(Fuel, -1);
        guest(hud_show_items, 0, 6);
    }
    void move_dust() {
        const u32 cloud = r32(Dust); if (Europe && !cloud) return;
        const u32 b = r32(cloud + BODY); store_vector(b, plus_vector(load_vector(body), load_vector(body + SPEED)));
        w16(b + ROLL, u32(r16(body + ROLL)) + r16(body + ROLL_SPEED)); w16(b + PITCH, u32(r16(body + PITCH)) + r16(body + ROLL_SPEED + 2)); w16(b + HEADING, u32(r16(body + HEADING)) + r16(body + PITCH_SPEED)); w32(b + 8, u32(under(0)));
    }
    void throw_debris(u32 from, s32 side) {
        for (int i = 0; i < 2; ++i) {
            const Spot spot; if (!marker(e, from, spot)) continue;
            if (const u32 piece = make_owned(spot.get(), 4, 0x6f, e); !Europe || piece) copy_vector(r32(piece + BODY) + SPEED, body + SPEED);
            const u32 p = particle(0x27, spot); if (Europe && !p) continue;
            w32(p + 0x1c, math::gameplay_random() + 0x5000); w32(p + 0x14, u32(sine4(half(body + HEADING) + side))); w32(p + 0x18, u32(cosine4(half(body + HEADING) + side)));
            w8(p + 0x24, u32(chance(128) + 127)); w8(p + 0x25, u32(chance(128) + 127)); w8(p + 0x26, 0);
        }
    }
    void scrape_walls() {                               // the shell runs to the nose; what holds it back turns the truck away
        const Spot nose; if (!marker(e, 0x7000016, nose) || !r32(Shell)) return;
        const u32 b = r32(r32(Shell) + BODY); const Vector to = nose.get(), half_way = shifted(scaled(math::minus(to, load_vector(b)), 512), 10);
        for (int i = 0; i < 2; ++i) { store_vector(b, plus_vector(load_vector(b), half_way)); w16(b + SECTION, guest(section_at_position, b, 0)); guest(object_vs_map, r32(Shell)); }
        const s32 off = std::max(magnitude(difference(word(b), to.x)), magnitude(difference(word(b + 4), to.y)));
        if (off <= 1024) return;
        if (off > 160 << 10) w16(body + DAMAGE, 50);
        if (half(Health) > 0 && !playing(e, 1106) && !playing(e, 1107) && !playing(e, 1108) && !playing(e, 1109)) far_sound(u32(chance(4) + 1106), e);
        if (!scene_runs()) hurt_player(1, r32(Player), false);
        guest(turn_towards, body, b, body, 1024); const s32 turn = half(body + TURN); add_half(body + HEADING, turn); add_to(truck + TRUCK_HEADING, turn);
        if (half(Health) > 0 && !scene_runs()) throw_debris(turn < 0 ? 0x7000018 : 0x7000017, turn < 0 ? 1024 : -1024);
        w16(body + TURN, 0);
    }
    void engine() {
        if (const bool puffs = math::gameplay_random() & 1; puffs && runs()) if (Spot pipe; marker(e, 0x7000019, pipe)) particle(0x28, pipe);
        if (!r16(Health)) { volume(e, 0, 1100); if (now() != Dead) set_animation(Dead); }
        const s32 fuel = r16(Fuel);
        if (fuel >= 1 && fuel <= 4 && !scene_runs()) { if (!playing(e, 1101)) sound(1101, e, 255, 0x7800, 0x1e000); } else if (playing(e, 1101)) silence(e, 1101);
        if (r16(Fuel)) return;
        if (playing(e, 1100)) volume(e, 0, 1100);
        if (r16(Health) && now() != Dead) kill(Dead);
    }
    void update() {
        clear_bits(e + FLAGS2, Blinks); w8(body + GROUND, 2); w32(Stopped, 0); clear_bits(e, 0x9005);
        if (made_now(e)) start();
        else {
            if (has(placement + STATE, Waits)) return wait_on_path();
            if (scene_holds()) return;
            if (!playing(e, 1100)) far_sound(1100, e);
            for (u32 id : {1111u, 1116u}) if (!playing(e, id)) sound(id, e, 0, 0x25800, 0x32000);
            feel_floor(); if (crushed() || lost()) return;
            w16(body + HEADING, r32(truck + TRUCK_HEADING) + 0x800); guest(model_lights, e, 0);
        }
        burn(); const bool drives = steer(); roll_on(drives); place_eye(); keep_pace(); feel_wheels(); lie_on_floor(); fall_or_land(); turn_and_use_fuel(); move_dust(); scrape_walls(); engine();
        if (r8(control + CAMERA_MODE) != 4 && speed() >= 10 << 10) set_camera(4, 0, e, 0, 0);
    }
};

// ==== Flight (block 20)
constexpr u32 BlinkSteps = at(0x800a18b8, 0x800a1c50), Slam = at(0x800a1a7c, 0x800a1e14), SplashVolume = at(0x800a1a80, 0x800a1e18), DeathSteps = at(0x800a1a84, 0x800a1e1c), FlightStrain = at(0x800a1a90, 0x800a1e28),
              FlightReload = at(0x800a1a94, 0x800a1e2c), FlightEngineWait = at(0x800a1aa4, 0x800a1e3c);
constexpr u32 Hurt = 0x4000013, Falls = 0x4000016, Attacks = 0x4000018;                  // animations
Vector ahead(s32 heading, s32 pitch, s32 by) { const Vector v = level_part(heading, pitch, 1); return {times(v.x, by) >> 10, times(v.y, by) >> 10, times(sine4(pitch), by) >> 10}; }

void flame_on_player(u32 e, u32 body) {
    const u32 player = player_body();
    if (made_now(e)) { const s32 way = chance(50) < 25 ? 1 : -1; w16(body + ROLL, u32(half(player + ROLL) + way * (chance(30) * 4096 / 360))); }
    copy_vector(body, player); w16(body + PITCH, r16(player + PITCH)); w16(body + HEADING, r16(player + HEADING));
    const s32 steps = half(body + HEALTH); add_half(body + HEALTH, -1); if (steps == 1) finish(e);
}
void bomb(u32 e, u32 body) {
    if (made_now(e)) { w16(body + DAMAGE, 10); w32(body + SPEED + 8, u32(-0x5000)); }
    add_half(body + HEALTH, -1);
    if (half(body + DAMAGE) != -1 && half(body + HEALTH) > 0 && !has(body + BODY_FLAGS, Pushed)) return;
    far_sound(1687, e); for (int i = 0; i < 4; ++i) particle(0x2d, body);
    finish(e);
}

// An enemy that sits on a bone of its carrier. The carrier's animation tells it, through STEP there: 100 starts or ends its fire, 200 drops a bomb. Scratch: +0xc its speed once it falls, +0x10 not used
constexpr u32 FALL_SPEED = 0x0c;
struct Flyer {
    u32 e, body, skeleton, script, scratch, carrier;
    u32 now() const { return r32(script + NOW); }

    void be_hit() {
        if (r32(body + HIT_BY)) { if (now() != Hurt) w32(script + WANTED, Hurt); far_sound(u32(chance(4) + 1680), e); w32(body + HIT_BY, 0); }
        if (has(body + BODY_FLAGS, Pushed)) w16(body + HEALTH, 0);
        if (half(body + HEALTH) >= 1 && half(body + DAMAGE) != -1) return;
        if (now() != Falls) { w32(script + WANTED, Falls); guest(request_animation, e, 1); if (chance(100) < 50) far_sound(1685, e); }
        if (!(r32(Steps) & 1)) particle(0x2c, body);
    }
    void fall() {
        const s32 by = sum(word(scratch + FALL_SPEED), 512); w32(scratch + FALL_SPEED, u32(by));
        if (half(body + PITCH) > -1024) add_half(body + PITCH, -(by >> 10));
        Vector v = ahead(half(body + HEADING), half(body + PITCH), by);
        if (s16(magnitude(half(skeleton + 0x18))) < 1024) { v.x = difference(0, v.x); v.y = difference(0, v.y); }         // it looks the other way while it tumbles
        if (has(body + BODY_FLAGS, PushedByMap)) v = {0, 0, 0};
        set_speed(body, v);
    }
    void ride(u32 holder, u32 bones) {
        s32 x, y; math::rotate_2d(s16(half(holder + HEADING) - 0x800), word(bones + 8) >> 10, word(bones + 12) >> 10, x, y);
        if (r8(e + KIND) == 0x36) set_scale(body, r16(bones + 0x1a));
        store_vector(body, plus_vector(load_vector(holder), {left(x, 10), left(y, 10), word(bones + 16)})); copy_angles(body + ROLL, holder + ROLL);
        if (r8(holder + STEP) == 100) { w8(body + STEP, 1u - r8(body + STEP)); w8(holder + STEP, 0); }
        if (r8(body + STEP) && !spit_fire()) return;
        if (r8(holder + STEP) == 200) { make(load_vector(body), 4, 0x7d); w8(holder + STEP, 0); }
    }
    bool spit_fire() {                                  // false: no place for the flame, and no bomb either then
        const u32 player = player_body(); if (now() != Attacks && now() != Hurt) w32(script + WANTED, Attacks);
        const Spot mouth, front; if (!marker(e, 0x7000004, mouth, 0)) return false;
        const Vector from = mouth.get(); if (const Spot spot(scaled(from, 1024)); !(r32(Steps) & 1) && now() == Attacks) particle(u32(chance(3) + 0x2f), spot);
        if (!marker(e, 0x7000005, front, 0)) return false;
        const Vector end = plus_vector(scaled(front.get(), 10), scaled(from, -9));
        if (!(r32(Steps) & 3)) if (const u32 fire = call(spawn_units, u32(from.x), u32(from.y), u32(from.z), 4, 0x82)) {
            const u32 b = r32(fire + BODY); const Angles a = math::look_at(end, from); w16(b + ROLL, u32(a.x)); w16(b + PITCH, u32(a.y)); w16(b + HEADING, u32(a.z)); const s32 c = cosine4(a.y);
            set_speed(b, {times(sine4(a.z), c) >> 10, times(cosine4(a.z), c) >> 10, sine(a.y) >> 8});
        }
        const Spot who(shifted(load_vector(player), 10)), a(from), b(end), nearest;
        const s32 far = s32(guest(nearest_on_segment, who, a, b, nearest)) >> 10;
        if (left(word(player + SIZE), 16) >> 18 <= far || (r32(Steps) & 1) || has(r32(Player) + FLAGS2, Blinks)) return true;
        add_half(player + HEALTH, -6); hurt_player(6, r32(Player), true); w8(BlinkSteps, 60); far_sound(u32(chance(4) + 1690), e);
        if (!(r32(Steps) & 3)) { const u32 kind = chance(50) < 25 ? 0x85 : 0x86; make(load_vector(player), 4, kind); }
        return true;
    }
    void update() {
        if (made_now(e)) { w16(body + DAMAGE, 10); w32(body + HIT_BY, 0); w8(body + STEP, 0); w32(scratch + FALL_SPEED, 1024); w32(scratch + 0x10, math::gameplay_random() & 1 ? 1 : 0xffffffff); }
        be_hit();
        if (carrier) {
            const u32 holder = r32(carrier + BODY), bones = r32(holder + SKELETON);
            if (half(body + HEALTH) < 1) fall(); else ride(holder, bones);
            guest(update_animation, e); w32(skeleton + 0x14, r32(bones + 0x14)); w16(skeleton + 0x18, r16(bones + 0x18));
        }
        if (half(body + HEALTH) < 15 && (math::gameplay_random() & 1)) particle(0x2b, body);
        if (has(e, Finished) && carrier) finish(carrier);
    }
};

void under_owner(u32 e, u32 body) {                     // on the path, below the one that made it
    const u32 owner = r32(e + OWNER); if (!owner) return;
    const Rail rail(r32(owner + ROUTE), r32(owner + BODY), 0); store_vector(body, rail.at); w16(body + HEADING, u32(rail.heading + 0x800));
}
void reflection(u32 e, u32 body) {                      // upside down in the water, fainter the higher its owner flies
    const u32 owner = r32(e + OWNER); if (!owner) return;
    const u32 of = r32(owner + BODY); const s32 water = Rail(r32(owner + ROUTE), of, 0).at.z; const Vector there = load_vector(of);
    const s32 z = difference(difference(times(water, 2), there.z), 100 << 10), deep = difference(water, z); store_vector(body, {there.x, there.y, z});
    w16(body + OPACITY, deep < 255 << 10 ? u32(128 - (deep >> 10) / 2) : 0); w16(body + ROLL, u32(0x800 - half(of + ROLL))); w16(body + PITCH, u32(-half(of + PITCH))); w16(body + HEADING, r16(of + HEADING));
}
void turret(u32 e, u32 body) {
    const Angles to = math::look_at(load_vector(player_body()), load_vector(body)); w16(body + HEADING, u32(to.z + 0x800));
    if (chance(50)) return;
    Spot muzzle; if (!marker(e, 0x7000016, muzzle)) return;                             // the original stops for good then: every turret has this marker
    if (const u32 shot = make(muzzle.get(), 4, 0x7c)) { const u32 b = r32(shot + BODY); w16(b + ROLL, u32(to.x)); w16(b + PITCH, u32(to.y)); w16(b + HEADING, r16(body + HEADING)); }
}
void carrier(u32 e, u32 body) {                         // unseen; its animation leads an enemy past the player. A: which way. B: height as the player's. C: how it goes along with him
    const u32 placement = r32(e + PLACEMENT), started = r32(e + SCRATCH), player = player_body();
    if (r32(started)) {
        const s32 height = word(player + 8); if (half(placement + OPT_B) == 1) w32(body + 8, u32(height)); if (half(placement + OPT_B) == 2) w32(body + 8, u32(sum(height, difference(height, word(body + 8)) / 5)));
        const s32 how = half(placement + OPT_C); if (how == 0 || how == 1) { w32(body, r32(player)); w32(body + 4, r32(player + 4)); }
        if (how == 0 || how == 2) w16(body + TURN, u32((half(player + HEADING) - (half(body + HEADING) - 0x800)) / 10));
        if (how == 4) { w32(body + SPEED, u32(sine(half(body + HEADING)) * 32)); w32(body + SPEED + 4, u32(cosine(half(body + HEADING)) * 32)); }
    }
    if (!made_now(e)) return;
    w32(started, 1); if (!half(placement + OPT_C)) w16(body + HEADING, r16(player + HEADING) + 0x800u);
    const u32 way = u32(half(placement + OPT_A)), animation = 0x40080bc + (way ? way - 1 : 0); w32(r32(e + SCRIPT) + NOW, animation); w32(r32(e + SCRIPT) + WANTED, animation); guest(request_animation, e, 1);    // 0 to 8; the original stops for good at others
    const u32 kind = r8(e + KIND), bones = r32(body + SKELETON); if (kind < 0x31 || kind > 0x33) return;
    make_owned(plus_vector(load_vector(body), load_vector(bones + 8)), 2, kind == 0x31 ? 0x36 : kind == 0x32 ? 0x38 : 0x37, e);
}
void flight_shot(u32 e, u32 body) {
    if (made_now(e)) { w16(body + DAMAGE, 10); Vector v = level_part(half(body + HEADING), half(body + PITCH), 1); v.z = sine4(half(body + PITCH)); set_speed(body, {times(v.x, -30), times(v.y, -30), times(v.z, 30)}); }
    add_half(body + HEALTH, -1); if (half(body + DAMAGE) == -1 || half(body + HEALTH) <= 0) finish(e);
}

// ---- The player's update: the Ketak in flight. Scratch: speed, angle of its bobbing while it hardly moves
struct Flight {
    u32 e, body, route, placement, control, script, scratch;
    static constexpr s32 Top = 0x2000, Low = 0x2800, Steepest = 0x155;                  // speed; height over the lowest place; pitch

    void start() {
        w8(BlinkSteps, 0); set_scale(body, 0xa00); w8(body + TRAIL_LENGTH, 16); w8(body + TRAIL_LENGTH + 1, 16); w32(Slam, 0); w16(body + DAMAGE, 0); add_half(body + HEADING, -0x800); clear_bits(body + BODY_FLAGS, Pushed);
        if (route) w16(route + EVENT, 0);
        w32(scratch, Top); w32(scratch + 4, 0); guest(camera_behind_player, 0); w32(FlightEngineWait, 10);
    }
    void blink() {
        if (!has(e + FLAGS2, Blinks)) return;
        if (!r8(BlinkSteps)) { set_bits(e, Drawn); clear_bits(e + FLAGS2, Blinks); } else { w32(e, r32(e) ^ Drawn); add_byte(BlinkSteps, -1); }
    }
    void engine_sound() {
        add_to(FlightEngineWait, -1); if (word(FlightEngineWait) == -1) sound(1696, e);
        const s32 strain = sum(word(FlightStrain), sum(s16(magnitude(half(StickAcross))), s16(magnitude(half(StickUp))))), now = difference(strain, strain / 5); w32(FlightStrain, u32(now));
        volume(e, u32(std::min(now / 8 + 60, 90)), 1696); guest(set_pitch, e, u32(sum(times(word(FlightStrain), 3), 33000)), 1696);
    }
    void fly_on_path(const Rail& rail) {
        w16(body + PITCH, 0); w16(body + ROLL, 0); w16(body + HEADING, u32(rail.heading)); store_vector(body, rail.at);
        w32(body + SPEED, u32(-(times(sine4(rail.heading), word(scratch)) >> 10))); w32(body + SPEED + 4, u32(-(times(cosine4(rail.heading), word(scratch)) >> 10)));
    }
    void go_ahead() { Vector v = level_part(half(body + HEADING), half(body + PITCH), -1); v.z = sine4(half(body + PITCH)); set_speed(body, shifted(scaled(v, word(scratch)), 10)); }
    void go_down() {
        if (!playing(e, 1675)) far_sound(1675, e);
        if (playing(e, 1695)) silence(e, 1695);
        add_to(DeathSteps, 1); if (word(Steps) % 3 == 0) particle(0x32, body);
        go_ahead(); add_half(body + PITCH, -10); guest(camera_behind_player, 2);
    }
    void spray(const Rail& rail) {                      // over the water, when it flies low there
        const bool water = r16(route + EVENT) == 1, low = water && difference(word(body + 8), rail.at.z) < -(100 << 10);
        if (low) {
            if (!playing(e, 1695)) sound(1695, e, r8(SplashVolume), 0xf000, 0x32000);
            auto drop = [&](u32 kind) { return call(particle_xyz, kind, r32(body), r32(body + 4), r32(body + FLOOR), 0xffffffffu); }; drop(12);
            for (int i = 0; i < 8; ++i) { const u32 p = drop(i < 4 ? 0x13 : 0x14); if (Europe && !p) continue; w8(p + 0x24, 150); w8(p + 0x25, 150); w8(p + 0x26, 255); }
        }
        else if (!playing(e, 1695)) { if (water) w8(SplashVolume, 255); }
        else if (!r8(SplashVolume)) silence(e, 1695); else { add_byte(SplashVolume, -51); volume(e, r8(SplashVolume), 1695); }
    }
    bool crash() {                                      // it hit something: the first step takes health, for the others it stands
        if (half(body + DAMAGE) <= 0) return false;
        const bool first = word(Slam) == 28; add_half(body + DAMAGE, -1); w32(scratch, 0); if (!first) return false;
        w32(Slam, 0); w16(Health, 1); hurt_player(1, r32(Player), false); far_sound(u32(chance(3) + 1670), e); guest(camera_behind_player, 2); return true;
    }
    void fade(u32 angle) { w16(angle, u32(half(angle) * 0x399 >> 10)); }
    void climb(const Rail& rail) {
        const u32 z = body + 8, pitch = body + PITCH; const s32 low = rail.at.z, high = left(rail.high, 10), top = sum(low, high), up = half(PadUp) / 2, height = difference(word(z), low);
        auto back = [&](s32 to) { add_to(z, -(difference(word(z), to) / 5)); };
        if (!up) { if (high <= height) back(top); if (difference(word(z), low) < 1) back(low); return fade(pitch); }
        if (height < difference(high, Low)) { if (height <= Low && up > 0) { fade(pitch); back(low); } else add_half(pitch, -up); }
        else if (up > 0) add_half(pitch, -up); else { fade(pitch); back(top); }
        w16(pitch, u32(std::clamp(half(pitch), -Steepest, Steepest)));
    }
    void turn(const Rail& rail) {
        const u32 heading = body + HEADING, roll = body + ROLL; const s32 far = distance_flat(load_vector(body), rail.at), off = turn_between(half(heading), rail.heading), side = turn_between(math::look_at(load_vector(body), rail.at).z, rail.heading), stick = half(PadAcross);
        auto pull = [&](s32 v) { add_half(heading, -(v / 15)); };
        if (!stick) {
            fade(roll); if (off < -512) pull(off + 512); if (off > 512) pull(off - 512);
            if (far > rail.wide) pull(side < 0 ? off + 512 : off - 512);
            return;
        }
        const bool steers = far < rail.wide ? magnitude(off) < 512 : side < 1 ? stick < 0 : stick > 0;                     // outside the way only back towards it
        if (steers) add_half(heading, stick / 2); else if (far < rail.wide ? side < 0 : side < 1) pull(off + 512); else pull(off - 512);
        if (magnitude(half(roll)) < 512) add_half(roll, stick); else w16(roll, u32(half(roll) * 0x3eb >> 10));
    }
    void fire() {
        if (const s32 wait = word(FlightReload)) { w32(FlightReload, u32(std::max(wait - (has(Pressed, Fire) ? 3 : 1), 0))); return; }
        if (!has(Held, Fire) || half(Health) <= 0) return;
        w32(FlightReload, 7); const u32 shot = make(load_vector(body), 4, 0x74); if (!shot) return;
        const u32 b = r32(shot + BODY); sound(1630, e, 255, 0x1000, 0x4000); copy_angles(b + ROLL, body + ROLL);
    }
    void update() {
        w16(body + HEALTH, 50); if (made_now(e)) start();
        blink(); engine_sound(); const Rail rail(route, body, e);
        if (has(placement + STATE, Waits)) return fly_on_path(rail);
        if (scene_holds()) return stop(body);
        look_from(body, {0, 200, 100}, {0, 0, 100}); if (!scene_runs()) w16(control + ROLL_OF_VIEW, u32(half(body + ROLL) / 10));
        if (r32(script + NOW) == Falls) return go_down();
        spray(rail); if (crash()) return;
        if (word(scratch) < Top) add_to(scratch, 512);
        climb(rail); turn(rail); go_ahead();
        if (word(scratch) < 100) { add_to(scratch + 4, 50); add_to(body + SPEED + 8, sine(word(scratch + 4)) >> 1); } else w32(scratch + 4, 0);
        if (has(body + BODY_FLAGS, Pushed)) { w32(Slam, 28); w16(body + DAMAGE, 30); clear_bits(body + BODY_FLAGS, Pushed); }
        fire();
    }
};

template <void (*F)(u32, u32)> u32 with_body() { F(arg(0), arg(1)); return 0; }
template <void (*F)(u32)> u32 with_one() { F(arg(0)); return 0; }
template <void (*F)()> u32 with_none() { F(); return 0; }
u32 submarine() { const u32 e = arg(0); Submarine{e, r32(e + BODY), r32(e + ROUTE), r32(e + PLACEMENT), r32(e + CONTROL)}.update(); return 0; }
u32 submarine_aims() { const u32 e = arg(0); Submarine{e, r32(e + BODY), r32(e + ROUTE), r32(e + PLACEMENT), r32(e + CONTROL)}.aim_and_fire(); return 0; }
u32 leviathan() { Leviathan{arg(0), arg(1)}.update(); return 0; }
u32 truck() { const u32 e = arg(0); Truck{e, r32(e + BODY), r32(e + ROUTE), r32(e + PLACEMENT), r32(e + CONTROL), r32(e + SCRIPT)}.update(); return 0; }
u32 flyer() { const u32 e = arg(0), body = arg(1); Flyer{e, body, r32(body + SKELETON), r32(e + SCRIPT), r32(e + SCRATCH), r32(e + OWNER)}.update(); return 0; }
u32 flight() { const u32 e = arg(0); Flight{e, r32(e + BODY), r32(e + ROUTE), r32(e + PLACEMENT), r32(e + CONTROL), r32(e + SCRIPT), r32(e + SCRATCH)}.update(); return 0; }
u32 chaser_follows() { follow_chaser(arg(0), arg(1), arg(2)); return 0; }
u32 near_place() { return near_its_place(arg(1), arg(2)); }
void short_trail(u32 e, u32 body) { if (made_now(e)) { w8(body + TRAIL_LENGTH, 1); w8(body + TRAIL_LENGTH + 1, 1); } }
}
}

void add_lv_ride() {
    using namespace ride;
    auto on = [](int block, const char* name, u32 usa, u32 eu, Fn fn) { add("lv_ride", name, at(usa, eu), fn, atl::Block(block)); };
    on(16, "sub_mine_drift", 0x8009e40c, 0x8009e78c, with_one<mine_drifts>);
    on(16, "sub_forget_way", 0x8009e780, 0x8009eb00, with_none<forget_way>);
    on(16, "sub_look_ahead", 0x8009e7a4, 0x8009eb24, with_none<look_ahead>);
    on(16, "sub_torpedo", 0x8009eb98, 0x8009ef18, with_body<torpedo>);
    on(16, "sub_level_start", 0x8009f010, 0x8009f390, with_none<prepare_submarine>);
    on(16, "sub_chaser_follow", 0x8009f054, 0x8009f3d4, chaser_follows);
    on(16, "sub_helm_reset", 0x8009f110, 0x8009f490, with_none<prepare_helm>);
    on(16, "sub_reset", 0x8009f190, 0x8009f510, with_one<submarine_starts>);
    on(16, "sub_player_update", 0x8009f26c, 0x8009f5ec, submarine);
    on(16, "sub_aim_and_fire", 0x800a03f4, 0x800a0780, submarine_aims);
    on(16, "leviathan_fireball", 0x800a09c8, 0x800a0d60, with_body<fireball>);
    on(16, "leviathan_update", 0x800a0c74, 0x800a100c, leviathan);
    on(16, "sub_chaser", 0x800a180c, 0x800a1ba8, with_body<chaser>);
    on(16, "sub_short_trail", 0x800a18d8, 0x800a1c74, with_body<short_trail>);
    on(16, "sub_seeker", 0x800a18fc, 0x800a1c98, with_body<seeker>);
    on(16, "leviathan_lightning_ball", 0x800a1bd8, 0x800a1f74, with_body<lightning_ball>);
    on(16, "sub_path_gunner", 0x800a1e0c, 0x800a21a8, with_body<path_gunner>);
    on(16, "sub_drifting_mine", 0x800a20cc, 0x800a2470, with_body<drifting_mine>);
    on(16, "sub_still_mine", 0x800a2208, 0x800a25ac, with_body<still_mine>);
    on(16, "sub_mine_near_place", 0x800a22b0, 0x800a2654, near_place);
    on(16, "sub_waking_mine", 0x800a2344, 0x800a26e8, with_body<waking_mine>);
    on(16, "sub_sinking_mine", 0x800a2420, 0x800a27c4, with_body<sinking_mine>);
    on(16, "sub_hanging_mine", 0x800a2594, 0x800a2938, with_body<hanging_mine>);
    on(17, "truck_fuel_can", 0x8009e35c, 0x8009e6dc, with_body<fuel_can>);
    on(17, "truck_path_follower", 0x8009e488, 0x8009e808, with_body<path_follower>);
    on(17, "truck_debris", 0x8009e4f4, 0x8009e874, with_body<debris>);
    on(17, "truck_rocket", 0x8009e628, 0x8009e9a8, with_body<rocket>);
    on(17, "truck_dust", 0x8009eba0, 0x8009ef20, with_body<dust>);
    on(17, "truck_player_update", 0x8009ebe8, 0x8009ef68, truck);
    on(20, "flight_player_flame", 0x8009e348, 0x8009e6c8, with_body<flame_on_player>);
    on(20, "flight_bomb", 0x8009e468, 0x8009e7e8, with_body<bomb>);
    on(20, "flight_flyer", 0x8009e56c, 0x8009e8ec, flyer);
    on(20, "flight_under_owner", 0x8009eeec, 0x8009f26c, with_body<under_owner>);
    on(20, "flight_turret", 0x8009ef64, 0x8009f2e4, with_body<turret>);
    on(20, "flight_carrier", 0x8009f034, 0x8009f3b4, with_body<carrier>);
    on(20, "flight_shot", 0x8009f39c, 0x8009f71c, with_body<flight_shot>);
    on(20, "flight_reflection", 0x8009f4dc, 0x8009f85c, with_body<reflection>);
    on(20, "flight_player_update", 0x8009f5d4, 0x8009f954, flight);
}
}
