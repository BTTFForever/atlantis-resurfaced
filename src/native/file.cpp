// Disc files: reads come straight from the disc image, so nothing waits for a drive and speech and music are not
// interrupted by loading. Movies and speech have their own readers (movie.cpp, speech.cpp).
#include "native.h"
#include "calls.h"
#include "wall.h"
#include <algorithm>
#include <cstdio>
#include <mutex>
#include <thread>
#include <vector>
namespace atl {
namespace {
constexpr u32 state = at(0x8009a438, 0x8009a7b8), sectors_left = state + 2, sectors = state + 4, wait_frames = state + 6, reading = state + 8,
              error = state + 0x18, last_sync = state + 0x1c, queue = state + 0x38, current = state + 0x1b8,
              handlers = at(0x80096310, 0x80096690), waiting = at(0x80096350, 0x800966d0), tidy_wanted = at(0x800963e2, 0x80096767),
              stream = at(0x80096948, 0x80096cc8);
constexpr u32 vsync = at(0x8006fd98, 0x80070094), run_sound = at(0x800650cc, 0x800653a4);
constexpr u32 DONE = 0x4e415456, QUEUE_LENGTH = 32, QUEUE_ENTRY = 12;       // "NATV": this read was done by read_sectors
enum { IDLE = 0, BUSY = 1 };

// From a drive: only what is needed now, 64 sectors at a time, and the rest meanwhile by a thread, so that later the drive is there for speech and movies alone.
const u8* pieces_of(ptrdiff_t file, u32 lba, u32 bytes, u32 first, u32 count) {
    constexpr u32 Piece = 64; struct Held { std::mutex lock; std::vector<u8> data, there; }; static Held held[2]; Held& h = held[file];
    const auto fetch = [&h, lba](shell::Disc& d, u32 piece) {
        { std::lock_guard l(h.lock); if (h.there[piece]) return true; } const u32 at = piece * Piece, n = std::min(u32(Piece), u32(h.data.size() / 2048) - at); std::vector<u8> b(n * 2048); if (!d.data(lba + at, n, b.data())) return false;
        std::lock_guard l(h.lock); if (!h.there[piece]) { std::memcpy(&h.data[at * 2048], b.data(), b.size()); h.there[piece] = 1; } return true;
    };
    if (h.data.empty()) {
        h.data.resize((bytes + 2047) / 2048 * 2048); h.there.resize(h.data.size() / 2048 / Piece + 1);
        std::thread([&h, fetch] { shell::Disc d; if (!shell::open_again(d)) return; for (u32 i = 0; i * Piece < h.data.size() / 2048; ++i) { d.let_others(); if (!fetch(d, i)) return; } std::fprintf(stderr, "[disc] %u KB of the game are in memory now\n", u32(h.data.size() >> 10)); }).detach();
    }
    for (u32 p = first / Piece; p <= (first + count - 1) / Piece; ++p) if (!fetch(shell::disc(), p)) return nullptr;
    return &h.data[first * 2048];
}

struct DiscFile { const char* path; u32 lba = 0, bytes = 0; std::vector<u8> data; };
const u8* sectors_of(u32 lba, u32 count) {
    static DiscFile files[] = {{"GFXFILE.BIN"}, {"OVERLAY.BIN"}};           // whole files are kept: 33 MB, read once
    for (DiscFile& f : files) {
        if (!f.bytes && !shell::disc().find(f.path, f.lba, f.bytes)) continue;
        if (lba < f.lba || (lba - f.lba + count) * 2048ull > (f.bytes + 2047) / 2048 * 2048ull) continue;
        if (shell::disc().in_drive()) return pieces_of(&f - files, f.lba, f.bytes, lba - f.lba, count);
        if (f.data.empty()) {
            f.data.resize((f.bytes + 2047) / 2048 * 2048);
            if (!shell::disc().data(f.lba, u32(f.data.size() / 2048), f.data.data())) { f.data.clear(); return nullptr; }
        }
        return f.data.data() + (lba - f.lba) * 2048;
    }
    std::fprintf(stderr, "[native] sectors %u+%u are in no known file\n", lba, count);
    return nullptr;
}
bool read_sectors(u32 lba, u32 to, u32 count) {
    if (!count) return true;
    const u8* const from = sectors_of(lba, count); if (from) copy_in(to, from, count * 2048); return from != nullptr;
}

}
const u8* disc_sectors(u32 first, u32 count) { return sectors_of(first, count); }
namespace {
u32 update(); u32 wait();

u32 read_start() {
    if (r16(state) == BUSY) return 1;
    const u32 count = u32(s32(arg(2) + 2047) >> 11);
    if (!read_sectors(arg(0), arg(1), count)) return 0;
    w16(state, BUSY); w16(wait_frames, 0); w16(sectors_left, count); w16(sectors, count); w32(reading, arg(0)); w32(last_sync, DONE);
    return 2;
}

u32 check_read() {
    if (const s16 left = s16(r16(wait_frames))) { w16(wait_frames, left - 1); if (left == 1) w16(state, IDLE); }
    if (r16(state) != BUSY) return 0;
    to::DrawSync();
    const u32 entry = r32(current), type = u32(s32(s8(r8(entry)))), what = r32(entry + 8);
    w16(state, IDLE); w16(wait_frames, 0); w32(error, 0); w32(reading, 0); w32(last_sync, 0); w16(sectors_left, 0);
    w8(entry, 0xff);
    if (const u32 done = r32(handlers + type * 16 + 4)) guest(done, what);
    return 0;
}

u32 update() {
    if (r16(state) != IDLE) { check_read(); return 0; }
    if (const u32 left = r16(wait_frames)) { w16(wait_frames, left - 1); return 1; }
    u32 next = 0, best = 0;
    for (u32 i = 0, e = queue; i < QUEUE_LENGTH; ++i, e += QUEUE_ENTRY)
        if (r8(e) != 0xff && (!next || r32(e + 4) <= best)) { next = e; best = r32(e + 4); }
    // The original waited for speech or music to fade before it could load. A stream that is already playing now
    // carries on; a new one still starts only when nothing is left to load.
    if (!next || (r16(stream) & 1)) to::stream_update();
    if (!next) return 1;
    w32(current, next);
    guest(r32(handlers + u32(s32(s8(r8(next)))) * 16), r32(next + 8));
    return 0;
}

u32 busy() {
    if (r16(state)) return 1;
    for (u32 i = 0; i < QUEUE_LENGTH; ++i) if (r8(queue + i * QUEUE_ENTRY) != 0xff) return 1;
    return 0;
}

u32 wait() {
    update();
    if (r8(waiting) || !busy()) return 1;
    w8(waiting, 1);
    for (int tries = 0; tries < 1200 && busy(); ++tries) {
        guest(vsync, 0); guest(run_sound); to::update_released_memory(); to::tidy_memory(u32(s32(s8(r8(tidy_wanted)))), 0);
        update(); if (r16(state) == BUSY) update();     // start and finish in the same frame
    }
    w8(waiting, 0);
    return 1;
}

// EDL type 2: bits are taken lowest first from big-endian words.
struct Bits {
    u32 at, have = 0; uint64_t bits = 0;
    u32 take(u32 n) {
        if (have < n) { const u32 v = __builtin_bswap32(r32(at)); at += 4; bits |= uint64_t(v) << have; have += 32; }
        const u32 v = u32(bits & ((1ull << n) - 1)); bits >>= n; have -= n; return v;
    }
};
}

const u8* disc_data(u32 sector, u32 count) { return sectors_of(sector, count); }
void add_file() {
    add("file", "read_disc_now", at(0x800676cc, 0x800679a4), by_table<to::read_disc_now>);
    add("file", "read_disc_start", at(0x800677a4, 0x80067a7c), read_start);
    add("file", "read_disc_cancel", at(0x8006787c, 0x80067b54), by_table<to::read_disc_cancel>);
    add("file", "load_queue_check_read", at(0x80067920, 0x80067bf8), check_read);
    add("file", "load_queue_update", at(0x80067d84, 0x8006805c), update);
    add("file", "load_queue_wait", at(0x80067edc, 0x800681b4), wait);
    add("file", "load_queue_busy", at(0x80067d3c, 0x80068014), busy);
    add("file", "load_queue_add", at(0x80067bb0, 0x80067e88), by_table<to::load_queue_add>);
    add("file", "load_queue_remove", at(0x80067cf0, 0x80067fc8), by_table<to::load_queue_remove>);
    add("file", "edl_unpack", at(0x80062c34, 0x80062ee4), by_table<to::edl_unpack>);
}
}

// For the other files: calls.h.
namespace atl::to {
u32 load_queue_remove(u32 a0, u32 a1) {
    for (u32 i = 0, e = queue; i < QUEUE_LENGTH; ++i, e += QUEUE_ENTRY)
        if (u32(s32(s8(r8(e)))) == a0 && r32(e + 8) == a1) w8(e, 0xff);
    return 0;
}
u32 load_queue_add(u32 a0, u32 a1, u32 a2) {
    const u32 type = a0, what = a1, priority = a2;
    u32 empty = 0;
    for (u32 i = 0, e = queue; i < QUEUE_LENGTH; ++i, e += QUEUE_ENTRY) {
        const s32 t = s8(r8(e));
        if (u32(t) == type && r32(e + 8) == what) return 0;
        if (t == -1 && !empty) empty = e;
    }
    if (!empty) return 0;
    w8(empty, type); w32(empty + 8, what); w32(empty + 4, priority);
    return 1;
}
u32 read_disc_cancel() {
    if (r16(state)) { w16(state, IDLE); w32(reading, 0); w32(last_sync, 0); }
    return 0;
}
u32 read_disc_now(u32 a0, u32 a1, u32 a2) {                                        // (sector, destination, bytes)
    const u32 lba = a0, to = a1, bytes = a2;
    if (r16(state)) wait();
    to::stream_command(4, 0, 0xff, 0x20);
    if (!read_sectors(lba, to, u32(s32(bytes + 2047) >> 11))) return 0;
    w32(error, 0);
    return 1;
}
u32 edl_unpack(u32 a0) {
    const u32 to = r32(a0); Bits in{r32(a0 + 4) + 12}; std::vector<u8> out;
    constexpr size_t LIMIT = 0x200000;                  // more than the game's whole memory: damaged data
    while (out.size() < LIMIT) {
        if (!in.take(1)) { out.push_back(u8(in.take(8))); continue; }
        u32 length, high = 0; bool far = true;
        if (!in.take(1)) {
            const u32 a = in.take(1);
            length = in.take(1) ? (a + 3) * 2 + in.take(1) : a + 4;
            if (length == 9) { for (u32 n = in.take(4) * 4 + 12; n; --n) out.push_back(u8(in.take(8))); continue; }
        } else if (!in.take(1)) { length = 2; far = false; }
        else if (!in.take(1)) length = 3;
        else { length = in.take(8); if (!length) break; length += 8; }
        if (far && in.take(1)) {
            high = in.take(1);
            if (in.take(1)) { high = high * 2 + in.take(1) + 4; if (!in.take(1)) high = high * 2 + in.take(1); }
            else if (!high) high = in.take(1) + 2;
        }
        const size_t back = high * 256 + in.take(8) + 1;
        for (; length; --length) out.push_back(back <= out.size() ? out[out.size() - back] : r8(to + u32(out.size() - back)));
    }
    copy_in(to, out.data(), u32(out.size()));
    return 0;
}
}
