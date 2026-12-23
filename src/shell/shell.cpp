#include "shell.h"
#include "../native/native.h"
#include "../native/sound.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <vector>
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
namespace fs = std::filesystem;
#ifdef ATLANTIS_EU
static constexpr const char Program[] = "SCES_035.33"; static constexpr uint32_t Refreshes = 0x80092054; static constexpr double Rate = 50;
#else
static constexpr const char Program[] = "SCUS_946.36"; static constexpr uint32_t Refreshes = 0x80091ce4; static constexpr double Rate = 60000.0 / 1001;
#endif

namespace shell {
Options options; bool in_a_hurry = false;
alignas(16) uint8_t memory[MemoryBytes], fast_memory[FastBytes]; uint16_t pictures[1024 * 512]; Registers registers;
static Disc player_disc;
Disc& disc() { return player_disc; }
bool open_again(Disc& another) { return another.open(options.disc); }

bool open_disc(std::string& why) {
    uint32_t sector, bytes; if (options.disc.empty() || !player_disc.open(options.disc)) { why = "The disc image can't be read:\n" + options.disc; return false; }
    if (!player_disc.find(Program, sector, bytes) || bytes < 4096 || bytes > MemoryBytes) { why = std::string("This isn't the disc this program is for: it has no ") + Program + "."; return false; }
    std::vector<uint8_t> b((size_t(bytes) + 2047) / 2048 * 2048); if (!player_disc.data(sector, uint32_t(b.size() / 2048), b.data()) || std::memcmp(b.data(), "PS-X EXE", 8)) { why = "The game program on the disc can't be read."; return false; }
    uint32_t to, size; std::memcpy(&to, &b[0x18], 4); std::memcpy(&size, &b[0x1c], 4); to &= 0x1fffffff;
    if (size > b.size() - 2048 || to > MemoryBytes || size > MemoryBytes - to) { why = "The game program on the disc is damaged."; return false; }
    std::memcpy(memory + to, &b[2048], size); return true;
}
void run() {
    atl::add_everything(); registers.gpr[29] = 0x801ffff0; atl::guest(0x80010008); leave();
}

// ---- The clock. While tests steer the game it does not run by itself: it goes on by one with each refresh the game waits for, so every run is the same.
namespace {
double seconds() { static const double each = [] { LARGE_INTEGER f; QueryPerformanceFrequency(&f); return 1.0 / double(f.QuadPart); }(); LARGE_INTEGER n; QueryPerformanceCounter(&n); return double(n.QuadPart) * each; }
double zero = 0; uint32_t counted = 0, waited_last = 0;                // when refresh number 0 was
uint32_t due() {                                        // held up for longer than a second (the computer slept, the window was dragged): that time never was
    if (!options.control_port) if (const double late = (seconds() - zero) * Rate - counted; late > Rate) zero += (late - 1) / Rate;
    return uint32_t((seconds() - zero) * Rate);
}
void rest(double until) {
    static const HANDLE timer = CreateWaitableTimerExW(nullptr, nullptr, 2 /* high resolution */, TIMER_ALL_ACCESS);
    for (double left; (left = until - seconds()) > 0;) {
        LARGE_INTEGER t; t.QuadPart = -int64_t((left - 0.0007) * 1e7); if (left > 0.001 && timer && SetWaitableTimer(timer, &t, 0, nullptr, nullptr, FALSE)) WaitForSingleObject(timer, 100); else YieldProcessor();
    }
}
void go_to(uint32_t number) {
    while (int32_t(number - counted) > 0) {
        if (!in_a_hurry) rest(zero + (counted + 1) / Rate);
        if (options.control_port) { ++counted; if (in_a_hurry || due() > counted + 6) zero = seconds() - counted / Rate; } else counted = std::max(counted + 1, due());
        write(Refreshes, counted); each_refresh(); snd::each_refresh();
    }
}
}
void restart_clock() { counted = waited_last = read<uint32_t>(Refreshes); zero = seconds() - counted / Rate; }
uint32_t wait_for_refresh(int32_t mode) {
    if (!zero) restart_clock();
    if (mode < 0) { if (!options.control_port) { counted = std::max(counted, due()); write(Refreshes, counted); } return counted; }
    if (mode == 1) return 0;
    go_to(waited_last + (mode ? uint32_t(mode) - 1 : 0)); go_to(counted + 1); waited_last = counted; return 0;
}

// ---- Memory cards
namespace { struct Card { std::vector<uint8_t> b; bool read = false, changed = false; } cards[2]; constexpr size_t CardBytes = 128 * 1024;
fs::path card_file(int n) { const std::string f = options.cards + "/card" + char('1' + n) + ".mcd"; return fs::path(std::u8string(f.begin(), f.end())); }
Card& card(int n) {
    Card& c = cards[n & 1]; if (c.read) return c;
    c.read = true; std::ifstream f(card_file(n & 1), std::ios::binary); c.b.assign(CardBytes, 0); f.read(reinterpret_cast<char*>(c.b.data()), std::streamsize(CardBytes));
    if (f.gcount() == std::streamsize(CardBytes)) return c;
    if (f.gcount()) { std::fprintf(stderr, "[card] card %d is damaged, it is left alone\n", (n & 1) + 1); c.b.clear(); return c; }
    std::fill(c.b.begin(), c.b.end(), uint8_t(0)); uint8_t* b = c.b.data(); const auto sum = [&](int frame) { uint8_t x = 0; for (int i = 0; i < 127; ++i) x ^= b[frame * 128 + i]; b[frame * 128 + 127] = x; };   // a new one, formatted
    for (int k : {0, 63}) { b[k * 128] = 'M'; b[k * 128 + 1] = 'C'; sum(k); }
    for (int k = 1; k < 16; ++k) { b[k * 128] = 0xa0; b[k * 128 + 8] = b[k * 128 + 9] = 0xff; sum(k); }
    for (int k = 16; k < 36; ++k) { std::memset(b + k * 128, 0xff, 4); b[k * 128 + 8] = b[k * 128 + 9] = 0xff; sum(k); }
    return c;
} }
bool card_there(int n) { return !card(n).b.empty(); }
bool card_read(int n, int part, uint8_t* to) { Card& c = card(n); if (c.b.empty() || part < 0 || part > 1023) return false; std::memcpy(to, &c.b[size_t(part) * 128], 128); return true; }
bool card_write(int n, int part, const uint8_t* from) { Card& c = card(n); if (c.b.empty() || part < 0 || part > 1023) return false; std::memcpy(&c.b[size_t(part) * 128], from, 128); c.changed = true; return true; }
void card_keep(int n) {                             // written beside the old one first: a crash never leaves half a card
    Card& c = card(n); if (!c.changed) return;
    std::error_code e; const fs::path to = card_file(n & 1); fs::path part = to; part += "~"; fs::create_directories(to.parent_path(), e);
    { std::ofstream f(part, std::ios::binary); f.write(reinterpret_cast<const char*>(c.b.data()), std::streamsize(c.b.size())); if (!f.flush()) { std::fprintf(stderr, "[card] card %d could not be written\n", (n & 1) + 1); return; } }
    if (MoveFileExW(part.c_str(), to.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) c.changed = false; else std::fprintf(stderr, "[card] card %d could not be replaced\n", (n & 1) + 1);
}
}
