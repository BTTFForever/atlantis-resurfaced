// The mini-games. Every one has a function for its player object, which runs the whole game, and one for each kind of object it uses.
// Both regions have the same code and the same numbers of steps, so in Europe the clocks run slower.
// "The player's scratch words" are at address 0 to 0x17: the player of these levels has none, so the pointer is 0, and the console has memory there.
// The particle list writes to address 4 as well when it changes at its end, which spoils the timer of the wash game: its "out of time" never ends.
// An object that could not be made, because its models are not loaded (NeededFiles), has its words down there too.
#include "lv_mini.h"
#include "entities.h"
#include "maths.h"
#include "particles.h"
#include <algorithm>
#include <initializer_list>

namespace atl {
namespace mini {
namespace {
using namespace entities;
constexpr u32 find_file = at(0x80043660, 0x80043820), texture_index = at(0x800444d8, 0x80044698), model_index = at(0x80044558, 0x80044718), spawn_owned = at(0x8003fd20, 0x8003fee0), particles_burst = at(0x80036ec4, 0x80037104),
              text_print = at(0x80051a94, 0x80051c64), hud_show_items = at(0x800596bc, 0x800598b4), draw_sprite = at(0x80050300, 0x800504c0), wait_for_screen = at(0x8006fd98, 0x80070094),
              request_animation = at(0x80039e00, 0x8003a048), set_animation = at(0x80039e24, 0x8003a06c);
constexpr u32 Sticks = at(0x80096f18, 0x80097298), Held = Sticks + 0x10, Pressed = Sticks + 0x14, Models = at(0x800948b4, 0x80094c24), FrontView = at(0x8008a2f4, 0x8008a664);
// Two of the numbers the HUD shows, and what it shows of them now
constexpr u32 Numbers = at(0x80096760, 0x80096ae0), Points = Numbers + 0x10, Seconds = Numbers + 0x12, PointsShown = Numbers + 0x26, SecondsShown = Numbers + 0x28;
constexpr s32 Second = 30, Unit = 1024;                 // steps; positions
// Bits of the pad words, after the player's choice of buttons. The four by the place they had on the pad; but the finished game gives TopOne for the cross too, whatever
// the player chose, so with the usual buttons (cross: LowOne and TopOne) nobody can choose LowOne, which starts two of the games; and no choice of buttons gives all four.
enum Buttons : u32 { RightOne = 8, LowOne = 1, LeftOne = 2, TopOne = 0x1000, AnyChoice = 0x100b, Circle = 0x4000 };
enum Kinds : u32 { DirtPlace = 0x26, CookieA, CookieB, CookieC, CookieD, CookieE, CookieWish, CookieJump, Card, Gear };

s32 number(u32 a) { return s32(r32(a)); }
s32 half(u32 a) { return s16(r16(a)); }
s32 byte(u32 a) { return s8(r8(a)); }
void add_half(u32 a, s32 v) { w16(a, u32(r16(a) + v)); }
void add_word(u32 a, s32 v) { w32(a, r32(a) + u32(v)); }
s32 random(s32 below) { return math::below(math::gameplay_random(), below); }
u32 call(u32 fn, std::initializer_list<u32> args) {     // those after the fourth go where guest() will leave them
    u32 first[4] = {}, i = 0; for (u32 a : args) { if (i < 4) first[i] = a; else w32(cpu->gpr[29] - 0x20 + i * 4, a); ++i; }
    return guest(fn, first[0], first[1], first[2], first[3]);
}
void print(s32 y, u32 letters, u32 x = 0xffffffff) { guest(text_print, x, u32(y), letters); }      // x -1: in the middle
u32 spawn(s32 x, s32 y, s32 z, u32 kind, u32 owner) { return call(spawn_owned, {u32(x), u32(y), u32(z), Object, kind, owner}); }
u32 model_of(u32 kind, u32 which = Object) { return r32(r32(Models + which * 4) + kind * 12 + 4); }
void show_model(u32 body, u32 model) { w16(body + MODEL, guest(model_index, r32(body + FILE_), model)); }
bool just_made(u32 e) { return r32(e) & JustMade; }
s32 towards_zero(s32 v, s32 step) { return v > 0 ? std::max(v - step, 0) : v < 0 ? std::min(v + step, 0) : 0; }
s32 between(s32 v, s32 most) { return std::clamp(v, -most, most); }
// One of four buttons, 1 to 4; 10 while it stays down, so that each press counts once
u32 choice(bool before) {
    if (before) return r32(Held) & AnyChoice ? 10 : 0;
    const u32 p = r32(Pressed); return p & TopOne ? 4 : p & LowOne ? 2 : p & RightOne ? 1 : p & LeftOne ? 3 : 0;
}
}

// ---- Wash the Moliere: dirt shows up at one of four places, the player goes there with one of four buttons and holds the hose on it
namespace wash {
namespace {
constexpr u32 Code = at(0x8009d938, 0x8009dcb8), Title = Code + 0x10, PressStart = Code + 0x24, TimeOver = Code + 0x38, MoliereIs = Code + 0x44, Clean0 = Code + 0x54, Clean25 = Code + 0x60, Clean50 = Code + 0x6c, Clean75 = Code + 0x78, Clean100 = Code + 0x84,
              WellDone = Code + 0x90, Restart = Code + 0x9c, TryAgain = Code + 0xb8;
constexpr u32 State = Code + 0x1368, Here = Code + 0x1370, Chosen = Code + 0x137c, Goal = Code + 0x1380, Decoy = Code + 0x138c, Washed = Code + 0x138e, Time = Code + 0x1390, Spray = Code + 0x1394, Clock = Code + 0x1396;     // Here and Goal: x and y
enum States : u8 { Waits = 1, Plays, OutOfTime, OutOfTimeToo, Result };
constexpr u32 PLACE = 0, TIMER = 4, DISTANCE = 8, NEXT_DIRT = 0x0c, WOBBLE = 0x10, DOES = 0x14, AT = 0x18, PAUSE = 0x1c;     // the player's scratch words. PLACE: where the dirt is; 4 more: gone, 8 more: something else is there
enum Does : u32 { Rests, GoesNear, GoesBack, Washes };
constexpr s32 Far = 190, Near = 50, GameTime = 1529; constexpr u32 Drops = 0x3c;
constexpr u32 STATE_ = 4, STEPS = 8, SPLASH = 0x0c, SPEED_ = 0x10, WHICH = 0x14;       // of a place, after its number
enum PlaceStates : u32 { Hidden, Comes, Stays, Leaves, IsWashed }; enum Which : u32 { SomethingElse = 1, Dirt = 2 };
constexpr s32 DirtOut = -0x39800, DirtIn = -0xa000, OtherOut = -0x64000, OtherIn = -0x34800;
constexpr u32 DirtModel = 26, OtherModel = 32;

// Spray (a particle)
void spray_update(u32 p) {
    using namespace particles;
    if (r16(p + particles::FLAGS) & Fresh) {
        const s32 aside = (random(120) - 55) * Unit, now = half(Spray);
        w16(p + particles::OPACITY, 180); w16(p + particles::SIZE, 204); w32(p + OWN_A, u32(-aside)); add_word(p + particles::PLACE, aside); w32(p + OWN_B, u32(now));
        add_word(p + particles::PLACE + 4, random(40) * -Unit - 0x5000); add_half(p + LIFE, random(now == 3 ? 8 : 2) + 4);
        add_word(p + particles::PLACE + 8, now == 3 ? (random(70) - 30) * -Unit - 0x3c00 : (random(70) - 35) * -Unit); w32(p + particles::SPEED + 8, 0x333);
    }
    if (half(p + particles::SIZE) < 1024) add_half(p + particles::SIZE, 204);
    add_half(p + particles::SIZE, 40); const s32 aside = number(p + OWN_A) + 1; w32(p + OWN_A, u32(aside));
    const bool hits = r32(p + OWN_B) == 3; add_half(p + particles::OPACITY, hits ? -8 : -4); add_word(p + particles::SPEED + 8, -204); w32(p + particles::SPEED, u32(hits ? aside / 32 : -aside / 64));
    if (number(p + particles::PLACE + 8) < 25 * Unit) w32(p + particles::PLACE + 8, u32(25 * Unit));
    if (r16(p + particles::OPACITY) < 10) w16(p + particles::OPACITY, 3);
    if (half(p + LIFE) == 3) { const u32 file = guest(find_file, 0x1000008); w32(p + particles::FILE_, file); w16(p + TEXTURE, guest(texture_index, file, 0x5000026)); }
}

void place_update(u32 e, u32 body) {
    const u32 s = r32(e + SCRATCH), player = r32(r32(e + OWNER) + SCRATCH);
    if (just_made(e)) { w32(s + STATE_, Hidden); w32(s + STEPS, 0); w32(s + SPEED_, 0); w32(s + WHICH, 0); }
    const bool dirt = r32(s + WHICH) == Dirt; auto gone = [&] { w32(s + STATE_, Leaves); if (number(player + PLACE) < 5) add_word(player + PLACE, 4); };
    switch (r32(s + STATE_)) {
    case Comes: { const s32 z = number(body + 8); if (z < (dirt ? DirtIn : OtherIn)) w32(body + 8, u32(z + number(s + SPEED_) * Unit)); else { w32(body + 8, u32(dirt ? DirtIn : OtherIn)); w32(s + STATE_, Stays); } break; }
    case Stays: {
        const s32 left = number(s + STEPS); w32(s + STEPS, u32(left - 1)); if (left < 0) gone();
        if (r32(player + DOES) == Washes && r32(player + AT) == r32(s)) { if (dirt) { add_half(Washed, 1); add_half(body + HEADING, 20); } w32(s + STATE_, IsWashed); w32(player + TIMER, 18); w32(s + STEPS, 18); }
        break;
    }
    case Leaves: {
        const s32 out = dirt ? DirtOut : OtherOut; if (dirt) add_half(body + HEADING, 120);
        if (number(body + 8) > out) add_word(body + 8, number(s + SPEED_) * -Unit);
        if (number(body + 8) < out) w32(s + STATE_, Hidden);
        if (r32(s + STATE_) == Hidden) { show_model(body, model_of(DirtModel, r8(e + CLASS))); w32(body + 8, u32(DirtOut)); }
        break;
    }
    case IsWashed: {
        if (dirt) add_half(body + HEADING, 120);
        const s32 left = number(s + STEPS); w32(s + SPLASH, 5); w32(s + STEPS, u32(left - 1)); if (left < 1) { gone(); w32(player + TIMER, 20); w16(Decoy, 0); }
        break;
    }
    }
    auto come = [&](u32 which) { w16(body + HEADING, 0); w32(s + STATE_, Comes); w32(s + SPEED_, 32); w32(s + WHICH, which); w32(s + STEPS, u32(16 - half(Washed) / 3)); };
    if (r32(player + PLACE) == r32(s) + 8 && r32(s + STATE_) == Hidden) {      // something else: the dirt is somewhere else at the same time
        const s32 other = random(4) + 1; w32(player + PLACE, u32(u32(other) == r32(s) ? 5 - other : other)); come(SomethingElse);
        show_model(body, model_of(OtherModel, r8(e + CLASS))); w32(body + 8, u32(OtherOut));
    }
    if (r32(player + PLACE) == r32(s) && r32(s + STATE_) == Hidden) { come(Dirt); w32(body + 8, u32(DirtOut)); }
}

void drops(u32 body, u32 kind) { call(particles_burst, {Drops, body, 0, kind, 0}); }
void play(u32 e) {
    const u32 body = r32(e + BODY), s = r32(e + SCRATCH);
    if (const s32 left = number(Time)) { w32(Time, u32(left - 1)); if (left == 1) { w8(State, OutOfTimeToo); w32(s + TIMER, 30); } }
    if (!r32(s + PAUSE)) {
        auto go = [&](u32 to, s32 x, s32 y) { w32(s + PAUSE, 40); w32(s + TIMER, 0xc800); w32(s + DOES, GoesNear); w32(s + AT, to); w32(Goal, u32(x * Unit)); w32(Goal + 4, u32(y * Unit)); };
        switch (half(Chosen)) { case 3: go(1, -200, 10); break; case 2: go(2, 0, -180); break; case 4: go(3, 0, 200); break; case 1: go(4, 200, 10); break; }
    } else add_word(s + PAUSE, -1);
    switch (number(s + DOES)) {
    case GoesNear: {
        const s32 to = number(s + DISTANCE) - 40; w32(s + DISTANCE, u32(to)); auto wash = [&] { w32(s + TIMER, 4); w32(s + DOES, Washes); };
        if ((r32(s + AT) == r32(s + PLACE) || number(s + AT) == half(Decoy)) && to < 60) wash();
        drops(body, 4); if (number(s + DISTANCE) < Near) { w32(s + DISTANCE, u32(Near)); wash(); }
        break;
    }
    case GoesBack: w16(Spray, 2); drops(body, 4); if (number(s + DISTANCE) <= Far) add_word(s + DISTANCE, 24); else { w32(s + DISTANCE, u32(Far)); w32(s + DOES, Rests); } break;
    case Washes: {
        w32(s + PAUSE, 10); w32(s + NEXT_DIRT, 15); if (number(s + DISTANCE) > 60) add_word(s + DISTANCE, 16);
        const s32 wobble = number(s + WOBBLE) - 5; w32(s + WOBBLE, u32(wobble < -28 ? wobble + 56 : wobble)); w16(Spray, 3);
        w32(body, r32(Here) + u32((math::magnitude(number(s + WOBBLE)) - 14) * -Unit)); drops(body, 5);
        add_word(s + TIMER, -1); if (number(s + TIMER) == -1) { w32(s + WOBBLE, 8); w32(s + DOES, GoesBack); w32(Goal, 0); w32(Goal + 4, 0); }
        break;
    }
    }
    if (number(s + PLACE) < 5 || number(s + PLACE) > 8) return;
    add_word(s + NEXT_DIRT, -1); if (number(s + NEXT_DIRT) != -1) return;
    const s32 next = random(4) + 1; w32(s + PLACE, u32(next == number(s + PLACE) - 4 ? 5 - next : next)); w16(Decoy, 0);
    if (half(Washed) > 4 && random(100) > 75) { w16(Decoy, r32(s + PLACE)); add_word(s + PLACE, 8); }
    w32(s + NEXT_DIRT, u32(30 - half(Washed)));
}

void update(u32 e) {
    const u32 body = r32(e + BODY), s = r32(e + SCRATCH); w32(Here, r32(body)); w32(Here + 4, r32(body + 4));
    if (just_made(e)) {
        w16(Washed, 0); w32(Time, u32(GameTime)); w16(Spray, 0); w16(Clock, 0); w16(body + HEADING, 0); w16(Points, 0); w16(PointsShown, 0);
        static constexpr s32 places[4][2] = {{-200, 10}, {0, -180}, {0, 200}, {200, 10}};
        for (u32 i = 0; i < 4; ++i) if (const u32 made = spawn(number(body) + places[i][0] * Unit, number(body + 4) + places[i][1] * Unit, number(body + 8) + DirtOut, DirtPlace, e)) w32(r32(made + SCRATCH), i + 1);
        for (u32 i = 0; i < 6; i += 2) w16(body + SCALE + i, 0x4cc);
        w8(State, Waits); w32(s + DISTANCE, u32(Far));
    }
    w16(Chosen, choice(r16(Chosen)));
    add_half(Clock, 1); const s32 now = half(Clock);
    w16(body + ROLL, u32(math::sine(now * 30) >> 4)); w16(body + PITCH, u32((math::sine(now * 70) >> 5) - 0x333)); w16(body + HEADING, u32((math::sine(now * 40) + math::sine(now * 50)) >> 5));
    w32(body + 8, u32((math::sine(now * 6) >> 7) + number(s + DISTANCE) * Unit));
    if (!r32(s + DOES)) drops(body, 3);
    // It swings towards the place it is sent to; the place itself does not change
    const s32 x = number(Here), goal_x = number(Goal);
    if (x != goal_x) { if (x > goal_x + 0x5000) add_word(body + SPEED, -0x4000); if (x < goal_x - 0x5000) add_word(body + SPEED, 0x4000); w32(body + SPEED, u32(towards_zero(number(body + SPEED), 0x2000))); }
    if (const s32 y = number(Here + 4), goal_y = number(Goal + 4); y != goal_y) {
        add_word(body + SPEED + 4, y > goal_y ? -0x4000 : 0x4000);
        if (number(body + SPEED + 4) > 0) add_word(body + SPEED + 4, -0x2000);
        if (number(body + SPEED + 4) < 0) add_word(body + SPEED + 4, 0x2000);
    }
    w32(body, r32(Here)); w32(body + 4, r32(Here + 4));
    if (!r32(s + DOES)) {
        add_word(s + WOBBLE, -3); if (number(s + WOBBLE) < -16) add_word(s + WOBBLE, 32);
        w32(body, r32(Here) + u32((math::magnitude(number(s + WOBBLE)) - 8) * -Unit));
    }
    auto back = [&] { const s32 d = number(s + DISTANCE); w32(s + DISTANCE, u32(d < Far ? d + 24 : Far)); };
    auto again = [&] { w16(Washed, 0); w16(Points, 0); w16(PointsShown, 0); w8(State, Waits); };
    switch (r8(State)) {
    case Waits:
        back(); w32(Time, u32(GameTime)); w16(Seconds, 50); w16(SecondsShown, 50); print(90, Title); print(100, PressStart);
        if (half(Chosen) == 2) { w16(Clock, 0); w32(s + PLACE, 7); w32(s + DISTANCE, u32(Far)); w32(s + NEXT_DIRT, 40); w16(Chosen, 0); w32(s + TIMER, 0); w32(s + DOES, Rests); w32(s + AT, 0); w32(s + PAUSE, 0); w8(State, Plays); }
        break;
    case Plays: play(e); break;
    case OutOfTime: case OutOfTimeToo:
        back(); w32(Goal, 0); w32(Goal + 4, 0); w32(s + DOES, Rests); print(80, TimeOver);
        add_word(s + TIMER, -1); if (number(s + TIMER) == -1) { w32(s + TIMER, 100); w8(State, Result); }
        break;
    case Result: {
        print(110, MoliereIs); const s32 washed = half(Washed);
        print(120, washed == 0 ? Clean0 : washed > 0 && washed < 6 ? Clean25 : washed > 5 && washed < 13 ? Clean50 : washed > 12 && washed < 18 ? Clean75 : Clean100);
        if (washed > 12) { print(150, WellDone); print(160, Restart); }
        else { print(160, TryAgain); add_word(s + TIMER, -1); if (number(s + TIMER) == -1) again(); }
        if (half(Chosen) == 2) again();
        break;
    }
    }
    if (number(Time) > 0) w16(Seconds, u32(number(Time) / Second));
    w16(Points, r16(Washed)); guest(hud_show_items, 0, 3);
}
}
}

// ---- Cookie Game: remember which of four cookies are asked for, and give them with the four buttons, one more each time
namespace cookies {
namespace {
constexpr u32 Code = at(0x8009d938, 0x8009dcb8), Title = Code + 0x10, INeed = Code + 0x1c, YourTurn = Code + 0x24, Wrong = Code + 0x30, StartAgain = Code + 0x38;
constexpr u32 JumpModels = Code + 0xf2c, Order = Code + 0x1000, Unused = Code + 0x1014, Asked = Code + 0x1016, Wanted = Code + 0x1018, Length = Code + 0x101a, Wish = Code + 0x101c, NumberA = Code + 0x101e, NumberB = Code + 0x1020, Clock = Code + 0x1022,
              Best = Code + 0x1024, Places = Code + 0x1028;       // Wanted: 1 to 4, 4 more when given right, 12 more when wrong. NumberA and NumberB: written, never read
constexpr s32 OrderLength = 19;
enum WishStates : u32 { Nothing, Forget, Changes = 6, Appears, Fades };
constexpr u32 AT = 0, TIMER = 4, SHOWN = 8, PART = 0x0c, REPLY = 0x10, GIVEN = 0x14;   // the player's scratch words
enum Parts_ : u32 { AsksSoon = 1, Asks, Waits, Starts, StartsToo, Asked_, WasWrong, Gives, Given, Judges };

// A cookie that jumps to the one who asked
void jump_update(u32 e, u32 body) {
    const u32 s = r32(e + SCRATCH), player = r32(r32(e + OWNER) + SCRATCH); enum { Gone, Waiting, Off, InAir };
    if (just_made(e)) { w32(s + 4, 3); w32(s, Waiting); show_model(body, model_of(u32(half(JumpModels + r32(player + GIVEN) * 2)), r8(e + CLASS))); }
    auto over = [&] { add_word(s + 4, -1); return number(s + 4) == -1; };
    if (r32(s) == Waiting && over()) w32(s, Off);
    if (r32(s) == Off) { w32(body + SPEED, u32(-22 * Unit)); w32(body + SPEED + 8, u32(20 * Unit)); w32(s, InAir); w32(s + 4, 13); }
    if (r32(s) == InAir) { add_word(body + SPEED + 8, -0xccc); if (over()) { w32(s, Gone); w32(body + SPEED, 0); w32(body + SPEED + 8, 0); w16(body + HEALTH, 4); w32(e, r32(e) | Finished); } }
}
// The picture of the wanted cookie: it fades in and out, and shows which one by a swapped texture
void wish_update(u32 e, u32 body) {
    constexpr u32 FROM = 0x60, TO = 0x62, Empty = 0x35; static constexpr u8 pictures[] = {0x31, 0x34, 0x32, 0x33};
    const u32 player = r32(r32(e + OWNER) + SCRATCH); if (just_made(e)) w16(body + OPACITY, 0);
    if (half(Wish) == Appears) { if (r16(body + OPACITY) < 160) add_half(body + OPACITY, 16); else w16(Wish, Nothing); }
    if (half(Wish) == Fades) { if (r16(body + OPACITY) > 16) add_half(body + OPACITY, -16); else { w16(body + OPACITY, 0); w16(Wish, Nothing); } }
    const s32 shown = number(player + SHOWN); if (half(Wish) != Changes || !shown || number(player + TIMER) < 6) { w16(body + TO, Empty); return; }
    w16(body + FROM, Empty); if (shown >= 1 && shown <= 4) w16(body + TO, pictures[shown - 1]);
}
void cookie_update(u32 e, u32 body) { if (just_made(e)) w16(body + HEADING, u32(-0x155)); }

void new_order() {
    w16(Length, 1); w16(SecondsShown, 0); w16(Seconds, 0);
    auto any = [] { return (random(OrderLength) + 1) / 5 + 1; };
    w8(Order, u32(any())); s32 met[5] = {};
    for (u32 i = 1; i < u32(OrderLength); ++i) {
        const s32 one = any(); w8(Order + i, u32(one)); if (i < 4 && one == byte(Order + i - 1)) w8(Order + i, u32(random(3) + 1));
        s32 often = 0; for (s32 which : {4, 2, 3, 1}) if (byte(Order + i) == which && s8(++met[which]) > 2) { met[which] -= 2; often = which; }
        if (often) { w8(Order, u32(random(3) + 1)); if (byte(Order + i) == often) w8(Order + i, u32(5 - often)); }       // it changes the first one: surely meant to change this one
    }
}

void update(u32 e) {
    const u32 body = r32(e + BODY), script = r32(e + SCRIPT), s = r32(e + SCRATCH); print(24, Title);
    if (r32(Held) & Circle) for (int i = 0; i < 10; ++i) guest(wait_for_screen, 0);     // slow motion, left from testing
    if (just_made(e)) {
        w16(body + HEADING, 0x155); w16(PointsShown, 0); w16(Points, 0); new_order(); w32(s + AT, 0); w32(s + SHOWN, 0); w32(s + TIMER, 20); w32(s + PART, Starts); w32(s + REPLY, 20); w32(s + GIVEN, 0);
        static constexpr s32 places[4][3] = {{-80, 100, 120}, {-10, 100, 100}, {-80, 60, 70}, {-150, 100, 105}}; const s32 x = number(body), y = number(body + 4), z = number(body + 8);
        for (u32 i = 0; i < 4; ++i) for (u32 k = 0; k < 3; ++k) w32(Places + i * 12 + k * 4, u32((k ? k == 1 ? y : z : x) + places[i][k] * Unit));
        w32(Places + 48, u32(x - 80 * Unit)); w32(Places + 52, u32(y + 100 * Unit)); w32(Places + 56, u32(z + 185 * Unit)); w16(NumberB, 5); w16(NumberA, 10); w16(Asked, 0);
        for (u32 i = 0; i < 4; ++i) { const u32 p = Places + 12 + i * 12; w32(r32(spawn(number(p), number(p + 4), number(p + 8), CookieA + i, e) + SCRATCH), i + 1); }
        spawn(number(body) - 150 * Unit, number(body + 4) - 130 * Unit, number(body + 8) + 80 * Unit, CookieWish, e); spawn(number(body) - 230 * Unit, number(body + 4) - 120 * Unit, number(body + 8), CookieE, e);
        w16(Clock, 0); w16(PointsShown, 0); w16(Points, 0); w16(Unused, 0); w16(SecondsShown, 0); w16(Seconds, 0);
    }
    add_half(Clock, 1); if (half(Wish) == Forget) { w16(Wish, Nothing); w32(s + SHOWN, 0); }
    auto over = [&] { const s32 left = number(s + TIMER); w32(s + TIMER, u32(left - 1)); return left < 0; };
    auto then = [&](u32 part, s32 steps) { w32(s + PART, part); w32(s + TIMER, u32(steps)); };
    auto want = [&] { const s32 one = byte(Order + r32(s + AT)); w16(Wanted, u32(one)); return one; };
    auto start_again = [&] { w16(Asked, 0); then(WasWrong, 30); new_order(); w16(Length, 1); w16(NumberB, 5); w16(NumberA, 10); };
    auto next = [&] { const s32 before = number(s + AT); w32(s + AT, u32(before > 18 ? 1 : before + 1)); };
    switch (r32(s + PART)) {
    case AsksSoon: w16(Wish, Appears); if (over()) { then(Asks, 10); w32(s + AT, 0); w32(s + SHOWN, 0); w16(Wanted, 0); } break;
    case Asks:
        print(70, INeed, 60); if (!over()) break;
        w32(s + TIMER, 15); next();
        if (r16(Asked) == r16(Length)) { w32(s + AT, 1); then(Asked_, 2); w16(Asked, 0); w16(Wish, Nothing); w32(s + SHOWN, 0); }
        else { w16(Wish, Changes); add_half(Asked, 1); w32(s + SHOWN, u32(byte(Order + r32(s + AT)))); }
        break;
    case Waits:
        print(70, YourTurn, 60);
        if (r32(Held) & AnyChoice) {                    // several at once: each counts, and spoils the one before
            auto give = [&](u32 button, u32 which) { if (r32(Held) & button) { w32(s + GIVEN, which); if (half(Wanted) == s32(which)) w16(Wanted, which + 4); else add_half(Wanted, 12); } };
            give(LeftOne, 3); give(RightOne, 1); give(TopOne, 4); give(LowOne, 2);
            then(Gives, 2); w32(s + SHOWN, u32(half(Wanted) - 4)); w32(script + WANTED, 0x4000018);
        }
        if (over()) start_again();
        break;
    case Starts: if (over()) then(StartsToo, 30); break;
    case StartsToo: if (over()) { then(AsksSoon, 8); w32(s + AT, 1); } break;
    case Asked_: if (over()) { w32(s + AT, 1); then(Waits, 80); w16(Wish, Fades); w32(s + SHOWN, u32(want())); } break;
    case WasWrong: print(140, Wrong); print(180, StartAgain); if (over()) then(Starts, 15); break;
    case Gives: print(70, YourTurn, 60); if (over()) { then(Given, 2); spawn(number(body) - 10, number(body + 4) - 40 * Unit, number(body + 8) + 100 * Unit, CookieJump, e); } break;
    case Given: if (over()) then(Judges, 16); break;
    case Judges:
        if (!over()) break;
        if (number(s + GIVEN) + 4 != half(Wanted)) { start_again(); break; }
        next(); add_half(Asked, 1); want(); then(Waits, 80); if (r16(Asked) != r16(Length)) break;
        w32(s + AT, 1); then(Starts, 20); w16(Length, u32(std::min(half(Length) + 1, OrderLength))); if (half(Best) < half(Length)) w16(Best, r16(Length)); w16(Asked, 0);
        break;
    }
}
}
}

// ---- A run along a row of squares: at a square with a button the runner stands still and is pushed out of the picture, unless that button is pressed in time
namespace run {
namespace {
constexpr u32 Code = at(0x8009d938, 0x8009dcb8), PressStart = Code + 0x10, Easy = Code + 0x24, Medium = Code + 0x30, Hard = Code + 0x40, GameOver = Code + 0x4c, WellDone = Code + 0x58, NextLevel = Code + 0x64;
constexpr u32 EasyRow = Code + 0xfb0, MediumRow = Code + 0x1024, HardRow = Code + 0x109c;
constexpr u32 Best = Code + 0x114c, RunnerX = Code + 0x1150, Pose = Code + 0x1152, Chosen = Code + 0x1156, Distance = Code + 0x1158, State = Code + 0x115c, Unused = Code + 0x115e, Shift = Code + 0x1160, Level = Code + 0x1162, JumpsTo = Code + 0x1164,
              Square = Code + 0x1166, Here = Code + 0x1168, FirstSeen = Code + 0x116a, NextSquare = Code + 0x116c, NextAt = Code + 0x116e;
enum States : u8 { Waits = 1, Runs, Lost, Won, Finish }; enum Poses : s32 { Running = 0, Jumping = 1, Stumbling = 5 };     // Stumbling: from 20 (hard: 12) down to 5
constexpr s32 EasyLevel = 2, MediumLevel = 3, HardLevel = 4, SquareWide = 20, Seen = 12;      // a level's number is its speed
constexpr u32 TIMER = 4, End = 5, NoneInSight = 12, Pictures = ButtonRunPictures;

u32 row() { switch (half(Level)) { case EasyLevel: return EasyRow; case MediumLevel: return MediumRow; case HardLevel: return HardRow; } return 0; }
void find_next() {
    if (half(NextAt) > half(Here)) return;
    w16(NextAt, u32(half(Here) + (byte(Pose) == Jumping)));
    if (const u32 squares = row()) { while (!r8(squares + u32(half(NextAt)))) add_half(NextAt, 1); w8(NextSquare, r8(squares + u32(half(NextAt)))); }
    if (half(NextAt) - half(FirstSeen) >= Seen) { w8(NextSquare, NoneInSight); w16(NextAt, 0); }
}
void play(u32 e) {
    const u32 s = r32(e + SCRATCH); guest(find_file, Pictures); add_word(Distance, half(Level));
    if (r8(Square) == End) { w32(s + TIMER, 50); w8(State, Won); return; }
    if (byte(Pose) == Running) w16(NextAt, 0);
    find_next();
    if (const s32 pose = byte(Pose); pose >= Stumbling) w8(Pose, u32(pose == Stumbling ? Running : pose - 1));
    if (byte(Pose) == Jumping) { if (half(Here) == half(JumpsTo)) { w8(Pose, Running); w16(NextAt, 0); } else add_half(RunnerX, 4); }
    find_next();
    const s32 chosen = byte(Chosen); auto right = [&] { return chosen >= 1 && chosen <= 4 && chosen == byte(NextSquare); };
    if (byte(Pose) == Running && chosen) {
        if (right()) { w8(Pose, Jumping); w16(JumpsTo, u32(half(NextAt) + 1)); }
        else if (chosen != 10) w8(Pose, half(Level) == HardLevel ? 12 : 20);
    }
    if (!r8(Square)) return;
    add_half(RunnerX, -half(Level)); if (half(RunnerX) < 30) { w8(State, Lost); w32(s + TIMER, 40); }
    if (right()) { w8(Pose, Jumping); w16(JumpsTo, u32(half(Here) + 1)); }
}
void sprite(s32 x, s32 y, u32 file, u32 picture) { call(draw_sprite, {FrontView, u32(x), u32(y), 2, file, picture, 0, 0x100, 0x100, 0xff808080}); }
void update(u32 e) {
    const u32 body = r32(e + BODY), s = r32(e + SCRATCH), file = guest(find_file, Pictures);
    if (just_made(e)) { w16(Unused, 0); w16(body + HEADING, 0xfc00); w32(s + TIMER, 30); w16(Level, u32(EasyLevel)); w32(s, 0); w8(State, Waits); }
    const s32 distance = number(Distance), first = s16(distance / SquareWide), here = (half(RunnerX) + distance - 51) / SquareWide;
    w16(FirstSeen, u32(first)); w16(Shift, u32(first * SquareWide - distance)); if (const u32 squares = row()) w8(Square, r8(squares + u32(s32(s16(here))))); w16(Here, u32(here));
    w8(Chosen, choice(r8(Chosen)));
    auto over = [&] { const s32 left = number(s + TIMER); if (left >= 0) w32(s + TIMER, u32(left - 1)); return left < 0; };
    s32 square = 0;
    switch (r8(State)) {
    case Waits:
        w16(RunnerX, 160); print(80, PressStart); if (half(Level) == EasyLevel) print(90, Easy); if (half(Level) == MediumLevel) print(90, Medium); if (half(Level) == HardLevel) print(90, Hard);
        if (r32(Held) & Circle) { w16(Best, 0); if (byte(Chosen) == 3) w16(Level, u32(EasyLevel)); if (byte(Chosen) == 4) w16(Level, u32(MediumLevel)); if (byte(Chosen) == 1) w16(Level, u32(HardLevel)); }
        if (byte(Chosen) == 2) { w16(NextAt, 0); w8(NextSquare, 0); w16(FirstSeen, 0); w32(Distance, 0); w8(Pose, Running); w16(Here, 0); w8(Chosen, 0); w16(body + PITCH, 0); w8(State, Runs); }
        break;
    case Runs: play(e); break;
    case Lost:
        print(90, GameOver); if (half(body + PITCH) < 0x400) add_half(body + PITCH, 61);
        if (over()) { w8(State, Waits); if (half(Best) < number(Distance)) w16(Best, r32(Distance)); w32(Distance, 0); }
        w8(Pose, Running); break;
    case Won: add_word(Distance, half(Level)); if (const u32 squares = row()) square = byte(squares + u32(half(FirstSeen))); if (square == s32(End)) { w8(State, Finish); w32(s + TIMER, 30); } break;
    case Finish:
        w8(Pose, Running); print(80, WellDone); print(90, NextLevel);
        if (over()) { w8(State, Waits); w32(Distance, 0); w16(FirstSeen, 0); w16(Best, 0); w16(Level, u32(std::min(half(Level) + 1, HardLevel))); }
        break;
    }
    static constexpr u32 next[] = {0, 0x500000e, 0x5000010, 0x5000012, 0x5000013}, plain[] = {0, 0x5000014, 0x5000015, 0x5000016, 0x5000017};
    s32 x = half(Shift) + 50;
    for (s32 i = 0; i < Seen; ++i, x += SquareWide) {
        const s32 n = i + half(FirstSeen); if (const u32 squares = row()) square = byte(squares + u32(n));
        if (square == s32(End)) break;
        if (square >= 1 && square <= 4) sprite(x, 50, file, n == half(NextAt) ? next[square] : plain[square]);
    }
    const s32 pose = byte(Pose); if (const u32 picture = pose == Running ? 0x500000f : pose == Jumping ? 0x5000019 : pose >= 4 ? 0x5000018 : 0) sprite(half(RunnerX) - 4, 46, file, picture);
}
}
}

// ---- Vinny's cards: sixteen lie face down, turn two of the same picture
namespace cards {
namespace {
constexpr u32 Text = at(0x8009e2ac, 0x8009e62c), PressStart = Text, TimeOver = Text + 0x14, Complete = Text + 0x28, ResetGame = Text + 0x34, WellDone = Text + 0x64, Wrong = Text + 0x70;
constexpr u32 Data = at(0x800a06e8, 0x800a0a68), Table = Data, Faces = Data + 0x28, FaceModels = Data + 0x50, Message = Data + 0x68, MessageColumn = Data + 0x6a, MessageRow = Data + 0x6b, State = Data + 0x6c, KeptX = Data + 0x6e, KeptY = Data + 0x70, Pairs = Data + 0x72,
              Time = Data + 0x74, PoolA = Data + 0x8a, PoolB = Data + 0x9c, Dice = Data + 0x8c;      // Table: four columns of four {picture, face up}. The pools start at 1
enum Messages : s32 { NoMessage, Playing, TurnUp, WrongPair, RightPair, TurnDown, TakeAway };
enum States : s32 { StartsAgain, Deals, Waits, Plays, OutOfTime, Resets, Finished_, CoversAll = 8 };
constexpr u32 card(s32 column, s32 row) { return Table + u32(column * 8 + row * 2); }
constexpr u32 PART = 0, TIMER = 4, MOVES = 8, STEPS = 0x0c, FIRST = 0x10, OTHER = 0x14;        // the player's scratch words
constexpr s32 GameTime = 1829, TurnSpeed = 0x13e;

void card_update(u32 e, u32 body) {
    constexpr u32 WAIT = 0, FACE = 4, COLUMN = 8, ROW = 0x0c, SHOWS = 0x10, DOES = 0x14, FROM = 0x60, TO = 0x62; enum { Rests, OpensUp, Closes, IsOpen };
    const u32 s = r32(e + SCRATCH);
    if (just_made(e)) { show_model(body, model_of(u32(half(FaceModels + r32(s + SHOWS) * 2)), r8(e + CLASS))); w16(body + FROM, 0x39); w32(s + WAIT, 160); w32(s + FACE, 3); w32(s + DOES, Rests); w16(body + TO, 0x3b); }
    // Its face is a texture with frames: FACE counts down to the open one or the closed one
    auto step = [&] { const s32 left = number(s + WAIT); w32(s + WAIT, u32(left - 1)); if (left >= 0) return false; w32(s + WAIT, 4); add_word(s + FACE, -1); return true; };
    auto show = [&] { w16(body + TO, r16(Faces + r32(s + FACE) * 4)); };
    const u32 mine = card(number(s + COLUMN), number(s + ROW));
    switch (r32(s + DOES)) {
    case OpensUp: if (step()) { if (number(s + FACE) < 6) { w32(s + FACE, 5); w32(s + DOES, IsOpen); } show(); } break;
    case Closes: if (step()) { if (number(s + FACE) < 2) w32(s + FACE, 1); show(); } break;
    case IsOpen: if (half(Message) == WrongPair) { w32(s + DOES, Closes); w8(mine + 1, 0); } if (half(Message) == RightPair) w32(s + DOES, Rests); break;
    }
    auto told = [&](s32 what) { return half(Message) == what && byte(MessageColumn) == number(s + COLUMN) && byte(MessageRow) == number(s + ROW); };
    if (told(TurnUp)) { w16(Message, Playing); w32(s + DOES, OpensUp); w32(s + WAIT, 3); w32(s + FACE, 9); }
    if (told(TurnDown)) { w16(Message, Playing); w32(s + DOES, Closes); w32(s + WAIT, 3); w32(s + FACE, 5); }
    if (!r8(mine + 1) && r32(s + DOES) != Closes) { w32(s + WAIT, 3); w32(s + DOES, Closes); w32(s + FACE, 5); }
    if (half(Message) == TakeAway) w32(e, r32(e) | entities::Finished);
}

void shuffle() {
    for (u32 i = 1; i < 10; ++i) { w16(PoolA + i * 2, i); w16(PoolB + i * 2, i); }
    for (s32 row = 0; row < 4; ++row) for (s32 column = 0; column < 4; ++column) {
        s32 at_ = random(8) + 1, picture = 0;
        while (!picture) {
            picture = half(PoolA + u32(at_) * 2); w16(PoolA + u32(at_) * 2, 0); if (!picture) { picture = half(PoolB + u32(at_) * 2); w16(PoolB + u32(at_) * 2, 0); }
            at_ += random(7) + 1; if (at_ > 8) at_ -= 8;
        }
        w8(card(column, row), u32(picture)); w8(card(column, row) + 1, 1);
    }
}
void deal(u32 e) {
    for (s32 row = 0; row < 4; ++row) for (s32 column = 0; column < 4; ++column) {
        const u32 s = r32(spawn((column * 262 - 396) * Unit, (250 - row * 254) * Unit, 10 * Unit, Card, e) + SCRATCH), c = card(column, row);
        w32(s + 8, u32(column)); w32(s + 0x0c, u32(row)); w32(s + 0x10, u32(byte(c))); w8(c + 1, 1);
    }
}

s32 wrapped(s32 angle) { return s32(u32(angle) << 20) >> 20; }
void walk(u32 e) {
    constexpr u32 Run = 0x4000008, RunToo = 0x4000009, TurnsCard = 0x4000011, StopRunning = 0x4000036;
    const u32 body = r32(e + BODY), s = r32(e + SCRATCH), script = r32(e + SCRIPT);
    const s32 column = s16((number(body) >> 10) + 500) / 230, row = 4 - s16((number(body + 4) >> 10) + 760) / 230, stick_x = r32(s + PART) == 4 ? 0 : half(Sticks), stick_y = half(Sticks + 2);
    s32 x = 0, y = 0; if (stick_x > 16) x = s16(column) != 3; if (stick_x < -16 && u16(column)) x = -1; if (stick_y > 16) y = u16(row) != 0; if (stick_y < -16 && s16(row) != 3) y = -1;
    auto turn_back = [&] { w16(body + TURN, u32(between(wrapped(-half(body + HEADING)), TurnSpeed))); };
    if (!r32(s + MOVES)) {
        if (number(s + STEPS) < 0) turn_back();
        if (x || y) { w16(KeptX, u32(x)); w16(KeptY, u32(y)); w32(s + STEPS, 100); }
        else { y = half(KeptY); x = half(KeptX); if (!x && !y && r32(script + NOW) != RunToo && r32(script + NOW) != TurnsCard) { w32(script + WANTED, StopRunning); guest(request_animation, e, 1); } }
        if (x || y) {
            const s32 turn = between(wrapped(math::angle_of(x, y) + 0x800 - half(body + HEADING)), TurnSpeed); w16(body + TURN, u32(turn));
            if (!turn) { w32(s + MOVES, 1); w32(s + STEPS, x && y ? 17 : 12); if (r32(script + WANTED) != Run) { w32(script + WANTED, Run); guest(set_animation, e, 1, 1, 4); } }
        }
    }
    if (r32(s + MOVES) == 1) {
        const s32 heading = half(body + HEADING); add_word(body, math::sine(heading) * -5); add_word(body + 4, math::cosine(heading) * -5); w16(KeptY, 0); w16(KeptX, 0); add_word(s + STEPS, -1);
        if (number(s + STEPS) == -1) {
            w32(s + MOVES, 0);
            if (!x && !y && r32(script + NOW) != RunToo) {      // stands still: exactly in the middle of a card
                static constexpr s32 xs[] = {-0x5d800, -0x20000, 0x20000, 0x5d800}, ys[] = {0x54400, 0x13400, -0x2a800, -0x69000};
                if (const s32 c = s16(column); c >= 0 && c < 4) w32(body, u32(xs[c]));
                if (const s32 r = s16(row); r >= 0 && r < 4) w32(body + 4, u32(ys[r]));
                w32(script + WANTED, StopRunning); guest(request_animation, e, 1);
            }
        }
    }
    auto open = [&](u32 to) -> bool {
        if (r32(s + MOVES) || !(r32(Pressed) & LowOne)) return false;
        const u32 c = card(s16(column), s16(row)); if (r8(c + 1)) return false;
        w16(Message, TurnUp); w8(MessageColumn, u32(column)); w8(MessageRow, u32(row)); w8(c + 1, 1); w32(s + to, u32(byte(c))); w32(script + WANTED, TurnsCard); return true;
    };
    auto over = [&] { const s32 left = number(s + TIMER); w32(s + TIMER, u32(left - 1)); return left < 1; };
    switch (r32(s + PART)) {
    case 1: if (open(FIRST)) w32(s + PART, 2); break;
    case 2: if (open(OTHER)) { w32(s + TIMER, 30); w32(s + PART, 3); add_half(Pairs, 1); } break;
    case 3: turn_back(); if (over()) { const bool same = r32(s + FIRST) == r32(s + OTHER); if (same) w16(Message, RightPair); w32(s + TIMER, 10); w32(s + PART, same ? 5 : 6); } break;
    case 5: {
        if (!over()) { print(120, WellDone); break; }
        w32(s + PART, 1); s32 up = 0; for (s32 r = 0; r < 4; ++r) for (s32 c = 0; c < 4; ++c) up += byte(card(c, r) + 1);
        if (up == 16) { w32(s + PART, 4); w8(State, Finished_); w32(s + TIMER, 100); }
        break;
    }
    case 6: if (!over()) print(120, Wrong); else { w32(s + PART, 1); w16(Message, WrongPair); } break;
    }
}
void update(u32 e) {
    const u32 s = r32(e + SCRATCH); if (just_made(e)) { w8(State, Deals); w16(Pairs, 0); add_word(r32(e + BODY) + 4, 80 * Unit); }
    auto over = [&] { const s32 left = number(s + TIMER); w32(s + TIMER, u32(left - 1)); return left < 0; }; auto reset = [&] { w8(State, Resets); w32(s + TIMER, 10); };
    switch (byte(State)) {
    case StartsAgain: w8(State, Waits); break;
    case Deals: w16(Time, u32(GameTime)); w16(SecondsShown, 60); w16(Seconds, 60); w8(State, Waits); shuffle(); deal(e); w16(Message, NoMessage); w32(s + MOVES, 0); break;
    case Waits: w16(Dice, u32(random(42))); print(80, PressStart); if (r32(Pressed) & LowOne) { w8(State, CoversAll); w16(Message, Playing); w32(s + PART, 1); w32(s + TIMER, 5); w32(s + MOVES, 0); } break;
    case Plays: add_half(Time, -1); walk(e); if (!r16(Time)) { w8(State, OutOfTime); w32(s + TIMER, 100); } break;
    case OutOfTime: if (over()) reset(); else print(90, TimeOver); walk(e); break;
    case Resets: if (over()) w8(State, Deals); walk(e); w16(Message, TakeAway); break;
    case Finished_: if (over()) reset(); else { print(80, Complete); print(90, ResetGame); } walk(e); break;
    case CoversAll: {                                   // turns one column after the other face down
        if (!over()) break;
        s32 column = 0; while (column < 5 && !r8(card(column, 0) + 1)) ++column;       // one column too many; the eight bytes behind the table are not used
        if (column < 5) { for (s32 row = 0; row < 4; ++row) w8(card(column, row) + 1, 0); w32(s + TIMER, 6); } else { w8(State, Plays); w16(Message, Playing); w32(s + PART, 1); }
        break;
    }
    }
    w16(SecondsShown, u32(half(Time) / Second)); guest(hud_show_items, 0, 1);
}
}
}

// ---- Audrey's engine: gears of three sizes go on pegs until the last one turns
namespace gears {
namespace {
constexpr u32 Code = at(0x8009d938, 0x8009dcb8), HaveTime = Code + 0x10, BeforeStart = Code + 0x24, PressStart = Code + 0x44, Starting = Code + 0x58, InFive = Code + 0x6c, StandBack = Code + 0x7c, Wrong = Code + 0x98, StartAgain = Code + 0xa0, DoneAudrey = Code + 0xac,
              Works = Code + 0xc0;
constexpr u32 Sizes = Code + 0x20c8, SIZE_BYTES = 4, LEFT = 2;  // for each size, 0 for the empty hand: s16 kind whose model it is, how many are left beside the engine
// Pegs, 12 bytes each, from 1: s16 x, s16 height, then the size of the gear on it (0: none), which way it turns, how many teeth it is turned by, its angle (in twelfths of a unit), whether its gear is fixed
constexpr u32 Pegs = Code + 0x20e8, PegsAtStart = Code + 0x21e0, PEG_BYTES = 12, HIGH = 2, ON_IT = 4, WAY = 5, TEETH = 6, ANGLE = 8, FIXED = 0x0a; constexpr s32 PegCount = 20;
constexpr u32 Time = Code + 0x21d8, LastPeg = Code + 0x22f8, Clears = Code + 0x22fa, Links = Code + 0x2300, HandTurn = Code + 0x2396, Home = Code + 0x2398, PegsMade = Code + 0x23a4, AllTurn = Code + 0x23a6, OffsetX = Code + 0x23a8, OffsetY = Code + 0x23ac,
              OffsetZ = Code + 0x23b0, FirstPeg = Code + 0x23b4, State = Code + 0x23b6;       // Links: pairs of pegs close to each other, 3 bytes: peg, peg, the sizes two gears must have together to touch
enum States : s32 { Prepares = 1, Waits, Starts, Checks, Plays, Nothing, ClearsAll = 7, Turns };
constexpr u32 IN_HAND = 0, TIMER = 4, HAND_NUMBER = 0x0c, PEG = 0x10;   // the player's scratch words
constexpr u32 SIZE_ = 0, PLACE = 4, NUMBER_ = 8; enum Place : u32 { Beside = 2, OnPeg = 3 };          // a gear's
constexpr u32 EmptyHand = 49, FullHand = 50; constexpr s32 GearThick = 14 * Unit, GameTime = 929; constexpr s32 tooth[] = {0, 4096 / 6, 4096 / 9, 4096 / 12}, turn[] = {0, 0x66, 0x44, 0x33};
constexpr u32 peg(s32 i) { return Pegs + u32(i) * PEG_BYTES; }
constexpr u32 left(s32 size) { return Sizes + u32(size) * SIZE_BYTES + LEFT; }
bool real(s32 size) { return size >= 1 && size <= 3; }
void hand(u32 body, u32 kind) { show_model(body, model_of(kind)); }

// The gear in the hand, far below the picture. A kind of object the game describes and never makes
void held_update(u32 e, u32 body) {
    const u32 s = r32(e + SCRATCH), player = r32(r32(e + OWNER) + SCRATCH), at_ = r32(r32(e + OWNER) + BODY);
    if (r32(player + IN_HAND) != r32(s)) { w32(s, r32(player + IN_HAND)); show_model(body, model_of(u32(half(Sizes + r32(s) * SIZE_BYTES)))); if (r32(s)) { w16(body + ROLL, r32(player + PEG)); w32(player + PEG, 0); } }
    w32(body, r32(at_)); w32(body + 4, r32(at_ + 4) + 15 * Unit); w16(body + PITCH, 0); w32(body + 8, u32(-500 * Unit)); w16(HandTurn, r16(body + ROLL));
}
void peg_update(u32 e, u32 body) {
    if (just_made(e)) {
        const s32 n = half(PegsMade); const u32 p = PegsAtStart + u32(n) * PEG_BYTES, placed = r32(e + PLACED);
        w16(p, u32(number(body) >> 10)); w16(p + HIGH, u32(number(body + 8) >> 10)); w16(p + ANGLE, r16(placed + VALUE_A)); w8(p + FIXED, r8(placed + VALUE_B)); w8(p + TEETH, u32(random(10))); w8(p + ON_IT, r8(placed + WHAT));
        if (r16(placed + VALUE_D) == 1) w16(FirstPeg, u32(n)); if (r16(placed + VALUE_D) == 2) w16(LastPeg, u32(n)); w16(PegsMade, u32(n + 1));
    }
    if (r32(r32(e + SCRATCH)) != 5) return;
    add_half(body + ROLL, 64); w32(body + 4, r32(Home + 4) - 60 * Unit); w32(body, r32(Home) + u32(half(peg(4)) * Unit)); w32(body + 8, r32(Home + 8) + u32(half(peg(4) + HIGH) * Unit));
}
void gear_update(u32 e, u32 body) {
    const u32 s = r32(e + SCRATCH), player = r32(r32(e + OWNER) + SCRATCH), hand_ = r32(r32(e + OWNER) + BODY); if (r16(Clears)) { w32(e, r32(e) | entities::Finished); return; }
    const s32 size = number(s + SIZE_), n = byte(s + NUMBER_);
    if (just_made(e)) {
        show_model(body, model_of(u32(half(Sizes + u32(size) * SIZE_BYTES)), r8(e + CLASS)));
        if (r32(s + PLACE) == Beside) w16(body + PITCH, 0x400); else if (const s32 on = byte(peg(n) + ON_IT); real(on)) add_half(body + ROLL, byte(peg(n) + TEETH) * tooth[on]);
    }
    if (r32(s + PLACE) != Beside) {
        if (r8(AllTurn) && real(size)) add_half(body + ROLL, (n == half(FirstPeg) ? 1 : byte(peg(n) + WAY)) * -turn[size]);
        if (number(player + PEG) == n) { w32(s + PLACE, Beside); w32(player + PEG, 0); const u32 last = u32(byte(left(size)) + 1); w32(s + NUMBER_, last); w32(player + HAND_NUMBER, last); }     // taken off its peg
        return;
    }
    if (number(player + IN_HAND) != size || r32(player + HAND_NUMBER) != r32(s + NUMBER_)) {       // back to its pile
        if (half(body + PITCH) < 0x400) add_half(body + PITCH, 0x100);
        const s32 x = size == 1 ? number(Home) - 100 * Unit : size == 2 ? number(Home) + 20 * Unit : size == 3 ? number(Home) + 130 * Unit : 0, z = number(Home + 8) + (number(s + NUMBER_) - 1) * GearThick;
        w32(body + 4, r32(Home + 4) - 55 * Unit); if (number(body + 8) > z) w32(body + 8, u32(std::max(number(body + 8) - 15 * Unit, z)));
        if (number(body) > x) w32(body, u32(std::max(number(body) - 15 * Unit, x))); if (number(body) < x) w32(body, u32(std::min(number(body) + 15 * Unit, x)));
        return;
    }
    w32(body, r32(hand_) + r32(OffsetX) * Unit); w32(body + 4, r32(hand_ + 4) + 15 * Unit); w32(body + 8, r32(hand_ + 8) + (20 - r32(OffsetZ)) * Unit);
    for (u32 offset : {OffsetZ, OffsetX}) w32(offset, u32(towards_zero(number(offset), 14)));
    w16(HandTurn, r16(body + ROLL)); if (half(body + PITCH) > 0) add_half(body + PITCH, -0x100);
    if (!r32(player + PEG)) return;
    const s32 on = byte(player + PEG); const u32 p = peg(on); w32(body + 4, 30 * Unit); w32(body, u32(half(p) * Unit)); w32(body + 8, u32(half(p + HIGH) * Unit)); w32(s + NUMBER_, r32(player + PEG)); w32(player + IN_HAND, 0); w32(player + PEG, 0); w32(player + HAND_NUMBER, 0); w32(s + PLACE, OnPeg);
    if (!real(size)) return;
    const s32 angle = half(p + ANGLE) * 12; w8(p + TEETH, u32((half(body + ROLL) + angle) / tooth[size])); w16(body + ROLL, u32(byte(p + TEETH) * tooth[size] - angle));        // to the nearest tooth
}

s32 distance(s32 a, s32 b) {                            // between two pegs; the vector unit takes 16 bits of each side
    const s32 x = s16(half(peg(a)) - half(peg(b))), z = s16(half(peg(a) + HIGH) - half(peg(b) + HIGH)), d = s32(u32(x * x) + u32(z * z)); return d > 0 ? math::square_root(d) : 0;
}
void link() {
    s32 k = 1;
    for (s32 a = 1; a < half(PegsMade) + 1; ++a) for (s32 b = a; b < half(PegsMade) + 1; ++b) {
        if (a == b) continue;
        const s32 d = distance(a, b); auto within = [&](s32 from, s32 count) { return u16(d - from) < count; };
        const u32 sizes = within(37, 17) ? 2 : within(53, 16) ? 3 : within(63, 20) ? 4 : within(74, 20) ? 5 : within(87, 20) ? 6 : 0;
        if (sizes) { const u32 l = Links + u32(k++ * 3); w8(l, u32(a)); w8(l + 1, u32(b)); w8(l + 2, sizes); }
    }
}
void start(u32 e, u32 body) {
    for (u32 i = 0; i < u32(PegCount) * PEG_BYTES; ++i) if (i % PEG_BYTES != 11) w8(Pegs + i, r8(PegsAtStart + i));
    auto made = [&](u32 gear, s32 size, u32 place, s32 n) { const u32 s = r32(gear + SCRATCH); w32(s + SIZE_, u32(size)); w32(s + PLACE, place); w32(s + NUMBER_, u32(n)); return r32(gear + BODY); };
    static constexpr s32 piles[4][2] = {{0, 0}, {-60, 55}, {20, 125}, {110, 125}};
    for (s32 size = 1; size < 4; ++size) for (s32 i = 1; i <= byte(left(size)); ++i) {
        const s32 x = random(20) + piles[size][0], y = random(20) + piles[size][1];
        const u32 b = made(spawn(number(body) + x * Unit, number(body + 4) - y * Unit, number(Home + 8) + (i - 1) * GearThick, Gear, e), size, Beside, i); w16(b + ROLL, u32(random(4096)));
    }
    for (s32 i = 1; i < half(PegsMade) + 1; ++i) if (r8(peg(i) + ON_IT)) { const u32 gear = spawn(half(peg(i)) * Unit, 30 * Unit, half(peg(i) + HIGH) * Unit, Gear, e), b = made(gear, byte(peg(i) + ON_IT), OnPeg, i); w16(b + ROLL, u32(half(peg(i) + ANGLE) * -12)); }
}
// Which way every gear turns, from the first one on. Two that touch must turn against each other; if not, everything is stuck.
void turn_all() {
    for (s32 i = 1; i < PegCount; ++i) w8(peg(i) + WAY, 0);
    w8(peg(half(FirstPeg)) + WAY, 1); w8(AllTurn, 1);
    auto pass = [](s32 from, s32 to, s32 sizes) {
        if (byte(peg(from) + ON_IT) + byte(peg(to) + ON_IT) != sizes) return;
        const s32 way = byte(peg(from) + WAY), now = byte(peg(to) + WAY); if (!way) return;
        if ((now == -1 && way == -1) || (now == 1 && way == 1)) w8(AllTurn, 0);
        w8(peg(to) + WAY, u32(-way));
    };
    for (int round = 1; round < 9; ++round) { u32 l = Links; do { pass(byte(l), byte(l + 1), byte(l + 2)); pass(byte(l + 1), byte(l), byte(l + 2)); l += 3; } while (r8(l + 2)); }
}

void play(u32 e) {
    const s32 stick_x = half(Sticks), stick_y = half(Sticks + 2); const u32 body = r32(e + BODY), s = r32(e + SCRATCH);
    auto drive = [&](u32 speed, s32 stick) { s32 v = towards_zero(between(number(speed) + stick * 24, 16 * Unit), 400); if (!stick) v = towards_zero(v, 500); w32(speed, u32(v)); };
    drive(body + SPEED, stick_x); drive(body + SPEED + 8, stick_y);
    if ((number(body + 8) + 20 * Unit) >> 10 < 5) w32(body + 8, u32(-15 * Unit));
    if (number(body) >> 10 < -220) w32(body, u32(-220 * Unit));
    if (number(body) >> 10 > 230) w32(body, u32(230 * Unit));
    if (!(r32(Pressed) & LowOne)) return;
    const s32 from_home = (number(body) - number(Home)) >> 10, held = number(s + IN_HAND);
    if (const s32 high = (number(body + 8) - number(Home + 8) + 20 * Unit) >> 10; high < 120) {      // at the piles beside the engine
        if (held) { hand(body, EmptyHand); w8(left(held), u32(r8(left(held)) + 1)); w32(s + IN_HAND, 0); return; }
        const s32 size = from_home > 80 ? 3 : from_home < -25 ? 1 : 2, many = byte(left(size)); if (!many) return;
        static constexpr s32 piles[] = {0, -65, 50, 150};
        w32(s + IN_HAND, u32(size)); w32(OffsetZ, u32(high - many * 14)); w32(OffsetX, u32(((number(Home) + piles[size] * Unit) >> 10) - from_home)); w32(s + HAND_NUMBER, u32(many)); w8(left(size), u32(many - 1)); hand(body, FullHand); return;
    }
    const s32 x = number(body) >> 10, z = (number(body + 8) + 20 * Unit) >> 10;
    auto near = [&](s32 i) { const s32 px = half(peg(i)), pz = half(peg(i) + HIGH); return pz && px - 24 < x && x < px + 24 && pz - 24 < z && z < pz + 24; };
    if (!held) for (s32 i = 1; i < PegCount; ++i) if (near(i) && r8(peg(i) + ON_IT) && !r8(peg(i) + FIXED)) { w32(s + IN_HAND, u32(byte(peg(i) + ON_IT))); w32(s + PEG, u32(i)); w8(peg(i) + ON_IT, 0); hand(body, FullHand); return; }
    for (s32 i = 1; i < PegCount; ++i) if (near(i) && !r8(peg(i) + ON_IT)) {
        for (u32 l = Links; l < Links + 60; l += 3) if (const s32 a = byte(l), b = byte(l + 1); (a == i || b == i) && byte(l + 2) < byte(peg(a) + ON_IT) + byte(peg(b) + ON_IT) + held) return;    // too big for its neighbour
        w8(peg(i) + ON_IT, u32(held)); w32(s + PEG, u32(i)); hand(body, EmptyHand); return;
    }
}
void update(u32 e) {
    const u32 body = r32(e + BODY), s = r32(e + SCRATCH); guest(find_file, GearsModels);
    auto to_board = [&] { w32(body, r32(Home) + u32(50 * Unit)); w32(body + 4, r32(Home + 4) - 120 * Unit); w32(body + 8, r32(Home + 8) + 160 * Unit); };
    if (just_made(e)) { w32(OffsetX, 0); w32(OffsetY, 0); w32(OffsetZ, 0); w16(State, Prepares); for (u32 i = 0; i < 12; i += 4) w32(Home + i, r32(body + i)); to_board(); hand(body, EmptyHand); link(); }
    // The hand comes forward over the engine and goes back over the piles
    if ((number(body + 8) + 20 * Unit) >> 10 < 70) { if (number(body + 4) >> 10 >= -109) add_word(body + 4, -25 * Unit); } else if (number(body + 4) >> 10 < -40) add_word(body + 4, 25 * Unit);
    auto seconds = [&] { return half(Time) / Second; }; auto slow_down = [&](s32 by) { w32(body + 0x20, u32(std::min(number(body + 0x20) - by, 0x400))); };
    auto turning = [&] { const s32 before = number(s + TIMER); w32(s + TIMER, u32(before - 1)); if (before < 0) { w16(State, ClearsAll); w32(s + TIMER, 5); } };
    switch (half(State)) {
    case Prepares: w32(s + IN_HAND, 0); w8(left(1), 1); w8(left(2), 1); w8(left(3), 3); w8(AllTurn, 0); start(e, body); link(); hand(body, EmptyHand); w16(Time, u32(GameTime)); w16(State, Waits); break;
    case Waits: print(110, HaveTime); print(120, BeforeStart); print(140, PressStart); w16(SecondsShown, u32(seconds())); w16(Seconds, u32(seconds())); if (r32(Pressed) & LowOne) { w16(State, Starts); to_board(); } break;
    case Starts: w16(Clears, 0); w16(State, Plays); break;
    case Checks: turn_all(); if (const u32 last = peg(half(LastPeg)); byte(last + ON_IT) == 3 && r8(last + WAY)) { w32(s + TIMER, 250); w16(State, Turns); } print(60, Wrong); print(70, StartAgain); slow_down(0x1000); turning(); break;
    case Plays: add_half(Time, -1); play(e); if (!r16(Time)) { w16(State, Checks); w32(s + TIMER, 190); } if (seconds() == 5) { print(60, Starting); print(70, InFive); } if (!seconds()) print(70, StandBack); break;
    case ClearsAll: w16(Clears, 1); add_word(s + TIMER, -1); if (number(s + TIMER) >= -1) break; for (s32 i = 1; i < PegCount; ++i) w8(peg(i) + ON_IT, 0); w16(Clears, 0); w8(AllTurn, 0); w16(State, Prepares); break;
    case Turns: print(80, DoneAudrey); print(90, Works); turn_all(); slow_down(0x1040); turning(); break;
    }
    w16(Seconds, u32(seconds())); guest(hud_show_items, 0, 1);
}
}
}
}

void add_lv_mini() {
    using namespace mini;
    auto hook = [](const char* name, u32 usa, u32 block, Fn fn) { add("lv_mini", name, usa + at(0, 0x380), fn, Block(block)); };
    hook("wash_spray", 0x8009da14, WashBlock, [] { wash::spray_update(arg(0)); return 0u; });
    hook("wash_place", 0x8009dc34, WashBlock, [] { wash::place_update(arg(0), arg(1)); return 0u; });
    hook("wash_update", 0x8009e070, WashBlock, [] { wash::update(arg(0)); return 0u; });
    hook("wash_play", 0x8009e8a0, WashBlock, [] { wash::play(arg(0)); return 0u; });
    hook("cookie_jump", 0x8009d9ac, CookieBlock, [] { cookies::jump_update(arg(0), arg(1)); return 0u; });
    hook("cookie_wish", 0x8009db0c, CookieBlock, [] { cookies::wish_update(arg(0), arg(1)); return 0u; });
    hook("cookie_nothing", 0x8009dc34, CookieBlock, [] { return 0u; });
    hook("cookie", 0x8009dc3c, CookieBlock, [] { cookies::cookie_update(arg(0), arg(1)); return 0u; });
    hook("cookies_update", 0x8009dc5c, CookieBlock, [] { cookies::update(arg(0)); return 0u; });
    hook("cookies_new_order", 0x8009e5dc, CookieBlock, [] { cookies::new_order(); return 0u; });
    hook("button_run_update", 0x8009d9dc, ButtonRunBlock, [] { run::update(arg(0)); return 0u; });
    hook("button_run_play", 0x8009e1a4, ButtonRunBlock, [] { run::play(arg(0)); return 0u; });
    hook("card_update", 0x8009e33c, CardsBlock, [] { cards::card_update(arg(0), arg(1)); return 0u; });
    hook("cards_update", 0x8009e644, CardsBlock, [] { cards::update(arg(0)); return 0u; });
    hook("cards_shuffle", 0x8009e9ac, CardsBlock, [] { cards::shuffle(); return 0u; });
    hook("cards_deal", 0x8009eb04, CardsBlock, [] { cards::deal(arg(0)); return 0u; });
    hook("cards_walk", 0x8009ec48, CardsBlock, [] { cards::walk(arg(0)); return 0u; });
    hook("gear_in_hand", 0x8009da30, GearsBlock, [] { gears::held_update(arg(0), arg(1)); return 0u; });
    hook("gear_peg", 0x8009db30, GearsBlock, [] { gears::peg_update(arg(0), arg(1)); return 0u; });
    hook("gear_update", 0x8009dce0, GearsBlock, [] { gears::gear_update(arg(0), arg(1)); return 0u; });
    hook("gears_update", 0x8009e4bc, GearsBlock, [] { gears::update(arg(0)); return 0u; });
    hook("gears_play", 0x8009ea78, GearsBlock, [] { gears::play(arg(0)); return 0u; });
    hook("gears_turn_all", 0x8009f0b8, GearsBlock, [] { gears::turn_all(); return 0u; });
    hook("gears_start", 0x8009f38c, GearsBlock, [] { gears::start(arg(0), arg(1)); return 0u; });
    hook("gears_link", 0x8009f744, GearsBlock, [] { gears::link(); return 0u; });
    hook("gears_distance", 0x8009f8c8, GearsBlock, [] { return u32(gears::distance(s16(arg(0)), s16(arg(1)))); });
}
}
