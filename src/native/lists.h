// The game's depth lists on the PC side. The console sorted its drawing with tables of thousands of places ("ordering tables"), each the start of a
// chain in its memory. Here a table keeps, for every place, what was put there; the newest is drawn first, the furthest place first of all.
#pragma once
#include "draw.h"
#include <array>
#include <vector>

namespace atl::lists {
using Was = std::array<rec::Place, 4>;
struct Item {
    enum Sort : u8 { Face, Mesh, Command, Packet } sort; u8 words = 0; int pin = 0;       // pin: rec::Pin
    u32 packet = 0;                                     // Mesh: the game's own copy of the triangle, which has its colours and texture; it may still change them. Packet: tests, see check_lists
    rec::Face face{}; Was was{};                        // Mesh: only the corners
    static constexpr u32 Most = 9; u32 word[Most]{};     // Command: what is no shape (clip window, texture move, drawing settings), as in rec::List
    int older = -1;
};
void clear(u32 table, u32 places);                      // a table is about to be filled again
void add(u32 place, Item&& item);                       // place: the console's address for it
bool draw(u32 from, std::vector<const Item*>& items);   // everything from this place on, in drawing order; false: no such table
void forget();                                          // a saved state was loaded
}
