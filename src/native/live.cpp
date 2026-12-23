// Shows the game: our renderer on a thread of its own, on a panel laid over the window. The panel ignores input: keys and mouse still reach the window.
//   ATLANTIS_ANTIALIAS=4x  instead of the "antialias" line in settings.ini (off, fxaa, 2x, 4x)     ATLANTIS_VALIDATE=1  Vulkan's own checks
//   Tests: ATLANTIS_LOOK_SIZE=900x1600  the photographs of tools/gamerun.py show a window of that shape; ATLANTIS_SCALE=N  whole pixels per console pixel, not the window's size; ATLANTIS_PICTURE=3840x2160  drawn as for a window of that size;
//   ATLANTIS_SLOWER=N,P  counts the graphics card's time N times for P pictures, to see the smoothing step down and up again
//   ATLANTIS_LOOK=DIR     tests: when DIR/look appears (a file name), saves our picture there, 960 high
//   ATLANTIS_SCREEN, _WINDOW, _VSYNC, _VARIABLE_REFRESH, _HUD_SCALE, _MENU_SCALE, _HUD: instead of the lines in settings.ini (docs/RENDERER_PLAN.md)
//   ATLANTIS_FRAME_RATE=60  instead of the "frame_rate" line: original (a picture for each of the game's steps), screen, or pictures a second. ATLANTIS_BLEND=0.5, for tests: this moment of each step;
//   ATLANTIS_PACE_LOG=FILE  a line for each picture: when it was begun and handed over, the game's step, how far into it
//   ATLANTIS_STEP_CHECK=DIR  measures what jumps between two steps (src/render/check.h, tools/jumps.py)
//   ATLANTIS_ASPECT=16:9  instead of the "aspect" line in settings.ini (9:16, 4:3, 16:9, 16:10, 21:9, any other from 9:21 to 32:9, auto; in %APPDATA%\\Atlantis or ATLANTIS_DATA)
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 2
#endif
#include <SDL3/SDL.h>
#include "menu.h"
#include "controls.h"
#include "journal.h"
#include "../render/vulkan.h"
#include "../render/pace.h"
#include "../render/check.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace atl {
int settings_version = 0;
static std::map<std::string, std::string> kept; static bool kept_read = false; static std::mutex kept_lock;      // settings.ini
std::string setting(const char* name, const char* variable) {      // from the environment (tests), or a "name = value" line in settings.ini
    if (const char* e = std::getenv(variable)) return e;
    std::lock_guard l(kept_lock); if (!kept_read) {
        kept_read = true; const char *own = std::getenv("ATLANTIS_DATA"), *app = std::getenv("APPDATA"); const std::string file = (own ? std::string(own) : std::string(app ? app : ".") + "\\Atlantis") + "\\settings.ini"; char line[200], key[40], value[40];
        if (std::FILE* f = std::fopen(file.c_str(), "r")) { while (std::fgets(line, sizeof line, f)) if (std::sscanf(line, " %39[a-z_] = %39s", key, value) == 2) kept[key] = value; std::fclose(f); }
    }
    const auto i = kept.find(name); return i == kept.end() ? "" : i->second;
}
void save_setting(const std::string& name, const std::string& to) {
    setting("", "ATLANTIS_"); { std::lock_guard l(kept_lock); kept[name] = to; }
    const char *own = std::getenv("ATLANTIS_DATA"), *app = std::getenv("APPDATA"); const std::string folder = own ? std::string(own) : std::string(app ? app : ".") + "\\Atlantis", file = folder + "\\settings.ini", part = file + "~";
    CreateDirectoryA(folder.c_str(), nullptr); std::vector<std::string> lines; char line[200], key[40]; bool found = false;
    if (std::FILE* f = std::fopen(file.c_str(), "r")) { while (std::fgets(line, sizeof line, f)) { std::string l = line; while (!l.empty() && (l.back() == '\n' || l.back() == '\r')) l.pop_back(); lines.push_back(l); } std::fclose(f); }
    for (std::string& l : lines) if (std::sscanf(l.c_str(), " %39[a-z_] =", key) == 1 && name == key) { l = name + " = " + to; found = true; }
    if (!found) lines.push_back(name + " = " + to);
    std::FILE* f = std::fopen(part.c_str(), "w"); if (!f) return; bool good = true; for (const std::string& l : lines) good &= std::fprintf(f, "%s\n", l.c_str()) > 0;
    if (std::fclose(f) == 0 && good) MoveFileExA(part.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING);
}
namespace {
float size_of(const char* name, const char* variable) { const std::string v = setting(name, variable); const float s = v.empty() ? 1 : float(std::atof(v.c_str())); return s > 0 ? std::clamp(s, 0.5f, 1.0f) : 1; }
std::atomic<float> hud_size{1}, menu_size{1}; std::atomic<bool> stretched{false};
char card_name[256] = "no graphics card yet";
struct Job { rec::Type type; std::vector<uint32_t> data; double when = 0; };
double clock_ms() { static const auto start = std::chrono::steady_clock::now(); return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count(); }
std::atomic<float> screen_rate{60}; int steps_waiting = 0;        // the screen's refreshes a second; pictures in the queue that are complete
std::mutex lock; std::condition_variable more, room; std::deque<Job> jobs; int waiting = 0; bool quit = false;
float shape = 4.0f / 3; bool automatic = false;          // width : height of the picture; automatic: the window's own
std::atomic<float> added{0}, added_above{0};       // left and right; above and below
constexpr float Tallest = 3.0f / 7, Widest = 32.0f / 9; constexpr float Lines = at(240, 256);
int as_high(int high) { return int(high * (Lines + 2 * added_above) / Lines + 0.5f); }
std::atomic<bool> failed{false}, finished{false}; std::thread worker; HWND panel, parent; SDL_Window* window = nullptr; std::string tests;

void look(gfx::Vulkan& vk) {
    std::FILE* f = std::fopen((tests + "/look").c_str(), "r"); if (!f) return;
    char name[260] = ""; const bool ok = std::fscanf(f, "%259[^\n]", name) == 1; std::fclose(f); std::remove((tests + "/look").c_str());
    std::vector<uint8_t> p; int wide = int(1280 * (512 + 2 * added) / 512 + 0.5f), high = as_high(960); if (const char* e = std::getenv("ATLANTIS_LOOK_SIZE")) std::sscanf(e, "%dx%d", &wide, &high); if (!ok || !vk.grab(wide, high, p)) return;
    const std::string part = std::string(name) + "~"; f = std::fopen(part.c_str(), "wb"); if (!f) return;
    std::fprintf(f, "P6 %d %d 255\n", wide, high); for (size_t i = 0; i < p.size(); i += 4) std::fwrite(&p[i], 1, 3, f);
    std::fclose(f); std::rename(part.c_str(), name);
}

void filters(gfx::Reader& r) {                          // settings.ini: texture_filter, effect_filter (smooth unless told otherwise), hud_filter
    const struct { const char *name, *variable; } of[3] = {{"texture_filter", "ATLANTIS_TEXTURE_FILTER"}, {"effect_filter", "ATLANTIS_EFFECT_FILTER"}, {"hud_filter", "ATLANTIS_HUD_FILTER"}};
    const char* names[] = {"original", "smooth", "sharp", "aniso2", "aniso4", "aniso8", "aniso16"};
    for (int k = 0; k < 3; ++k) { const std::string v = setting(of[k].name, of[k].variable); for (uint32_t i = 0; i < 7; ++i) if (v == names[i]) r.filter[k] = k == gfx::Effects && i == gfx::Smooth ? uint32_t(gfx::Soft) : i; if (k == gfx::Effects && v.empty()) r.filter[k] = gfx::Soft; }
}

int smoothing() {                                       // settings.ini: antialias; 4x unless told otherwise
    const std::string v = setting("antialias", "ATLANTIS_ANTIALIAS"); return v == "off" ? gfx::Off : v == "fxaa" ? gfx::Fxaa : v == "2x" ? gfx::Twice : gfx::Four;
}

bool steady() { return setting("picture", "ATLANTIS_CORNERS") != "ps1"; }      // settings.ini: picture; ps1 has the console's whole-pixel corners and bent textures
int vsync() { const std::string v = setting("vsync", "ATLANTIS_VSYNC"); return v == "off" ? gfx::NoWait : v == "adaptive" ? gfx::Adaptive : gfx::Wait; }
bool variable() { return setting("variable_refresh", "ATLANTIS_VARIABLE_REFRESH") == "on"; }
// Pictures a second: 0 as the game makes them, below 0 as the screen shows them.
float frame_rate() { const std::string v = setting("frame_rate", "ATLANTIS_FRAME_RATE"); if (v == "original") return 0; if (v.empty() || v == "screen") return -1; const float r = float(std::atof(v.c_str())); return r >= 30 ? std::min(r, 1000.0f) : 0; }

// Smooth motion: the lists of one picture are held and drawn several times, each a little further from the game's last step to this one. The last time counts:
// it is the game's own picture, and moves the textures.
struct Smooth {
    gfx::Reader& reader; gfx::Vulkan& vk; std::vector<Job> held; gfx::Pace pace; rec::Rect areas[2]{}; bool shown = false, broken = false; float wanted = frame_rate(); double last = 0; unsigned long pictures = 0, steps = 0, held_up = 0; std::FILE* log = [] { const char* e = std::getenv("ATLANTIS_PACE_LOG"); return e ? std::fopen(e, "w") : nullptr; }();
    const float fixed = [] { const char* e = std::getenv("ATLANTIS_BLEND"); return e ? float(std::atof(e)) : -1.0f; }();
    gfx::StepCheck check{std::getenv("ATLANTIS_STEP_CHECK")};
    bool on() const { return wanted != 0; }
    void draw(float blend, bool again) { reader.fresh(); reader.blend = blend; reader.again = again; for (const Job& j : held) reader.take(j.type, j.data.data(), j.data.size() * 4); reader.blend = 1; reader.again = false; }
    void flush() { draw(1, false); held.clear(); }
    std::vector<Job> early; bool spoilt = false;         // drawn before the picture it belongs to began; that picture can't be drawn twice
    void interrupt(bool collecting) {                   // something that isn't drawing: what came before it has to be drawn first
        if (!held.empty()) { broken |= collecting; flush(); }
        if (!early.empty()) { spoilt = true; held.swap(early); flush(); }
    }
    void present() { const rec::Rect& a = areas[areas[0].y / 256 != reader.drawn_at() / 256 && areas[1].y / 256 == reader.drawn_at() / 256]; vk.picture({a.x, a.y, a.w, a.h}, false, true); ++pictures; }      // the buffer shown two pictures ago is the one drawn now; not in the pause menu
    void display(const Job& j) { rec::Display_ d; std::memcpy(&d, j.data.data(), sizeof d); areas[0] = areas[1]; areas[1] = d.area; if (d.rgb24) areas[0] = areas[1] = {}; vk.quiet(shown); reader.take(j.type, j.data.data(), j.data.size() * 4); vk.quiet(false); shown = false; }
    bool ready() { std::lock_guard l(lock); return quit || steps_waiting > 0; }
    bool behind() { std::lock_guard l(lock); return steps_waiting > 1; }     // the game runs faster than it should
    HANDLE timer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    void rest(double until) {                           // an ordinary sleep can take 15 ms too long; this timer half a one, and the last bit is watched
        for (double left; (left = until - clock_ms()) > 0;) {
            LARGE_INTEGER t; t.QuadPart = -int64_t((left - 0.7) * 10000);
            if (left > 1 && timer && SetWaitableTimer(timer, &t, 0, nullptr, nullptr, false)) WaitForSingleObject(timer, 100); else std::this_thread::yield();
        }
    }
    void measure(bool smooth) {                         // tests: the end of this step and its start
        const int wide = int(640 * (512 + 2 * added) / 512 + 0.5f), high = as_high(480); std::vector<uint8_t> end, start; draw(1, false); present(); vk.grab(wide, high, end);
        if (smooth) { reader.moved = true; draw(0, true); present(); vk.grab(wide, high, start); check.between.clear();
            if (check.wants_between) for (float t : {0.25f, 0.5f, 0.75f}) { draw(t, true); present(); check.between.emplace_back(); vk.grab(wide, high, check.between.back()); }
            draw(1, true); present(); reader.moved = false; }
        held.clear(); shown = true; check.step(steps, smooth, smooth ? start : end, std::move(end), wide, high);
    }
    void step(const Job& j) {
        rec::Step_ s; std::memcpy(&s, j.data.data(), sizeof s); ++steps;
        if (check.on() && areas[0].w > 0 && areas[0].y != areas[1].y) { measure(s.smooth && !broken); return; }
        if (!s.smooth || broken || areas[0].w <= 0 || areas[0].y == areas[1].y) { pace.stop(); flush(); return; }
        if (fixed >= 0) { draw(1, false); reader.moved = true; draw(fixed, true); reader.moved = false; held.clear(); present(); shown = true; return; }
        pace.step(j.when, s.steps, s.rate); const bool waits = vsync() != gfx::NoWait && !variable(); const double refresh = 1000.0 / std::max(20.0f, screen_rate.load()); shown = true; bool whole = false;
        double each = wanted < 0 ? refresh : 1000.0 / wanted; if (waits) each = std::max(1.0, std::round(each / refresh)) * refresh;     // evenly spaced on the screen
        else if (variable()) each = std::max(each, 1000.0 / std::max(20.0f, screen_rate - 3));
        const double apart = waits && each < refresh * 1.5 ? each * 0.97 : each;      // a little faster than the screen, which then holds us back: never a rush after a wait
        for (double idle = 0;;) {
            if (behind()) break;
            if (whole || pace.nearly(each)) { if (ready()) break; if (whole) { if (!idle) { idle = clock_ms(); ++held_up; } if (clock_ms() - idle > 100) { pace.stop(); break; } std::unique_lock l(lock); more.wait_for(l, std::chrono::milliseconds(20), [] { return quit || steps_waiting > 0; }); continue; } }
            rest(last + apart); const double at = clock_ms(); last = waits || at - last > 2 * each ? at : last + apart;
            const float t = float(pace.next(at, waits ? each : 0)); whole = t >= 1; draw(t, !whole); present(); if (log) std::fprintf(log, "%.3f %.3f %lu %.4f\n", at, clock_ms(), steps, t);
        }
        if (whole) held.clear(); else flush();
    }
};
std::atomic<float> rate_now{0};
void count_pictures(unsigned long shown) {               // pictures shown a second, twice a second
    static double since = 0; static unsigned long before = 0; const double now = clock_ms(); if (now - since < 500) return;
    rate_now = float((shown - before) * 1000.0 / (now - since)); since = now; before = shown;
}
constexpr rec::Type Changed = rec::Type(0);             // a job without data: read the settings again

void work() {
    gfx::Settings s; s.window = panel; s.smoothing = smoothing(); s.stretched = stretched; s.sync = vsync(); s.variable = variable();
    if (const char* e = std::getenv("ATLANTIS_SCALE")) s.scale = std::atoi(e);
    if (const char* e = std::getenv("ATLANTIS_PICTURE")) std::sscanf(e, "%dx%d", &s.wide, &s.high);
    if (const char* e = std::getenv("ATLANTIS_SLOWER")) std::sscanf(e, "%lf,%u", &s.slower, &s.slower_for);
    s.validate = std::getenv("ATLANTIS_VALIDATE") != nullptr; std::string why; auto vk = gfx::Vulkan::create(s, why);
    try {
        if (!vk) throw std::runtime_error(why);
        std::snprintf(card_name, sizeof card_name, "%s", vk->card()); std::fprintf(stderr, "[vulkan] %s\n", card_name);
        gfx::Reader reader(*vk); reader.exact = steady(); reader.depth = setting("depth", "ATLANTIS_DEPTH") != "original"; reader.show_depth = setting("depth", "ATLANTIS_DEPTH") == "show"; vk->source(reader.pixels());
        filters(reader); reader.hud_scale = hud_size; reader.menu_scale = menu_size; reader.stretched = stretched; Smooth smooth{reader, *vk};
        for (bool collect = false;;) {
            Job j; { std::unique_lock l(lock); more.wait(l, [] { return quit || !jobs.empty(); }); if (jobs.empty()) break; j = std::move(jobs.front()); jobs.pop_front(); if (j.type == rec::Step) --steps_waiting; }
            count_pictures(vk->stats().shown);
            if (j.type == Changed) {
                reader.exact = steady(); reader.depth = setting("depth", "ATLANTIS_DEPTH") != "original"; reader.show_depth = setting("depth", "ATLANTIS_DEPTH") == "show"; filters(reader); reader.hud_scale = hud_size; reader.menu_scale = menu_size; reader.stretched = stretched; vk->stretch(stretched); smooth.wanted = frame_rate();
                if (smoothing() != s.smoothing) vk->smoothing(s.smoothing = smoothing());
                if (vsync() != s.sync || variable() != s.variable) vk->sync(s.sync = vsync(), s.variable = variable());
                continue;
            }
            // From one Display to the Step the lists of one picture come; whatever the game does after that belongs to the next. The pause menu draws its background
            // that early: kept for the picture it belongs to, which needs it each time it is drawn.
            if (j.type == rec::Step) { smooth.step(j); collect = false; continue; }
            const bool draws = j.type == rec::List || j.type == rec::Faces || j.type == rec::Was || j.type == rec::Side || j.type == rec::Kept;
            if (j.type == rec::Display) { smooth.flush(); smooth.display(j); collect = smooth.on(); smooth.broken = smooth.spoilt; smooth.spoilt = false; smooth.held.swap(smooth.early); if (!collect) smooth.flush(); }
            else if (collect && draws) { smooth.held.push_back(std::move(j)); continue; }
            else if (smooth.on() && draws) { smooth.early.push_back(std::move(j)); continue; }
            else { smooth.interrupt(collect); reader.take(j.type, j.data.data(), j.data.size() * 4); }
            if (j.type == rec::Display) { if (!tests.empty()) look(*vk); std::lock_guard l(lock); --waiting; room.notify_one(); }
        }
        const gfx::Stats& t = vk->stats(); std::fprintf(stderr, "[vulkan] %lu pictures, %lu shown, %lu triangles, %.3f ms waiting and %.2f ms of the graphics card a picture, %lu unknown packets, %lu problems; %lu polygons\n", t.pictures, t.shown, t.triangles,
                                                        t.pictures ? t.wait_ms / t.pictures : 0, t.gpu_ms, reader.unknown, t.problems, reader.native);
        if (smooth.pictures) std::fprintf(stderr, "[vulkan] smooth motion: %lu pictures for %lu steps, %lu times the game was late\n", smooth.pictures, smooth.steps, smooth.held_up);
    } catch (const std::exception& e) {
        std::fprintf(stderr, "[vulkan] stopped: %s\n", e.what());
        failed = true; std::lock_guard l(lock); jobs.clear(); waiting = steps_waiting = 0; room.notify_all();
    }
    vk.reset(); finished = true;
}



// Vulkan sometimes has to ask the window's own thread something, so that thread must keep answering while it waits for us.
template <class Done> void wait_answering(std::unique_lock<std::mutex>& l, Done done, int limit_ms) {
    for (int ms = 0; !done() && ms < limit_ms; ms += 2) { room.wait_for(l, std::chrono::milliseconds(2)); l.unlock(); MSG m; PeekMessageA(&m, nullptr, 0, 0, PM_NOREMOVE | PM_QS_SENDMESSAGE); l.lock(); }
}

// The window. Fullscreen is a window without a border, exactly as large as the screen: Windows can then show our pictures directly, which variable refresh needs.
bool full = false; SDL_Rect before{}; bool was_large = false; std::atomic<bool> wants_switch{false}; SDL_Rect given{};
void fullscreen(bool on) {
    if (on == full || !window) return;
    if (on) {
        SDL_Rect all; const SDL_DisplayID d = SDL_GetDisplayForWindow(window); if (!d || !SDL_GetDisplayBounds(d, &all)) return;
        was_large = SDL_GetWindowFlags(window) & SDL_WINDOW_MAXIMIZED; if (was_large) { SDL_RestoreWindow(window); SDL_SyncWindow(window); }
        SDL_GetWindowPosition(window, &before.x, &before.y); SDL_GetWindowSize(window, &before.w, &before.h);
        SDL_SetWindowBordered(window, false); SDL_SetWindowResizable(window, false); SDL_SetWindowPosition(window, all.x, all.y); SDL_SetWindowSize(window, all.w, all.h); SDL_HideCursor();
    } else {
        SDL_SetWindowBordered(window, true); SDL_SetWindowResizable(window, true); SDL_SetWindowSize(window, before.w, before.h); SDL_SetWindowPosition(window, before.x, before.y); SDL_ShowCursor();
        if (was_large) SDL_MaximizeWindow(window);
    }
    SDL_SyncWindow(window); full = on;
}
void open_window() {                                    // settings.ini: window (its size), screen
    int w = 0, h = 0; const std::string v = setting("window", "ATLANTIS_WINDOW"); SDL_Rect room{0, 0, 1280, 720}; SDL_GetDisplayUsableBounds(SDL_GetDisplayForWindow(window), &room);
    int top = 32, left = 8, bottom = 8, right = 8; SDL_GetWindowBordersSize(window, &top, &left, &bottom, &right); room.w -= left + right; room.h -= top + bottom;
    if (std::sscanf(v.c_str(), "%dx%d", &w, &h) != 2 || w < 320 || h < 240) { SDL_GetWindowSize(window, &w, &h); w = int(h * shape + 0.5f); }
    if (w > room.w) { h = int(int64_t(h) * room.w / w); w = room.w; } if (h > room.h) { w = int(int64_t(w) * room.h / h); h = room.h; }
    SDL_SetWindowSize(window, w, h); SDL_SetWindowPosition(window, room.x + left + (room.w - w) / 2, room.y + top + (room.h - h) / 2); SDL_SyncWindow(window); given = {0, 0, w, h};
    if (setting("screen", "ATLANTIS_SCREEN") == "fullscreen") fullscreen(true);
    SDL_SetEventFilter([](void*, SDL_Event* e) {
        if (e->type != SDL_EVENT_KEY_DOWN || !(e->key.key == SDLK_F11 || (e->key.key == SDLK_RETURN && e->key.mod & SDL_KMOD_ALT))) return controls::event(*e);
        if (!e->key.repeat) wants_switch = true;
        return false;
    }, nullptr);
}
void reshape() {                                        // the picture has another shape: so gets the window, at the same height
    if (automatic || full || !window || SDL_GetWindowFlags(window) & (SDL_WINDOW_MAXIMIZED | SDL_WINDOW_MINIMIZED)) return;
    int w, h, x, y; SDL_GetWindowSize(window, &w, &h); SDL_GetWindowPosition(window, &x, &y); SDL_Rect room; if (!SDL_GetDisplayUsableBounds(SDL_GetDisplayForWindow(window), &room)) return;
    const int to = std::min(int(h * shape + 0.5f), room.w - 16); h = std::min(h, int(to / shape + 0.5f)); x = std::max(room.x + 8, std::min(x + (w - to) / 2, room.x + room.w - 8 - to));
    SDL_SetWindowSize(window, to, h); SDL_SetWindowPosition(window, x, y); SDL_SyncWindow(window);
}
void mind_window() {                                    // each picture, on the window's own thread
    static int still = 0, round = 0; static SDL_Rect last{};
    if (round++ % 30 == 0) if (const SDL_DisplayMode* m = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(window)); m && m->refresh_rate > 0) screen_rate = m->refresh_rate;
    if (!tests.empty()) if (std::FILE* f = std::fopen((tests + "/switch").c_str(), "r")) { std::fclose(f); std::remove((tests + "/switch").c_str()); wants_switch = true; }
    if (wants_switch.exchange(false)) { fullscreen(!full); save_setting("screen", full ? "fullscreen" : "window"); }
    if (full || SDL_GetWindowFlags(window) & (SDL_WINDOW_MAXIMIZED | SDL_WINDOW_MINIMIZED)) return;
    int w, h; SDL_GetWindowSize(window, &w, &h); still = w == last.w && h == last.h ? still + 1 : 0; last = {0, 0, w, h};
    if (still == 30 && (w != given.w || h != given.h)) { given = last; save_setting("window", std::to_string(w) + "x" + std::to_string(h)); }
}

bool place_panel() {                                    // on the thread that owns the game's window
    int n = 0; SDL_Window** w = SDL_GetWindows(&n); window = n ? w[0] : nullptr; parent = n ? static_cast<HWND>(SDL_GetPointerProperty(SDL_GetWindowProperties(window), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr)) : nullptr; SDL_free(w);
    if (!parent || GetWindowThreadProcessId(parent, nullptr) != GetCurrentThreadId()) return false;
    WNDCLASSA c{}; c.lpfnWndProc = DefWindowProcA; c.hInstance = GetModuleHandle(nullptr); c.lpszClassName = "AtlantisPicture"; RegisterClassA(&c);
    SetWindowLongPtrA(parent, GWL_STYLE, GetWindowLongPtrA(parent, GWL_STYLE) | WS_CLIPCHILDREN); open_window(); RECT r; GetClientRect(parent, &r);
    panel = CreateWindowExA(WS_EX_NOPARENTNOTIFY, "AtlantisPicture", "", WS_CHILD | WS_DISABLED | WS_VISIBLE, 0, 0, r.right, r.bottom, parent, nullptr, c.hInstance, nullptr);
    if (!panel) return false;
    return true;
}

void read_settings() {
    hud_size = size_of("hud_scale", "ATLANTIS_HUD_SCALE"); menu_size = size_of("menu_scale", "ATLANTIS_MENU_SCALE"); stretched = setting("hud", "ATLANTIS_HUD") == "stretched";
    const std::string v = setting("aspect", "ATLANTIS_ASPECT");
    int w = 0, h = 0; automatic = v == "auto"; if (!automatic) shape = 4.0f / 3; if (std::sscanf(v.c_str(), "%d:%d", &w, &h) == 2 && w > 0 && h > 0) shape = std::clamp(v == "21:9" ? 64.0f / 27 : float(w) / h, Tallest, Widest);   // "21:9" screens are 64:27
}
void follow_window() {
    RECT r, now; GetClientRect(parent, &r); GetClientRect(panel, &now);
    if (automatic && r.right > 0 && r.bottom > 0) shape = std::clamp(float(r.right) / r.bottom, Tallest, Widest);
    added = std::max(256 * (shape * 3 / 4 - 1), 0.0f); added_above = std::max(Lines / 2 * (4 / (shape * 3) - 1), 0.0f);
    if (r.right != now.right || r.bottom != now.bottom) SetWindowPos(panel, HWND_TOP, 0, 0, r.right, r.bottom, SWP_NOACTIVATE);
}

void stop() {
    std::unique_lock l(lock); quit = true; more.notify_one(); wait_answering(l, [] { return finished.load(); }, 2000); l.unlock();
    worker.detach();                                    // joining here can wait for ever: Windows is already closing the program
}
}

void live(rec::Type t, const void* data, size_t bytes) {
    static bool tried = false;
    if (!tried) { tried = true; if (const char* d = std::getenv("ATLANTIS_LOOK")) tests = d; read_settings(); if (!place_panel()) { std::fprintf(stderr, "[vulkan] no game window to draw in\n"); failed = true; return; } worker = std::thread(work); std::atexit(stop); }
    if (panel && t == rec::Display) { mind_window(); follow_window(); }
    if (failed) return;
    static const bool checked = std::getenv("ATLANTIS_STEP_CHECK") != nullptr; if (t == rec::Step && frame_rate() == 0 && !checked) return;
    Job j{t, std::vector<uint32_t>((bytes + 3) / 4), clock_ms()}; std::memcpy(j.data.data(), data, bytes);
    std::unique_lock l(lock); if (t == rec::Display) { wait_answering(l, [] { return waiting < 3 || failed; }, 5000); ++waiting; }
    steps_waiting += t == rec::Step; jobs.push_back(std::move(j)); more.notify_one();
}
bool live_failed() { return failed; }
void describe_picture(char* to, size_t bytes) { std::snprintf(to, bytes, "%s", card_name); }      // for a crash report
float shown_rate() { return rate_now; }
bool is_fullscreen() { return full != wants_switch; }
void change(const std::string& name, const std::string& value) {
    if (name == "screen") { if ((value == "fullscreen") != is_fullscreen()) wants_switch = !wants_switch; return; }      // done, and kept, with the next picture
    save_setting(name, value); ++settings_version; read_settings(); if (name == "aspect") reshape();
    std::lock_guard l(lock); jobs.push_back({Changed, {}}); more.notify_one();
}
bool layered() { return !live_failed() && panel && (added > 0 || added_above > 0 || hud_size != 1 || menu_size != 1); }
float view_side() { return failed || !panel ? 0 : added.load(); }
float view_above() { return failed || !panel ? 0 : added_above.load(); }
}
