// The Vulkan 1.3 side: draws what the reader hands over into a picture of any resolution and shows it in a window.
// vulkan-1.dll is loaded at run time, so a PC without Vulkan can still start the game with the other renderer.
#pragma once
#include "reader.h"
#include <memory>
#include <string>

namespace gfx {
struct Settings {
    void* window = nullptr;                             // HWND, or null to draw without a window
    int scale = 0;                                      // 0: drawn at the window's exact size; tests: 1 to 16 pixels per console pixel
    int wide = 0, high = 0;                             // tests: drawn as if the window had this size
    int smoothing = 0;                                  // Smoothing below; lowered by itself while the graphics card can't keep up
    double slower = 1; unsigned slower_for = ~0u;       // tests: count the graphics card's time this many times, for so many pictures
    bool validate = false;
    int sync = 1; bool variable = false;                // Sync below; variable: the screen waits for our pictures (variable refresh)
    bool stretched = false;                             // menus fill a wide picture
};
enum Sync { NoWait, Wait, Adaptive };                 // Adaptive: waits for the screen, but a late picture is shown at once
enum Smoothing { Off, Fxaa, Twice, Four };            // Twice and Four draw that many times the pixels and average them
struct Stats { unsigned long pictures = 0, shown = 0, triangles = 0, batches = 0, problems = 0; double wait_ms = 0, gpu_ms = 0; };    // gpu_ms: the graphics card's time for a picture, lately

class Vulkan : public Output {
public:
    static std::unique_ptr<Vulkan> create(const Settings& s, std::string& why_not);
    virtual void source(const uint16_t* store) = 0;     // Reader::pixels()
    virtual bool grab(int w, int h, std::vector<uint8_t>& rgba, bool fill = false) = 0;   // the picture last finished, at any size; fill: no black bars, whatever its shape
    virtual void smoothing(int level) = 0;
    virtual void sync(int how, bool variable) = 0;
    virtual void stretch(bool on) = 0;
    virtual void quiet(bool on) = 0;                    // a finished picture is not shown: the window has it already
    virtual const Stats& stats() const = 0;
    virtual const char* card() const = 0;
};
}
