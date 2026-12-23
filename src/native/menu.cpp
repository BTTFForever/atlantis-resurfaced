// The Options pages, in the front end (on the blackboard) and in the pause menu. How the original menus work: docs/MENUS.md; the pages: docs/OPTIONS.md.
// The front end keeps its own screens; ours have numbers it does not know (0x40 and up) and take the place of its Options, Controller and Sound pages.
#include "menu.h"
#include "journal.h"
#include "controls.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <vector>

namespace atl {
namespace {
struct Choice { const char *shown, *value; };
struct Row { const char *name, *key, *variable; std::vector<Choice> choices; int standard = 0; bool slider = false; int opens = -1; int action = -1; };        // action: of controls::Action, a binding
Row binds(const char* name, int action) { Row r{name, "", "", {}}; r.action = action; return r; }
Row leads(const char* name, int page) { Row r{name, "", "", {}}; r.opens = page; return r; }
struct Page { const char* title; std::vector<Row> rows; };
enum { Top, Display, Graphics, Hud, Sound, Controller, Journal, CheatPage, Developer, Bindings, Feedback, OnFoot, Driving, Flying, InMenus, Pages, LostCreatures, NextCheckpoint, ResetControls };   // the last three are not pages, but done at once
const std::vector<Choice> Sizes = {{"50", "0.5"}, {"60", "0.6"}, {"70", "0.7"}, {"80", "0.8"}, {"90", "0.9"}, {"100", "1.0"}}, Steps = {{"0", "0"}, {"1", "1"}, {"2", "2"}, {"3", "3"}, {"4", "4"}, {"5", "5"}, {"6", "6"}, {"7", "7"}};
const std::vector<Choice> OffOn = {{"Off", "off"}, {"On", "on"}};
const Page pages[Pages] = {
    {"Options", {{"Display", "", "", {}, 0, false, Display}, {"Graphics", "", "", {}, 0, false, Graphics}, {"HUD", "", "", {}, 0, false, Hud}, {"Sound", "", "", {}, 0, false, Sound}, {"Controller", "", "", {}, 0, false, Controller}, {"Extras", "", "", {}, 0, false, Journal}}},
    {"Display", {{"Screen", "screen", "ATLANTIS_SCREEN", {{"Window", "window"}, {"Fullscreen", "fullscreen"}}},
                 {"Aspect Ratio", "aspect", "ATLANTIS_ASPECT", {{"4:3", "4:3"}, {"16:10", "16:10"}, {"16:9", "16:9"}, {"21:9", "21:9"}, {"Fit Window", "auto"}}},
                 {"V-Sync", "vsync", "ATLANTIS_VSYNC", {{"Off", "off"}, {"On", "on"}, {"Adaptive", "adaptive"}}, 1},
                 {"Variable Refresh", "variable_refresh", "ATLANTIS_VARIABLE_REFRESH", {{"Off", "off"}, {"On", "on"}}},
                 {"Frame Rate", "frame_rate", "ATLANTIS_FRAME_RATE", {{"Original", "original"}, {"60", "60"}, {"90", "90"}, {"120", "120"}, {"144", "144"}, {"165", "165"}, {"240", "240"}, {"Screen", "screen"}}, 7},
                 {"Loading Screens", "loading_screens", "ATLANTIS_LOADING_SCREENS", {{"Fast", "fast"}, {"2 Seconds", "2s"}}}}},
    {"Graphics", {{"Anti-aliasing", "antialias", "ATLANTIS_ANTIALIAS", {{"Off", "off"}, {"FXAA", "fxaa"}, {"2x", "2x"}, {"4x", "4x"}}, 3},
                  {"World Textures", "texture_filter", "ATLANTIS_TEXTURE_FILTER", {{"Original", "original"}, {"Smooth", "smooth"}, {"Sharp", "sharp"}, {"Aniso 2x", "aniso2"}, {"Aniso 4x", "aniso4"}, {"Aniso 8x", "aniso8"}, {"Aniso 16x", "aniso16"}}},
                  {"Effects", "effect_filter", "ATLANTIS_EFFECT_FILTER", {{"Original", "original"}, {"Smooth", "smooth"}}, 1},
                  {"Text and HUD", "hud_filter", "ATLANTIS_HUD_FILTER", {{"Original", "original"}, {"Smooth", "smooth"}, {"Sharp", "sharp"}}},
                  {"View Distance", "distance", "ATLANTIS_DISTANCE", {{"Original", "original"}, {"Full", "full"}}, 1}}},
    {"HUD", {{"HUD Size", "hud_scale", "ATLANTIS_HUD_SCALE", Sizes, 5}, {"Menu Size", "menu_scale", "ATLANTIS_MENU_SCALE", Sizes, 5}, {"HUD Shape", "hud", "ATLANTIS_HUD", {{"Corrected", "corrected"}, {"Stretched", "stretched"}}},
             {"Menu Sides", "menu_sides", "ATLANTIS_MENU_SIDES", {{"Filled", "filled"}, {"Black", "black"}}}}},
    {"Sound", {{"Audio Mode", "audio", "ATLANTIS_AUDIO", {{"Mono", "mono"}, {"Stereo", "stereo"}}, 1}, {"Sound Quality", "sound", "ATLANTIS_SOUND", {{"Original", "original"}, {"Clean", "clean"}}, 1}, {"SFX Volume", "sfx_volume", "ATLANTIS_SFX_VOLUME", Steps, 7, true}, {"Speech Volume", "speech_volume", "ATLANTIS_SPEECH_VOLUME", Steps, 7, true}, {"Music Volume", "music_volume", "ATLANTIS_MUSIC_VOLUME", Steps, 5, true},
               {"Audio Delay", "audio_delay", "ATLANTIS_AUDIO_DELAY", {{"Normal", "normal"}, {"Low", "low"}}}}},
    {"Controller", {{"Bindings", "", "", {}, 0, false, Bindings}, {"Layout", "@layout", "", {{"Standard", ""}, {"PS1 A", ""}, {"PS1 B", ""}, {"PS1 C", ""}, {"Custom", ""}}},
                    leads("Feedback", Feedback),
                    {"Dead Zone", "dead_zone", "ATLANTIS_DEAD_ZONE", {{"10", "10"}, {"15", "15"}, {"20", "20"}, {"25", "25"}, {"30", "30"}, {"35", "35"}, {"40", "40"}, {"45", "45"}, {"50", "50"}, {"Original", "57"}}, 9},
                    {"Camera Speed", "camera_speed", "ATLANTIS_CAMERA_SPEED", {{"50", "50"}, {"75", "75"}, {"100", "100"}, {"125", "125"}, {"150", "150"}}, 2}, {"Invert Camera X", "invert_x", "ATLANTIS_INVERT_X", OffOn}, {"Invert Camera Y", "invert_y", "ATLANTIS_INVERT_Y", OffOn}}},
    {"Extras", {{"Cheats", "", "", {}, 0, false, CheatPage}, {"Developer", "", "", {}, 0, false, Developer}, {"Lost Creatures", "", "", {}, 0, false, LostCreatures}}},
    {"Cheats", {{"No Damage", "cheat0", "", OffOn}, {"Endless Lives", "cheat1", "", OffOn}, {"All Levels", "cheat2", "", OffOn}, {"All Extras", "cheat3", "", OffOn}}},
    {"Developer", {{"Camera", "camera_distance", "ATLANTIS_CAMERA", {{"Farther", "-1"}, {"Far", "0"}, {"Normal", "1"}, {"Close", "2"}, {"Closer", "3"}}, 2}, {"Show Speed", "show_speed", "ATLANTIS_SHOW_SPEED", {{"Off", "off"}, {"On", "on"}}},
                   {"Picture", "picture", "ATLANTIS_CORNERS", {{"Steady", "steady"}, {"PS1", "ps1"}}}, {"Next Checkpoint", "", "", {}, 0, false, NextCheckpoint}}},
    {"Bindings", {leads("On Foot", OnFoot), leads("Driving", Driving), leads("Flying and Submarine", Flying), leads("Menus", InMenus), leads("Reset All", ResetControls)}},
    {"Feedback", {{"Vibration", "vibration", "ATLANTIS_VIBRATION", {{"Off", "0"}, {"Low", "1"}, {"Medium", "2"}, {"High", "3"}, {"Strong", "4"}}, 2}, {"Menu Haptics", "menu_haptics", "ATLANTIS_MENU_HAPTICS", OffOn},
                  {"Light Bar", "light_bar", "ATLANTIS_LIGHT_BAR", OffOn, 1}, {"Trigger Effects", "trigger_effects", "ATLANTIS_TRIGGER_EFFECTS", OffOn, 1}}},
    {"On Foot", {binds("Forward", controls::Forward), binds("Backward", controls::Backward), binds("Left", controls::Left), binds("Right", controls::Right), binds("Jump / Swim", controls::Jump), binds("Punch", controls::Punch), binds("Weapon / Dive", controls::Weapon),
                 binds("Search / Talk", controls::Search), binds("Look / Aim", controls::Look), binds("Use Item", controls::Item), binds("Backpack", controls::Pack), binds("Camera Left", controls::CameraLeft), binds("Camera Right", controls::CameraRight),
                 binds("Camera Up", controls::CameraUp), binds("Camera Down", controls::CameraDown)}},
    {"Driving", {binds("Go", controls::Go), binds("Brake", controls::Brake), binds("Steer Left", controls::SteerLeft), binds("Steer Right", controls::SteerRight)}},
    {"Flying", {binds("Fire", controls::Fire), binds("Up", controls::FlyUp), binds("Down", controls::FlyDown), binds("Left", controls::FlyLeft), binds("Right", controls::FlyRight)}},
    {"Menus", {binds("Select", controls::Accept), binds("Back", controls::Back), binds("Up", controls::MenuUp), binds("Down", controls::MenuDown), binds("Left", controls::MenuLeft), binds("Right", controls::MenuRight), binds("Overwrite", controls::Overwrite),
               binds("Turn Left", controls::TurnLeft), binds("Turn Right", controls::TurnRight)}}};

bool front_end();
int cheat_of(const Row& r) { return std::strncmp(r.key, "cheat", 5) ? -1 : r.key[5] - '0'; }      // never in settings.ini: off at every start
int rows_of(int page) {                                 // a last row that only makes sense in the main menu, or only in a level, is left out elsewhere
    const int all = int(pages[page].rows.size()); return (page == Journal && !front_end()) || (page == Developer && (front_end() || !has_next_checkpoint())) ? all - 1 : all;
}
int above(int page) { return page >= OnFoot && page <= InMenus ? int(Bindings) : page == Bindings || page == Feedback ? int(Controller) : page == CheatPage || page == Developer ? int(Journal) : int(Top); }
int chosen(const Row& r) {
    if (const int c = cheat_of(r); c >= 0) return cheat_on[c];
    if (!std::strcmp(r.key, "@layout")) return controls::preset_now();
    const std::string v = setting(r.key, r.variable); if (std::string(r.key) == "screen") return is_fullscreen();
    for (size_t i = 0; i < r.choices.size(); ++i) if (v == r.choices[i].value) return int(i);
    if (r.choices.data() && r.choices.size() == Sizes.size() && !v.empty()) return std::max(0, std::min(5, int(std::atof(v.c_str()) * 10 + 0.5) - 5));     // a size written by hand
    if (std::string(r.key) == "speech_volume") return chosen(pages[Sound].rows[2]);       // not set: as loud as the effects
    return r.standard;
}

u32 call(u32 fn, std::initializer_list<u32> a) {        // game code with more than four arguments
    auto* const c = cpu; const u32 sp = c->gpr[29]; c->gpr[29] = sp - 64; u32 first[4]{}; int i = 0;
    for (u32 v : a) { if (i < 4) first[i] = v; else w32(sp - 64 - 0x20 + u32(i) * 4, v); ++i; }
    const u32 v = guest(fn, first[0], first[1], first[2], first[3]); cpu->gpr[29] = sp; return v;
}
enum : u32 { Moved = 0x708, Accept = 0x709, Back = 0x70a };
void sound(u32 id) { call(at(0x8002869c, 0x800287c0), {id, 0, 0xff, 0x2000, 0x8000}); }
u32 file(u32 id) { return guest(at(0x80043660, 0x80043820), id); }

constexpr u32 Held = at(0x800969d8, 0x80096d58), StickX = at(0x800969c8, 0x80096d48), StickY = StickX + 4, Pressed = at(0x80096a48, 0x80096dc8), GamePressed = at(0x80096f2c, 0x800972ac);
enum { Up = 0x10, Right = 0x20, Down = 0x40, Left = 0x80 };
int last_held = 0xf0, held_for = 0;
int directions() {                                      // newly pressed, or held long enough to repeat; once a step
    const int x = s16(r16(StickX)), y = s16(r16(StickY)); int now = int(r32(Held) & 0xf0) | (y > 0x30 ? Up : 0) | (y < -0x30 ? Down : 0) | (x > 0x30 ? Right : 0) | (x < -0x30 ? Left : 0), out = now & ~last_held;
    if (now && now == last_held) { if (++held_for >= 12 && held_for % 4 == 0) out = now; } else held_for = 0;
    last_held = now; return out;
}

int rows[Pages];                                        // the selected row of each page
enum { Stay = -1, Leave = -2 };
int run(int page, int dirs, bool cross, bool triangle) {      // a page to open, Stay or Leave
    if (controls::listening()) return Stay;
    const Page& p = pages[page]; int& row = rows[page]; const int count = rows_of(page); row = std::min(row, count - 1);
    if (dirs & Up && row > 0) { --row; sound(Moved); } if (dirs & Down && row < count - 1) { ++row; sound(Moved); }
    const Row& r = p.rows[size_t(row)];
    if (triangle) { sound(Back); return Leave; }
    if (const int a = r.action; a >= 0) { if (cross) { sound(Accept); controls::listen(controls::Action(a)); } return Stay; }
    if (r.opens >= 0) { if (!cross) return Stay; sound(Accept); if (r.opens == ResetControls) { controls::standard_bindings(); return Stay; } if (r.opens < Pages) rows[r.opens] = 0; return r.opens; }
    const bool layout = !std::strcmp(r.key, "@layout"); const int was = chosen(r), most = int(r.choices.size()) - (layout ? 2 : 1); int now = was;        // "Custom" can not be chosen
    if (dirs & Left) now = std::max(0, was - 1); if (dirs & Right) now = std::min(most, was + 1); if (cross) now = r.slider ? std::min(most, was + 1) : was >= most ? 0 : was + 1;
    if (now == was) return Stay;
    if (const int c = cheat_of(r); c >= 0) { cheat_on[c] = now; sound(cross ? Accept : Moved); return Stay; }
    if (layout) { controls::preset(now); sound(cross ? Accept : Moved); return Stay; }
    change(r.key, r.choices[size_t(now)].value); hold_options(); sound(cross ? Accept : Moved);
    if (std::string(r.key) == "vibration") guest(at(0x800687c4, 0x80068a9c), 0, 10, 0xff);
    return Stay;
}

std::string upper(std::string s) { for (char& c : s) if (c >= 'a' && c <= 'z') c = char(c - 32); return s; }
u32 pulse() { const int p = 0x80 + int(32 * std::sin((r32(at(0x800963d8, 0x8009675c)) & 15) * 3.14159265 / 8)); return u32(p | p << 8 | 0x800000); }
void centred(u32 view, const Font& f, int x, int y, u32 colour, const std::string& s, float scale = 1) { text_write(view, f, std::floor(float(x) - text_width(f, s, scale) / 2), y, colour, s, scale); }
std::string shown(const Row& r) {                       // a binding: the buttons of the controller, or the keys, by what was used last
    if (r.action >= 0) {
        if (controls::listening() == r.action + 1) return "Press...";
        return controls::bound_to(controls::Action(r.action), controls::style() == controls::Keys);
    }
    return r.choices[size_t(chosen(r))].shown;
}
int first_shown(int page, int fit) { return std::clamp(rows[page] - fit / 2, 0, std::max(0, rows_of(page) - fit)); }      // long pages scroll

// ---------- the front end
constexpr u32 Block = at(0x800963e4, 0x80096769), Screen = at(0x800ab514, 0x800abee0), Next_ = at(0x800aae8c, 0x800ab854), Doors = at(0x800aaf60, 0x800ab928), Wait = at(0x800aaf18, 0x800ab8e0),
              DirsHeld = at(0x800aaf78, 0x800ab940), Entered = at(0x800aaf38, 0x800ab900), RoomFile = at(0x800ab51c, 0x800abee8), ButtonFile = at(0x800ab50c, 0x800abed4), Starting = at(0x80095c14, 0x80095f84), FrontView = at(0x8008a2a4, 0x8008a614);
constexpr u32 Ours = 0x40, OriginalOptions = 0xe, MainMenu = 0xd, ModelViewer = 0x20;
bool from_journal = false;
bool front_end() { return r8(Block) == 1; }
bool ours() { return front_end() && r32(Screen) >= Ours && r32(Screen) < Ours + Pages; }
void say(u32 list) { guest(at(0x800a6b3c, 0x800a7390), 0, list); }

u32 front_end_update() {
    const bool before = ours() && !r8(Starting); if (before) w32(DirsHeld, 0xf0);       // so the original neither moves its own row nor makes a sound for it
    const u32 v = wrapped(); if (!front_end() || r8(Starting)) return v;
    if (r32(Screen) == OriginalOptions) { w32(Screen, Ours + u32(from_journal ? Journal : Top)); if (!from_journal) rows[Top] = 0; from_journal = false; last_held = 0xf0; return v; }
    if (!before || !ours()) return v;
    guest(at(0x800a6660, 0x800a6eb0)); const int dirs = directions(); if (r32(Doors) != 4) return v;
    if (r32(Entered)) { say(at(0x800aa9a0, 0x800ab368)); w32(Entered, 0); }
    if (dirs) guest(at(0x800a6958, 0x800a71ac));        // the figure's idle remarks wait again
    const int page = int(r32(Screen) - Ours), to = run(page, dirs, r32(Pressed) & 0x4000, r32(Pressed) & 0x1000);
    if (to == LostCreatures) { open_lost_creatures(); from_journal = true; w32(Next_, ModelViewer); w32(Doors, 5); w32(Wait, 0xffffffff); sound(0x70d); }
    else if (to >= 0) w32(Screen, Ours + u32(to));
    else if (to == Leave && page != Top) w32(Screen, Ours + u32(above(page)));
    else if (to == Leave) { say(at(0x800aa9b8, 0x800ab380)); w32(Next_, MainMenu); w32(Doors, 5); w32(Wait, 0x96); }
    return v;
}

void picture(u32 file, int x, int y, int far, u32 id) { call(at(0x80050300, 0x800504c0), {FrontView, u32(x), u32(y), u32(far), file, id, 0, 0x100, 0x100, 0xff808080}); }
void draw_board(int page) {
    const u32 chalk = file(0x1000090); const Font board{chalk, 0x50000af, 0x16, 0x16, 0x590, "", 0x50000d8}, chalk_small{chalk, 0x50000d8, 8, 8, 0x590, "0!\"'(),-./?<>"}; const Page& p = pages[page]; const int count = rows_of(page);
    constexpr int Middle = 356, LeftEdge = 252, RightEdge = 462, Shift = at(0, 4);
    guest(at(0x800a6880, 0x800a70d4)); const auto fitting = [&](const std::string& s, float scale) { return std::min(scale, 200 / text_width(board, s)); };
    centred(FrontView, board, Middle, 48 + Shift, 0x40a0a0, p.title, fitting(p.title, 1));
    if (page == Top || page == Journal || page == Bindings) for (int i = 0; i < count; ++i) centred(FrontView, board, Middle, (count > 5 ? 71 : 74) + Shift + i * (count > 5 ? 19 : 23), rows[page] == i ? pulse() : 0xb0b080, p.rows[size_t(i)].name, fitting(p.rows[size_t(i)].name, 0.9f));
    else for (int fit = std::min(count, 6), top = first_shown(page, fit), i = top; i < top + fit; ++i) {
        const Row& r = p.rows[size_t(i)]; const bool on = rows[page] == i; const int y = 78 + Shift + (i - top) * (count > 5 ? 18 : count > 4 ? 21 : 25);
        text_write(FrontView, board, LeftEdge, y, on ? pulse() : 0xb0b080, r.name, 0.57f); if (r.opens >= 0) continue;
        const bool binds = r.action >= 0; const int now = binds ? 0 : chosen(r), most = binds ? 0 : int(r.choices.size()) - 1;
        if (r.slider) { static const int knob[8] = {-2, 8, 17, 26, 35, 43, 52, 60}; const u32 f = r32(RoomFile); picture(f, RightEdge - 74, y - 5, 0x2fa, 0x50000ba); picture(f, RightEdge - 74 + knob[now & 7], y - 8, 0x2f8, 0x50000b9); continue; }
        const std::string v = shown(r); const float w = text_width(chalk_small, v), edge = RightEdge - 10; const int low = y - 4;
        text_write(FrontView, chalk_small, std::floor(edge - w), low, 0xcccccc, v);
        if (on && now) text_write(FrontView, chalk_small, std::floor(edge - w) - 11, low, 0xb0b080, "<"); if (on && now < most) text_write(FrontView, chalk_small, edge + 1, low, 0xb0b080, ">");
    }
    guest(at(0x800a21fc, 0x800a2a38), 0xff, 0xba, 0x5000069, 0x90001e5); guest(at(0x800a21fc, 0x800a2a38), 0x17c, 0xba, 0x500006a, 0x9000181);     // Select, Exit
    { const Backdrop here; call(at(0x8005ae84, 0x8005b134), {FrontView, 0x100, 0x78, 0x500, r32(RoomFile), 0x2000212, 0xff404040, 0}); }
}
u32 front_end_draw() {
    const bool ready = !r8(Starting) && front_end(); if (ready && r32(Screen) == MainMenu) pin = rec::MenuLayer;     // its writing has a size setting
    const u32 v = wrapped(); pin = 0; if (ready && ours()) draw_board(int(r32(Screen) - Ours));
    return v;
}

// ---------- the pause menu: drawn and run in one go, as the original
constexpr u32 PauseRow = at(0x800956bc, 0x80095a2c), Question = PauseRow + 8, Paused = at(0x800958e1, 0x80095c51), PauseView = at(0x8008a2f4, 0x8008a664);
constexpr int Low = at(0, 8); int open = -1;            // Europe's picture is taller; the page of ours that is open
std::string game_text(u32 id) { std::string s; const u32 a = guest(at(0x80029518, 0x8002963c), id); for (u32 i = 0; i < 60; ++i) { const u8 c = r8(a + i); if (!c) break; s += char(c); } return s; }

u32 pause_page() {
    const Font f{r32(at(0x80096048, 0x800963b4)), 0x5000068, 8, 8, s16(r16(PauseView + 0x34)), nullptr};
    const u32 pressed = r32(GamePressed); const bool cross = pressed & 0x1000, triangle = pressed & 0x8000, start = pressed & 0x100000; const int dirs = directions(); bool leave = start, quit = false;
    centred(PauseView, f, 256, at(205, 218), 0xffffff, game_text(0x9000244));
    if (open < 0) {
        // The panel was made for two rows; with three they start higher.
        const bool sure = r32(Question) != 0; const int y = at(100, 106), first = sure ? at(130, 138) : at(121, 128), step = at(13, 14), count = sure ? 2 : 3; int row = std::min(int(r32(PauseRow)), count - 1);
        const std::string words[4] = {game_text(sure ? r32(PauseRow + 28 + 12) : r32(PauseRow + 28)), game_text(r32(PauseRow + 28 + (sure ? 16 : 4))), sure ? game_text(r32(PauseRow + 28 + 20)) : "OPTIONS", game_text(r32(PauseRow + 28 + 8))};
        call(at(0x8005ae84, 0x8005b134), {PauseView, 0x100, u32(0x80 + Low), 0x4700, file(0x1000007), 0x20002c9, 0xff404040, 0});
        centred(PauseView, f, 256, y, 0xffffff, words[0]); for (int i = 0; i < count; ++i) centred(PauseView, f, 256, first + i * step, i == row ? 0x00dede : 0xdedede, words[i + 1]);
        if (dirs & Up && row > 0) { --row; sound(Moved); } if (dirs & Down && row < count - 1) { ++row; sound(Moved); }
        w32(PauseRow, u32(row));
        if (cross && !start) {
            sound(Accept);
            if (sure) { if (row == 0) leave = quit = true; else { w32(Question, 0); w32(PauseRow, 2); } }
            else if (row == 0) leave = true; else if (row == 1) { open = Top; rows[Top] = 0; } else { w32(Question, 1); w32(PauseRow, 1); }     // it asks with NO selected
        } else if (triangle && !start) { sound(Accept); if (sure) { w32(Question, 0); w32(PauseRow, 2); } else leave = true; }
    } else {
        const Page& p = pages[open]; const int count = rows_of(open), x0 = open == Top || open == Journal || open == Bindings ? 138 : open == Controller || open >= OnFoot ? 104 : 126, x1 = 512 - x0, step = 14, fit = std::min(count, 7), y0 = 84 + Low - (fit > 6 ? step : 0), first = y0 + 30, top = first_shown(open, fit); constexpr float Size = 0.85f; constexpr int LeftEdge = 136, RightEdge = 366;
        flat_box(PauseView, x0, y0, x1, first + fit * step, 0, true, 49); centred(PauseView, f, 256, y0 + 11, 0xffffff, upper(p.title));
        for (int i = top; i < top + fit; ++i) {
            const Row& r = p.rows[size_t(i)]; const bool on = rows[open] == i; const int y = first + (i - top) * step; const u32 colour = on ? 0x00dede : 0xdedede;
            if (r.opens >= 0) { centred(PauseView, f, 256, y, colour, upper(r.name)); continue; }
            const bool binds = r.action >= 0; const int now = binds ? 0 : chosen(r), most = binds ? 0 : int(r.choices.size()) - 1; text_write(PauseView, f, LeftEdge, y, colour, upper(r.name), Size); const float edge = RightEdge;
            float w; if (r.slider) { w = 62; for (int k = 0; k < 7; ++k) flat_box(PauseView, int(edge) - 62 + k * 9, y, int(edge) - 62 + k * 9 + 7, y + 8, k < now ? colour : 0x404040, false, 40); }
            else { const std::string v = upper(shown(r)); w = text_width(f, v, Size); text_write(PauseView, f, std::floor(edge - w), y, colour, v, Size); }
            if (on && now) text_write(PauseView, f, std::floor(edge - w) - 10, y, colour, "<", Size); if (on && now < most) text_write(PauseView, f, edge + 2, y, colour, ">", Size);
        }
        if (!start) { const int to = run(open, dirs, cross, triangle); if (to == NextCheckpoint) { go_to_next_checkpoint(); leave = true; } else if (to >= 0) open = to; else if (to == Leave) open = open == Top ? -1 : above(open); }
    }
    if (leave) {
        open = -1; w8(Paused, 0); guest(at(0x80028b80, 0x80028ca4), 0); guest(at(0x8005b550, 0x8005b800));
        if (quit) guest(at(0x8003e364, 0x8003e5ac), at(0x80026b3c, 0x80026c6c));
    }
    return 0;
}
u32 pause_menu() { return in_layer(rec::MenuLayer, pause_page); }
u32 pause_reset() { open = -1; last_held = 0xf0; return wrapped(); }
}

int speech_volume() {
    const std::string v = setting("speech_volume", "ATLANTIS_SPEECH_VOLUME"); return v.empty() ? int(r8(at(0x80098ec0, 0x80099240))) : std::max(0, std::min(7, std::atoi(v.c_str())));
}
void hold_options() {
    if (r8(at(0x80095c1f, 0x80095f8f))) return;          // the attract demo plays with its own
    constexpr u32 Options = at(0x80098eb8, 0x80099238); static int seen = -1; static u32 want[5];
    if (seen != settings_version) { seen = settings_version; const auto &s = pages[Sound].rows, &f = pages[Feedback].rows; want[0] = 0; want[1] = u32(std::min(chosen(f[0]), 3)); want[2] = u32(chosen(s[0])); want[3] = u32(chosen(s[2])); want[4] = u32(chosen(s[4])); }
    if (r8(Options + 1) != want[0]) w8(Options + 1, want[0]); if (r8(Options + 2) != want[1]) w8(Options + 2, want[1]); if (r32(Options + 4) != want[2]) w32(Options + 4, want[2]);
    if (r8(Options + 8) != want[3]) w8(Options + 8, want[3]); if (r8(Options + 9) != want[4]) w8(Options + 9, want[4]);
}
void add_menu() {
    add("menu", "front_end_update", at(0x80063c78, 0x80063f28), front_end_update);
    add("menu", "front_end_draw", at(0x80063bf8, 0x80063ea8), front_end_draw);
    add("menu", "pause_menu_update", at(0x80026f00, 0x80027030), pause_menu);
    add("menu", "pause_menu_reset", at(0x80026b28, 0x80026c58), pause_reset);
}
}
