// Reads the game's sound banks: PS1 samples, the instruments made of them (Sony's VAB) and the songs that use them (Sony's SEQ). Knows nothing of the game or the
// engine; docs/SOUND.md describes the format, src/media/synth.h plays what comes out of it and src/media/synth_check.cpp tests it.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace media {
struct Sample {                                         // one recording, unpacked
    std::vector<int16_t> pcm;                           // a looping one holds its loop again until the unpacking repeats itself
    int loop = -1, mark = -1;                           // loop: where to go on after the last value, -1 = it ends there; mark: where the loop starts the first time
    int blocks = 0, bad = 0;                            // packed blocks up to its end, and how many of them had an impossible header
};
struct Tone {                                           // a sample with its pitch, envelope and place in the mix; volumes and pans are 0 to 127, 64 = middle
    uint8_t priority, mode, volume, pan, centre, fine, low, high, bend_down, bend_up; uint16_t adsr1, adsr2; int sample;      // mode 4: with reverb; sample: -1 = none
    int id() const { return low + 256 * high; }         // effect banks keep the game's sound number where the note range would be
};
struct Program { uint8_t tones = 0, volume = 0, pan = 0; int first = 0; };        // an instrument: its tones start at Bank::tones[first], always 16 places
struct Bank {                                           // must stay where it is while a Synth plays from it
    uint32_t kind = 0, id = 0; uint8_t volume = 0;      // kind 4: music, the others: effects
    std::array<Program, 128> programs; std::vector<Tone> tones; std::vector<Sample> samples; std::array<std::vector<uint8_t>, 10> songs;       // samples[0] is empty, as in the format
    bool read(const uint8_t* data, size_t size);        // the whole resource, from its XFSA header on; false: damaged or not a sound bank
    int sound(int number) const;                        // the tone for a sound number of the game, or -1. The original's own search, so two with one number: the last
};
Sample unpack(const uint8_t* packed, size_t size);
}
