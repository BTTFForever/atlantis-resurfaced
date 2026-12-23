// The player character's control, translated exactly from the console's code. The names and layouts are in milo.h.
// Code of other parts is called with guest(), in the original's order: it sees the same memory at each call.
#include "milo.h"
#include "calls.h"
#include "maths.h"

namespace atl {
namespace milo {
namespace {
using math::plus; using math::difference; using math::times; using math::magnitude; using math::Vector; using math::load_vector; using math::store_vector;
#ifdef ATLANTIS_EU
constexpr bool Europe = true;                           // the later version of the game: looks whether there was room for a new particle
#else
constexpr bool Europe = false;
#endif
constexpr u32 Player = at(0x80095e84, 0x800961f0), Camera = at(0x80095e88, 0x800961f4), GameMode = at(0x800956ad, 0x80095a1d), CameraState = at(0x80095a49, 0x80095db9), Steps = at(0x80095c08, 0x80095f78),
              Lives = at(0x80096760, 0x80096ae0), Health = at(0x80096762, 0x80096ae2), Restarts = at(0x80095938, 0x80095ca8), Poison = at(0x80095ecc, 0x80096238), GameFlags = at(0x800999a8, 0x80099d28);
constexpr u32 Pad = at(0x80096f18, 0x80097298), StickX = Pad, StickY = Pad + 2, Strength = Pad + 4, ButtonsHeld = Pad + 0x10, ButtonsPressed = Pad + 0x14;
constexpr u32 Item = at(0x8009653a, 0x800968ba), Items = at(0x8008757c, 0x800878ec), Weapon = at(0x80094bb4, 0x80094f24), Ammo = at(0x80094bb8, 0x80094f28), AmmoShown = at(0x80096764, 0x80096ae4), AmmoSeen = at(0x8009677a, 0x80096afa),
              AirShown = at(0x80096768, 0x80096ae8), AirSeen = at(0x8009677e, 0x80096afe), HealthSeen = at(0x80096778, 0x80096af8), WeaponShots = at(0x80094938, 0x80094ca8);
constexpr u32 Aiming = at(0x80095a90, 0x80095e00), AimReload = at(0x80095a91, 0x80095e01), OnBar = at(0x80095a80, 0x80095df0), OnWall = at(0x80095a84, 0x80095df4), JumpSpeed = at(0x80095a88, 0x80095df8),
              FloatSteps = at(0x80095a94, 0x80095e04), ClimbStart = at(0x80095a48, 0x80095db8), FallFade = at(0x80095bf8, 0x80095f68), BusySwitch = at(0x800958e2, 0x80095c52), SceneSwitch = at(0x800958e3, 0x80095c53);
constexpr u32 Reach = at(0x80096698, 0x80096a18), ReachGrows = Reach + 8, ReachSpeed = Reach + 0x18;      // the few steps from the jump to the edge: turn, acceleration, speed
constexpr u32 Falls = at(0x8009671c, 0x80096a9c), Heroes = at(0x80095a50, 0x80095dc0), Voices = at(0x800872bc, 0x8008762c), Tint = at(0x8008a3b0, 0x8008a720), Sines = at(0x8008cb9c, 0x8008cf0c);
// A hero's row in Heroes: +0 lift of a long jump, +2 swimming speed, +4 size on land, +6 size in water. In Voices, by 4: 0 grab, 1 push, 2 fall, 4 breath, 5 shot.
constexpr u32 PushTotal = at(0x80096890, 0x80096c10);

constexpr u32 script_is_class = at(0x8003e098, 0x8003e2e0), set_animation_script = at(0x80039e24, 0x8003a06c), request_animation = at(0x80039e00, 0x8003a048), entity_lists_relink = at(0x8003e240, 0x8003e488),
              play_sound = at(0x80028564, 0x80028688), camera_set_mode = at(0x80055ad0, 0x80055cc8), fade_music = at(0x80066814, 0x80066aec), object_vs_map = at(0x80057f10, 0x80058108),
              particle_spawn = at(0x800370e4, 0x80037324), particle_spawn_xyz = at(0x80037088, 0x800372c8), spawn_effect_model = at(0x80025cb4, 0x80025de4),
              light_add = at(0x80049b98, 0x80049d58),
              spawn_owned_like = at(0x8003fc78, 0x8003fe38), find_file = at(0x80043660, 0x80043820), draw_sprite = at(0x80050300, 0x800504c0), restart_at_checkpoint = at(0x8002ed34, 0x8002ef48);

s32 word(u32 a) { return s32(r32(a)); }
s32 half(u32 a) { return s16(r16(a)); }
s32 byte(u32 a) { return s8(r8(a)); }
void add_to(u32 a, s32 v) { w32(a, plus(r32(a), u32(v))); }
void add_half(u32 a, s32 v) { w16(a, u32(r16(a)) + u32(v)); }
void add_byte(u32 a, s32 v) { w8(a, u32(r8(a)) + u32(v)); }
void set_bits(u32 a, u32 v) { w32(a, r32(a) | v); }
void clear_bits(u32 a, u32 v) { w32(a, r32(a) & ~v); }
s32 left(s32 a, int n) { return s32(u32(a) << n); }
s32 quotient(s32 a, s32 b) { return !b ? (a < 0 ? 1 : -1) : b == -1 ? s32(0u - u32(a)) : a / b; }     // the console divides by zero without a fault
s32 sine(s32 a) { return half(Sines + (u32(a) & 0xfff) * 4); }
s32 cosine(s32 a) { return half(Sines + 2 + (u32(a) & 0xfff) * 4); }
s32 direction(s32 x, s32 y) { return s16(math::angle_of(x, y)); }
s32 turn_between(s32 to, s32 from) { return left(difference(to, from), 20) >> 20; }     // -2048 to 2047
u32 hero(u32 e) { return Heroes + r8(e + HERO) * 8u; }

// The game's stack is laid out as in the original, functions called from here included: when the search for an edge finds nothing it leaves the place unwritten,
// and climbing a wall goes on to look at what lay there before.
struct Lowered { u32 n; explicit Lowered(u32 bytes) : n(bytes) { cpu->gpr[29] -= n; } ~Lowered() { cpu->gpr[29] += n; } Lowered(const Lowered&) = delete; };
struct Frame : Lowered { explicit Frame(u32 original) : Lowered(original - 0x20) {} };       // guest() lowers it by the other 0x20
u32 local(u32 offset) { return cpu->gpr[29] - 0x20 + offset; }                              // in the frame, as the original counts
template <class F, class... A> auto inside(F f, A... a) { Lowered rest(0x20); return f(a...); }       // a translated function called by another
template <class... More> u32 call(u32 fn, u32 a, u32 b, u32 c, u32 d, More... more) { u32 to = local(0x10); for (u32 v : {u32(more)...}) { w32(to, v); to += 4; } return guest(fn, a, b, c, d); }     // more than four arguments
u32 stacked(int i) { return r32(cpu->gpr[29] + u32(i) * 4); }                                // an argument after the fourth

bool script_is(u32 animation, u32 kind) { return (inside(to::script_is_class, animation, kind) & 0xff) != 0; }
void relink(u32 e) { inside(to::entity_lists_relink, e); }
void start(u32 e, u32 again, u32 keep, u32 blend) { inside(to::set_animation_script, e, again, keep, blend); }
void sound(u32 id, u32 e) { call(play_sound, id, e, 255, 0x2000, 0x8000); }
void voice(u32 e, u32 which, u32 from) { sound(r32(Voices + r8(e + HERO) * 24u + which * 4), from); }
void camera(u32 mode, u32 from, u32 e, u32 to) { call(camera_set_mode, mode, from, e, to, 0, 50); }
bool marker(u32 e, u32 which, u32 to) { return inside(to::get_marker_world_position_fast_stack, e, which, to, 8) == which; }
void edge_near(u32 from, u32 reach, u32 to, u32 kinds) { inside(to::find_nearest_edge_or_wall_fast_stack, from, reach, to, kinds); }
u32 particle(u32 kind, u32 at) { return inside(to::particle_spawn, kind, at, 0xffffffff, 0); }
void copy3(u32 to, u32 from) { for (u32 i = 0; i < 12; i += 4) w32(to + i, r32(from + i)); }
void stop(u32 body) { w32(body + SPEED, 0); w32(body + SPEED + 4, 0); w32(body + SPEED + 8, 0); }
void follow_grip(u32 body, u32 control, u32 hand) { for (u32 i = 0; i < 12; i += 4) add_to(body + i, difference(word(control + i), word(hand + i))); }       // the hand stays on the point
void hold(u32 e) { clear_bits(e + FLAGS, 4); w16(e + LISTED, r16(e + LISTED) & 0xff7f); relink(e); }     // on a ledge, wall or bar: does not fall
void let_go(u32 e, u32 body, u32 state) {
    inside(to::object_vs_map, e); stop(body); w8(body + GROUND, 0); w32(state + WANTED, LetGo); start(e, 1, 1, 4); w8(body + ACTION, None);
}
// The original writes a message and hangs when an animation lacks a marker. The game's own data never does that; here the step just ends.
void missing_marker(u32 state) { inside(to::stub_39db0); }

// ---- Damage and death
void kill() {
    Frame frame(0x18);
    const u32 e = r32(Player), control = r32(e + CONTROL), state = r32(e + SCRIPT), body = r32(e + BODY);
    set_bits(e + FLAGS, 0x8001); w32(e + FLAGS2, (r32(e + FLAGS2) & ~0x80u) | 0x100000); stop(body); set_bits(e + FLAGS, 0x80);
    switch (r8(body + WATER)) {
    case Wading: w32(state + WANTED, r32(state + NOW) - SwimStroke < 8 ? Drown : Die); break;
    case Swimming: w32(state + WANTED, Drown); break;
    case Dry:
        if (r8(e + HERO) < 6 && (script_is(r32(state + NOW), Attacks) || script_is(r32(state + NOW), Hurts))) {
            const u32 p = r32(Player); set_bits(p + FLAGS, 4); w16(p + LISTED, r16(p + LISTED) | 0x80); relink(p);
        }
        w32(state + WANTED, r32(Restarts) ? DieRestart : Die);
    }
    inside(to::fade_music, 0, 0x80, 0); w8(Aiming, 0); inside(to::request_animation, r32(Player), 1);
    if (byte(control + CAMERA_MODE) == 1) camera(0, 0, r32(Player), 0);
}

void damage(s32 amount, u32 e, s8 cry, s8 blink, s8 shake, s8 thump) {
    Frame frame(0x50);
    if (byte(at(0x800956b8, 0x80095a28)) == 2) return;
    if (amount > 10) amount = 10;
    const u32 state = r32(e + SCRIPT), control = r32(e + CONTROL), body = r32(e + BODY);
    if (script_is(r32(state + NOW), Untouchable) || script_is(r32(state + WANTED), Untouchable) || byte(at(0x800956b3, 0x80095a23)) == 1 || byte(CameraState) == 1) return;
    if (script_is(r32(state + NOW), Dies) || script_is(r32(state + WANTED), Dies)) return;
    if (blink) { w8(control + PUSH_STEPS, 0); set_bits(e + FLAGS2, 0x80); w8(control + UNHURT, 100); }
    if (const u32 by = r32(body + HIT_BY); by && (r32(by + 0xa4) & 0xffff0000) == 0x44040000) thump = 0;
    if (r32(state + WANTED) == SwimDead) cry = thump = 0;
    if (cry) {
        const u32 much = amount < 4 ? 0 : amount < 7 ? 1 : 2; constexpr u32 cries = at(0x800948d8, 0x80094c48), thumps = at(0x800948fc, 0x80094c6c);
        sound(u32(half(cries + r8(e + HERO) * 6u + much * 2)), e);
        if (thump) sound(u32(half(thumps + much * 2)), e);
        if (shake) inside(to::rumble_at_position, 0, 1, much * 300 + 50, body);
    }
    if (!half(Health)) return;
    math::gameplay_random();
    if (amount >= 0) { const s32 now = half(Health); if (now < amount) amount = now; w16(Health, u32(now - amount)); }
    if (!half(Health)) w32(Restarts, 0);
    else if (amount >= 0 && !r32(Restarts)) { w32(Restarts, 0); return; }
    clear_bits(e + FLAGS2, 0x80); inside(kill);
    if (half(Lives) && !r32(Restarts)) add_half(Lives, -1);
}

// The two short ways to call it
void damage_a(s32 amount, u32 e, s8 cry, s8 blink) { Frame frame(0x10); inside(damage, amount, e, cry, blink, s8(1), s8(1)); }
void damage_b(s32 amount, u32 e, s8 cry, s8 blink, s8 shake) { Frame frame(0x20); inside(damage, amount, e, cry, blink, shake, s8(1)); }

void fall_to_death(u32 e, u32 body, u32 state) {
    Frame frame(0x18);
    if (r8(body + ACTION) == Scene) return;
    if (r8(body + ACTION) != FallsToDeath) {
        const u32 p = r32(Player); w8(Aiming, 0);
        if (byte(r32(p + CONTROL) + CAMERA_MODE) == 1) camera(0, 0, p, 0);
        w32(at(0x80096884, 0x80096c04), 56); w32(at(0x80096880, 0x80096c00), 113);
        voice(e, 2, e); inside(to::fade_music, 0, 50, 0); inside(to::sfx_lower_entity_volume, r32(Player), 30);
        clear_bits(e + FLAGS2, 0x80); set_bits(e + FLAGS, 0x8001);
        if (!script_is(r32(state + NOW), Dies)) { w32(state + WANTED, FallToDeath); start(e, 1, 0, 4); }
    }
    w8(body + ACTION, FallsToDeath); set_bits(e + FLAGS, 0x80);
    if (half(body + SCALE) >= 0x40) { for (u32 i = 0; i < 6; i += 2) add_half(body + SCALE + i, -0x20); return; }        // smaller and smaller, then the picture fades
    if (half(FallFade) == 255) add_half(FallFade, -1);
    if (half(FallFade) > 0) { const s32 left_over = s16(half(FallFade) - 16); w16(FallFade, u32(left_over < 0 ? 0 : left_over)); inside(to::view_set_fade, at(0x8008a2f4, 0x8008a664), ~u32(r8(FallFade)) & 0xff); return; }
    for (u32 i = 0; i < 6; i += 2) w16(body + SCALE + i, 0x400);
    w8(body + ACTION, None); w16(Health, u32(half(Health) < 10 ? 0 : half(Health) - 10));
    if (half(Health)) w32(Restarts, 1); else if (r32(state + NOW) == FallToDeath) add_half(Lives, -1);
    inside(to::restart_at_checkpoint, 0); w16(FallFade, 255); w16(body + OPACITY, 255);
}

enum Hazard : u32 { Burn = 1, Deadly = 2, Burn2 = 3, Burn3 = 4, Deadly2 = 7, Pit = 8 };
void touch_hazard(u32 kind, u32 e, u32 body, u32 state) {
    Frame frame(0x28);
    if (!r8(body + GROUND)) return;
    switch (kind) {
    case Burn: case Burn2: case Burn3:
        if (r32(state + NOW) == Die || r32(Steps) % 3) return;
        inside(to::particle_spawn_at_body, 27, body, 0); inside(to::rumble_at_position, 0, 2, 200, body); inside(damage_b, 1, e, s8(1), s8(0), s8(0)); break;
    case Deadly: case Deadly2:
        if (script_is(r32(state + NOW), Dies) || script_is(r32(state + WANTED), Dies)) return;
        sound(940, e); w32(Restarts, 1); inside(to::rumble_at_position, 0, 20, 5, body); inside(damage_b, 10, e, s8(0), s8(0), s8(1)); break;
    case Pit: inside(fall_to_death, e, body, state);
    }
}

void place_at_checkpoint(u32 mark) {
    const u32 from = r32(mark + BODY), body = r32(r32(Player) + BODY); Frame frame(0x30); const u32 at = local(0x18), target = local(0x28); copy3(target, from);
    auto behind = [&](u32 axis, s32 far) { const s32 h = r16(from + HEADING); return difference(word(from + axis), times(axis ? cosine(h) : sine(h), far)); };
    w32(at, u32(behind(0, 140))); w32(at + 4, u32(behind(4, 140))); w32(at + 8, plus(r32(from + 8), 0x2d000));
    w32(body, u32(behind(0, 28))); w32(body + 4, u32(behind(4, 28))); { const u32 z = r32(from + 8); w16(body + OPACITY, 255); w32(body + 8, z); } w16(body + HEADING, r16(from + HEADING));
    w32(body, u32(behind(0, 28))); w32(body + 4, u32(behind(4, 28))); { const u32 z = r32(from + 8); stop(body); w32(body + 8, z); }
    camera(0, at, mark, target);
}

// ---- Weapons
void use_up_ammo() {
    Frame frame(0x10);
    w32(Ammo, inside(to::backpack_get_count, u32(byte(Item)))); u32 item = 0; bool empty = false;
    switch (r32(Weapon)) { case 1: item = 2; break; case 2: item = 3; break; case 3: item = 51; break; case 9: item = 62; break; case 10: item = 63; break; case 11: item = 64; }
    if (item) empty = (inside(to::backpack_remove_item, item, 1, 1) & 0xff) != 0;
    w32(Ammo, inside(to::backpack_get_count, u32(byte(Item)))); if (r32(Ammo) == 1) w32(Ammo, 0);
    w16(AmmoShown, r16(Ammo)); if (!empty) return;
    const u32 own = r8(r32(Player) + HERO) ? 32 : 1; inside(to::backpack_add_item, own, 1); w8(Item, own); w8(at(0x800968b1, 0x80096c31), 1);
}
void select_weapon(u32 item) {
    Frame frame(0x8);
    w32(Ammo, inside(to::backpack_get_count, item)); const u32 shown = r16(Ammo); w16(AmmoSeen, shown); w16(AmmoShown, shown);
    s32 weapon = -1;
    switch (item) {
    case 1: weapon = 0; break; case 2: weapon = 1; break; case 3: weapon = 2; break; case 51: weapon = 3; break; case 31: weapon = 4; break; case 34: weapon = 5; break;
    case 8: weapon = 6; break; case 33: weapon = 7; break; case 32: weapon = 8; break; case 62: weapon = 9; break; case 63: weapon = 10; break; case 64: weapon = 11;
    }
    if (weapon >= 0) w32(Weapon, u32(weapon));
    inside(to::set_weapon_icon_and_ammo, item);
}

// ---- Riding down a slide (a path to follow), the player on top
constexpr u32 SlideSeat = at(0x80094ef0, 0x80095260), SlideSteady = SlideSeat + 4, SlideTurns = SlideSeat + 8, SlideAside = SlideSeat + 12;      // height of the seat (-1: not known); no longer swinging; steps steered; how far off the middle
constexpr u32 P_PITCH = 0x32, P_HEADING = 0x34, P_SPEED = 0x48, P_LENGTH = 0x4c, P_KIND = 0x58;          // in the path's state
void slide_ride(u32 e, u32 body) {
    Frame frame(0x468); const u32 on = local(0x420), seat = local(0x430), hit = local(0x440), heading = local(0x450), width = local(0x454);
    const u32 path = r32(e + PATH_STATE), rider = r32(r32(Player) + BODY);
    w32(path + P_LENGTH, 0x400);
    if (r32(e + FLAGS) & 0x100) { sound(1020, e); w32(SlideSeat, 0xffffffff); }
    if (half(path + P_KIND) == 6) w32(SlideSteady, 0);
    else for (u32 i = 0; i < 8; ++i) inside(to::particle_spawn_at_body, i < 4 ? 19 : 20, rider, 0);
    if (r8(rider + STEP) != Rides) { inside(to::sfx_stop_on_entity, e, 0x40, 1020); set_bits(e + FLAGS, 0x200); return; }
    if (!path) { guest(at(0x8002025c, 0x80020344), 1, at(0x80094f00, 0x80095270)); return; }                // the original hangs here
    inside(to::path_follow_update, path, e);
    copy3(body, path); call(at(0x80027eb4, 0x80027fd8), path, body, on, heading, width, local(0x458), 0);
    w16(rider + HEADING, r16(heading));
    s32 speed = times(s32(plus(r32(path + P_SPEED), u32(sine(r16(path + P_PITCH)) * -4 / 2))), 942) >> 10; if (speed < 0xf000) speed = 0xf000; if (speed > 0x16800) speed = 0x16800;
    w32(path + P_SPEED, u32(speed)); w16(body + PITCH, r16(path + P_PITCH)); w16(body + HEADING, r16(path + P_HEADING));
    s32 most = half(StickX) * -8;
    if (word(SlideTurns) >= 21) w32(SlideSteady, 0);
    if (!r32(SlideSteady)) {
        const s32 roll = half(body + ROLL); w16(body + ROLL, u32(half(path + P_KIND) == 6 ? roll >> 1 : roll * 435 >> 9)); most = 0;
        if (s16(magnitude(half(body + ROLL))) < 100) { const s32 n = word(SlideTurns); w32(SlideTurns, plus(u32(n), 1)); if (n >= 21) { w32(SlideSteady, 1); w32(SlideTurns, 0); } }
    }
    if (half(body + PUSHED)) {                          // on a wide slide: to the side
        const s32 most_aside = word(width) / 2; w32(width, u32(most_aside)); add_to(SlideAside, half(StickX) / 2);
        if (most_aside < word(SlideAside)) w32(SlideAside, u32(most_aside));
        if (word(SlideAside) < s32(0u - u32(most_aside))) w32(SlideAside, 0u - u32(most_aside));
        const s32 across = s32(plus(r32(heading), 0x400)), aside = word(SlideAside);
        add_to(body, s32(0u - u32(times(sine(across) * 4, aside) >> 4))); add_to(body + 4, s32(0u - u32(times(cosine(across) * 4, aside) >> 4)));
    } else if (const s32 x = half(StickX)) {            // in a pipe: leans over
        add_to(SlideTurns, 1); const s32 roll = half(body + ROLL); if (x > 0 ? most < roll : roll < most) w16(body + ROLL, u32(roll - x));
    } else w16(body + ROLL, u32(half(body + ROLL) * 243 >> 8));
    const s32 known = word(SlideSeat);
    if (known == -1 || magnitude(left(-half(body + ROLL), 20) >> 20) > 100) {
        if (marker(e, RideSeat, seat)) {
            for (u32 i = 0; i < 12; i += 4) { const s32 p = word(body + i); w32(seat + i, plus(u32(p), u32(times(difference(word(seat + i), p), 20)))); }
            if (inside(to::line_of_sight, body, seat, hit)) {
                for (u32 i = 0; i < 12; i += 4) { const s32 p = word(hit + i); w32(rider + i, plus(u32(p), u32(difference(word(rider + i), p) / 2))); }
                if (half(path + P_KIND) == 6) w32(SlideSeat, u32(difference(word(rider + 8), word(body + 8))));
            }
        }
    } else { w32(rider, r32(body)); w32(rider + 4, r32(body + 4)); w32(rider + 8, plus(r32(body + 8), u32(known))); }
    w16(rider + ROLL, r16(body + ROLL));
}

// ---- Ledges, walls and bars
bool try_grab(u32 e) {
    const u32 body = r32(e + BODY), state = r32(e + SCRIPT), control = r32(e + CONTROL); s32 turn = 0;
    Frame frame(0x80); const u32 hands = local(0x18), edge = local(0x38), spot = local(0x60);
    if (!marker(e, Hands, hands)) return false;
    w32(control + REACHED_WITH, Hands); edge_near(hands, 7168, edge, 7); if (r32(edge + EDGE_DISTANCE) == NO_EDGE) return false;
    const s32 kind = byte(edge + EDGE_KIND); if (word(body + SPEED + 8) > 0 && kind != Bar) return false;
    copy3(spot, edge);
    if (r32(state + NOW) <= JumpDown && math::distance_flat(load_vector(hands), load_vector(spot)) > 70) return false;
    if (magnitude(difference(word(edge + 8), word(body + 8))) < 0x33400) return false;
    const bool ledge = kind == MapEdge || kind == ObjectEdge;
    if (kind == Bar && !(r32(control + ABILITIES) & CanSwing)) return false;
    if (kind == Wall && !(r32(control + ABILITIES) & CanClimb)) return false;
    if (ledge || kind == Wall) {                        // facing it, within an eighth of a turn
        const s32 y = word(edge + EDGE_FACING); turn = turn_between(direction(word(edge + EDGE_FACING + 4), ledge ? s32(0u - u32(y)) : y), half(body + HEADING));
        if (magnitude(turn) > 0x200) return false;
    }
    const s32 above = difference(word(edge + 8), word(hands + 8)); if (word(body + SPEED + 8) > 0 && above < 0) return false;
    w32(ReachSpeed + 8, u32(word(body + SPEED + 8) >> 10)); const s32 up = above >> 10;
    if (magnitude(word(edge + EDGE_DISTANCE)) >= 0x240) return false;
    auto stand_still = [&] { w16(body + PITCH, 0); w16(body + ROLL, 0); w16(body + TURN, 0); w32(body + PITCH_SPEED, 0); w32(body + ROLL_SPEED, 0); };
    stand_still(); hold(e);
    if (ledge) {
        w32(state + WANTED, Hang);
        if (byte(edge + EDGE_KIND) == MapEdge) w8(body + ACTION, HangsFromMap); else { w8(body + ACTION, HangsFromObject); w32(control + GRIP_OWNER, r32(edge + EDGE_OWNER)); }
    } else {
        if (byte(edge + EDGE_KIND) == Bar) { w32(control + HAND_BEFORE, 0); w32(control + HAND, 0); w8(body + ACTION, SwingsOnBar); w32(state + WANTED, SwingHoldA); start(e, 1, 1, 8); }
        if (byte(edge + EDGE_KIND) == Wall) { w32(control + HAND_BEFORE, 0); w32(control + HAND, 0); w8(body + ACTION, Climbs); w32(state + WANTED, ClimbHoldA); start(e, 1, 1, 4); w8(ClimbStart, 8); }
    }
    copy3(control, edge); copy3(control + GRIP_FACING, edge + EDGE_FACING);
    const s32 rise = word(ReachSpeed + 8), brake = s32(0u - u32(left(up ? quotient(times(rise, rise), left(up, 1)) : rise, 10))); w32(ReachGrows + 8, u32(brake));
    s32 steps = 1; if (brake) steps = difference(magnitude(quotient(word(body + SPEED + 8), brake)), 1);
    steps = steps < 1 ? 1 : steps > 3 ? 3 : steps;
    stand_still(); w32(control + REACH_STEPS, u32(steps));
    s32 way[3]; for (u32 i = 0; i < 3; ++i) way[i] = quotient(difference(word(edge + i * 4), word(hands + i * 4)), steps - 1);
    for (u32 i = 0; i < 3; ++i) { w32(ReachGrows + i * 4, 0); w32(ReachSpeed + i * 4, u32(way[i])); }
    w32(Reach, u32(quotient(turn, steps))); stop(r32(r32(Camera) + BODY)); voice(e, 0, e); return true;
}

void ledge_hang(u32 e) {
    const u32 body = r32(e + BODY), control = r32(e + CONTROL), state = r32(e + SCRIPT); 
    Frame frame(0x78); const u32 hands = local(0x10), edge = local(0x20), below = local(0x48);
    if ((r8(body + ACTION) == HangsFromObject || r8(body + ACTION) == PullsUpOnObject) && marker(r32(control + GRIP_OWNER), LedgeOfObject, hands)) {     // the object may move
        copy3(control, hands); edge_near(hands, 7987, edge, 2); w16(body + HEADING, u32(-direction(word(edge + EDGE_FACING + 4), word(edge + EDGE_FACING))));
    }
    if (!marker(e, Hands, hands)) return;
    w16(body + TURN, 0); w32(body + PITCH_SPEED, 0); hold(e);
    if (const s32 steps = word(control + REACH_STEPS); steps > 0) {
        w32(control + REACH_STEPS, u32(steps - 1)); add_half(body + HEADING, r16(Reach));
        for (u32 i = 0; i < 12; i += 4) { add_to(ReachSpeed + i, word(ReachGrows + i)); w32(body + SPEED + i, r32(ReachSpeed + i)); }
        return;
    }
    if (r32(ButtonsPressed) & ButtonDrop) { let_go(e, body, state); return; }
    const s32 y = half(StickY);
    if (y < -50 && r32(state + NOW) == Hang) {          // down: on to a wall below the ledge, if there is one
        w32(edge, r32(hands)); w32(edge + 4, r32(hands + 4)); w32(edge + 8, r32(hands + 8) - 0x2800); edge_near(edge, 7987, below, 1);
        if (const s32 kind = byte(below + EDGE_KIND); r32(below + EDGE_DISTANCE) != NO_EDGE && kind != MapEdge && kind != ObjectEdge) {
            w32(state + WANTED, ClimbHoldA); start(e, 1, 0, 4); w32(control + HAND_BEFORE, 0); w8(body + ACTION, Climbs); copy3(control, below);
        }
    }
    if (y > 50 && r8(body + ACTION) != Climbs) { w32(state + WANTED, PullUp); w8(body + ACTION, r8(body + ACTION) == HangsFromObject ? u32(PullsUpOnObject) : u32(PullsUpOnMap)); }
    stop(body); follow_grip(body, control, hands);
}

void overhead_climb(u32 e) {
    const u32 body = r32(e + BODY), control = r32(e + CONTROL), state = r32(e + SCRIPT); 
    Frame frame(0x78); const u32 hand = local(0x10), reach = local(0x20), edge = local(0x30), spot = local(0x58);
    if (!r32(control + HAND)) w32(control + HAND, SwingHand);
    const u32 found = inside(to::get_marker_world_position_fast_stack, e, r32(control + HAND), hand, 8); hold(e);
    if (s32 steps = word(control + REACH_STEPS); steps > 0) {
        w32(control + REACH_STEPS, u32(--steps));
        if (steps) for (u32 i = 0; i < 12; i += 4) add_to(body + i, word(ReachSpeed + i));
        else { inside(to::get_marker_world_position_fast_stack, e, r32(control + HAND), reach, 8); edge_near(reach, 7987, edge, 1); copy3(control, edge); follow_grip(body, control, hand); }
        stop(body); return;
    }
    w32(OnBar, 1);
    if (r32(ButtonsPressed) & ButtonJump) { let_go(e, body, state); return; }
    if (found != r32(control + HAND)) return;
    const s32 strength = word(Strength), way = direction(half(StickX), half(StickY)) + half(control + CAMERA_HEADING); bool moves = false;
    if (strength) {
        s32 turn = turn_between(way, half(body + HEADING)); if (turn < -136) turn = -136; if (turn > 136) turn = 136; w16(body + TURN, u32(turn));
        if (!marker(e, SwingReach, reach)) { missing_marker(state); return; }
        edge_near(reach, 1024, edge, 1); copy3(spot, edge);
        if (math::distance_flat(load_vector(spot), load_vector(reach)) < 6) {
            moves = true; w8(body + ACTION, SwingMoves);
            if (script_is(r32(state + WANTED), Swings)) {
                const u32 now = r32(state + NOW), next = now == SwingHoldA ? u32(SwingA) : now == SwingHoldB ? u32(SwingB) : 0; if (next) { w32(state + WANTED, next); start(e, 1, 1, 4); }
            }
        }
    }
    if (!moves) w8(body + ACTION, SwingRests);
    if ((r32(state + NOW) == SwingB || r32(state + NOW) == SwingA) && r32(control + HAND_BEFORE) != r32(control + HAND)      // the other hand takes hold
        && inside(to::get_marker_world_position_fast_stack, e, r32(control + HAND), reach, 8) == r32(control + HAND)) {
        edge_near(reach, 1024, edge, 1); if (byte(edge + EDGE_KIND) == Bar) { copy3(control, edge); w32(control + HAND_BEFORE, r32(control + HAND)); return; }
    }
    stop(body); follow_grip(body, control, hand); w32(control + HAND_BEFORE, r32(control + HAND));
}

void wall_climb(u32 e) {
    const u32 body = r32(e + BODY), control = r32(e + CONTROL), state = r32(e + SCRIPT); const s32 x = half(StickX), y = half(StickY);
    Frame frame(0xe0); const u32 edge = local(0x10), hand = local(0x38), next = local(0x48), hands = local(0x58), reach = local(0x68), side = local(0x78);
    w8(body + GROUND, 0); inside(to::get_marker_world_position_fast_stack, e, Hands, hands, 8);
    if (!r32(control + HAND)) w32(control + HAND, ClimbHand);
    auto place_of_hand = [&](u32 which, u32 to) { const u32 r = inside(to::get_marker_world_position_fast_stack, e, which, to, 8); w32(to, r32(hands)); w32(to + 4, r32(hands + 4)); return r; };       // its height, beside both hands
    const u32 found = place_of_hand(r32(control + HAND), hand); hold(e);
    if (s32 steps = word(control + REACH_STEPS); steps >= 0) {
        w32(control + REACH_STEPS, u32(--steps));
        if (!steps) { place_of_hand(ClimbHand, reach); edge_near(reach, 798, side, 1); copy3(control, side); return; }
        add_half(body + HEADING, r16(Reach)); for (u32 i = 0; i < 12; i += 4) add_to(body + i, word(ReachSpeed + i));
        stop(body); return;
    }
    if (r32(ButtonsPressed) & ButtonJump) { let_go(e, body, state); return; }
    if (found != r32(control + HAND)) return;
    enum Way { Stay, Up, Down, Left, Right }; int way = Stay;
    auto climbs = [](u32 a) { return a == ClimbUpB || a == ClimbUpA || a == ClimbDownB || a == ClimbDownA; };
    auto holds = [&] { const u32 now = r32(state + NOW); return now == ClimbHoldA || now == ClimbHoldB; };
    auto go = [&](u32 animation) { w32(state + WANTED, animation); start(e, 1, 0, 4); };
    auto stay = [&] { stop(body); follow_grip(body, control, hand); w32(control + HAND_BEFORE, r32(control + HAND)); };
    auto go_aside = [&](u32 to, u32 animation, u32 spot) {
        if (!marker(e, to, reach)) { missing_marker(state); return; }
        edge_near(reach, 1024, side, 1); copy3(spot, side); if (math::distance_flat(load_vector(spot), load_vector(reach)) < 10) go(animation);
        stay();
    };
    if (!climbs(r32(state + WANTED))) {
        if (y > 50) {
            edge_near(hands, 1024, reach, 1);
            if (difference(word(hands + 8), word(reach + 8)) < 1000) { if (r32(state + NOW) == ClimbHoldA) go(ClimbUpA); if (r32(state + NOW) == ClimbHoldB) go(ClimbUpB); way = Up; }
        }
        if (y < -50 && !way) { if (r32(state + NOW) == ClimbHoldA) go(ClimbDownA); if (r32(state + NOW) == ClimbHoldB) go(ClimbDownB); way = Down; }
        if (x < -50 && !way) { if (holds()) { go_aside(ReachLeft, ClimbLeft, local(0xa0)); return; } way = Left; }
        if (x > 50 && !way) { if (holds()) { go_aside(ReachRight, ClimbRight, local(0xb0)); return; } way = Right; }
    }
    if (byte(ClimbStart) > 0) add_byte(ClimbStart, -1);
    if (climbs(r32(state + NOW))) {
        edge_near(hands, 798, edge, 1);
        if (magnitude(difference(word(edge + 8), word(control + 8))) > 102 && (byte(edge + EDGE_KIND) == MapEdge || byte(edge + EDGE_KIND) == ObjectEdge) && (r32(state + NOW) == ClimbUpB || r32(state + NOW) == ClimbUpA)) {
            w32(state + WANTED, Hang); start(e, 1, 1, 4); w8(body + ACTION, HangsFromMap); copy3(control, edge); return;       // the top
        }
        if (r32(control + HAND_BEFORE) != r32(control + HAND)) {
            const u32 which = r32(control + HAND); if (place_of_hand(which, next) == r32(control + HAND)) {
                edge_near(next, 7987, edge, 1); const s32 kind = byte(edge + EDGE_KIND);
                if (kind == Wall) { copy3(control, edge); w32(control + HAND_BEFORE, r32(control + HAND)); return; }
                if (kind == MapEdge && byte(ClimbStart) <= 0) { let_go(e, body, state); return; }                              // the bottom
            }
        }
    }
    if (way != Left && way != Right) { stay(); return; }
    const s32 across = half(body + HEADING) + 0x400, dx = sine(across) * -0xc00 >> 12, dy = cosine(across) * -0xc00 >> 12;
    if (r32(state + NOW) == ClimbRight && way == Right) { add_to(body, dx); add_to(body + 4, dy); } else if (r32(state + NOW) == ClimbLeft && way == Left) { add_to(body, -dx); add_to(body + 4, -dy); }
    place_of_hand(r32(control + HAND), next); edge_near(next, 798, edge, 1); copy3(control, edge);
}

// ---- In water
struct Heading3 { s16 x, y; s32 z; };                   // 4096 is one; z also tells up from down
Heading3 swims(u32 body) {
    const s32 h = r16(body + HEADING), up = s16(sine(r16(body + PITCH)) * 4); Heading3 r{s16(sine(h) * 4), s16(cosine(h) * 4), up}; if (!up) return r;
    const s32 less = s16(magnitude(up)); const s16 x = r.x, y = r.y; r.x = s16(sine(h) * 4 - (x * less >> 14)); r.y = s16(cosine(h) * 4 - (y * less >> 14)); return r;
}
void towards_level(u32 a, s32 step) { const s32 v = half(a); w16(a, u32(s16(magnitude(v)) < step ? 0 : v < 0 ? v + step : v - step)); }
void splash(u32 at) { inside(to::spawn_effect_model, r32(at), r32(at + 4), r32(at + 8), 0x1000024, 0x400802c, 0xffffffff, 1); }

void swim_control(u32 e) {
    const u32 body = r32(e + BODY), control = r32(e + CONTROL), state = r32(e + SCRIPT); 
    Frame frame(0x70); const u32 surface = local(0x20), mouth = local(0x30);
    const bool deep = !r8(body + GROUND) && magnitude(difference(word(body + 8), word(body + FLOOR))) > 0x5b3ff;
    auto at_surface = [&] { w32(surface, r32(body)); w32(surface + 4, r32(body + 4)); w32(surface + 8, r32(body + SURFACE)); };
    w8(control + SPLASHED, 200);
    if (half(body + CENTRE) == half(hero(e) + 4)) {     // still the size it has on land: just fell in
        at_surface(); particle(13, surface); for (int i = 0; i < 10; ++i) particle(11, surface);
        sound(455, r32(Player)); splash(surface); w32(body + SPEED + 8, u32(times(word(body + SPEED + 8), 204) >> 10));
    }
    { const u32 size = r32(body + SIZE); const s32 grown = (s16(size) >> 2) + 10, most = half(hero(e) + 6); w32(body + SIZE, grown < most ? (size & 0xffff0003) | (u32(grown) & 0x3fff) << 2 : (size & 0xffff0003) | (u32(most) & 0x3fff) << 2 | 2); }
    w16(body + CENTRE, u32(half(body + CENTRE) - 10 > 0 ? half(body + CENTRE) - 10 : 0));
    const u32 fastest = hero(e) + 2;
    if (r32(state + NOW) - SwimFirst >= 10) { w32(state + WANTED, SwimEnter); start(e, 1, 1, 4); inside(to::set_actor_shadow, body, 0x20002c0, 0x400); }
    w32(control + IDLE_SCRIPT, SwimDead); w32(control + SINK_SPEED, r32(body + SPEED + 8));
    const s32 strength = word(Strength), way = direction(half(StickX), half(StickY)) + half(control + CAMERA_HEADING), x = half(StickX) / 3, y = half(StickY) / 3;
    if (word(e + FLAGS) < 0 && r8(body + WATER) == Swimming && !math::below(math::gameplay_random(), 10) && r32(state + NOW) != Drown && marker(e, Feet, mouth)) {
        const u32 bubble = particle(9, mouth); if (!Europe || bubble) w32(bubble + 0x38, r32(body + SURFACE));
    }
    if (byte(control + WET_STEPS) < 10) add_byte(control + WET_STEPS, 1);
    if (r8(body + WATER) == Swimming && !(r32(GameFlags) & 1)) {
        add_half(control + AIR, -1); w16(AirShown, u32(half(control + AIR) / 15)); if (half(control + AIR) > s32(AIR_FULL)) w16(control + AIR, AIR_FULL);
        if (half(AirShown) < 10 && half(control + AIR) % 15 == 0) sound(457, e);
        if (half(control + AIR) == 4) { w16(control + AIR, 0); inside(damage_b, -1, e, s8(0), s8(0), s8(0)); w32(state + WANTED, Drown); inside(to::request_animation, e, 1); return; }
    }
    { const u32 now = r32(state + NOW), wanted = r32(state + WANTED); if (now == SwimDead || wanted == SwimDead || now == Drown || wanted == Drown) return; }
    if (r8(body + ACTION) == Dives && !deep) { w8(body + ACTION, None); w16(body + TAKEN, 0); }
    if (r8(body + ACTION) == Dives) {
        if (byte(control + WET_STEPS) > 10) w8(control + WET_STEPS, 10);
        w32(state + WANTED, SwimStroke);
        if (!((r8(body + STEP) && !r8(body + GROUND)) || (r32(ButtonsHeld) & ButtonDive))) { w8(body + ACTION, None); return; }
        const s32 pitch = half(body + PITCH);
        if (magnitude(pitch + 0x400) <= 200) {          // head down
            w16(body + PITCH, u32(-0x400)); add_to(body + SPEED + 8, r8(body + STEP) ? -0xc00 : -0x400); if (r8(body + STEP)) add_byte(body + STEP, -1);
        } else w16(body + PITCH, u32(pitch < -0x400 ? pitch + 200 : pitch - 200));
        const Heading3 to = swims(body); add_to(body + SPEED, -((to.x * 3 >> 4) / 2)); add_to(body + SPEED + 4, -((to.y * 3 >> 4) / 2)); return;
    }
    if (r8(body + WATER) == Swimming) {
        if (x) { w16(body + TURN, u32(word(body + TIRED) < 26 ? x * 5 : x * 2)); if (s16(magnitude(half(body + ROLL))) < 0x200) w32(body + ROLL_SPEED, u32(x * 2)); }
        if (!y) towards_level(body + PITCH, 20); else if (magnitude(half(body + PITCH) - y * 2) < 0x400) add_to(body + PITCH_SPEED, y * -2);
        if ((r32(ButtonsHeld) & ButtonSwim) && r8(body + ACTION) != Dives) {
            w32(state + WANTED, SwimStroke); w8(body + ACTION, Stroke);
            const s32 fast = math::length(load_vector(body + SPEED)), most = half(fastest); const Heading3 to = swims(body); const bool slow = fast < most;
            if (slow) { add_to(body + SPEED, -(to.x * 7 >> 4)); add_to(body + SPEED + 4, -(to.y * 7 >> 4)); }
            else { w32(body + SPEED, u32(-(times(most, to.x * 0xc00) >> 15))); w32(body + SPEED + 4, u32(-(times(most, to.y * 0xc00) >> 15))); }
            if (difference(word(body + SURFACE), word(body + 8)) <= 0x7800 && to.z >= 0) w32(body + SPEED + 8, 0);      // no higher than the surface
            else if (slow) add_to(body + SPEED + 8, to.z * 7 >> 4); else w32(body + SPEED + 8, u32(times(most, to.z * 0xc00) >> 15));
        } else if (r32(state + NOW) != SwimUse && r8(body + ACTION) != Dives) w8(body + ACTION, Tread);
    } else {                                            // at the surface
        if (byte(control + WET_STEPS) == 10) {
            at_surface(); for (int i = 0; i < 10; ++i) particle(11, surface);
            sound(456, r32(Player)); if (half(control + AIR) < 1335) voice(e, 4, r32(Player));
            add_byte(control + WET_STEPS, 1);
        }
        w16(control + AIR, AIR_FULL); w16(AirSeen, 99); w16(AirShown, 99); w32(state + WANTED, Float);
        if (!math::below(math::gameplay_random(), 10)) inside(to::particle_spawn_xyz, 13, r32(body), r32(body + 4), r32(body + SURFACE), 0xffffffff);
        const s32 under = difference(difference(word(body + SURFACE), word(body + 8)), 0x7800);
        if (under < word(body + SPEED + 8)) { w32(body + SPEED + 8, u32(under)); if (!under) w32(body + 8, r32(body + SURFACE) - 0x7800); } else add_to(FloatSteps, 200);
        if ((r32(ButtonsPressed) & ButtonSwim) && byte(control + WET_STEPS) >= 10) {      // leaps out
            w16(body + PITCH, 0); w16(body + ROLL, 0); w32(state + WANTED, JumpDown); start(e, 1, 0, 4);
            w8(body + ACTION, Jumps); w32(body + SPEED + 8, 0xcc00); w8(control + JUMP_BOOST, 15); w8(control + WET_STEPS, 0); at_surface(); sound(456, r32(Player)); splash(surface); return;
        }
        add_half(body + PITCH, half(body + PITCH) < 0x200 ? 20 : -20); if (magnitude(half(body + PITCH) - 0x200) < 21) w16(body + PITCH, 0x200);
        if (strength) {
            const s32 dx = s16(sine(r16(body + HEADING)) * 4), dy = s16(cosine(r16(body + HEADING)) * 4), fast = math::length(load_vector(body + SPEED));
            s32 turn = turn_between(way, half(body + HEADING)); if (turn < -136) turn = -136; if (turn > 136) turn = 136; w16(body + TURN, u32(turn));
            if (fast < half(fastest)) { add_to(body + SPEED, -(times(strength / 32, dx) >> 4)); add_to(body + SPEED + 4, -(times(strength / 32, dy) >> 4)); }
        }
    }
    towards_level(body + ROLL, 24);
    if (r32(ButtonsHeld) & ButtonDive) { w8(body + ACTION, deep ? u32(Dives) : u32(None)); w8(body + STEP, deep ? 5 : 0); }
    else if (r32(ButtonsPressed) & ButtonAttack) { w32(state + WANTED, SwimUse); w8(body + ACTION, None); }
}

// ---- On land
void choose_walk_run(u32 e, u32 body, u32 state, s32 strength) {
    Frame frame(0x18);
    const u32 at_frame = r32(state + FRAME), now = r32(state + NOW);
    if (now != Walk && now != Run) { if (strength >= 25) w32(state + WANTED, Walk); return; }
    if (now == Walk ? strength < 41 : strength >= 40) return;
    const u32 time = r32(state + TIME); w32(state + WANTED, now == Walk ? Run : Walk);
    inside(to::anim_frame_count, r32(body + FILE_), time); start(e, 1, 1, 4); inside(to::anim_frame_count, r32(body + FILE_), r32(state + TIME)); w32(state + TIME_BEFORE, time); w32(state + FRAME_BEFORE, at_frame);
}

void ground_control(u32 e) {
    Frame frame(0xe8);
    const u32 body = r32(e + BODY), control = r32(e + CONTROL), state = r32(e + SCRIPT);
    w32(OnBar, 0); w32(OnWall, 0);
    clear_bits(body + SIZE, 2); w16(body + CENTRE, r16(hero(e) + 4)); w32(body + SIZE, (r32(body + SIZE) & 0xffff0003) | (r16(hero(e) + 4) & 0x3fffu) << 2);
    w16(control + AIR, AIR_FULL); w8(control + WET_STEPS, 0); w16(AirSeen, 99); w16(AirShown, 99); inside(to::set_actor_shadow, body, 0x20002bf, u32(half(body + SHADOW)));
    if (r8(control + DUST)) {
        add_byte(control + DUST, -1); const u32 feet = local(0x10);
        if (marker(e, Feet, feet)) if (const u32 dust = particle(18, feet); !Europe || dust) {
            const s32 back = half(body + HEADING) + math::below(math::random(math::visual), 0x200) - 0x100; w32(dust + 0x14, u32(sine(back) * -2)); w32(dust + 0x18, u32(cosine(back) * -2));
        }
    }
    w32(control + IDLE_SCRIPT, InScene); if (r32(state + NOW) == InScene || r32(state + WANTED) == InScene) return;
    if (r32(state + NOW) - SwimStroke < 2) { w32(state + WANTED, Stand); w8(body + ACTION, None); w8(body + STEP, 0); w16(body + ROLL, 0); w16(body + PITCH, 0); }       // came out of the water
    w16(body + DRAG, 100); if (script_is(r32(state + NOW), Moves) && !r32(control + PUSHES)) w32(state + WANTED, Walk);
    if (r8(body + GROUND)) { w8(control + STEPS_IN_AIR, 0); if (r8(body + ACTION) != Jumps) w8(control + JUMP_BOOST, 0); } else if (r8(control + STEPS_IN_AIR) != 255) add_byte(control + STEPS_IN_AIR, 1);

    s32 x = half(StickX), y = half(StickY); const s32 squares = s32(plus(u32(x * x), u32(y * y))); s32 power = squares > 0 ? math::square_root(squares) : 0; const s32 strength = word(Strength);
    if (!strength && r8(body + GROUND) && r32(state + NOW) - Stand < 5) for (u32 i = 0; i < 8; i += 4) w32(body + SPEED + i, u32(s32(plus(u32(times(word(body + SPEED + i), 0x300)), 0x3ff)) >> 10));
    if (!r8(body + GROUND)) { x /= 3; y /= 3; }
    const bool steers = x || y;
    auto stick_heading = [&] { return direction(x, y) + half(control + CAMERA_HEADING); };
    auto turn = [&](s32 most) { s32 t = turn_between(stick_heading(), half(body + HEADING)); if (t < -most) { t = -most; power /= 2; } if (t > most) { t = most; power /= 2; } w16(body + TURN, u32(t)); };
    switch (const u32 now = r32(state + NOW)) {
    case Stand: case Stand + 1: case Stand + 2: case Stand + 3: case IdleLast:
        inside(choose_walk_run, e, body, state, strength); if (r32(ButtonsPressed) & ButtonUse) { w32(state + WANTED, UseItem); start(e, 0, 0, 4); return; }
        break;
    case Walk: case Run:
        inside(choose_walk_run, e, body, state, strength);
        if (steers) {
            turn(273); const s32 h = r16(body + HEADING); power = times(power, now == Walk ? 0x200 : 0x400) >> 10;
            add_to(body + SPEED, -(times(sine(h) * 4, power) >> 8)); add_to(body + SPEED + 4, -(times(cosine(h) * 4, power) >> 8));
        } else if (r8(body + GROUND) && r32(state + WANTED) != StopRunning) { power = 0; w32(state + WANTED, StopRunning); inside(to::request_animation, e, 1); }
        break;
    case Jump: case JumpUp: case JumpDown:
        if (inside(try_grab, e)) return;
        if (steers && r8(body + ACTION) == Jumps) { const s32 h = stick_heading(); w32(body + SPEED, u32((sine(h) * 100 >> 8) * -10)); w32(body + SPEED + 4, u32((cosine(h) * 100 >> 8) * -10)); }
        break;
    case RunJump: case RunJumpDown: case RunJumpLast: {
        if (now != RunJump && inside(try_grab, e)) return;
        if (steers) turn(68);
        const s32 h = r16(body + HEADING), dx = sine(h) * 12 >> 4, dy = cosine(h) * 12 >> 4; w32(JumpSpeed, u32(dx)); w32(JumpSpeed + 4, u32(dy)); add_to(body + SPEED + 4, -dy); add_to(body + SPEED, -dx); break;
    }
    case Land: case StopRunning: w32(body + SPEED, u32(word(body + SPEED) / 2)); w32(body + SPEED + 4, u32(word(body + SPEED + 4) / 2)); break;
    case Attack1: case Attack2: case TurnFrom: case TurnFrom + 1: case TurnFrom + 2: case TurnTo: if (steers) turn(273); break;
    case Hang: case PullUp: inside(ledge_hang, e); return;
    case ClimbUpB: case ClimbHoldA: case ClimbUpA: case ClimbHoldB: case ClimbDownB: case ClimbDownA: case ClimbLeft: case ClimbRight: inside(wall_climb, e); w32(OnWall, 1); return;
    case SwingHoldA: case SwingB: case SwingA: case SwingHoldB: inside(overhead_climb, e); return;
    }
    w16(body + FALL, r16(r32(Falls) + (r8(body + GROUND) ? 4 : 2)));

    const u32 now = r32(state + NOW);
    if ((now == Fall || now == LetGo || now == JumpUp || now == JumpDown || now == RunJumpDown || now == RunJumpLast) && r8(body + GROUND) && r8(body + ACTION) != Jumps) {
        w8(control + JUMP_BOOST, 0); const bool runs = word(Strength) == 64 && now != Fall && now != LetGo; w8(body + ACTION, None); w32(state + WANTED, runs ? LandRunning : Land); start(e, 1, 0, 4);
        if (!runs) for (u32 i = 0; i < 8; i += 4) w32(body + SPEED + i, u32(times(word(body + SPEED + i), 0x300) >> 10));
        else if (steers && magnitude(turn_between(stick_heading(), half(body + HEADING))) > 0x200) for (u32 i = 0; i < 8; i += 4) w32(body + SPEED + i, u32(left(word(body + SPEED + i), 8) >> 10));
        w8(control + LANDED, 1);
    }
    if (r32(ButtonsPressed) & ButtonSearch) { w32(state + WANTED, Search); return; }
    if (script_is(r32(state + NOW), UsesItem) && !(r32(ButtonsHeld) & ButtonSearch)) { w32(state + WANTED, Stand); start(e, 1, 1, 4); }
    if (r32(ButtonsPressed) & ButtonAttack) switch (r32(state + NOW)) {        // up to three blows in a row
        case Attack1: w8(body + STEP, 6); break;
        case Attack2: case Attack3: w8(body + STEP, 7); break;
        default: w32(state + WANTED, Attack1); w8(body + STEP, 5); w8(body + ACTION, Attacking);
    }
    if ((r32(ButtonsPressed) & ButtonWeapon) && r32(state + NOW) - Hang >= 4) {
        const u32 item = u32(byte(Item)); if (!(r16(Items + item * 28 + 14) & 0x40) || r8(body + GROUND)) { const u32 count = inside(to::backpack_get_count, item); inside(to::backpack_use_item, u32(byte(Item)), count); }
    }
    if (r32(ButtonsPressed) & ButtonJump) {
        const u32 a = r32(state + NOW); const bool can = !((a >= Jump && a <= Land) || a == TurnFrom || (a >= Hang && a <= Hang + 2) || a == Fall || a == LetGo);
        if (can && r8(control + STEPS_IN_AIR) < 5 && !r8(control + JUMP_BOOST) && r8(body + ACTION) != Jumps) {
            const s32 fast = math::length_flat(load_vector(body + SPEED)); auto runs = [](u32 s) { return s == StartRun || s == Walk || s == Run || s == LandRunning; };
            w16(body + ROLL, 0); w16(body + PITCH, 0); w8(body + ACTION, None); w8(body + STEP, 0);
            if (fast < 3 || !(runs(r32(state + NOW)) || runs(r32(state + WANTED)))) { w32(state + WANTED, Jump); start(e, 0, 0, 4); return; }
            w32(state + WANTED, RunJump); start(e, 1, 0, 4); const s32 far = power < 32 ? 32 : left(power, 10) >> 10, h = r16(body + HEADING);
            w32(JumpSpeed, u32(times(sine(h) * 4, far) >> 8)); w32(JumpSpeed + 4, u32(times(cosine(h) * 4, far) >> 8)); return;
        }
    }
    if (r32(ButtonsHeld) & ButtonJump) {                // held longer: higher
        if (const s32 boost = byte(control + JUMP_BOOST); boost > 0) { add_to(body + SPEED + 8, times(quotient(10, 16 - boost), half(hero(e)))); add_byte(control + JUMP_BOOST, -1); }
    } else if (byte(control + JUMP_BOOST) < 32) w8(control + JUMP_BOOST, 0);
    if (word(body + SPEED + 8) >= 0x6400 || r8(body + ACTION) != Jumps) return;
    switch (r32(state + NOW)) {                         // past the top of the jump
    case JumpUp: w32(state + WANTED, Fall); w8(body + ACTION, None); break;
    case JumpDown: w8(body + ACTION, None); break;
    case RunJump: w8(body + ACTION, None); w32(state + WANTED, RunJumpDown);
    }
}

void push_path_object(u32 e) {
    Frame frame(0x38);
    const u32 control = r32(e + CONTROL), body = r32(e + BODY), state = r32(e + SCRIPT), object = r32(control + PUSHES), its_body = r32(object + BODY), its = r32(object + SOLID_STATE); const s32 y = half(StickY);
    const bool heavy = object && its && half(its + 0x1c) == 1;
    if (r8(control + PUSH_STEPS) >= 4 && (r32(ButtonsPressed) & ButtonAny)) { w8(control + PUSH_STEPS, 0); w32(state + WANTED, Stand); start(e, 1, 1, 4); w32(ButtonsPressed, 0); return; }
    if (!script_is(r32(state + NOW), Moves) && script_is(r32(state + PREVIOUS), Moves)) w8(control + PUSH_STEPS, 0);
    if (r8(control + PUSH_STEPS) >= 4 && !script_is(r32(state + NOW), Moves)) { w32(state + WANTED, PushReady); return; }
    bool can = r8(e + HERO) == 4 || (!r8(e + HERO) && !heavy);
    const s32 off = turn_between(half(body + HEADING), half(its_body + HEADING)), wide = half(its + 0x24) ? half(its + 0x24) * 4096 / 360 : 0x200; const bool behind = !(off > 0x800 - wide || off < wide - 0x800);
    if (const u32 end = r32(r32(object + PATH_STATE) + 0x50); end & 0x18) if (((y > 0) == behind) == !(end & 0x10)) can = false;        // at an end of its path
    if (half(its + 0x20) == 1 && (y < -50 || !behind)) can = false;                                                                    // goes one way only
    if (half(its + 0x20) == 2 && (y > 50 || behind)) can = false;
    if (r8(control + PUSH_STEPS) < 4) { inside(ground_control, e); return; }
    if (y <= 50 && y >= -50) {
        w8(body + ACTION, PushWaits); const u32 now = r32(state + NOW); if (now - StuckRight < 2) return;
        w32(state + WANTED, now == PushLeft || now == PushRest ? PushRest : PushReady); if (r32(state + NOW) != r32(state + WANTED)) start(e, 1, 1, 4);
        return;
    }
    if (!can) { w32(state + WANTED, y > 50 ? StuckRight : StuckLeft); return; }
    const u32 now = r32(state + NOW), to = y > 50 ? PushRight : PushLeft, back = y > 50 ? PushLeft : PushRight;
    if (now != back) { w32(state + WANTED, to); if (now != to && !r8(e + STEP_SOUND)) voice(e, 1, e); }
    w8(body + ACTION, PushesObject);
}

// ---- Every step
void leave_aim(u32 e) {
    Frame frame(0x10);
    const u32 control = r32(e + CONTROL); w32(control + IDLE_SCRIPT, Aim);
    if (byte(control + CAMERA_MODE) == 1) { set_bits(e + FLAGS, 0x80); camera(0, 0, e, 0); set_bits(e + FLAGS, 0x80); }
}
math::Angles aim(u32 eye, u32 control, u32 ahead) {     // from the camera to an eighth of the way to its target
    const Vector from = load_vector(eye); Vector to; s32* const t = &to.x; const s32* const f = &from.x; for (u32 i = 0; i < 3; ++i) t[i] = s32(plus(u32(f[i]), u32(difference(word(control + AIM_AT + i * 4), f[i]) >> 3)));
    store_vector(ahead, to); return math::look_at(from, to);
}
void aim_view(u32 e, u32 body, u32 control, u32 state) {
    w32(state + WANTED, Stand); start(e, 1, 0, 4); clear_bits(e + FLAGS, 0x80); const u32 ahead = local(0x28);
    if (!r8(Aiming)) { w16(body + HEADING, u32(aim(r32(r32(Camera) + BODY), control, ahead).z)); camera(0, 0, e, 0); set_bits(e + FLAGS, 0x80); }
    if (!(r16(Items + u32(byte(Item)) * 28 + 14) & 0x20)) return;
    if (byte(AimReload) < 30) add_byte(AimReload, 1);
    if ((r32(ButtonsPressed) & ButtonWeapon) && byte(AimReload) == 30) {
        w8(AimReload, 0); const u32 eye = r32(r32(Camera) + BODY); const math::Angles a = aim(eye, control, ahead); const u32 shot = r32(WeaponShots + r32(Weapon) * 4), count = r8(e + HERO) == 1 ? 3 : 1; voice(e, 5, e);
        for (u32 i = 0; i < count; ++i) {
            const u32 made = inside(to::spawn_owned_like, eye, 4, shot & 0xff, e); if (Europe && !made) continue;
            const u32 b = r32(made + BODY); if (r8(e + HERO) == 1) w16(b + DRAG, i);
            w16(b + ROLL, u32(a.x)); w16(b + PITCH, u32(a.y)); w16(b + TAKEN, 1); w16(b + HEADING, u32(a.z));
        }
    }
    const u32 cross = inside(to::find_file, 0x100001a); call(draw_sprite, at(0x8008a2a4, 0x8008a614), 237, Europe ? 117 : 109, 0, cross, 0x5000061, 0, 0x100, 0x100, 0x10808080);
}
void poison_and_warnings(u32 e, u32 body) {             // the tint of the hearts: red, green, blue
    u32 red = r8(Tint), green = r8(Tint + 1), blue = r8(Tint + 2); auto show = [] { inside(to::hud_show_items, 0, 2); };
    if (byte(Poison) > 0) {
        if (red) red -= 2;
        if (green < 0x80) green += 2;
        w8(Tint, red); w8(Tint + 1, green); w8(Tint + 2, blue);
        if (r32(Steps) % 50 == 0 && !r8(SceneSwitch)) { inside(damage_b, 1, e, s8(0), s8(0), s8(0)); add_byte(Poison, -1); if (!r8(Poison) && !half(Health)) w8(Poison, 20); }
        show();
    } else if (half(Lives)) {
        if (red < 0x40) { red += 2; show(); } if (green) { green -= 2; show(); } if (blue) { blue -= 2; show(); }
        w8(Tint, red); w8(Tint + 1, green); w8(Tint + 2, blue);
    }
    if (half(Health) < 11 && !(r32(GameFlags) & 1) && r8(body + ACTION) != Scene) show();
}

void update(u32 e) {
    Frame frame(0x60);
    const u32 control = r32(e + CONTROL), body = r32(e + BODY), state = r32(e + SCRIPT);
    if (byte(GameMode) == 9) {                          // a level above a pit
        w16(body + SHADOW, word(body + FLOOR) > 0x7d000 ? 0x400 : 0);
        if (word(body + 8) <= 0x7d000) { w8(body + GROUND, 1); inside(touch_hazard, Pit, e, body, state); return; }
    }
    const u32 floor = inside(to::get_floor_surface_flags, body);
    if (r8(body + ACTION) == FallsToDeath) { w16(body + SHADOW, 0); add_half(body + FALL, -25); inside(fall_to_death, e, body, state); }
    else if ((floor & 0x80) && word(body + FLOOR) >= s32(plus(r32(body + 8), r32(body + SPEED + 8)))) { w16(e + LISTED, r16(e + LISTED) & 0xff7f); relink(e); inside(touch_hazard, Pit, e, body, state); inside(fall_to_death, e, body, state); }
    if (script_is(r32(state + NOW), Dies) || script_is(r32(state + WANTED), Dies)) {
        const u32 mouth = local(0x28); if (r8(body + WATER) != Swimming || r32(Steps) % 3 || r16(body + OPACITY) != 255 || !marker(e, Feet, mouth)) return;
        const u32 bubble = particle(9, mouth); if (!Europe || bubble) w32(bubble + 0x38, r32(body + SURFACE)); return;
    }
    if (r8(control + SPLASHED)) add_byte(control + SPLASHED, -1);
    if (!script_is(r32(state + NOW), Blinks) && !script_is(r32(state + NOW), Hides)) clear_bits(e + FLAGS, 0x300000);
    if (!script_is(r32(state + NOW), Moves) && !script_is(r32(state + NOW), Pushes)) w8(control + PUSH_STEPS, 0);
    if (r8(e + HERO) == 1) inside(to::light_add, 1, body, 0, 4);
    if (byte(control + UNHURT) > 0) {                   // after a blow: blinks
        add_byte(control + UNHURT, -1);
        if (byte(control + UNHURT) <= 0) { clear_bits(e + FLAGS2, 0x80); set_bits(e + FLAGS, 0x80); w16(body + OPACITY, 255); }
        else { if (r8(control + UNHURT) & 1) set_bits(e + FLAGS, 0x80); else clear_bits(e + FLAGS, 0x80); set_bits(e + FLAGS2, 0x80); }
    }
    poison_and_warnings(e, body);
    w32(at(0x8009687c, 0x80096bfc), u32(r8(body + WATER) == Wading ? 100 : r8(body + WATER) == Swimming ? 50 : 150) << 10);
    const bool shallow = difference(word(body + SURFACE), word(body + FLOOR)) < 0x7800;
    if (r8(body + ACTION) == Held) return;
    if (r8(body + STEP) == Rides) { inside(leave_aim, e); return; }
    bool may_aim = true; auto toggle = [] { w8(Aiming, !r8(Aiming)); };
    if ((r32(ButtonsPressed) & ButtonAim) && r32(state + NOW) < IdleLast) toggle();
    if (byte(control + CAMERA_MODE) == 6) toggle();
    if (r8(Aiming)) {
        if ((r32(e + FLAGS2) & 0x100000) || !shallow || !r8(body + GROUND) || r8(SceneSwitch) || r8(BusySwitch)) w8(Aiming, 0);
        may_aim = r32(state + NOW) - Stand < 5 && r32(state + WANTED) - Stand < 5;
        if (script_is(r32(state + NOW), Dies)) { w8(control + UNHURT, 0); w8(Aiming, 0); clear_bits(e + FLAGS2, 0x80); }
        if (r8(body + ACTION) == Scene || (r32(GameFlags) & 1)) w8(Aiming, 0);
        if (r8(body + STEP) == SceneStep) { w8(body + ACTION, None); w8(Aiming, 0); }
    }
    if (byte(control + CAMERA_MODE) == 1) { aim_view(e, body, control, state); return; }
    if (r8(Aiming) && may_aim) camera(1, 0, e, 0);
    w16(e + LISTED, r16(e + LISTED) | 0x88); relink(e);
    const u32 ground_fall = 4, water_fall = 983;
    if (r8(body + WATER) == Dry) {
        set_bits(e + FLAGS, 4); relink(e);
        if (r32(state + NOW) - SwimStroke >= 2) { w16(body + FALL, r16(r32(Falls) + ground_fall)); if (r32(control + PUSHES) || r8(control + PUSH_STEPS) >= 4) inside(push_path_object, e); else inside(ground_control, e); return; }
        if (r8(body + GROUND)) { w16(body + FALL, r16(r32(Falls) + ground_fall)); inside(ground_control, e); return; }
        w16(body + FALL, water_fall); set_bits(e + FLAGS, 4); inside(swim_control, e); return;
    }
    if (r8(body + WATER) == Wading && (shallow || word(body + SPEED + 8) >= 0x5000 || r32(state + NOW) - SwimStroke >= 8)) { w16(body + FALL, r16(r32(Falls) + ground_fall)); set_bits(e + FLAGS, 4); inside(ground_control, e); return; }
    if (r8(body + WATER) != Wading && r8(body + WATER) != Swimming) return;
    clear_bits(e + FLAGS, 4); w16(body + FALL, water_fall); inside(swim_control, e);
}

// The player's turn in a step. The vehicle levels have their own code; it lies in the overlay loaded with the level.
void update_with_pad(u32 e) {
    Frame frame(0x38);
    constexpr u32 nothing = at(0x80030e68, 0x80031084), idle = at(0x8002aee8, 0x8002b0dc), busy = at(0x800958dc, 0x80095c4c);
    if (byte(CameraState)) { guest(nothing, e); return; }
    u32 pad[6]; for (u32 i = 0; i < 6; ++i) pad[i] = r32(Pad + i * 4);
    if (r32(at(0x80095880, 0x80095bf0)) || (r32(GameFlags) & 0x11) == 1 || r8(r32(e + BODY) + ACTION) == Scene) { w32(ButtonsPressed, 0); w32(ButtonsHeld, 0); w32(Strength, 0); w16(StickY, 0); w16(StickX, 0); }
    u32 own = nothing;
    switch (byte(GameMode)) {
    case 0: case 3: case 6: case 7: case 9: case 11: case 14: case 12:
        own = 0; if (r32(busy)) guest(idle, e); else { const bool guards = byte(GameMode) == 12; inside(update, e); if (guards) inside(to::guard_caught_player_sequence, e); }
        break;
    case 2: own = at(0x8009fba8, 0x8009ff28); break; case 4: own = at(0x8009f26c, 0x8009f5ec); break; case 5: own = at(0x8009fe0c, 0x800a025c); break; case 8: own = at(0x8009ebe8, 0x8009ef68); break;
    case 10: own = at(0x8009f3a0, 0x8009f720); break; case 13: own = at(0x8009f5d4, 0x8009f954); break; case 17: own = at(0x8009e644, 0x8009e9c4); break; case 18: own = at(0x8009e4bc, 0x8009e83c); break;
    case 19: own = at(0x8009dc5c, 0x8009dfdc); break; case 20: own = at(0x8009e070, 0x8009e3f0); break; case 21: own = at(0x8009d9dc, 0x8009dd5c);
    }
    if (own) guest(own, e);
    for (u32 i = 0; i < 6; ++i) w32(Pad + i * 4, pad[i]);
}

void ground_state(u32 e) {                              // GROUND: 0 in the air, 1 on an object, 2 on the floor
    const u32 body = r32(e + BODY); if ((r32(e + FLAGS) & 0x100) || !(r32(body + BODY_FLAGS) & 0x80000)) return;
    if (r8(body + WATER) == Swimming) w8(body + GROUND, 0);
    const u32 poly = r32(body + POLY); if (!(r16(e + LISTED) & 4) || r8(body + GROUND)) return;
    if (const s32 z = word(body + 8), floor = word(body + FLOOR); z < floor) { w32(body + 8, u32(floor)); w32(body + SPEED + 8, 0); w8(body + GROUND, 2); }
    else if (poly && difference(z, floor) < 0x2800 && word(body + SPEED + 8) <= 0x800 && (r16(poly + 0x1e) & 0x8000)) { w8(body + GROUND, 2); return; }
    Vector pushed = load_vector(PushTotal); if (!(pushed.x | pushed.y | pushed.z)) return;
    pushed = math::normalise_16_16({left(pushed.x, 6), left(pushed.y, 6), left(pushed.z, 6)}); if (pushed.z > 0xcccc) w8(body + GROUND, 2);        // pushed up by something steep: stands on it
}

// ---- Which hero
u32 select_model() {                                   // its model, and who it is: the player's entity is made with this number
    constexpr u32 save = at(0x80098eb8, 0x80099238), demo = at(0x80095c1e, 0x80095f8e); u32 who = 0;
    if (r8(save + 0x11c)) who = r8(save + 0x11f); else if (r8(demo + 1)) who = r8(at(0x80095ee4, 0x80096250) + u32(byte(demo)));
    switch (byte(GameMode)) { case 4: who = 11; break; case 8: who = 12; break; case 13: who = 14; }
    const s32 model = half(r32(r32(at(0x80095784, 0x80095af4)) + who * 4) + 0x10); w32(at(0x8009675c, 0x80096adc), r32(r32(at(0x800948b8, 0x80094c28)) + u32(model * 12)));
    return who;
}
void set_abilities(u32 e) {
    Frame frame(0x10);
    const u32 control = r32(e + CONTROL); w32(control + ABILITIES, 0); inside(to::check_weapon_allowed);
    if (r8(e + HERO) == 0) set_bits(control + ABILITIES, CanClimb | CanSwing); else if (r8(e + HERO) == 5) set_bits(control + ABILITIES, CanClimb);
}
void rebuild(u32 e, u32 free_files) {
    Frame frame(0x30);
    const u32 control = r32(e + CONTROL), state = r32(e + SCRIPT), body = r32(e + BODY);
    w16(control + SCRIPT_MARK, 0xffff); inside(to::object_free_model_memory, e);
    if (free_files) if (const u32 file = r32(body + FILE_)) { inside(to::destroy_entities_using_pack, r32(file + 8)); inside(to::file_unload, r32(body + FILE_)); }
    inside(to::sfx_stop_on_entity, e, 32, 0xffffffff); inside(to::entity_setup_from_definition, e, r32(e + DEFINITION), 0, 1, 0xffffffff); inside(to::set_actor_shadow, body, 0x20002bf, 0x400);
    inside(to::search_reset_all); inside(to::delete_owned_entities, e); inside(to::entity_default_lists, e);
    { const bool aims = byte(control + CAMERA_MODE) == 1; w16(control + SCRIPT_MARK2, 0); w8(control + PUSH_STEPS, 0); if (aims) camera(0, 0, e, 0); }
    w8(body + ACTION, None); w8(body + STEP, 0); if (state) { w32(state + WANTED, Stand); start(e, 1, 0, 4); }
    inside(set_abilities, e);
}
void init(u32 e) {
    Frame frame(0x18);
    const u32 eye = r32(r32(Camera) + BODY), control = r32(e + CONTROL); w32(Player, e); w32(OnWall, 0); w32(OnBar, 0);
    set_bits(e + FLAGS, 0x900); clear_bits(e + FLAGS2, 0x80); const u32 body = r32(e + BODY); w16(e + LISTED, r16(e + LISTED) | 4);
    w16(control + AIR, AIR_FULL); w8(control + SPLASHED, 0); w32(control + SINK_SPEED, 0); w8(control + UNHURT, 0); w32(control + FOLLOWS, 0);
    w16(body + FLOOR_SECTION, 0xffff); w16(body + DRAG, 500); w16(body + OPACITY, 255); w32(body + POLY, 0); w32(body + RECORD, 0); for (u32 i = 0; i < 6; i += 2) w16(body + SCALE + i, 0x400);
    stop(body); w8(body + ACTION, None); w8(body + STEP, 0); w32(body + TIRED, 0); w32(body + TINT, 0x80404040); w32(body + TINT + 4, 0x80404040); w8(body + WATER, Dry);
    w32(control + PUSHES, 0); w32(body + STANDS_ON, 0); w32(body + 0x9c, 0); w32(body + HIT_BY, 0); w32(body + TOUCHES, 0); clear_bits(body + BODY_FLAGS, 0xf0000);
    w16(AirSeen, 99); w16(AirShown, 99);
    if ((!r32(Restarts) && !r8(at(0x80098fd4, 0x80099354))) || !half(Health)) { w16(HealthSeen, 50); w16(Health, 50); }
    rebuild(e, 0); inside(to::choose_default_weapon); inside(to::update_poison_tint); camera(0, eye, e, 0); w8(Aiming, 0);
}
}
}

void add_milo() {
    using namespace milo;
    auto hook = [](const char* name, u32 usa, u32 eu, Fn fn) { add("milo", name, at(usa, eu), fn); };
    hook("damage_player_default_a", 0x80013b64, 0x80013b64, by_table<to::damage_player_default_a>);
    hook("damage_player_default_b", 0x80013b98, 0x80013b98, [] { damage_b(s32(arg(0)), arg(1), s8(arg(2)), s8(arg(3)), s8(stacked(4))); return 0u; });
    hook("damage_player", 0x80013bd4, 0x80013bd4, [] { damage(s32(arg(0)), arg(1), s8(arg(2)), s8(arg(3)), s8(stacked(4)), s8(stacked(5))); return 0u; });
    hook("kill_player", 0x80013f94, 0x80013f94, [] { kill(); return 0u; });
    hook("place_player_at_checkpoint", 0x800142ac, 0x800142ac, by_table<to::place_player_at_checkpoint>);
    hook("use_up_ammo", 0x80016498, 0x800164e0, by_table<to::use_up_ammo>);
    hook("select_weapon", 0x8001bc94, 0x8001bd54, by_table<to::select_weapon>);
    hook("slide_ride_update", 0x8001fc2c, 0x8001fd14, [] { slide_ride(arg(0), arg(1)); return 0u; });
    hook("player_update_with_pad_guard", 0x8002b30c, 0x8002b500, [] { update_with_pad(arg(0)); return 0u; });
    hook("milo_choose_walk_run", 0x8002fef8, 0x8003010c, [] { choose_walk_run(arg(0), arg(1), arg(2), s32(arg(3))); return 0u; });
    hook("milo_ground_control", 0x8002ffe8, 0x800301fc, [] { ground_control(arg(0)); return 0u; });
    hook("milo_push_path_object", 0x80030e70, 0x8003108c, [] { push_path_object(arg(0)); return 0u; });
    hook("milo_leave_aim_view", 0x80031268, 0x80031484, [] { leave_aim(arg(0)); return 0u; });
    hook("milo_update", 0x800312e0, 0x800314fc, by_table<to::milo_update>);
    hook("milo_try_grab", 0x80031eb0, 0x800320e4, [] { return u32(try_grab(arg(0))); });
    hook("milo_ledge_hang", 0x80032404, 0x80032638, [] { ledge_hang(arg(0)); return 0u; });
    hook("milo_overhead_climb", 0x80032754, 0x80032988, [] { overhead_climb(arg(0)); return 0u; });
    hook("milo_swim_control", 0x80032bb8, 0x80032dec, [] { swim_control(arg(0)); return 0u; });
    hook("milo_wall_climb", 0x80033a44, 0x80033c84, [] { wall_climb(arg(0)); return 0u; });
    hook("milo_fall_death", 0x80037dc8, 0x80038008, [] { fall_to_death(arg(0), arg(1), arg(3)); return 0u; });
    hook("milo_touch_hazard", 0x8003806c, 0x800382ac, [] { touch_hazard(arg(0), arg(1), arg(2), arg(3)); return 0u; });
    hook("select_hero_model", 0x8003f9ec, 0x8003fbac, by_table<to::select_hero_model>);
    hook("hero_set_ability_flags", 0x800404cc, 0x8004068c, [] { set_abilities(arg(0)); return 0u; });
    hook("hero_rebuild", 0x8004054c, 0x8004070c, by_table<to::hero_rebuild>);
    hook("hero_init", 0x80040698, 0x80040858, by_table<to::hero_init>);
    hook("milo_update_ground_state", 0x800569e0, 0x80056bd8, by_table<to::milo_update_ground_state>);
}
}

// For the other files: calls.h.
namespace atl::to {
using namespace milo;
u32 milo_update_ground_state(u32 a0) { ground_state(a0); return 0u; }
u32 damage_player_default_a(u32 a0, u32 a1, u32 a2, u32 a3) { damage_a(s32(a0), a1, s8(a2), s8(a3)); return 0u; }
u32 select_hero_model() { return select_model(); }
u32 hero_init(u32 a0) { init(a0); return 0u; }
u32 select_weapon(u32 a0) { milo::select_weapon(a0); return 0u; }
u32 milo_update(u32 a0) { update(a0); return 0u; }
u32 use_up_ammo() { milo::use_up_ammo(); return 0u; }
u32 hero_rebuild(u32 a0, u32 a1) { rebuild(a0, a1); return 0u; }
u32 place_player_at_checkpoint(u32 a0) { place_at_checkpoint(a0); return 0u; }
}
