// The Load Game and Save Game pages, translated exactly from the console's code. Layout of a save, states and names are in fe_save.h; docs/MENUS.md explains the pages.
// The card code runs once a step: it looks after the card (is there one, is it another one), reads the list and every file's icon, and writes a save.
#include "fe_save.h"
#include "calls.h"
#include "draw.h"
#include "maths.h"

namespace atl {
namespace fe_save {
namespace {
constexpr u32 FrontView = at(0x8008a2a4, 0x8008a614), Beat = at(0x800963d8, 0x8009675c), Pressed = at(0x80096a48, 0x80096dc8), LevelNow = at(0x800956ad, 0x80095a1d), SaveStarted = at(0x80095928, 0x80095c98),
              Record = at(0x80098eb8, 0x80099238), FromLevel = Record + 0x11c, Pixels = at(0x80099b38, 0x80099eb8);      // Record: the progress in memory; FromLevel: the player came here from a level and goes back to it
// Shared with the rest of the front end
constexpr u32 Next = at(0x800aae8c, 0x800ab854), Dirs = at(0x800aae94, 0x800ab85c), RoomFile = at(0x800aaeec, 0x800ab8b4), Wait = at(0x800aaf18, 0x800ab8e0), Entered = at(0x800aaf38, 0x800ab900), Moved = at(0x800aaf3c, 0x800ab904),
              Doors = at(0x800aaf60, 0x800ab928), ButtonFile = at(0x800ab50c, 0x800abed4), Screen = at(0x800ab514, 0x800abee0), Row = at(0x800ab518, 0x800abee4);
// The page. The grid is the card's 15 blocks: for each the file that is in it
constexpr u32 IconPictures = at(0x800aa428, 0x800aadd0), Levels = at(0x800aa464, 0x800aae0c), FileBlocks = at(0x800aae50, 0x800ab818), GridUsed = at(0x800aae9c, 0x800ab864), Grid = at(0x800aaea0, 0x800ab868), BlocksUsed = at(0x800aaef4, 0x800ab8bc),
              SaveAtOnce = at(0x800aaf14, 0x800ab8dc), TitleDone = at(0x800aaf24, 0x800ab8ec), PalettePlaces = at(0x800aaf80, 0x800ab948), Scroll = at(0x800ab524, 0x800abef0), Selected = at(0x800ab528, 0x800abef4), IconPlaces = at(0x800ab530, 0x800abef8);
// The card
constexpr u32 Running = at(0x800aaddc, 0x800ab7a4), Entries = at(0x800aade0, 0x800ab7a8), Files = at(0x800aade4, 0x800ab7ac), WideMarks = at(0x800aadec, 0x800ab7b4), Want = at(0x800ab5a8, 0x800abf70), FileNow = Want + 4, StateNow = Want + 8,
              OursFound = Want + 0x0c, Timer = Want + 0x10, MustStop = Want + 0x14, ShownNow = Want + 0x18, FilesFound = Want + 0x1c, Broken = Want + 0x20;      // FilesFound: -1 not known; Broken: one for each file
constexpr u32 TitleAndLetter = at(0x8009e678, 0x8009ea88), BrokenSave = at(0x8009e684, 0x8009ea94), JustText = at(0x8009e704, 0x8009eb14), AnyFile = at(0x8009e714, 0x8009eb24), JustName = at(0x8009e718, 0x8009eb28), DiscNumber = at(0x8009e784, 0x8009eb94);
// What the figure beside the board says
constexpr u32 SayLoad = at(0x800aa934, 0x800ab2fc), SaySave = at(0x800aa940, 0x800ab308), SaySaveInLevel = at(0x800aa94c, 0x800ab314), SayDone = at(0x800aa964, 0x800ab32c), SayGoodbye = at(0x800aa994, 0x800ab35c);

constexpr u32 sfx_play = at(0x8002869c, 0x800287c0), text_get = at(0x80029518, 0x8002963c), checkpoint_restore_progress = at(0x800397a0, 0x800399e0), texture_vram_rect = at(0x8004430c, 0x800444cc), draw_sprite_2d = at(0x80050300, 0x800504c0),
              text_print = at(0x80051a34, 0x80051c04), icon_draw_model = at(0x8005ae84, 0x8005b134), fade_music = at(0x80066814, 0x80066aec), DrawSync = at(0x8006be28, 0x8006c124), LoadImage = at(0x8006c03c, 0x8006c338),
              console_letter = at(0x8006fd88, 0x80070084), sprintf_ = at(0x8007c764, 0x8007ca90);
constexpr u32 MemCardExist = at(0x80080c1c, 0x80080f48), MemCardAccept = at(0x80080fa0, 0x800812cc), MemCardOpen = at(0x800812b0, 0x800815dc), MemCardClose = at(0x80081438, 0x80081764), MemCardReadData = at(0x8008147c, 0x800817a8),
              MemCardWriteData = at(0x800816e4, 0x80081a10), MemCardGetDirentry = at(0x80081948, 0x80081c74), MemCardSync = at(0x80081bb8, 0x80081ee4), MemCardCreateFile = at(0x80081cd4, 0x80082000), MemCardFormat = at(0x80081dd0, 0x800820fc),
              MemCardDeleteFile = at(0x8008343c, 0x80083768);
constexpr u32 menu_button = at(0x800a21fc, 0x800a2a38), font_board = at(0x800a23ac, 0x800a2be8), font_board_small = at(0x800a2414, 0x800a2c50), menu_say = at(0x800a6b3c, 0x800a7390);

enum CardWork : u32 { Exist = 1, Accept = 2 };          // what MemCardSync says is finished, and how it went
enum CardResult : u32 { Fine, Missing, Invalid, Changed, Unformatted };
enum Screens : u32 { MainMenu = 0xd, SaveScreen = 0x10, LevelList = 0x11, BackToLevel = 0x17 };
enum Buttons : u32 { Triangle = 0x1000, Cross = 0x4000, Square = 0x8000, Right = 0x20, Left = 0x80 };
enum Pictures : u32 { CrossButton = 0x5000069, TriangleButton = 0x500006a, SquareButton = 0x500006c, Frame = 0x5000081, UnknownFile = 0x50000cc, TitlePieces = 0x50000f3, CardFree = 0x50000f4, CardFull = 0x50000f9, CardFullRight = 0x50000fa };
constexpr u32 Text = 0x9000000, Grey = 0xff808080, Black = 0xff000000, White = 0xffffff, Yellowish = 0xffa080; constexpr s32 Lower = at(0, 8);     // Europe's picture is taller

s32 word(u32 a) { return s32(r32(a)); }
bool saving() { return r32(Screen) == SaveScreen; }
u32 entry(s32 i) { return r32(Entries) + u32(i) * ENTRY_BYTES; }
u32 file(s32 i) { return r32(Files) + u32(i) * FILE_BYTES; }
s32 blocks(s32 i) { return word(entry(i) + SIZE) >> BLOCK_SHIFT; }

struct Block { u32 a, n; explicit Block(u32 bytes) : n(bytes) { a = cpu->gpr[29] -= n; } ~Block() { cpu->gpr[29] += n; } Block(const Block&) = delete; operator u32() const { return a; } };     // on the game's stack
template <class... More> u32 call(u32 fn, u32 a, u32 b, u32 c, u32 d, More... more) {       // more than four arguments: the rest goes on the stack, where guest() will leave it
    const u32 rest[] = {u32(more)...}; Block room(0x40); u32 to = cpu->gpr[29] - 0x20 + 0x10; for (u32 v : rest) { w32(to, v); to += 4; } return guest(fn, a, b, c, d);
}
enum Sounds : u32 { Accepted = 0x709, WentBack = 0x70a };
void sound(u32 id) { call(sfx_play, id, 0, 255, 0x2000, 0x8000); }
void say(u32 lines) { to::menu_say(0, lines); }

// ---------- drawing: all of it goes through these
void picture(s32 x, s32 y, s32 depth, u32 in, u32 id, s32 piece = 0, u32 wide = 0x100, u32 colour = Grey) { call(draw_sprite_2d, FrontView, u32(x), u32(y + Lower), u32(depth), in, id, piece, wide, 0x100, colour); }
void model(s32 x, s32 y, s32 depth, u32 id) { call(icon_draw_model, FrontView, u32(x), u32(y + Lower), u32(depth), r32(RoomFile), id, 0xff404040, 0); }
void line(s32 y, u32 how, u32 letters) { call(text_print, FrontView, 0x1000164, 0x2000000 | u32(y + Lower), how, 0x4000006, letters); }     // on the middle of the board
void line_of(s32 y, u32 id) { line(y, 0x6000000 | White, to::text_get(Text | id)); }
void button(s32 y, u32 which, u32 id) { to::menu_button(0x110, u32(y), which, Text | id); }

// ---------- names, titles and checksums
u32 sum(u32 from, u32 bytes) {
    if (!bytes) return 0;
    u32 crc = 0xffff;
    for (; bytes; --bytes, ++from) { u32 b = r8(from); for (int i = 0; i < 8; ++i, b >>= 1) crc = (crc ^ b) & 1 ? crc >> 1 ^ 0x8408 : crc >> 1; }
    crc = ~crc; return (crc << 8 | (crc >> 8 & 0xff)) & 0xffff;
}
void put_sum(u32 from, u32 bytes, u32 to) { const u32 s = sum(from, bytes); w8(to, s); w8(to + 1, s >> 8); }
bool sum_right(u32 from, u32 bytes, u32 at_) { return sum(from, bytes) == (u32(r8(at_ + 1)) << 8 | r8(at_)); }

s32 letter_of(s32 i) {                                  // the letter follows the disc's number; whatever is there counts
    for (u32 mine = DiscNumber, name = entry(i);; ++mine, ++name) { if (!r8(mine)) return s8(r8(name)) - 0x40; if (r8(mine) != r8(name)) return 0; }
}
s32 free_letter() {                                     // 0 for A
    bool used[26] = {};
    for (s32 i = 0; i < word(FilesFound); ++i) { const s32 l = letter_of(i); if (l >= 1 && l <= 26) used[l - 1] = true; }      // a name can have something else there: the original then wrote past its list
    s32 n = 0; while (n < 26 && used[n]) ++n; return n;
}
void make_name(u32 to) {
    for (u32 from = DiscNumber; r8(from); ++from) w8(to++, r8(from));
    w8(to++, u32(free_letter() + 'A'));
    for (int i = 0; i < 5; ++i) w8(to++, u32(s32(math::gameplay_random()) % 26 + 'A'));
    w8(to, 0);
}
void wide_letter(u32 letter, u32 to) {                  // the console's card screen has Japanese letters of two bytes: Shift-JIS
    const u8 c = u8(letter);
    auto put = [&](u32 first, u32 second) { w8(to, first); w8(to + 1, second); };
    put(0x81, 0x40);                                    // a space, also for what isn't known
    if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) return put(0x82, c + 0x1fu);
    if (c >= 'a' && c <= 'z') return put(0x82, c + 0x20u);
    u32 mark = WideMarks; while (r8(mark) && r8(mark) != c) mark += 3;
    if (r8(mark) == c) put(r8(mark + 1), r8(mark + 2));
}
void wide_title(u32 from, u32 to, u32 letter) {         // # stands for the save's letter
    for (s32 i = 0; i < TITLE_LETTERS; ++i) wide_letter(' ', to + u32(i) * 2);
    if (!u8(letter)) letter = u32(free_letter() + 'A');
    for (s32 i = 0; i < TITLE_LETTERS && r8(from); ++i, ++from, to += 2) wide_letter(r8(from) == '#' ? letter : r8(from), to);
}

// A level's row: its number, the text with its name, the text for a save's title
u32 level_row(u32 level) { for (u32 row = Levels; r32(row + 4); row += 12) if (r32(row) == level) return row; return 0; }
s32 level_name(u32 level) { const u32 row = level_row(level); return row ? word(row + 4) : level == 16 ? s32(Text | 0x1f4) : -1; }
s32 level_title(u32 level) { const u32 row = level_row(level); return row ? word(row + 8) : -1; }
void make_title(u32 progress, u32 to) {
    const s32 id = level_title(r16(progress + LEVEL)); guest(sprintf_, to, JustText, to::text_get(id != -1 ? u32(id) : Text | 0x248));
}

// ---------- the files on the card
bool broken(s32 i) { return r32(Broken + u32(i) * 4) != 0; }
s32 good_letter(s32 i) { return broken(i) ? 0 : letter_of(i); }                              // 0: not ours, or it can't be loaded
bool is_broken(s32 i) {
    const u32 f = file(i), kind = r8(f + KIND) - 0x11u; const s32 size = s8(r8(f + BLOCKS));
    if (r8(f) != 'S' || r8(f + 1) != 'C' || kind > 2 || !size || size > CARD_BLOCKS) return true;
    return letter_of(i) && !sum_right(f + PROGRESS, PROGRESS_BYTES, f + CHECKSUM);           // of others only the header was read
}
u32 progress_of(s32 i) { return good_letter(i) ? file(i) + PROGRESS : 0; }
s32 first_block(s32 i) { s32 n = 0; for (s32 k = 0; k < i; ++k) n += blocks(k); return n; }
bool card_full() { return first_block(word(FilesFound)) >= CARD_BLOCKS; }
void count_ours() { w32(OursFound, 0); for (s32 i = 0; i < word(FilesFound); ++i) if (letter_of(i)) w32(OursFound, r32(OursFound) + 1); }

void clear_grid() {
    w32(GridUsed, 0); w32(Selected, 0); w32(BlocksUsed, 0);
    for (u32 i = 0; i < u32(CARD_BLOCKS); ++i) { w32(Grid + i * 4, 0xffffffff); w32(FileBlocks + i * 4, 1); }
}
void add_icon(s32 i, s32 size, u32 palette, u32 pixels) {   // the save's own icon takes the place of a picture of the menu's
    const u32 palette_place = PalettePlaces + u32(i) * 8, place = IconPlaces + u32(i) * 8;
    if (!to::texture_vram_rect(r32(ButtonFile), r32(IconPictures + u32(i) * 4), 0, place, palette_place)) return;
    to::LoadImage(palette_place, palette); to::LoadImage(place, pixels); to::DrawSync();
    const s32 used = word(GridUsed);
    for (s32 k = used; k < used + size; ++k) w32(Grid + u32(k) * 4, u32(i));
    w32(FileBlocks + u32(i) * 4, u32(size)); w32(GridUsed, u32(used + size)); w32(BlocksUsed, r32(BlocksUsed) + u32(size));
}

// ---------- the card code
void rescan() { w32(FilesFound, 0xffffffff); w32(StateNow, List); w32(ShownNow, Ready); w32(Want, Nothing); }
bool want_list() { if (word(ShownNow) != Ready || r32(Want)) return false; w32(Want, WantList); return true; }
void want_write(s32 over, u32 progress, s32 bytes, u32 title) {     // over: the file to replace, or one more than there are
    if (r32(Want)) return;
    w32(FileNow, u32(over)); w32(Want, WantWrite);
    u32 l = over < word(FilesFound) ? u32(letter_of(over)) & 0xff : 0; if (l) l += 0x40;
    const u32 to = r32(Files) + NEW_SAVE;               // its header, with the icon, is there already
    for (u32 i = HEADER_BYTES; i < FILE_BYTES; ++i) w8(to + i, 0);
    wide_title(title, to + TITLE, l);
    for (s32 i = 0; i < bytes; ++i) w8(to + PROGRESS + u32(i), r8(progress + u32(i)));
    put_sum(to + PROGRESS, u32(bytes), to + PROGRESS + u32(bytes));
}
void overwrite() { if (word(ShownNow) == MayOverwrite) { w32(StateNow, Delete); w32(Timer, 5); } }
void keep_it() { if (word(ShownNow) == MayOverwrite) { w32(ShownNow, Ready); w32(StateNow, Idle); } }

void card_changed(u32 work, u32 result) {               // the library has looked at the card
    switch (result) {
    case Fine:
        if (work == Accept) w32(ShownNow, Ready);
        else if (word(FilesFound) == -1 && word(ShownNow) != NotFormatted) { if (word(ShownNow) == Unknown) w32(StateNow, Accepting); else rescan(); }
        break;
    case Missing: w32(ShownNow, NoCard); w32(FilesFound, 0xffffffff); clear_grid(); break;
    case Invalid: w32(ShownNow, BadCard); w32(FilesFound, 0xffffffff); break;
    case Changed:
        w32(FilesFound, 0xffffffff);
        if (work == Exist) { w32(ShownNow, NewCard); w32(StateNow, Accepting); } else { w32(ShownNow, Ready); want_list(); }
        break;
    case Unformatted: w32(ShownNow, NotFormatted); w32(FilesFound, 0xffffffff); break;
    }
}
bool still_waiting() { const s32 t = word(Timer); if (t <= 0) return false; w32(Timer, u32(t - 1)); return true; }
void list_done() { w32(ShownNow, Ready); w32(StateNow, Idle); w32(Want, Nothing); }
void list_failed() { w32(StateNow, Idle); w32(FilesFound, 0xffffffff); }

void write_save(u32 name) {
    const s32 i = word(FileNow);
    if (i < word(FilesFound) && letter_of(i)) guest(sprintf_, name, JustName, entry(i)); else make_name(name);
    if (!to::MemCardCreateFile(0, name, 1) && !to::MemCardOpen(0, name)) {
        if (guest(MemCardWriteData, r32(Files) + NEW_SAVE, 0, FILE_BYTES)) { w32(StateNow, Written); return; }
        to::MemCardClose();
    }
    w32(StateNow, Fail10);
}
void update_card() {
    Block own(0x30); const u32 name = own, work = own + 0x20, result = own + 0x24, found = own + 0x28;
    const s32 finished = s32(guest(MemCardSync, 1, work, result));     // 0 still busy, 1 done, -1 nothing to do
    if (finished == 1 && r32(work) - 1 < 2 && word(StateNow) != Delete) { w32(StateNow, Idle); card_changed(r32(work), r32(result)); }

    const s32 state = word(StateNow);
    if (r32(MustStop)) switch (state) { case Idle: case Watching: case Checking: case Checking2: case Format: case List: case OpenFile: case MayWrite: w32(StateNow, Stop); return; }
    switch (state) {
    case Idle: w32(Timer, 10); w32(StateNow, Watching); break;
    case Watching:
        if (!still_waiting() && finished) { to::MemCardExist(0); w32(StateNow, Checking); break; }
        if (!r32(Want)) break;
        switch (word(Want)) { case WantFormat: w32(StateNow, Format); break; case WantList: w32(StateNow, List); break; case WantWrite: w32(StateNow, MayWrite); break; }
        w32(Timer, 5); w32(Want, Nothing);
        break;
    case Accepting: if (finished) { to::MemCardAccept(0); w32(StateNow, Checking); } break;
    case Format:
        w32(ShownNow, Formatting); if (still_waiting()) break;
        w32(StateNow, to::MemCardFormat(0) ? Fail11 : Accepting); w32(Want, Nothing);
        break;
    case List:
        clear_grid(); w32(ShownNow, Reading); if (still_waiting()) break;
        w32(found, 0xffffffff);                         // not known, so the list is asked for again: the library leaves it alone when the card can't be read, and the original then used what lay on its stack
        call(MemCardGetDirentry, 0, AnyFile, r32(Entries), found, 0, CARD_BLOCKS); w32(FilesFound, r32(found)); count_ours();
        if (!r32(FilesFound)) list_done(); else { w32(FileNow, 0); w32(StateNow, OpenFile); }
        break;
    case OpenFile: {
        const s32 i = word(FileNow);
        if (i >= word(FilesFound)) { list_done(); break; }
        if (to::MemCardOpen(0, entry(i))) { list_failed(); break; }
        if (guest(MemCardReadData, file(i), 0, letter_of(i) ? FILE_BYTES : HEADER_BYTES)) { w32(StateNow, ReadFile); break; }
        list_failed(); to::MemCardClose();
        break;
    }
    case ReadFile: {
        if (finished != 1) break;
        if (r32(result)) { list_failed(); w32(Want, Nothing); }
        else {
            const s32 i = word(FileNow); add_icon(i, blocks(i), file(i) + ICON_PALETTE, file(i) + ICON);
            const bool bad = is_broken(i); w32(StateNow, OpenFile); w32(Broken + u32(i) * 4, bad); w32(FileNow, u32(i + 1));
        }
        to::MemCardClose();
        break;
    }
    case MayWrite: if (word(FileNow) < word(FilesFound)) { w32(ShownNow, MayOverwrite); w32(StateNow, Idle); } else w32(StateNow, Delete); break;
    case Delete: {
        w32(ShownNow, Writing); if (still_waiting()) break;
        const s32 i = word(FileNow); w32(StateNow, i < word(FilesFound) && to::MemCardDeleteFile(0, entry(i)) ? Fail10 : Write);
        break;
    }
    case Write: write_save(name); break;
    case Written:
        if (finished != 1) break;
        to::MemCardClose(); if (r32(result)) w32(ShownNow, 0x10);     // meant to show a fault, but the next line takes it back
        rescan();
        break;
    case Stop: w32(Timer, 20); w32(StateNow, Stopped); break;
    case Stopped: still_waiting(); break;
    case Fail9: case Fail10: case Fail11: w32(ShownNow, u32(Fault9 + state - Fail9)); w32(StateNow, ShowFault); w32(Timer, 90); break;
    case ShowFault: w32(Timer, r32(Timer) - 1); if (word(Timer) <= 0) w32(StateNow, Idle); break;
    }
}

// ---------- the pages' input
void move_selection(s32 by) { w32(Selected, u32(word(Selected) + by)); w8(TitleDone, 0); w32(Moved, 1); }
bool triangle() { if (!(r32(Pressed) & Triangle)) return false; sound(WentBack); return true; }
bool choose_file() {                                    // the list is there. True: a save was loaded
    const s32 count = word(FilesFound); if (!(saving() || r32(OursFound)) || count == -1) return false;
    if (r32(Dirs) & Left && word(Selected) > 0) move_selection(-1);
    const s32 now = word(Selected);
    if (saving()) {
        if (r32(Dirs) & Right && (now < count - 1 || (now == count - 1 && word(BlocksUsed) < CARD_BLOCKS))) move_selection(1);     // one further is a new save
        if (!(r32(Pressed) & Cross) && r8(SaveAtOnce) != 1) return false;
        w32(SaveStarted, 1); sound(Accepted);
        Block title(0x28); make_title(Record, title); want_write(word(Selected), Record, PROGRESS_BYTES, title);
        if (r8(SaveAtOnce)) w8(SaveAtOnce, 2);
        say(SayDone); return false;
    }
    if (word(OursFound) < 1) return false;
    if (r32(Dirs) & Right && now < count - 1) move_selection(1);
    if (!(r32(Pressed) & Cross)) return false;
    const u32 progress = progress_of(word(Selected));
    if (!progress || level_name(r16(progress + LEVEL)) == -1) return false;
    move(Record, progress, PROGRESS_BYTES);
    sound(Accepted); to::checkpoint_restore_progress(); say(SayDone); return true;
}
void update_page() {
    bool leave = false, loaded = false;
    w32(Moved, 0); w32(Row, 0);
    if (r32(Entered)) { say(!saving() ? SayLoad : r8(FromLevel) ? SaySaveInLevel : SaySave); w32(Entered, 0); }
    switch (word(ShownNow)) {
    case NotFormatted:
        leave = triangle(); w8(SaveAtOnce, 0);
        if (saving() && r32(Pressed) & Cross) { sound(Accepted); w32(Want, WantFormat); }
        break;
    case Formatting: w8(SaveAtOnce, 1); break;          // the player wanted to save: no second question
    case Ready: leave = triangle(); loaded = choose_file(); leave |= loaded; break;
    case Reading: leave = triangle(); break;
    case MayOverwrite:
        if (triangle()) keep_it(); else if (r32(Pressed) & Square) { sound(Accepted); overwrite(); }
        break;
    case Writing: w8(SaveAtOnce, 0); break;
    default: w8(SaveAtOnce, 0); leave = triangle();
    }
    if (!leave) return;
    if (!loaded && r8(LevelNow) != 15) w32(Next, MainMenu);
    else if (!r8(FromLevel)) w32(Next, LevelList);
    else { w32(Next, BackToLevel); to::fade_music(0, 0x80, 0); }
    w32(Doors, 5); w32(Wait, at(150, 125)); say(SayGoodbye);
}

// ---------- the pages
constexpr s32 grid_x(s32 block) { return block % 5 * 41 + 262; }
constexpr s32 grid_y(s32 block) { return block / 5 * 23 + 63; }
void draw_grid() {
    model(356, 95, 0x4fa, 0x20002a1);
    if (saving()) {
        const bool full = card_full(); const u32 f = r32(RoomFile);
        if (full && r32(Beat) & 0x40) { picture(279, 132, 0x2fa, f, CardFull); picture(356, 132, 0x2fa, f, CardFullRight); } else picture(308, 132, 0x2fa, f, CardFree);
    }
    for (s32 i = 0; i < word(GridUsed); ++i) { const s32 f = word(Grid + u32(i) * 4); picture(grid_x(i), grid_y(i), 0x2fa, r32(ButtonFile), broken(f) ? u32(UnknownFile) : r32(IconPictures + u32(f) * 4), 0, 0x180); }
}
void draw_frame(s32 selected, s32 used) {               // blinking, around each block of the file
    if (used <= 0) { if (saving() && r32(Beat) & 4) picture(grid_x(0), grid_y(0), 0x2f8, r32(ButtonFile), Frame, 0, 0x180); return; }
    if (!(r32(Beat) & 4)) return;
    const s32 first = first_block(selected);
    for (s32 i = first; i < first + word(FileBlocks + u32(selected) * 4); ++i) picture(grid_x(i), grid_y(i), 0x2f8, r32(ButtonFile), Frame, 0, 0x180);
}

// The title of another game's save, in the letters of the console's own memory: 32 pictures of 16 x 15 points
void draw_title_letters(u32 title) {
    Block places(0x10); const u32 place = places, palette_place = places + 8; w32(place + 4, 0);     // no picture there: nothing is sent. The original sent it wherever its stack happened to say
    for (u32 i = 0; i < u32(TITLE_LETTERS); ++i, title += 2) {
        to::texture_vram_rect(r32(RoomFile), TitlePieces, i, place, palette_place);
        const u32 code = r16(title), rows = guest(console_letter, (code & 0xff) << 8 | code >> 8);
        u8 out[256] = {}; u8* to = out;
        if (rows != 0xffffffff) for (u32 y = 0; y < 15; ++y) {
            const u32 row = r16(rows + y * 2);          // the left half in the low byte, each half from its highest bit down; two points a byte
            for (int half : {7, 15}) for (int b = half; b > half - 8; b -= 2) *to++ = u8((row >> b & 1) | (row >> (b - 1) & 1) << 4);
        }
        copy_in(Pixels, out, sizeof out);
        to::LoadImage(place, Pixels); to::DrawSync();
    }
}
void draw_other_title() {                               // it slides through a window of 13 letters
    constexpr s32 Still = at(-90, -75);
    if (!r8(TitleDone)) { draw_title_letters(file(word(Selected)) + TITLE); w8(TitleDone, 1); w32(Scroll, u32(Still)); }
    for (s32 i = 0; i < 13; ++i) {
        const s32 gone = word(Scroll), piece = gone < 1 ? i : (i + (gone >> 2)) % 32;
        picture(254 + i * 16, 150, 0x2fa, r32(RoomFile), TitlePieces, piece); picture(255 + i * 16, 151, 0x2fa, r32(RoomFile), TitlePieces, piece, 0x100, Black);
    }
    w32(Scroll, r32(Scroll) + 1); if (word(Scroll) >> 2 > 32) w32(Scroll, u32(Still));
}
bool draw_our_title(s32 l) {                            // its letter and level. False: it is broken
    const s32 i = word(Selected); const u32 progress = progress_of(i); const s32 name = progress ? level_name(r16(progress + LEVEL)) : -1;
    line(144, 0x6000000 | Yellowish, to::text_get(Text | 0x27a));
    Block words(0x38);
    if (name == -1) guest(sprintf_, words, BrokenSave); else { const u32 letters = to::text_get(u32(name)); guest(sprintf_, words, TitleAndLetter, u32(l + 0x40), letters); }
    line(160, 0x6000000 | Yellowish, words); return name != -1;
}

struct Message { s32 y; u32 first; s32 lines; };        // each line is a text of its own
const Message NoCardText{80, 0x25d, 4}, NewCardText{80, 0x261, 4}, FormatText{80, 0x265, 4}, NotFormattedText{64, 0x269, 7}, FormattingText{80, 0x270, 6},
              NoneOursText{72, 0x291, 7}, EmptyText{64, 0x27b, 7}, OverwriteText{80, 0x28c, 3}, WritingText{80, 0x282, 6};
enum Action { NoAction, LoadIt, SaveIt, SaveOver, YesOverwrite, FormatCard };                // texts 0x182 to 0x186
enum Exit { NoExit, NoKeep, Leave };                    // texts 0x180 and 0x181

void draw_page() {
    const Message* message = nullptr; Action action = NoAction; Exit exit = NoExit;
    to::font_board(); line(40, 0x5001010, to::text_get(Text | (saving() ? 0x15f : 0x15e))); to::font_board_small();
    switch (word(ShownNow)) {
    case NoCard: message = &NoCardText; exit = Leave; w8(TitleDone, 0); break;
    case NewCard: message = &NewCardText; exit = Leave; w8(TitleDone, 0); break;
    case NotFormatted: if (saving()) { message = &FormatText; action = FormatCard; } else message = &NotFormattedText; exit = Leave; w8(TitleDone, 0); break;
    case Formatting: message = &FormattingText; w8(TitleDone, 0); break;
    case BadCard: line_of(96, 0x174); line_of(112, 0x178); exit = Leave; w8(TitleDone, 0); break;
    case Ready: {
        if (r8(SaveAtOnce)) break;
        const s32 count = word(FilesFound); bool bad = false; exit = Leave;
        if (count > 0 && (saving() || word(OursFound) > 0) && word(Selected) < count) { if (const s32 l = letter_of(word(Selected))) bad = !draw_our_title(l); else draw_other_title(); }
        if (saving()) { if (count == -1) break; action = word(Selected) < count ? SaveOver : SaveIt; }
        else {
            if (count < 1) { if (!count) message = &EmptyText; break; }
            if (word(OursFound) < 1) { message = &NoneOursText; break; }
            if (good_letter(word(Selected)) && !bad) action = LoadIt;
        }
        draw_grid(); draw_frame(word(Selected), word(GridUsed));
        break;
    }
    case Reading:
        w8(TitleDone, 0); exit = Leave;
        if (!saving() && word(FilesFound) > 0 && !r32(OursFound)) message = &NoneOursText;
        else if (word(FilesFound) >= 0 && !r8(SaveAtOnce)) draw_grid();
        break;
    case MayOverwrite: message = &OverwriteText; action = YesOverwrite; exit = NoKeep; break;
    case Writing: message = &WritingText; w8(SaveAtOnce, 0); break;
    case Fault9: line_of(112, 0x288); break;
    case Fault10: w32(SaveStarted, 0); w8(SaveAtOnce, 0); line_of(112, 0x289); break;
    case Fault11: w8(SaveAtOnce, 0); line_of(112, 0x28a); break;
    }
    if (message) for (s32 i = 0; i < message->lines; ++i) line_of(message->y + i * 16, message->first + u32(i));
    if (exit) button(197, TriangleButton, exit == NoKeep ? 0x180 : 0x181);
    if (action) button(179, action == YesOverwrite ? SquareButton : CrossButton, 0x181u + action);
    { const Backdrop here; model(256, 120, 0x500, 0x2000224); }                 // the room, with the board
}

template <void (*F)()> u32 plain() { F(); return 0; }
void on(const char* name, u32 usa, u32 eu, Fn fn) { add("fe_save", name, at(usa, eu), fn, FrontEnd); }
}

u32 checksum(u32 from, u32 bytes) { return sum(from, bytes); }
s32 letter(s32 i) { return letter_of(i); }
}

void add_fe_save() {
    using namespace fe_save;
    on("save_grid_clear", 0x800a25e4, 0x800a2e20, plain<clear_grid>);
    on("save_grid_draw", 0x800a263c, 0x800a2e78, plain<draw_grid>);
    // Two entries that begin by loading one number and go on in the function behind them, which gets it as its result register
    on("save_frame_draw", 0x800a28b8, 0x800a30f4, [] { draw_frame(s32(arg(0)), word(GridUsed)); return 0u; });
    on("save_frame_draw_body", 0x800a28c0, 0x800a30fc, [] { draw_frame(s32(arg(0)), s32(cpu->gpr[2])); return 0u; });
    on("save_icon_add", 0x800a2a68, 0x800a32a4, [] { add_icon(s32(arg(0)), s32(arg(1)), arg(2), arg(3)); return 0u; });
    on("save_page_update", 0x800a3390, 0x800a3bcc, plain<update_page>);
    on("save_page_draw", 0x800a3970, 0x800a41ac, plain<draw_page>);
    on("save_level_name", 0x800a6a8c, 0x800a72e0, [] { return u32(level_name(arg(0))); });
    on("save_level_title", 0x800a6aec, 0x800a7340, [] { return u32(level_title(arg(0))); });
    on("save_title_make", 0x800a6c7c, 0x800a7528, [] { make_title(arg(0), arg(1)); return 0u; });
    on("save_title_letters", 0x800a6d54, 0x800a7600, [] { draw_title_letters(arg(0)); return 0u; });
    on("card_update", 0x800a77c4, 0x800a8094, by_table<to::card_update>);
    on("card_update_body", 0x800a77cc, 0x800a809c, [] { if (cpu->gpr[2]) update_card(); return 0u; });
    on("card_stop", 0x800a8008, 0x800a88d8, by_table<to::card_stop>);
    on("card_stopped", 0x800a8018, 0x800a88e8, by_table<to::card_stopped>);
    on("card_rescan", 0x800a8048, 0x800a8918, plain<rescan>);
    on("card_shown", 0x800a8074, 0x800a8944, [] { return r32(ShownNow); });
    on("card_want_format", 0x800a8084, 0x800a8954, [] { w32(Want, WantFormat); return 0u; });
    on("card_want_list", 0x800a8094, 0x800a8964, [] { return u32(want_list()); });
    on("card_full", 0x800a80cc, 0x800a899c, [] { return u32(card_full()); });
    on("card_count_ours", 0x800a811c, 0x800a89ec, plain<count_ours>);
    on("save_good_letter", 0x800a81a0, 0x800a8a70, [] { return u32(good_letter(s32(arg(0)))); });
    on("save_letter", 0x800a81d4, 0x800a8aa4, [] { return u32(letter_of(s32(arg(0)))); });
    on("save_broken", 0x800a8288, 0x800a8b58, [] { return r32(Broken + arg(0) * 4); });
    on("save_check", 0x800a82a4, 0x800a8b74, [] { return u32(is_broken(s32(arg(0)))); });
    on("save_title", 0x800a8364, 0x800a8c34, [] { return file(s32(arg(0))) + TITLE; });
    on("save_progress", 0x800a838c, 0x800a8c5c, [] { return progress_of(s32(arg(0))); });
    on("save_first_block", 0x800a83e0, 0x800a8cb0, [] { return u32(first_block(s32(arg(0)))); });
    on("card_want_write", 0x800a841c, 0x800a8cec, [] { want_write(s32(arg(0)), arg(1), s32(arg(2)), arg(3)); return 0u; });
    on("card_overwrite", 0x800a8520, 0x800a8df0, plain<overwrite>);
    on("card_keep", 0x800a8550, 0x800a8e20, plain<keep_it>);
    on("save_name_make", 0x800a8578, 0x800a8e48, [] { make_name(arg(0)); return 0u; });
    on("save_free_letter", 0x800a86ac, 0x800a8f7c, [] { return u32(free_letter()); });
    on("save_title_widen", 0x800a8774, 0x800a9044, [] { wide_title(arg(0), arg(1), arg(2)); return 0u; });
    on("letter_widen", 0x800a8868, 0x800a9138, [] { wide_letter(arg(0), arg(1)); return 0u; });
    on("checksum_put", 0x800a8974, 0x800a9244, [] { put_sum(arg(0), arg(1), arg(2)); return 0u; });
    on("checksum_right", 0x800a89a4, 0x800a9274, [] { return u32(sum_right(arg(0), arg(1), arg(2))); });
    on("checksum", 0x800a89e0, 0x800a92b0, [] { return sum(arg(0), arg(1)); });
}
}

// For the other files: calls.h.
namespace atl::to {
using namespace fe_save;
u32 card_stop() { w32(MustStop, 1); return 0u; }
u32 card_stopped() { return u32(word(StateNow) == Stopped && !r32(Timer)); }
u32 card_update() { if (r32(Running)) update_card(); return 0u; }
void save_page_update() { update_page(); }
void save_page_draw() { draw_page(); }
}
