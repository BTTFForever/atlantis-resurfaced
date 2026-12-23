// Speech and jingles: 496 clips, read from the disc image, unpacked and played by us instead of the console's drive and sound chip.
// Replaces the game's stream_command and stream_update; its state words stay in game memory, because the game reads them. How it works: docs/SOUND.md, section 3.
//   ATLANTIS_SPEECH_LOG=FILE  tests: a line per change of state: refresh, state, clip, seconds played, clock
#include "native.h"
#include "calls.h"
#include "sound.h"
#include "movie.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <thread>
#include <vector>

namespace atl {
namespace {
constexpr u32 Words = at(0x80096930, 0x80096cb0), First = Words, End = Words + 4, Place = Words + 8, Number = Words + 0x14, State = Words + 0x18, Wanted = Words + 0x1a,
              Level = Words + 0x1c, Target = Words + 0x1e, Step = Words + 0x20, MayPause = Words + 0x22;      // Place: the sector being played, for saved states
constexpr u32 Table = at(0x8008c65c, 0x8008c9cc), Refreshes = at(0x80091ce4, 0x80092054), MusicVolume = at(0x80098ec1, 0x80099241), Paused = at(0x800958e1, 0x80095c51), Paused2 = Paused + 1;
constexpr u32 finish_loading = at(0x80067edc, 0x800681b4);
enum { Playing = 1, Held = 2, Stopped = 4, FadeToHeld = 9, FadeToStop = 0x11 };
constexpr int Clips = 496, Stereo = 480, Jingles = 491;  // from here on they follow the music volume
constexpr double Second = at(60, 50);

struct Voice {                                          // reads the whole clip on a thread of its own: a few milliseconds
    media::Clip clip; snd::Stream sound; std::atomic<bool> ready{false}, stop{false}; double length = 0, played = 0; std::thread worker;
    Voice(int n, u32 first, u32 sectors, u32 parts) : clip(n, first, sectors), sound(18900, n < Stereo ? 1 : 2) {
        clip.next += parts * (n < Stereo ? 32 : 16); const double from = played = parts * (n < Stereo ? 4032 : 2016) / 18900.0;
        worker = std::thread([this, n, from] {
            shell::Disc disc; u8 raw[media::RawSector]; std::vector<int16_t> part; size_t all = 0;
            if (!shell::open_again(disc)) std::fprintf(stderr, "[speech] %d: the disc image can't be read\n", n);
            else for (bool more = true; more && clip.next < clip.end && !stop;) {
                if (!disc.raw(clip.next, raw)) { std::fprintf(stderr, "[speech] %d: a sector could not be read\n", n); break; }
                part.clear(); more = clip.sector(raw, part); sound.add(part.data(), part.size()); all += part.size();
            }
            length = from + double(all) / (n < Stereo ? 1 : 2) / 18900; sound.finish(); ready = true;
        });
    }
    ~Voice() { stop = true; worker.join(); }
};
std::unique_ptr<Voice> voice, last;                     // last: over for the game, but its final moment may still be heard
u32 counted = 0;                                        // the refresh up to which "played" is counted

int number() { return s16(r16(Number)); }
u32 parts_of(double seconds) { return u32(seconds / (number() < Stereo ? 4032 / 18900.0 : 2016 / 18900.0)); }
u32 log_state() {
    static std::FILE* const f = [] { const char* e = std::getenv("ATLANTIS_SPEECH_LOG"); return e ? std::fopen(e, "a") : nullptr; }(); static int state = -1, clip = -1;
    const int s = r16(State), n = number(); if (!f || (s == state && n == clip)) return wrapped(); state = s; clip = n;
    std::fprintf(f, "%u %d %d %.3f %.3f\n", r32(Refreshes), s, n, voice ? voice->played : last ? last->played : 0, std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count()); std::fflush(f); return wrapped();
}
void begin(int n, u32 parts) {
    last.reset(); voice.reset(); if (n < 0 || n >= Clips) return;
    const u32 row = Table + u32(n / 32) * 8; voice = std::make_unique<Voice>(n, r32(row), r32(row + 4), parts); counted = r32(Refreshes);
}
void again() {                                          // after loading a saved state: from the sector it names
    const int n = number(); const u32 first = r32(First) + u32(n & 31), place = r32(Place), end = r32(End); begin(n, place > first && place < end ? (place - first) / (n < Stereo ? 32 : 16) : 0);
}
void loudness() { voice->sound.level(float(s16(r16(Level))) / 255 * float(number() < Jingles ? speech_volume() : int(r8(MusicVolume))) / 7); }

void command(u32 what, int a, int target, int step) {
    const int now = r16(State), which = what & 0x3f;
    if (which == 1) {
        if (s16(r16(Wanted)) != -1) return;
        if (what & 0x80) guest(finish_loading);
        w8(MayPause, what & 0x40); w16(Wanted, u32(a)); w16(State, Stopped); w16(Step, u32(step)); w16(Target, u32(target));
    } else if (which == Held || which == Stopped) {
        if (now & 1) { w16(State, u32(which)); w16(Level, 0); if (voice) voice->sound.hold(true); }
        if (which == Stopped) { voice.reset(); w8(MayPause, 0xff); w16(State, Stopped); w16(Wanted, 0xffff); }
    } else if (which == FadeToHeld || which == FadeToStop) {
        if (now == Playing) { w16(State, u32(which)); w16(Step, u32(a)); }
    } else if (which == 0x20) { w16(Step, u32(a)); w16(State, Held); }
}

// Text is typed so that it ends with the voice: the table counts 30 steps a second. Europe has 25, but the same table, so its text came a fifth too late.
u32 message_start() {
    constexpr u32 Steps = at(0x800965d8, 0x80096958), Later = Steps + 0x14; wrapped();
    if (!r32(Later) && s32(r32(Steps)) > 1) w32(Steps, r32(Steps) * 5 / 6);
    return 0;
}
}
void speech_forget() { voice.reset(); last.reset(); }
void add_speech() {
    add("speech", "stream_command", at(0x80066044, 0x8006631c), by_table<to::stream_command>);
    add("speech", "stream_update", at(0x800661f0, 0x800664c8), by_table<to::stream_update>);
    if (std::getenv("ATLANTIS_SPEECH_LOG")) add("log", "update_music", at(0x8006643c, 0x80066714), log_state);
    if (at(0, 1)) add("speech", "message_start", at(0x80029800, 0x80029924), message_start);
}
}

// For the other files: calls.h.
namespace atl::to {
u32 stream_command(u32 a0, u32 a1, u32 a2, u32 a3) { command(a0 & 0xffff, s16(a1), s16(a2), s16(a3)); return 1; }
u32 stream_update() {
    const u32 now = r32(Refreshes); int state = r16(State);
    if (last) { last->sound.position(); if (last->sound.over()) last.reset(); }
    if (state == Stopped) {
        const int n = s16(r16(Wanted)); if (n == -1) { voice.reset(); return 0; }
        const u32 row = Table + u32(n / 32) * 8, first = r32(row);
        w32(First, first); w32(End, first + r32(row + 4)); w32(Place, first + u32(n & 31)); w16(Number, u32(n)); w16(State, Playing); w16(Wanted, 0xffff);
        begin(n, 0); w16(Level, r16(Target)); if (voice) loudness();                  // at once at its level: no drive to wait for, and the first syllable is heard
    } else if (state == Held) {
        if (!r8(Paused) && !r8(Paused2)) { if (!voice) again(); if (voice) { w16(State, Playing); voice->sound.hold(false); counted = now; } else command(Stopped, 0, 0xff, 0x20); }
    } else if (state & 1) {
        if (!voice) again();
        if (!voice) { command(Stopped, 0, 0xff, 0x20); return 0; }
        const int level = s16(r16(Level)), step = s16(r16(Step)), target = s16(r16(Target));
        voice->played += std::min(now - counted, 30u) / Second; counted = now; voice->sound.position();     // the game's own time decides when it is over, so that a recorded game stays the same
        w32(Place, r32(First) + u32(number() & 31) + parts_of(voice->played) * (number() < Stereo ? 32 : 16));
        if (voice->ready && voice->played >= voice->length) { last = std::move(voice); w16(Level, 0); command(Stopped, 0, 0xff, 0x20); }
        else if (state == Playing) { w16(Level, u32(std::min(level + step, target))); loudness(); }
        else if (level > step) { w16(Level, u32(level - step)); loudness(); }
        else command(state == FadeToHeld ? Held : Stopped, 0, 0xff, 0x20);
    }
    return 0;
}
}
