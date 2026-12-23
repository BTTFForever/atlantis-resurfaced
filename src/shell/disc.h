// The player's disc in a drive ("D:\\"), or an image of it: .cue with its first .bin, or .chd, .bin, .img, .iso.
#pragma once
#include <cstdint>
#include <fstream>
#include <string>
#include <vector>
#include "cd.h"
#include "chd.h"
namespace shell {
class Disc {
    std::ifstream file; int bytes = 0, head = 0;        // of a sector in the image, and where its 2048 bytes of data begin
    chd::File packed; int apart = 0;                    // apart: 0 not a .chd, else bytes from sector to sector in it
    std::shared_ptr<cd::Reader> drive;
    bool sectors(uint32_t first, uint32_t count, char* to);        // as they are in the image
public:
    bool open(const std::string& utf8);
    void let_others();                                  // for reading ahead: waits while speech or a film needs the drive
    bool in_drive() const { return drive != nullptr; }
    bool cut() const { return bytes == 2048; }          // no room for all of the sound
    bool data(uint32_t sector, uint32_t count, void* to);
    bool raw(uint32_t sector, uint8_t* to);             // all 2352 bytes: sound and movies. From an .iso: media::from_iso
    bool find(const char* name, uint32_t& sector, uint32_t& size);      // in the top folder
};
}
