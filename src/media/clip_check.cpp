// clip_check DISC.bin PROGRAM TABLE(hex) LOAD(hex) [OUT]: length of every streamed clip, in seconds; OUT: also the samples, OUT<n>.pcm
//   g++ -O2 -std=c++20 src/media/clip_check.cpp src/media/movie.cpp -o build/clip_check.exe
#include "movie.h"
#include <cstdio>
#include <cstdlib>
#include <string>
int main(int argc, char** argv) {
    if (argc < 5) return 2;
    std::FILE *disc = std::fopen(argv[1], "rb"), *exe = std::fopen(argv[2], "rb"); if (!disc || !exe) return 2;
    uint32_t rows[32]; std::fseek(exe, long(0x800 + std::strtoul(argv[3], nullptr, 16) - std::strtoul(argv[4], nullptr, 16)), SEEK_SET); if (std::fread(rows, 8, 16, exe) != 16) return 2;
    for (int n = 0; n < 496; ++n) {
        media::Clip c(n, rows[n / 32 * 2], rows[n / 32 * 2 + 1]); uint8_t raw[2352]; std::vector<int16_t> s; bool more = true;
        while (more && c.next < c.end) { _fseeki64(disc, c.next * 2352ll, SEEK_SET); if (!std::fread(raw, 2352, 1, disc)) break; more = c.sector(raw, s); }
        std::printf("%d %.4f %d %d %s\n", n, c.xa.rate ? double(s.size()) / c.xa.channels / c.xa.rate : 0, c.xa.rate, c.xa.channels, more ? "no-end-mark" : "ok");
        if (argc > 5) { std::FILE* f = std::fopen((argv[5] + std::to_string(n) + ".pcm").c_str(), "wb"); std::fwrite(s.data(), 2, s.size(), f); std::fclose(f); }
    }
}
