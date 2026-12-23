// Reads the game's movies: Sony's STR format, version 2, with XA sound. Knows nothing of the game. Written from the public descriptions of the
// format; src/media/movie_check.cpp compares it with ffmpeg.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace media {
constexpr size_t RawSector = 2352;
// A sector from an .iso has only the first 2048 bytes: the head is gone and so is the end of the sound, 2 of 18 groups. from_iso makes a whole one of it as far as it can, marked by its
// first byte; sound is known by its pattern, and what is missing is worked out from both sides.
void from_iso(const uint8_t* data, uint8_t* raw);
struct Picture {                                        // 4:2:0, full range; whole blocks of 16x16
    int number = 0, wide = 0, high = 0; std::vector<uint8_t> y, cb, cr;
    std::vector<uint8_t> rgb() const;                   // 3 bytes a pixel; colours are blended between their samples, where the console repeated them
};
struct XaSound {                                        // one channel of XA sound; decoding goes on from sector to sector
    int rate = 0, channels = 0; int32_t before[2][2]{};
    bool sector(const uint8_t* raw, std::vector<int16_t>& out, int coding);      // adds to out (left and right in turn); false: not sound. coding: of a sector from an .iso, 1 two channels, 4 half the rate
    void finish(std::vector<int16_t>& out);             // no more will come. Sound from an .iso comes out one sector later: the holes are filled when both sides are known
private:
    std::vector<int16_t> late, past[2]; void bridge(const uint8_t* next, int c);
};
struct Movie {
    std::vector<Picture> pictures; std::vector<int16_t> sound; XaSound xa; int damaged = 0;       // pictures: finished ones, for the caller to take away
    void sector(const uint8_t* raw);
private:
    std::vector<uint8_t> packed; int number = -1, wide = 0, high = 0, parts = 0, have = 0, silent = 0; size_t bytes = 0;     // silent: sectors since the last one with sound; every eighth has it
};
struct Clip {                                           // one of the 496 streamed clips (speech, jingles): 32 of them lie side by side in each stretch of the disc
    uint32_t next, end; XaSound xa;                     // next: the sector to read
    Clip(int number, uint32_t first, uint32_t sectors) : next(first + uint32_t(number & 31)), end(first + sectors), channel(number & 31), apart(number >= 480 ? 16 : 32) {}
    bool sector(const uint8_t* raw, std::vector<int16_t>& out);      // takes that sector and moves on; false: that was the end
private:
    int channel; uint32_t apart;
};
bool unpack(const uint8_t* data, size_t bytes, Picture& to);    // to: wide and high are set
}
