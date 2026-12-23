// Where movies, speech, effects and music go out: SDL mixes them (docs/SOUND.md).
#pragma once
#include <cstddef>
#include <cstdint>

namespace snd {
// A stream of 16-bit samples. All calls from the game's thread, except add() and finish(), which may come from another.
struct Stream {
    Stream(int rate, int channels); ~Stream();
    Stream(const Stream&) = delete; Stream& operator=(const Stream&) = delete;
    void add(const int16_t* samples, size_t count); void finish();      // finish: no more will come
    double position();                                  // seconds heard so far. Call it often: when the calls stop (the game is held up), the sound waits as well
    void level(float volume);                           // 0 to 1, on top of the program's own volume
    void hold(bool on);                                 // stand still at once, and go on
    bool over();                                        // everything has been played
    double waiting();                                   // seconds added but not yet played
private:
    struct Parts; Parts* p;
};
}
