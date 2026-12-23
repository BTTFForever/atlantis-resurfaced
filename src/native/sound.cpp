// Tests: ATLANTIS_SOUND_FILE=FILE keeps what the streams played, 16-bit, silence left out. ATLANTIS_SILENT=1 plays without being heard.
#include "sound.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <vector>

namespace snd {
namespace {
double now() { return double(SDL_GetTicksNS()) / 1e9; }
constexpr double Held = 0.25;                           // the game's thread has not asked for so long: it stands still
}
struct Stream::Parts {
    int rate, channels; SDL_AudioStream* out = nullptr; std::mutex lock; std::vector<int16_t> all; size_t next = 0; bool ended = false, held = false; float level = 1;
    double asked = now(), given_at = 0, given = 0, late = 0, heard = 0, step = 0;      // given: seconds handed over when SDL last asked, at given_at; late: until they are heard
    std::FILE* file = [] { const char* e = std::getenv("ATLANTIS_SOUND_FILE"); return e ? std::fopen(e, "ab") : nullptr; }();
    size_t frame() const { return size_t(channels); }
    void feed(int bytes) {
        std::lock_guard l(lock); const double t = now(); if (held || t - asked > Held) return;
        const size_t n = std::min(size_t(bytes + 1) / 2 / frame() * frame() + frame(), all.size() - next); if (!n) return;
        SDL_PutAudioStreamData(out, &all[next], int(n * 2)); if (file) std::fwrite(&all[next], 2, n, file);
        given = double(next / frame()) / rate; given_at = t; step = double(n / frame()) / rate; next += n;
    }
};
Stream::Stream(int rate, int channels) : p(new Parts{rate, channels}) {
    const SDL_AudioSpec spec{SDL_AUDIO_S16LE, channels, rate};
    p->out = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, [](void* u, SDL_AudioStream*, int more, int) { if (more > 0) static_cast<Parts*>(u)->feed(more); }, p);
    if (!p->out) { std::fprintf(stderr, "[sound] no device: %s\n", SDL_GetError()); return; }
    SDL_AudioSpec have; int block = 0; if (SDL_GetAudioDeviceFormat(SDL_GetAudioStreamDevice(p->out), &have, &block) && have.freq > 0) p->late = double(block) / have.freq;
    SDL_ResumeAudioStreamDevice(p->out);
}
Stream::~Stream() { if (p->out) SDL_DestroyAudioStream(p->out); if (p->file) std::fclose(p->file); delete p; }
void Stream::add(const int16_t* s, size_t count) { std::lock_guard l(p->lock); p->all.insert(p->all.end(), s, s + count); }
void Stream::finish() { std::lock_guard l(p->lock); p->ended = true; }
void Stream::level(float volume) { p->level = volume; }
void Stream::hold(bool on) { std::lock_guard l(p->lock); p->held = on; }
bool Stream::over() { std::lock_guard l(p->lock); return p->ended && p->next == p->all.size() && now() - p->given_at > p->step + p->late; }
double Stream::waiting() { std::lock_guard l(p->lock); return double((p->all.size() - p->next) / p->frame()) / p->rate; }
double Stream::position() {
    static const bool silent = std::getenv("ATLANTIS_SILENT") != nullptr;
    if (p->out) SDL_SetAudioStreamGain(p->out, silent ? 0 : p->level);
    std::lock_guard l(p->lock); const double t = now(), since = std::min(t - p->asked, Held); p->asked = t;
    if (!p->out || (p->ended && p->next == p->all.size() && t - p->given_at > p->step)) {      // nothing to follow: no device, or the sound is over
        p->heard += since; if (!p->out) p->next = std::min(p->all.size(), size_t(p->heard * p->rate) * p->frame()); return p->heard;
    }
    if (p->given_at > 0) p->heard = std::max(p->heard, p->given - p->late + std::min(t - p->given_at, p->step));
    return p->heard;
}
}
