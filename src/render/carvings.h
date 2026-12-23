// The stone pictures of the wall round the menus: the game reads them from the player's disc, the renderer takes them when they are there.
#pragma once
#include <atomic>
#include <cstdint>

namespace gfx {
struct Carvings {                                       // one picture, from the top: bricks, the same bricks carved, a row of Atlantean letters
    static constexpr int Wide = 128, High = 288, Plain = 0, Carved = 128, Letters = 256;
    std::atomic<bool> there{false}; uint32_t points[Wide * High] = {};      // red lowest
};
inline Carvings carvings;
}
