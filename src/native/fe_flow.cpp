// The running of the front end, translated exactly from the console's code. Screens and doors are in fe_flow.h, the variables in docs/MENUS.md.
// Code of other parts is called with guest(), in the original's order: it sees the same memory at each call.
#include "fe_flow.h"
#include "calls.h"
#include "journal.h"
#include "controls.h"
#include "../shell/shell.h"
#include <initializer_list>

namespace atl {
namespace fe {
namespace {
// What the front end keeps, in its own block of memory
constexpr u32 Screen = at(0x800ab514, 0x800abee0), Next = at(0x800aae8c, 0x800ab854), Doors = at(0x800aaf60, 0x800ab928), Gap = at(0x800aaf2c, 0x800ab8f4), Wait = at(0x800aaf18, 0x800ab8e0), Shakes = at(0x800aaee4, 0x800ab8ac),
              ShutAlready = at(0x800aaf0c, 0x800ab8d4);       // the doors come from a film or from nothing: they neither shake nor bang
constexpr u32 Row = at(0x800ab518, 0x800abee4), Dirs = at(0x800aae94, 0x800ab85c), DirsHeld = at(0x800aaf78, 0x800ab940), Tick = at(0x800aaf3c, 0x800ab904), Idle = at(0x800aaf1c, 0x800ab8e4), DemoNext = at(0x800aacd9, 0x800ab6a1),
              Entered = at(0x800aaf38, 0x800ab900), Timer = at(0x800aaf00, 0x800ab8c8), Part = at(0x800aaedc, 0x800ab8a4), Item = at(0x800aaee8, 0x800ab8b0), Shown = at(0x800aae90, 0x800ab858), FirstItem = at(0x800aaf20, 0x800ab8e8),
              OldRecord = at(0x800aaff8, 0x800ab9c0), AllCrystals = at(0x800aacd8, 0x800ab6a0), CheatStep = at(0x800ab500, 0x800abec8), CheatTime = at(0x800aaf74, 0x800ab93c), Book = at(0x800aaee0, 0x800ab8a8);
enum Parts : u32 { Ready, Loading, Sliding = 3, PlayingFilm, Settling };
// The files, as entries of the game's directory; one is there when its data has the top bit
constexpr u32 TitleFile = at(0x800aaef0, 0x800ab8b8), RoomFile = at(0x800ab51c, 0x800abee8), CardFile = at(0x800aaeec, 0x800ab8b4), ButtonFile = at(0x800ab50c, 0x800abed4), UnusedFile = at(0x800aaefc, 0x800ab8c4), PersonnelFile = at(0x800aaf30, 0x800ab8f8),
              MovieFile = at(0x800aaf64, 0x800ab92c), LevelListFile = at(0x800aaf5c, 0x800ab924), WhitmoreFile = at(0x800aaf44, 0x800ab90c), MiloFile = at(0x800aaf68, 0x800ab930), LogoFile = at(0x800aaf70, 0x800ab938), ViewerFile = at(0x800aaf08, 0x800ab8d0),
              ArtFile = at(0x800aaf58, 0x800ab920), FeatureFile = at(0x800aaf6c, 0x800ab934), ModelFile = at(0x800aae98, 0x800ab860);
enum Files : u32 { Buttons = 0x1000068, LevelLetters = 0x1000071, Room, Title = 0x1000074, CardThings = 0x100007a, Unused81 = 0x1000081, PersonnelPictures = 0x1000084, MoviePictures, LevelListThings = 0x1000088, Whitmore = 0x100008a,
                   CreditPictures = 0x100008c, Milo, Chalk = 0x1000090, Logos, ViewerRoom = 0x1000093, ArtPictures, FeatureThings };
#ifdef ATLANTIS_EU
constexpr u32 CreditFile = 0x800abedc, SavePictureLoaded = 0x800ab8ec, ProgramOver = 0x80096766;     // ProgramOver: the game's outermost loop ends
#endif
// The model viewer
constexpr u32 Model = at(0x800aaf50, 0x800ab918), ModelBefore = at(0x800aaef8, 0x800ab8c0), ModelCount = at(0x800ab510, 0x800abed8), ModelTurn = at(0x800aaf04, 0x800ab8cc), TurnsAlone = at(0x800aacda, 0x800ab6a2), ModelFrame = at(0x800aaf4c, 0x800ab914), ModelFrames = at(0x800ab508, 0x800abed0);
// The figure beside the board
constexpr u32 Figure = at(0x800aaf10, 0x800ab8d8), FigureMove = at(0x800aaf28, 0x800ab8f0), FigureNext = at(0x800aaf40, 0x800ab908), FigureStill = at(0x800aaf54, 0x800ab91c), FigureFrame = at(0x800aaf48, 0x800ab910), FigureFrames = at(0x800ab504, 0x800abecc),
              RemarkIn = at(0x800ab520, 0x800abeec), FigureMoves = at(0x800aa924, 0x800ab2ec), FigureMoveCounts = at(0x800aa92c, 0x800ab2f4);          // move 0: stands still
// The memory card's: a buffer for a picture, one for a file, and that one's part that starts at a multiple of 16
constexpr u32 CardReady = at(0x800aaddc, 0x800ab7a4), CardPicture = at(0x800aade0, 0x800ab7a8), CardData = at(0x800aade4, 0x800ab7ac), CardMemory = at(0x800aade8, 0x800ab7b0), CardIcon = at(0x800aacdc, 0x800ab6a4), CardState = at(0x800ab5a8, 0x800abf70);
// Tables of the disc's code. Levels: number and two texts. Movies: when they may be seen, picture, ..., number of the film.
constexpr u32 Levels = at(0x800aa464, 0x800aae0c), LEVEL = 12, LevelCount = at(0x800aaf34, 0x800ab8fc), Movies = at(0x800aa548, 0x800aaef0), MOVIE = 32, MOVIE_PICTURE = 4, FILM = 0x1c, People = at(0x800aa748, 0x800ab0f0), PERSON = 12, PERSON_PICTURE = 4, NoPerson = 0x0c,
              CreditList = at(0x800aa7a8, 0x800ab150), ArtList = at(0x800aa828, 0x800ab1f0), PICTURE = 8, Models = at(0x800aaa48, 0x800ab410), MODEL = 16, CheatButtons = at(0x800aa3e8, 0x800aad90), NoPicture = 0xffffffff;
enum MovieRules : u32 { Always = 0xff00, WithAllCrystals, WhenGameWon };
namespace lines {                                       // lists of spoken lines
constexpr u32 First = at(0x800aa958, 0x800ab320), Levels = First, Movies = First + 0x18, MovieLocked = First + 0x24, MiloWaits = First + 0x2c, Options = First + 0x48, WhitmoreWaits = First + 0x50, OptionsDone = First + 0x58, OptionsLeft = First + 0x60, Features = First + 0x6c,
              FeaturesWait = First + 0x74, FeaturesLeft = First + 0x7c;
}
// The rest of the game
constexpr u32 Held = at(0x800969d8, 0x80096d58), Pressed = at(0x80096a48, 0x80096dc8), StickX = at(0x800969c8, 0x80096d48), StickY = StickX + 4, Streaming = at(0x80096948, 0x80096cc8), Cheats = at(0x800966d0, 0x80096a50);
enum PadButtons : u32 { StartButton = 8, Up = 0x10, Right = 0x20, Down = 0x40, Left = 0x80, L1 = 0x400, R1 = 0x800, Triangle = 0x1000, Cross = 0x4000, Square = 0x8000 };       // the first four in Dirs as well
enum CheatBits : u32 { AllLevels = 1, AllMovies = 2, AllFeatures = 4 };
constexpr u32 Starting = at(0x80095c14, 0x80095f84), NextIsNew = Starting + 1, NextMode = Starting + 3, PowerOn = Starting + 8, NoLevelFiles = Starting + 9, Demo = Starting + 11, LevelNow = at(0x800956ad, 0x80095a1d), LevelNext = LevelNow + 1, FilmFirst = LevelNow - 1, Unnamed928 = at(0x80095928, 0x80095c98);
constexpr u32 LoadingMode = 6, FromSaving = 0x0f, FromEnding = 0x10, ViewFlags = at(0x8008a2c4, 0x8008a634), ClearsWindow = 1;       // values of LevelNow: why the front end was loaded
// The part of the game that is saved
constexpr u32 Record = at(0x80098eb8, 0x80099238), RECORD_BYTES = 0x508, LAYOUT = 1, VIBRATION = 2, STEREO = 4, SOUND_VOLUME = 8, MUSIC_VOLUME = 9, SCREEN_X = 0x0a, SCREEN_Y = 0x0b;
constexpr u32 LevelsReached = Record + 0x84, LevelsComplete = Record + 0x88, ChosenLevelNumber = Record + 0x9c, LevelBefore = Record + 0xa0, PiecesFound = Record + 0xa2, SaveAsked = Record + 0x11c, SaveFrom = Record + 0x11e;     // PiecesFound: eight bits for each level

constexpr u32 sfx_play = at(0x8002869c, 0x800287c0), random_gameplay = at(0x800292e0, 0x80029404), find_file = at(0x80043660, 0x80043820), file_load_by_id = at(0x80042a44, 0x80042c04), file_unload_by_id = at(0x80042d68, 0x80042f28), file_unload = at(0x80042d90, 0x80042f50),
              bank_request_by_id = at(0x80042024, 0x800421e4), bank_request = at(0x80042064, 0x80042224), bank_unload = at(0x80042390, 0x80042550), bank_is_loaded = at(0x80044bd0, 0x80044d90), anim_frame_count = at(0x80044640, 0x80044800);
constexpr u32 stream_command = at(0x80066044, 0x8006631c), fade_music = at(0x80066814, 0x80066aec), start_rumble = at(0x800687c4, 0x80068a9c), clear_screen_buffers = at(0x800695b4, 0x800698b0),
              allocate_memory = at(0x80069aac, 0x80069da8), free_memory = at(0x80069c4c, 0x80069f48), join_free_memory = at(0x80069ea4, 0x8006a1a0), start_fade_in = at(0x8006aa4c, 0x8006ad48), start_fade_out = at(0x8006aa84, 0x8006ad80);
constexpr u32 spawn_effect_model = at(0x80025cb4, 0x80025de4), entity_delete = at(0x80040318, 0x800404d8), new_game_progress_reset = at(0x80039608, 0x80039848), load_chosen_level = at(0x80039714, 0x80039954), checkpoint_store_progress = at(0x8003973c, 0x8003997c);
// In this block, but in fe_save

s32 number(u32 a) { return s32(r32(a)); }
s32 byte(u32 a) { return s8(r8(a)); }
bool pressed(u32 button) { return r32(Pressed) & button; }
bool pushed(u32 way) { return r32(Dirs) & way; }
u32 call(u32 fn, std::initializer_list<u32> args) {     // those after the fourth go where guest() will leave them
    u32 first[4] = {}, i = 0; for (u32 a : args) { if (i < 4) first[i] = a; else w32(cpu->gpr[29] - 0x20 + i * 4, a); ++i; }
    return guest(fn, first[0], first[1], first[2], first[3]);
}
enum Sounds : u32 { Moved = 0x708, Accept, Back, NewPicture, DoorsMove = 0x70d, DoorsShut };
void sound(u32 id) { call(sfx_play, {id, 0, 0xff, 0x2000, 0x8000}); }
enum Songs : u32 { MenuSong, CreditSong = 2, FeatureSong };
void music(u32 song, u32 fade = 0) { to::play_music_from_bank(Buttons, song, 0xff, fade, 0); }     // fade: how slowly the song before goes
void music_away() { to::fade_music(0, 0x80, 0); }
s32 random(s32 below) { return s32(to::random_gameplay()) % below; }
bool loaded(u32 entry) { return entry && s32(r32(entry + 4)) < 0; }
bool file_loaded(u32 variable) { return loaded(r32(variable)); }
bool loaded_by_id(u32 file) { return loaded(to::find_file(file)); }
void unload(std::initializer_list<u32> files) { for (u32 f : files) to::file_unload_by_id(f); }
void load(std::initializer_list<u32> files) { for (u32 f : files) to::file_load_by_id(f, 0); }
constexpr u32 get_fade_state = at(0x8006aab4, 0x8006adb0);
void fade_out() { to::start_fade_out(16); }
void fade_in() { to::start_fade_in(16); }
void clear_background(bool on) { w8(ViewFlags, on ? r8(ViewFlags) | ClearsWindow : r8(ViewFlags) & ~ClearsWindow); }       // off while a full picture covers everything
void count_down(u32 timer) { w32(timer, r32(timer) - 1); }

constexpr u32 AtOnce = 0xffffffff, ALine = u32(5 * Second);
void go_to(u32 screen, u32 wait) { w32(Next, screen); w32(Doors, Closing); w32(Wait, wait); }     // wait: how long the figure may still speak before the doors close
void choose_level(u32 row) { w16(ChosenLevelNumber, r16(Levels + row * LEVEL)); }
u32 movie_picture(u32 i) { return r32(Movies + i * MOVIE + MOVIE_PICTURE); }
u32 person_picture(u32 i) { return r32(People + i * PERSON + PERSON_PICTURE); }
u32 credit_picture(u32 i) { return r32(CreditList + i * PICTURE); }
u32 art_picture(u32 i) { return r32(ArtList + i * PICTURE); }
u32 model_file(u32 i) { return r32(Models + i * MODEL); }
void no_rows() { w32(Row, 0); w32(Tick, 0); }
void last_row(s32 last) { if (number(Row) > last) { w32(Row, u32(last)); w32(Tick, 0); } }
void nothing_shown() { w32(Item, 0); w32(Shown, 0); w32(Part, Ready); }
void copy_record() { move(OldRecord, Record, RECORD_BYTES); }     // for Cancel

// Left and right change a byte of the options
void change_option(u32 option, u32 most) {
    if (pushed(Left) && r8(Record + option)) { w8(Record + option, r8(Record + option) - 1u); w32(Tick, 1); }
    if (pushed(Right) && r8(Record + option) < most) { w8(Record + option, r8(Record + option) + 1u); w32(Tick, 1); }
}
void cancel_option(u32 option) { w8(Record + option, r8(OldRecord + option)); }
}

// ---- The figure and its lines
static void say_at(u32 volume, bool interrupt, u32 list) {
    if (!volume || (r16(Streaming) & 1 && !interrupt)) return;
    const u32 count = r16(list); if (count - 1 >= 9) return;
    const u32 line = u32(random(s32(count))); to::stream_command(1, r16(list + 2 + line * 2), 0xff, 0xff);
}
void menu_say(bool interrupt, u32 list) { say_at(r8(Record + SOUND_VOLUME), interrupt, list); }
static void delay_remark() { w32(RemarkIn, u32(random(10 * Second) + 12 * Second)); }
static void figure_measure() {                          // the length of the movement that starts
    const u32 who = r32(Figure), file = r32(who ? MiloFile : WhitmoreFile);
    w32(FigureFrames, to::anim_frame_count(file, r32(r32(FigureMoves + who * 4) + r32(FigureMove) * 4)));
}
static void figure_start(u32 who) {                     // 0 Whitmore, 1 Milo
    w32(FigureMove, 0); w32(Figure, who); w32(FigureNext, 0);
    w32(FigureStill, u32(random(2 * Second) + 3 * Second)); delay_remark();
    w32(FigureFrame, 1); figure_measure();
}
static void figure_update(u32 remark_in) {
    if (remark_in) w32(RemarkIn, remark_in - 1);
    else {
        const u32 screen = r32(Screen);
        menu_say(false, r32(Figure) ? lines::MiloWaits : screen == Features || screen == CrystalNote ? lines::FeaturesWait : lines::WhitmoreWaits); delay_remark();
    }
    if (r32(FigureStill)) count_down(FigureStill);
    else if (!r32(FigureMove) && !r32(FigureNext)) { const s32 r = s32(to::random_gameplay()); w32(FigureNext, u32(r % number(FigureMoveCounts + r32(Figure) * 4) + 1)); }
    // A movement always ends before the next one starts. Standing still goes on until one is chosen.
    w32(FigureFrame, r32(FigureFrame) + 1); if (number(FigureFrame) < number(FigureFrames)) return;
    w32(FigureFrame, 1); if (!r32(FigureMove) && !r32(FigureNext)) return;
    w32(FigureMove, r32(FigureNext)); if (!r32(FigureNext)) w32(FigureStill, u32(random(2 * Second) + 3 * Second));
    w32(FigureNext, 0); figure_measure();
}

// ---- The book that floats before the main menu, an ordinary thing of the game
static void book_add() {
    if (r32(Book)) return;
    constexpr u32 book = 0x4008127, for_ever = 0xffffffff; w32(Book, to::spawn_effect_model(0, 0, 0, Title, book, for_ever, 0));
}
static void book_remove() { if (const u32 book = r32(Book)) { to::entity_delete(book); w32(Book, 0); } }
#ifdef ATLANTIS_EU
// Europe does not draw it while the shut doors shake
constexpr u32 IsDrawn = 0x80;
static void book_hide() { if (const u32 book = r32(Book)) w32(book, r32(book) & ~IsDrawn); }
static void book_show() { if (const u32 book = r32(Book)) w32(book, r32(book) | IsDrawn); }
#endif

// ---- The start
bool asks_to_quit = false; static bool quitting = false;       // see quit_question
static void card_memory_take() {
    constexpr u32 PictureBytes = 0x280, FileBytes = 0x6810, Tag = 0x49, IconPlace = 0x6180;
    w32(CardReady, 0); w32(CardState + 0x18, 0xffffffff); w32(CardState + 8, 0); w32(CardState + 0x10, 10); w32(CardState + 0x1c, 0xffffffff); w32(CardState, 0); w32(CardState + 4, 0); w32(CardState + 0x14, 0);
    if (!r32(CardPicture)) to::allocate_memory(CardPicture, PictureBytes, Tag, 0);
    if (!r32(CardMemory)) to::allocate_memory(CardMemory, FileBytes, Tag, 0);
    w32(CardData, (r32(CardMemory) + 15) & ~15u);
    const u32 icon = r32(CardData) + IconPlace; for (u32 i = 0; i < 0x100; ++i) w8(icon + i, r8(CardIcon + i));
    w32(CardReady, 1);
}
static void card_memory_free() {
    for (u32 block : {CardMemory, CardPicture}) if (const u32 memory = r32(block)) { to::free_memory(memory); guest(join_free_memory); w32(block, 0); }
    w32(CardData, 0); w32(CardReady, 0);
}
static void count_crystals() {                          // the special features need 13 levels with all their crystals
    s32 complete = 0; const bool all = r32(Cheats) & AllFeatures;
    if (!all) for (u32 level = Levels; r32(level); level += LEVEL) complete += number(LevelsComplete) >> (r32(level) & 31) & 1;
    w8(AllCrystals, all || complete >= 13);
}
static void cheat_forget() { w32(CheatStep, 0); }
static void menu_start() {
    card_memory_take();
    constexpr u32 wanted[][2] = {{TitleFile, Title}, {RoomFile, Room}, {CardFile, CardThings}, {ButtonFile, Buttons}, {UnusedFile, Unused81}, {PersonnelFile, PersonnelPictures}, {MovieFile, MoviePictures}, {LevelListFile, LevelListThings}, {WhitmoreFile, Whitmore},
                                 {MiloFile, Milo}, {LogoFile, Logos}, {ViewerFile, ViewerRoom}, {ArtFile, ArtPictures}, {FeatureFile, FeatureThings},
#ifdef ATLANTIS_EU
                                 {CreditFile, CreditPictures},
#endif
    };
    for (auto& [variable, file] : wanted) w32(variable, to::find_file(file));
    asks_to_quit = quitting = false; w8(DemoNext, 1); w32(Idle, u32(30 * Second)); w32(Dirs, 0); w32(DirsHeld, 0); w32(ModelFile, 0); w32(ShutAlready, 1);
    w32(Row, 0); w32(Doors, Closing); w32(Gap, 0); w32(Screen, NoScreen); w32(Wait, AtOnce); w32(Entered, 0); w32(Book, 0);
    w32(LevelCount, 0); while (r32(Levels + r32(LevelCount) * LEVEL)) w32(LevelCount, r32(LevelCount) + 1);
    cheat_forget(); w32(Unnamed928, 0);
    const u32 why = r8(LevelNow);
    if (why == FromSaving) { w32(Next, SaveGame); to::checkpoint_store_progress(); }
    else if (why == FromEnding) w32(Screen, AfterEnding);
    else if (r8(PowerOn)) { to::file_load_by_id(Logos, 1); w32(Screen, Logo1); w8(PowerOn, 0); }
    else { w32(Next, MainMenu); music(MenuSong); }
    copy_record(); count_crystals();
}

// ---- Logos and films
static u32 power_on(u32 screen) {
    constexpr s32 LogoTime = 5 * Second;
    auto bank = [](u32 logo) { return 0x8000000 + logo; };
    auto here = [&](u32 logo) { return to::bank_is_loaded(r32(LogoFile), bank(logo)) != 0; };
    auto request = [&](u32 logo) { to::bank_request(r32(LogoFile), bank(logo), 1); };       // 1: waits for it
    // Ours: cross ends the logo that is up, start all of them. Pressed while one is fading in, it waits for that: turning round halfway would flash.
    static bool skip = false, skip_all = false; const bool logos = screen >= Logo1 && screen <= IntroFilmOver; controls::escape_starts = logos; if (!logos) skip = skip_all = false;
    if (screen == Logo1 || screen == Logo2Shown || screen == Logo3Shown) skip |= pressed(Cross); else skip = false;
    if (logos && screen < IntroFilm) skip_all |= pressed(StartButton);
    // A logo is shown until its time is over, then it fades
    auto show = [&] {
        const bool now = (skip || skip_all) && !to::get_fade_state();
        if (!now && r32(Timer)) { count_down(Timer); if (r32(Timer)) return; }
        w32(Screen, screen + 1); clear_background(false); fade_out(); w32(Timer, u32(now ? 17 : Second)); skip = false;
    };
    auto go_on = [&](u32 to) { if (skip_all) { to::file_unload(r32(LogoFile)); to = IntroFilm; } w32(Screen, to); };
    auto over = [&](u32 logo) { if (r32(Timer)) { count_down(Timer); return false; } to::bank_unload(r32(LogoFile), bank(logo)); return true; };
    switch (screen) {
    case Logo1:
        if (!file_loaded(LogoFile)) { to::file_load_by_id(Logos, 1); w32(Timer, u32(LogoTime)); }
        else if (!here(1)) { w32(Timer, u32(LogoTime)); request(1); }
        else show();
        return 1;
    case Logo1Out: if (over(1)) go_on(FirstFilm); return 1;
    case FirstFilm: to::play_movie_and_restore(at(15, 0), 0xffffffff); skip_all |= pressed(StartButton); w32(Timer, 10); w32(Screen, FirstFilmOver); return 1;
    case FirstFilmOver: if (number(Timer) > 0) count_down(Timer); else go_on(Logo2); return 1;
    case Logo2: if (here(2)) { w32(Screen, Logo2Shown); w32(Timer, u32(LogoTime)); fade_in(); } else request(2); return 1;
    case Logo2Shown: if (here(2)) show(); return 1;
    case Logo2Out: if (over(2)) go_on(Logo3); return 1;
    case Logo3: if (here(3)) { w32(Screen, Logo3Shown); w32(Timer, u32(6 * Second)); fade_in(); } else request(3); return 1;
    case Logo3Shown: if (here(3)) show(); else { w32(Timer, u32(LogoTime)); request(3); fade_in(); } return 1;
    case Logo3Out: if (over(3)) { to::file_unload(r32(LogoFile)); w32(Screen, IntroFilm); } return 1;
    case IntroFilm: to::play_movie_and_restore(at(0, 1), 30); w32(Screen, IntroFilmOver); w32(Timer, u32(Second)); fade_in(); music(MenuSong); return 1;
    case IntroFilmOver:
        if (r32(Timer)) { count_down(Timer); return 1; }
        w32(Next, MainMenu); w32(Screen, NoScreen); w32(ShutAlready, 1); w32(Doors, Closing); w32(Gap, 0); w32(Wait, AtOnce); w32(Entered, 0); return 0;
    default: return 0;
    }
}
static u32 after_ending_update() {
    if (r32(Screen) == AfterEnding) { fade_out(); w32(Timer, u32(Second)); w32(Screen, EndingFilm); return 1; }
    if (r32(Screen) != EndingFilm) return 0;
    if (r32(Timer)) { count_down(Timer); return 1; }
    to::play_movie_and_restore(at(14, 15), 30); w32(Next, Credits); fade_in();
    w32(ShutAlready, 1); w32(Doors, Closing); w32(Gap, 0); w32(Wait, AtOnce); w32(Screen, NoScreen); w32(Entered, 0); music(CreditSong); return 1;
}
static void credits_update() {
#ifdef ATLANTIS_EU
    const u32 file = r32(CreditFile);
#else
    const u32 file = to::find_file(CreditPictures);
#endif
    no_rows(); const u32 next = r32(Item) + 1;
    if (r32(Part) == Ready) {
        count_down(Timer); if (number(Timer) == 2 * Second) to::bank_unload(file, credit_picture(next - 1));
        if (r32(Timer)) return;
        if (credit_picture(next) == NoPicture) { go_to(MainMenu, AtOnce); sound(DoorsMove); music(MenuSong, 0x7f); }
        else { to::bank_request(file, at(movie_picture(next), credit_picture(next)), 0); w32(Part, Loading); }     // the USA version looks in the movies' table: it has the same numbers there
    } else if (r32(Part) == Loading && to::bank_is_loaded(file, credit_picture(next))) { w32(Part, Ready); w32(Timer, u32(6 * Second)); w32(Item, next); }
}

// ---- Loading and entering screens
static void model_viewer_load() {
    load({ViewerRoom}); w8(NoLevelFiles, 1); w32(ModelBefore, 0); w32(ModelTurn, 0); w32(Model, 0); w8(TurnsAlone, 1);
    load({model_file(0)}); w32(ModelFile, to::find_file(model_file(r32(Model))));
}
static void model_viewer_close() { if (const u32 file = r32(ModelFile)) { to::file_unload(file); w32(ModelFile, 0); } w8(NoLevelFiles, 0); }
static void model_measure() { w32(ModelFrame, 1); w32(ModelFrames, to::anim_frame_count(r32(ModelFile), 0x3000040)); }
static void model_viewer_start() {
    u32 count = 0; while (model_file(count)) ++count; w32(ModelCount, count);
    model_measure(); w32(Part, Ready); w32(Timer, u32(3 * Second)); w8(TurnsAlone, 1);
}
static void personnel_start() { w32(Part, Ready); w32(Item, 0); w32(Shown, 0); w32(Timer, 0); }
static void level_list_start() {                        // the level the save was made in is chosen
    w32(Item, 0); for (s32 i = 0; i < number(LevelCount); ++i) if (r32(Levels + u32(i) * LEVEL) == r16(ChosenLevelNumber)) w32(Item, u32(i));
    w32(Timer, 0); w32(Part, Ready); w32(FirstItem, r32(Item)); w32(Shown, r32(Item));
}

static void load_screen(u32 screen) {                   // behind the shut doors: what the next screen does not need goes, and what it needs is asked for
    switch (screen) {
    case MainMenu: unload({CreditPictures, Room, CardThings, Whitmore, Milo, Chalk, FeatureThings}); load({Title, LevelLetters}); break;
    case Options: if (lost_creatures) { model_viewer_close(); unload({ViewerRoom}); }
        book_remove(); unload({Title, Milo, LevelLetters}); load({Whitmore, Room, Chalk}); break;
    case LoadGame: case SaveGame: book_remove(); unload({Title, LevelLetters}); load({Milo, CardThings, Chalk}); break;
    case LevelList: unload({CardThings, Milo, Chalk}); load({LevelListThings, LevelLetters}); break;
    case Personnel: unload({Chalk, FeatureThings, Whitmore}); load({PersonnelPictures}); break;
    case NewGame: case ChosenLevel: case BackToLevel: book_remove(); to::card_stop(); fade_out(); break;
#ifdef ATLANTIS_EU
    case QuitProgram: fade_out(); break;
    case ScreenAdjust:
#endif
    case ControllerPage: case SoundPage: copy_record(); break;
    case MovieList: unload({Whitmore, FeatureThings}); load({MoviePictures, Milo}); break;
    case Credits: unload({LevelLetters}); load({CreditPictures}); break;
    case IntroAgain: book_remove(); unload({Title, LevelLetters}); fade_out(); w32(Timer, 30); break;
    case ModelViewer: if (lost_creatures) unload({Room});
        unload({LevelLetters, FeatureThings, Whitmore, Chalk}); model_viewer_load(); break;
    case ConceptArt: unload({LevelLetters, FeatureThings, Whitmore, Chalk}); load({ArtPictures}); break;
    case Features: book_remove(); model_viewer_close(); unload({Title, LevelLetters, Unused81, PersonnelPictures, ViewerRoom, ArtPictures, Milo, MoviePictures}); load({Whitmore, Chalk, FeatureThings}); break;
    }
}
static void screen_enter(bool with_doors) {
    const u32 before = r32(Screen), screen = r32(Next);
    w32(Next, 0xffffffff); w32(Entered, 0); w32(Screen, screen);
    if (with_doors) {
        w32(Gap, 0);
        const bool no_doors = s32(screen) < s32(ControllerPage) ? s32(screen) >= s32(NewGame) || !screen : screen == IntroAgain;
        if (!no_doors) { sound(DoorsMove); w32(Doors, Opening); }
    }
    switch (r32(Screen)) {
    case NoScreen: case NewGame: case ChosenLevel: w32(Doors, Leaving); w32(Gap, 0); break;
    case MainMenu: w32(Idle, u32(30 * Second)); clear_background(true); book_add(); if (before == Features) music(MenuSong); break;
    case Options: if (before == MainMenu || lost_creatures) { figure_start(0); w32(Entered, before == MainMenu); } if (lost_creatures) { lost_creatures_closed(); clear_background(true); } w32(Row, 0); break;
    case LoadGame: case SaveGame:
        w32(Entered, 1);
#ifdef ATLANTIS_EU
        w8(SavePictureLoaded, 0);
#endif
        figure_start(1); break;
    case LevelList: w32(Entered, 1); level_list_start(); break;
    case Personnel: personnel_start(); break;
    case BackToLevel:
        if (r8(SaveAsked)) w8(SaveAsked, 2);
        w8(NextMode, LoadingMode); w8(NextIsNew, 1); w32(Doors, Leaving); w32(Gap, 0); w8(LevelNext, r8(SaveFrom)); break;
    case ControllerPage: w32(Row, 0); w8(OldRecord + VIBRATION, r8(Record + VIBRATION)); break;
    case LayoutPage: w8(OldRecord + LAYOUT, r8(Record + LAYOUT)); break;
    case SoundPage: w32(Row, 0); w8(OldRecord + MUSIC_VOLUME, r8(Record + MUSIC_VOLUME)); w8(OldRecord + SOUND_VOLUME, r8(Record + SOUND_VOLUME)); w32(OldRecord + STEREO, r32(Record + STEREO)); break;
    case MovieList: nothing_shown(); w32(Entered, 1); figure_start(1); break;
    case Credits: w32(Timer, u32(6 * Second)); nothing_shown(); break;
    case ConceptArt: nothing_shown(); break;
    case IntroAgain: to::play_movie_and_restore(at(0, 1), 30); music(MenuSong); w32(Next, MainMenu); w32(Doors, Closing); w32(ShutAlready, 1); break;
    case ModelViewer: clear_background(true); model_viewer_start(); break;
    case Features: if (before == MainMenu) music(FeatureSong); figure_start(0); clear_background(true); break;
#ifdef ATLANTIS_EU
    case QuitProgram: w8(ProgramOver, 1); break;        // no page asks for this screen. It ends the program, as a disc with several games on it needs
    case ScreenAdjust: w32(Row, 0); w8(OldRecord + SCREEN_X, r8(Record + SCREEN_X)); w8(OldRecord + SCREEN_Y, r8(Record + SCREEN_Y)); break;
#endif
    }
}
static bool files_ready(u32 screen) {
    // The first picture of a viewer is asked for here, as soon as its file is there
    auto first_picture = [](u32 variable, u32 file, u32 bank) { if (to::bank_is_loaded(r32(variable), bank)) return true; to::bank_request_by_id(file, bank, 0); return false; };
    switch (screen) {
    case MainMenu: return file_loaded(TitleFile) && loaded_by_id(LevelLetters);
    case Options: return file_loaded(RoomFile) && file_loaded(WhitmoreFile) && loaded_by_id(Chalk);
    case LoadGame: case SaveGame: return file_loaded(CardFile) && loaded_by_id(Chalk) && file_loaded(MiloFile);
    case LevelList: return loaded_by_id(LevelListThings) && loaded_by_id(LevelLetters);
    case Personnel: return file_loaded(PersonnelFile) && first_picture(PersonnelFile, PersonnelPictures, 0x8000001);
    case LevelSelector: return file_loaded(TitleFile);
    case NewGame: case ChosenLevel: case BackToLevel: if (!to::card_stopped()) return false; card_memory_free(); return true;
    case MovieList: return file_loaded(MovieFile) && file_loaded(MiloFile) && first_picture(MovieFile, MoviePictures, movie_picture(0));
#ifdef ATLANTIS_EU
    case Credits: return file_loaded(CreditFile) && first_picture(CreditFile, CreditPictures, credit_picture(0));
#else
    case Credits: if (!loaded_by_id(CreditPictures)) return false;
        if (to::bank_is_loaded(to::find_file(CreditPictures), credit_picture(0))) return true;
        to::bank_request_by_id(CreditPictures, credit_picture(0), 0); return false;
#endif
    case IntroAgain: if (number(Timer) <= 0) return true; count_down(Timer); return false;
    case ModelViewer: return file_loaded(ViewerFile) && file_loaded(ModelFile);
    case ConceptArt: if (!file_loaded(ArtFile)) return false;
        if (to::bank_is_loaded(r32(ArtFile), art_picture(0))) return true;
        to::bank_request(r32(ArtFile), art_picture(0), 0); return false;
    case Features: return file_loaded(FeatureFile) && file_loaded(WhitmoreFile) && loaded_by_id(Chalk);
    default: return true;                               // the Options pages need no files of their own
    }
}
static void enter_when_ready(u32 screen) { if (files_ready(screen)) screen_enter(true); }

// ---- Input
static void read_dirs() {                               // D-pad or left stick; only the step in which a direction starts counts
    constexpr s32 Far = 0x30; w32(Dirs, 0);
    auto way = [](u32 bit, bool stick) {
        if (!(r32(Held) & bit) && !stick) w32(DirsHeld, r32(DirsHeld) & ~bit);
        else if (!(r32(DirsHeld) & bit)) { w32(DirsHeld, r32(DirsHeld) | bit); w32(Dirs, r32(Dirs) | bit); }
    };
    const s32 x = s16(r16(StickX)), y = s16(r16(StickY));     // 16 bits: the upper half holds something else
    way(Up, y > Far); way(Down, y < -Far); way(Left, x < -Far); way(Right, x > Far);
    if (r32(Dirs) || pressed(Triangle | Cross | Square)) { delay_remark(); w32(Idle, u32(30 * Second)); }
}
static void cheat_update() {                            // directions pressed one after the other, a second at most between them
    if (r32(Cheats) & AllLevels) return;
    if (number(CheatTime) > 0) { count_down(CheatTime); if (!r32(CheatTime)) cheat_forget(); }
    const u32 step = r32(CheatStep), wanted = r32(CheatButtons + step * 4);
    if (!wanted) { w8(AllCrystals, 1); w32(Cheats, r32(Cheats) | AllLevels | AllMovies | AllFeatures); }
    const u32 now = r32(Pressed) & (Up | Right | Down | Left); if (!now) return;
    if (now == wanted) { w32(CheatTime, u32(Second)); w32(CheatStep, step + 1); } else { w32(CheatStep, 0); w32(CheatTime, 0); }
}
bool movie_unlocked(u32 i) {
    if (r32(Cheats) & AllMovies) return true;
    const u32 rule = r32(Movies + i * MOVIE); constexpr u32 LastLevel = 0x10000;
    return rule == Always || (rule == WithAllCrystals ? r8(AllCrystals) != 0 : rule == WhenGameWon ? (r32(LevelsReached) & LastLevel) != 0 : r8(PiecesFound + rule) == 0xff);
}
bool level_reached(u32 row) { return r32(LevelsReached) >> (r32(Levels + row * LEVEL) & 31) & 1; }
static void film_before_level() {                       // the film of the level that is loaded next, if it has one
    const s32 level = byte(LevelNext);
    for (u32 i = 0;; ++i) {
        if (movie_picture(i) == NoPicture) return;
        if (number(Movies + i * MOVIE) == level) { w8(FilmFirst, r8(Movies + i * MOVIE + FILM)); return; }
    }
}

// ---- The pages' input
// Ours: Quit Game, the last row of the main menu. Yes: the picture and the music fade, then the program ends. The card files and settings.ini were written when they changed.
u32 quit_row() { return r32(Cheats) & AllLevels ? 5 : 4; }
static void quit_question() {
    if (quitting) { no_rows(); if (!to::get_fade_state()) shell::leave(); return; }
    last_row(1); const bool yes = pressed(Cross) && !r32(Row); if (!pressed(Cross | Triangle) || r32(Doors) != Open) return;
    if (yes) { sound(Accept); quitting = true; fade_out(); music_away(); return; }
    sound(pressed(Cross) ? Accept : Back); asks_to_quit = false; w32(Row, quit_row()); w32(Tick, 0);
}
static bool main_menu_update() {                        // true: left alone for too long, a demo or the intro film comes
    if (!r32(Idle) && !quitting) {
        w32(Idle, u32(30 * Second)); asks_to_quit = false;
        if (r8(DemoNext)) { w8(DemoNext, 0); w32(Next, IntroAgain); }
        else {
            w8(DemoNext, 1); const s32 r = s32(to::random_gameplay()); w8(Demo, 1); w32(Next, NewGame);
            choose_level(u32(r % (number(LevelCount) - 1)));    // never the last one
        }
        music_away(); w32(Doors, Closing); w32(Wait, AtOnce); sound(DoorsMove); return true;
    }
    count_down(Idle); if (asks_to_quit) { quit_question(); return false; }
    cheat_update(); last_row(s32(quit_row()));
    if (!pressed(Cross) || r32(Doors) != Open) return false;
    if (r32(Row) == quit_row()) { sound(Accept); asks_to_quit = true; w32(Row, 1); w32(Tick, 0); return false; }       // it asks with No selected
    sound(Accept); w32(Doors, Closing); w32(Wait, AtOnce); sound(DoorsMove);
    switch (r32(Row)) {
    case 0: w32(Next, NewGame); music_away(); break;
    case 1: w32(Next, Options); break;
    case 2: w32(Next, LoadGame); break;
    case 3: w32(Next, Features); music_away(); break;
    case 4: w32(Next, LevelSelector); break;
    }
    return false;
}
static void open_page(u32 screen) { w32(Next, screen); screen_enter(false); }      // on the same blackboard: no doors
static void options_update() {
    if (r32(Entered)) { menu_say(false, lines::Options); w32(Entered, 0); }
    last_row(at(1, 2));
    if (pressed(Cross)) {
        sound(Accept); constexpr u32 page[] = {ControllerPage, SoundPage, ScreenAdjust}; open_page(page[r32(Row)]);
    }
    if (pressed(Triangle)) { menu_say(false, lines::OptionsLeft); go_to(MainMenu, ALine); sound(Back); }
}
static void controller_update() {
    last_row(1);
    if (!r32(Row)) {
        auto change = [](bool may, u32 by) { if (!may) return; w8(Record + VIBRATION, r8(Record + VIBRATION) + by); w32(Tick, 1); to::start_rumble(0, 10, 0xff); };
        change(pushed(Left) && r8(Record + VIBRATION), 0xff); change(pushed(Right) && r8(Record + VIBRATION) < 3, 1);
    }
    const bool cross = pressed(Cross); if (!cross && !pressed(Triangle)) return;
    if (!r32(Row)) { if (cross) { sound(Accept); menu_say(false, lines::OptionsDone); } else { cancel_option(VIBRATION); sound(Back); } open_page(Options); }
    else if (r32(Row) == 1) { open_page(cross ? LayoutPage : Options); sound(cross ? Accept : Back); }
}
static void layout_update() {
    no_rows(); change_option(LAYOUT, 2);
    const bool cross = pressed(Cross); if (!cross && !pressed(Triangle)) return;
    if (!cross) cancel_option(LAYOUT);
    sound(cross ? Accept : Back); open_page(ControllerPage);
}
static void sound_update() {
    last_row(2);
    if (r32(Row) == 1) change_option(SOUND_VOLUME, 7);
    else if (r32(Row) == 2) change_option(MUSIC_VOLUME, 7);
    else if (!r32(Row)) {
        if (pushed(Left) && r32(Record + STEREO)) { w32(Record + STEREO, 0); w32(Tick, 1); }
        if (pushed(Right) && !r32(Record + STEREO)) { w32(Record + STEREO, 1); w32(Tick, 1); }
    }
    const bool cross = pressed(Cross); if (!cross && !pressed(Triangle)) return;
    if (cross) { sound(Accept); menu_say(true, lines::OptionsDone); }
    else { w32(Record + STEREO, r32(OldRecord + STEREO)); cancel_option(SOUND_VOLUME); cancel_option(MUSIC_VOLUME); sound(Back); }
    open_page(Options);
}
#ifdef ATLANTIS_EU
static void screen_adjust_update() {                    // Europe's screen is taller than the American: the player may move the picture
    constexpr u32 Most = 40; no_rows();
    if (pressed(Square)) { sound(Moved); w8(Record + SCREEN_X, 0); w8(Record + SCREEN_Y, 21); }
    auto change = [](u32 way, u32 option, u32 by) { if (pushed(way) && (by == 1 ? r8(Record + option) < Most : r8(Record + option) != 0)) { w8(Record + option, r8(Record + option) + by); w32(Tick, 1); } };
    change(Left, SCREEN_X, 0xff); change(Right, SCREEN_X, 1); change(Up, SCREEN_Y, 0xff); change(Down, SCREEN_Y, 1);
    if (!pressed(Cross) && !pressed(Triangle)) return;
    sound(pressed(Cross) ? Accept : Back); if (pressed(Triangle)) { cancel_option(SCREEN_X); cancel_option(SCREEN_Y); }
    open_page(Options);
}
#endif
static void features_update() {
    if (r32(Entered)) { menu_say(false, lines::Features); w32(Entered, 0); }
    last_row(3);
    if (pressed(Triangle)) { menu_say(false, lines::FeaturesLeft); go_to(MainMenu, ALine); sound(Back); music_away(); }
    if (!pressed(Cross)) return;
    sound(Accept); const u32 row = r32(Row);
    if (row == 1) { go_to(MovieList, ALine); return; }
    if (row > 3) return;
    if (row && !r8(AllCrystals)) { w32(Screen, CrystalNote); w32(Timer, u32(4 * Second)); return; }
    go_to(row == 0 ? Personnel : row == 2 ? ConceptArt : ModelViewer, AtOnce); sound(DoorsMove);
}
static void crystal_note_update() { no_rows(); if (number(Timer) > 0) count_down(Timer); else w32(Screen, Features); }
static void nothing_at_leaving() {}
static void leave(bool new_game) {
    if (new_game) to::new_game_progress_reset();
    to::load_chosen_level(); w32(Doors, Leaving); w32(Gap, 0); w32(Screen, NoScreen); nothing_at_leaving();
    if (r8(SaveAsked) || r8(Demo) == 1) return;
    // Two levels show their film only when they are reached by playing on
    const u32 level = r16(ChosenLevelNumber), before = r16(LevelBefore); if ((level == 5 && before != 4) || (level == 9 && before != 8)) return;
    film_before_level();
}

static void movie_list_update() {
    no_rows();
    if (r32(Entered)) { menu_say(true, lines::Movies); w32(Entered, 0); }
    switch (r32(Part)) {
    case Loading:                                       // the old picture stays until the new one is there
        if (to::bank_is_loaded(r32(MovieFile), movie_picture(r32(Item)))) { to::bank_unload(r32(MovieFile), movie_picture(r32(Shown))); w32(Part, Ready); w32(Shown, r32(Item)); }
        else to::bank_request(r32(MovieFile), movie_picture(r32(Item)), 0);
        break;
    case Ready:
        if (pushed(Left) && number(Item) > 0) { w32(Item, r32(Item) - 1); w32(Tick, 1); }
        else if (pushed(Right) && movie_picture(r32(Item) + 1) != NoPicture) { w32(Item, r32(Item) + 1); w32(Tick, 1); }
        if (r32(Item) != r32(Shown)) { to::bank_request(r32(MovieFile), movie_picture(r32(Item)), 0); w32(Part, Loading); }
        else if (pressed(Triangle)) { sound(Back); go_to(Features, ALine); }
        else if (pressed(Cross)) {
            sound(Accept);
            if (movie_unlocked(r32(Item))) { w32(Part, PlayingFilm); w32(Timer, 20); sound(Accept); fade_out(); } else menu_say(false, lines::MovieLocked);
        }
        break;
    case PlayingFilm:
        if (r32(Timer)) { count_down(Timer); break; }
        unload({Milo}); to::play_movie_and_restore(r32(Movies + r32(Item) * MOVIE + FILM), 30); to::clear_screen_buffers(); to::file_load_by_id(Milo, 1);       // the film needs his memory
        music(FeatureSong); w32(Part, Ready); fade_in(); break;
    }
}
static void level_list_sure(u32 buttons) {              // "Are you sure": Triangle back to the list, Cross to level 1, which is the front end itself
    if (buttons & Triangle) { sound(Back); w32(Screen, LevelList); }
    else if (pressed(Cross)) { sound(Accept); w16(ChosenLevelNumber, 1); go_to(ChosenLevel, AtOnce); sound(DoorsMove); music_away(); }
}
static void level_list_update() {
    no_rows(); if (r32(Screen) == LevelListSure) { level_list_sure(r32(Pressed)); return; }
    if (r32(Entered)) { menu_say(true, lines::Levels); w32(Entered, 0); }
    if (r32(Part) == Ready) {
        if (pressed(Triangle)) { sound(Back); w32(Screen, LevelListSure); return; }
        if (pressed(Cross)) { sound(Accept); choose_level(r32(Item)); go_to(ChosenLevel, AtOnce); sound(DoorsMove); music_away(); return; }
        if (pushed(Up) && r32(Item)) {                  // levels not yet reached are passed over
            s32 to = number(Item) - 1; w32(Tick, 1); while (to >= 0 && !level_reached(u32(to))) --to;
            w32(Item, to < 0 ? 0 : u32(to));
        }
        if (pushed(Down) && number(Item) < number(LevelCount) - 1) {
            w32(Tick, 1); const u32 from = r32(Item); s32 to = number(Item) + 1;
            if (!level_reached(u32(to))) {              // it takes the last level reached, not the nearest
                const s32 count = number(LevelCount); s32 last = to; for (s32 i = to + 1; i < count; ++i) if (level_reached(u32(i))) last = i;
                if (last == to) { w32(Tick, 0); to = s32(from); } else to = last;
            }
            w32(Item, u32(to));
        }
    }
    // The list slides 4 lines a step, 24 to the next name
    if (r32(Item) == r32(Shown)) { w32(Part, Ready); w32(Timer, 0); return; }
    w32(Part, Sliding); const s32 way = number(Shown) < number(Item) ? 1 : -1, slid = number(Timer) + way * 4;
    if (slid * way >= 24) { w32(Timer, u32(slid - way * 24)); w32(Shown, r32(Shown) + u32(way)); } else w32(Timer, u32(slid));
}
static void level_selector_update() {                   // the cheat's
    if (number(Row) >= number(LevelCount)) w32(Row, r32(LevelCount) - 1);
    if (pressed(Triangle)) { go_to(MainMenu, AtOnce); sound(DoorsMove); sound(Back); }
    if (pressed(Cross)) { to::new_game_progress_reset(); w32(Doors, Closing); w32(Wait, AtOnce); choose_level(r32(Row)); sound(DoorsMove); w32(Next, ChosenLevel); sound(Accept); music_away(); }
}

// The two books of pictures: left and right turn the page. The old picture goes before the new one is loaded
struct Pictures { u32 file; u32 (*picture)(u32); bool (*ends)(u32 page); u32 settle; bool people; };
static void turn_pages(const Pictures& book) {
    no_rows(); auto file = [&] { return r32(book.file); };
    switch (r32(Part)) {
    case Loading:
        if (!to::bank_is_loaded(file(), book.picture(r32(Item)))) break;
        w32(Part, Settling); w32(Timer, book.settle); if (book.people) to::bank_unload(file(), book.picture(r32(Shown)));
        w32(Shown, r32(Item)); sound(NewPicture); break;
    case Settling: if (number(Timer) > 0) count_down(Timer); else w32(Part, Ready); break;
    case Ready: {
        if (pressed(Triangle)) { go_to(Features, AtOnce); sound(DoorsMove); sound(Back); break; }
        const bool back = pushed(Left) && number(Item) > 0; if (back) w32(Item, r32(Item) - 1);
        if (pushed(Right) && !(back && book.people) && !book.ends(r32(Item) + 1)) w32(Item, r32(Item) + 1);
        if (r32(Item) == r32(Shown)) break;
        clear_background(false); to::bank_unload(file(), book.picture(r32(Shown)));
        w32(Part, Loading); to::bank_request(file(), book.picture(r32(Item)), 0); break;
    }
    }
}
static void personnel_update() { turn_pages({PersonnelFile, person_picture, [](u32 page) { return r32(People + page * PERSON) == NoPerson; }, 10, true}); }
static void concept_art_update() { turn_pages({ArtFile, art_picture, [](u32 page) { return art_picture(page) == NoPicture; }, 5, false}); }
static void model_viewer_update() {                     // the models turn by themselves until L1 or R1 is pressed
    no_rows();
    if (r8(TurnsAlone)) { if (r32(Timer)) count_down(Timer); else w32(ModelTurn, (r32(ModelTurn) + 0x10) & 0xfff); }
    if (r32(Part) == Ready) {
        if (pressed(Triangle)) { sound(Back); go_to(lost_creatures ? Options : Features, AtOnce); sound(DoorsMove); return; }
        if (lost_creatures && pressed(Cross)) { next_movement(); sound(Moved); }
        w32(ModelBefore, r32(Model));
        if (r32(Held) & L1) { w8(TurnsAlone, 0); const s32 to = number(ModelTurn) - 0x20; w32(ModelTurn, u32(to < 0 ? to + 0x1000 : to)); }
        if (r32(Held) & R1) { w8(TurnsAlone, 0); w32(ModelTurn, (r32(ModelTurn) + 0x20) & 0xfff); }
        if (pushed(Left) && number(Model) > 0) { w32(Model, r32(Model) - 1); w32(Tick, 1); }
        if (pushed(Right) && number(Model) < number(ModelCount) - 1) { w32(Model, r32(Model) + 1); w32(Tick, 1); }
        if (r32(Model) != r32(ModelBefore)) { w32(Part, Loading); load({model_file(r32(Model))}); }
    } else if (r32(Part) == Loading) {
        const u32 wanted = model_file(r32(Model)); if (!loaded_by_id(wanted)) return;
        w32(Part, Ready); w32(ModelFile, to::find_file(wanted)); model_measure();
        if (const u32 old = model_file(r32(ModelBefore)); old != model_file(r32(Model))) unload({old});
        w32(ModelTurn, 0); w8(TurnsAlone, 1); w32(Timer, u32(3 * Second)); w32(ModelBefore, r32(Model));
    }
}

// ---- The doors, and the whole
static void doors_update() {
    switch (r32(Doors)) {
    case Shut:
        if (r32(ShutAlready)) { w32(Shakes, 0); w32(Doors, Waiting); }
        else {
#ifdef ATLANTIS_EU
            book_hide();
#endif
            w32(Shakes, 10); w32(Doors, Shaking); sound(DoorsShut);
        }
        w32(ShutAlready, 0); break;
    case Shaking:
        count_down(Shakes); if (number(Shakes) > 0) break;
        w32(Doors, Waiting);
#ifdef ATLANTIS_EU
        book_show();
#endif
        break;
    case Waiting: enter_when_ready(r32(Next)); break;
    case Opening: { const s32 gap = number(Gap); if (gap + 4 > 150) { w32(Doors, Open); w32(Gap, u32(gap + 14)); } else w32(Gap, u32(gap + 4)); break; }
    case Closing:                                       // the figure may finish its line, and gets a second at least
        if (number(Wait) > 0) count_down(Wait);
        if ((!(r16(Streaming) & 1) && number(Wait) < 4 * Second) || number(Wait) <= 0) {
            if (number(Wait) >= 0) sound(DoorsMove);
            w32(Wait, AtOnce); w32(Gap, r32(Gap) - 4);
        }
        if (number(Gap) > 0) break;
        w32(Doors, Shut); w32(Gap, 0); if (r32(Next) == 0xffffffff) break;
        w32(Row, 0); load_screen(r32(Next)); break;
    case Leaving: w32(Tick, 0); break;
    }
}
static void menu_update() {
    w32(Tick, 0); if (r8(Starting) == 1) menu_start();
    read_dirs(); if (power_on(r32(Screen)) || after_ending_update()) return;
    to::card_update();
    switch (r32(Screen)) {
    case Options: case LoadGame: case SaveGame: case ControllerPage: case LayoutPage: case SoundPage: case MovieList: case Features: case CrystalNote:
#ifdef ATLANTIS_EU
    case ScreenAdjust:
#endif
        figure_update(r32(RemarkIn));
    }
    if (r32(Doors) == Open || r32(Doors) == Leaving) {
        if (pushed(Up) && number(Row) > 0) { w32(Row, r32(Row) - 1); w32(Tick, 1); }
        if (pushed(Down)) { w32(Tick, 1); w32(Row, r32(Row) + 1); }     // each page then stops at its last row
        switch (r32(Screen)) {
        case MainMenu: if (main_menu_update()) return; break;
        case Options: options_update(); break;
        case LoadGame: case SaveGame: to::save_page_update(); break;
        case LevelList: case LevelListSure: level_list_update(); break;
        case Personnel: personnel_update(); break;
        case LevelSelector: level_selector_update(); break;
        case NewGame: leave(true); break;
        case ChosenLevel: leave(false); break;
        case ControllerPage: controller_update(); break;
        case LayoutPage: layout_update(); break;
        case SoundPage: sound_update(); break;
        case MovieList: movie_list_update(); break;
        case Credits: credits_update(); break;
        case ModelViewer: model_viewer_update(); break;
        case ConceptArt: concept_art_update(); break;
        case Features: features_update(); break;
        case CrystalNote: crystal_note_update(); break;
#ifdef ATLANTIS_EU
        case ScreenAdjust: screen_adjust_update(); break;
#endif
        }
    }
    doors_update(); if (r32(Tick)) sound(Moved);
}
}

void add_fe_flow() {
    using namespace fe;
    auto hook = [](const char* name, u32 addr, Fn fn) { add("fe_flow", name, addr, fn, FrontEnd); };
    hook("menu_start", at(0x8009e794, 0x8009eba4), [] { menu_start(); return 0u; });
    hook("menu_on_leaving", at(0x8009ea8c, 0x8009eeb0), [] { nothing_at_leaving(); return 0u; });
    hook("menu_update", at(0x8009ea94, 0x8009eeb8), by_table<to::menu_update>);
    // Eight of the original's functions begin with two instructions that fetch a variable; the rest has an address of its own and finds it in v0
    hook("screen_load", at(0x8009fa80, 0x800a00b0), [] { load_screen(r32(Next)); return 0u; });
    hook("screen_load_from", at(0x8009fa88, 0x800a00b8), [] { load_screen(cpu->gpr[2]); return 0u; });
    hook("screen_ready", at(0x8009fe64, 0x800a0494), [] { enter_when_ready(r32(Next)); return 0u; });
    hook("screen_ready_from", at(0x8009fe6c, 0x800a049c), [] { enter_when_ready(cpu->gpr[2]); return 0u; });
    hook("screen_enter", at(0x800a02c4, 0x800a08d8), [] { screen_enter(arg(0) != 0); return 0u; });
    hook("power_on_update", at(0x800a0644, 0x800a0c9c), [] { return power_on(r32(Screen)); });
    hook("power_on_update_from", at(0x800a064c, 0x800a0ca4), [] { return power_on(cpu->gpr[2]); });
    hook("menu_read_dirs", at(0x800a0a94, 0x800a10ec), [] { read_dirs(); return 0u; });
    hook("movie_unlocked", at(0x800a2b9c, 0x800a33d8), by_table<to::movie_unlocked>);
    hook("count_crystals", at(0x800a2c34, 0x800a3470), [] { count_crystals(); return 0u; });
    hook("movie_list_update", at(0x800a2cc0, 0x800a34fc), [] { movie_list_update(); return 0u; });
    hook("level_list_start", at(0x800a4af0, 0x800a532c), [] { level_list_start(); return 0u; });
    hook("level_list_update", at(0x800a4b70, 0x800a53ac), [] { level_list_update(); return 0u; });
    hook("level_list_sure", at(0x800a549c, 0x800a5d04), [] { level_list_sure(r32(Pressed)); return 0u; });
    hook("level_list_sure_from", at(0x800a54a4, 0x800a5d0c), [] { level_list_sure(cpu->gpr[2]); return 0u; });
    hook("level_reached", at(0x800a5660, 0x800a5ec8), by_table<to::level_reached>);
    hook("level_selector_update", at(0x800a5694, 0x800a5efc), [] { level_selector_update(); return 0u; });
    hook("after_ending_update", at(0x800a5ac8, 0x800a6334), [] { return after_ending_update(); });
    hook("credits_update", at(0x800a5bc4, 0x800a6430), [] { credits_update(); return 0u; });
    hook("personnel_start", at(0x800a5e20, 0x800a666c), [] { personnel_start(); return 0u; });
    hook("personnel_update", at(0x800a5e44, 0x800a6690), [] { personnel_update(); return 0u; });
    hook("concept_art_update", at(0x800a61a0, 0x800a69ec), [] { concept_art_update(); return 0u; });
    hook("menu_figure_start", at(0x800a657c, 0x800a6dc8), [] { figure_start(arg(0)); return 0u; });
    hook("menu_figure_update", at(0x800a6660, 0x800a6eb0), by_table<to::menu_figure_update>);
    hook("menu_figure_update_from", at(0x800a6668, 0x800a6eb8), [] { figure_update(cpu->gpr[2]); return 0u; });
    hook("menu_figure_delay_remark", at(0x800a6958, 0x800a71ac), by_table<to::menu_figure_delay_remark>);
    hook("cheat_forget", at(0x800a69b4, 0x800a7208), [] { cheat_forget(); return 0u; });
    hook("cheat_update", at(0x800a69c0, 0x800a7214), [] { cheat_update(); return 0u; });
    hook("menu_say", at(0x800a6b3c, 0x800a7390), by_table<to::menu_say>);
    hook("menu_say_at", at(0x800a6b44, 0x800a7398), [] { say_at(cpu->gpr[2], arg(0) != 0, arg(1)); return 0u; });
    hook("book_add", at(0x800a6bd4, 0x800a7428), [] { book_add(); return 0u; });
    hook("book_remove", at(0x800a6c44, 0x800a7498), [] { book_remove(); return 0u; });
#ifdef ATLANTIS_EU
    hook("book_hide", 0x800a74d0, [] { book_hide(); return 0u; });
    hook("book_show", 0x800a74fc, [] { book_show(); return 0u; });
#endif
    hook("film_before_level", at(0x800a6cd8, 0x800a7584), [] { film_before_level(); return 0u; });
    hook("model_viewer_load", at(0x800a6eac, 0x800a7758), [] { model_viewer_load(); return 0u; });
    hook("model_viewer_start", at(0x800a6f44, 0x800a77f0), [] { model_viewer_start(); return 0u; });
    hook("model_viewer_update", at(0x800a6fe4, 0x800a7890), [] { model_viewer_update(); return 0u; });
    hook("model_viewer_close", at(0x800a7610, 0x800a7ee0), [] { model_viewer_close(); return 0u; });
    hook("card_memory_take", at(0x800a7650, 0x800a7f20), [] { card_memory_take(); return 0u; });
    hook("card_memory_free", at(0x800a774c, 0x800a801c), [] { card_memory_free(); return 0u; });
}
}

// For the other files: calls.h.
namespace atl::to {
using namespace fe;
u32 movie_unlocked(u32 a0) { return u32(fe::movie_unlocked(a0)); }
u32 level_reached(u32 a0) { return u32(fe::level_reached(a0)); }
u32 menu_say(u32 a0, u32 a1) { fe::menu_say(a0 != 0, a1); return 0u; }
u32 menu_figure_update() { figure_update(r32(RemarkIn)); return 0u; }
u32 menu_figure_delay_remark() { delay_remark(); return 0u; }
u32 menu_update() { fe::menu_update(); return 0u; }
}
