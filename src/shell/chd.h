// Reads .chd files, MAME's compressed disc images, version 5. Written from the format's public description.
#pragma once
#include <cstdint>
#include <fstream>
#include <memory>
#include <vector>
namespace chd {
class File {
    struct Map; std::shared_ptr<const Map> map; std::ifstream file; int64_t now = -1; std::vector<uint8_t> block, packed;      // block: the one unpacked last, number "now"
    bool unpack(uint32_t hunk);
public:
    uint32_t unit = 0;                                  // bytes from sector to sector: 2448 of a CD (the last 96 are of no use here), 2048 of an .iso
    bool open(std::ifstream&& from);
    bool read(uint64_t at, uint32_t bytes, void* to);
};
}
