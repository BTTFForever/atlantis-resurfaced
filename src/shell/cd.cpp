#include "cd.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <map>
#include <mutex>
#include <set>
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
namespace cd {
namespace {
constexpr uint32_t Raw = 2352, Most = 26, Gap = 150;    // Most: what Windows reads at once, 64 KB. Gap: two seconds between data and sound tracks, part of neither
constexpr DWORD Table = 0x24000, RawRead = 0x2403E, Speed = 0x24060;      // IOCTL_CDROM_READ_TOC, _RAW_READ, _SET_SPEED
struct Open {
    HANDLE h; explicit Open(wchar_t letter) : h(CreateFileW((std::wstring(L"\\\\.\\") + letter + L":").c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr)) {}
    ~Open() { if (h != INVALID_HANDLE_VALUE) CloseHandle(h); } Open(const Open&) = delete; Open& operator=(const Open&) = delete;
    explicit operator bool() const { return h != INVALID_HANDLE_VALUE; }
    bool read(uint32_t sector, uint32_t count, uint8_t* to) {
        struct { LONGLONG at; ULONG count; int kind; } ask{LONGLONG(sector) * 2048, count, 0};      // kind 0: sectors with their heads, of either form
        DWORD got = 0; return DeviceIoControl(h, RawRead, &ask, sizeof ask, to, count * Raw, &got, nullptr) && got == count * Raw;
    }
    void speed(USHORT kilobytes) { struct { int kind; USHORT read, write; int rotation; } s{0, kilobytes, 0xffff, 0}; DWORD got; DeviceIoControl(h, Speed, &s, sizeof s, nullptr, 0, &got, nullptr); }     // not every drive obeys
    uint32_t data_track() {                             // its sectors; 0: no disc, or a music disc
        uint8_t t[804] = {}; DWORD got = 0; if (!DeviceIoControl(h, Table, nullptr, 0, t, sizeof t, &got, nullptr) || got < 20 || !(t[5] & 4)) return 0;
        const auto start = [&](int i) { const uint8_t* q = t + 4 + i * 8; return uint32_t((q[5] * 60 + q[6]) * 75 + q[7]) - Gap; }; const uint32_t next = start(1);
        return (t[4 + 8 + 1] & 4) || t[4 + 8 + 2] == 0xaa ? next : next > Gap ? next - Gap : 0;
    }
};
uint32_t checksum(const uint8_t* p, size_t n) {
    static const auto table = [] { std::vector<uint32_t> t(256); for (uint32_t i = 0; i < 256; ++i) { uint32_t c = i; for (int k = 0; k < 8; ++k) c = c >> 1 ^ (c & 1 ? 0xd8018001u : 0); t[i] = c; } return t; }();
    uint32_t c = 0; while (n--) c = c >> 8 ^ table[(c ^ *p++) & 255]; return c;
}
}
bool intact(const uint8_t* s) {
    if (s[15] != 2) return true;
    const bool sound = s[18] & 0x20; uint32_t said; std::memcpy(&said, s + (sound ? 2348 : 2072), 4);      // sound: the longer kind of sector, whose checksum may be left out
    return (sound && !said) || checksum(s + 16, sound ? 2332 : 2056) == said;
}
std::vector<Drive> drives() {
    std::vector<Drive> all; const DWORD mask = GetLogicalDrives();
    for (int i = 0; i < 26; ++i) if (const wchar_t root[] = {wchar_t('A' + i), ':', '\\', 0}; mask >> i & 1 && GetDriveTypeW(root) == DRIVE_CDROM) if (Open d(root[0]); d) if (const uint32_t n = d.data_track()) all.push_back({root[0], n});
    return all;
}
bool copy(const Drive& from, const std::wstring& name, std::vector<uint32_t>& missing, Progress& p) {
    Open d(from.letter); if (!d) return false; const bool fresh = missing.empty();
    const HANDLE f = CreateFileW(name.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, fresh ? CREATE_ALWAYS : OPEN_EXISTING, 0, nullptr); if (f == INVALID_HANDLE_VALUE) return false;
    const auto put = [&](uint32_t sector, const uint8_t* b, uint32_t count) { LARGE_INTEGER at; at.QuadPart = LONGLONG(sector) * Raw; DWORD n; return SetFilePointerEx(f, at, nullptr, FILE_BEGIN) && WriteFile(f, b, count * Raw, &n, nullptr) && n == count * Raw; };
    std::vector<uint8_t> b(size_t(Most) * Raw); std::vector<uint32_t> bad; bool good = true; p.all = from.sectors; p.left = uint32_t(missing.size()); p.done = from.sectors - (fresh ? from.sectors : uint32_t(missing.size()));
    // A read that fails takes the drive many seconds. So first everything that reads well: at a scratch it jumps ahead, further each time, and later comes back from behind, towards the scratch.
    struct Hole { uint32_t from, to; }; std::vector<Hole> holes;
    if (fresh) {
        LARGE_INTEGER end; end.QuadPart = LONGLONG(from.sectors) * Raw; good = SetFilePointerEx(f, end, nullptr, FILE_BEGIN) && SetEndOfFile(f);        // is there room for it
        uint32_t jump = Most;
        for (uint32_t s = 0; s < from.sectors && good && !p.stop;) {
            const uint32_t n = std::min(Most, from.sectors - s);
            if (d.read(s, n, b.data())) {
                for (uint32_t i = 0; i < n; ++i) if (!intact(&b[size_t(i) * Raw])) { holes.push_back({s + i, s + i + 1}); ++p.left; }
                good = put(s, b.data(), n); s += n; p.done += n; if (jump > Most) jump = std::max(Most, jump - Most / 2); continue;
            }
            const uint32_t to = std::min(from.sectors, s + jump); holes.push_back({s, to}); p.left += to - s; p.done += to - s; s = to; jump = std::min(jump * 2, 1024u);
        }
        if (p.stop) { CloseHandle(f); return false; }
        p.second = true; std::vector<Hole> again;        // backwards through what was jumped over, in blocks, until a block fails
        for (Hole h : holes) {
            while (good && !p.stop && h.to - h.from >= Most && d.read(h.to - Most, Most, b.data())) {
                for (uint32_t i = 0; i < Most; ++i) if (!intact(&b[size_t(i) * Raw])) again.push_back({h.to - Most + i, h.to - Most + i + 1}); else --p.left;
                good = put(h.to - Most, b.data(), Most); h.to -= Most;
            }
            if (h.to > h.from) again.push_back(h);
        }
        for (const Hole& h : again) for (uint32_t s = h.from; s < h.to; ++s) missing.push_back(s);
        std::sort(missing.begin(), missing.end());
    }
    // What is left, one by one and slowly
    p.second = true; d.speed(706);                      // four times the speed of a music disc
    for (uint32_t s : missing) {
        if (good && !p.stop && d.read(s, 1, b.data()) && intact(b.data())) { good = put(s, b.data(), 1); --p.left; } else bad.push_back(s);
    }
    d.speed(0xffff); missing = bad; CloseHandle(f); return good;
}
namespace {
struct Player : Reader {
    std::mutex lock; Open d; std::vector<uint8_t> b = std::vector<uint8_t>(size_t(Most) * Raw); uint32_t from = 0, have = 0, last = 0, alone = 0; std::set<uint32_t> scratched; const uint32_t sectors;     // b: "have" sectors from "from" on; alone: up to here one by one
    explicit Player(wchar_t letter) : d(letter), sectors(d ? d.data_track() : 0) {}
    bool read(uint32_t s, uint8_t* to) override {
        std::lock_guard l(lock); const bool on = s == last + 1; last = s; if (s >= sectors) return false;
        if (s < from || s >= from + have) {
            // Films and the game's files lie in one piece: read ahead. Spoken lines have a sector here and there.
            const uint32_t n = on && s >= alone ? std::min(Most, sectors - s) : 1; from = s; have = 0; if (scratched.count(s)) { std::memset(to, 0, Raw); return true; }
            if (d.read(s, n, b.data())) have = n; else if (GetLastError() == ERROR_NOT_READY || GetLastError() == ERROR_NO_MEDIA_IN_DRIVE || GetLastError() == ERROR_MEDIA_CHANGED) return false;
            else if (n > 1) { alone = s + n; if (d.read(s, 1, b.data())) have = 1; }
            if (!have) { scratched.insert(s); std::fprintf(stderr, "[disc] sector %u is scratched\n", s); std::memset(to, 0, Raw); return true; }
        }
        const uint8_t* const p = &b[size_t(s - from) * Raw]; std::memcpy(to, p, Raw); return true;
    }
};
}
std::shared_ptr<Reader> reader(const std::string& name) {
    if (name.size() < 2 || name.size() > 3 || name[1] != ':' || (name.size() == 3 && name[2] != '\\' && name[2] != '/')) return {};
    static std::mutex lock; static std::map<char, std::shared_ptr<Player>> all; std::lock_guard l(lock); const char letter = char(name[0] & ~32); const wchar_t root[] = {wchar_t(letter), ':', '\\', 0}; auto& p = all[letter];
    if (letter < 'A' || letter > 'Z' || GetDriveTypeW(root) != DRIVE_CDROM) return {}; if (!p || !p->sectors) p = std::make_shared<Player>(wchar_t(letter)); return p->sectors ? p : nullptr;
}
}
