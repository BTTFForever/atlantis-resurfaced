// Movies: read from the disc image, unpacked and played by us; the pictures follow the sound. Replaces the game's play_movie, a loop that read, unpacked and showed
// them with the console's drive and movie chip. How the original does it: docs/SOUND.md, section 4.
//   ATLANTIS_MOVIE=7         tests: this movie, whichever is asked for
//   ATLANTIS_MOVIE_LOG=FILE  tests: a line per picture shown: refresh, seconds heard, picture, pictures left out, clock
#include "native.h"
#include "calls.h"
#include "sound.h"
#include "controls.h"
#include "movie.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace atl {
namespace {
std::string mounted;                                    // the disc image in the drive
constexpr u32 Table = at(0x8008c55c, 0x8008c8cc), Colour24 = at(0x80095c1b, 0x80095f8b), Buffer = at(0x800964c8, 0x8009684c), Memory = at(0x80096980, 0x80096d00),
              Pressed = at(0x80096a48, 0x80096dc8), Refreshes = at(0x80091ce4, 0x80092054);
constexpr u32 show_buffer = at(0x80067014, 0x800672ec), read_pad = at(0x800684b8, 0x80068790), vsync = at(0x8006fd98, 0x80070094);
constexpr double Rate = 15;                             // pictures a second, in all of them
constexpr size_t Ahead = 12;

struct Player {                                         // reads and unpacks on a thread of its own, a little ahead
    shell::Disc disc; snd::Stream sound{37800, 2}; std::mutex lock; std::condition_variable room; std::deque<media::Picture> ready; int last; std::atomic<bool> over{false}, bad{false}, stop{false}; int damaged = 0; std::thread worker;
    explicit Player(int count) : last(count) {}
    ~Player() { stop = true; room.notify_all(); if (worker.joinable()) worker.join(); }
    bool open() { return shell::open_again(disc); }
    void start(u32 sector) { worker = std::thread([this, sector] { read(sector); }); }
    void read(u32 sector) {
        media::Movie m; u8 raw[media::RawSector]; const u32 limit = sector + u32(last + 30) * 10; int number = 0;
        for (; sector < limit && number < last && !stop; ++sector) {
            if (!disc.raw(sector, raw)) { bad = true; break; }
            m.sector(raw); if (!m.sound.empty()) { sound.add(m.sound.data(), m.sound.size()); m.sound.clear(); }
            for (auto& p : m.pictures) { number = p.number; std::unique_lock l(lock); room.wait(l, [&] { return stop || ready.size() < Ahead; }); ready.push_back(std::move(p)); }
            m.pictures.clear();
        }
        damaged = m.damaged; sound.finish(); over = true;
    }
    bool take(int wanted, media::Picture& to, int& left_out) {              // the newest picture that is due
        std::lock_guard l(lock); bool got = false; while (!ready.empty() && ready.front().number <= wanted) { left_out += got; to = std::move(ready.front()); ready.pop_front(); got = true; }
        if (got) room.notify_one(); return got;
    }
};

u32 play_movie() {
    static const int only = [] { const char* e = std::getenv("ATLANTIS_MOVIE"); return e ? std::atoi(e) : -1; }(); static std::FILE* const log = [] { const char* e = std::getenv("ATLANTIS_MOVIE_LOG"); return e ? std::fopen(e, "a") : nullptr; }();
    const u32 args[2] = {arg(0), arg(1)}; const int number = only >= 0 ? only : int(args[0]); const u32 row = Table + u32(number) * 16; const int count = int(r32(row + 12)), wide = s16(r16(row + 6)), high = s16(r16(row + 8)), words = wide * 3 / 2;
    auto player = std::make_unique<Player>(count);
    if (number < 0 || number > 15 || !player->open()) { std::fprintf(stderr, "[movie] %d: the disc image can't be read, it is left out\n", number); return 0; }
    to::stream_command(4, 0, 0xff, 0x20); to::allocate_memory(Memory, u32(words * high * 2), 8, 0); const u32 memory = r32(Memory), area = cpu->gpr[29] - 0x40; if (!memory) { to::free_memory_by_tag(8); return 0; }
    struct Escape { bool before = controls::escape_starts; Escape() { controls::escape_starts = true; } ~Escape() { controls::escape_starts = before; } } escape;
    w8(Colour24, 1); to::set_display_mask(0); to::clear_screen_buffers(); player->start(r32(row));

    media::Picture picture; std::vector<u8> rgb; int shown = 0, left_out = 0; bool skipped = false, on = false; double frame = 1.0 / 60, heard = 0;
    for (int empty = 0; !skipped;) {
        to::read_pad(); if (shown && r32(Pressed) & 0x4008) { skipped = true; break; }
        // Shown at the next refresh but one: the game's picture is taken over there, so look that far ahead.
        const double before = heard; heard = player->sound.position(); if (heard > before) frame += (std::min(heard - before, 0.05) - frame) * 0.05;
        const int due = 1 + int((heard + frame) * Rate); if (due >= count) break;
        const bool next = player->take(due, picture, left_out);
        if (next && picture.wide == wide && picture.high == high) {
            // Europe has 256 lines. The original leaves all 16 black ones below; ours are above and below.
            rgb = picture.rgb(); copy_in(memory, rgb.data(), u32(rgb.size()));
            cpu->gpr[29] = area - 0x20; w16(area, 0); w16(area + 2, (r8(Buffer) ? 0 : 0x100) + at(0, 8)); w16(area + 4, u32(words)); w16(area + 6, u32(high)); to::LoadImage(area, memory); to::DrawSync(); cpu->gpr[29] = area + 0x40;
        } else if (player->over && ++empty > 60 && !next) break;            // the disc ended early
        guest(vsync, 0);
        if (next) { guest(show_buffer, u32(wide)); shown = picture.number; if (!on) { on = true; to::SetDispMask(1); } if (log) std::fprintf(log, "%u %.4f %d %d %.4f\n", r32(Refreshes), heard, picture.number, left_out, std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count()); }
    }
    const bool bad = player->bad; player.reset(); if (bad) std::fprintf(stderr, "[movie] %d: a sector could not be read\n", number);
    std::fprintf(stderr, "[movie] %d: %d of %d pictures, %d left out%s\n", number, shown, count, left_out, skipped ? ", skipped" : "");
    to::set_display_mask(0); to::DrawSync(); w8(Colour24, 0); guest(show_buffer, 0x200); to::clear_screen_buffers(); guest(vsync, 4); to::free_memory_by_tag(8);
    return 0;
}
}
// For the menus and the end of a level: everything stops, the movie plays, and the game's memory for pictures is made again. Below 0: the movie that is waiting, if any.
static u32 show_next() {                                // the picture just made, so many units wide
    const u32 width = arg(0); cpu->gpr[29] -= 0x20; const u32 env = cpu->gpr[29]; to::build_display_env(env, u32(s32(s8(r8(Buffer)))), width); to::PutDispEnv(env); cpu->gpr[29] += 0x20; w8(Buffer, r8(Buffer) ^ 1); return 0;
}
void add_movie() {
    add("movie", "play_movie", at(0x800675e8, 0x800678c0), play_movie); add("movie", "play_movie_and_restore", at(0x80063b18, 0x80063dc8), by_table<to::play_movie_and_restore>); add("movie", "movie_flip_screen", show_buffer, show_next);
}
}

// For the other files: calls.h.
namespace atl::to {
void play_movie_and_restore(u32 a0, u32 a1) {
    constexpr u32 Waiting = at(0x800956ac, 0x80095a1c), Packets = at(0x800964d0, 0x80096854), MayCatchUpLater = at(0x80095c1a, 0x80095f8a); s32 number = s32(a0); const u32 how = a1;
    if (number < 0) { number = s8(r8(Waiting)); w8(Waiting, 0xff); if (number < 0) return; }
    to::DrawSync(); to::read_pad(); to::stop_all_audio_and_loading(); to::tidy_memory(1, 0); to::free_memory(r32(Packets)); guest(at(0x80069ea4, 0x8006a1a0));      // stop all, tidy, free
    guest(at(0x800675e8, 0x800678c0), u32(number), how); to::allocate_primitive_memory(); guest(vsync, 0); w8(MayCatchUpLater, 1);
    for (int i = 0; i < 2; ++i) { guest(at(0x80069604, 0x80069900), 0); if (!i) guest(vsync, 0); } to::start_fade_in(0x20); to::views_draw_fades(); to::set_display_mask(1); }
}
