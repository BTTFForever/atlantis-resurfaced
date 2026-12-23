#include "bank.h"
#include <algorithm>
#include <cstring>

namespace media {
namespace {
uint16_t half(const uint8_t* p) { return uint16_t(p[0] | p[1] << 8); }
uint32_t word(const uint8_t* p) { return half(p) | uint32_t(half(p + 2)) << 16; }
constexpr int filter[5][2] = {{0, 0}, {60, 0}, {115, -52}, {98, -55}, {122, -60}};
struct Before { int one = 0, two = 0; bool operator==(const Before&) const = default; };

bool block(const uint8_t* p, Before& b, std::vector<int16_t>& out) {              // 16 bytes to 28 values
    const bool good = (p[0] & 15) < 13 && p[0] >> 4 < 5; const int shift = (p[0] & 15) < 13 ? p[0] & 15 : 9; const int* f = filter[std::min(p[0] >> 4, 4)];
    for (int i = 0; i < 28; ++i) {
        const int packed = p[2 + i / 2] >> (i & 1) * 4 & 15, v = std::clamp((((packed ^ 8) - 8) * 4096 >> shift) + ((b.one * f[0] + b.two * f[1] + 32) >> 6), -32768, 32767);
        b = {v, b.one}; out.push_back(int16_t(v));
    }
    return good;
}
}

// A block's second byte: 1 = the last one, 2 = go back to the loop after it, 4 = the loop starts here. The first block of a second round is unpacked from what the
// last one left behind, so it can differ from the first round; rounds are added until one starts as an earlier one did.
Sample unpack(const uint8_t* packed, size_t size) {
    Sample s; Before b, at_mark; int first = -1, last = -1; const int count = int(size / 16);
    for (int i = 0; i < count && last < 0; ++i) {
        const int flags = packed[i * 16 + 1]; if (flags & 4) { first = i; s.mark = int(s.pcm.size()); at_mark = b; }
        s.bad += !block(packed + i * 16, b, s.pcm); if (flags & 1) last = flags & 2 ? i : -2;
        ++s.blocks; if (last == -2) break;
    }
    if (last < 0 || first < 0) { s.mark = -1; return s; }
    std::vector<std::pair<Before, int>> rounds{{at_mark, s.mark}};
    for (;;) {
        for (auto& r : rounds) if (r.first == b) { s.loop = r.second; return s; }
        if (rounds.size() > 8) { s.loop = rounds.back().second; return s; }
        rounds.push_back({b, int(s.pcm.size())}); for (int i = first; i <= last; ++i) block(packed + i * 16, b, s.pcm);
    }
}

bool Bank::read(const uint8_t* d, size_t size) {
    *this = {}; if (size < 0x18 || std::memcmp(d, "XFSA", 4)) return false;
    kind = word(d + 4); id = word(d + 8); size = std::min<size_t>(size, size_t(word(d + 12)) + 0x800);         // some are a little longer than they say: the last table is cut short
    auto at = [&](int64_t field) { const int64_t to = field + int32_t(word(d + field)); return to >= 0 && to < int64_t(size) ? to : -1; };
    const int64_t block = at(0x14); if (block < 0 || block + 0x30 > int64_t(size)) return false;
    const int64_t packed = at(block), vab = at(block + 0x2C); if (packed < 0 || vab < 0 || vab + 0x820 > int64_t(size) || std::memcmp(d + vab, "pBAV", 4)) return false;
    const uint8_t* v = d + vab; const int filled = half(v + 18), recordings = half(v + 22); const int64_t sizes = vab + 0x820 + filled * 512;
    if (sizes + (recordings + 1) * 2 > int64_t(size) || recordings > 254) return false;
    volume = v[24]; int next = 0;
    for (int i = 0; i < 128; ++i) {
        const uint8_t* p = v + 32 + i * 16; if (!p[0]) continue;
        if (next == filled || p[0] > 16) return false;
        programs[size_t(i)] = {p[0], p[1], p[4], next++ * 16};
    }
    for (int i = 0; i < filled * 16; ++i) {
        const uint8_t* t = v + 0x820 + i * 32; const int n = half(t + 22); if (n > recordings) return false;
        tones.push_back({t[0], t[1], t[2], t[3], t[4], t[5], t[6], t[7], t[12], t[13], half(t + 16), half(t + 18), n ? n : -1});
    }
    int64_t from = packed; samples.resize(1);
    for (int i = 0; i <= recordings; ++i) {
        const int64_t bytes = half(d + sizes + i * 2) * 8; if (from + bytes > int64_t(size)) return false;
        if (i) samples.push_back(unpack(d + from, size_t(bytes)));
        from += bytes;
    }
    std::array<int64_t, 10> starts{}; for (int i = 0; i < 10; ++i) if (word(d + block + 4 + i * 4)) starts[size_t(i)] = at(block + 4 + i * 4);
    for (size_t i = 0; i < 10; ++i) if (const int64_t start = starts[i]) {
        int64_t end = vab > start ? vab : int64_t(size); for (int64_t other : starts) if (other > start) end = std::min(end, other);
        if (start < 0 || end - start < 17 || std::memcmp(d + start, "pQES", 4) || d[start + 7] != 1) return false;
        songs[i].assign(d + start, d + end);
    }
    return true;
}

int Bank::sound(int number) const {
    int found = -1; if (number < 1 || number > 2500) return -1;
    for (int i = 0; i < 255; ++i) {                     // 16 programs of 16 tones; the search ends at the first number that is too high
        const Program& p = programs[size_t(i >> 4)]; if (!p.tones) continue;
        const int here = tones[size_t(p.first + (i & 15))].id(); if (here > 2500) break;
        if (here == number) found = p.first + (i & 15);
    }
    return found;
}
}
