// The drawing of the front end's pages, translated exactly from the console's code. The names and layouts are in fe_pages.h.
// Nothing here makes a packet: pictures, letters and models go through the main program's drawing functions, at one place each (picture, write, model, moving_model).
#include "motion.h"
#include "calls.h"
#include "fe_pages.h"
#include "draw.h"
#include "journal.h"
#include "fe_flow.h"
#include <algorithm>
#include <string>

namespace atl {
namespace fe_pages {
namespace {
constexpr u32 View = at(0x8008a2a4, 0x8008a614), VIEW_FLAGS = 0x20, SaveBlock = at(0x80098eb8, 0x80099238), Clock = at(0x800963d8, 0x8009675c), Shake = at(0x800963dc, 0x80096760), Starting = at(0x80095c14, 0x80095f84),
              Waves = at(0x8008cb9c, 0x8008cf0c);       // Waves: 4096 = 1, 8192 entries a turn. Clock: pictures. Unlocked: bit 0 is the Level Selector
constexpr u32 ScreenNow = at(0x800ab514, 0x800abee0), Row = at(0x800ab518, 0x800abee4), DoorState = at(0x800aaf60, 0x800ab928), Gap = at(0x800aaf2c, 0x800ab8f4), ShakeSize = at(0x800aaee4, 0x800ab8ac), Part = at(0x800aaedc, 0x800ab8a4),
              Item = at(0x800aaee8, 0x800ab8b0), Shown = at(0x800aae90, 0x800ab858), Timer = at(0x800aaf00, 0x800ab8c8), LevelCount = at(0x800aaf34, 0x800ab8fc), LevelReached = at(0x800aaf20, 0x800ab8e8), AllCrystals = at(0x800aacd8, 0x800ab6a0);
// The files of the pages, as they are loaded
constexpr u32 LogoFile = at(0x800aaf70, 0x800ab938), MainMenuFile = at(0x800aaef0, 0x800ab8b8), RoomFile = at(0x800ab51c, 0x800abee8), ButtonFile = at(0x800ab50c, 0x800abed4), FeaturesFile = at(0x800aaf6c, 0x800ab934), LevelListFile = at(0x800aaf5c, 0x800ab924),
              MovieFile = at(0x800aaf64, 0x800ab92c), PersonnelFile = at(0x800aaf30, 0x800ab8f8), ArtFile = at(0x800aaf58, 0x800ab920), ViewerFile = at(0x800aaf08, 0x800ab8d0);
constexpr u32 FigureKind = at(0x800aaf10, 0x800ab8d8), FigureFiles[2] = {at(0x800aaf44, 0x800ab90c), at(0x800aaf68, 0x800ab930)}, FigureMoves = at(0x800aa924, 0x800ab2ec), FigureMove = at(0x800aaf28, 0x800ab8f0), FigureFrame = at(0x800aaf48, 0x800ab910);
constexpr u32 Viewed = at(0x800aaef8, 0x800ab8c0), ViewedFile = at(0x800aae98, 0x800ab860), ViewedFrame = at(0x800aaf4c, 0x800ab914), ViewedFrames = at(0x800ab508, 0x800abed0), ViewedParts = at(0x800aaf04, 0x800ab8cc);
constexpr u32 Levels = at(0x800aa464, 0x800aae0c), Movies = at(0x800aa548, 0x800aaef0), People = at(0x800aa750, 0x800ab0f8), CreditPictures = at(0x800aa7a8, 0x800ab150), Art = at(0x800aa828, 0x800ab1f0), Pieces = at(0x800aa9dc, 0x800ab3a4), ViewedModels = at(0x800aaa48, 0x800ab410),
              WholeStrip = at(0x800aacb8, 0x800ab680), LayoutLetters = at(0x8009e52c, 0x8009e92c), ArrowLeft = at(0x8009e538, 0x8009e938), ArrowRight = at(0x8009e53c, 0x8009e93c);    // LayoutLetters: A, B and C, four bytes each

constexpr u32 draw_sprite_2d = at(0x80050300, 0x800504c0), text_print = at(0x80051a34, 0x80051c04), icon_draw_model = at(0x8005ae84, 0x8005b134), icon_draw_animated = at(0x8005afb8, 0x8005b268), icon_set_position = at(0x8005abb8, 0x8005ae68),
              icon_setup_camera = at(0x8005abd8, 0x8005ae88), text_get = at(0x80029518, 0x8002963c), text_set_font_by_id = at(0x80051200, 0x800513d0), text_set_style = at(0x80051244, 0x80051414), text_set_distance = at(0x80051270, 0x80051440),
              bank_is_loaded = at(0x80044bd0, 0x80044d90);
constexpr u32 movie_unlocked = at(0x800a2b9c, 0x800a33d8);     // of this block, translated elsewhere
#ifndef ATLANTIS_EU
constexpr u32 find_file = 0x80043660;
#else
constexpr u32 CreditsFile = 0x800abedc;
#endif

s32 word(u32 a) { return s32(r32(a)); }
struct Block { u32 a, n; explicit Block(u32 bytes) : n(bytes) { a = cpu->gpr[29] -= n; } ~Block() { cpu->gpr[29] += n; } Block(const Block&) = delete; operator u32() const { return a; } };     // on the game's stack
template <class... More> void call(u32 fn, u32 a, u32 b, u32 c, u32 d, More... more) {      // more than four arguments: the rest goes on the stack, where guest() will leave it
    const u32 rest[] = {u32(more)...}; Block room(0x40); u32 to = cpu->gpr[29] - 0x20 + 0x10; for (u32 v : rest) { w32(to, v); to += 4; } guest(fn, a, b, c, d);
}

// ---- Everything that is drawn goes through these four. A distance is a place in the drawing order; smaller is in front.
constexpr int Low = at(0, 8);                           // Europe's picture is taller: everything sits lower. The four functions add it, the pages below give the American height
enum Distance : int { Near = 0x2fa, Knob = 0x2f8, Strip = 0xf0, StripBack = 300, Figure = 0x27e, Letters = 0x590, MenuLetters = 0x52c, LevelLetters = 0x280, Door = 0x40, Background = 0x500 };
constexpr u32 Plain80 = 0xff808080, Dim = 0xff404040, Unscaled = 0x100;

void picture(u32 file, u32 id, int x, int y, int distance = Near) { call(draw_sprite_2d, View, u32(x), u32(y + Low), u32(distance), file, id, 0, Unscaled, Unscaled, Plain80); }
void model(u32 file, u32 id, int distance = Background, int x = 256, int y = 120) {
    const bool before = backdrop; if (distance != Near) backdrop = backdrop_drawn = true; call(icon_draw_model, View, u32(x), u32(y + Low), u32(distance), file, id, Dim, 0); backdrop = before; }
void moving_model(u32 file, u32 move, u32 frame, u32 parts, int x, int y) { call(icon_draw_animated, View, u32(x), u32(y), Figure, file, move, frame, Dim, parts); }     // the only one with the real height

// The words of text_print: the top byte says what a word means. Colours are blue, green, red; 0x80 is the letter's own brightness.
enum Word : u32 { X = 0x1000000, Y = 0x2000000, Far = 0x3000000, Flags = 0x4000000, Size = 0x5000000, Colour = 0x6000000 };
enum : u32 { AsSet = 0, OwnWidths = 4, Centred = 6 };    // AsSet: as the font functions below said
constexpr int ViewMiddle = -1; constexpr u32 ViewColour = 1u << 31;     // no x: the middle of the screen; no colour: the letters' own
constexpr u32 White = 0xffffff, Yellow = 0x40a0a0, Pale = 0xb0b080, Locked = 0x404040, Value = 0xcccccc, Arrow = 0xa0a0a0, Grey = 0x808080;
void write(int x, int y, u32 colour, u32 letters, u32 flags = Centred, u32 more = 0) {
    u32 words[7] = {View}; int n = 1; auto add = [&](u32 w) { words[n++] = w; };
    if (colour != ViewColour) add(Colour | colour); add(Y | (u32(y + Low) & 0xffff)); if (x != ViewMiddle) add(X | (u32(x) & 0xffff)); if (flags) add(Flags | flags); if (more) add(more); add(letters);
    call(text_print, words[0], words[1], words[2], words[3], words[4], words[5], words[6]);      // it stops reading at the letters
}
constexpr u32 NarrowSpaces = Size | 16;                 // 16 instead of 22; the letters have their own widths
constexpr u32 in_order(int distance) { return Far | u32(distance); }       // instead of Letters
u32 text(u32 number) { return to::text_get(0x9000000 + number); }
void line(int x, int y, u32 colour, u32 number, u32 flags = Centred, u32 more = 0) { write(x, y, colour, text(number), flags, more); }

std::string letters(u32 from) { std::string s; while (const u8 c = r8(from++)) s += char(c); return s; }
struct OnStack : Block { explicit OnStack(const std::string& s) : Block(u32(s.size() + 8) & ~7u) { copy_in(a, s.c_str(), u32(s.size() + 1)); } };      // text_print reads game memory
std::string capitals(std::string s) { for (char& c : s) if (c >= 'a' && c <= 'z') c = char(c - 32); return s; }      // the title letters have no others

void font(u32 file, u32 id, u32 size, u32 flags) {
    to::text_set_font_by_id(View, file, id); to::text_set_style(View, size, size, Grey, flags); to::text_set_distance(View, Letters);
}

// ---- What is selected goes up and down in brightness, once in 16 pictures
int wave() { return s16(r16(Waves + (r32(Clock) & 15) * 0x400)) >> 7; }
u32 grey(int v) { v &= 0xff; return u32(v | v << 8 | v << 16); }
u32 pulse(int middle, u32 blue) { const u32 v = u32(wave() + middle) & 0xff; return v | v << 8 | blue << 16; }
u32 lilac() { return pulse(0x80, 0x80); }
bool selected(int row) { return word(Row) == row; }
}

void font_title() { font(0x1000071, 0x5000064, 16, 0x101); }
void font_small() { font(0x1000075, 0x5000068, 8, 0x104); }
void font_board() { font(0x1000090, 0x50000af, 0x16, 0x101); }
void font_board_small() { font(0x1000090, 0x50000d8, 8, 0x104); }

void menu_slider(int x, int y, int value) {
    static constexpr int four[4] = {-2, 20, 40, 60}, eight[8] = {-2, 8, 17, 26, 35, 43, 52, 60}; const int knob = value < 0 ? four[-value & 3] : eight[value & 7];
    picture(r32(RoomFile), 0x50000ba, x, y); picture(r32(RoomFile), 0x50000b9, x + knob, y - 3, Knob);
}
void menu_button(int x, int y, u32 button, u32 what) {
    picture(r32(ButtonFile), button, x, y); font_board_small();
    if (what) write(x + 38, y + 1, White, to::text_get(what), OwnWidths);
}

namespace {
enum Buttons : u32 { Cross = 0x5000069, Triangle = 0x500006a, Circle = 0x500006b, Square = 0x500006c, L1 = 0x50000bb, R1 = 0x50000bc };
enum Texts : u32 { Select = 0x1e5, Exit = 0x181, Accept = 0x185, Play = 0x1e6 };
void button(int x, int y, u32 which, u32 number) { menu_button(x, y, which, 0x9000000 + number); }
void two_buttons(u32 cross) { button(255, 186, Cross, cross); button(380, 186, Triangle, Exit); }

// The doors that close over a page while the next one is loaded: the round middle goes down, the two wings up and to the side.
void doors_draw() {
    int shake = 0; if (word(DoorState) == DoorsShaking) { shake = std::min(word(ShakeSize), 5); if (!(r32(Shake) & 2)) shake = -shake; }
    if (word(DoorState) == DoorsOpen) return;
    const Gliding here(1);                              // smooth motion: also while they shake
    const int y = shake + 120, gap = word(Gap); const u32 file = r32(ButtonFile);
    model(file, 0x2000210, Door, 256, gap * 3 / 2 + y); model(file, 0x200021d, Door, 128 - gap, y - gap); model(file, 0x200021e, Door, 384 + gap, y - gap);
}

// Whitmore or Milo beside the blackboard
void figure_draw() {
    to::icon_setup_camera(28); to::icon_set_position(48, 576, 512);
    const u32 kind = r32(FigureKind); moving_model(r32(FigureFiles[kind ? 1 : 0]), r32(r32(FigureMoves + kind * 4) + r32(FigureMove) * 4), r32(FigureFrame), 0, 128, 128 + Low);
    to::icon_set_position(0, 0, 256);
}

// ---- The simple pages
constexpr int Board = 356;                              // the middle of the blackboard
u32 board_colour(int row) { return selected(row) ? lilac() : Pale; }
void board_title(u32 number) { line(Board, 48, Yellow, number); }
void room(u32 file = r32(RoomFile), u32 id = 0x2000212) { model(file, id); }

void main_menu_draw() {
    static constexpr u32 rows[5] = {0x15c, 0x15d, 0x15e, 0x2cc, 0x161}; const u32 bright = grey(wave() + 0xd0);
    if (fe::asks_to_quit) {                             // ours, with the words of the level list's question
        for (int i = 0; i < 2; ++i) write(ViewMiddle, 154 + i * 20, selected(i) ? bright : 0x306090, OnStack(i ? "NO" : "YES"), Centred, in_order(MenuLetters));
        font_small(); line(ViewMiddle, 112, 0x80c0c0, 0x2d8, Centred, in_order(MenuLetters)); line(ViewMiddle, 128, 0x80c0c0, 0x2d9, Centred, in_order(MenuLetters));
    } else {                                            // five rows as the original had them with its Level Selector; six are a little closer
        const int count = int(fe::quit_row()) + 1, step = count > 5 ? 17 : 20;
        for (int i = 0; i < count; ++i) { const int y = 110 + i * step; const u32 colour = selected(i) ? bright : 0x306090; if (i + 1 < count) line(ViewMiddle, y, colour, rows[i], Centred, in_order(MenuLetters)); else write(ViewMiddle, y, colour, OnStack("QUIT GAME"), Centred, in_order(MenuLetters)); }
        font_small();
    }
    line(ViewMiddle, fe::quit_row() > 4 ? 212 : 208, Grey, 0x25a);
    model(r32(MainMenuFile), 0x20002cc, Near, 256, 50); room(r32(MainMenuFile), 0x200020e);      // the game's name; sea and pattern
}
void options_draw() {
    font_board(); board_title(0x15d);
#ifdef ATLANTIS_EU
    line(Board, 90, board_colour(0), 0x163); line(Board, 120, board_colour(1), 0x164); line(Board, 150, board_colour(2), 0x2dd);
#else
    line(Board, 100, board_colour(0), 0x163); line(Board, 135, board_colour(1), 0x164);
#endif
    two_buttons(Select); room();
}
void controller_draw() {
    font_board(); board_title(0x1ee);
    line(Board, 80, board_colour(0), 0x169, Centred, NarrowSpaces); menu_slider(320, 110, -int(r8(SaveBlock + VIBRATION)));
    line(Board, 150, board_colour(1), 0x16d); two_buttons(selected(0) ? Accept : Select); room();
}
void layout_draw() {
    font_board(); const u32 layout = r8(SaveBlock + LAYOUT);
    std::string title = letters(text(0x25b)); if (!title.empty()) title.back() = ' ';       // the letter at its end is drawn on its own
    { const OnStack t(title); write(Board, 48, Yellow, t); }
    if (layout < 3) {
        static constexpr u32 which[6] = {Cross, Circle, Square, Triangle, L1, R1}, does[3][6] = {{0x1e7, 0x1e8, 0x1e9, 0x1ea, 0x1eb, 0x1ec}, {0x1e9, 0x1e7, 0x1ea, 0x1e8, 0x1eb, 0x1ec}, {0x1e8, 0x1e9, 0x1e7, 0x1ec, 0x1eb, 0x1ea}};
        write(428, 48, Yellow, LayoutLetters + layout * 4, AsSet);
        for (int i = 0; i < 6; ++i) button(275, 64 + i * 20, which[i], does[layout][i]);
    }
    if (layout != 0) write(254, 114, Arrow, ArrowLeft); if (layout < 2) write(458, 114, Arrow, ArrowRight);
    two_buttons(Accept); room();
}
void sound_draw() {
    font_board(); board_title(0x1f2);
    line(352, 74, board_colour(0), 0x16e);
    line(Board, 103, board_colour(1), 0x171, Centred, NarrowSpaces); menu_slider(320, 128, r8(SaveBlock + SFX_VOLUME));
    line(Board, 144, board_colour(2), 0x172, Centred, NarrowSpaces); menu_slider(320, 172, r8(SaveBlock + MUSIC_VOLUME));
    two_buttons(Accept);
    const bool stereo = r32(SaveBlock + STEREO) != 0; line(Board, 84, Value, stereo ? 0x16f : 0x170);
    if (selected(0)) write(stereo ? 306 : 406, 84, Pale, stereo ? ArrowLeft : ArrowRight);
    room();
}
void features_draw() {
    font_board(); board_title(0x2cd); const bool open = r8(AllCrystals) != 0; const u32 locked = grey(wave() / 2 + 0x60);
    line(Board, 80, board_colour(0), 0x2ce); line(Board, 108, board_colour(1), 0x165);
    line(Board, 136, open ? board_colour(2) : selected(2) ? locked : Locked, 0x2cf); line(Board, 164, open ? board_colour(3) : selected(3) ? locked : Locked, 0x2d0);
    two_buttons(Select); room(r32(FeaturesFile), 0x20002e9);
}
void features_note_draw() {
    font_board(); board_title(0x2cd); font_board_small();
    for (int i = 0; i < 5; ++i) line(Board, 80 + i * 16, White, 0x2d1u + u32(i));
    room(r32(FeaturesFile), 0x20002e9);
}
#ifdef ATLANTIS_EU
void screen_adjust_draw() {
    font_board(); board_title(0x2dd); font_board_small();
    for (int i = 0; i < 4; ++i) line(Board, 80 + i * 16, White, 0x2deu + u32(i));
    button(255, 165, Square, 0x2dc); two_buttons(Accept); room();
}
#endif
void not_cleared() { w8(View + VIEW_FLAGS, r8(View + VIEW_FLAGS) & 0xfe); }            // the picture covers everything
void logo_draw(int number) {
    const u32 file = r32(LogoFile); if (!file || word(file + 4) >= 0 || !to::bank_is_loaded(file, 0x8000000u + u32(number))) return;
    call(icon_draw_model, View, 256, 120 + Low, Background, r32(LogoFile), 0x20002c3u + u32(number), Dim, 0); if (number == 3) not_cleared();       // not model(): names on black have no sides to go on
}

// ---- The lists and viewers
void movie_list_draw() {
    font_board(); line(352, 43, ViewColour, 0x165); font_board_small();
    const s32 now = word(word(Part) ? Shown : Item); const u32 movie = Movies + u32(now) * MOVIE_BYTES, file = r32(MovieFile);
    if (const u32 name = r32(movie + MOVIE_NAME)) write(Board, 150, 0xffa080, to::text_get(name));
    picture(file, now > 0 ? 0x50000b2 : 0x50000fb, 250, 90); picture(file, word(movie + MOVIE_BYTES + MOVIE_ID) != -1 ? 0x50000b3 : 0x50000fc, 444, 90);      // the arrows, pale at the ends
    const bool open = to::movie_unlocked(u32(now)) != 0; const u32 halves = movie + (open ? MOVIE_PICTURE : MOVIE_LOCKED);
    picture(file, r32(halves), 292, 68); picture(file, r32(halves + 4), 356, 68);
    if (open) button(256, 195, Cross, Play); button(368, 195, Triangle, Exit); model(file, 0x2000290);
}

void level_name_draw(s32 level, int y, u32 colour) {
    const u32 name = r32(Levels + u32(level) * LEVEL_BYTES + LEVEL_NAME); if (!name) return;
    const OnStack s(capitals(letters(to::text_get(name)))); write(ViewMiddle, y - Low, colour, s);
}
void leave_question_draw() {
    constexpr int Lower = Low; font_small();            // Europe has it lower still
    line(ViewMiddle, 76 + Lower, 0x80c0c0, 0x2d8); line(ViewMiddle, 94 + Lower, 0x80c0c0, 0x2d9); line(ViewMiddle, 130 + Lower, Grey, 0x2da); line(ViewMiddle, 148 + Lower, Grey, 0x2db);
}
void whole_strip() { const Backdrop also; for (int i = 0; i < 8; ++i) picture(r32(LevelListFile), r32(WholeStrip + u32(i) * 4), i * 64, 172, Strip); }      // a band over the full width
bool is_open(s32 level) { return to::level_reached(u32(level)) != 0; }
void level_pieces(u32 number) {                         // the movie pieces found in this level
    auto piece = [](int i, int right = 0, u32 other = 0) { const u32 p = Pieces + u32(i) * PIECE_BYTES; picture(r32(LevelListFile), other ? other : r32(p + PIECE_PICTURE), word(p + PIECE_X) + right, word(p + PIECE_Y), Strip); };
    for (int i = 0; i < 8; ++i) if (r8(SaveBlock + number + PIECES_FOUND) >> i & 1) { piece(i); if (r32(Pieces + u32(i) * PIECE_BYTES + PIECE_PICTURE) == 0x50000f1) piece(i, 35, 0x50000f2); }     // this one is two pictures
    if (r32(SaveBlock + ALL_PIECES) >> (number & 31) & 1) piece(8);
}
void level_list_draw() {
    if (word(ScreenNow) == LeaveQuestion) { leave_question_draw(); whole_strip(); }
    else {
        constexpr s32 Scrolling = 3, Final = 16; const s32 part = word(Part); s32 now = word(Item); int up = 0;
        const u32 chosen = pulse(0x80, 0x40); font_title(); if (part == Scrolling) { up = word(Timer); now = word(Shown); }
        for (s32 i = now - 4; i < now + 4; ++i) if (i >= 0 && i < word(LevelCount)) {
            u32 colour = Locked; if (is_open(i)) colour = i == now && part == 0 ? chosen : i == word(LevelReached) ? Grey : 0x808020;
            level_name_draw(i, (i - now) * 24 - up + 112 + Low, colour);
        }
        if (is_open(now)) { const s32 number = word(Levels + u32(now) * LEVEL_BYTES + LEVEL_NUMBER); if (number == Final) whole_strip(); else level_pieces(u32(number)); }
        font_small(); line(416, 22, 0xc0c0c0, 0x2d7, OwnWidths, in_order(LevelLetters));
    }
#ifdef ATLANTIS_EU
    if (r32(DoorState) >= DoorsWaiting)                  // not while the closed doors shake
#endif
    model(r32(LevelListFile), 0x20002c7, StripBack);
    model(r32(LevelListFile), 0x2000292);
}

// The cheat's level list: five entries, the selected one in the middle and large
void level_selector_draw() {
    auto small_font = [] { to::text_set_font_by_id(View, 0x1000075, 0x5000068); to::text_set_style(View, 14, 8, 0, 0x106); };
    small_font(); int y = 96;
    for (int i = -2; i < 3; ++i) {
        const s32 level = word(Row) + i;
        if (level >= 0) {
            const u32 name = r32(Levels + u32(level) * LEVEL_BYTES + LEVEL_NAME); if (!name) break;
            const OnStack s(capitals(letters(to::text_get(name))));
            if (i == 0) { font_title(); write(ViewMiddle, y + 8, 0xc0c0c0, s, Centred, in_order(MenuLetters)); } else { small_font(); write(ViewMiddle, y, 0x40c0ff, s, AsSet, in_order(MenuLetters)); }
        }
        y += i == 0 ? 21 : 14;
    }
    font_small(); line(ViewMiddle, 195, Grey, 0x25a); line(ViewMiddle, 211, Grey, 0x28b);
    model(r32(MainMenuFile), 0x20002cc, Near, 256, 50); model(r32(MainMenuFile), 0x200020e);
}

void credits_draw() {                                   // one full picture
#ifdef ATLANTIS_EU
    const u32 file = r32(CreditsFile);
#else
    const u32 file = guest(find_file, 0x100008c);
#endif
    model(file, r32(CreditPictures + (r32(Item) - (word(Part) ? 1 : 0)) * CREDIT_BYTES + CREDIT_MODEL)); not_cleared();
}
void personnel_draw() {                                 // one full picture
    const s32 part = word(Part); if (part != 0 && part != 1 && part != 5) return;
    model(r32(PersonnelFile), r32(People + r32(part == 1 ? Shown : Item) * PERSON_BYTES));
}
constexpr int ArrowsY = at(195, 203);                   // Europe has them lower still
void side_arrows(u32 file, bool left, bool right, bool at_sides = false) {
    if (left) { const Pinned there(at_sides ? int(rec::PinLeft) : pin); picture(file, 0x500013d, 20, ArrowsY); }
    if (right) { const Pinned there(at_sides ? int(rec::PinRight) : pin); picture(file, 0x500013e, 464, ArrowsY); }
}
void concept_art_draw() {
    const u32 file = r32(ArtFile); const s32 now = word(Shown); model(file, r32(Art + u32(now) * ART_BYTES + ART_MODEL));
    side_arrows(file, now > 0, word(Art + u32(now + 1) * ART_BYTES) != -1); picture(file, 0x5000148, 234, ArrowsY);
}
// The viewer always plays move 0x3000040. The moves of the models left over on the disc have no numbers at all: the one shown gets this one.
u32 movement = 0;
void number_movement(u32 file) {
    const u32 data = r32(file + 4); if (!(data >> 31)) return;
    const u32 moves = data + r32(data + 0x20), count = r32(moves); if (!count) return;
    u32 now = count; for (u32 i = 0; i < count; ++i) { const u32 id = r32(moves + 4 + i * 24); if (id == 0x3000040) now = i; else if (id != 0xffffffff) return; }
    if (now == count) movement = 0;                     // just loaded
    movement %= count; if (now == movement) return;
    if (now < count) w32(moves + 4 + now * 24, 0xffffffff);
    w32(moves + 4 + movement * 24, 0x3000040); w32(ViewedFrames, r16(moves + 8 + movement * 24)); w32(ViewedFrame, 0);
}
void model_viewer_draw() {
    const s32 now = word(Viewed); const u32 file = r32(ViewerFile), viewed = ViewedModels + u32(now) * VIEWED_BYTES;
    // Ours: the only page with a real room round it. A wide picture shows more of it; behind the doors its sides turn into those of the other pages.
    const bool wide = sides_filled() && view_side() > 0; if (wide) { world_drawn = true; sides_as = word(DoorState) == DoorsOpen ? 0 : 1 - float(std::clamp<s32>(word(Gap), 0, 150)) / 150; }
    side_arrows(file, now > 0, r32(viewed + VIEWED_BYTES + VIEWED_FILE) != 0, wide);
    font_small(); if (lost_creatures) { write(ViewMiddle, 205, 0x40d0d0, OnStack(lost_creature[now].name)); const Pinned there(wide ? int(rec::PinLeft) : pin); write(20, 38, 0xc0c0c0, OnStack("]^ MOVE"), OwnWidths); } else write(ViewMiddle, 205, 0x40d0d0, to::text_get(r32(viewed + VIEWED_NAME)));
    { const Pinned there(wide ? int(rec::PinLeft) : pin); line(20, 22, 0xc0c0c0, 0x2d6, OwnWidths); } { const Pinned there(wide ? int(rec::PinRight) : pin); line(416, 22, 0xc0c0c0, 0x2d7, OwnWidths); }
    number_movement(r32(ViewedFile)); s32 frame = word(ViewedFrame) + 1; if (frame >= word(ViewedFrames)) frame = 1; w32(ViewedFrame, u32(frame));       // the drawing moves it on
    const s32 y = word(viewed + VIEWED_Y);
    to::icon_setup_camera(28); to::icon_set_position(0, 256, r32(viewed + VIEWED_DISTANCE)); moving_model(r32(ViewedFile), 0x3000040, u32(frame), r32(ViewedParts), 256, at(y, y * 256 / 240)); to::icon_set_position(0, 0, 256);
    to::icon_setup_camera(28); to::icon_set_position(u32(-80), 32, 1536); call(icon_draw_model, View, 256, 120 + Low, Background, file, 0x20002da, Dim, 0); to::icon_set_position(0, 0, 256);
}

// ---- The whole picture of the front end, except what lies behind it
bool has_figure(s32 screen) { return (screen >= Options && screen <= SaveGame) || (screen >= Controller && screen <= MovieList) || screen == Features || screen == FeaturesNote || screen == at(FeaturesNote, ScreenAdjust); }
void menu_draw() {
    if (r8(Starting)) return;
    const s32 screen = word(ScreenNow); const bool start = screen >= Logo1 && screen <= LastLogo; if (!start && screen != EndingFilm && screen != EndingFilmGoes) doors_draw();
    font_title(); if (has_figure(screen)) figure_draw();
    switch (screen) {
    case Logo1: case Logo1Goes: logo_draw(1); break;
    case Logo2: case Logo2Goes: logo_draw(2); break;
    case Logo3: case Logo3Waits: case Logo3Goes: logo_draw(3); break;
    case MainMenu: main_menu_draw(); break;
    case Options: options_draw(); break;
    case LoadGame: case SaveGame: to::save_page_draw(); break;
    case LevelList: case LeaveQuestion: level_list_draw(); break;
    case Personnel: personnel_draw(); break;
    case LevelSelector: level_selector_draw(); break;
    case Controller: controller_draw(); break;
    case Layout: layout_draw(); break;
    case SoundPage: sound_draw(); break;
    case MovieList: movie_list_draw(); break;
    case Credits: credits_draw(); break;
    case ModelViewer: model_viewer_draw(); break;
    case ConceptArt: concept_art_draw(); break;
    case Features: features_draw(); break;
    case FeaturesNote: features_note_draw(); break;
#ifdef ATLANTIS_EU
    case ScreenAdjust: screen_adjust_draw(); break;
#endif
    }
}

template <void (*F)()> u32 plain() { F(); return 0; }
void on(const char* name, u32 usa, u32 eu, Fn fn) { add("fe_pages", name, at(usa, eu), fn, FrontEnd); }
}
}

void next_movement() { using namespace fe_pages; ++movement; }
void add_fe_pages() {
    using namespace fe_pages;
    on("menu_draw", 0x800a0d44, 0x800a139c, plain<menu_draw>);
    on("menu_slider", 0x800a207c, 0x800a28b8, [] { menu_slider(s32(arg(0)), s32(arg(1)), s32(arg(2))); return 0u; });
    on("menu_button", 0x800a21fc, 0x800a2a38, by_table<to::menu_button>);
    on("font_title", 0x800a22dc, 0x800a2b18, plain<font_title>);
    on("font_small", 0x800a2344, 0x800a2b80, plain<font_small>);
    on("font_board", 0x800a23ac, 0x800a2be8, plain<font_board>);
    on("font_board_small", 0x800a2414, 0x800a2c50, plain<font_board_small>);
    on("menu_doors_draw", 0x800a247c, 0x800a2cb8, plain<doors_draw>);
    on("movie_list_draw", 0x800a302c, 0x800a3868, plain<movie_list_draw>);
    on("level_name_draw", 0x800a4ed4, 0x800a5710, [] { level_name_draw(s32(arg(0)), s32(arg(1)), arg(2) & 0xffffff); return 0u; });
    on("level_list_draw", 0x800a4fb4, 0x800a57f0, plain<level_list_draw>);
    on("leave_question_draw", 0x800a5578, 0x800a5de0, plain<leave_question_draw>);
    on("level_selector_draw", 0x800a57f8, 0x800a6060, plain<level_selector_draw>);
    on("credits_draw", 0x800a5d74, 0x800a65c8, plain<credits_draw>);
    on("personnel_draw", 0x800a60ec, 0x800a6938, plain<personnel_draw>);
    on("concept_art_draw", 0x800a63f8, 0x800a6c44, plain<concept_art_draw>);
    on("menu_figure_draw", 0x800a6880, 0x800a70d4, plain<figure_draw>);
    on("model_viewer_draw", 0x800a7338, 0x800a7be4, plain<model_viewer_draw>);
}
}

// For the other files: calls.h.
namespace atl::to {
using namespace fe_pages;
u32 menu_button(u32 a0, u32 a1, u32 a2, u32 a3) { fe_pages::menu_button(s32(a0), s32(a1), a2, a3); return 0u; }
void font_board() { fe_pages::font_board(); }
void font_board_small() { fe_pages::font_board_small(); }
void menu_figure_draw() { figure_draw(); }
void menu_draw() { fe_pages::menu_draw(); }
}
