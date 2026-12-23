// Do two images of the same disc hold the same? Every sector as the game's movies and speech read it, without the error correction at its end.
//   g++ -std=c++20 -O2 -static -municode tools/disc_check.cpp src/shell/{disc,chd}.cpp src/media/movie.cpp -llzma -lz -lzstd -o build/disc_check.exe; build/disc_check.exe A B [SECTORS]
#include "../src/shell/disc.h"
#include <cstdio>
#include <cstring>
#include <filesystem>
int wmain(int n, wchar_t** v) {
    shell::Disc a, b; const auto open = [](shell::Disc& d, const wchar_t* p) { const auto s = std::filesystem::path(p).u8string(); return d.open(std::string(s.begin(), s.end())); };
    if (n < 3 || !open(a, v[1]) || !open(b, v[2])) { std::puts("can't be opened"); return 2; }
    uint8_t p[2352], q[2352]; const uint32_t all = n > 3 ? uint32_t(_wtoi(v[3])) : 145491; uint32_t bad = 0, sound = 0, sound_a = 0, sound_b = 0, video = 0;
    const bool cut = a.cut() || b.cut(); std::printf("%s and %s\n", a.cut() ? "2048 bytes a sector" : "whole sectors", b.cut() ? "2048 bytes a sector" : "whole sectors");
    for (uint32_t s = 0; s < all; ++s) {
        if (!a.raw(s, p) || !b.raw(s, q)) { std::printf("sector %u can't be read\n", s); return 1; }
        const size_t from = cut ? 24 : 0, bytes = cut ? 2048 : p[18] & 0x20 ? 2352 : 2076; sound += p[18] & 4 || q[18] & 4 ? 1 : 0; sound_a += p[18] >> 2 & 1; sound_b += q[18] >> 2 & 1;
        if (std::memcmp(p + from, q + from, bytes)) { if (p[18] & 4 || q[18] & 4) ++video; if (!bad++) std::printf("first difference: sector %u\n", s); }
    }
    std::printf("%u sectors, %u different (%u of them sound); sound: %u, seen in A %u, in B %u\n", all, bad, video, sound, sound_a, sound_b); return bad != 0;
}
