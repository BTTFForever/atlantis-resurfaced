// Copies the game disc from a CD drive into an image with everything in it, speech and movies too. Knows how to deal with scratches.
#pragma once
#include <atomic>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>
namespace cd {
struct Drive { wchar_t letter; uint32_t sectors; };      // a disc is in it; sectors: its first track, without the gap before the sound tracks
std::vector<Drive> drives();                            // those with a data disc
struct Progress { std::atomic<uint32_t> done{0}, all{0}, left{0}; std::atomic<bool> second{false}, stop{false}; };     // left: sectors that could not be read so far; second: going back to them; stop: enough
// Reads every sector of "from" that is still missing in the file. missing: in, which ones (empty: all of them); out, those that could not be read. False: the file can't be written or the disc is gone.
bool copy(const Drive& from, const std::wstring& file, std::vector<uint32_t>& missing, Progress& p);
bool intact(const uint8_t* raw);                        // the sector's own checksum is right
}
