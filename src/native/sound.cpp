// One device, one stream to it, one mix. SDL moves that stream when Windows' default device changes; what SDL leaves open is done in each_refresh().
//   ATLANTIS_SOUND_FILE=FILE  tests: keeps what the streams played, 16-bit, silence left out      ATLANTIS_SILENT=1  plays without being heard
//   ATLANTIS_SOUND_TEST=none:5,back:9,lost:12  tests: seconds after the start: no device any more; one again; the device in use breaks down
//   ATLANTIS_DELAY_LOG=FILE   tests: how long a sound takes, a line each (also audio.cpp)
#include "sound.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace snd {
double now() { return double(SDL_GetTicksNS()) / 1e9; }
namespace {
constexpr double Held = 0.25;                           // the game's thread has not asked for so long: it stands still
constexpr double Margin = 0.004;                        // Low: how long before the device runs dry a block is mixed
}
// The sound thread takes no lock that the game or a reading thread could hold for long: if Windows put them aside just then, the sound would break off.
struct Stream::Parts {
    static constexpr size_t Piece = 1 << 16, Pieces = 1 << 10;
    int rate, channels; SDL_AudioStream* convert = nullptr; std::atomic<int16_t*> pieces[Pieces]{}; std::atomic<size_t> filled{0}, next{0}; std::atomic<bool> ended{false}, held{false}; std::atomic<float> level{1}; std::vector<int16_t> part;
    std::atomic<double> asked{now()}, given{0}, given_at{0}, step{0}; std::atomic<unsigned> turn{0}; double heard = 0; const double made = now();      // given: seconds handed over when SDL last asked, at given_at. turn: odd while these change
    std::FILE* file = [] { const char* e = std::getenv("ATLANTIS_SOUND_FILE"); return e ? std::fopen(e, "ab") : nullptr; }();
    size_t frame() const { return size_t(channels); }
    void feed(int bytes); struct Given { double given, at, step; size_t next; };
    Given last() const { for (;;) { const unsigned n = turn; const Given g{given, given_at, step, next}; if (!(n & 1) && turn == n) return g; } }
    ~Parts() { if (convert) SDL_DestroyAudioStream(convert); if (file) std::fclose(file); for (auto& p : pieces) delete[] p.load(); }
};
namespace {
struct Output {
    std::mutex lock; std::atomic<Stream::Parts*> streams[8]{}; std::atomic<void (*)(float*, int)> fill{nullptr}; std::vector<float> scratch, mixed;      // lock: while mixing
    SDL_AudioDeviceID device = 0; SDL_AudioStream* stream = nullptr; int rate = 48000; bool low = false, started = false, first = true, up = false, gone = false, silent = false;      // the game's thread only
    std::atomic<double> alive{0}, late{0}, pulled{0}, news{0}, deadline{0}; double pretended = 0, look_at = 0, wait = 1, run_from = 0; std::string test;
    std::atomic<bool> counts{false}, wants_low{false}; std::atomic<int> breaks{0}, block{0}, opened{0}; std::atomic<double> longest{0}, slowest{0}, still{0}; double phase = 0, before = 0; int asked = 0;      // the last three: the sound thread's
};
Output& out() { static Output* const o = new Output; return *o; }       // never taken down: the sound thread may outlive main()

void pull(float* to, int frames) {                      // the next part of everything
    Output& o = out(); std::lock_guard l(o.lock); const size_t n = size_t(frames) * 2; if (const auto fill = o.fill.load()) fill(to, frames); else std::fill(to, to + n, 0.f);
    o.scratch.resize(n); for (auto& place : o.streams) if (Stream::Parts* const s = place) { const int got = SDL_GetAudioStreamData(s->convert, o.scratch.data(), int(n * 4)); const float by = s->level; for (int i = 0; i < got / 4; ++i) to[i] += o.scratch[size_t(i)] * by; }
}
void rest(double seconds) {                             // the sound thread's own timer: Sleep() is too coarse
    static const HANDLE timer = CreateWaitableTimerExW(nullptr, nullptr, 2 /* high resolution */, TIMER_ALL_ACCESS); LARGE_INTEGER t; t.QuadPart = -int64_t(seconds * 1e7);
    if (timer && SetWaitableTimer(timer, &t, 0, nullptr, nullptr, FALSE)) WaitForSingleObject(timer, 20);
}
void most(std::atomic<double>& a, double v) { if (v > a) a = v; }
void wanted(void*, SDL_AudioStream* s, int bytes, int) {
    if (bytes <= 0) return; Output& o = out(); const int frames = (bytes + 7) / 8; const double each = double(frames) / o.rate; double t = now();
    // SDL asks when at most one block is left in the device. That moment comes once a block, never early; so the earliest ones tell when the device runs dry, whatever delays this thread.
    const double due = o.phase + each * 1.0005; const bool settled = o.counts && ++o.asked > 3, follows = settled && t <= due + each; o.phase = follows ? std::min(t, due) : t;      // the first blocks after opening come as they like
    if (settled) { most(o.longest, t - o.before); if (!follows) ++o.breaks; }
    o.before = t; const double dry = o.phase + each; o.deadline = dry; if (o.wants_low && follows && dry - t > Margin + 0.0005) { rest(dry - t - Margin); t = now(); }
    o.block = frames; o.late = each; o.mixed.resize(size_t(frames) * 2); pull(o.mixed.data(), frames); if (o.silent) std::fill(o.mixed.begin(), o.mixed.end(), 0.f);
    SDL_PutAudioStreamData(s, o.mixed.data(), frames * 8); const double done = now(); most(o.slowest, done - t); if (follows && done > dry) ++o.breaks; o.pulled = done;
}

bool SDLCALL heard_of(void*, SDL_Event* e) { if (e->type == SDL_EVENT_AUDIO_DEVICE_ADDED || e->type == SDL_EVENT_AUDIO_DEVICE_REMOVED) out().news = now(); return true; }
void report() {
    const Output& o = out(); const char* d = SDL_GetCurrentAudioDriver();
    std::fprintf(stderr, "[sound] %s, delay %s: blocks of %d at %d Hz, %d breaks in %.0f s, longest wait %.1f ms, slowest mix %.1f ms, device opened %d times, stood still %.1f s\n", d ? d : "no driver", o.low ? "low" : "normal", o.block.load(), o.rate, o.breaks.load(), now() - o.run_from,
        o.longest * 1000, o.slowest * 1000, o.opened.load(), o.still.load());
}
void close() { Output& o = out(); if (o.device) SDL_CloseAudioDevice(o.device); o.device = 0; }       // the stream stays, with all that is in it
bool open() {
    Output& o = out(); close(); if (o.gone) return SDL_SetError("none, for a test");
    if (!o.up) { if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) return false; o.up = true; }
    SDL_SetHint(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES, o.low ? "256" : nullptr);      // Windows rounds it to what the device can do, often 10 ms whatever is asked
    o.device = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, nullptr); if (!o.device) return false;
    SDL_AudioSpec have{}; int block = 0; SDL_GetAudioDeviceFormat(o.device, &have, &block); if (!o.stream) {
        if (o.first && have.freq >= 22050) o.rate = have.freq; const SDL_AudioSpec spec{SDL_AUDIO_F32LE, 2, o.rate};
        o.stream = SDL_CreateAudioStream(&spec, nullptr); if (!o.stream) { close(); return false; }
        SDL_SetBooleanProperty(SDL_GetAudioStreamProperties(o.stream), SDL_PROP_AUDIOSTREAM_AUTO_CLEANUP_BOOLEAN, false); SDL_SetAudioStreamGetCallback(o.stream, wanted, nullptr);
    }
    if (have.freq > 0) o.late = double(block) / have.freq;
    const char* d = SDL_GetCurrentAudioDriver(); o.counts = d && std::strcmp(d, "dummy") && std::strcmp(d, "disk"); o.asked = 0; ++o.opened; if (!SDL_BindAudioStream(o.device, o.stream)) { close(); return false; }
    return true;
}
void start() {
    Output& o = out(); if (o.started) return; o.started = true; o.silent = std::getenv("ATLANTIS_SILENT") != nullptr; if (const char* e = std::getenv("ATLANTIS_SOUND_TEST")) { o.test = e; o.gone = o.test.starts_with("none:0"); }
    o.run_from = o.pulled = o.alive = now(); SDL_AddEventWatch(heard_of, nullptr); if (!open()) std::fprintf(stderr, "[sound] no device: %s\n", SDL_GetError()); o.first = false; std::atexit(report);
}
void again() { Output& o = out(); close(); if (o.up) SDL_QuitSubSystem(SDL_INIT_AUDIO); o.up = false; const bool ok = open(); std::fprintf(stderr, "[sound] the device was lost: %s\n", ok ? "found one again" : SDL_GetError()); }
bool lost() {                                           // SDL plays into nothing when the device is gone and Windows names no other, and never comes back by itself if the same one works again
    const Output& o = out(); const char* name = o.device ? SDL_GetAudioDeviceName(o.device) : nullptr; int n = 0; SDL_AudioDeviceID* const all = SDL_GetAudioPlaybackDevices(&n); bool ours = false;
    for (int i = 0; i < n; ++i) { const char* other = SDL_GetAudioDeviceName(all[i]); ours |= other && name && !std::strcmp(name, other); } SDL_free(all); return n > 0 && !ours;
}
void test_steps(double t) {
    Output& o = out(); const size_t mark = o.test.find(':'); if (mark == std::string::npos || t - o.run_from < std::atof(o.test.c_str() + mark + 1)) return;
    const std::string what = o.test.substr(0, mark); const size_t end = o.test.find(','); o.test = end == std::string::npos ? "" : o.test.substr(end + 1);
    if (what == "none") { o.gone = true; close(); } else if (what == "back") { o.gone = false; o.look_at = 0; } else if (what == "lost") again();
}
}

int rate() { start(); return out().rate; }
void mixer(void (*fill)(float*, int)) { start(); out().fill = fill; }
bool game_runs() { return now() - out().alive <= Held; }
double handed_over() { return out().deadline; }
void low_delay(bool on) {
    Output& o = out(); if (on == o.low) return; o.low = on; o.wants_low = on; if (!o.device) return;
    if (!open()) std::fprintf(stderr, "[sound] no device: %s\n", SDL_GetError());       // each_refresh tries again
}
void each_refresh() {
    Output& o = out(); if (!o.started) return; const double t = now(), stood = t - o.alive; o.alive = t; if (stood > Held) o.still = o.still + stood - Held;
    if (!o.test.empty()) test_steps(t);
    if (t - o.pulled > Held) {                          // nobody listens: sounds end and speech and movies go on all the same
        static std::vector<float> none; if (t - o.pretended < Held) if (const int n = int((t - o.pretended) * o.rate); n > 0) { none.resize(size_t(n) * 2); pull(none.data(), n); }
        o.pretended = t;
    }
    if (const double heard = o.news; heard && t - heard > 0.6) { o.news = 0; o.look_at = 0; if (o.device && lost()) { again(); o.wait = 1; } }      // Windows and SDL have settled by now
    if (o.device || t < o.look_at) return;
    if (o.wait > 0 && o.look_at && open()) std::fprintf(stderr, "[sound] a device was found\n"), o.wait = 1; else { o.look_at = t + o.wait; o.wait = o.up ? 1 : std::min(o.wait * 2, 60.); }      // without Windows' audio service each try takes long
}

void Stream::Parts::feed(int bytes) {
    const double t = now(); if (held || t - asked > Held) return;
    const size_t from = next, n = std::min(size_t(bytes + 1) / 2 / frame() * frame() + frame(), filled - from); if (!n) return;
    part.resize(n); for (size_t i = 0; i < n;) { const size_t at = from + i, many = std::min(n - i, Piece - at % Piece); std::copy_n(pieces[at / Piece].load() + at % Piece, many, &part[i]); i += many; }
    SDL_PutAudioStreamData(convert, part.data(), int(n * 2)); if (file) std::fwrite(part.data(), 2, n, file);
    static std::FILE* const log = [] { const char* e = std::getenv("ATLANTIS_DELAY_LOG"); return e ? std::fopen(e, "a") : nullptr; }(); if (log && !from) { std::fprintf(log, "stream %d mixed %.2f\n", rate, (t - made) * 1000); std::fflush(log); }
    ++turn; given = double(from / frame()) / rate; given_at = t; step = double(n / frame()) / rate; next = from + n; ++turn;
}
Stream::Stream(int rate, int channels) : p(new Parts{rate, channels}) {
    const SDL_AudioSpec from{SDL_AUDIO_S16LE, channels, rate}, to{SDL_AUDIO_F32LE, 2, snd::rate()}; p->convert = SDL_CreateAudioStream(&from, &to); if (!p->convert) { std::fprintf(stderr, "[sound] %s\n", SDL_GetError()); return; }
    SDL_SetBooleanProperty(SDL_GetAudioStreamProperties(p->convert), SDL_PROP_AUDIOSTREAM_AUTO_CLEANUP_BOOLEAN, false);
    SDL_SetAudioStreamGetCallback(p->convert, [](void* u, SDL_AudioStream*, int more, int) { if (more > 0) static_cast<Parts*>(u)->feed(more); }, p);
    for (auto& place : out().streams) if (!place) { place = p; break; }         // there are never more than three
}
Stream::~Stream() { for (auto& place : out().streams) if (place == p) place = nullptr; { std::lock_guard l(out().lock); } delete p; }       // the lock: the sound thread may be at it just now
void Stream::add(const int16_t* s, size_t count) {      // one thread adds at a time
    size_t at = p->filled; const size_t end = std::min(at + count, Parts::Piece * Parts::Pieces);
    while (at < end) { auto& piece = p->pieces[at / Parts::Piece]; if (!piece) piece = new int16_t[Parts::Piece]; const size_t n = std::min(end - at, Parts::Piece - at % Parts::Piece); std::copy_n(s, n, piece + at % Parts::Piece); s += n; at += n; }
    p->filled = end;
}
void Stream::finish() { p->ended = true; }
void Stream::level(float volume) { p->level = volume; }
void Stream::hold(bool on) { p->held = on; }
bool Stream::over() { const auto g = p->last(); return p->ended && g.next == p->filled && now() - g.at > g.step + out().late; }
double Stream::waiting() { return double((p->filled - p->next) / p->frame()) / p->rate; }
double Stream::position() {
    const double t = now(), since = std::min(t - p->asked, Held); p->asked = t; const auto g = p->last();
    if (p->ended && g.next == p->filled && t - g.at > g.step) return p->heard += since;       // nothing to follow: the sound is over
    if (g.at > 0) p->heard = std::max(p->heard, g.given - out().late + std::min(t - g.at, g.step));
    return p->heard;
}
}
