// Plays the banks of bank.h: sound effects and one song, mixed to stereo, in place of the console's sound chip and Sony's libsnd. Volumes, pitches, envelopes, tempo and
// the choice of voices follow the originals. Knows nothing of the game. One thread at a time: the caller locks.
#pragma once
#include "bank.h"
#include <array>
#include <memory>
#include <utility>
#include <vector>

namespace media {
class Resampler;
class Synth {
public:
    // rate: of the output; refresh: the console's screen, 60 or 50, which its music is timed by; ticks: how often a second that really happens, 0 = as named (a console: 59.83 or 49.76)
    explicit Synth(int rate, int refresh = 60, double ticks = 0); ~Synth();
    // true: the chip's own filter, music moved on once a refresh, volumes in steps, 24 voices for everything, so effects cut off notes.
    // false: a clean filter, notes exactly on time, volumes glide, and effects (24 voices) and music (32) keep out of each other's way.
    bool original = false, mono = false;
    int reverb_depth = 32;                              // 0 to 127. The game sets 32 once, but nearly every song brings its own, which then stays
    long clipped = 0;                                   // output values that had to be cut off so far

    void render(float* stereo, int frames);             // the next part of the mix, left and right in turn, -1 to 1

    // Effects. tone: from Bank::sound. The voice, 0 to 55, is the caller's until stop(), also after the sound has ended. -1: no voice free, or an empty tone; for
    // the other functions a voice that is not the caller's is one that has ended.
    int play(const Bank& bank, int tone, float left, float right, int note = 60, int fine = 0);
    void stop(int voice);                               // lets it die away as its envelope says
    void volume(int voice, float left, float right);    // 0 to 127
    void pitch(int voice, int note, int fine);          // fine: 128ths of a semitone
    void reverb(int voice, bool on);                    // play() sets what the tone asks for
    bool ended(int voice) const;                        // the sample is over, or the voice silent
    bool loops(int voice) const;                        // it has come to the start of its loop, so it will not end by itself

    // Music. A song starts silent or loud as said and goes round for ever.
    bool start_song(const Bank& bank, int number, int volume = 127);
    void stop_song();                                   // held notes die away
    void pause_song(bool paused);                       // held notes die away; goes on where it was
    void song_volume(int left, int right);              // 0 to 127
    bool song_playing() const { return song.bank && !song.paused; }
    int song_rounds() const { return song.rounds; }     // how often it went back to its loop

    void forget(const Bank& bank);                      // before a bank goes away: cuts off everything that uses it
    void silence();                                     // cuts off everything, reverb too
    int voices() const; long notes_cut = 0;             // for tests: voices sounding now; notes that lost their voice while still held

private:
    struct Registers { const Sample* sample = nullptr; int pitch = 0; float left = 0, right = 0; uint16_t adsr1 = 0, adsr2 = 0; bool reverb = false; };
    struct Voice {
        Registers set, now; bool key_on = false, key_off = false, changed = false;    // set: what the next flush hands over
        enum Owner : uint8_t { Nobody, Song, Effect } owner = Nobody; bool held = false, locked = false; const Bank* bank = nullptr;
        int tone = 0, program = 0, note = 0, velocity = 0, channel = 0, pan = 64, priority = 0, age = 0, quiet = 0, seen = 0;   // seen: envelope at the last flush
        enum Phase : uint8_t { Off, Attack, Decay, Sustain, Release } phase = Off; int level = 0, counter = 0, place = 0, part = 0; bool looping = false, again = false; float left = 0, right = 0;
        void envelope();
    };
    struct Channel { int program = 0, pan = 64, volume = 127; };
    struct SongState {
        const Bank* bank = nullptr; const uint8_t *data = nullptr, *end = nullptr, *start = nullptr, *at = nullptr, *loop = nullptr; bool paused = false;
        int64_t wait = 0; int resolution = 0, step = 0, status = 0, channel = 0, left = 127, right = 127, loops = 0, parameter = 0, value = 0, given = 0, rounds = 0;
        bool loop_open = false, loop_set = false; std::array<Channel, 16> channels; std::array<uint8_t, 128> volumes{};
    } song;
    std::array<Voice, 56> all; std::unique_ptr<Resampler> clean, out;
    int rate, refresh, damper = 0; double ticks, to_tick = 0, out_at = 0; std::vector<float> made;       // made: 44,100 Hz, not yet taken
    struct Echo { std::vector<float> buffer; size_t at = 0, in_at = 0; float in[2][64]{}, back[2][32]{}; bool odd = false; } echo;

    const Voice* effect(int voice) const; Voice* effect(int voice) { return const_cast<Voice*>(std::as_const(*this).effect(voice)); }
    int allocate(int from, int to, int priority);
    void key_on(int voice, const Bank& bank, int tone, int pitch, int slower);
    void key_off(Voice& v);
    void music_volume(Voice& v, int channel_volume, int pan);
    void flush(); void tick(); void event(); int64_t delta(); void tempo(int64_t beats); void controller(int number, int value);
    void note_on(int note, int velocity); void notes_off(int note); void bend(int value); void revolume(int volume, int pan);
    void mix(float* stereo); void reverberate(const float* in, float* add);
};
}
