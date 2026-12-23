// The mansion's lessons and shooting range (block 22), and the last level with its two bosses (block 28), translated exactly from the
// console's code. The names and layouts are in lv_boss.h. Code of other parts is called with guest(), in the original's order.
#include "lv_boss.h"
#include "maths.h"

namespace atl {
namespace lv_boss {
namespace {
using math::plus; using math::difference; using math::times; using math::magnitude; using math::Vector; using math::load_vector; using math::store_vector;
#ifdef ATLANTIS_EU
constexpr bool Europe = true;                           // the later version of the game: looks whether there was room for a new object or particle
#else
constexpr bool Europe = false;
#endif
constexpr u32 Player = at(0x80095e84, 0x800961f0), LevelNow = at(0x800956ad, 0x80095a1d), Steps = at(0x80095c08, 0x80095f78), CameraSettings = at(0x80095c2c, 0x80095f9c), Speaking = at(0x80095879, 0x80095be9),
              VoiceBusy = at(0x80095878, 0x80095be8), BackpackOpen = at(0x800958e2, 0x80095c52), HandMeter = at(0x800960b0, 0x8009641c), Boomerang = at(0x8009653a, 0x800968ba), Selectable = at(0x80096540, 0x800968c0),
              Pad = at(0x80096f18, 0x80097298), Held = Pad + 0x10, Pressed = Pad + 0x14, Counters = at(0x80096760, 0x80096ae0), Record = at(0x80098eb8, 0x80099238), GameFlags = at(0x800999a8, 0x80099d28),
              SceneFlags = at(0x80096948, 0x80096cc8), Sines = at(0x8008cb9c, 0x8008cf0c), FrontView = at(0x8008a2f4, 0x8008a664), WeaponModels = at(0x800948b4, 0x80094c24);
// The counters on the screen, each with a second copy that is the number shown
constexpr u32 BossHealth = Counters + 0x0e, Score = Counters + 0x10, Time = Counters + 0x12, BossHealthShown = Counters + 0x24, ScoreShown = Counters + 0x26, TimeShown = Counters + 0x28;
constexpr u32 PlayCounters = at(0x8008a394, 0x8008a704), RangeCounters = at(0x8008a464, 0x8008a7d4);                    // layouts
constexpr u32 BestScore = Record + 0x90, LastScore = Record + 0x92, MoviePieces = Record + 0xa2;

constexpr u32 turn_yaw_towards = 0x80012308, monster_set_script = 0x8001267c, monster_choose_attack = 0x80013778, rejoin_path = 0x80013a74, backpack_add = at(0x80019ffc, 0x8001a07c),
              backpack_init = at(0x8001a1c8, 0x8001a248), backpack_find_slot = at(0x8001a920, 0x8001a9a0), choose_weapon = at(0x8001b34c, 0x8001b40c), build_bolt = at(0x8001f194, 0x8001f268),
              spawn_effect_model = at(0x80025cb4, 0x80025de4), path_follow_update = at(0x80027648, 0x8002776c), play_on_entity = at(0x80028564, 0x80028688), play_at = at(0x8002869c, 0x800287c0),
              is_playing = at(0x80028a9c, 0x80028bc0), stop_all_sounds = at(0x80028b00, 0x80028c24), message_start = at(0x80029800, 0x80029924), trail_add = at(0x8002abf0, 0x8002ade4),
              placement_get_entity = at(0x8002d414, 0x8002d608), entity_fire_links = at(0x8002d814, 0x8002da08), milo_update = at(0x800312e0, 0x800314fc), particle_xyz = at(0x80037088, 0x800372c8),
              particle_spawn = at(0x800370e4, 0x80037324), request_animation = at(0x80039e00, 0x8003a048), set_animation_script = at(0x80039e24, 0x8003a06c), update_animation = at(0x80039fd8, 0x8003a220),
              spawn_in_units = at(0x8003fad8, 0x8003fc98), spawn = at(0x8003fb18, 0x8003fcd8), spawn_owned = at(0x8003fd20, 0x8003fee0), entity_alloc_parts = at(0x80040388, 0x80040548),
              file_load = at(0x80042a74, 0x80042c34), find_file = at(0x80043660, 0x80043820), texture_index = at(0x800444d8, 0x80044698), model_index = at(0x80044558, 0x80044718),
              level_get_path = at(0x8004a2f4, 0x8004a4b4), draw_sprite_2d = at(0x80050300, 0x800504c0), text_print_default = at(0x80051a94, 0x80051c64), camera_set_mode = at(0x80055ad0, 0x80055cc8),
              hud_init_items = at(0x80059578, 0x80059770), hud_show_items = at(0x800596bc, 0x800598b4), hud_hide_items = at(0x80059720, 0x80059918), marker_position = at(0x8005fbc8, 0x8005fe78),
              stream_command = at(0x80066044, 0x8006631c);

// Animations. The numbers mean the same for everyone in the game.
enum Animation : u32 { Freeze = 0x4000002, Stand = 0x4000003, Speak = 0x4000004, Hurt = 0x4000005, Walk = 0x4000007, JumpUp = 0x400000b, Land = 0x4000011, Die = 0x4000013, HitByShot = 0x4000014, Electrified = 0x4000015,
                       LastFall = 0x4000016, Stunned = 0x4000019, InTheAir = 0x4000038, Duck = 0x400003b };

s32 word(u32 a) { return s32(r32(a)); }
s32 half(u32 a) { return s16(r16(a)); }
s32 byte(u32 a) { return s8(r8(a)); }
void set_bits(u32 a, u32 v) { w32(a, r32(a) | v); }
void clear_bits(u32 a, u32 v) { w32(a, r32(a) & ~v); }
bool has(u32 a, u32 bits) { return (r32(a) & bits) != 0; }
s32 add_to(u32 a, s32 v) { const u32 sum = plus(r32(a), u32(v)); w32(a, sum); return s32(sum); }
s32 add_half(u32 a, s32 v) { const s32 sum = s16(u32(r16(a)) + u32(v)); w16(a, u32(sum)); return sum; }
s32 left(s32 a, int n) { return s32(u32(a) << n); }
s32 sine(s32 a) { return half(Sines + (u32(a) & 0xfff) * 4); }
s32 cosine(s32 a) { return half(Sines + 2 + (u32(a) & 0xfff) * 4); }
s32 chance(s32 limit) { return limit ? math::below(math::gameplay_random(), limit) : 0; }             // 0 to limit - 1
s32 distance(u32 a, u32 b) { return math::distance(load_vector(a), load_vector(b)); }
s32 distance_flat(u32 a, u32 b) { return math::distance_flat(load_vector(a), load_vector(b)); }
s32 heading_to(Vector from, Vector to) { return math::look_at(from, to).z; }
u32 player_body() { return r32(r32(Player) + BODY); }
void copy_place(u32 to, u32 from) { store_vector(to, load_vector(from)); }
void copy_angles(u32 to, u32 from) { for (u32 i = 0; i < 6; i += 2) w16(to + i, r16(from + i)); }
void stop(u32 body) { store_vector(body + SPEED, {0, 0, 0}); }
void finish(u32 e) { set_bits(e, Finished); }

struct Room { u32 a, n; explicit Room(u32 bytes) : n(bytes) { a = cpu->gpr[29] -= n; } ~Room() { cpu->gpr[29] += n; } Room(const Room&) = delete; operator u32() const { return a; } };     // on the game's stack
template <class... More> u32 call(u32 fn, u32 a, u32 b, u32 c, u32 d, More... more) {       // more than four arguments: the rest goes on the stack, where guest() will leave it
    const u32 rest[] = {u32(more)...}; Room room(0x40); u32 to = cpu->gpr[29] - 0x20 + 0x10; for (u32 v : rest) { w32(to, v); to += 4; } return guest(fn, a, b, c, d);
}
u32 stacked(int i) { return r32(cpu->gpr[29] + u32(i) * 4); }                                // an argument after the fourth

u32 linked(u32 placement, u32 n) { return guest(placement_get_entity, u32(half(placement + LINKS + n * 2))); }              // the entity of one of the four links
u32 linked_placement(u32 placement, u32 n) { return r32(linked(placement, n) + PLACEMENT); }
Vector place_of(u32 placement) { return {left(word(placement), 10), left(word(placement + 8), 10), left(word(placement + 4), 10)}; }
void signal(u32 placement) { set_bits(placement + STATE, On); }
void say(u32 line) { guest(message_start, line); }
void sound(u32 id, u32 e) { call(play_on_entity, id, e, 255, 0x2000, 0x8000); }
void sound_everywhere(u32 id) { call(play_at, id, 0, 255, 0x2000, 0x8000); }
void now_play(u32 e, u32 animation) { w32(r32(e + SCRIPT) + WANTED, animation); guest(request_animation, e, 1); }
void face(u32 body, u32 other, s32 rate) { guest(turn_yaw_towards, body, other, body, u32(rate)); }
u32 effect(u32 body, u32 model, u32 animation) { return call(spawn_effect_model, r32(body), r32(body + 4), r32(body + 8), model, animation, 0xffffffff, 1); }

// ==== Whitmore's Mansion
constexpr u32 AllowedNow = at(0x800a3cac, 0x800a4104), Targets = at(0x800a3d58, 0x800a41b0), Spots = at(0x800a3d74, 0x800a41cc), Lesson = at(0x800a3ddc, 0x800a4234), NoPause = at(0x800a3dde, 0x800a4236),
              ShownScripts = at(0x800a3de0, 0x800a4238), Lessons = at(0x800a3e34, 0x800a428c), BackpackTimer = at(0x800a44ac, 0x800a4904), BonusPlacement = at(0x800a44b0, 0x800a4908),
              RangeNow = at(0x800958e0, 0x80095c50), WatchSelect = at(0x8009fac0, 0x8009fe40);
// The reminders: which button does it
constexpr u32 JumpLine = 0x900001e, PunchLine = 0x9000020, DuckLine = 0x9000022, LookLine = 0x9000024, BackpackLine = 0x9000042, UseLine = 0x9000050;

u32 command_of(s32 n) { return r32(Lessons + u32(n) * 8); }
u32 number_of(s32 n) { return r32(Lessons + u32(n) * 8 + 4); }
s32 lesson() { return half(Lesson); }
u32 number() { return number_of(lesson()); }
void allow(u32 what) { w16(AllowedNow, what); }
void go_to(u32 scratch, s32 n) { w16(Lesson, u32(n)); w32(scratch + TIMER, number_of(s16(n))); }                             // every lesson starts with its number as its time
void next_lesson(u32 scratch, s32 n = 1) { go_to(scratch, lesson() + n); }
bool timer_ends(u32 scratch) { return add_to(scratch + TIMER, -1) == -1; }
bool through_his_eyes(u32 control) { const s32 mode = byte(control + CAMERA_MODE); return mode == 6 || mode == 1; }
void spawn_whitmore(u32 there) { call(spawn_in_units, r32(there), r32(there + 8), r32(there + 4), 2, 0x1a); }                // the other one, who has nothing to teach

u32 h_teacher_start() {
    const u32 e = arg(0), body = arg(1), script = r32(e + SCRIPT);
    allow(Everything); if (r32(script + NOW) == Freeze) w32(script + WANTED, Stand);
    w16(body + HEADING, 2048); return 0;
}

void keep_buttons(u32 mask) { w32(Held, r32(Held) & mask); w32(Pressed, r32(Pressed) & mask); }
void centre_stick() { w32(Pad, 0); w32(Pad + 4, 0); }
void limit_buttons(u32 player) {                        // a lesson lets only the buttons through that it is about
    const s32 step = half(AllowedNow);
    switch (step) {
        case Everything: return;
        case OnlyLook: w32(Held, 0x20); w32(Pressed, 0x20); centre_stick(); if (through_his_eyes(r32(r32(Player) + CONTROL))) { w32(Held, 0); w32(Pressed, 0); } return;
        case LookAround: if (byte(r32(player + CONTROL) + CAMERA_MODE) != 1) centre_stick(); keep_buttons(0x100027); return;
        case NoWeaponNorTriangle: keep_buttons(0xffff7ff7); return;
        case NoWeapon: keep_buttons(~8u); return;
    }
    centre_stick();
    switch (step) {
        case OnlyStart: keep_buttons(0x100000); break; case JumpToo: keep_buttons(0x100001); break; case OnlyCross: keep_buttons(0x1000); break;
        case PunchToo: keep_buttons(0x100003); break; case DuckToo: keep_buttons(0x100007); break; case OnlyBackpack: keep_buttons(0x300000); break;
    }
}
u32 h_limit_buttons() { limit_buttons(arg(0)); return 0; }
u32 h_mansion_player() { const u32 player = arg(0); limit_buttons(player); if (half(AllowedNow) != Frozen) guest(milo_update, player); return 0; }

// Milo comes in on a path, before the first lesson. The entity that leads him stays when he is too far away.
enum WalkIn : s32 { WaitsAtDoor, WalksIn, Arrived, Done };
void put_on_route(u32 body, u32 route) { copy_place(body, route); copy_angles(body + ROLL, route + ROUTE_ANGLES); }
u32 h_walk_in() {
    const u32 e = arg(0), body = arg(1), route = r32(e + ROUTE), script = r32(r32(Player) + SCRIPT), path = guest(level_get_path, r32(route + PATH)), scratch = r32(e + SCRATCH), placement = r32(e + PLACEMENT), milo = player_body();
    if (half(placement + A) == 2) return 0;
    if (has(e, JustMade)) {
        if (distance(milo, body) > 0x2800) { set_bits(e, JustMade); return 0; }                                               // tries again in the next step
        w32(scratch + TIMER, 60); w32(scratch, WaitsAtDoor); w32(route + ROUTE_SPEED, 0x2800); w32(route + SHARPEST, 150); w32(route + ARRIVES, 0xc800); set_bits(route + ROUTE_FLAGS, 4); w32(script + WANTED, Stand);
    }
    if (word(scratch) == WaitsAtDoor) {
        put_on_route(milo, route);
        if (timer_ends(scratch)) { w32(scratch + TIMER, 30); w32(scratch, WalksIn); w32(script + WANTED, Walk); }
    }
    if (word(scratch) == WalksIn) {
        if (r32(script + NOW) != Walk) w32(script + WANTED, Walk);
        guest(path_follow_update, route, e); put_on_route(body, route); put_on_route(player_body(), route);
        if (r32(route + POINT) == r32(path) - 1) { allow(OnlyStart); w32(scratch, Arrived); w32(script + WANTED, Stand); w32(scratch + TIMER, 300); }
    }
    if (word(scratch) == Arrived) { w32(script + NOW, Freeze); if (add_to(scratch + TIMER, -1) < -1) { w32(scratch, Done); w32(script + WANTED, Stand); } }
    if (word(scratch) == Done) w16(placement + A, 2);
    return 0;
}

// The lessons go on while the backpack is open: called once a step, with the item Milo has just used, and whether two were put together
struct InBackpack {
    s32 at;                                             // kept until the end: the game stores the lesson's number last
    void next() { ++at; w16(BackpackTimer, number_of(at)); }
    bool timer_ends() const { return add_half(BackpackTimer, -1) == -1; }
    void after_a_moment() { const bool done = half(BackpackTimer) > 15; add_half(BackpackTimer, 1); if (done) next(); }
    void await_use(s32 item, bool combined) {
        const s32 wanted = s32(number_of(at));
        if (wanted == s32(EquippedBoomerang)) { if (byte(Boomerang) == 1) after_a_moment(); else w16(BackpackTimer, 1); return; }
        if (wanted == s32(CombinedKey)) {               // the key comes in two halves; the one left over is the only thing to choose next
            if (item == 6) next();
            if ((item == 0x1c || item == 0x1d) && combined) { next(); w8(Selectable, item == 0x1c ? 0x1d : 0x1c); }
        } else if (item == wanted) after_a_moment(); else w16(BackpackTimer, 1);
    }
};
u32 h_lesson_in_backpack() {
    const s32 item = s32(arg(0)); const bool combined = s8(arg(1)) == 1; InBackpack now{lesson()};
    limit_buttons(r32(Player));
    switch (command_of(now.at)) {
        case Say: case Hush: say(number_of(now.at)); now.next(); break;
        case Allow: allow(number_of(now.at)); now.next(); break;
        case AskBackpack: now.next(); break;
        case AfterSpeech: case HushInBackpack: if (!r8(Speaking) && now.timer_ends()) now.next(); break;
        case AwaitUse: now.await_use(item, combined); break;
        case UseReminder: if (now.timer_ends()) { say(UseLine); w16(BackpackTimer, number_of(now.at)); } break;
        case OnlyItem: w8(Selectable, number_of(now.at)); now.next(); break;
        case AwaitBackpack: allow(NoWeaponNorTriangle); now.next(); break;
    }
    w16(Lesson, u32(now.at)); return 0;
}

// Goes on when a button has been pressed often enough; reminds the player of it when the time is up. The count never gets beyond 2, so from 3 on it only reminds.
void await_button(u32 buttons, u32 reminder, u32 scratch, s32 presses) {
    if (has(Pressed, buttons)) {
        if (add_to(scratch + PRESSES, 1) == 3) w32(scratch + PRESSES, 1);
        if (word(scratch + PRESSES) >= presses) { w32(scratch + PRESSES, 0); next_lesson(scratch); return; }
    }
    if (timer_ends(scratch) && word(scratch + PRESSES) < presses) { say(reminder); w32(scratch + TIMER, number()); }
}
u32 h_await_button() { await_button(arg(0), arg(1), arg(2), s8(arg(3))); return 0; }

// The teacher. Each lesson says whether it is over; the ones that set the number themselves say no.
struct Teacher {
    u32 e, body, placement, scratch, script, control, milo, milo_script;
    u32 room() const { return linked_placement(placement, 3); }                                                             // a trigger with links to the things in the room

    void skip() const {                                 // the player has asked to leave the lessons out
        if (half(AllowedNow) != OnlyStart) { allow(OnlyStart); w32(scratch + TIMER, 45); return; }
        const s32 before = word(scratch + TIMER); add_to(scratch + TIMER, -1); if (before >= 3) return;
        allow(Everything); finish(e); guest(backpack_init); guest(backpack_add, 1, 1); guest(backpack_add, 5, 1); w8(Boomerang, 1); guest(choose_weapon); guest(hud_hide_items, 0, 0x10);
        const u32 there = linked(placement, 3); if (!Europe || there) spawn_whitmore(r32(there + PLACEMENT));
        w16(Lesson, 0);
    }
    void begin() const {
        w8(Boomerang, 0); allow(Everything); w16(Lesson, 0); w16(r32(HandMeter) + 0x40, u32(-2048));
        for (u32 i : {TIMER, REMINDED, PRESSES, TALKS}) w32(scratch + i, 0);
    }
    bool pause() const { if (!timer_ends(scratch)) return false; w32(scratch + REMINDED, 0); return true; }
    bool await_item() const {                           // near the thing, and it is in the backpack
        if (number() == 1 && byte(Boomerang) == 1) { w8(Boomerang, 0); w16(r32(HandMeter) + 0x40, u32(-2048)); }            // the boomerang has to be equipped by hand, later
        s32 far = math::distance(load_vector(milo), place_of(linked_placement(room(), 0))); if (Europe && number() == 56) far = 0;
        if (far >= 0xc0 || s8(guest(backpack_find_slot, number())) == -1) return false;
        if (number() != 0x1c) allow(OnlyStart);
        return true;
    }
    void show_thing() const {                           // people and things that appear in the room, or move
        const u32 thing = linked_placement(room(), 1); clear_bits(thing + STATE, On);
        const s32 which = s32(number());
        if (which == 3 || which == 1) { const u32 shown = linked_placement(placement, which == 3 ? 0 : 2); w16(shown + OPTIONS, r16(shown + OPTIONS) & ~Hidden); }
        else if (which > 100) { const u32 other = linked(room(), 1); w32(r32(other + SCRIPT) + WANTED, r32(ShownScripts + u32(which - 100) * 4)); guest(set_animation_script, other, 1, 0, 4); }
        else linked(placement, 1);
        next_lesson(scratch);
    }
    void picture(u32 x, u32 y) const {                  // a portrait beside the text. Its number stands where the next lesson has its command.
        u32 file = guest(find_file, 0x1000051); if (command_of(lesson() + 1) == 0x5000052) file = guest(find_file, 0x100004f);
        guest(file_load, file, 0); call(draw_sprite_2d, FrontView, x, y, 0, file, command_of(lesson() + 1), 0, 0x100, 0x100, 0xff808080);
    }
    void picture_ends() const { if (timer_ends(scratch)) next_lesson(scratch, 2); }
    void goodbye() const {
        if (!has(placement + STATE, On)) return;
        spawn_whitmore(room()); w16(Lesson, u32(lesson() + 1)); clear_bits(linked_placement(room(), 3) + STATE, On); finish(e);
    }
    bool look_at_teacher() const {
        face(milo, body, 120); w32(milo + SPEED, 0); w32(milo + SPEED + 4, 0); if (half(milo + TURN)) add_half(milo + HEADING, half(milo + TURN));
        return timer_ends(scratch);
    }
    void open_cabinet() const { for (int i = 0; i < 2; ++i) { const u32 door = i ? linked_placement(room(), 2) : linked_placement(placement, 1); w16(door + OPTIONS, r16(door + OPTIONS) & ~Hidden); } }
    bool await_animation(u32 animation, u32 reminder) const {
        if (r32(milo_script + NOW) == animation) { w32(scratch + PRESSES, 0); return true; }
        if (timer_ends(scratch)) { say(reminder); w32(scratch + TIMER, number()); }
        return false;
    }
    void await_backpack() const {
        if (timer_ends(scratch) && word(scratch + PRESSES) < 1) { say(BackpackLine); w32(scratch + TIMER, number()); return; }
        if (r8(BackpackOpen)) { next_lesson(scratch); allow(NoWeaponNorTriangle); }
    }
    bool teach(u32 command) const {
        switch (command) {
            case Say: w32(script + WANTED, Speak); say(number()); w32(scratch + REMINDED, 0); return true;
            case Pause: return pause();
            case Act: w32(script + WANTED, number()); return true;
            case Allow: allow(number()); return true;
            case AskJump: await_button(1, JumpLine, scratch, 1); return false;
            case AskDuck: await_button(4, DuckLine, scratch, 1); return false;
            case AskPunch: await_button(2, PunchLine, scratch, 1); return false;
            case AskLook: if (through_his_eyes(control)) next_lesson(scratch); await_button(0, LookLine, scratch, 50); return false;
            case AwaitItem: return await_item();
            case GoBack: go_to(scratch, lesson() - s32(number())); return false;
            case EmptyBackpack: guest(backpack_init); finish(linked(placement, 0)); return true;
            case ShowThing: show_thing(); return false;
            case AskBackpack: guest(text_print_default, u32(-1), 40, WatchSelect); await_button(0x200000, BackpackLine, scratch, 1); return false;
            case Talk: w32(scratch + TALKS, number()); return true;
            case AfterSpeech: return !r8(Speaking) && pause();
            case AwaitUse: return number_of(AwaitUse) != EquippedBoomerang || byte(Boomerang) == 1;                         // the game looks at the wrong entry of the list, so this never waits
            case AwaitGone: if (s8(guest(backpack_find_slot, number())) == -1) { allow(OnlyStart); next_lesson(scratch); } return false;
            case ShowPicture: picture(408, at(158, 168)); picture_ends(); return false;
            case GiveItem: guest(backpack_add, number(), 1); return true;
            case UseReminder: return true;
            case Goodbye: goodbye(); return false;
            case LookAtTeacher: return look_at_teacher();
            case Hush: case HushInBackpack: w8(Speaking, 0); return true;
            case OpenCabinet: open_cabinet(); return true;
            case HideThing: signal(linked_placement(room(), 1)); return true;
            case PictureWhileSpeaking: if (r8(Speaking)) picture(428, at(165, 176)); if (!r8(Speaking)) picture_ends(); return false;
            case OnlyItem: w8(Selectable, number()); return true;
            case AwaitDuck: return await_animation(Duck, DuckLine);
            case AwaitJump: return await_animation(Land, JumpLine);
            case AskSearch: await_button(0x20, LookLine, scratch, 1); return false;
            case AwaitBackpack: await_backpack(); return false;
        }
        return false;
    }
};
u32 h_teacher() {
    const u32 e = arg(0), player = r32(Player); Teacher t{e, arg(1), r32(e + PLACEMENT), r32(e + SCRATCH), r32(e + SCRIPT), r32(player + CONTROL), r32(player + BODY), r32(player + SCRIPT)};
    w32(CameraSettings, t.control);
    if (has(t.placement + STATE, Skipped)) { t.skip(); return 0; }
    face(t.body, t.milo, 200);
    if (has(e, JustMade)) t.begin();
    const u32 command = command_of(lesson());
    if (r32(t.script + WANTED) == Freeze) w32(t.script + WANTED, Stand);
    if (word(t.scratch + TALKS) > 0) { add_to(t.scratch + TALKS, -1); if (r32(t.script + WANTED) == Stand) now_play(e, Speak); }
    if (t.teach(command)) next_lesson(t.scratch);
    return 0;
}

// The scoreboard of the shooting range: two numbers of four digits, each digit a part of the model, and a sign for a new record
void show_number(s32 first, s32 value, u32 parts, u32 body) {
    constexpr u32 Zero = 0x20001b4; const u32 thousands = parts + u32(first) * PART_BYTES, hundreds = thousands + PART_BYTES, tens = hundreds + PART_BYTES, ones = tens + PART_BYTES;
    auto digit = [&](u32 part, s32 size) { if (value < size) return; const s32 n = s16(value / size); w16(part + PART_MODEL, guest(model_index, r32(body + FILE_), Zero + u32(n))); value = s16(value - n * size); };
    w16(thousands + PART_HIDDEN, value < 1000 ? 2048 : 0); w16(hundreds + PART_HIDDEN, value < 100 ? 2048 : 0); w16(tens + PART_HIDDEN, value ? 0 : 2048);
    w16(ones + PART_HIDDEN, value ? 0 : 2048); w16(ones + PART_BYTES + PART_HIDDEN, 0);                  // (put right below)
    digit(thousands, 1000); digit(hundreds, 100); digit(tens, 10);
    w16(ones + PART_MODEL, guest(model_index, r32(body + FILE_), Zero + u32(value))); w16(ones + PART_HIDDEN, 0); w16(ones + PART_BYTES + PART_HIDDEN, 0);
}
u32 h_show_number() { show_number(s16(arg(0)), s16(arg(1)), arg(2), arg(3)); return 0; }
u32 h_scoreboard() {
    const u32 e = arg(0), body = arg(1), placement = r32(e + PLACEMENT), parts = r32(body + SKELETON) + 8;
    if (has(e, JustMade)) { guest(update_animation, e, body, arg(2), arg(3)); return 0; }
    for (u32 i = 0; i < 8; ++i) w16(parts + (i + 1) * PART_BYTES + PART_MODEL, guest(model_index, r32(body + FILE_), 0x20001b4));
    show_number(1, half(placement + A), parts, body); show_number(5, half(placement + B), parts, body);
    const u32 sign = parts + 9 * PART_BYTES; w16(sign + PART_MODEL, guest(model_index, r32(body + FILE_), 0x20001c1 - u32(half(placement + C)))); w16(sign + PART_HIDDEN, 0);
    return 0;
}

// A target of the shooting range: comes up, waits for the boomerang, goes down
void paint_target(u32 body, u32 texture) { const u32 file = guest(find_file, 0x100004e); w32(body + 0x20, file); w16(body + 0x2e, guest(texture_index, file, texture)); }
void add_score(s32 points) { const s32 sum = add_half(Score, points); w16(ScoreShown, u32(sum)); }
u32 target_was_hit(u32 scratch, u32 body) {            // returns the sound
    w32(body + SHOT, 0); add_score(word(scratch + POINTS));
    const u32 particle = call(particle_xyz, 67, r32(body) + 0xf000, r32(body + 4), r32(body + 8), half(body + SECTION));
    if (Europe && !particle) return 520;
    u32 id = 520;
    if (!word(scratch + POINTS)) {                      // a wrong one costs 50 points
        paint_target(particle, 0x5000063); const s32 now = half(Score), rest = now > 50 ? now - 50 : 0; w16(Score, u32(rest)); w16(ScoreShown, u32(rest)); id = 523;
    }
    if (word(scratch + POINTS) == 50) { paint_target(particle, 0x5000058); id = 521; }
    if (word(scratch + POINTS) == 100) { paint_target(particle, 0x5000059); id = 522; }
    return id;
}
u32 h_target() {
    const u32 e = arg(0), body = arg(1), scratch = r32(e + SCRATCH); const bool slides = r32(scratch + WAY) == Slides;
    switch (r32(scratch + STAGE)) {
        case Lying: w16(body + PITCH, 0x400); w32(scratch + STAGE, Rising); call(play_on_entity, slides ? 527 : 528, e, 255, 0x800, 0x2000); break;
        case Rising: if (half(body + PITCH) > 0) add_half(body + PITCH, -0x40); else w32(scratch + STAGE, Standing); break;
        case Standing:
            if (slides) add_to(body + 4, -0x1a00);
            if (r32(body + SHOT)) { const u32 id = target_was_hit(scratch, body); w32(scratch + STAGE, Falling); sound(id, e); }
            else if (!add_half(body + HEALTH, -1)) w32(scratch + STAGE, Falling);
            break;
        case Falling:
            if (slides) finish(e);
            if (r32(body + SHOT)) { w32(body + SHOT, 0); sound(32, e); }
            if (half(body + PITCH) < 0x400) add_half(body + PITCH, 0x40); else finish(e);
            break;
    }
    return 0;
}

// The shooting range. Milo stands on the sign on the floor and looks through his eyes; 900 steps, targets at eight spots.
struct ShootingRange {
    u32 e, body, placement, scratch, player, milo, control;
    u32 stand;                                          // Europe measures from the placement of the first link and puts Milo right on it; the first version measures from the entity
    bool on_the_sign() const {
        if (Europe) {
            const Vector off = math::minus(load_vector(milo), place_of(stand)); return magnitude(off.x) <= 0x40fff && magnitude(off.y) <= 0x40fff && magnitude(off.z) < 0x6400;
        }
        const Vector off = math::minus(load_vector(milo), load_vector(body)); return magnitude(off.x) <= 0x22fff && magnitude(off.y) <= 0x18fff && magnitude(off.z) < 0x6400;
    }
    void hold_milo() const {
        if (Europe) store_vector(milo, place_of(stand));
        copy_angles(milo + ROLL, body + ROLL); w32(milo + ROLL_SPEED, 0); w32(milo + PITCH_SPEED, 0); w16(milo + TURN, 0); stop(milo);
    }
    void normal_camera(u32 whose) const { call(camera_set_mode, 0, 0, whose, 0, 16, 50); }
    void show_scoreboard_records() const {
        linked(placement, 0); const u32 board = linked_placement(placement, 2);
        w16(board + A, r16(BestScore)); w16(board + B, r16(LastScore)); if (half(board + A) > 600) w16(board + C, 1);
        w8(RangeNow, Open);
    }
    void open() const {
        if (!on_the_sign() || byte(Boomerang) != 1) { if (distance(milo, body) < 0xc00) allow(Everything); return; }
        allow(OnlyLook); w32(r32(r32(Player) + SCRIPT) + WANTED, Freeze);
        if (!through_his_eyes(control)) return;
        hold_milo(); allow(OnlyStart); w8(RangeNow, GetReady); w8(NoPause, 0); w32(scratch + STEPS_LEFT, 900);
        w16(TimeShown, 30); w16(Time, 30); w16(ScoreShown, 0); w16(Score, 0); w32(scratch + NEXT_TARGET, 30); w32(scratch + COUNTDOWN, 30);
        guest(hud_init_items, RangeCounters, 2); call(camera_set_mode, 1, 0, player, 0, 0, 50);
    }
    void get_ready() const {
        guest(hud_show_items, 0, 3); hold_milo();
        if (add_to(scratch + COUNTDOWN, -1) >= 0) return;
        w8(NoPause, 1); sound_everywhere(526); w8(RangeNow, Shooting); allow(Everything);
    }
    void count_time() const {
        if (word(scratch + STEPS_LEFT) <= 0) return;
        const s32 now = add_to(scratch + STEPS_LEFT, -1); w16(TimeShown, u32(now / 30)); w16(Time, u32(now / 30)); if (now == 300) sound_everywhere(530);
    }
    void given_up() const {
        w32(scratch + STEPS_LEFT, 2); w8(NoPause, 0); w8(RangeNow, Leaving); w8(control + CAMERA_MODE, 0); normal_camera(player); guest(stop_all_sounds); guest(hud_init_items, PlayCounters, 6);
    }
    void remark(s32 score, s32 best) const {
        u32 line; if (score > 600) { const s32 n = chance(2); line = best >= score ? 187 : n ? 184 : 185; } else { const s32 n = chance(3); line = !n ? 186 : n == 1 ? 188 : 189; }
        guest(stream_command, 1, line, 255, 32);
    }
    void time_up() const {
        guest(stop_all_sounds); sound_everywhere(531); guest(hud_init_items, PlayCounters, 6);
        const u32 board = linked_placement(placement, 2); w16(board + B, r16(Score)); remark(half(board + B), half(board + A));
        w16(LastScore, r16(board + B)); if (half(board + A) < half(board + B)) { w16(BestScore, r16(board + B)); w16(board + C, 1); w16(board + A, r16(board + B)); }
        w32(scratch + STEPS_LEFT, 2); w8(NoPause, 0); w8(RangeNow, Over); effect(body, 0x1000034, 0x4008123);
    }
    void new_target() const {
        if (add_to(scratch + NEXT_TARGET, -1) >= 0) return;
        w32(scratch + NEXT_TARGET, u32(chance(30) + 20));
        s32 spot; do spot = chance(8); while (spot == word(scratch + LAST_SPOT));
        w32(scratch + LAST_SPOT, u32(spot)); s32 kind = chance(4); if (!kind && half(Score) < 60) kind = 2;                 // no wrong ones before there is something to lose
        const u32 place = Spots + u32(spot) * 8; auto from_here = [&](u32 of) { return plus(r32(body + of * 2), u32(left(half(place + of), 10))); };
        const u32 target = call(spawn_owned, from_here(0), from_here(2), from_here(4), 4, 0x48, e); if (Europe && !target) return;
        const u32 its_body = r32(target + BODY), its = r32(target + SCRATCH);
        w16(its_body + HEADING, r16(place + 6)); w32(its + STAGE, Lying); w32(its + POINTS, u32(half(Targets + u32(kind) * 4 + 2))); w32(its + WAY, Still);
        if (spot == 0) { w32(its + WAY, Slides); w16(its_body + HEALTH, 60); }
        if (spot == 1) {                                // the bonus one, behind something that opens
            w32(its + WAY, Bonus); w32(its + POINTS, u32(half(Targets + 6))); w16(its_body + HEALTH, 30); clear_bits(target, Drawn);
            kind = 1; const u32 cover = linked_placement(placement, 1); w32(BonusPlacement, cover); signal(cover);
        }
        const u32 row = r32(WeaponModels + r8(target + SIDE) * 4u) + u32(half(Targets + u32(kind) * 4)) * 12;
        const u32 file = guest(find_file, 0x100004e); w16(its_body + MODEL, guest(model_index, file, r32(row + 4)));
    }
    void shooting() const {
        w32(milo + SPEED, 0); w32(milo + SPEED + 8, 0); guest(hud_show_items, 0, 3);
        if (!through_his_eyes(control)) { given_up(); return; }
        count_time(); if (word(scratch + STEPS_LEFT) == 1) time_up(); else new_target();
    }
    void over() const { allow(OnlyLook); if (!through_his_eyes(control)) { allow(Everything); w8(RangeNow, Leaving); } }
    void leaving() const {                              // opens again when he has stepped off the sign
        const s32 far = distance(milo, body); w8(NoPause, 0); w8(control + CAMERA_MODE, 0); normal_camera(r32(Player));
        bool away = far >= 0x167; if (Europe) { const Vector off = math::minus(load_vector(milo), place_of(stand)); away = magnitude(off.x) > 0x46000 || magnitude(off.y) > 0x46000; }
        if (away) w8(RangeNow, Open);
    }
};
u32 h_shooting_range() {
    const u32 e = arg(0), player = r32(Player); ShootingRange r{e, arg(1), r32(e + PLACEMENT), r32(e + SCRATCH), player, r32(player + BODY), r32(player + CONTROL), 0};
    const u32 first = linked(r.placement, 0); if (Europe) r.stand = r32(first + PLACEMENT);
    if (has(e, JustMade)) r.show_scoreboard_records();
    switch (r8(RangeNow)) { case Open: r.open(); break; case GetReady: r.get_ready(); break; case Shooting: r.shooting(); break; case Over: r.over(); break; case Leaving: r.leaving(); break; }
    return 0;
}

// ==== Save Kida
constexpr u32 GiftNow = at(0x800a29f8, 0x800a2da4), WhichBoss = at(0x800a29fc, 0x800a2da8), Shield = at(0x800a2a00, 0x800a2dac), LastTaunt = at(0x800a2a04, 0x800a2db0), LastBoast = at(0x800a2a05, 0x800a2db1),
              HasSpoken = at(0x800a2a08, 0x800a2db4), KidaHeading = at(0x800a2a0c, 0x800a2db8), FirstLastTaunt = at(0x800a2a10, 0x800a2dbc), FirstLastBoast = at(0x800a2a11, 0x800a2dbd), FirstHasBoasted = at(0x800a2a14, 0x800a2dc0),
              BoltTrails = at(0x800a2a18, 0x800a2dc4), LandingSteps = at(0x800a2a20, 0x800a2dcc), StunnedSteps = at(0x800a2a21, 0x800a2dcd), BoltEnds = at(0x800a2a30, 0x800a2ddc), VoiceVolume = at(0x800a2a4c, 0x800a2df8);
constexpr u32 FirstNear = at(0x800a278c, 0x800a2b38), FirstFar = at(0x800a27e0, 0x800a2b8c), SecondNear = at(0x800a2870, 0x800a2c1c), SecondFar = at(0x800a28c4, 0x800a2c70);     // what a boss does when Milo is near, or far

bool shot_by_player(u32 other) { const u32 kind = r8(other + KIND); return r8(other + SIDE) == 4 && (kind == 6 || kind == 0x20 || kind == 0x21 || kind == 0x22); }       // boomerangs and staffs

// Two things let others fall at random around the middle of the platform
void begin_falling(u32 scratch, u32 placement) {
    const s32 nearest = half(placement + A), farthest = half(placement + B); w32(scratch + NEAREST, u32(nearest)); w32(scratch + FARTHEST, u32(farthest)); w32(scratch + ONE_IN, u32(half(placement + C)));
    w32(scratch + ACTIVE, 0); w32(scratch + WIDTH, u32(farthest - nearest));
}
struct Spot { u32 x, y; };
Spot random_spot(u32 scratch) {
    const s32 direction = chance(0x1000), x = times(sine(direction) * 4, s32(plus(r32(scratch + NEAREST), u32(chance(word(scratch + WIDTH))))));
    return {u32(x), u32(times(cosine(direction) * 4, s32(plus(r32(scratch + NEAREST), u32(chance(word(scratch + WIDTH)))))))};
}
u32 h_falling_gifts() {                                 // the movie pieces that are missing, and then a health pack
    const u32 e = arg(0), body = arg(1), placement = r32(e + PLACEMENT), scratch = r32(e + SCRATCH);
    if (has(e, JustMade)) { const s32 before = word(GiftNow); begin_falling(scratch, placement); if (before) w32(GiftNow, u32(before - 1)); }
    if (has(placement + STATE, On)) { w32(scratch + ACTIVE, 1); clear_bits(placement + STATE, On); }
    const s32 now = word(GiftNow); const bool wanted = now < 1 || now > 8 || (r8(MoviePieces + u32(byte(LevelNow))) & 1 << (now - 1));
    if (!word(scratch + ACTIVE) || chance(word(scratch + ONE_IN)) || word(GiftNow) >= 9 || !wanted) return 0;
    const Spot spot = random_spot(scratch); const bool piece = word(GiftNow) < 8;
    if (const u32 gift = call(spawn, spot.x, spot.y, r32(body + 8), 4, piece ? 0x6c : 2)) {
        set_bits(gift, 0x2000000 | Falls); w16(gift + CLASS, r16(gift + CLASS) | 0x10); guest(entity_alloc_parts, gift);
        const u32 its = r32(gift + PLACEMENT); if (piece) { w16(its + A, r16(GiftNow)); w16(its + B, 1); } else w16(its + A, 0x3a);
    }
    add_to(GiftNow, 1); return 0;
}
u32 h_rock_fall() {
    const u32 e = arg(0), body = arg(1), placement = r32(e + PLACEMENT), scratch = r32(e + SCRATCH);
    if (has(e, JustMade)) begin_falling(scratch, placement);
    if (has(placement + STATE, On)) {
        w32(scratch + ACTIVE, 1); const u32 other = linked(placement, 0);
        if (!Europe || other) { signal(r32(other + PLACEMENT)); clear_bits(placement + STATE, On); }
    }
    if (word(scratch + ACTIVE) && !chance(word(scratch + ONE_IN))) { const Spot spot = random_spot(scratch); call(spawn, spot.x, spot.y, r32(body + 8), 4, 0x81); }
    return 0;
}
u32 h_falling_rock() {
    const u32 e = arg(0), body = arg(1); if (has(e, JustMade)) w16(body + DAMAGE, 5);
    if (word(body + 8) <= Ground) { w32(body + 8, u32(Ground)); finish(e); effect(body, 0x100005b, 0x4008032); }
    if (add_half(body + HEALTH, -1) <= 0) finish(e);
    return 0;
}
u32 h_boss_shield() {                                   // the glow around the second boss while he can be hurt; he ends it by setting its time to nothing
    const u32 e = arg(0), body = arg(1), owner = r32(e + OWNER); if (!owner) return 0;
    const u32 his = r32(owner + BODY); copy_place(body, his); copy_angles(body + ROLL, his + ROLL);
    if (add_half(body + HEALTH, -1) > 0) return 0;
    if (const u32 last = effect(body, 0x1000030, 0x40080ca)) copy_angles(r32(last + BODY) + ROLL, body + ROLL);
    finish(e); return 0;
}

u32 volume_from(u32 body, u32 listener) {               // of a boss's voice
    const s32 far = distance_flat(listener, body); if (far == 2000) return 0x40;
    const s32 volume = (2000 - far) * 191 / 1000 + 0x40; return u32(volume > 255 ? 255 : volume);
}
u32 h_boss_voice_volume() { return volume_from(arg(0), arg(1)); }
void speak(u32 line, u32 volume) { guest(stream_command, 0x41, line, volume, 32); }
bool in_earshot(s32 far) { return u32(far - 1001) < 999; }

void fight_camera(Vector middle, u32 milo, s32 far, s32 above) {    // behind Milo, seen from the middle of the platform
    const s32 heading = heading_to(middle, load_vector(milo)) - 2048; Room places(32); const u32 eye = places, look = places + 16;
    store_vector(eye, {s32(plus(u32(middle.x), u32(sine(heading) * far))), s32(plus(u32(middle.y), u32(cosine(heading) * far))), above}); store_vector(look, middle);
    call(camera_set_mode, 3, eye, 0, look, 0, 50);
}
void stay_here(u32 mind, u32 body) { copy_place(mind + HOME, body); }
void watch_from_here(u32 mind, u32 body) { copy_place(mind + AIM, body); copy_place(mind + AIM_NEXT, body); stay_here(mind, body); }
void choose_attack(u32 e, u32 body, u32 mind, u32 near, u32 far) { call(monster_choose_attack, e, body, mind, 800, 2000, near, far); }

// ---- The first boss. She cannot be killed, only stunned; when the first machine has struck, she falls with Milo to the floor below.
struct FirstBoss {
    u32 e, body, mind, scratch, placement, script, path, milo, milo_script;
    void lower_path() const { const s32 height = word(body + 8) >> 10; for (u32 i = 0; i < r32(path); ++i) w32(path + i * POINT_BYTES + POINT_HEIGHT, u32(height)); }      // she stays on it on the way down
    void begin() const {
        w32(WhichBoss, 0); w32(scratch, 0); w32(scratch + 4, 1); w32(scratch + 8, 0); set_bits(e, Thinks | Drawn | FacesPlayer); clear_bits(e + FLAGS2, CannotBeHurt | NotATarget);
        w8(StunnedSteps, 0); w8(mind + MODE, 1); w16(mind + WAYS, r16(mind + WAYS) | LooksFirst); w32(mind + HOME + 8, r32(body + 8)); w32(VoiceVolume, 0x40); lower_path();
    }
    void boast() const {                                // when Milo falls
        if (half(milo + HEALTH) <= 0 || r8(VoiceBusy) || r32(milo_script + NOW) != Die) { w32(FirstHasBoasted, 0); return; }
        const s32 n = chance(4); if (n == byte(FirstLastBoast) || r32(FirstHasBoasted)) return;
        speak(0x6d + u32(n), r32(VoiceVolume)); w32(FirstHasBoasted, 1); w8(FirstLastBoast, u32(n));
    }
    void taunt() const {
        if (r32(script + NOW) == Die || half(milo + HEALTH) <= 0) return;
        const s32 far = distance_flat(body, milo); if (r8(VoiceBusy)) return;
        if (chance(150) || !in_earshot(far)) return;
        const s32 n = chance(8); if (n == byte(FirstLastTaunt)) return;
        speak(0x60 + u32(n), r32(VoiceVolume)); w8(FirstLastTaunt, u32(n));
    }
    void fight() const {
        if ((r32(GameFlags) & 0x11) == 1) {             // a scene plays
            clear_bits(e, Thinks); if (r32(script + NOW) != Speak) now_play(e, Speak);
            return;
        }
        const u32 shot = r32(body + HIT_BY); set_bits(e, Thinks); boast(); taunt();
        if (has(e + FLAGS2, CannotBeHurt)) {
            if (!r8(StunnedSteps)) { set_bits(e, Thinks | Drawn | FacesPlayer); clear_bits(e + FLAGS2, CannotBeHurt | NotATarget); }
            else { face(body, milo, 0xcc); w8(StunnedSteps, r8(StunnedSteps) - 1u); }
        }
        if (shot) { w8(StunnedSteps, 90); set_bits(e + FLAGS2, CannotBeHurt | NotATarget); clear_bits(e, Thinks | FacesPlayer); stop(body); w32(body + HIT_BY, 0); }
        else if (!r8(StunnedSteps)) choose_attack(e, body, mind, FirstNear, FirstFar);
        else if (r32(script + NOW) != Stunned) w32(script + WANTED, Stunned);
        fight_camera({0, 0, word(body + 8)}, milo, 0x2f8, s32(plus(r32(body + 8), 400 << 10)));
    }
    void fall() const {
        const u32 player = r32(Player); set_bits(e, Drawn); guest(monster_set_script, mind, 0); clear_bits(e, Thinks); clear_bits(r32(Player), Falls);
        if (r32(body + TOUCHES) && r32(script + NOW) != HitByShot && r32(script + NOW) != Hurt) now_play(e, HitByShot);
        if (word(body + 8) <= Ground) { w32(body + 8, u32(Ground)); w32(milo + 8, u32(Ground)); set_bits(player, Drawn | Falls); }
        else { add_to(body + 8, -0x4419); add_to(milo + 8, -0x4419); }
    }
};
u32 h_first_boss() {
    const u32 e = arg(0), body = arg(1), mind = arg(2), scratch = r32(e + SCRATCH), placement = r32(e + PLACEMENT), script = r32(e + SCRIPT), path = guest(level_get_path, r32(r32(e + ROUTE) + PATH)), player = r32(Player);
    const FirstBoss boss{e, body, mind, scratch, placement, script, path, r32(player + BODY), r32(player + SCRIPT)};
    w16(body + HEALTH, 1000);
    if (has(e, JustMade)) boss.begin();
    w32(VoiceVolume, volume_from(body, boss.milo));
    if (word(scratch) > 0) { linked(placement, 0); boss.lower_path(); }
    if (has(placement + STATE, On)) { add_to(scratch, 1); clear_bits(placement + STATE, On); }
    if (!word(scratch)) boss.fight(); else if (word(scratch) == 1) boss.fall();
    return 0;
}

// ---- The second boss. A lightning machine has to strike him first; then he glows for 150 steps and seven hits in such times kill him.
struct SecondBoss {
    u32 e, body, mind, scratch, placement, script, first, next_scene, milo, route;     // first: the one before him, who is taken away when he appears
    void begin() const {
        clear_bits(e, Thinks); w8(LandingSteps, 90); w32(WhichBoss, 1); for (u32 i = 0; i < 32; i += 4) w32(scratch + i, 0);
        w8(mind + MODE, 1); w32(mind + SIGHT, 960); w16(mind + WAYS, r16(mind + WAYS) | LooksFirst); w32(mind + HOME + 8, r32(body + 8)); w16(body + HEALTH, 70); w16(BossHealthShown, 7); w16(BossHealth, 7);
        clear_bits(placement + STATE, On); w32(KidaHeading, 0); set_bits(e + FLAGS2, InScene);
    }
    void struck() const {
        if (word(scratch) < Fight) { add_to(scratch, 1); return; }
        if (has(e + FLAGS2, CannotBeHurt)) return;
        w32(scratch + STRUCK, 1); w32(scratch + NEW_SCRIPT, 1); w32(scratch + OPEN, 150); add_to(scratch + STRIKES, 1);
        if (!r32(Shield)) w32(Shield, call(spawn_owned, r32(body) + 0x19000, r32(body + 4) + 0x19000, r32(body + 8), 4, 0x87, e));
    }
    u32 end_scene() const {                             // common to its end and to its being skipped. Returns the entity that stands for Milo in it.
        w16(mind + WAYS, r16(mind + WAYS) | FollowsPlayer); for (u32 i = SCENE_STEPS; i <= STAND_Y; i += 4) w32(scratch + i, 0);
        add_to(scratch, 1); stay_here(mind, body); stop(body); return linked(placement, 1);
    }
    void start_fight() const { signal(next_scene); w32(scratch + SCENE_STEPS, 10); set_bits(e, FacesPlayer); }
    s32 ahead(s32 (*way)(s32), s32 from, s32 far) const { return s32(plus(u32(from), u32(times(way(r16(body + HEADING)), -far)))); }     // behind him, in fact: he comes backwards into the picture

    void talk() const {                                 // the two stand face to face. True: over
        if (!r32(scratch + SPEECH)) { const u32 there = linked(placement, 1); if (!Europe || there) { w32(KidaHeading, 0x800); signal(r32(there + PLACEMENT)); } }
        if (r8(Speaking)) w32(HasSpoken, 0);
        else if (!r32(HasSpoken)) {
            if (!r32(scratch + SPEECH)) { say(0x900008d); w32(HasSpoken, 1); add_to(scratch + SPEECH, 1); }
            else { w32(scratch + SPOKEN, 1); w32(HasSpoken, 0); }
        }
        if (r32(scratch + SPEECH) == 1 && has(SceneFlags, 1) && r32(script + NOW) != Speak) { now_play(e, Speak); add_to(scratch + SPEECH, 1); }
    }
    void come_down() const {                            // walks to the edge, jumps, and lands where the scene wants him
        w32(body + SPEED, u32(sine(r16(body + HEADING)) * -4)); w32(body + SPEED + 4, u32(cosine(r16(body + HEADING)) * -4));
        const u32 shown = r32(script + NOW);
        if (r8(body + GROUND)) {
            if (shown == Land) { w32(body + SPEED, 0); w32(body + SPEED + 4, 0); }
            else if (shown != Walk && shown != Speak) w32(script + WANTED, Walk);
            return;
        }
        for (u32 i = 0; i < 8; i += 4) w32(body + SPEED + i, u32(difference(word(scratch + STAND_X + i), word(body + i)) / 10));
        if (shown == Land || shown == JumpUp || shown == InTheAir) w32(scratch + FLYING, 1); else { w32(script + WANTED, JumpUp); add_to(body + SPEED + 8, 0x2800); }
        if (r32(scratch + FLYING) && s32(plus(r32(body + 8), u32(-Ground))) <= 600 << 10 && r32(script + NOW) != Land) { w32(script + NOW, Land); now_play(e, Land); w32(scratch + FLYING, 0); }
    }
    void skip_scene(s32 far) const {
        guest(stream_command, 4, 0, 255, 32);
        if (far > 200) { w32(body, r32(scratch + STAND_X)); w32(body + 4, r32(scratch + STAND_Y)); w32(body + 8, u32(Ground)); }
        now_play(e, Stand); const u32 there = end_scene();
        if (!Europe || there) { signal(r32(there + PLACEMENT)); guest(entity_fire_links, there); finish(there); }
        start_fight(); w32(milo + HIT_BY, 0);
    }
    void entrance() const {
        guest(monster_set_script, mind, 0);
        if (!r32(scratch + SCENE_STEPS)) {
            w32(scratch + STAND_X, u32(ahead(sine, word(body), 360))); w32(scratch + STAND_Y, u32(ahead(cosine, word(body + 4), 360)));
            w32(milo, u32(ahead(sine, word(body), 480))); w32(milo + 4, u32(ahead(cosine, word(body), 480)));                 // from his x: a slip of the game. Milo is not in the picture.
        }
        face(milo, body, 0xcc); const s32 heading = heading_to(load_vector(body), load_vector(milo));
        if (const u32 stand_in = linked(placement, 1)) { const u32 its = r32(stand_in + BODY), turned = r16(KidaHeading); copy_place(its, milo); w16(its + HEADING, u32(heading) + turned); }
        if (first) { move(route, r32(first + ROUTE), 100); finish(first); }                                                  // he goes on along the path she was on
        add_to(scratch + SCENE_STEPS, 1); const s32 far = s16(distance_flat(body, milo));
        if (far <= 200) {
            w32(body + SPEED, 0); w32(body + SPEED + 4, 0); face(body, milo, 0xcc);
            if (r32(scratch + SPOKEN)) {
                signal(r32(end_scene() + PLACEMENT)); start_fight(); clear_bits(e + FLAGS2, InScene); w32(milo + HIT_BY, 0); return;
            }
            talk();
        } else if (word(scratch + SCENE_STEPS) > 60) come_down();
        if (has(Pressed, 0x8000) || (has(Pressed, 0x1000) && !r8(Speaking))) skip_scene(far);
    }

    void after_landing() const {                        // he gets his breath back before he fights
        face(body, milo, 0xcc); const u32 steps = r8(LandingSteps) - 1u; w8(LandingSteps, steps); if (s8(steps)) return;
        guest(rejoin_path, e, body, mind); set_bits(e, Thinks); watch_from_here(mind, body); guest(monster_set_script, mind, SecondNear);
    }
    void end_shield() const { const u32 shield = r32(Shield); if (!shield) return; w32(Shield, 0); w16(r32(shield + BODY) + HEALTH, 0); }
    void blink() const {
        if (r32(scratch + BLINKS)) add_to(scratch + BLINKS, -1);
        if (!has(e + FLAGS2, CannotBeHurt)) return;
        if (!r32(scratch + BLINKS)) { set_bits(e, Drawn); clear_bits(e + FLAGS2, CannotBeHurt | NotATarget); }
        else { w8(body + BLINK, 1); if (!(r32(Steps) & 3)) set_bits(e, WasHurt); }
    }
    void take_shot() const {
        const u32 other = r32(body + HIT_BY); if (!other || !shot_by_player(other)) return;
        w32(body + SPEED, 0); w32(body + SPEED + 4, 0); const u32 shown = r32(script + NOW);
        if (!has(e + FLAGS2, CannotBeHurt) && shown != Electrified && shown != LastFall && shown != Hurt && shown != HitByShot) now_play(e, HitByShot);
        if (r32(scratch + OPEN)) {
            add_half(body + HEALTH, -10); w32(scratch + OPEN, 0); end_shield(); now_play(e, HitByShot);
            add_half(BossHealth, -1); set_bits(e + FLAGS2, CannotBeHurt | NotATarget); w32(scratch + BLINKS, 90);
        }
        w32(body + HIT_BY, 0);
    }
    void taunt(u32 volume) const {
        if (r32(script + NOW) == HitByShot || half(milo + HEALTH) <= 0 || half(body + HEALTH) <= 0) return;
        const s32 far = distance_flat(body, milo); if (r8(VoiceBusy)) return;
        if (chance(60) || !in_earshot(far)) return;
        const s32 n = chance(7); if (n == byte(LastTaunt)) return;
        speak(n == 6 ? 0x87 : 0x80 + u32(n), volume); w8(LastTaunt, u32(n));
    }
    void boast(u32 volume) const {                      // when he has hit Milo
        if (!r32(milo + HIT_BY) || r8(VoiceBusy)) { w32(HasSpoken, 0); return; }
        const u32 kind = r8(r32(milo + HIT_BY) + KIND);
        if (kind == 0x39 || kind == 0x14) { const s32 n = chance(4); if (n != byte(LastBoast) && !r32(HasSpoken)) { speak(0x88 + u32(n), volume); w32(HasSpoken, 1); w8(LastBoast, u32(n)); } }
        w32(milo + HIT_BY, 0);
    }
    void now_shows(u32 animation) const { w32(script + WANTED, animation); w32(script + NOW, animation); guest(request_animation, e, 1); }
    void fight() const {
        guest(hud_show_items, 0, 0x40); const u32 volume = volume_from(body, milo);
        fight_camera({0, 0, word(body + 8)}, milo, 0x2d0, s32(plus(r32(body + 8), 600 << 10)));
        if (r8(LandingSteps)) { after_landing(); return; }
        blink(); take_shot();
        if (r32(scratch + OPEN)) { clear_bits(e, FacesPlayer); guest(monster_set_script, mind, 0); add_to(scratch + OPEN, -1); }
        else {
            set_bits(e, FacesPlayer); end_shield(); if (r32(scratch + NEW_SCRIPT)) { guest(monster_set_script, mind, SecondNear); w32(scratch + NEW_SCRIPT, 0); }
            choose_attack(e, body, mind, SecondNear, SecondFar); taunt(volume);
        }
        boast(volume);
        if (r32(scratch + STRUCK)) { if (r32(script + NOW) != Electrified && r32(script + NOW) != Hurt) now_shows(Electrified); w32(scratch + STRUCK, 0); }
        if (half(body + HEALTH) <= 0 && r32(script + NOW) != LastFall) { now_shows(LastFall); if (const u32 end = linked(placement, 3)) signal(r32(end + PLACEMENT)); }
    }
};
u32 h_second_boss() {
    const u32 e = arg(0), body = arg(1), mind = arg(2), placement = r32(e + PLACEMENT), scratch = r32(e + SCRATCH), first = linked(placement, 0), next_scene = linked_placement(placement, 2);
    const SecondBoss boss{e, body, mind, scratch, placement, r32(e + SCRIPT), first, next_scene, player_body(), r32(e + ROUTE)};
    if (has(e, JustMade)) boss.begin();
    if (has(placement + STATE, On)) { boss.struck(); clear_bits(placement + STATE, On); }
    switch (word(scratch)) { case Waiting: watch_from_here(mind, body); break; case Entrance: boss.entrance(); break; case Fight: boss.fight(); break; }
    return 0;
}

// ---- The lightning machine over the platform. A shot sets it turning; when one of its two arms points at the stunned boss, the bolt strikes him.
void draw_bolt(Vector from, Vector to, u32 trail) {
    w16(trail + TRAIL_LIFE, 0x7f); call(build_bolt, trail, u32(from.x >> 10), u32(from.y >> 10), u32(from.z >> 10), u32(to.x >> 10), u32(to.y >> 10), u32(to.z >> 10), 12);
}
u32 h_draw_bolt() { draw_bolt({s32(arg(1)), s32(arg(2)), s32(arg(3))}, {s32(stacked(4)), s32(stacked(5)), s32(stacked(6))}, stacked(7)); return 0; }

struct LightningMachine {
    u32 e, body, placement, scratch, boss, boss_body, boss_script;
    bool turning() const { return r32(scratch + TURNING) != 0; }
    bool boss_stunned() const { return boss && r32(boss_script + NOW) == HitByShot; }

    bool begin() const {
        w32(scratch + STEPS, 0); w32(scratch + TURN_SPEED, 0); w32(scratch + FASTEST, u32(-100)); w32(scratch + TURNS, u32(chance(3) + 1)); w32(scratch + POWERED, 0); w32(scratch + TURNING, 0); w32(scratch + REACHES, 0);
        w32(BoltTrails, new_trail(12)); if (!r32(BoltTrails)) return false;
        w32(BoltTrails + 4, new_trail(13)); return true;   // the game looks at the first trail again here
    }
    u32 new_trail(u32 colour) const { return call(trail_add, e, colour, 7, 12, 1); }
    void hear_and_feel() const {
        if (boss_stunned() && !turning() && !has(boss + FLAGS2, CannotBeHurt) && !(guest(is_playing, e, 0x6ec) & 0xff)) sound(0x6ec, e);
        const u32 other = r32(body + HIT_BY); if (!other) return;
        if (shot_by_player(other) && !turning()) { sound(0x6ea, e); w32(scratch + TURNS, u32(chance(3) + 1)); w32(scratch + TURNING, 1); }
        w32(body + HIT_BY, 0);
    }
    bool arm(u32 which) const {                         // false: the model has no such marker
        const u32 end = BoltEnds + which * 16; Vector from;
        { Room place(16); const u32 marker = which ? SecondArm : FirstArm; if (guest(marker_position, e, marker, place, 8) != marker) return false; from = load_vector(place); }
        s32 heading = half(body + HEADING) + (which ? -0x400 : 0x400); const s32 x = times(sine(heading) * 4, chance(100) + 50); s32 to_x = x, to_y = times(cosine(heading) * 4, chance(100) + 50);
        if (boss_stunned() && turning()) {
            const Vector him = load_vector(boss_body); const s32 off = math::angles_to(from, him, {0, 0, s16(heading + 0x800)}).heading;
            if (s16(magnitude(off)) < 0x200) { to_x = him.x; to_y = him.y; w32(scratch + REACHES, 1); }
        }
        if ((r32(scratch + STEPS) & 5) == 5) {
            const bool strikes = r32(scratch + REACHES) && boss; if (strikes) signal(r32(boss + PLACEMENT));
            store_vector(end, {to_x, to_y, strikes ? AboveBoss : Ground});
            if (turning()) { const u32 id = 0x6e0 + u32(chance(7)); call(play_at, id, end, 255, 0x3c00, 0x7800); }
        }
        w32(scratch + REACHES, 0);
        if (turning() && !chance(3)) {                  // both arms throw their sparks at the end of the first bolt: a slip of the game
            const u32 spark = guest(particle_spawn, 0x2a, BoltEnds, 0xffffffff, 0); if (!Europe || spark) w16(spark + 0x44, u32(chance(2) * 0x400 + 0x400));
        }
        draw_bolt(from, load_vector(end), r32(BoltTrails + which * 4)); return true;
    }
    void turn() const {                                 // speeds up, goes round, slows down, comes back
        for (u32 i = 0; i < 8; i += 4) set_bits(r32(BoltTrails + i) + TRAIL_FLAGS, TrailOff);
        const s32 speed = word(scratch + TURN_SPEED), fastest = word(scratch + FASTEST); if (speed < fastest) w32(scratch + TURN_SPEED, u32(speed + 10)); else if (speed > fastest) w32(scratch + TURN_SPEED, u32(speed - 10));
        const s32 heading = add_half(body + HEADING, word(scratch + TURN_SPEED)), last = word(scratch + TURNS) * -0x1000;
        if (fastest < 0 ? heading < last + 0x200 : fastest > 0 && heading > -0x200) w32(scratch + FASTEST, 0);
        if (heading <= last) w32(scratch + FASTEST, 100);
        if (heading >= 0) { w16(body + HEADING, 0); w32(scratch + FASTEST, u32(-100)); w32(scratch + TURN_SPEED, 0); w32(scratch + TURNING, 0); }
    }
    void sway() const {
        const s32 steps = word(scratch + STEPS); w16(body + ROLL, u32(sine(times(steps, 10)) * 4 / 400)); w16(body + PITCH, u32(sine(times(steps, 20)) * 4 / 300)); add_to(scratch + STEPS, 1);
    }
};
u32 h_lightning_machine() {
    const u32 e = arg(0), body = arg(1), placement = r32(e + PLACEMENT); LightningMachine m{e, body, placement, r32(e + SCRATCH), 0, 0, 0};
    copy_angles(r32(linked(placement, 1) + BODY) + ROLL, body + ROLL);
    // Without room for the first bolt the original stops here for ever, and so it does if the model lacks its markers; this one only leaves the machine out
    if ((has(e, JustMade) && !m.begin()) || !r32(BoltTrails)) return 0;
    for (u32 i = 0; i < 8; i += 4) w16(r32(BoltTrails + i) + TRAIL_LIFE, 0x7f);
    if (has(placement + STATE, On)) { w32(m.scratch + POWERED, 1); clear_bits(placement + STATE, On); }
    if (r32(m.scratch + POWERED)) {
        m.boss = linked(placement, 0); m.boss_body = r32(m.boss + BODY); m.boss_script = r32(m.boss + SCRIPT); m.hear_and_feel();
        for (u32 i = 0; i < 8; i += 4) clear_bits(r32(BoltTrails + i) + TRAIL_FLAGS, TrailOff);
        if (!m.arm(0) || !m.arm(1)) return 0;
    }
    if (m.turning()) m.turn();
    m.sway(); return 0;
}
}
}

void add_lv_boss() {
    using namespace lv_boss;
    auto mansion = [](const char* name, u32 usa, u32 eu, Fn fn) { add("lv_boss", name, at(usa, eu), fn, Block(22)); };
    auto save_kida = [](const char* name, u32 usa, u32 eu, Fn fn) { add("lv_boss", name, at(usa, eu), fn, Block(28)); };
    mansion("mansion_teacher_start", 0x8009fb70, 0x8009fef0, h_teacher_start);
    mansion("mansion_player_update", 0x8009fba8, 0x8009ff28, h_mansion_player);
    mansion("lesson_limit_buttons", 0x8009fbe8, 0x8009ff68, h_limit_buttons);
    mansion("mansion_walk_in", 0x8009fdfc, 0x800a017c, h_walk_in);
    mansion("lesson_in_backpack", 0x800a00a0, 0x800a0420, h_lesson_in_backpack);
    mansion("mansion_teacher", 0x800a03b0, 0x800a0730, h_teacher);
    mansion("lesson_await_button", 0x800a11ac, 0x800a154c, h_await_button);
    mansion("range_scoreboard", 0x800a12a0, 0x800a1640, h_scoreboard);
    mansion("range_show_number", 0x800a1380, 0x800a1720, h_show_number);
    mansion("range_target", 0x800a15f4, 0x800a1994, h_target);
    mansion("shooting_range", 0x800a18fc, 0x800a1ca4, h_shooting_range);
    save_kida("falling_gifts", 0x8009e61c, 0x8009e99c, h_falling_gifts);
    save_kida("boss_shield_update", 0x8009e8c4, 0x8009ec44, h_boss_shield);
    save_kida("falling_rock_update", 0x8009e9b4, 0x8009ed34, h_falling_rock);
    save_kida("rock_fall_update", 0x8009ea7c, 0x8009edfc, h_rock_fall);
    save_kida("boss_voice_volume", 0x8009ebec, 0x8009ef74, h_boss_voice_volume);
    save_kida("second_boss_update", 0x8009ec68, 0x8009eff0, h_second_boss);
    save_kida("first_boss_update", 0x8009fc94, 0x800a0034, h_first_boss);
    save_kida("draw_boss_lightning", 0x800a039c, 0x800a0738, h_draw_bolt);
    save_kida("lightning_machine_update", 0x800a043c, 0x800a07d8, h_lightning_machine);
}
}
