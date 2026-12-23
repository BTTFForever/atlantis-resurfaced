// Controllers: the pad is read from the PC directly and always acts as an analogue pad with rumble. Sony's pad library
// is not started, and the original's half-second controller detection (at start and after a reconnect) is gone.
#include "menu.h"
#include "calls.h"
#include "journal.h"
#include "controls.h"
namespace atl {
namespace {
constexpr u32 left_x = at(0x800969c8, 0x80096d48), left_y = at(0x800969cc, 0x80096d4c), right_x = at(0x800969e0, 0x80096d60),
              right_y = at(0x800969e4, 0x80096d64), held = at(0x800969d8, 0x80096d58), held2 = held + 4, pressed = at(0x80096a48, 0x80096dc8),
              pressed2 = pressed + 4, status = at(0x800969f4, 0x80096d74), kind = status + 2, buffer = status + 4,
              mode_ptr = at(0x800963a8, 0x8009672c), motors = at(0x800969a8, 0x80096d28),
              rumble_time = at(0x800963ac, 0x80096730), rumble_rest = at(0x800963b4, 0x80096738), rumble_level = at(0x80098eba, 0x8009923a),
              demo = at(0x80095c1f, 0x80095f8f);
constexpr u32 demo_playback = at(0x800682f8, 0x800685d0);
enum : u32 { MISSING = 1, ANALOGUE = 0x10, UP = 0x10, RIGHT = 0x20, DOWN = 0x40, LEFT = 0x80 };

// ATLANTIS_PLAY=SEED: plays by itself from a loaded state, the same for the same seed whatever the speed: a direction for 8 to 39 steps, mostly with a button.
void test_player() {
    static const u32 seed = [] { const char* e = std::getenv("ATLANTIS_PLAY"); return e ? u32(std::atoi(e)) : 0; }(); static u32 roll = 0; static int from = 0, until = 0; static u32 x = 128, y = 128, button = 0, hold = 0;
    if (!seed || test_step < 0) return;
    const auto dice = [](u32 n) { roll = roll * 1664525 + 1013904223; return (roll >> 16) % n; };
    static int last = -1; const bool again = test_step <= last || last < 0; last = test_step;
    for (int t = again ? 0 : test_step; t <= test_step; ++t) {     // a state can begin at a later step: the same dice all the same
        if (!t) { roll = seed * 2654435761u; from = until = 0; } if (t < until) continue;
        from = until; until += 8 + int(dice(32)); static constexpr u8 Way[8][2] = {{128, 0}, {128, 0}, {218, 38}, {38, 38}, {255, 128}, {0, 128}, {128, 255}, {128, 128}}; const u32 w = dice(8); x = Way[w][0]; y = Way[w][1];
        if (!dice(4)) { x = (x + 128) / 2; y = (y + 128) / 2; }      // walking
        static constexpr u16 Button[16] = {0, 0, 0, 0x4000, 0x4000, 0x4000, 0x4000, 0x8000, 0x8000, 0x2000, 0x2000, 0x1000, 0x400, 0x800, 0x100, 0x200}; button = Button[dice(16)]; hold = 2 + dice(12);
    }
    w16(buffer + 2, 0xffff & ~(u32(test_step - from) < hold ? button : 0)); w8(buffer + 6, x); w8(buffer + 7, y); w8(buffer + 4, 128); w8(buffer + 5, 128);
}
// ATLANTIS_WALK=HEADING: walks that way (4096 a turn) wherever the camera looks; at an object it can push, 90 steps forwards and 40 back. Triangle closes messages.
void test_walker() {
    static const char* const way = std::getenv("ATLANTIS_WALK"); const u32 player = r32(at(0x80095e84, 0x800961f0)); if (!way || test_step < 4 || !player) return;
    const u32 control = r32(player + 0x14); const bool pushes = r8(control + 0xa8) >= 4; const double a = pushes ? (test_step % 130 < 90 ? 0 : 3.14159265) : (std::atoi(way) - s16(r16(control + 0x60))) * 3.14159265 / 2048;
    w16(buffer + 2, !pushes && test_step % 16 == 8 ? 0xefff : 0xffff); w8(buffer + 6, u32(128 + 127 * std::sin(a))); w8(buffer + 7, u32(128 - 127 * std::cos(a)));
}
void fill_buffer() {                                    // the layout Sony's library used; menus look at it too
    if (!shell::test_pad().there) { w8(buffer, 0xff); w8(buffer + 1, 0); return; }
    const shell::Pad held = shell::test_pad(); const u8* s = held.stick;                  // left x, left y, right x, right y
    w8(buffer, 0); w8(buffer + 1, 0x73); w16(buffer + 2, held.buttons);
    w8(buffer + 4, s[2]); w8(buffer + 5, s[3]); w8(buffer + 6, s[0]); w8(buffer + 7, s[1]);
    test_player(); test_walker();
}

// Rumble: two motor bytes per pad (small on/off, large strength), a countdown, and a rest before the next one.
s32 third(u32 v) { return s32(v * r8(rumble_level)) / 3; }
u32 frames(s32 n) { return n < 3 ? 3 : n > 0x80 ? 0x80 : n; }
u32 stop_rumble_of(u32 pad) {
    if (!pad) controls::forget_rumble();
    const u32 t = rumble_time + pad * 4;
    if (r8(rumble_level) && s32(r32(t)) > 1) w32(t, 1);
    return 0;
}
u32 stop_rumble() { return stop_rumble_of(arg(0)); }
u32 update_rumble() {
    if (!r8(rumble_level)) { w8(motors + 2, 0); w8(motors + 3, 0); return 0; }   // the original left them on if switched off mid-rumble
    for (u32 pad = 0; pad < 2; ++pad) {
        if (const u32 rest = r8(rumble_rest + pad)) w8(rumble_rest + pad, rest - 1);
        const u32 t = rumble_time + pad * 4; const s32 left = s32(r32(t));
        if (left < 0) continue;
        w32(t, left - 1);
        if (left == 1) { w8(motors + pad * 16 + 3, 0); w8(motors + pad * 16 + 2, 0); w8(rumble_rest + pad, 6); }
    }
    return 0;
}

u32 menu_sound() { controls::menu_sound(arg(0)); return wrapped(); }

// What is left of Sony's library for code that still asks it.
u32 pad_nothing() { return 0; }
u32 pad_done() { return 1; }
u32 pad_state() { return arg(0) == 0 && (controls::direct() || shell::test_pad().there) ? 6 : 0; }                    // 6: ready
u32 pad_info() { return arg(0) || !(controls::direct() || shell::test_pad().there) ? 0 : arg(1) == 2 ? 7 : arg(1) == 1 ? 7 : 0; }
}

void add_pad() {
    add("pad", "sfx_play", at(0x8002869c, 0x800287c0), menu_sound);       // around the one that plays it
    add("pad", "read_pad", at(0x800684b8, 0x80068790), by_table<to::read_pad>);
    add("pad", "detect_analogue_pad", at(0x80068bc8, 0x80068ea0), by_table<to::detect_analogue_pad>);
    add("pad", "start_rumble", at(0x800687c4, 0x80068a9c), by_table<to::start_rumble>);
    add("pad", "stop_rumble", at(0x80068a70, 0x80068d48), stop_rumble);
    add("pad", "stop_all_rumble", at(0x80068aac, 0x80068d84), by_table<to::stop_all_rumble>);
    add("pad", "update_rumble", at(0x80068adc, 0x80068db4), update_rumble);
    add("pad", "PadInitDirect", at(0x800840e0, 0x80084450), by_table<to::PadInitDirect>);
    add("pad", "PadStartCom", at(0x80084014, 0x80084340), pad_nothing);
    add("pad", "PadSetAct", at(0x80083b34, 0x80083e60), pad_nothing);
    add("pad", "PadSetActAlign", at(0x80083b74, 0x80083ea0), pad_done);
    add("pad", "PadSetMainMode", at(0x80083ce4, 0x80084010), pad_done);
    add("pad", "PadGetState", at(0x80083e44, 0x80084170), pad_state);
    add("pad", "PadInfoMode", at(0x80083f14, 0x80084240), pad_info);
}
}

// For the other files: calls.h.
namespace atl::to {
u32 start_rumble(u32 a0, u32 a1, u32 a2) {
    const u32 pad = a0; if (!pad && r8(rumble_level)) controls::ask_rumble(s32(a1), s32(a2));
    if (!r8(rumble_level) || r8(rumble_rest + pad) || s32(r32(rumble_time + pad * 4)) >= 0) return 0;
    const u32 strength = third(a2), m = motors + pad * 16; if (!strength) return 0;
    w32(rumble_time + pad * 4, frames(third(a1)));
    w8(m + 3, strength); w8(m + 2, 1); w8(m + 4, 1);
    return 0;
}
u32 stop_all_rumble() { stop_rumble_of(0); stop_rumble_of(1); return update_rumble(); }
u32 read_pad() {
    hold_options(); journal_pad(); u32 now = 0; const bool ours = controls::direct();
    if (ours) controls::rumble(r8(motors + 2), r8(motors + 3)); else fill_buffer();
    for (u32 a : {left_x, left_y, right_x, right_y}) w16(a, 0);
    if (ours) {
        const controls::Raw r = controls::read(); now = r.buttons; w16(status, controls::take_unplugged() ? MISSING : ANALOGUE); w32(r32(mode_ptr), 7);       // missing: for one step, which pauses the game
        w16(left_x, u32(r.x)); w16(left_y, u32(r.y)); w16(right_x, u32(r.right_x)); w16(right_y, u32(r.right_y)); w8(buffer, 0); w8(buffer + 1, 0x73); w16(buffer + 2, ~now & 0xffff);
    } else if (r8(buffer) == 0xff) w16(status, MISSING);
    else {
        w16(status, ANALOGUE); w32(r32(mode_ptr), 7);
        now = ~r16(buffer + 2) & 0xffff;
        w16(left_x, r8(buffer + 6) - 0x80); w16(left_y, 0x80 - r8(buffer + 7));
        w16(right_x, r8(buffer + 4) - 0x80); w16(right_y, 0x80 - r8(buffer + 5));
        if (now & (LEFT | RIGHT)) w16(left_x, (now & LEFT ? -0x80 : 0) + (now & RIGHT ? 0x80 : 0));
        if (now & (UP | DOWN)) w16(left_y, (now & UP ? 0x80 : 0) - (now & DOWN ? 0x80 : 0));
        const u32 both = now;
        if ((both & (UP | DOWN)) == (UP | DOWN)) now &= ~DOWN;
        if ((both & (LEFT | RIGHT)) == (LEFT | RIGHT)) now &= ~LEFT;
    }
    if (r8(demo)) { to::demo_playback(now); return 0; }
    w32(pressed, (r32(held) ^ now) & now); w32(held, now);
    to::pad_process_stick_buttons(0, 0);
    w32(held2, 0); w32(pressed2, 0);
    return 0;
}
u32 PadInitDirect(u32 a0, u32 a1) { for (u32 b : {a0, a1}) { w8(b, 0xff); w8(b + 1, 0); } return 0; }
u32 detect_analogue_pad() { if (!controls::direct() && !shell::test_pad().there) return 0; w32(r32(mode_ptr), 7); return 1; }
}
