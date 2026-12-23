#include "controls.h"
#include "feedback.h"
#include "menu.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <atomic>
#include <bitset>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <tuple>
#include <vector>

namespace atl::controls {
namespace {
constexpr u32 ModeNow = at(0x80095c16, 0x80095f86), GameFlags = at(0x800999a8, 0x80099d28), Health = at(0x80096762, 0x80096ae2), DiggerDriven = at(0x800a1380, 0x800a17d0), DrillSteps = at(0x800a1454, 0x800a18a4); constexpr int Playing = 2, InBackpack = 5;

// ---- Inputs: SDL's controller buttons (0 to 31), the triggers, the directions of both sticks, then the keys by scancode
enum : int { TriggerLeft = 40, TriggerRight = 41, StickLeft, StickRight, StickUp, StickDown, RightLeft, RightRight, RightUp, RightDown, FirstKey = 64, Inputs = FirstKey + 512 };
using Set = std::bitset<Inputs>;
constexpr int A = SDL_GAMEPAD_BUTTON_SOUTH, B = SDL_GAMEPAD_BUTTON_EAST, X = SDL_GAMEPAD_BUTTON_WEST, Y = SDL_GAMEPAD_BUTTON_NORTH, LB = SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, RB = SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER,
              Select = SDL_GAMEPAD_BUTTON_BACK, Start = SDL_GAMEPAD_BUTTON_START,
              PadUp = SDL_GAMEPAD_BUTTON_DPAD_UP, PadDown = SDL_GAMEPAD_BUTTON_DPAD_DOWN, PadLeft = SDL_GAMEPAD_BUTTON_DPAD_LEFT, PadRight = SDL_GAMEPAD_BUTTON_DPAD_RIGHT;
constexpr int key(SDL_Scancode s) { return FirstKey + int(s); }

struct Binding { const char* name; u32 does; std::vector<int> standard; };
const Binding table[Actions] = {
    {"bind_forward", 0, {StickUp, PadUp, key(SDL_SCANCODE_W)}}, {"bind_backward", 0, {StickDown, PadDown, key(SDL_SCANCODE_S)}}, {"bind_left", 0, {StickLeft, PadLeft, key(SDL_SCANCODE_A)}}, {"bind_right", 0, {StickRight, PadRight, key(SDL_SCANCODE_D)}},
    {"bind_jump", 0x11, {A, key(SDL_SCANCODE_SPACE)}}, {"bind_punch", 0x2, {X, key(SDL_SCANCODE_LCTRL)}}, {"bind_weapon", 0x8, {B, key(SDL_SCANCODE_F)}}, {"bind_search", 0x200, {Y, key(SDL_SCANCODE_E)}},
    {"bind_look", 0x20, {LB, key(SDL_SCANCODE_Q)}}, {"bind_item", 0x4, {RB, key(SDL_SCANCODE_R)}}, {"bind_backpack", 0x100, {Select, key(SDL_SCANCODE_TAB)}},
    {"bind_camera_left", 0x40, {RightLeft, TriggerLeft, key(SDL_SCANCODE_LEFT)}}, {"bind_camera_right", 0x80, {RightRight, TriggerRight, key(SDL_SCANCODE_RIGHT)}}, {"bind_camera_up", 0, {RightUp, key(SDL_SCANCODE_UP)}}, {"bind_camera_down", 0, {RightDown, key(SDL_SCANCODE_DOWN)}},
    {"bind_go", 0, {TriggerRight, A, key(SDL_SCANCODE_W)}}, {"bind_brake", 0, {TriggerLeft, X, key(SDL_SCANCODE_S)}}, {"bind_steer_left", 0, {StickLeft, PadLeft, key(SDL_SCANCODE_A)}}, {"bind_steer_right", 0, {StickRight, PadRight, key(SDL_SCANCODE_D)}},
    {"bind_fire", 0, {TriggerRight, A, key(SDL_SCANCODE_SPACE)}}, {"bind_fly_up", 0, {StickUp, PadUp, key(SDL_SCANCODE_W)}}, {"bind_fly_down", 0, {StickDown, PadDown, key(SDL_SCANCODE_S)}},
    {"bind_fly_left", 0, {StickLeft, PadLeft, key(SDL_SCANCODE_A)}}, {"bind_fly_right", 0, {StickRight, PadRight, key(SDL_SCANCODE_D)}},
    {"bind_menu_accept", 0, {A, key(SDL_SCANCODE_SPACE)}}, {"bind_menu_back", 0, {B, Y, key(SDL_SCANCODE_BACKSPACE)}}, {"bind_menu_up", 0, {StickUp, PadUp, key(SDL_SCANCODE_W)}}, {"bind_menu_down", 0, {StickDown, PadDown, key(SDL_SCANCODE_S)}},
    {"bind_menu_left", 0, {StickLeft, PadLeft, key(SDL_SCANCODE_A)}}, {"bind_menu_right", 0, {StickRight, PadRight, key(SDL_SCANCODE_D)}}, {"bind_menu_overwrite", 0, {X, key(SDL_SCANCODE_O)}},
    {"bind_menu_turn_left", 0, {LB, key(SDL_SCANCODE_Q)}}, {"bind_menu_turn_right", 0, {RB, key(SDL_SCANCODE_E)}}};
std::vector<int> bound[Actions]; int walk_starts = 73; double speed = 1; bool invert_x = false, invert_y = false;

void read_bindings() {
    static int seen = -1; if (seen == settings_version) return; seen = settings_version;
    for (int a = 0; a < Actions; ++a) {
        const std::string v = setting(table[a].name, ""); if (v.empty()) { bound[a] = table[a].standard; continue; }
        bound[a].clear(); for (size_t i = 0; i < v.size();) { const int n = std::atoi(v.c_str() + i + 1); if (v[i] == 'b' && n >= 0 && n < FirstKey) bound[a].push_back(n); if (v[i] == 'k' && n > 0 && n < 512) bound[a].push_back(FirstKey + n); i = v.find(',', i); if (i == v.npos) break; ++i; }
    }
    const std::string d = setting("dead_zone", "ATLANTIS_DEAD_ZONE"), s = setting("camera_speed", "ATLANTIS_CAMERA_SPEED"); const int percent = std::atoi(d.c_str());
    walk_starts = percent > 0 ? std::clamp(percent * 128 / 100, 6, 100) : 73; speed = s.empty() ? 1 : std::clamp(std::atoi(s.c_str()) / 100.0, 0.25, 2.0);
    invert_x = setting("invert_x", "ATLANTIS_INVERT_X") == "on"; invert_y = setting("invert_y", "ATLANTIS_INVERT_Y") == "on";
}
void write_binding(int a, const std::vector<int>& to) {
    std::string v; for (int i : to) v += (v.empty() ? "" : ",") + (i < FirstKey ? "b" + std::to_string(i) : "k" + std::to_string(i - FirstKey)); change(table[a].name, v.empty() ? "none" : v);
}
int group(int a) { return a < Go ? 0 : a < Fire ? 1 : a < Accept ? 2 : 3; }       // two actions of one group can not share an input

// ---- What is held
std::vector<SDL_Gamepad*> pads; SDL_Gamepad* used = nullptr; std::atomic<bool> devices_changed{true}, unplugged{false}; std::atomic<int> last_style{Keys};
std::mutex tapped_lock; Set tapped, down, muted;        // tapped: pressed since the last step, perhaps already let go. muted: held since before the menu opened or closed
int pulled_in[2];                                       // the triggers, 0 to 256
int pushed[8];                                          // how far the sticks are pushed in each of their directions, StickLeft and on: 0 to 128
const bool testing = [] { const char* e = std::getenv("ATLANTIS_CONTROLS"); return e && !std::strncmp(e, "virtual", 7); }();

void test_pad() {                                       // a controller of SDL's own making, held as the tests say
    static SDL_Joystick* made = [] {
        SDL_VirtualJoystickDesc d; SDL_INIT_INTERFACE(&d); d.type = SDL_JOYSTICK_TYPE_GAMEPAD; d.naxes = SDL_GAMEPAD_AXIS_COUNT; d.nbuttons = SDL_GAMEPAD_BUTTON_COUNT; d.name = "Test pad"; const char* const as = std::getenv("ATLANTIS_CONTROLS"); for (const auto& [name, vendor, product] : {std::tuple{"ps5", 0x054c, 0x0ce6}, {"ps4", 0x054c, 0x09cc}, {"steam", 0x28de, 0x1302}, {"steam1", 0x28de, 0x1102}}) if (!std::strcmp(as + 7 + (as[7] == '-'), name)) { d.vendor_id = Uint16(vendor); d.product_id = Uint16(product); }
        d.SetLED = [](void*, Uint8 r, Uint8 g, Uint8 b) { std::fprintf(stderr, "light: %02x%02x%02x at %d ms\n", r, g, b, int(SDL_GetTicks())); return true; };
        d.SendEffect = [](void*, const void* p, int n) { std::fprintf(stderr, "effect at %d ms:", int(SDL_GetTicks())); for (int i = 0; i < std::min(n, 32); ++i) std::fprintf(stderr, " %02x", static_cast<const Uint8*>(p)[i]); std::fprintf(stderr, " (%d)\n", n); return true; };
        d.Rumble = [](void*, Uint16 large, Uint16 small) { std::fprintf(stderr, "vibration: large %d small %d at %d ms\n", large / 257, small / 257, int(SDL_GetTicks())); return true; }; return SDL_OpenJoystick(SDL_AttachVirtualJoystick(&d));
    }();
    if (!made) return;
    if (const char* d = std::getenv("ATLANTIS_DATA")) if (std::FILE* f = std::fopen((std::string(d) + "/pull").c_str(), "r")) { std::fclose(f); const SDL_JoystickID id = SDL_GetJoystickID(made); SDL_CloseJoystick(made); SDL_DetachVirtualJoystick(id); made = nullptr; return; }
    const shell::Pad held = shell::test_pad(); const u16 bits = held.buttons; const u8* s = held.stick;
    static constexpr int which[16] = {Select, SDL_GAMEPAD_BUTTON_LEFT_STICK, SDL_GAMEPAD_BUTTON_RIGHT_STICK, Start, SDL_GAMEPAD_BUTTON_DPAD_UP, SDL_GAMEPAD_BUTTON_DPAD_RIGHT, SDL_GAMEPAD_BUTTON_DPAD_DOWN, SDL_GAMEPAD_BUTTON_DPAD_LEFT, -1, -1, LB, RB, Y, B, A, X};
    for (int i = 0; i < 16; ++i) if (which[i] >= 0) SDL_SetJoystickVirtualButton(made, which[i], !(bits >> i & 1));
    for (int i = 0; i < 4; ++i) SDL_SetJoystickVirtualAxis(made, i, s16(s[i] * 257 - 32768));
    SDL_SetJoystickVirtualAxis(made, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, s16((!(bits & 0x100) ? 255 : 0) * 257 - 32768)); SDL_SetJoystickVirtualAxis(made, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, s16((!(bits & 0x200) ? 255 : 0) * 257 - 32768));
    if (const char* d = std::getenv("ATLANTIS_DATA")) if (std::FILE* f = std::fopen((std::string(d) + "/squeeze").c_str(), "r")) { int l = 0, r = 0, more = 0; if (std::fscanf(f, "%d %d %d", &l, &r, &more) >= 2) { for (int i = SDL_GAMEPAD_BUTTON_MISC1; i < SDL_GAMEPAD_BUTTON_COUNT; ++i) SDL_SetJoystickVirtualButton(made, i, more >> i & 1); SDL_SetJoystickVirtualAxis(made, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, s16(l * 257 - 32768)); SDL_SetJoystickVirtualAxis(made, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, s16(r * 257 - 32768)); } std::fclose(f); }
    SDL_UpdateGamepads();
}
Style style_of(SDL_Gamepad* g);
// Valve's controllers type keys and move the mouse until a program tells them not to. SDL does that for the one of 2015 and the Deck. On the one of 2026 it stops the mouse but
// not the keys of its buttons: that is the first report here, the same SDL sends to the older one (names from SDL's controller_constants.h). The second gives the keys back.
bool newest_steam(SDL_Gamepad* g) { const int p = SDL_GetGamepadProduct(g); return SDL_GetGamepadVendor(g) == 0x28de && p >= 0x1302 && p <= 0x1305; }
void steam_keys(SDL_Gamepad* g, bool on) {
    static const bool leave = std::getenv("ATLANTIS_STEAM_KEYS") != nullptr; if (leave || !newest_steam(g)) return;
    Uint8 report[64] = {1, Uint8(on ? 0x85 : 0x81)}; const bool ok = SDL_SendGamepadEffect(g, report, sizeof report); std::fprintf(stderr, "[controls] Steam Controller: its own keys %s%s\n", on ? "on again" : "off", ok ? "" : " (refused)");
}
bool touch_only(SDL_Gamepad* g, int button) {           // Valve's grips and sticks also feel a hand that only rests there: no press
    return button >= SDL_GAMEPAD_BUTTON_MISC3 && button <= SDL_GAMEPAD_BUTTON_MISC6 && (newest_steam(g) || (SDL_GetGamepadVendor(g) == 0x28de && SDL_GetGamepadProduct(g) == 0x1205));
}
void leave_pads() { for (SDL_Gamepad* g : pads) if (SDL_GamepadConnected(g)) { give_back(g); steam_keys(g, true); SDL_CloseGamepad(g); } pads.clear(); used = nullptr; }      // the game ends
void find_pads() {
    static const int at_end = std::atexit(leave_pads); (void)at_end; static int wait = 0; if (!devices_changed.exchange(false) && ++wait < 60) return; wait = 0;
    for (size_t i = pads.size(); i--;) if (!SDL_GamepadConnected(pads[i])) { if (pads[i] == used) { used = nullptr; if (last_style != Keys) unplugged = true; } give_back(pads[i]); SDL_CloseGamepad(pads[i]); pads.erase(pads.begin() + long(i)); }
    int n = 0; SDL_JoystickID* ids = SDL_GetGamepads(&n);
    for (int i = 0; i < n; ++i) { const auto same = [&](SDL_Gamepad* g) { return SDL_GetGamepadID(g) == ids[i]; }; if (std::none_of(pads.begin(), pads.end(), same)) if (SDL_Gamepad* g = SDL_OpenGamepad(ids[i])) { if (pads.empty() && !used) last_style = style_of(g); steam_keys(g, false); pads.push_back(g); } }
    SDL_free(ids);
}
Style style_of(SDL_Gamepad* g) {
    switch (SDL_GetGamepadType(g)) {
    case SDL_GAMEPAD_TYPE_PS3: case SDL_GAMEPAD_TYPE_PS4: case SDL_GAMEPAD_TYPE_PS5: return PlayStation;
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO: case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR: case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT: case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT: return Nintendo;
    default: return newest_steam(g) || (SDL_GetGamepadVendor(g) == 0x28de && SDL_GetGamepadProduct(g) == 0x1205) ? Steam : SDL_GetGamepadVendor(g) == 0x28de ? SteamFirst : Xbox;
    }
}
void gather() {
    find_pads(); const Set before = down; { std::lock_guard l(tapped_lock); down = tapped; tapped.reset(); } int x_ = 0, y_ = 0, right_x_ = 0, right_y_ = 0, farthest = 0, farthest_right = 0; pulled_in[0] = pulled_in[1] = 0;
    for (SDL_Gamepad* g : pads) {
        bool busy = false; const auto axis = [g](SDL_GamepadAxis a) { return int(SDL_GetGamepadAxis(g, a)); };
        for (int i = 0; i < SDL_GAMEPAD_BUTTON_COUNT && i < 32; ++i) if (SDL_GetGamepadButton(g, SDL_GamepadButton(i)) && !touch_only(g, i)) down[size_t(i)] = busy = true;
        for (int i = 0; i < 2; ++i) { const size_t t = size_t(TriggerLeft + i); const int far = axis(i ? SDL_GAMEPAD_AXIS_RIGHT_TRIGGER : SDL_GAMEPAD_AXIS_LEFT_TRIGGER); if (far > (before[t] ? 6000 : 9000)) { down[t] = busy = true; pulled_in[i] = std::max(pulled_in[i], std::clamp((far - 5000) * 256 / 24000, 1, 256)); } }
        const int x = axis(SDL_GAMEPAD_AXIS_LEFTX) >> 8, y = axis(SDL_GAMEPAD_AXIS_LEFTY) >> 8, rx = axis(SDL_GAMEPAD_AXIS_RIGHTX) >> 8, ry = axis(SDL_GAMEPAD_AXIS_RIGHTY) >> 8, far = x * x + y * y, far_right = rx * rx + ry * ry;
        if (far > farthest) { farthest = far; x_ = x; y_ = y; } if (far_right > farthest_right) { farthest_right = far_right; right_x_ = rx; right_y_ = ry; }
        if (busy || std::max(far, far_right) > 40 * 40) { used = g; last_style = style_of(g); }
    }
    int n = 0; const bool* keys = SDL_GetKeyboardState(&n); bool typed = false; for (int i = 1; i < std::min(n, 512); ++i) if (keys[i]) down[size_t(FirstKey + i)] = true;
    if (testing) { const char* d = std::getenv("ATLANTIS_DATA"); if (std::FILE* f = std::fopen((std::string(d ? d : ".") + "/keys").c_str(), "r")) { int k; while (std::fscanf(f, "%d", &k) == 1) if (k > 0 && k < 512) down[size_t(FirstKey + k)] = true; std::fclose(f); } }
    for (int i = FirstKey; i < Inputs; ++i) if (down[size_t(i)] && !before[size_t(i)]) typed = true;
    if (typed) last_style = Keys;
    const int all[8] = {-x_, x_, -y_, y_, -right_x_, right_x_, -right_y_, right_y_}; for (int i = 0; i < 8; ++i) { pushed[i] = std::max(0, all[i]); down[size_t(StickLeft + i)] = pushed[i] > (before[size_t(StickLeft + i)] ? 64 : 88); }
}
bool on(int input) { return down[size_t(input)] && !muted[size_t(input)]; }
bool does(int a) { return std::any_of(bound[a].begin(), bound[a].end(), on); }
bool is_stick(int i) { return i >= StickLeft && i <= RightDown; }
bool holds(int a) { return std::any_of(bound[a].begin(), bound[a].end(), [](int i) { return !is_stick(i) && down[size_t(i)]; }); }      // directions go on when a menu opens or closes
int along(int less, int more, bool& full) {             // -128 to 128 between two actions; a button or key is all the way
    const bool a = holds(less), b = holds(more); if (a != b) { full = true; return a ? -128 : 128; }
    int v = 0; for (int i : bound[more]) if (is_stick(i)) v = std::max(v, pushed[i - StickLeft]); int w = 0; for (int i : bound[less]) if (is_stick(i)) w = std::max(w, pushed[i - StickLeft]); return v - w;
}

// ---- A new binding
int waiting_for = -1; bool let_go = false;
void listen_step() {                                    // first everything must be let go, then the next one counts
    if (!let_go) { let_go = down.none(); return; }
    for (int i = 0; i < Inputs; ++i) if (down[size_t(i)]) {
        const int a = waiting_for; if (i == SDL_GAMEPAD_BUTTON_GUIDE) continue;
        waiting_for = -1; muted = down; if (i == Start || i == key(SDL_SCANCODE_ESCAPE)) return;
        const bool typed = i >= FirstKey; const auto same_kind = [typed](int b) { return (b >= FirstKey) == typed; }; auto mine = bound[a]; const auto had = std::find_if(mine.begin(), mine.end(), same_kind); const int old = had == mine.end() ? -1 : *had;
        for (int b = 0; b < Actions; ++b) if (b != a && group(a) == group(b) && std::count(bound[b].begin(), bound[b].end(), i)) {      // who had it gets the old one in return, if nothing else is left
            auto left = bound[b]; std::erase(left, i); if (old >= 0 && old != i && std::none_of(left.begin(), left.end(), same_kind)) left.insert(typed ? left.end() : left.begin(), old); write_binding(b, left);
        }
        std::erase_if(mine, same_kind); mine.insert(typed ? mine.end() : mine.begin(), i); write_binding(a, mine); return;
    }
}
const char* pad_name(int i, Style s) {
    static constexpr const char *face[3][4] = {{"A", "B", "X", "Y"}, {"Cross", "Circle", "Square", "Triangle"}, {"B", "A", "Y", "X"}}, *more[5][10] = {
        {"LB", "RB", "LT", "RT", "Back", "Start", "LS", "RS", "", ""}, {"L1", "R1", "L2", "R2", "Create", "Options", "L3", "R3", "", ""}, {"L", "R", "ZL", "ZR", "Minus", "Plus", "LS", "RS", "", ""}, {"L1", "R1", "L2", "R2", "View", "Menu", "L3", "R3", "", ""}, {"LB", "RB", "LT", "RT", "Back", "Start", "Stick Click", "Pad Click", "", ""}};
    const int k = s == PlayStation ? 1 : s == Nintendo ? 2 : 0, m = s == Steam ? 3 : s == SteamFirst ? 4 : k;
    if (s == Steam) switch (i) { case SDL_GAMEPAD_BUTTON_LEFT_PADDLE1: return "L4"; case SDL_GAMEPAD_BUTTON_RIGHT_PADDLE1: return "R4"; case SDL_GAMEPAD_BUTTON_LEFT_PADDLE2: return "L5"; case SDL_GAMEPAD_BUTTON_RIGHT_PADDLE2: return "R5";
                                 case SDL_GAMEPAD_BUTTON_TOUCHPAD: return "Left Pad"; case SDL_GAMEPAD_BUTTON_MISC2: return "Right Pad"; case SDL_GAMEPAD_BUTTON_MISC1: return "Quick Access"; default: break; }
    if (s == SteamFirst) switch (i) { case SDL_GAMEPAD_BUTTON_LEFT_PADDLE1: return "Left Grip"; case SDL_GAMEPAD_BUTTON_RIGHT_PADDLE1: return "Right Grip"; case RightLeft: return "R Pad Left"; case RightRight: return "R Pad Right"; case RightUp: return "R Pad Up"; case RightDown: return "R Pad Down"; default: break; }
    switch (i) {
    case A: return face[k][0]; case B: return face[k][1]; case X: return face[k][2]; case Y: return face[k][3]; case LB: return more[m][0]; case RB: return more[m][1]; case TriggerLeft: return more[m][2]; case TriggerRight: return more[m][3];
    case Select: return more[m][4]; case Start: return more[m][5]; case SDL_GAMEPAD_BUTTON_LEFT_STICK: return more[m][6]; case SDL_GAMEPAD_BUTTON_RIGHT_STICK: return more[m][7];
    case StickLeft: return "Stick Left"; case StickRight: return "Stick Right"; case StickUp: return "Stick Up"; case StickDown: return "Stick Down"; case RightLeft: return "R Stick Left"; case RightRight: return "R Stick Right"; case RightUp: return "R Stick Up"; case RightDown: return "R Stick Down";
    case PadUp: return "D-Pad Up"; case PadDown: return "D-Pad Down"; case PadLeft: return "D-Pad Left"; case PadRight: return "D-Pad Right";
    case SDL_GAMEPAD_BUTTON_LEFT_PADDLE1: return "Paddle L1"; case SDL_GAMEPAD_BUTTON_LEFT_PADDLE2: return "Paddle L2"; case SDL_GAMEPAD_BUTTON_RIGHT_PADDLE1: return "Paddle R1"; case SDL_GAMEPAD_BUTTON_RIGHT_PADDLE2: return "Paddle R2";
    case SDL_GAMEPAD_BUTTON_TOUCHPAD: return "Touchpad"; case SDL_GAMEPAD_BUTTON_MISC1: return "Extra"; default: return "Other";
    }
}
const std::vector<int> layouts[4][7] = {                // jump, punch, weapon, search, look, item, backpack
    {{A}, {X}, {B}, {Y}, {LB}, {RB}, {Select}}, {{A}, {X}, {B}, {Y}, {RB}, {LB}, {Select}}, {{B}, {A}, {Y}, {X}, {RB}, {LB}, {Select}}, {{X}, {B}, {A}, {RB}, {Y}, {LB}, {Select}}};
enum Vehicle { None, Truck, Digger, Flies };
Pull feels(int trigger, Vehicle in) {                    // by what the player bound to it
    const auto has = [trigger](int a) { return std::count(bound[a].begin(), bound[a].end(), trigger) != 0; }; static int drilled = 0, drills = 0;
    if (in == Digger) { const int now = r16(DrillSteps); if (now != drilled) drills = 6; else if (drills) --drills; drilled = now; } else drills = 0;
    if (in == Truck || in == Digger) return has(Go) ? drills ? Grinds : Pedal : has(Brake) ? BrakePedal : Slack;
    if (in == Flies) return has(Fire) ? Gun : Slack; return has(Weapon) ? Gun : has(Look) ? Aim : Slack;
}
Vehicle vehicle() { return block_loaded(Block(16)) || block_loaded(Block(20)) ? Flies : block_loaded(Block(17)) ? Truck : block_loaded(Block(21)) && r32(DiggerDriven) ? Digger : None; }
}

bool escape_starts = false;
bool direct() {
    static const bool d = [] {
        const char* e = std::getenv("ATLANTIS_CONTROLS"); return !(e && !std::strcmp(e, "console")) && !std::getenv("ATLANTIS_PLAY") && !std::getenv("ATLANTIS_WALK");
    }(); return d;
}
static Raw read_all() {
    if (testing) test_pad();
    read_bindings(); gather(); if (waiting_for >= 0) { listen_step(); return {}; }
    const int mode = r8(ModeNow); static int mode_before = -1; if (mode != mode_before) { mode_before = mode; muted = down; } muted &= down;
    const bool playing = mode == Playing, scene = playing && r32(GameFlags) & 1; const Vehicle in = playing ? vehicle() : None; const auto fixed = [](SDL_Scancode s) { return down[size_t(key(s))]; };
    static constexpr int way[4][4] = {{Left, Right, Backward, Forward}, {SteerLeft, SteerRight, -1, -1}, {FlyLeft, FlyRight, FlyDown, FlyUp}, {MenuLeft, MenuRight, MenuDown, MenuUp}};
    const int* w = way[!playing ? 3 : in == Flies ? 2 : in != None ? 1 : 0]; bool full = false; Raw r{}; r.x = along(w[0], w[1], full); r.y = w[2] < 0 ? 0 : along(w[2], w[3], full);
    if (playing && !full && walk_starts != 73) if (const double far = std::hypot(r.x, r.y); far > 0 && far < 112) {      // the game counts from 48, walks from 73 and is at its most from 112: the chosen dead zone moves the 73
        const double to = far <= walk_starts ? far * 73 / walk_starts : 73 + (far - walk_starts) * 39 / (112 - walk_starts); r.x = int(std::lround(r.x * to / far)); r.y = int(std::lround(r.y * to / far));
    }
    bool ignored = false; r.right_y = along(CameraDown, CameraUp, ignored); if (invert_y && playing) r.right_y = -r.right_y;
    for (int i : bound[CameraRight]) if (is_stick(i)) r.right_x = std::max(r.right_x, pushed[i - StickLeft]); for (int i : bound[CameraLeft]) if (is_stick(i) && pushed[i - StickLeft] > r.right_x) r.right_x = -pushed[i - StickLeft];      // its buttons go another way: a tap gets behind Milo
    if (invert_x && playing) r.right_x = -r.right_x;
    const auto press = [&](u32 bit, bool is) { if (is) r.buttons |= bit; }; const bool escape = on(key(SDL_SCANCODE_ESCAPE));
    // The menus' bits. The arrows, Enter, Escape and Start always work, whatever is bound. While playing, directions and accepting answer the game's questions.
    const auto wants = [&](int menu, int moves, SDL_Scancode arrow) { return holds(menu) || fixed(arrow) || (moves >= 0 && holds(moves)); };
    const bool up = wants(MenuUp, playing ? w[3] : -1, SDL_SCANCODE_UP), back = wants(MenuDown, playing ? w[2] : -1, SDL_SCANCODE_DOWN), left = wants(MenuLeft, playing ? w[0] : -1, SDL_SCANCODE_LEFT), right = wants(MenuRight, playing ? w[1] : -1, SDL_SCANCODE_RIGHT);
    press(0x10, up && !back); press(0x40, back && !up); press(0x80, left && !right); press(0x20, right && !left); press(0x4000, does(Accept) || on(key(SDL_SCANCODE_RETURN)));
    if (!playing) { if (left != right) r.x = left ? -128 : 128; if (up != back) r.y = up ? 128 : -128; }
    press(1, playing || mode == InBackpack ? does(Pack) : on(Select) || on(key(SDL_SCANCODE_TAB)));
    press(8, on(Start) || ((playing || escape_starts) && escape)); press(0x8000, does(Overwrite));
    press(0x1000, playing ? does(Search) || (scene && (does(Back) || escape)) : does(Back) || escape);
    press(0x400, does(TurnLeft)); press(0x800, does(TurnRight)); press(0x100, on(TriggerLeft)); press(0x200, on(TriggerRight));
    return r;
}
Raw read() {
    const Raw r = read_all(); const bool playing = r8(ModeNow) == Playing && !(r32(GameFlags) & 1) && s16(r16(Health)) > 0 && waiting_for < 0 && (testing || SDL_GetKeyboardFocus()); const Vehicle in = playing ? vehicle() : None;
    const Pull left = playing ? feels(TriggerLeft, in) : Slack, right = playing ? feels(TriggerRight, in) : Slack; feel({used, last_style == Keys, left, right}); return r;
}
int push(Action a) {
    if (!direct()) return 256; int most = 0; for (int i : bound[a]) if (on(i)) most = std::max(most, i == TriggerLeft || i == TriggerRight ? pulled_in[i - TriggerLeft] : 256); return most ? most : 256;
}
u32 actions(u32 menu) {
    if (r8(ModeNow) != Playing || waiting_for >= 0) return menu;
    const Vehicle in = vehicle(); u32 all = 0; const int from = in == Flies ? int(Fire) : int(Go), to = in == Flies ? int(Accept) : int(Fire);
    const auto taken = [&](int i) { if (in == None) return false; for (int a = from; a < to; ++a) if (std::count(bound[a].begin(), bound[a].end(), i)) return true; return false; };      // by what the vehicle does
    for (int a = 0; a < Go; ++a) for (int i : bound[a]) if (table[a].does && on(i) && !taken(i) && !(is_stick(i) && (a == CameraLeft || a == CameraRight))) all |= table[a].does;
    if (in != None) { menu &= ~0x7000u; if (does(in == Flies ? Fire : Go)) all |= 0x1000; if (in != Flies && does(Brake)) all |= in == Digger ? 0x4000 : 0x2000; }
    return menu | all;
}
bool take_unplugged() { return unplugged.exchange(false); }
void rumble(u32 small, u32 large) { shake(last_style == Keys ? nullptr : used, small, large); }
bool event(const SDL_Event& e) {
    if (!direct()) return true;
    const auto tap = [](int i) { std::lock_guard l(tapped_lock); tapped[size_t(i)] = true; };
    switch (e.type) {
    case SDL_EVENT_GAMEPAD_ADDED: case SDL_EVENT_GAMEPAD_REMOVED: devices_changed = true; return false;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN: if (e.gbutton.button < 32) if (SDL_Gamepad* g = SDL_GetGamepadFromID(e.gbutton.which); !g || !touch_only(g, e.gbutton.button)) tap(e.gbutton.button); return false;
    case SDL_EVENT_GAMEPAD_BUTTON_UP: case SDL_EVENT_GAMEPAD_AXIS_MOTION: return false;
    case SDL_EVENT_KEY_DOWN: case SDL_EVENT_KEY_UP: {
        const int s = int(e.key.scancode); if ((s >= SDL_SCANCODE_F1 && s <= SDL_SCANCODE_F12) || s <= 0 || s >= 512) return true;
        if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat && !(e.key.mod & SDL_KMOD_ALT)) tap(FirstKey + s); return false;
    }
    default: return true;
    }
}
double camera_speed() { return speed; }
Style style() { return Style(last_style.load()); }
std::string bound_to(Action a, bool keyboard) {
    read_bindings(); std::string all; Style s = style(); if (s == Keys) s = pads.empty() ? Xbox : style_of(pads[0]);
    for (int i : bound[a]) if ((i >= FirstKey) == keyboard) { const std::string n = keyboard ? SDL_GetScancodeName(SDL_Scancode(i - FirstKey)) : pad_name(i, s); if (all.empty()) all = n; else if (all.size() + n.size() < 9) all += " / " + n; }      // as many as fit
    return all.empty() ? "-" : all;
}
Mark mark(int which) {
    read_bindings(); static constexpr int play[6] = {Jump, Search, Weapon, Punch, Item, Look}, menu[6] = {Accept, Back, Overwrite, Overwrite, TurnLeft, TurnRight}, usual[6] = {A, Y, B, X, LB, RB};
    const Style s = style(); const auto& b = bound[(r8(ModeNow) == Playing ? play : menu)[which]]; int i = -1; for (int j : b) if ((j >= FirstKey) == (s == Keys) && i < 0) i = j;
    if (s == PlayStation && (i == usual[which] || (which == 1 && r8(ModeNow) != Playing && std::count(b.begin(), b.end(), Y)))) return {"", 1, false, true};
    if (i < 0) return {"", 1, false, false};
    if (s == Keys) {
        std::string n = SDL_GetScancodeName(SDL_Scancode(i - FirstKey)); static const std::pair<const char*, const char*> brief[] = {{"Space", "SPC"}, {"Return", "ENT"}, {"Backspace", "BSP"}, {"Left Ctrl", "CTL"}, {"Right Ctrl", "CTL"}, {"Left Shift", "SHF"}, {"Right Shift", "SHF"}, {"Left Alt", "ALT"}, {"Right Alt", "ALT"}, {"Left", "LFT"}, {"Right", "RGT"}, {"Down", "DWN"}};
        for (const auto& p : brief) if (n == p.first) n = p.second; n = n.substr(0, 3); for (char& c : n) c = char(std::toupper(u8(c))); return {n, 1, false, false};
    }
    if (s == PlayStation && i <= Y) { static const char* const shape[4] = {"X", "O", "S", "T"}; return {shape[i], i == A ? 12 : i == B ? 10 : i == X ? 1 : 8, true, false}; }
    std::string n = pad_name(i, s); if (i <= Y) return {n, s == Nintendo || s == Steam ? 1 : i == A ? 8 : i == B ? 10 : i == X ? 12 : 14, true, false};
    static const std::pair<const char*, const char*> brief[] = {{"View", "VW"}, {"Menu", "MN"}, {"Left Pad", "LP"}, {"Right Pad", "RP"}, {"Quick Access", "QA"}, {"Left Grip", "LG"}, {"Right Grip", "RG"}}; for (const auto& p : brief) if (n == p.first) n = p.second;
    if (n.size() > 3) n = is_stick(i) ? (i < RightLeft ? "LS" : "RS") : n.substr(0, 1) == "D" ? "PAD" : n.substr(0, 3); for (char& c : n) c = char(std::toupper(u8(c))); return {n, 1, false, false};
}
void listen(Action a) { waiting_for = a; let_go = false; }
int listening() { return waiting_for + 1; }
void preset(int which) {
    for (int a = Jump; a <= Pack; ++a) { auto to = layouts[which][a - Jump]; for (int i : bound[a]) if (i >= FirstKey) to.push_back(i); write_binding(a, to); }
}
int preset_now() {
    read_bindings(); for (int p = 0; p < 4; ++p) { bool same = true; for (int a = Jump; a <= Pack; ++a) { std::vector<int> b; for (int i : bound[a]) if (i < FirstKey) b.push_back(i); same &= b == layouts[p][a - Jump]; } if (same) return p; } return 4;
}
void standard_bindings() { for (int a = 0; a < Actions; ++a) write_binding(a, table[a].standard); }
}
