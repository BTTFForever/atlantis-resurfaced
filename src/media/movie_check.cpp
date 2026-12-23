// movie_check DISC.bin FIRST COUNT OUT: writes OUT.yuv (I420), OUT.pcm (16-bit), OUT.sectors (for ffmpeg) and, of the middle picture, OUT.ppm
//   g++ -O2 -std=c++20 src/media/movie_check.cpp src/media/movie.cpp -o build/movie_check.exe
#include "movie.h"
#include <cstdio>
#include <cstdlib>
#include <string>
int main(int argc, char** argv) {
    if (argc != 5) return 2;
    std::FILE* in = std::fopen(argv[1], "rb"); if (!in) return 2; const long long first = std::atoll(argv[2]); const int count = std::atoi(argv[3]); const std::string out = argv[4]; _fseeki64(in, first * 2352, SEEK_SET);
    std::FILE *yuv = std::fopen((out + ".yuv").c_str(), "wb"), *raw = std::fopen((out + ".sectors").c_str(), "wb"); media::Movie m; uint8_t s[2352]; int done = 0, first_number = -1, last = 0; long sectors = 0;
    while (last < count && std::fread(s, sizeof s, 1, in)) {
        std::fwrite(s, sizeof s, 1, raw); ++sectors; m.sector(s);
        for (auto& p : m.pictures) {
            if (first_number < 0) first_number = p.number;
            if (last && p.number != last + 1) std::printf("gap at %d\n", p.number);
            last = p.number;
            for (auto* v : {&p.y, &p.cb, &p.cr}) std::fwrite(v->data(), 1, v->size(), yuv);
            if (++done == count / 2) { std::FILE* f = std::fopen((out + ".ppm").c_str(), "wb"); std::fprintf(f, "P6 %d %d 255\n", p.wide, p.high); const auto c = p.rgb(); std::fwrite(c.data(), 1, c.size(), f); std::fclose(f); }
        }
        m.pictures.clear();
    }
    std::FILE* a = std::fopen((out + ".pcm").c_str(), "wb"); std::fwrite(m.sound.data(), 2, m.sound.size(), a); std::fclose(a); std::fclose(yuv); std::fclose(raw);
    std::printf("%s: %d pictures from %d, %d damaged, %ld sectors, sound %d Hz %d channels %.2f s\n", out.c_str(), done, first_number, m.damaged, sectors, m.xa.rate, m.xa.channels, m.sound.size() / 2.0 / 37800);
}
