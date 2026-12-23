#include "chd.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <map>
#include <mutex>
#include <string>
#include <lzma.h>
#include <zlib.h>
#include <zstd.h>
namespace chd {
namespace {
enum : uint8_t { Plain = 4, Same = 5, Parent = 6, Few = 7, Many = 8, SameAgain = 9, SameNext = 10 };       // 0 to 3: packed, by the file's first to fourth way
uint64_t big(const uint8_t* p, int n) { uint64_t v = 0; while (n--) v = v << 8 | *p++; return v; }
constexpr uint32_t name(const char (&s)[5]) { return uint32_t(uint8_t(s[0])) << 24 | uint32_t(uint8_t(s[1])) << 16 | uint32_t(uint8_t(s[2])) << 8 | uint8_t(s[3]); }
struct Bits {
    const std::vector<uint8_t>& b; size_t at = 0;
    uint32_t get(int n) { uint32_t v = 0; while (n--) { v = v << 1 | (at / 8 < b.size() ? b[at / 8] >> (7 - at % 8) & 1 : 0); ++at; } return v; }
};
struct Codes {                                          // of the map: 16 kinds, up to 8 bits each; the longest codes have the lowest numbers
    uint8_t kind[256] = {}, length[256] = {}; bool good = false;
    explicit Codes(Bits& in) {
        int n[16] = {}, i = 0; while (i < 16) { int v = int(in.get(4)), times = 1; if (v == 1) { v = int(in.get(4)); if (v != 1) times = int(in.get(4)) + 3; } while (times-- && i < 16) n[i++] = v; }
        uint32_t many[33] = {}, start = 0; for (int v : n) { if (v > 8) return; ++many[v]; }
        for (int l = 32; l; --l) { const uint32_t next = (start + many[l]) >> 1; many[l] = start; start = next; }
        for (i = 0; i < 16; ++i) if (n[i]) { const uint32_t c = many[n[i]]++ << (8 - n[i]); for (uint32_t k = 0; k < 1u << (8 - n[i]); ++k) if (c + k < 256) { kind[c + k] = uint8_t(i); length[c + k] = uint8_t(n[i]); } }
        good = true;
    }
    uint32_t next(Bits& in) const { Bits ahead = in; const uint32_t c = ahead.get(8); in.at += length[c] ? length[c] : 8; return kind[c]; }
};
bool inflate_raw(const uint8_t* from, uint32_t n, uint8_t* to, uint32_t size) {
    z_stream z{}; z.next_in = const_cast<Bytef*>(from); z.avail_in = n; z.next_out = to; z.avail_out = size; if (inflateInit2(&z, -15) != Z_OK) return false; inflate(&z, Z_FINISH); inflateEnd(&z); return z.total_out == size;
}
bool unlzma(const uint8_t* from, uint32_t n, uint8_t* to, uint32_t size) {
    lzma_options_lzma o{}; o.dict_size = 1 << 26; o.lc = 3; o.lp = 0; o.pb = 2; const lzma_filter f[] = {{LZMA_FILTER_LZMA1, &o}, {LZMA_VLI_UNKNOWN, nullptr}};       // the dictionary may be larger than what packed it had
    o.dict_size = std::max(4096u, size); lzma_stream s = LZMA_STREAM_INIT; if (lzma_raw_decoder(&s, f) != LZMA_OK) return false;
    s.next_in = from; s.avail_in = n; s.next_out = to; s.avail_out = size; while (s.avail_out && lzma_code(&s, LZMA_RUN) == LZMA_OK) {} const bool all = !s.avail_out; lzma_end(&s); return all;
}
}
struct File::Map { struct Hunk { uint8_t kind; uint32_t bytes; uint64_t at; }; std::vector<Hunk> hunks; uint32_t ways[4], hunk, unit; };
bool File::open(std::ifstream&& from) {
    file = std::move(from); uint8_t h[124]; now = -1; file.clear(); file.seekg(0); if (!file.read(reinterpret_cast<char*>(h), 124) || std::memcmp(h, "MComprHD", 8) || big(h + 12, 4) != 5) return false;
    static std::mutex lock; static std::map<std::string, std::shared_ptr<const Map>> known; std::lock_guard l(lock); const std::string id(reinterpret_cast<char*>(h), 124);     // every spoken line opens the disc again
    if (auto& k = known[id]) map = k; else {
        auto m = std::make_shared<Map>(); for (int i = 0; i < 4; ++i) m->ways[i] = uint32_t(big(h + 16 + i * 4, 4)); m->hunk = uint32_t(big(h + 56, 4)); m->unit = uint32_t(big(h + 60, 4));
        const uint64_t all = big(h + 32, 8), at = big(h + 40, 8); if (!m->hunk || m->hunk > 1 << 20 || !m->unit || m->hunk % m->unit || all / m->hunk > 1 << 22 || std::any_of(h + 104, h + 124, [](uint8_t b) { return b; })) return false;      // the last: only the difference to another file
        m->hunks.resize(size_t((all + m->hunk - 1) / m->hunk)); std::vector<uint8_t> b; file.seekg(std::streamoff(at));
        if (!m->ways[0]) {
            b.resize(m->hunks.size() * 4); if (!file.read(reinterpret_cast<char*>(b.data()), std::streamsize(b.size()))) return false;
            for (size_t i = 0; i < m->hunks.size(); ++i) m->hunks[i] = {Plain, m->hunk, big(&b[i * 4], 4) * m->hunk};
        } else {
            uint8_t q[16]; if (!file.read(reinterpret_cast<char*>(q), 16)) return false; const uint32_t n = uint32_t(big(q, 4)); if (n > 1 << 26) return false; b.resize(n); if (!file.read(reinterpret_cast<char*>(b.data()), n)) return false;
            Bits in{b}; const Codes codes(in); if (!codes.good) return false; uint8_t last = 0; uint32_t times = 0;
            for (auto& k : m->hunks) {
                if (times) --times; else if (const uint32_t c = codes.next(in); c == Few) times = 2 + codes.next(in); else if (c == Many) { times = 18 + (codes.next(in) << 4); times += codes.next(in); } else last = uint8_t(c);
                k.kind = last;
            }
            uint64_t place = big(q + 4, 6), same = 0;
            for (auto& k : m->hunks) {
                if (k.kind <= Plain) { k.bytes = k.kind == Plain ? m->hunk : in.get(q[12]); k.at = place; place += k.bytes; in.get(16); }
                else if (k.kind == Same) k.at = same = in.get(q[13]); else if (k.kind == SameAgain) { k.kind = Same; k.at = same; } else if (k.kind == SameNext) { k.kind = Same; k.at = ++same; } else k.kind = Parent;
            }
        }
        map = k = m;
    }
    unit = map->unit; return true;
}
bool File::unpack(uint32_t n) {
    if (now == n) return true; if (n >= map->hunks.size()) return false; auto k = map->hunks[n]; for (int i = 0; k.kind == Same; ++i) { if (i > 8 || k.at >= map->hunks.size()) return false; k = map->hunks[size_t(k.at)]; }
    if (k.kind > Plain || k.bytes > map->hunk * 2) return false; now = -1; block.resize(map->hunk); packed.resize(k.bytes + 1); file.clear(); file.seekg(std::streamoff(k.at)); if (!file.read(reinterpret_cast<char*>(packed.data()), k.bytes)) return false;
    if (k.kind == Plain) std::memcpy(block.data(), packed.data(), block.size());
    else {
        const uint32_t way = map->ways[k.kind]; const bool cd = way >> 16 == (name("cd  ") >> 16); bool good = false;
        // Of a CD: which sectors had a regular head (a bit each), the length of the packed sectors, then these, one after the other, then the 96 bytes after each, which nobody needs
        const uint32_t sectors = cd ? map->hunk / 2448 : 0, bits = (sectors + 7) / 8, head = cd ? bits + (map->hunk < 65536 ? 2 : 3) : 0; if (head > k.bytes) return false;
        const uint32_t size = cd ? sectors * 2352 : map->hunk, bytes = cd ? std::min(k.bytes - head, uint32_t(big(&packed[bits], int(head - bits)))) : k.bytes; std::vector<uint8_t> all(size); const uint8_t* const from = &packed[head];
        if (way == name("cdlz") || way == name("lzma")) good = unlzma(from, bytes, all.data(), size); else if (way == name("cdzl") || way == name("zlib")) good = inflate_raw(from, bytes, all.data(), size);
        else if (way == name("cdzs") || way == name("zstd")) good = ZSTD_decompress(all.data(), size, from, bytes) == size;
        if (!good) { std::fprintf(stderr, "[disc] a block of the .chd can't be unpacked (%08x)\n", unsigned(way)); return false; }
        if (!cd) block = std::move(all);
        else for (uint32_t i = 0; i < sectors; ++i) { uint8_t* const to = &block[size_t(i) * 2448]; std::memcpy(to, &all[size_t(i) * 2352], 2352); if (packed[i / 8] >> i % 8 & 1) { to[0] = to[11] = 0; std::memset(to + 1, 0xff, 10); } }      // the error correction is left out as well: nobody looks at it
    }
    now = n; return true;
}
bool File::read(uint64_t at, uint32_t bytes, void* to) {
    for (uint8_t* p = static_cast<uint8_t*>(to); bytes;) { const uint32_t from = uint32_t(at % map->hunk), n = std::min(bytes, map->hunk - from); if (!unpack(uint32_t(at / map->hunk))) return false; std::memcpy(p, &block[from], n); p += n; at += n; bytes -= n; }
    return true;
}
}
