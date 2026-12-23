// Tests src/native/sound.cpp without the game and without a sound: SDL's dummy driver, whose devices come, go and take turns as the default as Windows' do. A stream of
// 6 seconds plays meanwhile; a movie follows position(), so it must neither stop nor run away.
//   g++ -std=c++20 -O2 -Isrc/native tools/sound_check.cpp src/native/sound.cpp -o ../runs/sound_check.exe -static $(pkg-config --static --libs sdl3) && ../runs/sound_check.exe
#include "sound.h"
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <vector>
// SDL's own, for its drivers; not in its headers, but in the static library
struct SDL_AudioDevice;
extern "C" SDL_AudioDevice* SDL_AddAudioDevice(bool recording, const char* name, const SDL_AudioSpec* spec, void* handle);
extern "C" void SDL_AudioDeviceDisconnected(SDL_AudioDevice* device);
extern "C" void SDL_DefaultAudioDeviceChanged(SDL_AudioDevice* device);

static int bad = 0; static std::vector<float> heard;
struct Step { double at; std::function<void()> what; };
static void run(const char* name, std::vector<Step> steps) {
    snd::Stream s(37800, 2); std::vector<int16_t> part(37800 * 2, 1000); for (int i = 0; i < 6; ++i) s.add(part.data(), part.size()); s.finish();
    const double begin = snd::now(); double last = 0, stuck = 0, moved = begin, jump = 0, t = begin; size_t next = 0; bool back = false;
    while (!s.over() && t - begin < 12) {
        while (next < steps.size() && t - begin >= steps[next].at) steps[next++].what();
        for (SDL_Event e; SDL_PollEvent(&e);) {} snd::each_refresh(); const double p = s.position(), now = snd::now();
        back |= p < last; jump = std::max(jump, p - last); if (p > last) { stuck = std::max(stuck, now - moved); moved = now; } last = p; SDL_Delay(16); t = snd::now();
    }
    const double took = t - begin; const bool ok = !back && took > 5.7 && took < 7 && stuck < 0.6 && jump < 0.15; bad += !ok;
    std::printf("%-58s %s  6 s took %.2f s, stood still at most %.2f s, moved on at most %.3f s at once%s\n", name, ok ? "ok " : "BAD", took, stuck, jump, back ? ", went BACK" : "");
}
int main(int, char**) {
    SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy"); SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1"); SDL_Init(SDL_INIT_EVENTS);
    const auto device = [](const char* name, int rate, int channels) { const SDL_AudioSpec spec{SDL_AUDIO_F32LE, channels, rate}; static int handle = 0; return SDL_AddAudioDevice(false, name, &spec, new int(++handle)); };
    run("nothing happens", {}); SDL_AudioDevice *a = nullptr, *b = nullptr, *c = nullptr;
    run("the default becomes 48 kHz with 8 channels, then 96 kHz", {{1.5, [&] { a = device("Eight", 48000, 8); SDL_DefaultAudioDeviceChanged(a); }}, {3.5, [&] { b = device("Fast", 96000, 2); SDL_DefaultAudioDeviceChanged(b); }}});
    run("it is unplugged, Windows names another", {{2, [&] { SDL_AudioDeviceDisconnected(b); SDL_DefaultAudioDeviceChanged(a); }}});
    run("it is unplugged, a new one comes two seconds later", {{1.5, [&] { SDL_AudioDeviceDisconnected(a); }}, {3.5, [&] { c = device("Later", 44100, 2); SDL_DefaultAudioDeviceChanged(c); }}});
    run("it breaks down, Windows still names it (after sleep)", {{2, [&] { SDL_AudioDeviceDisconnected(c); }}});
    run("Audio Delay changes, back and forth", {{1, [] { snd::low_delay(true); }}, {2, [] { snd::low_delay(false); }}, {3, [] { snd::low_delay(true); }}});
    std::puts(bad ? "FAULTS" : "all fine"); return bad;
}
