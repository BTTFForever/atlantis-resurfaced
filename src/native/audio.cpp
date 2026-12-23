// Effects and music from our own player (src/media/synth.h) instead of Sony's sound library and the console's sound chip. The game's own sound code goes on as it is:
// distances, sides, fades, ambience and which song when. Only the library calls it makes are answered here. How it all works: docs/SOUND.md, sections 1 and 2.
#include "native.h"
#include "journal.h"
#include "draw.h"
#include "synth.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <memory>
#include <mutex>
#include <vector>

namespace atl {
extern int settings_version;
namespace {
constexpr u32 Directory = at(0x80095f00, 0x8009626c), Slots = at(0x80096f78, 0x800972f8), Stereo = at(0x80098ebc, 0x8009923c), Lookup = at(0x80096958, 0x800965c8);
constexpr u32 SongNow = at(0x8009624c, 0x800965cc), SongOpen = SongNow + 1, SongLevel = SongNow + 0xc, SongRow = SongNow + 0x10, SongNext = SongNow + 0x14;
constexpr u32 RowBytes = 20, SlotBytes = 40, SlotCount = 16;
constexpr int Ids = 24, Numbers = 16;                   // the game keeps lists of the console's 24 voices

struct Player {
    std::mutex lock; int rate = 48000; std::unique_ptr<media::Synth> synth; SDL_AudioStream* out = nullptr; std::vector<float> part; std::atomic<double> asked{0};
    std::map<u32, std::unique_ptr<media::Bank>> read;   // by sector; all 35 fit easily, and a saved state may want any of them
    std::array<const media::Bank*, Numbers> open{}; std::array<int, Ids> voice; const media::Bank* song_bank = nullptr; int song = -1; std::FILE* file = nullptr;
    static double now() { return double(SDL_GetTicksNS()) / 1e9; }
    Player() {
        voice.fill(-1); SDL_AudioSpec have; int block = 0; if (SDL_GetAudioDeviceFormat(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &have, &block) && have.freq >= 22050) rate = have.freq;
        synth = std::make_unique<media::Synth>(rate, at(60, 50)); if (const char* e = std::getenv("ATLANTIS_MIX_FILE")) file = std::fopen(e, "wb");
        const SDL_AudioSpec spec{SDL_AUDIO_F32LE, 2, rate};
        out = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, [](void* u, SDL_AudioStream* s, int more, int) { if (more > 0) static_cast<Player*>(u)->feed(s, more); }, this);
        if (!out) { std::fprintf(stderr, "[audio] no device: %s\n", SDL_GetError()); return; }
        SDL_ResumeAudioStreamDevice(out);
    }
    void feed(SDL_AudioStream* s, int bytes) {
        if (now() - asked > 0.25) return;               // the game stands still, so does its sound
        const int frames = (bytes + 7) / 8; std::lock_guard l(lock); part.resize(size_t(frames) * 2); synth->render(part.data(), frames); SDL_PutAudioStreamData(s, part.data(), frames * 8);
        if (file) std::fwrite(part.data(), 8, size_t(frames), file);
    }
};
Player& player() { static Player* const p = new Player; return *p; }    // never taken down: the sound thread may outlive main()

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
int voice_of(u32 id) { return id < Ids ? player().voice[id] : -1; }
struct Hold { std::lock_guard<std::mutex> l{player().lock}; media::Synth& s = *player().synth; };

u32 open_bank() {                                       // (row, header, samples, kind): the kind is the bank's number
    const u32 kind = arg(3); const media::Bank* const b = kind < Numbers ? bank_of(arg(0)) : nullptr; if (!b) return u32(-1);
    Hold h; if (player().open[kind]) h.s.forget(*player().open[kind]); player().open[kind] = b; return kind;
}
u32 close_bank() { if (const auto* b = number(arg(0))) { Hold h; h.s.forget(*b); player().open[arg(0)] = nullptr; if (player().song_bank == b) player().song_bank = nullptr; } return 0; }
u32 program_facts() {                                   // (bank, program, to)
    const auto* b = number(arg(0)); if (!b || arg(1) >= 128) return u32(-1); const auto& p = b->programs[arg(1)]; w8(arg(2), p.tones); w8(arg(2) + 1, p.volume); w8(arg(2) + 4, p.pan); return 0;
}
u32 tone_facts() {                                      // (bank, program, tone, to): the game wants the sound number only
    const auto* b = number(arg(0)); const int t = b ? tone_place(*b, arg(1), arg(2)) : -1; if (t < 0) return u32(-1);
    const auto& tone = b->tones[size_t(t)]; const u32 to = arg(3); w8(to, tone.priority); w8(to + 1, tone.mode); w8(to + 2, tone.volume); w8(to + 3, tone.pan); w8(to + 4, tone.centre); w8(to + 5, tone.fine); w8(to + 6, tone.low); w8(to + 7, tone.high); return 0;
}

int start(const media::Bank& b, int tone) {             // a voice of the console's list
    Hold h; auto& v = player().voice; for (int id = 0; id < Ids; ++id) if (v[size_t(id)] < 0) { const int voice = h.s.play(b, tone, 0, 0); if (voice < 0) return -1; v[size_t(id)] = voice; return id; }
    return -1;
}
u32 key_on() { const auto* b = number(u32(s32(s16(arg(0))))); const int t = b ? tone_place(*b, arg(1), arg(2)) : -1; return u32(t < 0 ? -1 : start(*b, t)); }
u32 key_off() { const int v = voice_of(arg(0)); if (v >= 0) { Hold h; h.s.stop(v); player().voice[arg(0)] = -1; } return 0; }
u32 key_states() { for (u32 i = 0; i < Ids; ++i) { const int v = voice_of(i); bool on = false; if (v >= 0) { Hold h; on = !h.s.ended(v); } w8(arg(0) + i, on); } return 0; }
u32 voice_volume() { const int v = voice_of(arg(0)); if (v >= 0) { Hold h; h.s.volume(v, float(s16(arg(1))), float(s16(arg(2)))); } return 0; }
u32 voice_pitch() { const int v = voice_of(arg(0)); const u32 more = cpu->gpr[29] + 0x10; if (v >= 0) { Hold h; h.s.pitch(v, s16(r16(more + 4)), s16(r16(more + 8))); } return 0; }
u32 no_reverb() { for (u32 i = 0; i < Ids; ++i) if (arg(0) >> i & 1) if (const int v = voice_of(i); v >= 0) { Hold h; h.s.reverb(v, arg(1) != 0); } return 0; }
u32 loop_place() { const int v = voice_of(arg(0)); bool on = false; if (v >= 0) { Hold h; on = h.s.loops(v); } w32(arg(1), on); return 0; }
void let_go(media::Synth& s) { for (int& v : player().voice) { if (v >= 0) s.stop(v); v = -1; } s.silence(); }
u32 nothing() { return 0; }
u32 quiet() { if (!arg(0)) { Hold h; let_go(h.s); } return 0; }

u32 song_open() { player().song = s8(r8(SongNext)); player().song_bank = number(arg(1)); return player().song_bank ? 0 : u32(-1); }
u32 song_play() { if (player().song_bank) { Hold h; if (!h.s.start_song(*player().song_bank, player().song, 0)) std::fprintf(stderr, "[audio] song %d can't be played\n", player().song); } return 0; }
u32 song_volume() { Hold h; h.s.song_volume(s16(arg(1)), s16(arg(2))); return 0; }
u32 song_stop() { Hold h; h.s.stop_song(); return 0; }

bool forgotten = false;
void again() {                                          // a saved state was loaded: its banks, its song (from the start) and its lasting effects
    for (u32 v = 0; v < Ids; ++v) w32(0x1f801c00 + v * 16, 0);              // volumes: notes an older saved state left sounding
    auto& p = player(); { Hold h; let_go(h.s); h.s.stop_song(); p.open.fill(nullptr); p.song_bank = nullptr; }
    rows([&](u32 row) { const int n = s16(r16(row + 16)); if ((r32(row + 12) >> 24 & 15) == 2 && n >= 0 && n < Numbers) p.open[size_t(n)] = bank_of(row); });
    if (s8(r8(SongOpen)) >= 0 && r32(SongRow)) {
        const int n = s16(r16(r32(SongRow) + 16)); p.song = s8(r8(SongNow)); if ((p.song_bank = number(u32(n)))) { Hold h; const int level = s16(r16(SongLevel)); h.s.start_song(*p.song_bank, p.song, level); h.s.song_volume(level, level); }
    }
    for (u32 i = 0, a = Slots; i < SlotCount; ++i, a += SlotBytes) if (r8(a) && r8(a + 3) && r16(a + 20) < 2501) {
        const u32 e = r32(Lookup) + r16(a + 20) * 2u, how = r8(e + 1); const auto* b = number(r8(e)); const int t = b ? tone_place(*b, how >> 4, how & 15) : -1;
        const bool lasts = t >= 0 && b->tones[size_t(t)].sample > 0 && b->samples[size_t(b->tones[size_t(t)].sample)].loop >= 0; w8(a + 8, u32(lasts ? std::max(0, start(*b, t)) : Ids - 1));
    }
}
u32 each_step() {
    log_places(forgotten); journal_step(); auto& p = player(); p.asked = Player::now(); if (forgotten) { forgotten = false; again(); }
    static const bool silent = std::getenv("ATLANTIS_SILENT") != nullptr; if (p.out) SDL_SetAudioStreamGain(p.out, silent ? 0 : 1);
    static int seen = -1; const bool mono = !r32(Stereo); { Hold h; h.s.mono = mono; if (seen != settings_version) { seen = settings_version; h.s.original = setting("sound", "ATLANTIS_SOUND") == "original"; } }
    return wrapped();
}
}
void audio_forget() { forgotten = true; }
void add_audio() {
    const auto f = [](const char* name, u32 a, Fn fn) { add("audio", name, a, fn); };
    f("update_sound", at(0x800650cc, 0x800653a4), each_step);
    f("open_sound_bank", at(0x80064520, 0x800647f8), open_bank); f("SsVabClose", at(0x8007bd54, 0x8007c080), close_bank);
    f("SsUtGetProgAtr", at(0x80076848, 0x80076b74), program_facts); f("SsUtGetVagAtr", at(0x80076958, 0x80076c84), tone_facts);
    f("SsUtKeyOn", at(0x80076b98, 0x80076ec4), key_on); f("SsUtKeyOffV", at(0x80076f04, 0x80077230), key_off); f("SpuGetAllKeysStatus", at(0x80071cb8, 0x80071fe4), key_states);
    f("SsUtSetVVol", at(0x80077e48, 0x80078174), voice_volume); f("SsUtChangePitch", at(0x80076718, 0x80076a44), voice_pitch); f("SsQueueReverb", at(0x8007c624, 0x8007c950), no_reverb);
    f("SpuGetVoiceLoopStartAddr", at(0x80071dc4, 0x800720f0), loop_place); f("SpuSetVoiceLoopStartAddr", at(0x80071d44, 0x80072070), nothing); f("lock_voices", at(0x80076708, 0x80076a34), nothing);
    f("SsUtSetDetVVol", at(0x80077dd8, 0x80078104), quiet); f("SsSeqOpen", at(0x80073094, 0x800733c0), song_open); f("SsSeqPlay", at(0x80075444, 0x80075770), song_play);
    f("SsSeqSetVol", at(0x80076480, 0x800767ac), song_volume); f("SsSepStop", at(0x80075f98, 0x800762c4), song_stop); f("SsSeqClose", at(0x80072dc0, 0x800730ec), nothing);
    // The library is never started, so it runs no clock. The tick is for saved states made with the library running.
    f("SsInit", at(0x80072e84, 0x800731b0), nothing); f("SsSetTableSize", at(0x800760e0, 0x8007640c), nothing); f("SsSetTickCallback", at(0x80076450, 0x8007677c), nothing); f("SsSetTickMode", at(0x80076300, 0x8007662c), nothing);
    f("SsSetMVol", at(0x800759e4, 0x80075d10), nothing); f("SsStart", at(0x80075c64, 0x80075f90), nothing); f("SsSetStereo", at(0x8007bd44, 0x8007c070), nothing); f("SsSetMono", at(0x8007bd34, 0x8007c060), nothing);
    f("SpuReserveReverbWorkArea", at(0x80071bd8, 0x80071f04), nothing); f("SsUtSetReverbType", at(0x800779f8, 0x80077d24), nothing); f("SsUtSetReverbDepth", at(0x80077968, 0x80077c94), nothing); f("SsUtReverbOn", at(0x80077be8, 0x80077f14), nothing);
    f("SsSeqCalledTbyT", at(0x80071df4, 0x80072120), nothing); f("SsSetSerialAttr", at(0x800755a4, 0x800758d0), nothing); f("SsSetSerialVol", at(0x80075fd0, 0x800762fc), nothing);
}
}
