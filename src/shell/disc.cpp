#include "disc.h"
#include <cstring>
#include <filesystem>
#include <strings.h>
#include "../media/movie.h"
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
namespace fs = std::filesystem;
namespace shell {
static fs::path from_utf8(const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); }
static fs::path data_track(const fs::path& p) {         // the first FILE of a .cue
    if (strcasecmp(p.extension().string().c_str(), ".cue")) return p;
    std::ifstream f(p); std::string l;
    while (std::getline(f, l)) if (const size_t a = l.find('"'), b = l.rfind('"'); l.find("FILE") != l.npos && a != l.npos && b > a) {
        const std::string name = l.substr(a + 1, b - a - 1); std::error_code e; fs::path q = p.parent_path() / from_utf8(name); if (fs::exists(q, e)) return q;
        q = p.parent_path() / fs::path(name); return fs::exists(q, e) ? q : fs::path();
    }
    return {};
}
bool Disc::open(const std::string& utf8) {
    file.close(); file.clear(); if (drive = cd::reader(utf8); drive) { apart = 0; bytes = 2352; head = 24; uint8_t b[2048]; return data(16, 1, b) && !std::memcmp(b + 1, "CD001", 5); }
    const fs::path p = data_track(from_utf8(utf8)); if (p.empty()) return false;
    file.open(p, std::ios::binary); if (!file) return false;
    apart = 0; if (char m[8] = {}; file.read(m, 8) && !std::memcmp(m, "MComprHD", 8)) { if (!packed.open(std::move(file))) return false; apart = int(packed.unit); }
    static constexpr int kinds[][2] = {{2352, 24}, {2352, 16}, {2048, 0}, {2336, 8}}; uint8_t b[2048];
    for (const auto& k : kinds) { bytes = k[0]; head = k[1]; if ((!apart || bytes <= apart) && data(16, 1, b) && !std::memcmp(b + 1, "CD001", 5)) return true; }
    return false;
}
bool Disc::sectors(uint32_t first, uint32_t count, char* to) {
    if (drive) { for (uint32_t i = 0; i < count; ++i, to += bytes) if (!drive->read(first + i, reinterpret_cast<uint8_t*>(to))) return false; return true; }
    if (apart) { for (uint32_t i = 0; i < count; ++i, to += bytes) if (!packed.read(uint64_t(first + i) * unsigned(apart), uint32_t(bytes), to)) return false; return true; }
    file.clear(); file.seekg(std::streamoff(first) * bytes); file.read(to, std::streamsize(count) * bytes); return file.gcount() >= std::streamoff(count - 1) * bytes + head + 2048;       // the last sector may lack its end
}
bool Disc::data(uint32_t sector, uint32_t count, void* to) {
    std::vector<char> part; uint8_t* out = static_cast<uint8_t*>(to);
    while (count) {
        const uint32_t n = count < 512 ? count : 512; part.resize(size_t(n) * bytes); if (!sectors(sector, n, part.data())) return false;
        for (uint32_t i = 0; i < n; ++i, out += 2048) std::memcpy(out, &part[size_t(i) * bytes + head], 2048);
        sector += n; count -= n;
    }
    return true;
}
bool Disc::raw(uint32_t sector, uint8_t* to) {
    if (drive) drive->streamed = GetTickCount64();
    char part[2352] = {}; if (!sectors(sector, 1, part)) return false;
    if (cut()) { media::from_iso(reinterpret_cast<uint8_t*>(part), to); return true; }
    std::memset(to, 0, 2352); std::memcpy(to + 2352 - bytes, part, size_t(bytes)); return true;       // 2336: all but the first 16
}
void Disc::let_others() { while (drive && GetTickCount64() - drive->streamed < 1500) Sleep(100); }
bool Disc::find(const char* name, uint32_t& sector, uint32_t& size) {
    const auto word = [](const uint8_t* p) { return p[0] | p[1] << 8 | p[2] << 16 | uint32_t(p[3]) << 24; };
    uint8_t v[2048]; if (!data(16, 1, v)) return false;
    const uint32_t all = word(v + 156 + 10); if (all > 1 << 20) return false;
    std::vector<uint8_t> d((size_t(all) + 2047) / 2048 * 2048); if (!data(word(v + 156 + 2), uint32_t(d.size() / 2048), d.data())) return false;
    for (size_t o = 0; o + 33 < d.size();) {
        const uint8_t length = d[o], n = d[o + 32]; if (!length) { o = (o / 2048 + 1) * 2048; continue; } if (o + 33 + n > d.size()) break;
        std::string s(reinterpret_cast<char*>(&d[o + 33]), n); s = s.substr(0, s.find(';'));
        if (!strcasecmp(s.c_str(), name)) { sector = word(&d[o + 2]); size = word(&d[o + 10]); return true; }
        o += length;
    }
    return false;
}
}
