// The player's disc image: .cue with its first .bin, or .bin, .img, .iso.
#pragma once
#include <cstdint>
#include <fstream>
#include <string>
#include <vector>
namespace shell {
class Disc {
    std::ifstream file; int bytes = 0, head = 0;        // of a sector in the image, and where its 2048 bytes of data begin
public:
    bool open(const std::string& utf8);
    bool data(uint32_t sector, uint32_t count, void* to);
    bool raw(uint32_t sector, uint8_t* to);             // all 2352 bytes: sound and movies. Not in an .iso
    bool find(const char* name, uint32_t& sector, uint32_t& size);      // in the top folder
};
}
