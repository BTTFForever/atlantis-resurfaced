// Effects and music from our own player (src/media/synth.h) instead of Sony's sound library and the console's sound chip. The game's own sound code goes on as it is:
// distances, sides, fades, ambience and which song when. Only the library calls it makes are answered here. How it all works: docs/SOUND.md, sections 1 and 2.
#include "native.h"
#include "calls.h"
#include "journal.h"
#include "draw.h"
#include "synth.h"
#include "sound.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <memory>
#include <mutex>
#include <utility>
#include <vector>

namespace atl {
extern int settings_version;
namespace {
constexpr u32 Directory = at(0x80095f00, 0x8009626c), Slots = at(0x80096f78, 0x800972f8), Stereo = at(0x80098ebc, 0x8009923c), Lookup = at(0x80096958, 0x800965c8);
constexpr u32 SongNow = at(0x8009624c, 0x800965cc), SongOpen = SongNow + 1, SongLevel = SongNow + 0xc, SongRow = SongNow + 0x10, SongNext = SongNow + 0x14;
constexpr u32 RowBytes = 20, SlotBytes = 40, SlotCount = 16;
constexpr int Ids = 24, Numbers = 16;                   // the game keeps lists of the console's 24 voices

bool low_wanted() { return setting("audio_delay", "ATLANTIS_AUDIO_DELAY") == "low"; }

// The game's thread and the sound thread share no lock: if Windows put the game aside while it held one, the sound would break off. The game leaves orders in a ring; the
// sound thread carries them out before it mixes, and leaves word of each voice. Orders of one step are handed over together.
struct Order {
    enum What : u8 { Play, Stop, Volume, Pitch, Reverb, Silence, Forget, StartSong, StopSong, SongVolume, Mono, Original } what; u8 id = 0; u32 serial = 0; const media::Bank* bank = nullptr; int a = 0, b = 0; float left = 0, right = 0; double asked = 0, begun = 0;
};
struct Player {
    // the game's thread
    std::map<u32, std::unique_ptr<media::Bank>> read;   // by sector; all 35 fit easily, and a saved state may want any of them. Never thrown away, so an order may name one
    std::array<const media::Bank*, Numbers> open{}; std::array<u32, Ids> serial{}; u32 serials = 0; const media::Bank* song_bank = nullptr; int song = -1; bool step = false;      // serial: what plays in each voice of the list, 0 = nothing
    double asked[SlotCount]{};                          // the delay log
    // between the two
    static constexpr u32 Room = 1 << 14; std::vector<Order> ring{Room}; u32 written = 0; std::atomic<u32> given{0}, done{0}; std::array<std::atomic<u32>, Ids> word{};      // word: serial * 4, + 1 ended, + 2 loops
    std::mutex turn;                                    // the sound thread has it while it works; the game's takes it only when the ring is full
    // the sound thread
    std::unique_ptr<media::Synth> synth; std::array<int, Ids> voice; std::array<u32, Ids> plays{}; std::FILE* file = nullptr; std::vector<Order> fresh;
    std::FILE* const delays = [] { const char* e = std::getenv("ATLANTIS_DELAY_LOG"); return e ? std::fopen(e, "a") : nullptr; }();     // tests: "effect", and how many ms after the game asked for it its step of sound came, it was mixed, the device has it at the latest

    Player() { voice.fill(-1); snd::low_delay(low_wanted()); synth = std::make_unique<media::Synth>(snd::rate(), at(60, 50)); if (const char* e = std::getenv("ATLANTIS_MIX_FILE")) file = std::fopen(e, "wb"); }
    void order(const Order& o) {
        if (written - done.load(std::memory_order_acquire) >= Room) { given.store(written, std::memory_order_release); std::lock_guard l(turn); carry_out(); }
        ring[written++ % Room] = o; if (!step) hand_over();
    }
    void hand_over() { given.store(written, std::memory_order_release); }
    void carry_out() {
        u32 n = done.load(std::memory_order_relaxed); const u32 to = given.load(std::memory_order_acquire); media::Synth& s = *synth;
        for (; n != to; ++n) {
            const Order& o = ring[n % Room]; int& v = voice[o.id];
            switch (o.what) {
                case Order::Play: v = s.play(*o.bank, o.a, 0, 0); plays[o.id] = o.serial; if (delays && o.asked > 0) fresh.push_back(o); break;
                case Order::Stop: if (v >= 0) s.stop(v); v = -1; plays[o.id] = 0; break;
                case Order::Volume: if (v >= 0) s.volume(v, o.left, o.right); break;
                case Order::Pitch: if (v >= 0) s.pitch(v, o.a, o.b); break;
                case Order::Reverb: if (v >= 0) s.reverb(v, o.a); break;
                case Order::Silence: s.silence(); break;
                case Order::Forget: s.forget(*o.bank); break;
                case Order::StartSong: if (!s.start_song(*o.bank, o.a, o.b)) std::fprintf(stderr, "[audio] song %d can't be played\n", o.a); break;
                case Order::StopSong: s.stop_song(); break;
                case Order::SongVolume: s.song_volume(o.a, o.b); break;
                case Order::Mono: s.mono = o.a; break;
                case Order::Original: s.original = o.a; break;
            }
        }
        done.store(n, std::memory_order_release);
    }
    void feed(float* to, int frames) {
        if (!snd::game_runs()) { std::fill(to, to + frames * 2, 0.f); return; }     // the game stands still, so does its sound
        std::lock_guard l(turn); carry_out(); synth->render(to, frames); if (file) std::fwrite(to, 8, size_t(frames), file);
        for (size_t i = 0; i < Ids; ++i) if (plays[i]) { const int v = voice[i]; word[i].store(plays[i] * 4 | u32(v < 0 || synth->ended(v)) | u32(v >= 0 && synth->loops(v)) * 2, std::memory_order_release); }
        if (fresh.empty()) return;
        const double t = snd::now(); for (const Order& o : fresh) std::fprintf(delays, "effect %.2f %.2f %.2f\n", (o.begun - o.asked) * 1000, (t - o.asked) * 1000, (snd::handed_over() - o.asked) * 1000); std::fflush(delays); fresh.clear();
    }
    u32 says(u32 id) const { const u32 w = word[id].load(std::memory_order_acquire); return w >> 2 == (serial[id] & 0x3fffffff) ? w & 3 : 0; }
};
Player& player() { static Player* const p = [] { auto* const q = new Player; static Player* const same = q; snd::mixer([](float* to, int frames) { same->feed(to, frames); }); return q; }(); return *p; }    // never taken down: the sound thread may outlive main()

const media::Bank* bank_at(u32 sector, u32 bytes) {
    auto& read = player().read; if (auto i = read.find(sector); i != read.end()) return i->second.get();
    auto b = std::make_unique<media::Bank>(); const u32 count = (bytes >> 11) + 1; const u8* const data = disc_data(sector, count);
    if (!data || !b->read(data, std::min(bytes, count * 2048))) { std::fprintf(stderr, "[audio] the sound bank at sector %u can't be read\n", sector); return nullptr; }
    return (read[sector] = std::move(b)).get();
}
const media::Bank* bank_of(u32 row) { return bank_at(r32(row), r32(row + 12) & 0xffffff); }
template <class F> void rows(F f) { const u32 d = r32(Directory); if (!d) return; u32 row = d + 0x20 + r32(d + 4) * RowBytes; for (u32 n = r32(d + 8); n; --n, row += RowBytes) f(row); }
const media::Bank* number(u32 n) { return n < Numbers ? player().open[n] : nullptr; }
int tone_place(const media::Bank& b, u32 program, u32 tone) { return program < 128 && tone < 16 && b.programs[program].tones ? b.programs[program].first + int(tone) : -1; }
bool ours(u32 id) { return id < Ids && player().serial[id]; }
void order(const Order& o) { player().order(o); }

u32 effect_asked() { const u32 slot = wrapped(); if (slot < SlotCount) player().asked[slot] = snd::now(); return slot; }
double when_asked() {                                   // the delay log: the slot whose sound begins is the first that has none yet
    if (player().delays) for (u32 i = 0, a = Slots; i < SlotCount; ++i, a += SlotBytes) if (r8(a + 3) && !r8(a)) return std::exchange(player().asked[i], 0);
    return 0;
}
int start(const media::Bank& b, int tone) {             // a voice of the console's list. If the player has none free after all, its word is that the sound has ended
    auto& p = player(); if (b.tones[size_t(tone)].sample < 0) return -1;
    for (u32 id = 0; id < Ids; ++id) if (!p.serial[id]) { p.serials = p.serials % 0x3fffffff + 1; p.serial[id] = p.serials; order({.what = Order::Play, .id = u8(id), .serial = p.serials, .bank = &b, .a = tone, .asked = when_asked(), .begun = snd::now()}); return int(id); }
    return -1;
}
void stop(u32 id) { if (ours(id)) { order({.what = Order::Stop, .id = u8(id)}); player().serial[id] = 0; } }
u32 voice_pitch() { const u32 more = cpu->gpr[29] + 0x10; if (ours(arg(0))) order({.what = Order::Pitch, .id = u8(arg(0)), .a = s16(r16(more + 4)), .b = s16(r16(more + 8))}); return 0; }
void let_go() { for (u32 id = 0; id < Ids; ++id) stop(id); order({.what = Order::Silence}); }
u32 nothing() { return 0; }

bool forgotten = false;
void again() {                                          // a saved state was loaded: its banks, its song (from the start) and its lasting effects
    for (u32 v = 0; v < Ids; ++v) w32(0x1f801c00 + v * 16, 0);              // volumes: notes an older saved state left sounding
    auto& p = player(); let_go(); order({.what = Order::StopSong}); p.open.fill(nullptr); p.song_bank = nullptr;
    rows([&](u32 row) { const int n = s16(r16(row + 16)); if ((r32(row + 12) >> 24 & 15) == 2 && n >= 0 && n < Numbers) p.open[size_t(n)] = bank_of(row); });
    if (s8(r8(SongOpen)) >= 0 && r32(SongRow)) {
        const int n = s16(r16(r32(SongRow) + 16)); p.song = s8(r8(SongNow)); if ((p.song_bank = number(u32(n)))) { const int level = s16(r16(SongLevel)); order({.what = Order::StartSong, .bank = p.song_bank, .a = p.song, .b = level}); order({.what = Order::SongVolume, .a = level, .b = level}); }
    }
    for (u32 i = 0, a = Slots; i < SlotCount; ++i, a += SlotBytes) if (r8(a) && r8(a + 3) && r16(a + 20) < 2501) {
        const u32 e = r32(Lookup) + r16(a + 20) * 2u, how = r8(e + 1); const auto* b = number(r8(e)); const int t = b ? tone_place(*b, how >> 4, how & 15) : -1;
        const bool lasts = t >= 0 && b->tones[size_t(t)].sample > 0 && b->samples[size_t(b->tones[size_t(t)].sample)].loop >= 0; w8(a + 8, u32(lasts ? std::max(0, start(*b, t)) : Ids - 1));
    }
}
u32 each_step() {
    auto& p = player(); log_places(forgotten); journal_step(); p.step = true; if (forgotten) { forgotten = false; again(); }
    static int seen = -1, was_mono = -1; if (const int mono = !r32(Stereo); mono != was_mono) { was_mono = mono; order({.what = Order::Mono, .a = mono}); }
    if (seen != settings_version) { seen = settings_version; order({.what = Order::Original, .a = setting("sound", "ATLANTIS_SOUND") == "original"}); snd::low_delay(low_wanted()); }
    const u32 v = wrapped(); p.step = false; p.hand_over(); return v;
}
}
void audio_forget() { forgotten = true; }
void add_audio() {
    const auto f = [](const char* name, u32 a, Fn fn) { add("audio", name, a, fn); };
    if (std::getenv("ATLANTIS_DELAY_LOG")) { f("sfx_play", at(0x8002869c, 0x800287c0), effect_asked); f("sfx_play_on_entity", at(0x80028564, 0x80028688), effect_asked); }
    f("update_sound", at(0x800650cc, 0x800653a4), each_step);
    f("open_sound_bank", at(0x80064520, 0x800647f8), by_table<to::open_sound_bank>); f("SsVabClose", at(0x8007bd54, 0x8007c080), by_table<to::SsVabClose>);
    f("SsUtGetProgAtr", at(0x80076848, 0x80076b74), by_table<to::SsUtGetProgAtr>); f("SsUtGetVagAtr", at(0x80076958, 0x80076c84), by_table<to::SsUtGetVagAtr>);
    f("SsUtKeyOn", at(0x80076b98, 0x80076ec4), by_table<to::SsUtKeyOn>); f("SsUtKeyOffV", at(0x80076f04, 0x80077230), by_table<to::SsUtKeyOffV>); f("SpuGetAllKeysStatus", at(0x80071cb8, 0x80071fe4), by_table<to::SpuGetAllKeysStatus>);
    f("SsUtSetVVol", at(0x80077e48, 0x80078174), by_table<to::SsUtSetVVol>); f("SsUtChangePitch", at(0x80076718, 0x80076a44), voice_pitch); f("SsQueueReverb", at(0x8007c624, 0x8007c950), by_table<to::SsQueueReverb>);
    f("SpuGetVoiceLoopStartAddr", at(0x80071dc4, 0x800720f0), by_table<to::SpuGetVoiceLoopStartAddr>); f("SpuSetVoiceLoopStartAddr", at(0x80071d44, 0x80072070), nothing); f("lock_voices", at(0x80076708, 0x80076a34), nothing);
    f("SsUtSetDetVVol", at(0x80077dd8, 0x80078104), by_table<to::SsUtSetDetVVol>); f("SsSeqOpen", at(0x80073094, 0x800733c0), by_table<to::SsSeqOpen>); f("SsSeqPlay", at(0x80075444, 0x80075770), by_table<to::SsSeqPlay>);
    f("SsSeqSetVol", at(0x80076480, 0x800767ac), by_table<to::SsSeqSetVol>); f("SsSepStop", at(0x80075f98, 0x800762c4), by_table<to::SsSepStop>); f("SsSeqClose", at(0x80072dc0, 0x800730ec), nothing);
    // The library is never started, so it runs no clock. The tick is for saved states made with the library running.
    f("SsInit", at(0x80072e84, 0x800731b0), nothing); f("SsSetTableSize", at(0x800760e0, 0x8007640c), nothing); f("SsSetTickCallback", at(0x80076450, 0x8007677c), nothing); f("SsSetTickMode", at(0x80076300, 0x8007662c), nothing);
    f("SsSetMVol", at(0x800759e4, 0x80075d10), nothing); f("SsStart", at(0x80075c64, 0x80075f90), nothing); f("SsSetStereo", at(0x8007bd44, 0x8007c070), nothing); f("SsSetMono", at(0x8007bd34, 0x8007c060), nothing);
    f("SpuReserveReverbWorkArea", at(0x80071bd8, 0x80071f04), nothing); f("SsUtSetReverbType", at(0x800779f8, 0x80077d24), nothing); f("SsUtSetReverbDepth", at(0x80077968, 0x80077c94), nothing); f("SsUtReverbOn", at(0x80077be8, 0x80077f14), nothing);
    f("SsSeqCalledTbyT", at(0x80071df4, 0x80072120), nothing); f("SsSetSerialAttr", at(0x800755a4, 0x800758d0), nothing); f("SsSetSerialVol", at(0x80075fd0, 0x800762fc), nothing);
}
}

// For the other files: calls.h.
namespace atl::to {
void SpuGetVoiceLoopStartAddr(u32 a0, u32 a1) { w32(a1, ours(a0) && player().says(a0) & 2); }
void SsUtSetVVol(u32 a0, u32 a1, u32 a2) { if (ours(a0)) order({.what = Order::Volume, .id = u8(a0), .left = float(s16(a1)), .right = float(s16(a2))}); }
u32 SsUtKeyOn(u32 a0, u32 a1, u32 a2) { const auto* b = number(u32(s32(s16(a0)))); const int t = b ? tone_place(*b, a1, a2) : -1; return u32(t < 0 ? -1 : start(*b, t)); }
void SpuGetAllKeysStatus(u32 a0) { for (u32 i = 0; i < Ids; ++i) w8(a0 + i, ours(i) && !(player().says(i) & 1)); }
void SsQueueReverb(u32 a0, u32 a1) { for (u32 i = 0; i < Ids; ++i) if (a0 >> i & 1 && ours(i)) order({.what = Order::Reverb, .id = u8(i), .a = a1 != 0}); }
void SsSeqSetVol(u32 a0, u32 a1, u32 a2) { order({.what = Order::SongVolume, .a = s16(a1), .b = s16(a2)}); }
void SsSepStop() { order({.what = Order::StopSong}); }
void SsUtSetDetVVol(u32 a0) { if (!a0) let_go(); }
u32 SsVabClose(u32 a0) { if (const auto* b = number(a0)) { order({.what = Order::Forget, .bank = b}); player().open[a0] = nullptr; if (player().song_bank == b) player().song_bank = nullptr; } return 0; }
u32 SsUtGetProgAtr(u32 a0, u32 a1, u32 a2) {                                   // (bank, program, to)
    const auto* b = number(a0); if (!b || a1 >= 128) return u32(-1); const auto& p = b->programs[a1]; w8(a2, p.tones); w8(a2 + 1, p.volume); w8(a2 + 4, p.pan); return 0;
}
u32 SsUtGetVagAtr(u32 a0, u32 a1, u32 a2, u32 a3) {                                      // (bank, program, tone, to): the game wants the sound number only
    const auto* b = number(a0); const int t = b ? tone_place(*b, a1, a2) : -1; if (t < 0) return u32(-1);
    const auto& tone = b->tones[size_t(t)]; const u32 to = a3; w8(to, tone.priority); w8(to + 1, tone.mode); w8(to + 2, tone.volume); w8(to + 3, tone.pan); w8(to + 4, tone.centre); w8(to + 5, tone.fine); w8(to + 6, tone.low); w8(to + 7, tone.high); return 0;
}
u32 open_sound_bank(u32 a0, u32 a1, u32 a2, u32 a3) {                                       // (row, header, samples, kind): the kind is the bank's number
    const u32 kind = a3; const media::Bank* const b = kind < Numbers ? bank_of(a0) : nullptr; if (!b) return u32(-1);
    if (const auto* old = player().open[kind]) order({.what = Order::Forget, .bank = old}); player().open[kind] = b; return kind;
}
u32 SsSeqOpen(u32 a0, u32 a1) { player().song = s8(r8(SongNext)); player().song_bank = number(a1); return player().song_bank ? 0 : u32(-1); }
void SsSeqPlay() { if (player().song_bank) order({.what = Order::StartSong, .bank = player().song_bank, .a = player().song}); }
void SsUtKeyOffV(u32 a0) { stop(a0); }
}
