// Vibration, menu haptics, light bar and trigger effects. Nothing here changes the game: it only looks at it. docs/CONTROLS.md
#include "feedback.h"
#include "controls.h"
#include "menu.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <array>
#include <cmath>

namespace atl::controls {
namespace {
constexpr u32 ModeNow = at(0x80095c16, 0x80095f86), Health = at(0x80096762, 0x80096ae2), Poison = at(0x80095ecc, 0x80096238), LevelCode = at(0x8009d938, 0x8009dcb8);
enum Mode { Playing = 2, Paused = 4, InBackpack = 5 };
bool strong = false, vibrates = true, haptics = false, light = true, effects = true;
void read_settings() {
    static int seen = -1; if (seen == settings_version) return; seen = settings_version;
    const std::string v = setting("vibration", "ATLANTIS_VIBRATION"); strong = v == "4"; vibrates = v != "0";
    haptics = setting("menu_haptics", "ATLANTIS_MENU_HAPTICS") == "on"; light = setting("light_bar", "ATLANTIS_LIGHT_BAR") != "off"; effects = setting("trigger_effects", "ATLANTIS_TRIGGER_EFFECTS") != "off";
}

// ---- "Strong": made from what each event asked for, before the game scales it by its own setting. The game's countdown is not touched.
struct Pulse { int asked = 0, left = 0, steps = 0, age = 0; };
std::array<Pulse, 4> pulses;                            // at once: an explosion must not hide behind a bump, nor stretch when the camera shakes on
int lasts(int steps) { return std::min(4 + (steps * 6 + 2) / 5, 30); }      // a bump: 5 steps (0.17 s) in place of 2, motors need that long to get going
double force(int asked) { return std::pow(std::min(asked, 500) / 500.0, 0.6); }
double fades(const Pulse& p) { return p.age >= p.steps || p.left * 3 <= p.steps ? 0.6 : 1; }      // the end is softer; so is an event that goes on and on, like drilling
void strong_now(double& small, double& large) {
    for (Pulse& p : pulses) if (p.left > 0) {
        const double floor = std::min(p.asked, 5) / 5.0, f = force(p.asked), now = fades(p); large = std::max(large, (0.35 * floor + 0.65 * f) * now); small = std::max(small, (0.8 * floor + 0.2 * f) * now); --p.left; ++p.age;
    }
}

int tick_left = 0; double tick_small = 0, tick_large = 0;    // menu haptics

// ---- What was sent
SDL_Gamepad *shaken = nullptr, *lit = nullptr, *pulled = nullptr; Uint16 sent_large = 0, sent_small = 0; int odd = 0; Pull was_left = Slack, was_right = Slack; u32 colour = 0;
void motors(SDL_Gamepad* pad, Uint16 large, Uint16 small) { SDL_RumbleGamepad(pad, large, small, large | small ? 250 : 0); sent_large = large; sent_small = small; shaken = large | small ? pad : nullptr; }

// ---- Light bar
struct Colour { double r, g, b; };
Colour mix(Colour a, Colour b, double by) { return {a.r + (b.r - a.r) * by, a.g + (b.g - a.g) * by, a.b + (b.b - a.b) * by}; }
Colour mood() {                                         // of the level, by the number of its code
    if (block_loaded(FrontEnd)) return {0, 70, 255};
    switch (r32(LevelCode)) {
    case 16: case 29: return {0, 60, 200};              // Leviathan, Swim: deep water
    case 14: case 15: case 17: return {200, 90, 10};    // Vinny's wreckage, Audrey's engine, Truck: rock and lamps
    case 18: case 24: return {255, 60, 0};              // Fire, Ulysses
    case 19: return {120, 200, 255};                    // Ice
    case 20: case 28: return {0, 200, 255};             // Flight, Save Kida: crystal
    case 21: case 26: return {0, 170, 90};              // Cove, Outer City: green
    case 22: return {190, 120, 40};                     // Mansion: candles
    case 23: return {0, 190, 170};                      // Inner City
    case 27: return {130, 40, 220};                     // Treachery
    default: return {0, 70, 255};                       // the menus' Atlantean blue
    }
}
u32 light_now() {                                       // rrggbb. Healthy: the level's colour. Under half of what Milo starts with it goes to red, near death it beats; hits flash red, health flashes green
    static int step = 0, before = -1, hurt = 0, healed = 0; ++step;
    const int mode = r8(ModeNow); const bool level = mode == Playing || mode == Paused || mode == InBackpack; const int health = s16(r16(Health)); Colour c = mood();
    if (!level || block_loaded(FrontEnd)) { before = -1; hurt = healed = 0; }
    else {
        if (mode == Playing) { if (before >= 0 && health < before) hurt = std::min(6 + (before - health) * 2, 20); else if (before >= 0 && health > before) healed = 10; before = health; }
        constexpr Colour Red{255, 0, 0}; c = mix(c, Red, std::clamp((40 - health) / 25.0, 0.0, 1.0)); if (s8(r8(Poison)) > 0) c = {90, 160, 0};
        if (health <= 15) { const double beat = 0.55 + 0.45 * std::sin(step * 0.35); c = {c.r * beat, c.g * beat, c.b * beat}; }
        if (healed > 0) { c = mix(c, {40, 255, 60}, healed / 10.0); --healed; }
        if (hurt > 0) { c = mix(c, Red, std::min(hurt / 6.0, 1.0)); --hurt; }
        if (mode != Playing) c = {c.r * 0.35, c.g * 0.35, c.b * 0.35};
    }
    return u32(std::lround(c.r)) << 16 | u32(std::lround(c.g)) << 8 | u32(std::lround(c.b));
}
void set_light(SDL_Gamepad* pad, u32 rgb) { SDL_SetGamepadLED(pad, Uint8(rgb >> 16), Uint8(rgb >> 8), Uint8(rgb)); }
u32 own_light(SDL_Gamepad* pad) {                       // the colour can not be asked for. This is what SDL gave the controller when it was opened, by the player's number, as a PS4 does
    static constexpr u32 by_player[4] = {0x000040, 0x400000, 0x004000, 0x200020}; return by_player[std::max(SDL_GetGamepadPlayerIndex(pad), 0) & 3];
}
bool has_light(SDL_Gamepad* pad) { return SDL_GetBooleanProperty(SDL_GetGamepadProperties(pad), SDL_PROP_GAMEPAD_CAP_RGB_LED_BOOLEAN, false); }

// ---- DualSense triggers. The layout of the report is SDL's DS5EffectsState_t (zlib licence); the modes are described in Nielk1's TriggerEffectGenerator (MIT). A trigger has ten zones, each with a force of 1 to 8.
struct Report { Uint8 enable, enable2, before[8], right[11], left[11], rest[15]; }; static_assert(sizeof(Report) == 47);
void zones(Uint8* to, Uint8 mode, const int (&force)[10]) {       // force 0: free there
    u32 used = 0, all = 0; for (int i = 0; i < 10; ++i) if (force[i]) { used |= 1u << i; all |= u32(force[i] - 1) << i * 3; }
    to[0] = mode; to[1] = Uint8(used); to[2] = Uint8(used >> 8); for (int i = 0; i < 4; ++i) to[3 + i] = Uint8(all >> i * 8);
}
void describe(Uint8* to, Pull p) {
    switch (p) {
    case Slack: to[0] = 0x05; break;
    case Pedal: zones(to, 0x21, {0, 1, 1, 1, 2, 2, 2, 3, 3, 4}); break;             // heavier the further it goes
    case BrakePedal: zones(to, 0x21, {0, 2, 3, 3, 4, 4, 5, 5, 6, 6}); break;
    case Aim: zones(to, 0x21, {0, 0, 2, 2, 2, 2, 2, 2, 2, 2}); break;
    case Grinds: zones(to, 0x26, {0, 4, 4, 4, 4, 4, 4, 4, 4, 4}); to[9] = 22; break;     // shakes 22 times a second
    case Gun: to[0] = 0x25; to[1] = 1 << 2 | 1 << 5; to[3] = 5; break;               // resists from zone 2 to 5, then gives way
    }
}
void set_triggers(SDL_Gamepad* pad, Pull left, Pull right) {
    Report r{}; r.enable = 0x04 | 0x08; describe(r.right, right); describe(r.left, left); SDL_SendGamepadEffect(pad, &r, sizeof r); was_left = left; was_right = right; pulled = left || right ? pad : nullptr;
    if (shaken == pad) { odd ^= 1; motors(pad, Uint16((sent_large & ~1) | odd), sent_small); }        // such a report ends the vibration, and SDL sends the same strength only once
}
}

void ask_rumble(int steps, int strength) {
    read_settings(); if (!strong || strength <= 0) return;
    Pulse* to = nullptr; for (Pulse& p : pulses) if (p.left > 0 && std::abs(p.asked - strength) <= std::max(10, strength / 4)) { to = &p; break; }     // the same event goes on
    if (to) { to->asked = strength; to->left = std::max(to->left, lasts(steps)); return; }
    to = &*std::min_element(pulses.begin(), pulses.end(), [](const Pulse& a, const Pulse& b) { return (a.left > 0 ? a.asked : 0) < (b.left > 0 ? b.asked : 0); }); *to = {strength, lasts(steps), lasts(steps), 0};
}
void forget_rumble() { pulses = {}; }
void menu_sound(u32 id) {                               // the menus' own sounds say when something moved or was taken
    if (!haptics || !vibrates) return;
    switch (id) {
    case 0x708: case 0x12e: case 0x12f: tick_left = 1; tick_small = 0.4; tick_large = 0; break;
    case 0x709: case 0x70a: case 0x130: case 0x131: case 0x132: tick_left = 2; tick_small = 0.55; tick_large = 0.15; break;
    }
}

void shake(SDL_Gamepad* pad, u32 small, u32 large) {
    read_settings(); double l = std::min(large, 255u) / 255.0, s = small ? 1 : 0; if (strong) { l = s = 0; strong_now(s, l); }
    if (tick_left > 0) { --tick_left; s = std::max(s, tick_small); l = std::max(l, tick_large); }
    const Uint16 to_large = Uint16(std::lround(l * 65535)), to_small = Uint16(std::lround(s * 65535));
    if (shaken && (shaken != pad || !(to_large | to_small))) motors(shaken, 0, 0);
    if (pad && (to_large | to_small)) motors(pad, to_large && shaken == pad ? Uint16((to_large & ~1) | odd) : to_large, to_small);
}
void feel(const Moment& m) {
    read_settings(); static int step = 0; ++step; const u32 now = light_now();
    if (lit && (lit != m.pad || !light)) { SDL_Gamepad* p = lit; lit = nullptr; set_light(p, own_light(p)); }
    if (m.pad && light && (lit != m.pad ? has_light(m.pad) : now != colour && step % 2 == 0)) { set_light(m.pad, now); colour = now; lit = m.pad; }
    const bool can = m.pad && effects && !m.typing && SDL_GetGamepadType(m.pad) == SDL_GAMEPAD_TYPE_PS5; const Pull left = can ? m.left : Slack, right = can ? m.right : Slack;
    if (pulled && pulled != m.pad) set_triggers(pulled, Slack, Slack);
    if (m.pad && SDL_GetGamepadType(m.pad) == SDL_GAMEPAD_TYPE_PS5 && (left != was_left || right != was_right)) set_triggers(m.pad, left, right);
}
void give_back(SDL_Gamepad* pad) {
    if (shaken == pad) motors(pad, 0, 0);
    if (pulled == pad) set_triggers(pad, Slack, Slack);
    if (lit == pad) { set_light(pad, own_light(pad)); lit = nullptr; }
}
}
