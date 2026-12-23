// Where movies, speech, effects and music go out: mixed here, played on Windows' own choice of device by SDL (docs/SOUND.md).
#pragma once
#include <cstddef>
#include <cstdint>

namespace snd {
int rate();                                             // of the mix, left and right in floats; it stays as the first device had it
void mixer(void (*fill)(float* stereo, int frames));    // effects and music: overwrites "stereo". Called from the sound thread
bool game_runs();                                       // false: the game's thread has not come by for a quarter of a second, so its sound stands still
void each_refresh();                                    // from the game's thread: finds a device again when there is none, and keeps time without one
void low_delay(bool on);                                // applies at once
double handed_over();                                   // for the delay log: when the block being mixed will be played at the latest, by the clock below
double now();                                           // seconds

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
    struct Parts;
private:
    Parts* p;
};
}
