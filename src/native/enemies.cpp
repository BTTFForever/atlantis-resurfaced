// Enemies and companions, translated exactly from the console's code. The names and layouts are in enemies.h.
// Code of other parts is called with guest(), in the original's order: it sees the same memory at each call.
#include "enemies.h"
#include "maths.h"

namespace atl {
namespace enemies {
namespace {
using math::plus; using math::difference; using math::times; using math::magnitude; using math::Vector; using math::load_vector; using math::store_vector;
#ifdef ATLANTIS_EU
constexpr bool Europe = true;                           // the later version of the game: looks whether there was room for a new particle
#else
constexpr bool Europe = false;
#endif
constexpr u32 Player = at(0x80095e84, 0x800961f0), GameMode = at(0x800956ad, 0x80095a1d), GameFlags = at(0x800999a8, 0x80099d28), Steps = at(0x80095c08, 0x80095f78), Restarting = at(0x80095880, 0x80095bf0),
              Falling = at(0x8009671c, 0x80096a9c), Lists = at(0x800966d8, 0x80096a58), Sections = at(0x800967a8, 0x80096b28), Hiding = at(0x80096754, 0x80096ad4), Sines = at(0x8008cb9c, 0x8008cf0c),
              StreamBusy = at(0x80096948, 0x80096cc8), ScreenState = at(0x80095e8c, 0x800961f8), Health = at(0x80096762, 0x80096ae2), HealthSeen = at(0x80096778, 0x80096af8), Tint = at(0x8008a2f4, 0x8008a664),
              Voices = at(0x800872bc, 0x8008762c), BombPause = at(0x800a130c, 0x800a175c), GuardLine = at(0x80095489, 0x800957f9),
              CaughtSteps = at(0x80095246, 0x800955b6), CaughtLine = at(0x80095244, 0x800955b4), CaughtAnswer = at(0x80095245, 0x800955b5), CaughtSwitch = at(0x80095240, 0x800955b0), CaughtAnswers = at(0x800882e4, 0x80088654);
// The monsters' scripts
constexpr u32 ThrowerNear = at(0x800881a4, 0x80088514), ThrowerThrows = at(0x80088200, 0x80088570), GuardAlert = at(0x8008824c, 0x800885bc), GuardPatrols = at(0x80088298, 0x80088608), Dances = at(0x800884e0, 0x80088850),
              Thrower40Near = at(0x8008852c, 0x8008889c), Thrower40Throws = at(0x8008859c, 0x8008890c), LouisGround = at(0x800886b4, 0x80088a24), LouisHigh = at(0x800886f8, 0x80088a68),
              Thrower7Near = at(0x800887c0, 0x80088b30), Thrower7Throws = at(0x80095364, 0x800956d4), CasterNear = at(0x80088858, 0x80088bc8), CasterThrows = at(0x8008880c, 0x80088b7c);

constexpr u32 script_is_class = at(0x8003e098, 0x8003e2e0), start_queued_animation = at(0x80039dc0, 0x8003a008), request_animation = at(0x80039e00, 0x8003a048), set_animation_script = at(0x80039e24, 0x8003a06c),
              entity_lists_relink = at(0x8003e240, 0x8003e488), spawn_entity = at(0x8003fb18, 0x8003fcd8), entity_despawn = at(0x8002ea80, 0x8002ec94), restart_at_checkpoint = at(0x8002ed34, 0x8002ef48),
              marker_position = at(0x8005fbc8, 0x8005fe78), line_of_sight = at(0x800562e8, 0x800564e0), level_get_path = at(0x8004a2f4, 0x8004a4b4), path_nearest_node = at(0x80027dcc, 0x80027ef0),
              path_follow_update = at(0x80027648, 0x8002776c), rejoin_path = 0x80013a74, damage_player = 0x80013b98, play_sound = at(0x80028564, 0x80028688), speech_volume = at(0x80022d44, 0x80022e5c),
              stream_command = at(0x80066044, 0x8006631c), rumble = at(0x800688f4, 0x80068bcc), view_fade = at(0x800510c0, 0x80051290), spawn_effect_model = at(0x80025cb4, 0x80025de4),
              particle_spawn = at(0x800370e4, 0x80037324), particle_at_body = at(0x800370bc, 0x800372fc), find_file = at(0x80043660, 0x80043820), skeleton_create = at(0x8004e280, 0x8004e440), model_index = at(0x80044558, 0x80044718);

s32 word(u32 a) { return s32(r32(a)); }
s32 half(u32 a) { return s16(r16(a)); }
s32 byte(u32 a) { return s8(r8(a)); }
void add_to(u32 a, s32 v) { w32(a, plus(r32(a), u32(v))); }
void add_half(u32 a, s32 v) { w16(a, u32(r16(a)) + u32(v)); }
void add_byte(u32 a, s32 v) { w8(a, u32(r8(a)) + u32(v)); }
void set_bits(u32 a, u32 v) { w32(a, r32(a) | v); }
void clear_bits(u32 a, u32 v) { w32(a, r32(a) & ~v); }
void change_ways(u32 mind, u32 off, u32 on) { w16(mind + WAYS, (r16(mind + WAYS) & ~off) | on); }
bool way(u32 mind, u32 bits) { return (r16(mind + WAYS) & bits) != 0; }
s32 left(s32 a, int n) { return s32(u32(a) << n); }
s32 quotient(s32 a, s32 b) { return !b ? (a < 0 ? 1 : -1) : b == -1 ? s32(0u - u32(a)) : a / b; }     // the console divides by zero without a fault
s32 sine(s32 a) { return half(Sines + (u32(a) & 0xfff) * 4); }
s32 cosine(s32 a) { return half(Sines + 2 + (u32(a) & 0xfff) * 4); }
s32 direction(s32 x, s32 y) { return s16(math::angle_of(x, y)); }
s32 turn_between(s32 to, s32 from) { return left(difference(to, from), 20) >> 20; }     // -2048 to 2047
s32 heading_to(Vector from, Vector to) { return direction(difference(from.x, to.x) >> 10, difference(from.y, to.y) >> 10); }
s32 turn_needed(u32 body, Vector to) { return turn_between(heading_to(load_vector(body), to), half(body + HEADING)); }
s32 chance(s32 limit) { return limit ? math::below(math::gameplay_random(), limit) : 0; }             // 0 to limit - 1
s32 visual_chance(s32 limit) { return limit ? math::below(math::random(math::visual), limit) : 0; }
u32 staggered(u32 object, u32 every) { return plus(r32(Steps), u32(s32(object) >> 7)) % every; }      // each object has its turn in another step
s32 distance(u32 a, u32 b) { return math::distance(load_vector(a), load_vector(b)); }
s32 distance_flat(Vector a, u32 b) { return math::distance_flat(a, load_vector(b)); }
s32 distance_flat(u32 a, u32 b) { return distance_flat(load_vector(a), b); }
s32 half_width(u32 body) { return s16(r32(body + SIZE)) >> 2; }
u32 player_body() { return r32(r32(Player) + BODY); }
bool is_player_hurt() { return (r32(r32(Player) + FLAGS2) & CannotBeHurt) != 0; }

struct Block { u32 a, n; explicit Block(u32 bytes) : n(bytes) { a = cpu->gpr[29] -= n; } ~Block() { cpu->gpr[29] += n; } Block(const Block&) = delete; operator u32() const { return a; } };     // on the game's stack
template <class... More> u32 call(u32 fn, u32 a, u32 b, u32 c, u32 d, More... more) {       // more than four arguments: the rest goes on the stack, where guest() will leave it
    const u32 rest[] = {u32(more)...}; Block room(0x40); u32 to = cpu->gpr[29] - 0x20 + 0x10; for (u32 v : rest) { w32(to, v); to += 4; } return guest(fn, a, b, c, d);
}
u32 stacked(int i) { return r32(cpu->gpr[29] + u32(i) * 4); }                                // an argument after the fourth

bool script_is(u32 animation, u32 kind) { return (guest(script_is_class, animation, kind) & 0xff) != 0; }
void start(u32 e, u32 again, u32 keep) { guest(set_animation_script, e, again, keep, 4); }
void queue(u32 e, u32 state, u32 animation) { w32(state + WANTED, animation); guest(start_queued_animation, e); }
void relink(u32 e) { guest(entity_lists_relink, e); }
bool marker(u32 e, u32 which, u32 to) { return guest(marker_position, e, which, to, 8) == which; }
bool in_sight(u32 from, u32 to, u32 out) { return !guest(line_of_sight, from, to, out); }
void effect(u32 body, u32 model, u32 animation, u32 section) { call(spawn_effect_model, r32(body), r32(body + 4), r32(body + 8), model, animation, section, 1); }
void bubble(u32 body, u32 place, s32 rises) {
    const u32 p = guest(particle_spawn, 9, place, 0xffffffff, 0);
    if (!Europe || p) w32(p + 0x38, plus(r32(body + 8), u32(rises)));
}

bool player_is_dying() { return is_player_hurt() || script_is(r32(r32(r32(Player) + SCRIPT) + NOW), Dies); }

// ---- Steering
void turn_yaw(Vector from, Vector to, u32 body, s32 rate, s32& error) {
    error = turn_between(heading_to(from, to), half(body + HEADING)); w16(body + TURN, u32(times(error, rate) >> 10));
}
void turn_yaw_pitch(Vector from, Vector to, u32 body, s32 rate, s32& error) {
    const s32 x = difference(from.x, to.x) >> 10, y = difference(from.y, to.y) >> 10, z = difference(from.z, to.z) >> 10, far = s32(plus(u32(times(x, x)), u32(times(y, y))));
    turn_yaw(from, to, body, rate, error);
    w32(body + PITCH_SPEED, u32(times(turn_between(direction(far <= 0 ? 0 : math::square_root(far), z) - 0x400, half(body + PITCH)), rate) >> 10));
}

// The push in the monster's own directions becomes speed. Half of the speed of the step before stays.
void accelerate_flat(u32 angles, u32 push, u32 body) {
    const s32 c = cosine(r16(angles + 4)) * 4, s = sine(r16(angles + 4)) * 4, across = word(push), along = word(push + 4); s32 x = word(body + SPEED) / 2, y = word(body + SPEED + 4) / 2;
    x = difference(difference(x, times(across, c) >> 12), times(along, s) >> 12); y = difference(difference(y, times(across, -s) >> 12), times(along, c) >> 12);
    w32(body + SPEED, u32(x)); w32(body + SPEED + 4, u32(y)); add_to(body + SPEED + 8, word(push + 8));
}
void accelerate_3d(u32 angles, u32 push, u32 body) {
    const s32 c = cosine(r16(angles + 4)) * 4, s = sine(r16(angles + 4)) * 4, pc = cosine(r16(angles + 2)) * 4, ps = sine(r16(angles + 2)) * 4, across = word(push), along = word(push + 4), up = word(push + 8);
    s32 x = word(body + SPEED) / 2, y = word(body + SPEED + 4) / 2, z = word(body + SPEED + 8) / 2;
    x = difference(x, times(across, c) >> 12); y = difference(y, times(across, -s) >> 12);
    x = difference(x, times(along, s * pc >> 14) >> 12); y = difference(y, times(along, c * pc >> 14) >> 12); z = s32(plus(u32(z), u32(times(along, ps) >> 12)));
    x = difference(x, times(up, s * ps >> 14) >> 12); y = difference(y, times(up, c * ps >> 14) >> 12); z = s32(plus(u32(z), u32(times(up, -pc) >> 12)));
    w32(body + SPEED, u32(x)); w32(body + SPEED + 4, u32(y)); w32(body + SPEED + 8, u32(z));
}

// Which way it pushes, by its style; less of it the sharper it turns
void movement_style(u32 mind, s32 error) {
    const s32 power = word(mind + POWER), back = difference(0, power); const u32 across = mind + PUSH, along = mind + PUSH + 4;
    auto push = [&](s32 x, s32 y) { w32(across, u32(x)); w32(along, u32(y)); w32(mind + PUSH + 8, 0); };
    switch (u32(s16(r16(mind + STYLE) - StyleFirst))) {
    case 0: case 11: push(0, power); break;
    case 1: push(0, back); break;
    case 2: push(back, 0); break;
    case 3: push(power, 0); break;
    case 4: push(back, power / 2); break;
    case 5: push(power, power / 2); break;
    case 6: push(back, power); break;
    case 7: push(power, power); break;
    case 8: push(times(cosine(r16(mind + WEAVE)) * 4, half(mind + WEAVE_WIDTH)) >> 10, power); add_half(mind + WEAVE, byte(mind + WEAVE_SPEED)); break;
    }
    const s32 sharp = magnitude(times(error, half(mind + SLOWS)) >> 10), much = magnitude((sharp > 0x200 ? 0x200 : sharp) - 0x200);
    for (u32 a : {across, along}) w32(a, u32((times(word(a), much) >> 9) / 4));
}

// ---- The point it steers to
void blend_target(u32 mind) {                           // meant to glide from the old point to the new one, but the original then writes the new one over the result
    add_half(mind + BLEND, 0x33); if (half(mind + BLEND) >= 0x400) w16(mind + BLEND, 0x400);
    store_vector(mind + AIM, load_vector(mind + AIM_NEXT));
}

void set_target(u32 e, s32 state, s32 steps) {          // steps: until it aims again; 0 now, below 0 only on a path
    const u32 mind = r32(e + MIND), body = r32(e + BODY), target = r32(r32(mind) + BODY);
    if (player_is_dying() && u16(r16(mind + STATE) - Chase) < 5 && !way(mind, NotMoving)) w16(mind + STATE, r32(e + ROUTE) ? BackToPath : GoHome);
    if (const u32 kind = r16(mind + ATTACK_KIND); kind != 5 && kind != 6)
        w16(mind + REACH, u32(r16(body + RADIUS)) + u32(half_width(body) >> (r32(body + SIZE) & 1)) + u32(half_width(target) >> (r32(target + SIZE) & 1)));
    if (half(mind + STATE) == state) {
        if (steps < 0) { if (state != s32(OnPath)) return; }
        else { if (steps) return; w16(mind + BLEND, 0); store_vector(mind + AIM_BEFORE, load_vector(mind + AIM)); }
    }
    s32 side = 0, ahead = 0, x = 0, y = 0;
    switch (u32(state)) {
    case Chase: { Vector v = load_vector(target); v.z = s32(plus(u32(v.z), r32(mind + AIM_HEIGHT) << 10)); store_vector(mind + AIM_NEXT, v); return; }
    case AimLeft: side = -half(mind + BESIDE); break;
    case AimRight: side = half(mind + BESIDE); break;
    case AimAhead: ahead = half(mind + BESIDE); break;
    case AimBehind: ahead = -half(mind + BESIDE); break;
    case GoHome: case BackToPath: { const Vector v = load_vector(mind + HOME); store_vector(mind + AIM_NEXT, v); store_vector(mind + AIM, v); return; }
    case Retrace: { const Vector v = load_vector(mind + TRAIL + r8(mind + TRAIL_AT) * 12u); store_vector(mind + AIM_NEXT, v); store_vector(mind + AIM, v); return; }
    default: return;
    }
    if (target) math::rotate_2d(half(target + HEADING), side, ahead, x, y);
    w32(mind + AIM_NEXT, plus(r32(target), u32(x) << 10)); w32(mind + AIM_NEXT + 4, plus(r32(target + 4), u32(y) << 10));
    w32(mind + AIM_NEXT + 8, plus(plus(r32(target + 8), u32(half(target + CENTRE) >> 10)), r32(mind + AIM_HEIGHT) << 10));
}

// ---- The script
void run_script(u32 e) {
    const u32 mind = r32(e + MIND); if (!mind) return;
    add_half(mind + WAIT_STEPS, -1);
    if (half(mind + WAIT_STEPS) > 0 && half(mind + WAIT_DISTANCE) <= word(mind + AIM_DISTANCE)) return;
    w16(mind + WAIT_STEPS, 0); w16(mind + WAIT_DISTANCE, 0);
    const u32 pc = mind + COMMANDS;
    auto value = [&](u32 i) { return r32(r32(pc) + i * 4); };
    auto go_to = [&](u32 i) { w32(pc, value(i)); };     // each jump holds the places it may go to
    for (;;) {
        const u32 command = value(0), a = command < Mark1 || command > ToMark2 ? value(1) : 0;
        switch (command) {
        case SetPower: w32(mind + POWER, a << 10); break;
        case SetTurnRate: w16(mind + TURN_RATE, a); break;
        case SetSlows: w16(mind + SLOWS, a); break;
        case SetBeside: w16(mind + BESIDE, a); break;
        case SetAttackChance: w16(mind + ATTACK_CHANCE, a); break;
        case SetWalk: w32(mind + WALK, a); break;
        case SetRun: w32(mind + RUN, a); break;
        case SetAttack: w32(mind + ATTACK, a); break;
        case SetHidden: w32(mind + HIDDEN, a); break;
        case SetWays: change_ways(mind, 0, a); break;
        case ClearWays: change_ways(mind, a, 0); break;
        case SetReach: w16(mind + REACH, a); break;
        case SetReachAngle: w16(mind + REACH_ANGLE, a); break;
        case SetAttackKind: w16(mind + ATTACK_KIND, a); break;
        case SetAimHeight: w32(mind + AIM_HEIGHT, a); break;
        case SetAction: w8(r32(e + BODY) + ACTION, a); break;
        case SetStep: w8(r32(e + BODY) + STEP, a); break;
        case SetMode: w8(mind + MODE, a); break;
        case Skip: break;
        case Mark1: w32(mind + MARK1, r32(pc)); add_to(pc, 4); continue;       // a loop: jumping back to it sets the mark again
        case Mark2: w32(mind + MARK2, r32(pc)); add_to(pc, 4); continue;
        case ToMark1: w32(pc, r32(mind + MARK1)); continue;
        case ToMark2: w32(pc, r32(mind + MARK2)); continue;
        case Jump: go_to(1); continue;
        case JumpByChance: if (chance(100) < word(r32(pc) + 4)) go_to(2); else add_to(pc, 12); continue;
        case JumpByTwo: { const s32 p = chance(word(r32(pc) + 4)), q = chance(word(r32(pc) + 8)); go_to(p < q ? 4 : 3); continue; }        // each throws up to its own number; the highest wins
        case JumpByThree: {
            const s32 p = chance(word(r32(pc) + 4)), q = chance(word(r32(pc) + 8)), r = chance(word(r32(pc) + 12));
            go_to(p >= q && p >= r ? 4 : q >= p && q >= r ? 5 : 6); continue;
        }
        case JumpByFour: {
            const s32 p = chance(word(r32(pc) + 4)), q = chance(word(r32(pc) + 8)), r = chance(word(r32(pc) + 12)), s = chance(word(r32(pc) + 16));
            go_to(p >= q && p > r && p > s ? 5 : q >= p && q > r && q > s ? 6 : r >= p && r > q && r > s ? 7 : 8); continue;
        }
        case JumpEven2: go_to(chance(100) < 51 ? 2 : 1); continue;
        case JumpEven3: { const s32 p = chance(100); go_to(p < 33 ? 1 : p < 66 ? 2 : 3); continue; }
        case JumpEven4: { const s32 p = chance(100); go_to(p < 25 ? 1 : p < 50 ? 2 : p < 75 ? 3 : 4); continue; }
        case SetState: {
            const s32 now = half(mind + STATE);
            if (now < s32(GoHome) || now > s32(StateSlow) || now == s32(AnySide)) {            // going home or along a path goes on
                w16(mind + STATE, a);
                if (half(mind + STATE) == s32(AnySide)) do w16(mind + STATE, u32(s32(math::gameplay_random()) % 4) + AimLeft); while (half(mind + STATE) == s32(AnySide));
                const bool aim_later = value(2) == 1; set_target(e, half(mind + STATE), 0); w8(mind + AIM_AGAIN, aim_later ? 10 : 0);
            }
            add_to(pc, 12);
            if (u32(r16(mind + STATE)) - Chase >= 13) return;       // the original hangs on an unknown state, style or command
            continue;
        }
        case SetStyle: w16(mind + STYLE, a); add_to(pc, 8); if (u32(r16(mind + STYLE)) - StyleFirst >= 13) return; continue;
        case WaitNear: { w16(mind + WAIT_DISTANCE, a); const u32 steps = value(2); add_to(pc, 12); w16(mind + WAIT_STEPS, steps); return; }        // until so near, or so many steps
        case WaitReach: w16(mind + WAIT_DISTANCE, r16(mind + REACH)); add_to(pc, 8); w16(mind + WAIT_STEPS, a); return;
        case Wait: add_to(pc, 8); w16(mind + WAIT_STEPS, a); return;
        default: return;
        }
        add_to(pc, 8);
    }
}
void set_script(u32 mind, u32 script) { w16(mind + WAIT_STEPS, 0); w16(mind + WAIT_DISTANCE, 0); w32(mind + COMMANDS, script); }

// The script, then the aim, which is renewed every ten steps
void think(u32 e, u32 mind) {
    if (r32(e) & Thinks) run_script(e);
    add_byte(mind + AIM_AGAIN, -1); set_target(e, half(mind + STATE), byte(mind + AIM_AGAIN));
    if (byte(mind + AIM_AGAIN) < 1) w8(mind + AIM_AGAIN, 10);
}

// ---- The trail: the last five places it stood, to get back when it is stuck
void clear_trail(u32 mind) { for (u32 i = 0; i < 60; i += 4) w32(mind + TRAIL + i, 0); w8(mind + TRAIL_COUNT, 0); w8(mind + TRAIL_AT, 0); }
void record_trail(Vector place, u32 mind) {
    const u32 steps = r8(mind + TRAIL_STEPS); add_byte(mind + TRAIL_STEPS, 1);
    if (steps < 31 && r8(mind + TRAIL_COUNT)) return;
    w8(mind + TRAIL_STEPS, 0); if (distance_flat(place, mind + TRAIL) < 300) return;
    for (u32 i = 4; i; --i) store_vector(mind + TRAIL + i * 12, load_vector(mind + TRAIL + i * 12 - 12));
    store_vector(mind + TRAIL, place); const u32 count = r8(mind + TRAIL_COUNT); w8(mind + TRAIL_COUNT, count > 4 ? 4 : count + 1);
}
bool left_stuck_place(u32 mind) {
    if (!r32(mind) || distance(mind + STUCK_PLACE, r32(r32(mind) + BODY)) <= 100) return false;       // the one it is after has moved since
    w16(mind + STATE, Chase); w16(mind + STUCK, 0); return true;
}
void retrace_trail(u32 body, u32 mind) {
    if (left_stuck_place(mind)) return;
    if (distance_flat(body, mind + TRAIL + r8(mind + TRAIL_AT) * 12u) >= 200) { const s32 steps = half(mind + STUCK); add_half(mind + STUCK, 1); if (steps <= 45) return; }
    const s32 now = r8(mind + TRAIL_AT); add_byte(mind + TRAIL_AT, 1);
    if (r8(mind + TRAIL_COUNT) - 1 <= now) { clear_trail(mind); w16(mind + STATE, Chase); }
    w16(mind + STUCK, 0);
}
bool is_stuck(u32 body, u32 state, u32 mind) {          // does not go where it pushes, or not as fast
    if (way(mind, StandsStill)) return false;
    const s32 wanted = direction(word(body + SPEED), word(body + SPEED + 4)), gone = direction(difference(word(body), word(mind + LAST_PLACE)), difference(word(body + 4), word(mind + LAST_PLACE + 4)));
    if (magnitude(turn_between(gone, wanted)) > 50) return true;
    const s32 x = s16(word(body + SPEED) >> 10), y = s16(word(body + SPEED + 4) >> 10);
    return left(s32(plus(u32(x * x), u32(y * y))), 1) < word(body + EXPECTED) && word(mind + POWER) > 0 && r32(state + NOW) != r32(mind + ATTACK);
}

void chase(u32 e, u32 body, u32 state, u32 mind) {
    const s32 now = half(mind + STATE);
    if (now == s32(Retrace) && r8(mind + TRAIL_COUNT)) {
        retrace_trail(body, mind); w32(state + WANTED, r32(mind + RUN));
        if (r32(state + NOW) != r32(mind + ATTACK)) think(e, mind);
        return;
    }
    if (now != s32(GoHome) && now != s32(Retrace)) record_trail(load_vector(!r32(e + ROUTE) || r8(mind + TRAIL_COUNT) ? body : mind + HOME), mind);
    if (!is_stuck(body, state, mind)) {
        w16(mind + STUCK, 0); const u32 shown = r32(state + NOW);
        if (shown - 0x400000b > 1 && shown != 0x4000038 && shown != 0x4000011)
            w32(state + WANTED, !way(mind, Near) && half(mind + STATE) != s32(StateSlow) && word(mind + POWER) > 0 ? r32(mind + RUN) : r32(mind + WALK));
    } else if (script_is(r32(state + NOW), LandsOnRun) || script_is(r32(state + NOW), Walks)) {
        if (half(mind + STUCK) < 6) add_half(mind + STUCK, 1);
        else {
            if (half(mind + STATE) == s32(Retrace)) w16(mind + STUCK, 0);
            if (!r8(mind + TRAIL_COUNT)) w16(mind + STATE, GoHome);
            else { w16(mind + STATE, Retrace); if (r32(mind)) store_vector(mind + STUCK_PLACE, load_vector(r32(r32(mind) + BODY))); }
        }
    }
    store_vector(mind + LAST_PLACE, load_vector(body));
    if (r32(state + NOW) != r32(mind + ATTACK)) think(e, mind);
    add_byte(mind + LOOK_AGAIN, -1); if (byte(mind + LOOK_AGAIN) < 1) { const u32 player = r32(Player); w8(mind + LOOK_AGAIN, 10); w32(mind, player); }
}

// ---- Along a path
bool path_player_near(u32 e, u32 body, u32 mind) {
    const u32 target = r32(r32(mind) + BODY);
    if (player_is_dying() || !target || half(mind + STATE) == s32(IgnorePlayer)) return false;
    if (distance(mind + HOME, target) < word(mind + SIGHT)) { w16(mind + STATE, Chase); change_ways(mind, Waiting, 0); return true; }
    if (half(mind + STATE) != s32(OnPath) && half(mind + STATE) != s32(BackToPath)) { w16(mind + STATE, BackToPath); guest(rejoin_path, e, body, mind); }
    return false;
}
void path_look(u32 e, u32 body, u32 mind) {             // a guard: has to see the player
    const u32 trigger = r32(e + TRIGGER); if (!staggered(trigger, 5) || !trigger) return;
    const u32 target = r32(r32(mind) + BODY); if (!target) return;
    if (distance(mind + HOME, target) >= 4000) {
        change_ways(mind, FollowsPlayer, 0);
        if (half(mind + STATE) != s32(OnPath)) { w16(mind + STATE, BackToPath); guest(rejoin_path, e, body, mind); }
        return;
    }
    Block room(0x30); const u32 mine = room + 0x10, theirs = room, hit = room + 0x20; Vector a = load_vector(body), b = load_vector(target);
    a.z = s32(plus(u32(a.z), u32(half(body + CENTRE) * 1024))); b.z = s32(plus(u32(b.z), u32(half(target + CENTRE) * 1024))); store_vector(mine, a); store_vector(theirs, b);
    if (magnitude(turn_needed(body, load_vector(target))) > 512 || !in_sight(theirs, mine, hit)) return;
    w16(mind + STATE, Chase); w8(mind + MODE, 11); change_ways(mind, Waiting, FollowsPlayer);
}
s32 range_of(u32 point) { return s16(magnitude(half(point + POINT_RANGE))) / 2; }
void stay_here(u32 body, u32 mind) { store_vector(mind + HOME, load_vector(body)); }
void aim_at_point(u32 mind, u32 point) {
    Vector v = load_vector(point + POINT_PLACE); v = {left(v.x, 10), left(v.y, 10), left(v.z, 10)}; store_vector(mind + AIM_NEXT, v); store_vector(mind + AIM, v);
}

s32 path_follow_player(u32 e, u32 body, u32 state, u32 mind, u32 route) {       // to the point of the path nearest to the player
    const u32 path = guest(level_get_path, r32(route + PATH_NUMBER)), target = r32(r32(mind) + BODY); if (!path || !target) return -1;
    change_ways(mind, Waiting, 0);
    if (r32(state + NOW) != r32(mind + ATTACK)) think(e, mind);
    const s32 nearest = s32(guest(path_nearest_node, path, target)), now = word(route + POINT); s32 next = nearest;
    if (nearest == now) { change_ways(mind, 0, Waiting); w32(body + SPEED, 0); w32(body + SPEED + 4, 0); w16(mind + STATE, Chase); return 1; }
    if (!way(mind, BackAndForth)) {                     // a ring: the shorter way round
        const u32 count = r32(path); auto turn = [&](s32 point) { const u32 a = u32(point) * 4095u; return count ? a / count : 0xffffffffu; };
        next = left(s32(turn(nearest) - turn(now)), 20) > 0 ? now + 1 : now - 1;
        if (next >= s32(count)) next = 0;
        if (next < 0) next = s32(count) - 1;
    } else {
        if (now < next) next = now + 1;
        if (next < now) next = now - 1;
    }
    const u32 point = path + u32(next) * POINT_BYTES; aim_at_point(mind, point);
    const s32 to_point = distance(body, mind + AIM_NEXT), to_player = distance(body, target);
    if (player_is_dying() && to_player < to_point) { w16(mind + STATE, Chase); change_ways(mind, 0, Waiting); }
    if (to_point < 120) { w16(mind + STATE, OnPath); stay_here(body, mind); w32(route + POINT_BEFORE, r32(route + POINT)); w32(route + POINT, u32(next)); w32(mind + SIGHT, u32(range_of(point))); }
    if (half(mind + STATE) == s32(OnPath)) stay_here(body, mind);
    return 1;
}

bool patrol(u32 e, u32 body, u32 state, u32 mind, u32 route) {
    const u32 path = guest(level_get_path, r32(route + PATH_NUMBER)); if (!path || half(mind + STATE) == s32(Retrace)) return false;
    if ((r16(mind + WAYS) & (Watches | FollowsPlayer)) == Watches) path_look(e, body, mind);           // finding the player shows in the next step
    else if (path_player_near(e, body, mind)) return false;
    if (way(mind, FollowsPlayer)) path_follow_player(e, body, state, mind, route);
    else {
        aim_at_point(mind, path + r32(route + POINT) * POINT_BYTES);
        if (distance(body, mind + AIM_NEXT) < 120) {
            w16(mind + STATE, OnPath); w32(mind + SIGHT, u32(range_of(path + r32(route + POINT) * POINT_BYTES))); w32(route + POINT_BEFORE, r32(route + POINT));
            if (!way(mind, BackAndForth)) {
                stay_here(body, mind); add_to(route + POINT, 1);
                if (word(route + POINT) >= word(path)) {
                    const u32 last = path + r32(route + POINT_BEFORE) * POINT_BYTES;
                    if (r16(last + POINT_KIND) == 12) { w32(mind + SIGHT, r16(last + POINT_VALUE)); w16(mind + STATE, Chase); }        // the end: leaves the path
                    else w32(route + POINT, 0);
                }
            } else {
                if (!way(mind, GoesBack)) { add_to(route + POINT, 1); if (word(route + POINT) >= word(path)) { w32(route + POINT, r32(path) - 1); change_ways(mind, 0, GoesBack); } }
                else { add_to(route + POINT, -1); if (word(route + POINT) < 0) { w32(route + POINT, 1); change_ways(mind, GoesBack, 0); } }
                stay_here(body, mind); clear_trail(mind); record_trail(load_vector(body), mind);
            }
        }
        if (r32(state + NOW) != r32(mind + ATTACK)) think(e, mind);
    }
    w32(state + WANTED, r32(mind + RUN)); if (half(mind + STATE) == s32(OnPath)) stay_here(body, mind);
    return true;
}

// ---- Attacking
bool can_shoot(u32 state, u32 mind, u32 from, u32 body) {
    const u32 target = player_body();
    if (r32(state + NOW) == r32(mind + ATTACK) || magnitude(turn_needed(body, load_vector(target))) > 200) return false;
    Block to(0x10); Vector v = load_vector(target); v.z = s32(plus(u32(v.z), u32(half(target + CENTRE) * 1024))); store_vector(to, v); return in_sight(from, to, 0);
}
bool kept_from_afar(u32 e, u32 mind) { return !way(mind, AttacksFromAfar) && (r32(e) & FarAway); }
void ranged_attack(u32 e, u32 body, u32 mind, u32 state) {
    if (is_player_hurt()) return;
    if (r8(mind + MODE) == 2) {
        if (kept_from_afar(e, mind) || half(mind + TARGET_DISTANCE) < word(mind + THROW_FROM)) return;
        if (way(mind, LooksFirst)) { Block from(0x10); Vector v = load_vector(body); v.z = s32(plus(u32(v.z), u32(half(body + CENTRE) * 1024))); store_vector(from, v); if (!can_shoot(state, mind, from, body)) return; }
    }
    w32(state + WANTED, r32(mind + ATTACK));
}
void try_attack(u32 e, u32 body, u32 mind, u32 state, u32 from, u32 target) {
    const u32 player_state = r32(r32(Player) + SCRIPT);
    if (half(mind + ATTACK_CHANCE) < chance(1000) || is_player_hurt() || script_is(r32(player_state + NOW), Dies)) return;
    auto reaches = [&] { return half(mind + TARGET_DISTANCE) <= half(mind + REACH); };
    auto faces = [&] { const s32 off = difference(heading_to(load_vector(from), load_vector(target)), half(body + HEADING)) & 0xfff, limit = half(mind + REACH_ANGLE); return off < limit || 4096 - limit < off; };
    bool now = false;
    switch (r16(mind + ATTACK_KIND)) {
    case 1: case 5: now = reaches(); break;
    case 2: now = faces(); break;
    case 3: case 6: now = reaches() && faces(); break;
    case 4: now = true; break;
    }
    if (now) ranged_attack(e, body, mind, state);
    if (r32(state + WANTED) == r32(mind + ATTACK)) { w16(mind + WAIT_DISTANCE, 0); w16(mind + WAIT_STEPS, 0); guest(request_animation, e, 0); }
}
// One script for near, one for throwing from between two distances
void choose_attack_script(u32 e, u32 body, u32 mind, s32 near, s32 far, u32 near_script, u32 throw_script) {
    const s32 away = distance_flat(body, player_body());
    if (kept_from_afar(e, mind) || ((away <= near || away >= far) && (!way(mind, Waiting) || byte(r32(Sections) + u32(half(body + SECTION) * 10)) < 1))) {
        if (r8(mind + MODE) != 2) return;
        w32(mind + COMMANDS, near_script); w16(mind + WAIT_STEPS, 0); w8(mind + MODE, 1);
    } else {
        if (r8(mind + MODE) != 1) return;
        w16(mind + WAIT_STEPS, 0); w32(mind + THROW_FROM, u32(near)); w32(mind + COMMANDS, throw_script); w8(mind + MODE, 2);
    }
}
bool sees_player_between(u32 e, u32 eyes, u32 body, s32 far, s32 near) {
    const u32 state = r32(e + SCRIPT), target = player_body(); const s32 away = distance(target, body);
    if (away > s16(far) * 128 / 10 || away < s16(near) * 128 / 10 || r32(state + NOW) == 0x400001e || r32(Hiding) || magnitude(turn_needed(body, load_vector(target))) > 200) return false;
    add_to(target + 8, half(target + CENTRE) * 1024); const bool sees = in_sight(eyes, target, 0); add_to(target + 8, half(target + CENTRE) * -1024); return sees;
}
void lob_at_player(u32 body, s32 speed, s32 scatter, s32 gravity, bool lead) {
    w32(body + GRAVITY, u32(gravity)); const u32 target = player_body(); Vector to = load_vector(target);
    if (distance_flat(body, target) < scatter) scatter = 0;
    if (scatter > 0) { to.x = s32(plus(u32(to.x), u32(chance(scatter) - scatter / 2) << 10)); to.y = s32(plus(u32(to.y), u32(chance(scatter) - scatter / 2) << 10)); }
    if (lead) { to.y = s32(plus(u32(to.y), u32(times(word(target + SPEED + 4), 15)))); to.x = s32(plus(u32(to.x), u32(times(word(target + SPEED), 15)))); }
    to.z = s32(plus(u32(to.z), u32(half_width(target) + half(target + CENTRE)) << 10));
    const Vector way_ = math::normalise({difference(to.x, word(body)), difference(to.y, word(body + 4)), 0}); const s32 steps = quotient(distance_flat(to, body), speed) / 2 + 1;
    w32(body + SPEED, u32(times(way_.x, speed))); w32(body + SPEED + 4, u32(times(way_.y, speed)));
    w32(body + SPEED + 8, plus(u32(times(gravity, steps)), u32(quotient(difference(to.z, word(body + 8)), left(steps, 1)))));
}

void keep_to_water(u32 e, u32 body, u32 mind, u32 state) {
    const s32 size = half_width(body) * 1024, z = word(body + 8);
    if (r32(e + FLAGS2) & StaysBelowSurface) { const s32 top = difference(word(body + SURFACE), size / 2); if (z > top) w32(body + 8, u32(top)); return; }
    if (r32(e) & MovesFreely) { const s32 least = s32(plus(r32(body + SURFACE), u32(size))); if (z < least) w32(body + 8, u32(least)); return; }
    if (r8(body + WATER) == 2) { w32(state + WANTED, r32(mind + DEATH)); start(e, 1, 1); }     // walkers drown
}

// ---- Every step of every monster
void slow_down(u32 body) { for (u32 i = 0; i < 8; i += 4) w32(body + SPEED + i, u32(times(word(body + SPEED + i), 0x399) >> 10)); }     // to nine tenths
void turn_on_spot(u32 e, u32 state, u32 mind, s32 error) { queue(e, state, r32(mind + (magnitude(error) < 101 ? WALK : RUN))); }

void update(u32 e) {
    if (!(r32(e) & Thinks)) return;
    const u32 state = r32(e + SCRIPT), mind = r32(e + MIND), body = r32(e + BODY), route = r32(e + ROUTE);
    if ((r32(GameFlags) & 0x20) || r32(Restarting)) {
        w32(body + SPEED, 0); w32(body + SPEED + 4, 0);
        if (!script_is(r32(state + NOW), Stands) && !script_is(r32(state + NOW), Dies)) queue(e, state, 0x4000002);
        return;
    }
    const s32 from_home = distance_flat(body, mind + HOME);
    if (magnitude(difference(word(body + 8), word(mind + HOME + 8))) > 0x1f4000 && !(r32(e) & MovesFreely)) { set_bits(e, Finished); return; }       // fell out of the world
    if (!r32(mind + COMMANDS)) return;
    const u32 target = r32(mind) ? r32(r32(mind) + BODY) : 0;
    w16(body + FALL, r16(r32(Falling) + (!r8(body + GROUND) && !(r32(e) & MovesFreely) ? 2 : 4)));
    if (!state) return;                                 // the original hangs
    for (u32 which : {NOW, WANTED}) if (script_is(r32(state + which), Hurts) || script_is(r32(state + which), Dies)) return;
    bool on_path = false; s32 error;
    if (route) {
        on_path = patrol(e, body, state, mind, route);
        if (way(mind, Waiting)) {
            slow_down(body); set_target(e, half(mind + STATE), 0); blend_target(mind); turn_yaw(load_vector(body), load_vector(mind + AIM), body, half(mind + TURN_RATE), error);
            if (r32(state + NOW) != r32(mind + ATTACK) && r32(state + WANTED) != r32(mind + ATTACK)) turn_on_spot(e, state, mind, error);
            if (r8(mind + MODE) != 2) return;
        }
    }
    if (!on_path) { chase(e, body, state, mind); if (!(r32(e) & Thinks)) return; }
    w32(mind + AIM_DISTANCE, u32(distance(body, mind + AIM))); const s32 target_from_home = distance_flat(mind + HOME, target);
    if (!on_path) { if (word(mind + SIGHT) < target_from_home) w16(mind + STATE, GoHome); else change_ways(mind, Near, 0); }
    if ((half(mind + STATE) == s32(GoHome) && from_home < 256) || way(mind, StandsStill)) {
        w16(mind + STATE, Chase); change_ways(mind, 0, Near); const s32 off = turn_needed(body, load_vector(mind + AIM));
        if (r32(state + NOW) != r32(mind + ATTACK)) turn_on_spot(e, state, mind, off);
    }
    blend_target(mind);
    const bool attacks = r32(state + NOW) == r32(mind + ATTACK) || r32(state + WANTED) == r32(mind + ATTACK), steers_up = (r32(e) & MovesFreely) && !way(mind, KeepsLevel);
    s32 rate = half(mind + TURN_RATE); if (!attacks && word(mind + AIM_DISTANCE) < 20 && rate < 0x300) rate = 0x300;
    (steers_up ? turn_yaw_pitch : turn_yaw)(load_vector(body), load_vector(attacks ? target : mind + AIM), body, rate, error);
    if (r32(state + NOW) == r32(mind + ATTACK) && !(r32(e) & MovesFreely)) { store_vector(mind + PUSH, {0, 0, 0}); slow_down(body); }
    else movement_style(mind, error);
    if (!way(mind, NotMoving) && r32(state + NOW) == r32(mind + RUN)) {
        bool pushes = true;
        if (word(mind + SIGHT) < from_home && u32(turn_needed(body, load_vector(mind + HOME)) + 0x400) > 0x800) for (u32 i = 0; i < 12; i += 4) w32(body + SPEED + i, u32(word(body + SPEED + i) / 2));       // too far, and turned away from home
        else pushes = r32(state + NOW) != r32(mind + ATTACK);
        if (pushes) (steers_up ? accelerate_3d : accelerate_flat)(body + ROLL, mind + PUSH, body);
    }
    if (way(mind, KeepsLevel) && (r32(e) & MovesFreely)) {
        const s32 z = word(body + 8), aim = word(mind + AIM + 8), off = difference(z, aim); w32(body + 8, off > 0x2800 ? u32(z) - 0x2800 : off < -0x2800 ? u32(z) + 0x2800 : u32(aim));
    }
    if (r16(mind + ATTACK_KIND) && (r32(e) & Thinks)) {
        const Vector a = load_vector(body), b = load_vector(target); const s32 up = (a.z >> 10) + half(body + CENTRE) - ((b.z >> 10) + half(target + CENTRE));
        const s32 x = s16(difference(a.x, b.x) >> 10), y = s16(difference(a.y, b.y) >> 10), z = s16(up), far = s32(plus(plus(u32(x * x), u32(y * y)), u32(z * z)));
        w16(mind + TARGET_DISTANCE, u32(far <= 0 ? 0 : math::square_root(far)));
        if (r16(body + SECTION) == r16(target + SECTION)) try_attack(e, body, mind, state, body, target);
    }
    if (half(body + TURN) < -256) w16(body + TURN, u32(-256));
    if (half(body + TURN) > 256) w16(body + TURN, 256);
    if (!(r32(e + FLAGS2) & IgnoresSurface)) keep_to_water(e, body, mind, state);
}

// ---- Finding others
u32 nearest_ahead(u32 e, u32 list, s32 least, s32 angle) {
    u32 best = 0; s32 nearest = 0x7d000; const u32 body = r32(e + BODY);
    for (u32 o = r32(Lists + list * 4); o; o = r32(o + NEXT + list * 8)) {
        const u32 other = r32(o + BODY); if (magnitude(turn_needed(body, load_vector(other))) >= angle) continue;
        const s32 away = distance(body, other); if (away < nearest && away > least) { nearest = away; best = o; }
    }
    return best;
}
s32 nearest_monster_distance(u32 e) {
    s32 nearest = 0x9c4000; const u32 body = r32(e + BODY);
    for (u32 o = r32(Lists); o; o = r32(o + NEXT)) if (r8(o + SIDE) == 2) { const s32 away = distance(body, r32(o + BODY)); if (away < nearest) nearest = away; }
    return nearest;
}

// ---- Being hurt
void take_damage(u32 e, u32 body, s32 amount) {
    if (r32(e + FLAGS2) & NoDamage) return;
    const u32 mind = r32(e + MIND); add_half(body + HEALTH, difference(0, amount));
    if (half(body + HEALTH) >= 0) { set_bits(e, WasHurt); return; }
    const u32 state = r32(e + SCRIPT); w16(body + HEALTH, 0xffff);
    if (!state || r8(GameMode) == 4 || r32(state + NOW) == r32(mind + DEATH)) return;
    set_bits(e, WasHurt); queue(e, state, r32(mind + DEATH));
}
void touch_hazard(u32 floor, u32 e, u32 body, u32 state) {
    const u32 mind = r32(e + MIND); if (!r8(body + GROUND)) return;
    switch (floor) {
    case 1: case 3: case 4:                             // burns
        add_half(body + HEALTH, -10); guest(particle_at_body, 0x1b, body, 0);
        if (half(body + HEALTH) >= 0) return;
        w16(body + HEALTH, 0xffff); if (!state) return;
        [[fallthrough]];
    case 2: case 7: w32(state + WANTED, r32(mind + DEATH)); break;
    case 8:                                             // a pit: smaller and smaller, then gone
        w16(e + LISTED, r16(e + LISTED) & 0xfff7); relink(e); clear_bits(e, Thinks); if (state) w32(state + WANTED, 0x4000002);
        { const u32 size = u32(half(body + SCALE) - 0x20); for (u32 i : {0u, 4u, 2u}) w16(body + SCALE + i, size); }
        if (half(body + SCALE) < 0x21) set_bits(e, Finished);
    }
}

// ---- The kinds of monsters. Each handler gets the entity, its body and its mind, every step.
void path_creature(u32 e, u32 body) {                   // walks its path and waits where the path says so
    const u32 trigger = r32(e + TRIGGER), state = r32(e + SCRIPT), route = r32(e + ROUTE), waits = r32(e + SCRATCH);
    enum : u32 { Rests = 0x4000003, Ends = 0x4000005, Goes = 0x4000007 }; auto show = [&](u32 animation) { w32(state + WANTED, animation); };
    switch (half(trigger + TRIGGER_KIND)) {
    case 3: show(Rests); if (r32(trigger + TRIGGER_ON) & 1) { w16(trigger + TRIGGER_KIND, 0); show(Goes); } return;
    case 1: show(Rests); w16(body + DAMAGE, 2); set_bits(e, Off); return;
    case 2: show(Ends); w16(body + DAMAGE, 2); set_bits(e, Off); return;
    }
    if (r32(e) & JustMade) { w32(route + PATH_SPEED, 0x5000); w32(route + PATH_SPEED + 4, 150); w32(route + PATH_SPEED + 12, 0xc800); set_bits(route + PATH_SPEED + 8, 1); show(Goes); w32(waits, 20); }
    if (word(waits) > 0) { store_vector(body, load_vector(route)); show(Rests); add_to(waits, -1); if (word(waits) > 0) return; w32(route + PATH_SPEED, 0); show(Goes); }
    if (word(route + PATH_SPEED) < 0x5000) add_to(route + PATH_SPEED, 0x400);
    if (word(waits + 4) < 1) guest(path_follow_update, route, e);
    else { show(Rests); add_to(waits + 4, -1); if (word(waits + 4) < 1) { show(Goes); w32(route + PATH_SPEED, 0); } store_vector(body + SPEED, {0, 0, 0}); }
    store_vector(body, load_vector(route)); for (u32 i = 0; i < 6; i += 2) w16(body + ROLL + i, r16(route + 0x30 + i));
    if (r16(route + PATH_PAUSE) == 2) { w16(route + PATH_PAUSE, 0); w32(waits + 4, u32(half(route + PATH_PAUSE_STEPS))); show(Rests); guest(request_animation, e, 1); }
}

void monsters_1_2_9_13(u32 e, u32 body, u32 mind) {
    w16(body + DAMAGE, 3); const u32 trigger = r32(e + TRIGGER);
    if (r32(e) & JustMade) {
        w32(mind + DEATH, 0x4000016); w16(body + VARIANT, 0); if (!trigger) return;
        switch (r8(e + KIND) == 3 ? 1 : half(trigger + TRIGGER_KIND)) {
        case 1: change_ways(mind, 0, 0x80); w16(body + VARIANT, 0x10); w32(mind + DEATH, 0x4000017); break;
        case 2: w16(body + VARIANT, 0x11); w32(mind + DEATH, 0x4000052); break;
        }
    }
    w32(mind + POWER, s32(staggered(trigger, 50)) < 10 ? 0 : 0x3c00);        // stops now and then
}

bool shot_ends(u32 body, u32 spins) {                   // its time is over, or it hit something
    add_half(body + spins, -230); const s32 steps = half(body + HEALTH); add_half(body + HEALTH, -1); return steps < 1 || half(body + DAMAGE) < 0;
}
void thrown_bomb(u32 e, u32 body) {
    if (r32(e) & JustMade) { w16(body + DAMAGE, 4); lob_at_player(body, 160, 300, 0x1400, false); }
    if (!shot_ends(body, PITCH)) return;
    if (const u32 hit = r32(body + TOUCHES); hit && (r32(hit + CLASS) & 0xffff0000) == 0x76040000 && !is_player_hurt()) {
        guest(rumble, 0, 2, 200, body); call(damage_player, 8, r32(Player), 0, 1, 0); w8(BombPause, 60);
    }
    effect(body, 0x1000048, 0x4008097, u32(half(body + SECTION))); set_bits(e, Finished);
}
void lobbed_shot(u32 e, u32 body, u32 model) {
    const u32 scratch = r32(e + SCRATCH);
    if (r32(e) & JustMade) { w16(body + DAMAGE, 4); lob_at_player(body, 60, 300, 0xc00, false); w32(scratch, 3); }
    if (shot_ends(body, PITCH)) { effect(body, model, 0x40080c6, u32(half(body + SECTION))); set_bits(e, Finished); }
}

void thrower(u32 e, u32 body, u32 mind, s32 far, u32 near_script, u32 throw_script) { if (!staggered(r32(e + TRIGGER), 10)) choose_attack_script(e, body, mind, 800, far, near_script, throw_script); }
void thrower_that_looks(u32 e, u32 body, u32 mind, s32 far, u32 near_script, u32 throw_script) {
    w16(body + DAMAGE, 5); if (r32(e) & JustMade) { w8(mind + MODE, 1); change_ways(mind, 0, LooksFirst); }
    thrower(e, body, mind, far, near_script, throw_script);
}
void monster_39(u32 e, u32 body, u32 mind) {
    w16(body + DAMAGE, 7); if (r32(e) & JustMade) { w8(mind + MODE, 1); if (r8(GameMode) != 5) change_ways(mind, 0, LooksFirst); }
    thrower(e, body, mind, 3000, ThrowerNear, ThrowerThrows);
    if (r8(GameMode) != 5 || half(body + HEALTH) >= 1 || chance(5)) return;
    for (u32 o = r32(Lists + 4 * 4); o; o = r32(o + NEXT + 4 * 8)) if ((r32(o + CLASS) & 0xffff0000) == 0x84040000) return;        // one is enough
    call(spawn_entity, r32(body), r32(body + 4), r32(body + 8), 4, 0x84);
}

void sea_biter(u32 e, u32 body) {
    const u32 state = r32(e + SCRIPT); w16(body + HEALTH, 200);
    if (r32(state + NOW) != 0x4000013) { if (!chance(20)) bubble(body, body, 0x7d000); return; }
    if (const u32 hit = r32(body + HIT_BY); hit == r32(Player)) {
        const u32 air = r32(hit + CONTROL) + 0xa0; add_half(air, 300); if (half(air) >= 1486) w16(air, 1485);
        const u32 player = r32(Player); w32(body + HIT_BY, 0); call(play_sound, r32(Voices + r8(player + KIND) * 24u + 16), player, 255, 0x2000, 0x8000);
    }
    Block room(0x10); const s32 angle = chance(0x800) - 0x400 + half(body + HEADING);
    w32(room, r32(body) - u32(sine(angle) * 16)); w32(room + 4, r32(body + 4) - u32(cosine(angle) * 16)); w32(room + 8, plus(r32(body + 8), u32(chance(0x2800) + 0x5000)));
    for (int i = 0; i < 2; ++i) bubble(body, room, 0x7d000);
}

void guard_caught_player(u32 e) {                       // speaks, the picture fades, the level starts again
    const u32 body = r32(e + BODY), state = r32(e + SCRIPT), player = player_body();
    if (half(CaughtSteps) == 255) {
        const u32 hit = r32(player + HIT_BY); if (!hit) return;
        w32(player + HIT_BY, 0); if ((r32(hit + CLASS) & 0xffff0000) != 0x30020000) return;
        w8(ScreenState, 3); set_bits(GameFlags, 0x20); w16(CaughtSteps, 254); set_bits(e, Off); w8(body + ACTION, 0x35);
        if (r16(StreamBusy) & 1) return;
        const s32 line = byte(CaughtLine); add_byte(CaughtLine, 1); if (byte(CaughtLine) >= 3) w8(CaughtLine, 0);
        guest(stream_command, 0x41, line == 1 ? 0x3c : line == 2 ? 0x3d : 0x3b, guest(speech_volume, body, player), 0x20); return;
    }
    if (script_is(r32(state + NOW), Dies)) { w32(state + WANTED, 0x4000002); start(e, 1, 0); }
    const s32 fade = half(CaughtSteps); w32(player + HIT_BY, 0);
    if (fade > 0) { w16(CaughtSteps, u32(fade < 16 ? 0 : fade - 16)); guest(view_fade, Tint, ~u32(r8(CaughtSteps)) & 0xff); w8(body + ACTION, 0x35); return; }
    guest(view_fade, Tint, 0xff); if (r16(StreamBusy) & 1) return;
    clear_bits(GameFlags, 0x3f); const u32 control = r32(e + CONTROL); add_half(CaughtSteps, -1); w8(control + 0xa2, 0);
    set_bits(e, Drawn); clear_bits(e + FLAGS2, CannotBeHurt); w32(e, (r32(e) & ~u32(Off)) | 0x2000000);
    if (half(CaughtSteps) == -1) {
        const u32 health = r16(HealthSeen); w32(state + WANTED, 0x4000002); start(e, 1, 0); guest(restart_at_checkpoint, 0);
        u32 o = r32(Lists + 5 * 4); w32(CaughtSwitch, 0); for (; o; o = r32(o + NEXT + 5 * 8)) guest(entity_despawn, o, r32(o + TRIGGER), r32(o + BODY));
        w16(HealthSeen, health); w16(Health, health); w32(player + HIT_BY, 0);
    }
    if (half(CaughtSteps) != -5) return;
    w16(CaughtSteps, 255); const s32 which = byte(CaughtAnswer); const u32 hero = r8(r32(Player) + KIND); add_byte(CaughtAnswer, 1);
    const u32 answer = r32(CaughtAnswers + (hero * 3 + u32(which)) * 4); if (byte(CaughtAnswer) >= 3) w8(CaughtAnswer, 0);
    if (answer != 0xffffffff) guest(stream_command, 0x81, answer, 255, 0x20);
}

void burrower(u32 e, u32 body, u32 mind) {
    const u32 state = r32(e + SCRIPT), trigger = r32(e + TRIGGER); w16(body + DAMAGE, 4);
    if (r32(e) & JustMade) {
        w16(body + STEPS_LEFT, 100); change_ways(mind, 0, KeepsLevel); if (!trigger) return;
        if (half(trigger + TRIGGER_KIND) == 1) {
            w32(state + WANTED, 0x4000004); start(e, 1, 0); clear_bits(e, Thinks);
            Block place(0x10); if (marker(e, 0x6000016, place)) w32(body + 8, r32(body + 8) * 2 - r32(place + 8));
        }
    }
    if (r8(GameMode) == 9) w16(body + SHADOW, word(body + FLOOR) <= 0x7d000 ? 0 : 0x400);
    if (r8(body + STEP) == BitesNow) {                  // coming down
        w32(e, (r32(e) | Falls) & 0xfffb6fff); w16(body + CENTRE, u32(half_width(body))); add_half(body + STEPS_LEFT, -1);
        if (const u32 end = half(body + STEPS_LEFT) < 1 ? 0x4000052 : r8(body + GROUND) ? 0x4000017 : 0) { w32(state + WANTED, end); w32(mind + DEATH, end); start(e, 1, 0); w8(body + STEP, 0); return; }
    }
    if (r32(state + NOW) == 0x4000004) { if (r32(trigger + TRIGGER_ON) & 1) { w32(state + WANTED, 0x4000005); start(e, 1, 1); } }
    else if (r32(state + NOW) != 0x4000005) set_bits(e, Thinks);
}
void monster_5(u32 e, u32 body, u32 mind) {
    w16(body + DAMAGE, 4); if (r32(e) & JustMade) { w8(mind + WEAVE_SPEED, 50); w16(mind + WEAVE_WIDTH, 204); }
    if (r8(body + WATER) != 2 || s32(staggered(r32(e + TRIGGER), 50)) >= 10) return;
    Block mouth(0x10); if (marker(e, 0x7000006, mouth)) bubble(body, mouth, 0x32000);
}
void monster_21(u32 body, u32 mind) {
    const u32 player = r32(Player); w16(body + DAMAGE, 5);
    if (script_is(r32(r32(player + SCRIPT) + NOW), Dodges) && r8(mind + MODE) != 3) { w32(mind + COMMANDS, Dances); w8(mind + MODE, 3); }
}

void set_size(u32 body, u32 width, u32 centre) { w32(body + SIZE, (r32(body + SIZE) & 0xffff0003) | width << 2); w16(body + CENTRE, centre); }
void ambusher(u32 e, u32 body, u32 mind) {
    const u32 state = r32(e + SCRIPT); w16(body + DAMAGE, 8); enum : u8 { Hidden = 5, Appears = 6, Out = 7 };
    if (r32(e) & JustMade) {
        w8(mind + MODE, Hidden); set_size(body, 350, 175); set_bits(body + SIZE, 2);
        w32(mind + HIDDEN, 0x400005a); change_ways(mind, 0, Still); w16(body + HEALTH, 1000);
    }
    switch (r8(mind + MODE)) {
    case Hidden:
        set_bits(e + FLAGS2, 0x1000000 | CannotBeHurt); clear_bits(e, Thinks);
        if (half(body + HEALTH) > 1000) add_half(body + HEALTH, -1);           // hides so long after it was hit
        else if (distance_flat(body, player_body()) < 2000) { w32(state + WANTED, 0x4000059); w8(mind + MODE, Appears); start(e, 1, 1); }
        return;
    case Appears: clear_bits(e + FLAGS2, 0x1000000); if (r32(state + NOW) == 0x4000003) w8(mind + MODE, Out); return;
    case Out:
        clear_bits(e + FLAGS2, 0x1000000 | CannotBeHurt); set_bits(e, Thinks);
        if (distance_flat(body, player_body()) < 2501 && !r32(body + HIT_BY)) return;
        set_bits(e + FLAGS2, CannotBeHurt); clear_bits(e, Thinks); w8(mind + MODE, Hidden); w32(state + WANTED, 0x400005a); start(e, 1, 1);
        if (r32(body + HIT_BY)) { w32(body + HIT_WITH, 0); w32(body + HIT_BY, 0); w16(body + HEALTH, 1150); }
        return;
    default: clear_bits(e + FLAGS2, 0x1000000);
    }
}
void monster_that_blocks(u32 e, u32 body, u32 mind) {   // while it covers itself, two of the attacks do nothing
    w16(body + DAMAGE, 4); if (r32(e) & JustMade) { set_size(body, 180, 100); w16(body + RADIUS, 0x100); set_bits(body + SIZE, 2); }
    const u32 state = r32(e + SCRIPT), cover = r32(mind + HIDDEN), with = r32(body + HIT_WITH);
    if ((r32(state + NOW) == cover || r32(state + WANTED) == cover) && (with == 0x400001a || with == 0x400001e)) set_bits(e + FLAGS2, CannotBeHurt); else clear_bits(e + FLAGS2, CannotBeHurt);
}

// Louis: on the ground, or high up on the wall until the player goes away
enum LouisMode : u8 { OnGround = 0, ClimbsDown = 5, Lands = 6, High = 10 };
void louis_on_ground(u32 e, u32 mind) { w32(e, 0x28240be); w8(mind + MODE, OnGround); w32(mind + WALK, 0x4000003); w32(mind + RUN, 0x4000007); w32(mind + ATTACK, 0x4000018); w32(mind + DEATH, 0x4000016); set_script(mind, LouisGround); }
void louis_high(u32 e, u32 mind) {
    w32(e, 0x28640ba); w8(mind + MODE, High); w32(mind + WALK, 0x4000004); w32(mind + RUN, 0x4000008); w32(mind + ATTACK, 0x4000019); w32(mind + HIDDEN, 0x4000014); w32(mind + DEATH, 0x4000017); set_script(mind, LouisHigh);
}
void louis_update(u32 e, u32 body, u32 mind) {
    const u32 state = r32(e + SCRIPT); Block place(0x10);
    if (r8(mind + MODE) == OnGround && r32(state + WANTED) != r32(mind + HIDDEN) && r32(state + NOW) != r32(mind + HIDDEN)) { chance(2); w32(mind + HIDDEN, 0x4000015); }     // the other choice can't come up
    if (r8(body + STEP) == ActsNow) {
        w8(body + STEP, 0); if (marker(e, 0x6000016, place)) store_vector(body, load_vector(place));
        w32(state + WANTED, 0x4000004); start(e, 1, 0); louis_high(e, mind); return;
    }
    if (r8(mind + MODE) == High) {
        const s32 away = distance_flat(body, player_body()), sight = word(mind + SIGHT);
        if (away > (sight < 1000 ? 1000 : sight)) { w8(mind + MODE, ClimbsDown); clear_bits(e, Thinks); w32(state + WANTED, 0x4000008); start(e, 1, 0); }
    }
    if (r8(mind + MODE) == ClimbsDown) {
        queue(e, state, 0x4000008);
        if (marker(e, 0x6000016, place)) {
            const s32 above = difference(word(place + 8), word(body + FLOOR));
            if (above > 0x1400) add_to(body + 8, -0x1400); else if (above < -0x1400) add_to(body + 8, 0x1400);
            else { w8(mind + MODE, Lands); w32(state + WANTED, 0x4000035); start(e, 1, 0); }
        }
    }
    if (r8(mind + MODE) != Lands) return;
    w32(body + 8, r32(body + FLOOR)); if (r8(body + STEP) != LandedNow) return;
    w8(body + STEP, 0); set_bits(e, Thinks); w32(state + WANTED, 0x4000003); start(e, 1, 0); louis_on_ground(e, mind);
}
void louis(u32 e, u32 body, u32 mind) {
    w16(body + DAMAGE, 5); const u32 trigger = r32(e + TRIGGER); if (!trigger) return;         // the original hangs
    if (r32(e) & JustMade) { change_ways(mind, 0, KeepsLevel); if (half(trigger + TRIGGER_KIND) == 1) louis_high(e, mind); else louis_on_ground(e, mind); }
    if (half(trigger + TRIGGER_KIND) == 2) louis_update(e, body, mind);
}

void aimed_shot(u32 e, u32 body) {
    auto fly = [&] {
        const s32 heading = r16(body + HEADING), pitch = r16(body + PITCH), flat = cosine(pitch) * 4;
        w32(body + SPEED, u32(sine(heading) * -28 * flat >> 14)); w32(body + SPEED + 4, u32(cosine(heading) * -28 * flat >> 14)); return sine(pitch) * 28;
    };
    if (r32(e) & JustMade) {
        const u32 place = r32(r32(e + OWNER) + SCRATCH); w16(body + DAMAGE, 5); Vector to = load_vector(place); s32 error;      // where the player stood when the caster began
        to.z = s32(plus(u32(to.z), u32(half(player_body() + CENTRE) * 1024))); w32(place + 8, u32(to.z));
        turn_yaw_pitch(load_vector(body), to, body, 0x400, error);
        const s32 up = fly(); w16(body + HEALTH, 100); w16(body + OPACITY, 240); w32(body + SPEED + 8, u32(up));
        const u32 trail = guest(particle_at_body, 0x25, body, e); if (!Europe || trail) { const u32 life = r16(body + HEALTH); w32(trail + 0x30, 3); w16(trail + 0x46, life); }
    }
    w32(body + SPEED + 8, u32(fly()));
    if (shot_ends(body, ROLL)) { effect(body, 0x100007f, 0x400804e, 0xffffffff); set_bits(e, Finished); }
}
void caster(u32 e, u32 body, u32 mind) {
    const u32 scratch = r32(e + SCRATCH); w16(body + DAMAGE, 8); if (r32(e) & JustMade) w8(mind + MODE, 1);
    thrower(e, body, mind, 2000, CasterNear, CasterThrows);
    if (r8(body + STEP) != ActsNow) return;
    store_vector(scratch, load_vector(player_body())); w8(body + STEP, 0);
    for (u32 i = 0; i < 2; ++i) { const u32 p = guest(particle_at_body, 0x25, body, e); if (!Europe || p) w32(p + 0x30, i); }
}

void fish_school(u32 e, u32 body) {                     // each fish is a part of one skeleton; they circle around its place
    const u32 trigger = r32(e + TRIGGER); if (!trigger) return;        // the original hangs
    const s32 kind = half(trigger + TRIGGER_KIND); const u32 file = kind == 2 ? 0x100008e : 0x1000083, model = kind == 0 ? 0x2000269 : kind == 2 ? 0x20002b8 : kind == 3 ? 0x20002cf : 0x2000268, last_frame = kind == 0 ? 8 : kind == 2 ? 11 : kind == 3 ? 20 : 29;
    if (r32(e) & JustMade) {
        const u32 found = guest(find_file, file); w32(body + FILE_, found); bool made = false;
        if (found && word(found + 4) < 0) { const u32 count = r8(trigger + TRIGGER_D) ? r8(trigger + TRIGGER_D) : 5; made = call(skeleton_create, body, count, count, 0, model) != 0; }
        if (!made) { set_bits(e, Finished); return; }
        const u32 fish = r32(body + SKELETON); w16(body + HEALTH, r16(trigger + TRIGGER_KIND)); w16(body + DAMAGE, r16(trigger + TRIGGER_A)); w16(body + CENTRE + 4, 0); w16(body + CENTRE + 2, 0);
        const u32 reach = u32(half(body + DAMAGE)) << 5; w16(body + REACH_Y, reach); w16(body + REACH_X, reach);
        if (r16(fish)) {
            u32 one = fish + 8, n = 0;
            do {
                const u32 speed = u32(r8(trigger + TRIGGER_B)) + u32(visual_chance(half(trigger + TRIGGER_C)));
                w16(one + 0x12, 0x400); w8(one + 0x16, speed); w16(one + 0x10, math::random(math::visual) & 0xfff); w8(one + 0x17, 127); w16(one + 0x18, r16(one + 0x18) & 0xfffb);
                const u32 index = guest(model_index, r32(body + FILE_), model); w32(one + 8, n * 0x15400); w16(one + 0x1a, index); w32(one, 0); w32(one + 4, 0); one += 0x20;
            } while (++n < r16(fish));
            w16(body + HEALTH, 0);
        } else w16(body + HEALTH, 0);
    }
    const u32 fish = r32(body + SKELETON);
    for (u32 n = 0, one = fish + 8; n < r16(fish); ++n, one += 0x20) {
        w16(one + 0x12, 0x400); w8(one + 0x17, 127); add_half(one + 0x10, -byte(one + 0x16));
        w32(one, u32(cosine(r16(one + 0x10)) * 4 * half(body + DAMAGE))); w32(one + 4, u32(sine(r16(one + 0x10)) * 4 * half(body + DAMAGE)));
        const u32 frame = r8(one + 0x1b) + 1u; w8(one + 0x1b, frame > last_frame ? 0 : frame);
    }
}

void guard(u32 e, u32 body, u32 mind) {                 // hero 5 is one of them: they leave him alone
    const u32 seen = r32(e + SCRATCH), state = r32(e + SCRIPT), trigger = r32(e + TRIGGER), player = r32(Player), target = r32(player + BODY); enum : u8 { Friend = 5, Alarmed = 11 };
    if ((r32(e) & JustMade) || r8(target + ACTION) == 0x35) {
        change_ways(mind, 0, Watches); w16(body + HEALTH, 1000); w8(mind + MODE, 0); change_ways(mind, FollowsPlayer | Waiting, 0); set_script(mind, GuardAlert); w32(seen, 0); return;
    }
    w16(body + DAMAGE, 0);
    if (r8(player + KIND) == Friend) {
        change_ways(mind, Watches, 0);
        if (r32(seen)) { set_script(mind, GuardAlert); w32(seen, 0); w8(mind + MODE, 0); change_ways(mind, Watches | FollowsPlayer | Waiting, 0); w16(e + LISTED, r16(e + LISTED) & 0xfbff); relink(e); }
        w16(mind + STATE, IgnorePlayer);
    } else {
        change_ways(mind, 0, Watches);
        if (!r32(seen)) { w16(e + LISTED, r16(e + LISTED) | 0x400); relink(e); w16(mind + STATE, OnPath); change_ways(mind, 0, Watches); set_script(mind, GuardPatrols); w32(seen, 1); }
    }
    if (r32(body + HIT_BY) || r32(state + NOW) == 0x4000013) { const u32 now = r32(Player); w32(body + HIT_BY, 0); if (r8(now + KIND) != Friend) w8(mind + MODE, Alarmed); }
    if (r8(mind + MODE) != Alarmed) { w32(mind + POWER, 0x2000); w16(mind + TURN_RATE, 204); w32(mind + RUN, 0x4000007); w16(mind + SLOWS, 512); return; }
    change_ways(mind, Watches, FollowsPlayer); if (staggered(trigger, 5)) return;
    if (half(mind + TURN_RATE) != 153) {                // just noticed: says something
        u32 volume = guest(speech_volume, body, target), line = 54; const u32 hero = r8(r32(Player) + KIND);
        switch (byte(GuardLine)) {
        case 1: line = 56; break;
        case 2: line = 57; break;
        case 3: line = hero == 2 ? 57 : 58; break;
        case 4: volume = 255; line = hero == 0 ? 387 : 56; break;
        }
        add_byte(GuardLine, 1); if (byte(GuardLine) >= 5) w8(GuardLine, 0);
        guest(stream_command, 0x41, line, volume, 0x20);
    }
    w32(mind + POWER, 0x5000); w16(mind + TURN_RATE, 153); w32(mind + RUN, 0x4000008); w16(mind + SLOWS, 102);
}

// ---- The hooks
u32 h_player_is_dying() { return player_is_dying(); }
u32 h_clear_trail() { clear_trail(arg(0)); return 0; }
u32 h_record_trail() { record_trail({s32(arg(0)), s32(arg(1)), s32(arg(2))}, arg(3)); return 0; }
u32 h_check_leash() { return left_stuck_place(arg(0)); }
u32 h_retrace_trail() { retrace_trail(arg(0), arg(1)); return 0; }
u32 h_check_stuck() { return is_stuck(arg(0), arg(1), arg(2)); }
u32 h_chase() { chase(arg(0), arg(1), arg(2), arg(3)); return 0; }
u32 h_run_script() { run_script(arg(0)); return 0; }
u32 h_update() { update(arg(0)); return 0; }
u32 h_try_attack() { try_attack(arg(0), arg(1), arg(2), arg(3), stacked(4), stacked(5)); return 0; }
u32 h_movement_style() { movement_style(arg(0), s32(arg(2))); return 0; }
u32 h_set_target() { set_target(arg(0), s32(arg(1)), s32(arg(2))); return 0; }
u32 h_blend_target() { blend_target(r32(arg(0) + MIND)); return 0; }
u32 h_accelerate_3d() { accelerate_3d(arg(0), arg(1), arg(2)); return 0; }
u32 h_accelerate_flat() { accelerate_flat(arg(0), arg(1), arg(2)); return 0; }
u32 h_turn_yaw() { s32 error; turn_yaw(load_vector(arg(0)), load_vector(arg(1)), arg(2), s32(arg(3)), error); return u32(error); }
u32 h_turn_yaw_pitch() { s32 error; turn_yaw_pitch(load_vector(arg(0)), load_vector(arg(1)), arg(2), s32(arg(3)), error); return u32(error); }
u32 h_set_script() { set_script(arg(0), arg(1)); return 0; }
u32 h_nearest_ahead() { return nearest_ahead(arg(0), arg(1), s32(arg(2)), s32(arg(3))); }
u32 h_path_player_near() { return path_player_near(arg(0), arg(1), arg(2)); }
u32 h_path_look() { path_look(arg(0), arg(1), arg(2)); return 0; }
u32 h_path_follow_player() { return u32(path_follow_player(arg(0), arg(1), arg(2), arg(3), stacked(4))); }
u32 h_patrol() { return patrol(arg(0), arg(1), arg(2), arg(3), stacked(4)); }
u32 h_lob() { lob_at_player(arg(0), s32(arg(1)), s32(arg(2)), s32(arg(3)), (stacked(5) & 0xff) != 0); return 0; }
u32 h_sees_player() { return sees_player_between(arg(0), arg(1), arg(2), s32(arg(3)), s32(stacked(4))); }
u32 h_can_shoot() { return can_shoot(arg(0), arg(1), arg(2), arg(3)); }
u32 h_choose_attack() { choose_attack_script(arg(0), arg(1), arg(2), s32(arg(3)), s32(stacked(4)), stacked(5), stacked(6)); return 0; }
u32 h_ranged_attack() { ranged_attack(arg(0), arg(1), arg(2), arg(3)); return 0; }
u32 h_keep_to_water() { keep_to_water(arg(0), arg(1), arg(2), arg(3)); return 0; }
u32 h_path_creature() { path_creature(arg(0), arg(1)); return 0; }
u32 h_monsters_1_2_9_13() { monsters_1_2_9_13(arg(0), arg(1), arg(2)); return 0; }
u32 h_thrown_bomb() { thrown_bomb(arg(0), arg(1)); return 0; }
u32 h_monster_39() { monster_39(arg(0), arg(1), arg(2)); return 0; }
u32 h_sea_biter() { sea_biter(arg(0), arg(1)); return 0; }
u32 h_guard_caught_player() { guard_caught_player(arg(0)); return 0; }
u32 h_burrower() { burrower(arg(0), arg(1), arg(2)); return 0; }
u32 h_monster_5() { monster_5(arg(0), arg(1), arg(2)); return 0; }
u32 h_monster_21() { monster_21(arg(1), arg(2)); return 0; }
u32 h_lobbed_shot_a() { lobbed_shot(arg(0), arg(1), 0x1000049); return 0; }
u32 h_lobbed_shot_b() { lobbed_shot(arg(0), arg(1), r8(arg(0) + KIND) == 28 ? 0x1000065 : 0x1000076); return 0; }
u32 h_monster_40() { thrower_that_looks(arg(0), arg(1), arg(2), 2000, Thrower40Near, Thrower40Throws); return 0; }
u32 h_monster_7_12() { thrower_that_looks(arg(0), arg(1), arg(2), 1500, Thrower7Near, Thrower7Throws); return 0; }
u32 h_damage_5() { w16(arg(1) + DAMAGE, 5); return 0; }
u32 h_ambusher() { ambusher(arg(0), arg(1), arg(2)); return 0; }
u32 h_blocks() { monster_that_blocks(arg(0), arg(1), arg(2)); return 0; }
u32 h_louis() { louis(arg(0), arg(1), arg(2)); return 0; }
u32 h_nothing() { return 0; }
u32 h_louis_update() { louis_update(arg(0), arg(1), arg(2)); return 0; }
u32 h_aimed_shot() { aimed_shot(arg(0), arg(1)); return 0; }
u32 h_caster() { caster(arg(0), arg(1), arg(2)); return 0; }
u32 h_fish_school() { fish_school(arg(0), arg(1)); return 0; }
u32 h_guard() { guard(arg(0), arg(1), arg(2)); return 0; }
u32 h_nearest_monster() { return u32(nearest_monster_distance(arg(0))); }
u32 h_take_damage() { take_damage(arg(0), arg(1), s32(arg(2))); return 0; }
u32 h_touch_hazard() { touch_hazard(arg(0), arg(1), arg(2), arg(3)); return 0; }
}
}

void add_enemies() {
    using namespace enemies;
    auto on = [](const char* name, u32 usa, u32 eu, Fn fn) { add("enemies", name, at(usa, eu), fn); };
    on("player_is_dying", 0x800100c4, 0x800100c4, h_player_is_dying);
    on("monster_clear_trail", 0x80010114, 0x80010114, h_clear_trail);
    on("monster_record_trail", 0x80010144, 0x80010144, h_record_trail);
    on("monster_check_leash", 0x80010240, 0x80010240, h_check_leash);
    on("monster_retrace_trail", 0x800102a0, 0x800102a0, h_retrace_trail);
    on("monster_check_stuck", 0x80010368, 0x80010368, h_check_stuck);
    on("monster_chase_update", 0x80010498, 0x80010498, h_chase);
    on("monster_run_script", 0x800107f4, 0x800107f4, h_run_script);
    on("monster_update", 0x80010f98, 0x80010f98, h_update);
    on("monster_try_attack", 0x80011864, 0x80011864, h_try_attack);
    on("monster_movement_style", 0x80011a40, 0x80011a40, h_movement_style);
    on("monster_set_target_for_state", 0x80011c2c, 0x80011c2c, h_set_target);
    on("monster_blend_target", 0x80011f8c, 0x80011f8c, h_blend_target);
    on("monster_accelerate_3d", 0x80012068, 0x80012068, h_accelerate_3d);
    on("monster_accelerate_flat", 0x80012224, 0x80012224, h_accelerate_flat);
    on("turn_yaw_towards", 0x80012308, 0x80012308, h_turn_yaw);
    on("turn_yaw_pitch_towards", 0x80012380, 0x80012380, h_turn_yaw_pitch);
    on("monster_set_script", 0x8001267c, 0x8001267c, h_set_script);
    on("find_nearest_in_list_ahead", 0x8001268c, 0x8001268c, h_nearest_ahead);
    on("monster_path_check_player_near", 0x80012910, 0x80012910, h_path_player_near);
    on("monster_path_check_line_of_sight", 0x800129e0, 0x800129e0, h_path_look);
    on("monster_path_track_player", 0x80012b9c, 0x80012b9c, h_path_follow_player);
    on("monster_path_patrol", 0x80012ecc, 0x80012ecc, h_patrol);
    on("launch_lob_at_player", 0x8001331c, 0x8001331c, h_lob);
    on("can_see_player_in_range", 0x80013510, 0x80013510, h_sees_player);
    on("monster_can_shoot_player", 0x80013698, 0x80013698, h_can_shoot);
    on("monster_choose_attack_script", 0x80013778, 0x80013778, h_choose_attack);
    on("monster_ranged_attack", 0x800138ac, 0x800138ac, h_ranged_attack);
    on("swimmer_limit_at_surface", 0x800139bc, 0x800139bc, h_keep_to_water);
    on("path_creature_with_pauses", 0x80020dfc, 0x80020ee4, h_path_creature);
    on("monster_types_1_2_9_13_setup", 0x800227fc, 0x800228fc, h_monsters_1_2_9_13);
    on("monster_thrown_bomb", 0x800228e4, 0x800229e4, h_thrown_bomb);
    on("monster_39_thrower", 0x80022a40, 0x80022b40, h_monster_39);
    on("monster_0_sea_biter", 0x80022b8c, 0x80022c8c, h_sea_biter);
    on("guard_caught_player_sequence", 0x80022dc8, 0x80022ee0, h_guard_caught_player);
    on("monster_4_burrower", 0x80023124, 0x8002323c, h_burrower);
    on("monster_5_swimmer", 0x8002335c, 0x80023474, h_monster_5);
    on("monster_21_react_to_player_action", 0x80023420, 0x80023540, h_monster_21);
    on("monster_lobbed_shot_a", 0x80023488, 0x800235a8, h_lobbed_shot_a);
    on("monster_40_thrower", 0x80023570, 0x80023690, h_monster_40);
    on("monster_set_state5", 0x80023618, 0x80023738, h_damage_5);
    on("monster_45_ambusher", 0x80023624, 0x80023744, h_ambusher);
    on("monster_state4_setup", 0x8002385c, 0x8002397c, h_blocks);
    on("louis_setup", 0x80023914, 0x80023a34, h_louis);
    on("empty_monster_handler", 0x80023a80, 0x80023ba0, h_nothing);
    on("louis_update", 0x80023a88, 0x80023ba8, h_louis_update);
    on("monster_7_12_thrower", 0x80023de0, 0x80023f00, h_monster_7_12);
    on("monster_lobbed_shot_b", 0x80023e84, 0x80023fa4, h_lobbed_shot_b);
    on("monster_16_aimed_shot", 0x80023fac, 0x800240cc, h_aimed_shot);
    on("monster_16_caster", 0x80024288, 0x800243b0, h_caster);
    on("fish_school_update", 0x800243a4, 0x800244d4, h_fish_school);
    on("guard_patrol_update", 0x800246f0, 0x80024820, h_guard);
    on("nearest_character_distance", 0x8002a690, 0x8002a884, h_nearest_monster);
    on("character_take_damage", 0x80037734, 0x80037974, h_take_damage);
    on("character_touch_hazard", 0x800381f4, 0x80038434, h_touch_hazard);
}
}
