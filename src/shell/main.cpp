// The game's window, from its start to its end. Built twice, once for each region; start.cpp picks one.
#include "shell.h"
#include "version.h"
#include <SDL3/SDL.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
namespace atl { bool live_failed(); bool in_play(); bool button_held(); namespace controls { bool event(const SDL_Event& e); } }

namespace shell {
static SDL_Window* window = nullptr;
void leave() { std::exit(0); }
void fail(const std::string& what) {
    std::fprintf(stderr, "[shell] %s\n", what.c_str()); std::fflush(stderr); if (!options.hidden) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Atlantis: ReSurfaced", what.c_str(), window); std::exit(1);
}
// The screen stays awake during play. It may sleep while the window is minimised, or when nothing was pressed for ten minutes in a menu, in pause or during the demo.
static void mind_the_screen() {
    static const Uint64 enough = [] { const char* e = std::getenv("ATLANTIS_SLEEPY"); return Uint64(e ? std::atoi(e) : 600) * 1000; }();        // tests: seconds
    static Uint64 last = 0; const Uint64 now = SDL_GetTicks(); if (atl::in_play() || atl::button_held()) last = now;
    const bool may_sleep = now - last >= enough || SDL_GetWindowFlags(window) & SDL_WINDOW_MINIMIZED; if (may_sleep == SDL_ScreenSaverEnabled()) return;
    if (may_sleep) SDL_EnableScreenSaver(); else SDL_DisableScreenSaver();
    if (options.control_port) std::fprintf(stderr, "[shell] the screen %s\n", may_sleep ? "may sleep" : "stays awake");
}
void each_refresh() {
    static bool shown = false; if (!shown && !options.hidden) { shown = true; SDL_ShowWindow(window); }        // by now it has its size and place
    if (atl::live_failed()) fail("The graphics card can't show the game. It needs Vulkan 1.3: a newer driver may help.");
    for (SDL_Event e; SDL_PollEvent(&e);) if (e.type == SDL_EVENT_QUIT || e.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) leave();       // keys and controllers: the filter in live.cpp has already taken them
    mind_the_screen(); if (options.control_port) control();
    test_fault();
}
int play() {
    const auto& o = options;
    watch_for_faults(); std::fprintf(stderr, "Atlantis: ReSurfaced %s\n", ATLANTIS_VERSION);
    SDL_SetAppMetadata("Atlantis: ReSurfaced", ATLANTIS_VERSION, nullptr);
    if (o.hidden) SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");      // a hidden window never has the focus
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMEPAD)) fail(std::string("Windows did not give the game a window, sound or controllers: ") + SDL_GetError());
    std::string why; if (!open_disc(why)) fail(why);
    window = SDL_CreateWindow("Atlantis: ReSurfaced", 1280, 960, SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIDDEN); if (!window) fail(std::string("The window can't be opened: ") + SDL_GetError());
    if (const HWND w = static_cast<HWND>(SDL_GetPointerProperty(SDL_GetWindowProperties(window), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr))) {      // the icon start.cpp made from the disc
        const std::string f = o.data + "\\icon.ico"; const std::wstring name = std::filesystem::path(std::u8string(f.begin(), f.end())).wstring();
        for (const auto [what, across] : {std::pair{ICON_BIG, GetSystemMetrics(SM_CXICON)}, std::pair{ICON_SMALL, GetSystemMetrics(SM_CXSMICON)}})
            if (const HANDLE i = LoadImageW(nullptr, name.c_str(), IMAGE_ICON, across, across, LR_LOADFROMFILE)) SendMessageW(w, WM_SETICON, WPARAM(what), LPARAM(i));
    }
    run(); return 0;
}
}
