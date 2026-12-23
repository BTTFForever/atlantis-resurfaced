// The wall round the menus is built from the game's own stone: bricks, carved bricks and a row of letters from the levels of Atlantis.
// They are read from the disc beside the game, into no memory of its own.
#include "native.h"
#include "wall.h"
#include "../render/carvings.h"
#include "../shell/icon.h"
#include <algorithm>
#include <vector>
namespace atl {
namespace {
struct Page { std::vector<u32> points = std::vector<u32>(128 * 128); bool ok = false; };        // four bits a point: 128 x 128
u32 half_at(const u8* d, size_t at) { return d[at] | d[at + 1] << 8; }
u32 word_at(const u8* d, size_t at) { return half_at(d, at) | half_at(d, at + 2) << 16; }
u32 rgba(u32 c) { const auto wide = [](u32 v) { return v << 3 | v >> 2; }; return wide(c & 31) | wide(c >> 5 & 31) << 8 | wide(c >> 10 & 31) << 16 | 0xff000000; }

// The stream that download() in screens.cpp describes: four counts, colours for the first piece, blocks, palettes, pieces.
Page page_of(const u8* file, size_t bytes, u32 wanted) {
    Page page; if (!file || bytes < 0x18) return page;
    const auto fits = [bytes](size_t at, size_t more) { return at <= bytes && more <= bytes - at; };
    size_t at = 0x14 + size_t(word_at(file, 0x14)); if (!fits(at, 8)) return page;
    const u32 blocks = half_at(file, at), pieces = half_at(file, at + 2), palettes = half_at(file, at + 4); at += 8 + half_at(file, at + 6) * 2;
    struct Block { size_t at, size; bool packed, right; Bytes data; }; std::vector<Block> all(256); std::vector<std::vector<u32>> colours(256);
    const auto open = [&](u32 number) -> const Bytes& { Block& b = all[number & 255]; if (b.data.empty() && b.size) b.data = b.packed ? unpack_edl(file + b.at, b.size) : Bytes(file + b.at, file + b.at + b.size); return b.data; };
    for (u32 i = 0; i < blocks; ++i) {
        if (!fits(at, 16)) return page;
        const u32 wide = half_at(file, at), high = half_at(file, at + 2), what = half_at(file, at + 4), depth = half_at(file, at + 6); at += 8;
        u32 packed = 0; if (what >> 8 && !std::memcmp(file + at, "EDL", 3)) packed = file[at + 3] & 0x80 ? u32(file[at + 4]) << 24 | file[at + 5] << 16 | file[at + 6] << 8 | file[at + 7] : word_at(file, at + 4);
        const size_t size = packed ? packed : wide * high; if (!fits(at, size)) return page;
        all[what & 0xff] = {at, size, packed != 0, wide == 64 && !depth, {}};
        at += size / 2 * 2;
    }
    const Bytes& picture = open(wanted); if (!all[wanted].right || picture.size() < 64 * 128) return page;
    for (u32 i = 0; i < palettes; ++i) {
        if (!fits(at, 8)) return page;
        const u32 what = half_at(file, at); at += 2; std::vector<u32> c;
        if (what & 0x8000) { const u32 n = half_at(file, at); at += 2; if (!fits(at, n * 2)) return page; for (u32 k = 0; k < n; ++k) c.push_back(rgba(half_at(file, at + k * 2))); at += n * 2; }
        else {                                          // it is a line of one of the blocks
            const size_t from = size_t(half_at(file, at)) * 2 + size_t(half_at(file, at + 2)) * 64; const u32 block = half_at(file, at + 4) & 255; at += 6;
            if (all[block].right) if (const Bytes& b = open(block); from + 32 <= b.size()) for (u32 k = 0; k < 16; ++k) c.push_back(rgba(half_at(b.data(), from + k * 2)));
        }
        if ((what & 0x7fff) < colours.size()) colours[what & 0x7fff] = c;
    }
    std::vector<int> painter(128 * 128, -1);            // each piece goes from its corner to the right and down, until the next one
    for (u32 i = 0; i < pieces; ++i, at += 8) {
        if (!fits(at, 8)) return page;
        const u32 what = half_at(file, at + 4), u = file[at + 6] * 2u, v = file[at + 7]; const std::vector<u32>& c = colours[file[at + 2]]; if ((what & 1) || what >> 8 != wanted || c.size() < 16) continue;
        for (u32 y = v; y < 128; ++y) for (u32 x = u; x < 128; ++x) if (int& p = painter[y * 128 + x]; p <= int(v * 128 + u)) { p = int(v * 128 + u); page.points[y * 128 + x] = c[picture[y * 64 + x / 2] >> (x & 1) * 4 & 15]; }
    }
    page.ok = true; return page;
}
}

void wall_pictures(u32 (*sector_of)(u32 number)) {
    if (gfx::carvings.there) return;
    const auto page = [&](u32 number, u32 block) {
        const u32 sector = sector_of(number); const u8* head = sector ? disc_sectors(sector, 1) : nullptr; if (!head) return Page{};
        const u32 count = std::min<u32>((word_at(head, 0x0c) + 0x7ff) >> 11, 256); return page_of(disc_sectors(sector, count), size_t(count) * 2048, block);
    };
    const Page plain = page(0x1000093, 1), carved = page(0x1000052, 9), letters = page(0x1000052, 24);
    if (!plain.ok || !carved.ok || !letters.ok) { std::fprintf(stderr, "[wall] the stone pictures were not found: menus have black round them\n"); return; }
    using C = gfx::Carvings; u32* const to = gfx::carvings.points;
    std::copy_n(plain.points.begin(), 128 * 128, to + C::Plain * 128); std::copy_n(carved.points.begin(), 128 * 128, to + C::Carved * 128); std::copy_n(letters.points.begin(), 128 * 32, to + C::Letters * 128);
    gfx::carvings.there.store(true, std::memory_order_release);
}
}
