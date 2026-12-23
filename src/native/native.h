// The game's functions in C++. One source for both releases; ATLANTIS_EU picks the addresses. They call each other by name (calls.h);
// the table of the addresses they had in the game's memory is for what the game's own data refers to that way.
#pragma once
#include <string>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <type_traits>
#include <utility>
#include "../shell/machine.h"

namespace atl {
using u8 = uint8_t; using s8 = int8_t; using u16 = uint16_t; using s16 = int16_t; using u32 = uint32_t; using s32 = int32_t; using s64 = int64_t;
#ifdef ATLANTIS_EU
constexpr u32 at(u32, u32 eu) { return eu; }
#else
constexpr u32 at(u32 usa, u32) { return usa; }
#endif

constexpr shell::Registers* cpu = &shell::registers;
inline u32 r32(u32 a) { return shell::read<u32>(a); } inline u16 r16(u32 a) { return shell::read<u16>(a); } inline u8 r8(u32 a) { return shell::read<u8>(a); }
inline void w32(u32 a, u32 v) { shell::write<u32>(a, v); } inline void w16(u32 a, u32 v) { shell::write<u16>(a, u16(v)); } inline void w8(u32 a, u32 v) { shell::write<u8>(a, u8(v)); }
void vector_unit(u32 command);                          // works on cpu->gte_data and gte_ctrl
void copy_in(u32 to, const void* from, u32 bytes);      // host bytes -> game memory
void copy_out(void* to, u32 from, u32 bytes);
void move(u32 to, u32 from, u32 bytes);                 // game memory, lowest address first
inline u32 arg(int i) { return cpu->gpr[4 + i]; }
u32 guest(u32 fn, u32 a0 = 0, u32 a1 = 0, u32 a2 = 0, u32 a3 = 0);   // call a function of the game
extern int test_from;                                   // the step a loaded state begins with
extern int test_step;                                   // game steps since a saved state was loaded, -1 before
void step_boundary();                                    // between two steps of the game: tests save and load here
void log_places(bool from_start);                        // tests, once a game step: ATLANTIS_PLACE_LOG=FILE
u32 wrapped();                                          // the function this one was put around

using Fn = u32 (*)();                                   // result goes to v0
// A function of calls.h for the table: its arguments are in the registers, after the fourth on the stack.
template <auto F> struct ByTable;
template <class R, class... A, R (*F)(A...)> struct ByTable<F> {
    static u32 at_place(size_t i) { return i < 4 ? arg(int(i)) : r32(cpu->gpr[29] + u32(i) * 4); }
    template <size_t... I> static u32 pass(std::index_sequence<I...>) { if constexpr (std::is_void_v<R>) { F(at_place(I)...); return 0; } else return F(at_place(I)...); }
    static u32 run() { return pass(std::index_sequence_for<A...>{}); }
};
template <auto F> constexpr Fn by_table = ByTable<F>::run;
enum Block : u8 { Main, FrontEnd = 9 };                  // the menus (9) and the levels' own code (11 to 29) take turns in one place of memory; Block(16) is number 16
bool block_loaded(Block block);                             // is this code block in memory now
// Two for one address: the one added first runs, and its wrapped() is the second. Other blocks: only while that code is loaded.
void add(const char* family, const char* name, u32 address, Fn fn, Block block = Main);
void add_everything();                                  // before the game starts
void state_loaded();                                    // tests: the game's memory was replaced

void add_file(); void add_pad(); void add_card(); void add_mem(); void add_draw(); void add_movie(); void add_speech(); void add_audio();
int speech_volume();                                    // 0 to 7
void speech_forget(); void audio_forget();              // a saved state was loaded
const u8* disc_data(u32 sector, u32 count);             // from the game's two big files; nothing if it is in neither
}
