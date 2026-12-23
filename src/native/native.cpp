#include "native.h"
#include "../shell/vector.h"
#include "maths.h"
#include "collision.h"
#include "camera.h"
#include "milo.h"
#include "enemies.h"
#include "entities.h"
#include "animation.h"
#include "objects.h"
#include "world.h"
#include "screens.h"
#include "particles.h"
#include "actors.h"
#include "hud.h"
#include "fe_save.h"
#include "fe_pages.h"
#include "fe_flow.h"
#include "rest_sound.h"
#include "lv_boss.h"
#include "lv_place.h"
#include "lv_ride.h"
#include "lv_mini.h"
#include "rest_system.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>
namespace atl {
namespace {
constexpr u32 RAM = shell::MemoryBytes;
struct Entry { std::string family, name; u32 addr; Fn fn; Block block; int under = -1, next = -1; };     // under: what wrapped() runs; next: the same address in another block
// Is this block of code loaded? One number made from its first words says so.
bool loaded(Block b) {
    if (b == Main) return true;
    if (b != FrontEnd) return r32(at(0x8009d938, 0x8009dcb8)) == b;     // each begins with its number
    u32 sum = 2166136261u; for (u32 i = 0; i < 64; i += 4) sum = (sum ^ r32(at(0x8009e794, 0x8009eba4) + i)) * 16777619u; return sum == at(0xa216475bu, 0xa70da1fu);
}
int running = -1;                                       // the table row whose code runs now
std::vector<Entry> table;
u16 row_at[RAM / 4];                                    // by address: its row in the table + 1
void missing(u32 address, const char* what) {
    static std::map<u32, unsigned long> seen; if (!seen[address]++) std::fprintf(stderr, "[game] MISSING %s %08x, called from %s\n", what, address, running < 0 ? "the start" : table[size_t(running)].name.c_str()), std::fflush(stderr);
}
}
bool block_loaded(Block b) { return loaded(b); }
void vector_unit(u32 command) { if (!shell::vector_unit(cpu->gte_data, cpu->gte_ctrl, command)) missing(command, "vector command"); }
void copy_in(u32 to, const void* from, u32 bytes) { if (u8* p = shell::place(to, bytes)) std::memcpy(p, from, bytes); }
void copy_out(void* to, u32 from, u32 bytes) { for (u32 i = 0; i < bytes; ++i) static_cast<u8*>(to)[i] = r8(from + i); }
void move(u32 to, u32 from, u32 bytes) { for (u32 i = 0; i < bytes; i += 4) w32(to + i, r32(from + i)); }

u32 guest(u32 fn, u32 a0, u32 a1, u32 a2, u32 a3) {
    const u32 back = cpu->gpr[31]; const int outer = running;
    cpu->gpr[4] = a0; cpu->gpr[5] = a1; cpu->gpr[6] = a2; cpu->gpr[7] = a3;
    cpu->gpr[29] -= 0x20;                               // the callee may use 16 bytes above its own frame
    int n = (fn & 0x1fffffff) < RAM ? int(row_at[(fn & (RAM - 1)) / 4]) - 1 : -1; const bool known = n >= 0;
    while (n >= 0 && !loaded(table[size_t(n)].block)) n = table[size_t(n)].next;
    if (n < 0) { missing(fn, known ? "code block of" : "function"); cpu->gpr[2] = 0; }
    else { running = n; cpu->gpr[2] = table[size_t(n)].fn(); running = outer; }
    cpu->gpr[29] += 0x20; cpu->gpr[31] = back;
    return cpu->gpr[2];
}
u32 wrapped() {
    const int me = running, under = me < 0 ? -1 : table[size_t(me)].under; if (under < 0) { missing(me < 0 ? 0 : table[size_t(me)].addr, "function under"); return cpu->gpr[2] = 0; }
    running = under; const u32 v = table[size_t(under)].fn(); running = me; return cpu->gpr[2] = v;
}

// A line per game step: the step since the last saved state was loaded, where the player and the camera are, and one number made from all things in the level.
// Two runs from the same state with the same input must give the same lines: tools/same.sh.
int test_step = -1, test_from = 0;
// ATLANTIS_RADIO=N: three steps after a saved state is loaded, the game's own restart at checkpoint N. Every checkpoint is a radio.
// 30 steps after the restart the player is put on the spot of the radio, and its dial opens: tools/heroes.sh chooses a character on it.
void go_to_radio(bool from_start) {
    static const int radio = [] { const char* e = std::getenv("ATLANTIS_RADIO"); return e ? std::atoi(e) : 0; }(); static int step = -1, there = 0; static u32 x = 0; if (!radio) return;
    if (from_start) step = there = 0; else if (step < 0) return;
    const u32 to = r32(r32(at(0x80095e84, 0x800961f0)) + 12);
    if (++step == 3) { x = r32(to); w8(at(0x80095e8c, 0x800961f8), u32(radio)); guest(at(0x8002ed34, 0x8002ef48), 1); }
    else if (step > 3 && r32(to) != x && ++there == 30) {
        const u32 stand = guest(at(0x8002d414, 0x8002d608), r16(at(0x80096728, 0x80096aa8) + u32(radio) * 2)), from = stand ? r32(stand + 12) : 0;
        if (from) for (u32 i = 0; i < 8; i += 4) w32(to + i, r32(from + i));
        step = -1;
    }
}
// ATLANTIS_MINI=N: three steps after a saved state is loaded, off to level N; 17 to 21 are the mini-games nothing opens. Lets them load their models: docs/JOURNAL.md.
void go_to_mini() {
    static const int to = [] { const char* e = std::getenv("ATLANTIS_MINI"); return e ? std::atoi(e) : 0; }(); if (!to || test_step < 3) return;
    if (test_step == 3) { w8(at(0x800956ae, 0x80095a1e), u32(to)); w8(at(0x80095c17, 0x80095f87), 6); w8(at(0x80095c15, 0x80095f85), 1); }
    else if (test_step < 60) w8(at(0x800956b7, 0x80095a27), 0);
}
// ATLANTIS_AT=X,Y,HEIGHT,HEADING: three steps after a saved state is loaded, puts the player there (whole units, 4096 a turn). With ,1 behind it: as if
// jumping up there. With ,2: 20 steps later moves the player to 450 units before the nearest thing to push, looking at it.
void put_player() {
    static const char* const where = std::getenv("ATLANTIS_AT"); static int v[5]; static const int n = where ? std::sscanf(where, "%d,%d,%d,%d,%d", v, v + 1, v + 2, v + 3, v + 4) : 0;
    const int mode = n == 5 ? v[4] : 0; if (n < 4 || (test_step != 3 && !(mode == 2 && test_step == 23))) return;
    const u32 player = r32(at(0x80095e84, 0x800961f0)), body = r32(player + 12), state = r32(player + 8); double to[3] = {v[0] * 1024.0, v[1] * 1024.0, v[2] * 1024.0};
    if (test_step == 23) {
        double best = 1e18; const double a = v[3] * 3.14159265 / 2048;
        for (u32 e = r32(at(0x800966d8, 0x80096a58) + 4), i = 0; e && i < 1000; e = r32(e + 0x48), ++i) if (r32(e + 0x34) == at(0x80021044, 0x8002112c)) if (const u32 b = r32(e + 12)) {
            const double x = s32(r32(b)), y = s32(r32(b + 4)), d = (x - to[0]) * (x - to[0]) + (y - to[1]) * (y - to[1]); if (d >= best) continue;
            best = d; to[2] = s32(r32(b + 8)) + 30 * 1024.0;
            v[0] = int(x / 1024 - 450 * std::sin(a)); v[1] = int(y / 1024 - 450 * std::cos(a));
        }
        std::fprintf(stderr, "[atlantis] test: thing to push %s\n", best < 1e18 ? "found" : "not there"); if (best == 1e18) return; to[0] = v[0] * 1024.0; to[1] = v[1] * 1024.0;
    }
    for (u32 i = 0; i < 3; ++i) { w32(body + i * 4, u32(s32(to[i]))); w32(body + 0x18 + i * 4, 0); } w16(body + 0x2c, u32(v[3]));
    if (mode == 1) { w8(body + 0x79, 0x29); w32(body + 0x20, 0x8000); w32(state + 0x0c, 0x400000c); guest(at(0x80039e24, 0x8003a06c), player, 1, 1, 0); }
}
void log_places(bool from_start) {
    go_to_radio(from_start); go_to_mini(); put_player();
    static std::FILE* const f = [] { const char* e = std::getenv("ATLANTIS_PLACE_LOG"); return e ? std::fopen(e, "w") : nullptr; }(); if (from_start) test_step = test_from; else if (test_step >= 0) ++test_step;
    if (!f || test_step < 0) return;
    constexpr u32 Player = at(0x80095e84, 0x800961f0), Lists = at(0x800966d8, 0x80096a58), Camera = at(0x80095e88, 0x800961f4); const u32 e = r32(Player), body = e ? r32(e + 12) : 0; u32 sum = 0, things = 0, eye = r32(Camera) ? r32(r32(Camera) + 12) : Player;
    for (u32 list = 1; list < 12; ++list) for (u32 t = r32(Lists + list * 4), n = 0; t && n < 1000; t = r32(t + 0x40 + list * 8), ++n, ++things) if (const u32 b = r32(t + 12)) for (u32 i = 0; i < 0x40; i += 4) sum = (sum ^ r32(b + i)) * 16777619u;
    std::fprintf(f, "%d %d %d %d  %d %d %d  %u %08x  %u who %u does %u water %u health %d", test_step, body ? s32(r32(body)) : 0, body ? s32(r32(body + 4)) : 0, body ? s32(r32(body + 8)) : 0, s32(r32(eye)), s32(r32(eye + 4)), s32(r32(eye + 8)), things, sum, r32(at(0x80091ce4, 0x80092054)), e ? r8(e + 0xa7) : 99, body ? r8(body + 0x79) : 0, body ? r8(body + 0x78) : 0, s16(r16(at(0x80096762, 0x80096ae2))));
    if (loaded(FrontEnd)) { u32 all = 0; for (u32 i = 0; i < 0x1000; i += 4) all = (all ^ r32(at(0x800aa900, 0x800ab2cc) + i)) * 16777619u; std::fprintf(f, "  menu %x next %x doors %u row %u %08x", r32(at(0x800ab514, 0x800abee0)), r32(at(0x800aae8c, 0x800ab854)), r32(at(0x800aaf60, 0x800ab928)), r32(at(0x800ab518, 0x800abee4)), all); }    // and all of the menus' own variables
    static std::FILE* const dump = [] { const char* e = std::getenv("ATLANTIS_PLACE_DUMP"); return e ? std::fopen(e, "wb") : nullptr; }();     // the menu's variables of the first steps, 4096 bytes each
    if (dump && loaded(FrontEnd) && test_step < 40) { u8 all[0x1000]; copy_out(all, at(0x800aa900, 0x800ab2cc), sizeof all); std::fwrite(all, 1, sizeof all, dump); std::fflush(dump); }
    std::fputc('\n', f); std::fflush(f);
}

void add_sony();                                        // src/shell/sony.cpp
void add(const char* family, const char* name, u32 address, Fn fn, Block block) {
    const int me = int(table.size()); table.push_back({family, name, address, fn, block}); u16& first = row_at[(address & (RAM - 1)) / 4]; if (!first) { first = u16(me + 1); return; }
    for (int n = first - 1;; n = table[size_t(n)].next) {
        Entry& e = table[size_t(n)]; if (e.block == block) { e.under = me; return; }
        if (e.next < 0) { e.next = me; return; }
    }
}
void add_everything() {
    add_file(); add_pad(); add_card(); add_mem(); add_draw(); add_movie(); add_speech(); add_audio(); add_math(); add_collision(); add_camera(); add_milo(); add_enemies(); add_entities(); add_animation(); add_objects(); add_world(); add_screens(); add_particles(); add_actors(); add_hud(); add_fe_save(); add_fe_pages(); add_fe_flow(); add_rest_sound(); add_lv_place(); add_lv_boss(); add_lv_ride(); add_lv_mini(); add_rest_system(); add_sony();
    std::fprintf(stderr, "[game] %zu functions\n", table.size());
}
}
