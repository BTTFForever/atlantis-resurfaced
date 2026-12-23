// What the game's code works on: its memory, its registers, its vector unit, the disc and the memory cards.
#pragma once
#include "disc.h"
#include <cstdint>
#include <cstring>
#include <string>

namespace shell {
constexpr uint32_t MemoryBytes = 0x200000, FastBytes = 0x400;
extern uint8_t memory[MemoryBytes], fast_memory[FastBytes]; extern uint16_t pictures[1024 * 512];      // pictures: the game's textures, 16 bits each
struct Registers {
    uint32_t gpr[32];                                   // 2: result, 4 to 7: arguments, 28: the game's fixed base, 29: stack, 31: return address
    uint32_t gte_data[32], gte_ctrl[32];                // the vector unit
};
extern Registers registers;
inline uint8_t* place(uint32_t a, uint32_t bytes) {     // nothing for the console's hardware: there is none
    if (const uint32_t p = a & 0x1fffffff; bytes <= MemoryBytes && p <= MemoryBytes - bytes) return memory + p;
    if (const uint32_t p = a - 0x1f800000; bytes <= FastBytes && p <= FastBytes - bytes) return fast_memory + p;
    return nullptr;
}
template <class T> T read(uint32_t a) { T v{}; if (const uint8_t* p = place(a, sizeof v)) std::memcpy(&v, p, sizeof v); return v; }
template <class T> void write(uint32_t a, T v) { if (uint8_t* p = place(a, sizeof v)) std::memcpy(p, &v, sizeof v); }

Disc& disc();                                           // the player's, for the game's own files
bool open_again(Disc& another);                         // the same image once more, for a thread that reads by itself

bool card_there(int card);                              // memory cards: ordinary files of 128 KB. Parts of 128 bytes; false: it did not work
bool card_read(int card, int part, uint8_t* to);
bool card_write(int card, int part, const uint8_t* from);
void card_keep(int card);                               // to the file

struct Pad { uint16_t buttons = 0xffff; uint8_t stick[4] = {128, 128, 128, 128}; bool there = true; };     // buttons: 0 is pressed. Sticks: left x, y, right x, y
Pad test_pad();                                         // what the tests hold (control.cpp)
}
