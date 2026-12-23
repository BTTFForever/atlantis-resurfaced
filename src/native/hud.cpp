// The HUD, the backpack, messages and icons, translated exactly from the console's code. The names and layouts are in hud.h.
// Code of other parts is called with guest(), in the original's order. So are our own functions that wide.cpp, menu.cpp, pause.cpp or speech.cpp
// wrap: they pin what is drawn to the picture's sides, or put something of ours in its place.
#include "draw.h"
#include "calls.h"
#include "hud.h"
#include "motion.h"
#include "journal.h"
#include "maths.h"

namespace atl {
namespace hud {
namespace {
using math::difference; using math::magnitude; using math::plus; using math::times;
constexpr u32 Player = at(0x80095e84, 0x800961f0), Camera = at(0x80095e88, 0x800961f4), PlayerBody = at(0x80095c24, 0x80095f94), LevelNow = at(0x800956ad, 0x80095a1d), LevelNext = at(0x800956ae, 0x80095a1e), Steps = at(0x80095c08, 0x80095f78),
              Beat = at(0x800963d8, 0x8009675c), Lists = at(0x800966d8, 0x80096a58), Sines = at(0x8008cb9c, 0x8008cf0c), Held = at(0x80096f28, 0x800972a8), Pressed = at(0x80096f2c, 0x800972ac), StickX = at(0x800969c8, 0x80096d48), StickY = StickX + 4,
              PadProblem = at(0x800969f4, 0x80096d74), GameFlags = at(0x800999a8, 0x80099d28), Paused = at(0x800958e1, 0x80095c51), PackOpen = Paused + 1, RadioOpen = Paused + 2, Poison = at(0x80095ecc, 0x80096238), Letters = at(0x80099b38, 0x80099eb8);
constexpr u32 Record = at(0x80098eb8, 0x80099238), Layout_ = Record + 1, MoviePieces = Record + 0xa2, HasItem2B = Record + 0xc8, HasItem2C = Record + 0xcc, HasItem2E = Record + 0xd0, JustSaved = Record + 0x11c;     // what a saved game keeps
constexpr u32 NextMode = at(0x80095c17, 0x80095f87), ModeIsNew = at(0x80095c14, 0x80095f84), NextIsNew = at(0x80095c15, 0x80095f85), PictureDrawn = at(0x80095c1a, 0x80095f8a), KeepPicture = at(0x8009601c, 0x80096388);      // NextMode: 0 or what to change to
enum Modes : u32 { Playing = 2, PausedMode = 4, PackMode = 5 };
// The two views everything here is drawn in: behind and before the level
constexpr u32 LevelView = at(0x8008a2a4, 0x8008a614), FrontView = at(0x8008a2f4, 0x8008a664), ViewNow = at(0x80096018, 0x80096384), ViewFade = 0x1f, ViewMiddle = 8, ViewFlags = 0x20;
constexpr u32 LevelSettings = LevelView - 4, FrontSettings = FrontView - 4, SETTINGS_BYTES = 0x5c;       // for each view its drawing settings, one for each of the two pictures; the next to be shown: Buffer
constexpr u32 Buffer = at(0x800964c8, 0x8009684c), BigFont = at(0x80096048, 0x800963b4), Digits = 0x1000007, DigitPictures = 0x5000007, FontPictures = 0x5000068, Things = 0x100001a, MenuThings = Digits;
// The backpack
constexpr u32 Items = at(0x8008757c, 0x800878ec), Slots = at(0x80096cc0, 0x80097040), Pairs = at(0x80087c98, 0x80088008), SlotsUsed = at(0x80094bc0, 0x80094f30), WeaponKind = at(0x80094bb4, 0x80094f24), Ammo = at(0x80094bb8, 0x80094f28),
              CompassTime = at(0x80094bbc, 0x80094f2c), GivenBack = at(0x80094bc4, 0x80094f34), FirstSlot = at(0x80094bc8, 0x80094f38), Moment = at(0x80094bcc, 0x80094f3c), SlotNow = at(0x80094bd0, 0x80094f40), MenuLines = at(0x80094bd4, 0x80094f44),
              ShownFor = at(0x80094c14, 0x80094f84), TurnsDown = at(0x80094c18, 0x80094f88), StickCentred = at(0x80094c1c, 0x80094f8c), NoLayers = at(0x80094c20, 0x80094f90), SecondsFormat = at(0x80094c40, 0x80094fb0), CountFormat = at(0x80094c50, 0x80094fc0);
constexpr u32 Unused = at(0x80096518, 0x80096898), Chosen = Unused + 4, RingAngle = Unused + 8, Phase = Unused + 0x0c, MenuLine = Unused + 0x0d, InLayer = Unused + 0x10, First = Unused + 0x14, Second = Unused + 0x15, Glow = Unused + 0x16, Usable = Unused + 0x18,
              ChosenIn = Unused + 0x1c, Weapon = Unused + 0x22, Layer = Unused + 0x23, Choices = Unused + 0x24, OnlyItem = Unused + 0x28;     // ChosenIn: for each layer; OnlyItem: what the lesson allows, 0 everything
enum Phases : u8 { Browsing, InMenu, Combining = 3, Sliding, Combined };
constexpr u32 Icons = at(0x80096d20, 0x800970a0), ArrowUp = Icons + 10 * ICON_BYTES, ArrowDown = ArrowUp + ICON_BYTES, LeftOne = ArrowDown + ICON_BYTES, RightOne = LeftOne + ICON_BYTES;
constexpr u32 LessonStep = at(0x800a3cac, 0x800a4104), LevelBusy = at(0x800a1380, 0x800a17d0), LevelCounter = at(0x800a29fc, 0x800a2da8), lesson_backpack = at(0x800a00a0, 0x800a0420);     // in the code of level 2, level 5 and level 14
// The counters: the real numbers, 11 of them, and behind them the ones shown, which follow
constexpr u32 Numbers = at(0x80096760, 0x80096ae0), NumbersShown = Numbers + 22, Health = Numbers + 2, WeaponCount = Numbers + 4, WeaponShown = NumbersShown + 4, AllPieces = at(0x8009593c, 0x80095cac), NumberFormat = at(0x80096194, 0x80096500);
constexpr u32 Rows = at(0x800999b8, 0x80099d38), RowCount = at(0x800968b0, 0x80096c30), WeaponChanged = RowCount + 1, Layout = at(0x800960b0, 0x8009641c), WeaponLayout = at(0x8008a3d4, 0x8008a744), HealthColour = at(0x8008a3b0, 0x8008a720), HandMeter = at(0x800960a8, 0x80096414), CompassShown = HandMeter + 4;
constexpr u32 NeedleSet = at(0x80094b24, 0x80094e94), NeedleTo = at(0x800964f0, 0x80096870);
constexpr u32 PieceModels = at(0x800950cc, 0x8009543c), PieceModelsBefore = PieceModels + 0x20, PiecesOut = PieceModels + 0x40, NewPiece = PiecesOut + 4, PiecesWait = PiecesOut + 8, PiecesSlide = PiecesOut + 0x0c, PiecesTurn = PiecesOut + 0x10, PiecesWere = PiecesOut + 0x14, PiecesAll = PiecesOut + 0x18, PiecesTold = PiecesOut + 0x1c;
// Questions and messages
constexpr u32 PauseRow = at(0x800956bc, 0x80095a2c), PauseMoved = PauseRow + 4, PauseSure = PauseRow + 8, SaveRow = PauseRow + 0x0c, SaveMoved = PauseRow + 0x10, SaveAsked = PauseRow + 0x14, SaveYes = PauseRow + 0x18, PauseTexts = PauseRow + 0x1c, request_mode_change = at(0x80026b3c, 0x80026c6c);
constexpr u32 TextTables = at(0x80088d7c, 0x800890ec), Tick = at(0x800965d8, 0x80096958), ShownThing = Tick + 4, Line = Tick + 8, Alone = Tick + 0x0c, LetterCount = Tick + 0x10, LaterLine = Tick + 0x14, Speaking = Tick + 0x18, Typed = Tick + 0x1c, LineNow = Tick + 0x20, ShownModel = Tick + 0x24,
              Breaks = Tick + 0x28, StaysFor = Tick + 0x2c, Ending = Tick + 0x30, AllTyped = at(0x80096050, 0x800963bc), Blinks = at(0x80095878, 0x80095be8), Busy = Blinks + 1, TypeTime = Blinks + 4, CanSkip = Blinks + 8, EveryOther = Blinks + 0x0c, ButtonLetters = Blinks + 0x10;
constexpr u32 SceneCamera = at(0x80099920, 0x80099ca0), PicturesDrawn = at(0x80096948, 0x80096cc8), BoxOn = at(0x80096024, 0x80096390), BoxEdges = BoxOn + 4, TextArguments = at(0x80096804, 0x80096b84), OldMessage = at(0x800958ec, 0x80095c5c), LoadingPictures = at(0x8008a0f4, 0x8008a464);
constexpr s32 LastText = at(0x2dc, 0x2e2);
// Icons: the camera all are seen with, its inverse, the lights, and the arguments of the one being drawn
constexpr u32 IconCamera = at(0x80096ba8, 0x80096f28), IconPlace = IconCamera + 0x14, Lens = IconCamera + 0x20, LensBack = IconCamera + 0x60, IconLights = IconCamera + 0x40, IconModel = at(0x800968a0, 0x80096c20), IconColours = IconModel + 4, IconTurn = IconModel + 8, IconMesh = IconModel + 0x0c;
constexpr u32 DrawnFile = 0x1f800004, DrawnData = 0x1f800008, DrawnColour = 0x1f800014, DrawnAway = 0x1f80002c, PadTop = 0x1f8003f0;
// The pause picture
constexpr u32 TextureMemory = at(0x800964d0, 0x80096854), TextureSize = at(0x800964ca, 0x8009684e), PauseTints = at(0x800961a4, 0x80096510), GreyPalette = at(0x80096ae8, 0x80096e68), PadMessage = at(0x800961b0, 0x8009651c);

constexpr u32 select_weapon = at(0x8001bc94, 0x8001bd54), find_use_item_trigger = at(0x8001a3b4, 0x8001a434), debug_message = at(0x8001d084, 0x8001d144), entity_fire_links = at(0x8002d814, 0x8002da08), script_is_class = at(0x8003e098, 0x8003e2e0), run_after_fade = at(0x8003e364, 0x8003e5ac),
              leave_level_with_state_saved = 0x80014614, camera_end = at(0x80055e34, 0x8005602c), update_world = at(0x8003e45c, 0x8003e6a4), read_pad = at(0x800684b8, 0x80068790);
constexpr u32 play_on_entity = at(0x80028564, 0x80028688), play_at = at(0x8002869c, 0x800287c0), sound_pause_all = at(0x80028b80, 0x80028ca4), speech_get_clip = at(0x80029648, 0x8002976c), stream_command = at(0x80066044, 0x8006631c), load_queue_busy = at(0x80067d3c, 0x80068014), stop_all_rumble = at(0x80068aac, 0x80068d84);
constexpr u32 find_file = at(0x80043660, 0x80043820), file_load = at(0x80042a74, 0x80042c34), model_index = at(0x80044558, 0x80044718), tidy_memory = at(0x80069890, 0x80069b8c), sprintf_ = at(0x8007c764, 0x8007ca90);
constexpr u32 view_select = at(0x80050d80, 0x80050f54), views_begin_frame = at(0x80050eec, 0x800510c0), view_get_top = at(0x800510b4, 0x80051284), view_get_fade = at(0x800510c8, 0x80051298), get_fade_state = at(0x8006aab4, 0x8006adb0), build_view_matrices = at(0x80041278, 0x80041438),
              draw_sprite_2d = at(0x80050300, 0x800504c0), text_draw_core = at(0x80051278, 0x80051448), mesh_draw = at(0x8004c848, 0x8004ca08), draw_state_defaults = at(0x8004ee78, 0x8004f038), set_light_matrix = at(0x8004cd6c, 0x8004cf2c);
constexpr u32 build_look_matrix = at(0x8006abe0, 0x8006aedc), build_projection_matrix = at(0x8006ad20, 0x8006b01c), multiply_matrices = at(0x8006af90, 0x8006b28c), invert_matrix = at(0x8006b1ac, 0x8006b4a8), scale_transposed_matrix = at(0x8006b470, 0x8006b76c),
              MulMatrix0 = at(0x8006e464, 0x8006e760), SetMulMatrix = at(0x8006e814, 0x8006eb10), SetRotMatrix = at(0x8006eba4, 0x8006eea0), SetColorMatrix = at(0x8006ec04, 0x8006ef00), SetGeomOffset = at(0x8006ec34, 0x8006ef30), RotMatrixZXY = at(0x8006ef34, 0x8006f230);
constexpr u32 DrawSync = at(0x8006be28, 0x8006c124), StoreImage = at(0x8006c09c, 0x8006c398), MoveImage = at(0x8006c0fc, 0x8006c3f8), DrawPrim = at(0x8006c260, 0x8006c55c), PutDrawEnv = at(0x8006c32c, 0x8006c628);
// Ours, but wrapped by the files named at the top
constexpr u32 message_start = at(0x80029800, 0x80029924), hud_draw = at(0x800597ec, 0x800599e4), message_draw = at(0x80029c90, 0x80029db4), icon_draw_model = at(0x8005ae84, 0x8005b134), icon_draw_animated = at(0x8005afb8, 0x8005b268),
              pause_grab_screen = at(0x8005b180, 0x8005b430), pause_draw_background = at(0x8005b320, 0x8005b5d0), pause_menu_update = at(0x80026f00, 0x80027030), pause_menu_reset = at(0x80026b28, 0x80026c58);

constexpr u32 STATE = 8, BODY = 0x0c, CONTROL = 0x14, PLACEMENT = 0x18, CLASS = 0xa6, KIND = 0xa7, STATE_NOW = 4, STATE_WANTED = 0x0c;     // of an entity
enum Buttons : u32 { Accept = 0x1000, Cancel = 0x8000, Start = 0x100000, Select = 0x200000, Left = 0x400000, Right = 0x800000, Up = 0x1000000, Down = 0x2000000 };
constexpr u32 Grey = 0xff404040, White = 0xff808080, IconAway = 0x4700; constexpr s32 Pushed = 0x30;

s32 word(u32 a) { return s32(r32(a)); }
s32 half(u32 a) { return s16(r16(a)); }
s32 byte(u32 a) { return s8(r8(a)); }
void add_to(u32 a, s32 v) { w32(a, plus(r32(a), u32(v))); }
void add_half(u32 a, s32 v) { w16(a, u32(r16(a)) + u32(v)); }
bool bit(s32 mask, u32 n) { return (mask >> (n & 31) & 1) != 0; }
s32 quotient(s32 a, s32 b) { return !b ? (a < 0 ? 1 : -1) : b == -1 ? s32(0u - u32(a)) : a / b; }     // the console divides by zero without a fault
s32 sine(u32 a) { return half(Sines + (a & 0xfff) * 4); }
s32 cosine(u32 a) { return half(Sines + 2 + (a & 0xfff) * 4); }
s32 turn_between(s32 to, s32 from) { return s32(u32(difference(to, from)) << 20) >> 20; }       // -2048 to 2047
u32 player_part(u32 part) { return r32(r32(Player) + part); }
u32 character() { return r8(r32(Player) + KIND); }
s32 level() { return byte(LevelNow); }
s32 weapon() { return byte(Weapon); }
bool pressed(u32 buttons) { return (r32(Pressed) & buttons) != 0; }
bool is(u32 script, u32 kind) { return (to::script_is_class(script, kind) & 0xff) != 0; }
bool loaded(u32 file) { return file && word(file + 4) < 0; }

struct Block { u32 a, n; explicit Block(u32 bytes) : n(bytes) { a = cpu->gpr[29] -= n; } ~Block() { cpu->gpr[29] += n; } Block(const Block&) = delete; operator u32() const { return a; } };     // on the game's stack
struct OnScratchpad {                                   // the original drew with its stack in the console's fast memory; so do the functions we call
    u32 sp = cpu->gpr[29]; OnScratchpad() { if (sp >> 16 != 0x1f80) cpu->gpr[29] = PadTop; } ~OnScratchpad() { cpu->gpr[29] = sp; } OnScratchpad(const OnScratchpad&) = delete;
};
template <class... More> u32 call(u32 fn, u32 a, u32 b, u32 c, u32 d, More... more) {       // more than four arguments: the rest goes on the stack, where guest() will leave it
    const u32 rest[] = {u32(more)...}; Block room(0x40); u32 to = cpu->gpr[29] - 0x20 + 0x10; for (u32 v : rest) { w32(to, v); to += 4; } return guest(fn, a, b, c, d);
}
u32 stacked(int i) { return r32(cpu->gpr[29] + u32(i) * 4); }                                // an argument after the fourth

enum Sounds : u32 { PackOpens = 0x12d, LayerMoves = 0x12e, RingTurns = 0x12f, MenuOpens = 0x130, Used = 0x131, Made = 0x132, NoPair = 0x133, WeaponTaken = 0x134, Refused = 0x13b, AllPiecesFound = 0x1bb, MenuMoves = 0x708, MenuAccepts = 0x709 };
void sound(u32 id) { call(play_at, id, 0, 255, 0x2000, 0x8000); }
void sound_of_player(u32 id) { call(play_on_entity, id, r32(Player), 255, 0x2000, 0x8000); }
void say(u32 line) { guest(message_start, line); }
void speech(u32 what, u32 clip) { to::stream_command(what, clip, 255, 32); }

// ---- Everything here is drawn by these seven functions, and only by them
constexpr s32 tall(s32 y) { return at(0, 1) ? y * 256 / 240 : y; }          // Europe's picture has 256 lines
constexpr s32 middle(s32 y) { return at(0, 1) ? tall(y) - 8 : y; }          // and its icons are seen from 8 lines above the middle of that
constexpr s32 across(s32 x) { return x * 512 / 304 + 256; }                 // from the middle of a picture of 304 to 512

void sprite(u32 view, s32 x, s32 y, u32 file, u32 id, s32 frame, u32 wide, u32 colour) { call(draw_sprite_2d, view, u32(x), u32(y), 2, file, id, u32(frame), wide, 0x100, colour); }
void draw_mesh(u32 mesh, u32 lit, u32 key) { to::mesh_draw(mesh, lit, key, 0); }
u32 draw_animated(u32 file, u32 anim, u32 matrix, u32 colours) { return to::model_draw_animated_standalone(file, anim, matrix, colours); }
u32 draw_text(u32 arguments) {                          // the view, settings, letters: see text.cpp
    w32(TextArguments, arguments); const OnScratchpad fast; return to::text_draw_core();
}
void send(std::initializer_list<u32> words) {           // a packet straight to the graphics chip
    const Block p(32); w32(p, u32(words.size()) << 24); u32 to = p; for (u32 v : words) w32(to += 4, v); to::DrawPrim(p);
}
void model(u32 view, s32 x, s32 y, u32 away, u32 file, u32 id, u32 colour, u32 turn = 0) { call(icon_draw_model, view, u32(x), u32(y), away, file, id, colour, turn); }
void animated(u32 view, s32 x, s32 y, u32 away, u32 file, u32 anim, u32 colour) { call(icon_draw_animated, view, u32(x), u32(y), away, file, anim, 0xffffffff, colour, 0); }

enum : u32 { AtX = 0x1000000, AtY = 0x2000000, How = 0x4000000, Colour = 0x6000000, Times = 0x7000000, Most = 0x8000000, Centred = 2, OwnWidths = 4, FromMiddle = 0x100 };
void print(std::initializer_list<u32> settings, u32 letters) { const Block a(u32(settings.size() + 2) * 4); u32 to = a; w32(to, FrontView); for (u32 v : settings) w32(to += 4, v); w32(to + 4, letters); draw_text(a); }
void print(s32 y, u32 colour, u32 letters) { print({(u32(y) & 0xffff) | AtY, colour | Colour}, letters); }
void set_font(u32 view, u32 file, u32 id) { w32(view + 0x28, file); w32(view + 0x2c, id); }
void set_style(u32 view, u32 wide, u32 high, u32 colour, u32 how) { w8(view + 0x3a, wide); w8(view + 0x3b, high); w32(view + 0x3c, (colour & 0xffffff) | 0x2c000000); w16(view + 0x38, how); }
void style(u32 colour, u32 how = OwnWidths | Centred | FromMiddle) { set_font(FrontView, r32(BigFont), FontPictures); set_style(FrontView, 8, 8, colour, how); }
s32 write_number(s32 n) { if (n < 10) { w8(Letters, u32(n + '0')); return 1; } return s32(guest(sprintf_, Letters, NumberFormat, u32(n))); }     // how many digits
template <class Place> void digits(u32 view, s32 y, u32 file, s32 count, Place place) { for (s32 i = 0; i < count; ++i) sprite(view, across(place(i)), y, file, DigitPictures, byte(Letters + u32(i)) - '0', 0x100, White); }

// ---- Icons
void set_position(u32 x, u32 y, u32 z) { w32(IconPlace, x); w32(IconPlace + 4, y); w32(IconPlace + 8, z); }
void setup_camera(u32 angle) {
    const Block lens(32), look(32), light(32);
    call(build_projection_matrix, lens, angle << 16, 0x22200, 0x10000, 0x30, 0x1000);
    to::scale_transposed_matrix(lens, Lens, 0x1000); to::invert_matrix(Lens, LensBack, 0);
    to::build_look_matrix(look, 0, 0x1f4000, 0); to::multiply_matrices(look, lens, look, IconCamera);
    to::build_look_matrix(light, 0, 0x1f4000, 0x4b000); to::scale_transposed_matrix(light, IconLights, 0x1000);
    guest(SetColorMatrix, IconLights); set_position(0, 0, 0x100);
}
void set_place(u32 x, u32 y, u32 z) { cpu->gte_ctrl[5] = x; cpu->gte_ctrl[6] = y; cpu->gte_ctrl[7] = z; }     // of what is drawn next, from the camera
void set_middle() { guest(SetGeomOffset, 0x100, u32(tall(0x78))); }
void turned(u32 to, u32 angle) {                        // a matrix for a turn around the upright axis
    const u32 s = u16(sine(angle)), c = u16(cosine(angle)); w32(to, c + ((0u - s) << 16)); w32(to + 4, s << 16); w32(to + 8, c); w32(to + 12, 0); w32(to + 16, 0x1000);
}
u32 find_mesh(u32 data, s32 index) { return data + r32(data + 0x28) + u32(index) * 40; }
enum MeshFlags : u32 { LitByItsTurn = 0x10 };

struct OnTop { bool was = hud_running; OnTop() { hud_running = true; } ~OnTop() { hud_running = was; } };       // icons, also in a speech box, and the figures of the menus
void draw_icon_mesh() {
    const OnTop on_top;
    if ((r32(IconModel) & 0xff000000) != 0x2000000) return;
    const s32 index = s32(to::model_index(r32(DrawnFile), r32(IconModel))); if (index < 0) return;
    const u32 mesh = find_mesh(r32(DrawnData), index); const Block matrix(32), lit(8);
    if (r32(IconTurn)) to::MulMatrix0(IconCamera, r32(IconTurn), matrix); else move(matrix, IconCamera, 32);
    guest(SetRotMatrix, matrix); if (r32(mesh + 4) & LitByItsTurn) guest(SetColorMatrix, matrix);
    set_place(r32(IconPlace), r32(IconPlace + 4), r32(IconPlace + 8));
    if (r32(IconMesh)) { draw_mesh(mesh, r32(IconMesh), r32(r32(DrawnFile) + 8) + (u32(index) << 16)); w32(IconMesh, 0); }        // a counter keeps its lit mesh
    else { w32(lit, 0); draw_mesh(mesh, lit, 0); to::free_memory_later(r32(lit)); }
}
void draw_static(u32 view, u32 x, u32 y, u32 away, u32 file, u32 id, u32 colour, u32 turn) {
    if (!loaded(file)) return;
    const Block matrix(24); guest(SetGeomOffset, x, y); to::draw_state_defaults(); to::view_select(view);
    w32(DrawnFile, file); w32(DrawnColour, colour); w16(DrawnAway, away); w32(IconTurn, 0); w32(DrawnData, r32(file + 4)); w32(IconModel, id);
    if (turn) { turned(matrix, turn); w32(IconTurn, matrix); }
    { const OnScratchpad fast; draw_icon_mesh(); }
    set_middle();
}
s32 draw_moving(u32 view, u32 x, u32 y, u32 away, u32 file, u32 anim, u32 colours, u32 colour, u32 turn) {
    if (!loaded(file) || (anim & 0xff000000) != 0x3000000) return -1;
    const Block matrix(32), turn_matrix(24); w32(IconColours, colours); to::view_select(view); to::draw_state_defaults();
    w32(DrawnFile, file); w16(DrawnAway, away); w32(DrawnColour, colour); w32(DrawnData, r32(file + 4)); guest(SetGeomOffset, x, y); move(matrix, IconCamera, 32);
    if (turn) { turned(turn_matrix, turn); to::MulMatrix0(matrix, turn_matrix, matrix); }
    u32 v; { const OnScratchpad fast; const OnTop on_top; v = draw_animated(file, anim, matrix, r32(IconColours)); }
    set_middle(); return s32(v);
}
void draw_icon(u32 icon, u32 colour) {                  // one of the backpack's
    const u32 file = r32(icon + ICON_FILE), id = r32(icon + ICON_MODEL); if (!loaded(file) || (id & 0xff000000) != 0x2000000) return;
    const s32 index = s32(to::model_index(file, id)); if (index < 0) return;
    const u32 view = r32(ViewNow); to::view_select(LevelView);
    const Block angles(8), matrix(32), lit(8); const u32 mesh = find_mesh(r32(file + 4), index);
    w16(angles, 0u - r16(icon + TURN_X)); w16(angles + 2, 0u - r16(icon + TURN_Y)); w16(angles + 4, 0u - r16(icon + TURN_Z)); to::RotMatrixZXY(angles, matrix);
    if (r32(mesh + 4) & LitByItsTurn) to::set_light_matrix(matrix, IconCamera);
    to::SetMulMatrix(IconCamera, matrix);
    const s32 x = word(icon) >> 10, y = word(icon + 4) >> 10, z = word(icon + 8) >> 10;
    if (r32(icon + ICON_FLAGS) & OnScreen) { guest(SetGeomOffset, u32(x), u32(y)); set_place(r32(IconPlace), r32(IconPlace + 4), plus(r32(IconPlace + 8), u32(z))); }
    else { set_middle(); set_place(u32(x), u32(y), u32(z)); }
    to::draw_state_defaults(); w32(DrawnFile, file); w32(DrawnData, r32(file + 4)); w32(lit, 0); w32(DrawnColour, colour | u32(half(icon + SEEN)) << 24);
    draw_mesh(mesh, lit, 0); to::free_memory_later(r32(lit)); set_middle(); w32(ViewNow, view);
}
void draw_icon_fast(u32 icon, u32 colour) { const OnScratchpad fast; draw_icon(icon, colour); }

// ---- What is carried
u32 item(s32 n) { return Items + u32(n) * ITEM_BYTES; }
u32 slot(s32 n) { return Slots + u32(n) * SLOT_BYTES; }
u32 pair(s32 n) { return Pairs + u32(n) * PAIR_BYTES; }
s32 item_in(s32 n) { return half(slot(n)); }
s32 layer_of(s32 n) { return half(item(n) + ORDER) / 100 - 1; }
u32 item_flags(s32 n) { return r16(item(n) + ITEM_FLAGS); }
bool used_by_player(s32 n) { return bit(byte(item(n) + USED_BY), character()); }
bool is_timed(s32 n) { return n == CompassForPlaces || n == CompassForMonsters || n == CompassTimed; }
u32 item_model(s32 n) { const u32 in_pack = r32(item(n) + MODEL_IN_PACK); return in_pack ? in_pack : r32(item(n) + MODEL); }
void show_weapon();
void set_weapon(s32 n) { to::select_weapon(u32(n)); }
void show_ammo(u32 n) { w16(WeaponShown, n); w16(WeaponCount, n); }     // at once, without counting up to it

u32 item_colour(s32 n, s32 opacity) {
    const u32 flags = item_flags(n); u32 c = 0x404040; if (flags & GroupA) c = 0xff804040; if (flags & GroupB) c = 0xff804080; if (flags & GroupC) c = 0xff404080;
    return c + (u32(opacity) << 24);
}
s32 find_pair(s32 a, s32 b) {
    for (s32 i = 0; i < s32(PAIRS); ++i) { const s32 x = word(pair(i)), y = word(pair(i) + 4); if ((x == a && y == b) || (x == b && y == a)) return i; }
    return -1;
}
bool put_in(s32 n, s32 id, s32 count) { const u32 to = slot(n) + HOW_MANY; w8(to, u32(count)); if (byte(item(id) + MOST) >= s8(count)) return true; w8(to, r8(item(id) + MOST)); return false; }

bool give_item(s32 id, s32 count) {
    if (id == 0x2b) w32(HasItem2B, 1); if (id == 0x2c) w32(HasItem2C, 1); if (id == 0x2e) w32(HasItem2E, 1);
    if (!count) count = 1;
    s32 n = 0;
    for (; n < SLOTS && item_in(n) != NoItem; ++n) {
        if (item_in(n) == id) return put_in(n, id, s32(r8(slot(n) + HOW_MANY)) + count);
        if (half(item(id) + ORDER) >= half(item(item_in(n)) + ORDER)) continue;
        for (s32 i = SLOTS - 1; i > n; --i) { w16(slot(i), r16(slot(i - 1))); w8(slot(i) + HOW_MANY, r8(slot(i - 1) + HOW_MANY)); }
        break;
    }
    w16(slot(n), u32(id)); put_in(n, id, count); add_to(SlotsUsed, 1); return true;       // with all 20 taken this writes past the last one, as the original did
}
s32 take_from(s32 n, s32 count, bool even_if_kept) {
    const s32 id = item_in(n); if (weapon() == id && !(item_flags(weapon()) & IsWeapon) && r8(slot(n) + HOW_MANY) == 1) w8(WeaponChanged, 2);
    if (!r8(item(id) + CAN_RUN_OUT) && !even_if_kept) return 0;
    const u32 left = (r8(slot(n) + HOW_MANY) - u32(count)) & 0xff; w8(slot(n) + HOW_MANY, left); if (left) return 0;
    add_to(SlotsUsed, -1); if (weapon() == id) w8(WeaponChanged, 2);
    for (; n < SLOTS - 1; ++n) { w16(slot(n), r16(slot(n + 1))); w8(slot(n) + HOW_MANY, r8(slot(n + 1) + HOW_MANY)); }
    w16(slot(SLOTS - 1), 0xffff); w8(slot(SLOTS - 1) + HOW_MANY, 0xff); return 1;
}
s32 take_item(s32 id, s32 count, bool even_if_kept) { for (s32 n = 0; n < SLOTS - 1; ++n) if (item_in(n) == id) return take_from(n, count, even_if_kept); return 0; }     // the last slot is never looked at
s32 count_of(s32 id) { for (s32 n = 0; n < word(SlotsUsed); ++n) if (item_in(n) == id) return byte(slot(n) + HOW_MANY); return 0; }
void set_count(s32 id, u32 count) { for (s32 n = 0; n < word(SlotsUsed); ++n) if (item_in(n) == id) w8(slot(n) + HOW_MANY, count); }

void empty_backpack() {
    w32(Unused, 0); w32(Chosen, 0); w32(RingAngle, 0); w8(Weapon, 0xff);
    for (s32 n = 0; n < SLOTS; ++n) { w16(slot(n), 0xffff); w8(slot(n) + HOW_MANY, 0); }
    for (u32 i = 0; i < 6; ++i) w8(ChosenIn + i, 0);
    constexpr u32 Arrow = 0x2000179;
    auto arrow = [&](u32 icon, u32 y) { const u32 file = to::find_file(Things); w32(icon + ICON_FILE, file); w32(icon + ICON_MODEL, Arrow); w32(icon + ICON_FLAGS, 0); w16(icon + SEEN, 0); w32(icon, 420 << 10); w32(icon + 4, y); w32(icon + 8, 200 << 10); };
    arrow(ArrowUp, 0x5000); arrow(ArrowDown, 0xc800); w16(ArrowDown + TURN_Y, 0x800);
    for (u32 icon : {LeftOne, RightOne}) {              // the two being combined; their files come later
        w32(icon, u32((icon == LeftOne ? -400 : 400) * 1024)); w32(icon + 4, u32(-130 * 1024)); w32(icon + 8, 210 << 10); w16(icon + TURN_X, 0xe7e); w16(icon + TURN_Z, 0xe60); w16(icon + SEEN, 0xff); w32(icon + ICON_MODEL, Arrow); w32(icon + ICON_FLAGS, 0);
    }
    w32(SlotsUsed, 0);
}
void give_start_items() { empty_backpack(); for (s32 id : {1, 0x1f, 0x20, 0x21, 8, 0x22, 5}) give_item(id, 1); }

struct Where { s32 layer, place; };
Where where_is(s32 id) {
    const s32 layer = s16(half(item(id) + ORDER) / 100) - 1; s32 place = 0;
    for (s32 n = 0; n < SLOTS - 1; ++n) { if (item_in(n) == id) return {layer, place}; if (layer_of(item_in(n)) == layer) ++place; }
    return {-1, -1};
}
struct LayerCount { s32 all = 0, usable = 0, first = 0; };      // first: only set if one is usable
bool in_ring(s32 id) { return !(item_flags(id) & IsWeapon) || used_by_player(id); }          // other characters' weapons are left out
LayerCount count_layer(s32 layer) {
    LayerCount c; for (s32 n = 0; n < word(SlotsUsed); ++n) if (const s32 id = item_in(n); layer_of(id) == layer) { if (in_ring(id) && c.usable++ == 0) c.first = n; ++c.all; }
    return c;
}
s32 top_layer() { s32 top = -1; for (s32 n = 0; n < SLOTS - 1; ++n) if (const s32 l = layer_of(item_in(n)); top < l) top = s8(l); return top; }

void build_ring() {
    const LayerCount c = count_layer(r8(Layer)); w32(InLayer, u32(c.all)); w32(Usable, u32(c.usable)); if (c.usable) w32(FirstSlot, u32(c.first));
    for (s32 i = 0; i < word(InLayer); ++i) {
        const u32 icon = Icons + u32(i) * ICON_BYTES; const s32 id = item_in(word(FirstSlot) + i);
        w32(icon + ICON_ITEM, u32(id)); w32(icon + ICON_FILE, to::find_file(r32(item(id) + FILE_))); w32(icon + ICON_MODEL, item_model(id)); w32(icon + ICON_FLAGS, 0); w16(icon + SEEN, 0xff);
    }
    const s32 at_first = byte(ChosenIn + r8(Layer)); w32(Chosen, u32(at_first)); w32(RingAngle, 0u - u32(times(quotient(0xfff, word(Usable)), at_first)));
}

// ---- Weapons
void choose_default_weapon() {
    auto carried_weapon = [] { for (s32 n = 0; n < SLOTS; ++n) if (const s32 id = item_in(n); item_flags(id) & IsWeapon && used_by_player(id)) { w8(Weapon, u32(id)); break; } };
    auto own = [](u32 id) { w8(Weapon, id); w32(Ammo, 0); };
    if (!r8(JustSaved)) switch (character()) {
        case 0: carried_weapon(); if (const u32 w = r8(Weapon); w - 1 > 2 && w != 0x33) w8(Weapon, level() == 2 ? 0 : u32(Compass)); break;
        case 1: own(0x1f); break;
        case 2: own(0x22); break;
        case 3: own(8); break;
        case 4: own(0x21); break;
        case 5: carried_weapon(); break;
    }
    if (byte(WeaponChanged) == 2) show_weapon(); else set_weapon(weapon());
}
void check_weapon() { if (!used_by_player(weapon())) choose_default_weapon(); }

void set_weapon_icon(s32 id) {                          // the counter's file, picture and colour
    constexpr u32 File = WeaponLayout + 4, Picture = WeaponLayout + 8, Tint = WeaponLayout + 12; const u32 layout = r32(Layout), picture = r32(item(id) + MODEL);
    auto tint = [](u32 r, u32 g, u32 b) { w8(Tint, r); w8(Tint + 1, g); w8(Tint + 2, b); }; auto kind = [](u32 k) { w32(WeaponKind, k); w32(Ammo, 0); };
    w32(File, r32(item(id) + FILE_)); w32(Picture, picture); tint(0x40, 0x40, 0x40);
    switch (picture) {
        case 0x20001ac: w32(WeaponKind, 4); break;
        case 0x20001ab: kind(7); break;
        case 0x20002b5: kind(8); break;
        case 0x2000281: kind(5); break;
        case 0x200014f: case 0x200018b: w32(Ammo, u32(count_of(id))); break;
        case 0x2000147: w32(File, 0); w32(Ammo, u32(word(CompassTime) / 30)); break;
        case 0x2000218: w32(File, 0); w32(Ammo, 0); break;
        case 0x200014d: w32(File, 0x1000057); w32(Picture, 0x2000281); w32(Ammo, 0); break;
        case 0x2000167: w32(File, 0x1000009); w32(Picture, 0x2000188); kind(0); w16(layout + 4 * LAYOUT_BYTES, 0x266); break;
        case 0x20002c1: w32(File, 0x100001e); w32(WeaponKind, 9); break;
        case 0x20002c2: w32(File, 0x100001e); w32(WeaponKind, 10); break;
        case 0x20002c3: w32(File, 0x100001e); w32(WeaponKind, 11); break;
        case 0x20002c8: w32(File, 0x1000009); if (const u32 k = r32(WeaponKind); k == 1) tint(0x40, 0x40, 0x80); else if (k == 2) tint(0x80, 0x40, 0x80); else if (k == 3) tint(0x80, 0x40, 0x40); break;
    }
    if (r8(Phase) != Combining && r8(Phase) != Combined && r8(Choices + r8(MenuLine)) && byte(OnlyItem) != 0x1e) { show_ammo(r16(Ammo)); show_weapon(); }
}

s32 combine(s32 a, s32 b) {                             // what they make, or -1
    const s32 which = find_pair(a, b); if (which == -1) return -1;
    auto all_of = [](s32 id) { return id == 2 || id == 3 || is_timed(id) || (id >= 0x3e && id <= 0x40) ? s8(count_of(id)) : s8(1); };      // ammunition is used up whole
    const s32 count_a = all_of(a), count_b = all_of(b); take_item(a, count_a, true); take_item(b, count_b, true);
    const u32 row = pair(which); const s32 made = word(row + MAKES); give_item(made, 1);
    auto staff = [&](u32 ammo, u32 kind) { w32(Ammo, ammo); show_ammo(ammo); w32(WeaponKind, kind); if (ammo > 1) give_item(made, s32(ammo) - 1); w8(Weapon, u32(made)); set_weapon(s8(made)); };
    switch (r32(row + THEN)) {
        case 1: staff(10, 1); break;
        case 2: staff(10, 2); break;
        case 3: staff(1, 3); break;
        case 4: case 5: case 6: w32(CompassTime, 3000); w8(Weapon, u32(made)); set_count(s8(made), 100); set_weapon(weapon()); show_ammo(u32(word(CompassTime) / 30)); break;
        case 7: staff(10, 9); break;
        case 8: staff(10, 10); break;
        case 9: staff(1, 11); break;
    }
    return word(row + MAKES);
}

enum Outcomes : s32 { WasUsed = 1, NothingToUseItOn = -1, NotNeeded = -10, IsAWeapon = -11 };
s32 apply_item(s32 id) {
    const u32 state = player_part(STATE); auto refused = [] { sound(Refused); return s32(NotNeeded); };
    if (((id == 0x0c || id == 0x19) && half(Health) > 99) || (id == 0x32 && !r8(Poison))) { say(0x90001d1); return refused(); }
    const s32 gone = take_item(id, 1, false); if (weapon() == id) w16(WeaponCount, u32(count_of(id)));
    s32 outcome = WasUsed; auto heal = [](s32 by) { add_half(Health, by); if (half(Health) > 100) w16(Health, 100); sound(Used); };
    switch (id) {
        case 1: case 2: case 3: case 8: case 0x1f: case 0x20: case 0x21: case 0x22: case 0x33: case 0x3e: case 0x3f: case 0x40: outcome = IsAWeapon; show_ammo(r16(Ammo)); w32(state + STATE_WANTED, 0x400001e); break;
        case 0x0c: heal(20); break;
        case 0x19: heal(10); break;
        case 0x1e: w8(Weapon, 0x1e); break;
        case 0x32: w8(Poison, 0); sound(Used); break;
        default: return weapon() ? refused() : s32(NotNeeded);
    }
    if (gone && weapon() == id) choose_default_weapon();
    return outcome;
}
s32 use_item(s32 id, s32 count) {
    const Block needed(8); w32(needed, u32(count)); w32(GivenBack, 0xffffffff); const u32 trigger = to::find_use_item_trigger(r32(Player), u32(id), needed);
    if (!(item_flags(id) & NeedsTrigger)) return apply_item(id);
    if (!trigger) { sound(Refused); if (weapon()) sound(Refused); return NothingToUseItOn; }
    const u32 placement = r32(trigger + PLACEMENT); take_item(id, half(placement + 0x20), false);
    if (const s32 back = half(placement + 0x22); back > 0) { const s32 many = half(placement + 0x24); w32(GivenBack, u32(back)); give_item(back, many); }
    to::entity_fire_links(trigger); if (weapon() == id) { add_half(WeaponCount, -s32(r16(needed))); show_weapon(); }
    return word(needed);
}

// ---- The backpack's screen
void stop_combining() { w8(First, 0xff); w8(Second, 0xff); }
void open_backpack() { w8(Phase, Browsing); w8(MenuLine, 0); stop_combining(); w8(Layer, 0); build_ring(); }
void leave_pause();
void close_backpack() { w32(Pressed, 0); w8(PackOpen, 0); w32(PackOpen + 6, 0); stop_combining(); to::sound_pause_all(0); leave_pause(); }
void show_in(u32 icon, s32 id) { w32(icon + ICON_FILE, to::find_file(r32(item(id) + FILE_))); }

void success_animation() {
    w8(WeaponChanged, 0); w32(LeftOne, 0); w32(RightOne, 0); const u32 file = to::find_file(Things);
    animated(FrontView, 0x100, tall(60), IconAway, file, 0x300003d, u32(half(Glow)) << 24 | 0x404040);
    const s32 now = word(Moment);
    if (now == 1) {
        add_half(Glow, 20); if (half(Glow) <= 240) return;
        w16(Glow, 0xff); w32(Moment, 2); const s32 made = s8(combine(byte(First), byte(Second))); w8(First, u32(made)); w8(Second, 0xff);
        show_in(LeftOne, made); w32(LeftOne + ICON_MODEL, item_model(byte(First)));
    } else if (now == 11) { add_half(Glow, -20); if (half(Glow) < 20) w32(Moment, 12); }
    else { if (now == 20) { w32(LeftOne, u32(-400 * 1024)); w32(RightOne, 400 << 10); close_backpack(); } add_to(Moment, 1); }
}
void go_to(Where w) { w8(Layer, u32(w.layer)); w32(Chosen, u32(w.place)); }
void slide_animation() {                                // the two come together
    add_to(LeftOne, 0x3555); add_to(RightOne, -0x3555); add_to(Moment, -1); if (r32(Moment)) return;
    if (byte(First) == NoItem) { w8(Phase, Browsing); stop_combining(); return; }
    go_to(where_is(byte(First))); w8(ChosenIn + r8(Layer), r8(Chosen)); w8(Phase, Combined); w32(SlotNow, 0); sound(Made); w16(Glow, 0); w32(Moment, 1);
}

bool lesson_allows(s32 id) { const s32 only = byte(OnlyItem); return !only || (only == 0x37 ? u32(id - 0x1c) < 2 : only == id); }
u32 grey(s32 shade) { return u32(shade & 0xff) * 0x10101; }
s32 item_menu(s32 n, bool choosing) {                   // the lines for one item, fading in and out; returns how many
    constexpr u32 LINE_BYTES = 12, WHEN_CHOSEN = 4, SHADE = 8; const s32 id = item_in(n); s32 count = 0, shade = 0xa0, y = 60; bool fading = false;
    set_style(FrontView, 8, 8, 0xc0c0c0, OwnWidths | Centred | FromMiddle); const Gliding fades(MenuLines);
    if (lesson_allows(id)) for (u32 i = 0; i < 5; ++i) {
        const s32 now = half(MenuLines + i * LINE_BYTES + SHADE);
        if (bit(s32(item_flags(id)), i) && used_by_player(id)) { w8(Choices + u32(count++), i); if (now < 0xa0) shade = now; } else if (now > 16) fading = true;
    }
    if (!count) { w8(Phase, Browsing); return 0; }
    if (fading) for (u32 i = 0; i < 5; ++i) {           // the lines of the item before go first
        const u32 line = MenuLines + i * LINE_BYTES; const s32 now = half(line + SHADE); if (!now) continue;
        if (now > 16) w16(line + SHADE, u32(now - 32));
        print(tall(y), grey(now), text(r32(line))); y += 15;
    } else for (s32 i = 0; i < count; ++i, y += 15) {
        const s32 choice = byte(Choices + u32(i)); const u32 line = MenuLines + u32(choice) * LINE_BYTES; if (half(line + SHADE) < 0xaa) add_half(line + SHADE, 0x40);
        if (choice == 4) shade = 60;
        if (r8(MenuLine) == i && choosing) { shade = 0x80; print(tall(y), 0x282800 | (u32((cosine((r32(Beat) & 31) * 128) >> 6) + 0xa0) & 0xff), text(r32(line + WHEN_CHOSEN))); }
        else print(tall(y), grey(shade), text(r32(line)));
    }
    return count;
}

void fade(u32 icon, bool in) { const s32 v = half(icon + SEEN) + (in ? 0x40 : -0x40); w16(icon + SEEN, u32(v > 255 ? 255 : v < 0 ? 0 : v)); }
bool stick(u32 axis, s32 direction) { return direction > 0 ? half(axis) > Pushed : half(axis) < -Pushed; }
bool stick_centred(u32 axis) { return s16(magnitude(half(axis))) < Pushed; }

s32 draw_ring(s32 at_rest) {                            // returns the slot of the item in front, if the ring stands still
    s32 front = word(SlotNow), k = 0; const Gliding turning(Icons);
    for (s32 i = 0; i < word(InLayer); ++i) {
        const u32 icon = Icons + u32(i) * ICON_BYTES; const s32 id = item_in(i + word(FirstSlot)); if (!in_ring(id)) continue;
        if (!used_by_player(id)) w16(icon + SEEN, 0x80);
        const u32 angle = u32(times(quotient(0xfff, word(Usable)), k)) + r32(RingAngle);
        w32(icon, u32(sine(angle) * -100)); w32(icon + 8, u32(cosine(angle) * -40 + (300 << 10))); w32(icon + 4, u32(cosine(angle) * 12 - (10 << 10))); w16(icon + TURN_Z, 0);
        if (k == word(Chosen) && word(RingAngle) == at_rest) { front = i + word(FirstSlot); w32(SlotNow, u32(front)); add_to(ShownFor, 100); w16(icon + TURN_Z, u32(cosine((r32(Beat) & 63) * 64) >> 4)); }
        const s32 n = i + word(FirstSlot); ++k; draw_icon_fast(icon, item_colour(item_in(n), half(Icons + u32(n) * ICON_BYTES + SEEN)));       // the original looks up how solid it is by slot, not by place in the ring
        if (word(Usable) <= k) break;
    }
    return front;
}
constexpr u32 PackColour = 0xa0a0a0, TallLetters = Times | 0x100100;
void print_name(s32 n) {
    print({u32(tall(180)) | AtY, PackColour | Colour, TallLetters}, r32(item(item_in(n)) + NAME) ? text(r32(item(item_in(n)) + NAME)) : text(0));
    if (is_timed(item_in(n))) guest(sprintf_, Letters, SecondsFormat, u32(word(CompassTime) / 30));
    else if (const s32 many = byte(slot(n) + HOW_MANY); many > 1) guest(sprintf_, Letters, CountFormat, u32(many)); else return;
    print({u32(tall(192)) | AtY, PackColour | Colour, TallLetters}, Letters);
}
void load_for(u32 icon, s32 id) {
    const u32 file = to::find_file(r32(item(id) + FILE_)); w32(icon + ICON_FILE, file); if (!loaded(file)) to::file_load(file, 5);
}

enum Next : u8 { GoesOn, IsDone, Closes };
Next choose_second(s32 n) {
    if (byte(OnlyItem) == 1) { stop_combining(); w8(Phase, Browsing); sound(Refused); }
    if (r32(Steps) % 30 > 5) { print(tall(60), PackColour, text(0x90002a2)); print(tall(74), PackColour, text(0x90002a3)); }
    if (!pressed(Accept)) return GoesOn;
    if (find_pair(byte(First), item_in(n)) == -1) { sound(NoPair); return IsDone; }
    if (byte(OnlyItem) && byte(OnlyItem) != byte(Second)) { sound(Refused); return GoesOn; }
    sound(Used); const s32 id = s8(item_in(n)); w8(Second, u32(id)); load_for(RightOne, id); w32(RightOne + ICON_MODEL, item_model(byte(Second))); w32(Moment, 30);
    const bool fits = find_pair(byte(First), byte(Second)) != -1; w8(Phase, Sliding); if (!fits) sound(NoPair);
    return IsDone;
}
Next run_menu(s32 n) {
    const s32 count = item_menu(s8(n), true) & 0xff; if (!count) return IsDone;
    if (byte(StickCentred)) {
        if (pressed(Up) || stick(StickY, 1)) { const s32 was = r8(MenuLine), to = was ? was - 1 : 0; w8(StickCentred, 0); w8(MenuLine, u32(to)); if (to != was) sound(LayerMoves); }
        if (pressed(Down) || stick(StickY, -1)) {
            const s32 was = r8(MenuLine), to = was + 1 < count - 1 ? was + 1 : count - 1; w8(StickCentred, 0); w8(MenuLine, u32(to));
            if (item_in(n) == 0x38 || item_in(n) == 0x1e) { w8(MenuLine, 0); sound(Refused); return IsDone; }
            if (to != was) sound(LayerMoves);
        }
    }
    if (!pressed(Accept)) return GoesOn;
    switch (byte(Choices + r8(MenuLine))) {
        case 0: {
            const s32 id = item_in(n), many = byte(slot(word(Chosen) + word(FirstSlot)) + HOW_MANY); w8(Phase, Browsing); if (use_item(id, many) < 0) return IsDone;
            if (word(GivenBack) == -1) return Closes;
            go_to(where_is(word(GivenBack))); build_ring(); stop_combining(); return IsDone;
        }
        case 1: { const s32 id = s8(item_in(n)); w8(Weapon, u32(id)); set_weapon(id); w8(Phase, Browsing); sound(WeaponTaken); return Closes; }
        case 2: {
            if (byte(OnlyItem) == 1) { sound(Refused); break; }
            sound(Used); if (byte(First) != NoItem) break;
            const s32 id = s8(item_in(n)); w32(RightOne, 400 << 10); w8(Phase, Combining); w32(LeftOne, u32(-400 * 1024)); w8(First, u32(id)); load_for(LeftOne, id); w32(LeftOne + ICON_MODEL, item_model(byte(First)));
        }
    }
    return GoesOn;
}
bool change_layer(s32 by) {                             // to the next one that holds something
    const u32 was = r8(Layer); w8(StickCentred, 0); w8(ChosenIn + was, r8(Chosen));
    for (;;) { const s32 now = r8(Layer); if (now == (by > 0 ? 5 : 0)) { w8(Layer, was); return false; } w8(Layer, u32(now + by)); if (count_layer(r8(Layer)).all) break; }
    sound(LayerMoves); build_ring(); return true;
}
void turn_ring(s32 by) {
    w8(StickCentred, 0); w32(ShownFor, 0); add_to(Chosen, by); const s32 now = word(Chosen), count = word(Usable);
    if (by > 0) { if (now >= count) w32(Chosen, 0); } else if (now < 0) w32(Chosen, u32(count - 1));
    w32(TurnsDown, by > 0); if (word(Usable) > 1) sound(RingTurns);
}
Next browse(s32 n) {
    w8(MenuLine, 0);
    if (byte(StickCentred)) {
        if (pressed(Left) || stick(StickX, -1)) turn_ring(1);
        if (pressed(Right) || stick(StickX, 1)) turn_ring(-1);
        if ((pressed(Up) || stick(StickY, 1)) && change_layer(1)) return IsDone;
        if ((pressed(Down) || stick(StickY, -1)) && change_layer(-1)) return IsDone;
    }
    if (!pressed(Accept) || r8(Phase) != Browsing) return GoesOn;
    const s32 id = item_in(n), only = byte(OnlyItem); const bool allowed = used_by_player(id) && (!only || (only == 0x37 ? u32((id & 0xffff) - 0x1c) < 2 : only == id));
    if (allowed) sound(MenuOpens); w8(Phase, InMenu); if (!allowed) sound(Refused);
    return IsDone;
}

Next run_backpack() {
    const s32 step = quotient(0xfff, word(Usable)), at_rest = s32(0u - u32(times(step, word(Chosen)))), off = turn_between(word(RingAngle), at_rest), speed = quotient(0xfff, s32(plus(r32(Usable) << 3, 0u - r32(Usable))));
    if (stick_centred(StickX) && stick_centred(StickY)) w8(StickCentred, 1);
    const bool lesson = level() == 2;
    if (lesson) guest(lesson_backpack, u32(item_in(word(SlotNow))), r8(Phase) == Combining); else w8(OnlyItem, 0);
    style(0xc0c0c0); print(tall(208), PackColour, text(lesson && half(LessonStep) && half(LessonStep) != 8 ? 0x9000259 : 0x9000244));
    if (pressed(Select) && r8(Phase) < Combining && (level() != 2 || (half(LessonStep) != 9 && half(LessonStep) != 5))) return Closes;
    if (byte(First) != NoItem) draw_icon_fast(LeftOne, item_colour(byte(First), 255));
    if (byte(Second) != NoItem) draw_icon_fast(RightOne, item_colour(byte(Second), 255));
    if (r8(Phase) == Combined) { success_animation(); return IsDone; }
    if (r8(Phase) == Sliding) { slide_animation(); return IsDone; }
    if (magnitude(off) < speed) w32(RingAngle, u32(at_rest)); else add_to(RingAngle, r32(TurnsDown) ? -speed : speed);
    const s32 top = top_layer(); if (top == -1) { guest(debug_message, 1, NoLayers); return IsDone; }      // the original stopped here for ever; the backpack is never empty
    auto bob = [] { return sine((r32(Beat) & 63) * 64) * 4; };
    w32(ArrowUp + 4, u32(0x1000 - bob())); fade(ArrowUp, r8(Layer) < top); draw_icon_fast(ArrowUp, Grey);
    w32(ArrowDown + 4, u32(0xf000 + bob())); fade(ArrowDown, r8(Layer) != 0); draw_icon_fast(ArrowDown, Grey);
    const s32 n = draw_ring(at_rest); print_name(n);
    if (word(Chosen) < 0) w32(Chosen, r32(Usable) - 1); if (word(Chosen) >= word(Usable)) w32(Chosen, 0);
    if (r8(Phase) == Combining) if (const Next next = choose_second(n); next != GoesOn) return next;
    if (r8(Phase) == InMenu || r8(Phase) == InMenu + 1) if (const Next next = run_menu(n); next != GoesOn) return next;
    if (r8(Phase) == Browsing) item_menu(s8(n), false);
    if (r8(Phase) == Browsing || r8(Phase) == Combining) if (const Next next = browse(n); next != GoesOn) return next;
    if (!pressed(Cancel)) return IsDone;
    if (r8(Phase) == Browsing) return Closes;
    stop_combining(); w8(Phase, Browsing); return IsDone;
}
void backpack_screen() { if (run_backpack() == Closes) close_backpack(); }

void check_backpack_opens() {
    if (!pressed(Select) || r8(Paused) || r8(RadioOpen) || r8(PackOpen)) return;
    const u32 state = player_part(STATE); constexpr u32 Dying = 14, Swinging = 7; for (u32 kind : {Dying, Swinging}) if (is(r32(state + STATE_NOW), kind) || is(r32(state + STATE_WANTED), kind)) return;
    const u32 body = player_part(BODY); if (r8(PackOpen) || to::view_get_top(LevelView) || r8(body + 0x7a) == 0x30) return;
    if ((level() == 5 && r32(LevelBusy)) || r8(LevelView + ViewFade) || !to::can_pause()) return;
    const s32 now = level(); if (now < 0 || now > 14 || now == 1 || now == 4 || now == 8 || now == 13 || (now == 2 && half(LessonStep) && half(LessonStep) != 7)) return;
    to::sound_pause_all(1); open_backpack(); w8(NextMode, PackMode); w32(Ending, 2); w8(NextIsNew, 1); w32(StaysFor, 0); sound_of_player(PackOpens); w8(PackOpen, 1);
}

// ---- The compass
void update_compass() {
    if (level() == 13 || level() == 8 || r8(PackOpen) || r8(RadioOpen) || r8(Paused) || r32(GameFlags) & 1) return;
    w8(WeaponChanged, 0); if (byte(player_part(CONTROL) + 0x69) == 1) return;
    const u32 body = player_part(BODY), file = to::find_file(Things); if (!loaded(file)) return;
    const u32 anim = is_timed(weapon()) ? 0x300000f : 0x300000e; if (weapon() == Compass) show_ammo(0);
    const u32 frame = to::anim_frame_offset_data(file, anim, 0); if (!frame) return;
    if (is_timed(weapon())) {
        add_to(CompassTime, -1);
        if (!r32(CompassTime)) { set_count(weapon(), 1); take_item(weapon(), 1, true); give_item(Compass, 1); w8(Weapon, u32(Compass)); set_weapon(Compass); }     // it becomes the plain one again
        else { const u32 seconds = u32(word(CompassTime) / 30); show_ammo(seconds); set_count(weapon(), seconds); }
    }
    const u32 needle = frame + 0x18; const s32 now = s32(r32(needle) >> 22) * 4;      // its angle is in the animation's own data
    if (!r32(NeedleSet)) { w32(NeedleSet, 1); w32(NeedleTo, u32(half(body + 0x2c))); }
    const s32 id = weapon(); const u32 list = id == CompassForPlaces ? 11 : 4, kind = id == CompassForMonsters ? 108 : id == CompassForPlaces ? 12 : 2;
    if (id == Compass) w32(NeedleTo, u32(half(body + 0x2c)));
    else {
        u32 nearest = 0; s32 best = -1; auto counts = [&](u32 e) { if (id == CompassForMonsters) return true; if (id == CompassForPlaces) return half(r32(e + PLACEMENT) + 0x1a) != 0; const s32 what = half(r32(e + BODY) + 0x6e); return what == 0x18 || what == 0x3a; };
        for (u32 e = r32(Lists + list * 4); e; e = r32(e + 0x40 + list * 8)) if (r8(e + CLASS) == 4 && r8(e + KIND) == kind && counts(e))
            if (const s32 far = math::distance(math::load_vector(body), math::load_vector(r32(e + BODY))); (far < best || best < 0) && far < 0x32000) { best = far; nearest = e; }        // whole units: nothing is ever beyond this limit
        if (nearest) {
            const u32 eye = r32(r32(Camera) + BODY), to = r32(nearest + BODY), looks_at = player_part(CONTROL); const s32 x = word(eye), y = word(eye + 4);
            const s32 view = s16(math::angle_of(difference(word(looks_at + 0x2c), y), difference(word(looks_at + 0x28), x))), there = s16(math::angle_of(difference(y, word(to + 4)), difference(x, word(to))));
            w32(NeedleTo, u32(0x800 - turn_between(view, there)));
        } else add_to(NeedleTo, 100);                   // nothing there: it spins
    }
    s32 turn = turn_between(word(NeedleTo), now); turn = turn > 50 ? 50 : turn < -50 ? -50 : turn;
    w32(CompassShown, anim); w32(needle, (r32(needle) & 0x3fffff) | u32((now + turn) >> 2) << 22);
}
void poison_tint() {
    auto tint = [](u32 r, u32 g) { w8(HealthColour, r); w8(HealthColour + 1, g); w8(HealthColour + 2, 0); };
    if (!r8(JustSaved)) { w8(Poison, 0); tint(0x40, 0); } else if (byte(Poison) > 0) tint(0, 0x80);
}

// ---- The eight movie pieces: they come out with the backpack or the pause menu, and when one is found
void init_pieces() { for (u32 a = PiecesOut; a < PiecesTold; a += 4) w32(a, 0); w32(PiecesTold, r8(MoviePieces + u32(level())) == 255); }
void draw_pieces(bool playing) {
    const u32 found = r8(MoviePieces + u32(level())); constexpr s32 HalfTurn = 0x800, Down = 0x400;
    if (r32(PiecesWere) && !playing) {
        if (!r32(PiecesOut)) { w32(PiecesOut, 1); w32(PiecesTurn, 0x1000); w32(NewPiece, 0xffffffff); }
        if (word(PiecesSlide) > Down) w32(PiecesSlide, u32(HalfTurn - word(PiecesSlide)));
    }
    w32(PiecesWere, playing); if (!r32(PiecesOut)) { w32(PiecesTurn, 0); w32(PiecesSlide, 0); w32(PiecesAll, 0); return; }
    bool told = false;
    if (word(PiecesSlide) < Down) { add_to(PiecesSlide, 0x40); w32(PiecesWait, 25); }
    else if (word(PiecesTurn) < 0x1000) add_to(PiecesTurn, 0x40);
    else if (found == 255 && !r32(PiecesAll)) {         // the last one: all turn once more and get new faces
        w32(PiecesAll, 1); w32(PiecesTurn, 0x40); if (playing) { if (r32(PiecesTold)) told = true; else { sound_of_player(AllPiecesFound); say(0x90001cf); } }
    } else if (playing) {
        const s32 left = word(PiecesWait); w32(PiecesWait, u32(left - 1));
        if (left < 0) { if (r32(PiecesAll)) w32(PiecesTold, 1); add_to(PiecesSlide, 0x40); if (word(PiecesSlide) > HalfTurn) w32(PiecesOut, 0); }
    }
    if (told || r32(PiecesTold)) { w32(PiecesTurn, 0x1000); w32(PiecesAll, 1); }
    const s32 y = (sine(r32(PiecesSlide)) * 60 >> 12) - 30; const u32 file = to::find_file(0x1000087);
    for (u32 i = 0; i < 8; ++i) {
        const u32 turn = i == r32(NewPiece) || r32(PiecesAll) ? r32(PiecesTurn) : 0, colour = bit(s32(found), i) ? White : 0x40808080, faces = r32(PiecesAll) && word(PiecesTurn) > 0x400 ? PieceModels : PieceModelsBefore;
        model(FrontView, across(s32(i) * 18 - 63), middle(y), IconAway, file, r32(faces + i * 4), colour, turn);
    }
}

// ---- The counters
u32 row(s32 n) { return Rows + u32(n) * ROW_BYTES; }
s32 row_count() { return byte(RowCount); }
s32 height_of(s32 line) { return times(line, LineHeight) + FirstLine; }
void show_rows(u32 which) { for (s32 n = 0; n < row_count(); ++n) if (which >> n & 1 && byte(row(n) + SHOWN) != 1) { w32(row(n) + WAIT, 5); w8(row(n) + SHOWN, 1); } }
void show_weapon() { show_rows(0x10); }
void init_rows(u32 layout, s32 count) {                 // layout: the level's list of counters
    for (s32 n = 0; n < 12; ++n) to::free_memory_later(r32(row(n) + MESH));
    w32(Layout, layout); w8(RowCount, u32(count));
    auto clear = [](u32 r, u32 height) { w8(r + SHOWN, 0); w32(r + OUT, Gone); w32(r + SWING, 0); w32(r + HEIGHT, height); w32(r + LINE, 0xffffffff); w8(r + PAUSE, 0); w32(r + WAIT, 0); };
    for (s32 n = 0; n < 12; ++n) clear(row(n), 0);
    for (s32 n = 0; n < count; ++n) {
        const u32 r = row(n), l = layout + u32(n) * LAYOUT_BYTES; clear(r, u32(NoHeight)); w8(r + NUMBER, r8(l + 2));
        const bool left = half(l) == -0x300; if (!left) w16(l, 0x266); w8(r + SIDE, left); w8(r + AWAY_TO, left ? 1 : 0xff);
    }
}
constexpr u32 FifthNumber = 5;                          // this counter gives way to the others
u32 fifth_row() { for (s32 n = 0; n < row_count(); ++n) if (r8(row(n) + SHOWN) && r8(row(n) + NUMBER) == FifthNumber) return row(n); return 0; }
s32 fifth_height() { const u32 r = fifth_row(); return r ? word(r + HEIGHT) : -1; }
void fifth_to_second_line() { if (fifth_height() == -1 || fifth_height() >= height_of(1)) return; const u32 r = fifth_row(); if (!r) return; w32(r + LINE, 1); if (word(r + OUT) == Gone) w32(r + HEIGHT, u32(height_of(1))); }
void stack_rows() {                                     // the others on the left keep off the second line
    auto other = [](u32 r, u32 line) { return r8(r + SIDE) && r32(r + LINE) == line && r8(r + NUMBER) != FifthNumber; };
    for (s32 n = 0; n < row_count(); ++n) {
        const u32 r = row(n); if (!other(r, 1)) continue;
        w32(r + LINE, 0); for (s32 i = 0; i < row_count(); ++i) if (other(row(i), 0)) w32(r + LINE, 2);        // it meets itself there, so always 2
        if (word(r + OUT) == Gone) w32(r + HEIGHT, u32(height_of(word(r + LINE))));
    }
}
s32 take_line(s32 n) {
    u32 taken = 0; for (s32 i = 0; i < row_count(); ++i) if (r8(row(i) + SIDE) == r8(row(n) + SIDE) && i != n && word(row(i) + OUT) != Gone) taken |= 1u << (r32(row(i) + LINE) & 31);
    s32 line = 0; while (taken >> (line & 31) & 1) ++line;
    w32(row(n) + LINE, u32(line)); return height_of(line);
}
void leave_line(s32 n) {
    bool fifth = false; for (s32 i = 0; i < row_count(); ++i) if (i != n && r8(row(i) + SIDE) && r32(row(i) + LINE) == 1 && r8(row(i) + NUMBER) == FifthNumber) fifth = true;
    const u32 side = r8(row(n) + SIDE);
    for (s32 i = 0; i < row_count(); ++i) if (const u32 r = row(i); i != n && r8(r + SIDE) == side && (!side || word(r + LINE) < 1 || !fifth) && word(row(n) + LINE) < word(r + LINE)) add_to(r + LINE, -1);
    w32(row(n) + LINE, 0xffffffff);
}
void slide_lines() {
    for (s32 n = 0; n < row_count(); ++n) {
        const u32 r = row(n); if (word(r + LINE) == -1) continue;
        const s32 now = word(r + HEIGHT), to = height_of(word(r + LINE)); w32(r + HEIGHT, u32(magnitude(difference(now, to)) - 38 < 38 ? to : now < to ? now + 38 : now - 38));
    }
}
void update_rows() {
    for (s32 n = 0; n < row_count(); ++n) {
        const u32 r = row(n), which = r8(r + NUMBER);
        if (which == 2) {                               // the weapon: out with the old one, then in with the new one
            if (byte(WeaponChanged) == 2) { w8(r + SHOWN, 1); if (word(r + OUT) < 10) w8(WeaponChanged, 3); }
            const s32 change = byte(WeaponChanged);
            if ((change == 1 || change == 3) && word(r + OUT) < 0x7f) {
                w32(r + WAIT, 0); add_to(r + OUT, 12);
                if (word(r + OUT) > 0x7e) { if (change == 3) choose_default_weapon(); set_weapon(weapon()); w32(r + OUT, 0x7f); w8(WeaponChanged, 0); w32(r + SWING, 0); w8(r + SHOWN, 1); w8(r + PAUSE, 20); w32(r + WAIT, 1); }
            }
        }
        const u32 real = Numbers + which * 2, seen = NumbersShown + which * 2; if (half(real) == half(seen)) continue;
        if (!r8(r + SHOWN)) { w8(r + SHOWN, 1); w32(r + WAIT, 5); }
        if (byte(r + SHOWN) == 1 && !r32(r + WAIT)) { w8(r + PAUSE, 20); w32(r + WAIT, 1); if (half(seen) < half(real)) add_half(seen, 1); if (half(real) < half(seen)) add_half(seen, -1); }
    }
    auto out = [](u32 r) { w32(r + OUT, u32(Gone - sine(u32(times(word(r + SWING), 11))) / 32)); };
    for (s32 n = 0; n < row_count(); ++n) {
        const u32 r = row(n);
        if (r8(r + SHOWN)) {
            if (word(r + WAIT) < 1) { w8(r + PAUSE, 20); w32(r + WAIT, 0); w8(r + SHOWN, 0); }
            else { out(r); if (word(r + SWING) < 90) add_to(r + SWING, 5); else add_to(r + WAIT, -1); }
        } else if (r8(r + PAUSE)) w8(r + PAUSE, r8(r + PAUSE) - 1u);
        else if (word(r + WAIT) < 5) { out(r); if (word(r + SWING) < 1) add_to(r + WAIT, 1); else add_to(r + SWING, -5); }
        else if (r32(r + MESH)) to::free_memory_later(r32(r + MESH));
        if (word(r + OUT) == Gone) { if (word(r + HEIGHT) != NoHeight) { leave_line(n); w32(r + HEIGHT, u32(NoHeight)); } }
        else if (word(r + HEIGHT) == NoHeight) w32(r + HEIGHT, u32(take_line(n)));
    }
    slide_lines();
}

void draw_compass(u32 view) {
    const u32 file = to::find_file(Things), colour = weapon() == CompassForMonsters ? 0xff804080 : weapon() == CompassForPlaces ? 0xff804040 : weapon() == CompassTimed ? 0xff404080 : Grey;
    animated(view, 441, middle(145), IconAway, file, r32(CompassShown), colour); const s32 seconds = half(WeaponShown); if (colour == Grey || seconds <= 0) return;
    const s32 count = write_number(seconds); const u32 font = to::find_file(Digits); digits(view, middle(99), font, count, [](s32 i) { return 96 + i * 14; });
}
u32 doubled(u32 colour) { u32 v = colour & 0xff000000; for (int i = 0; i < 24; i += 8) { const u32 c = (colour >> i & 255) * 2; v |= (c > 255 ? 255 : c) << i; } return v; }
s32 swing(u32 angle) { return cosine(angle) / 32; }

void draw_row(u32 view, u32 away, s32 n) {
    const u32 r = row(n); if (word(r + OUT) >= 0x7f) return;
    const Gliding here(r, true);
    const u32 layout = r32(Layout) + u32(n) * LAYOUT_BYTES, which = r8(r + NUMBER) * 2; const s32 slide = times(word(r + OUT), byte(r + AWAY_TO)), y = times(word(r + HEIGHT), 120) >> 10;
    s32 value = half(NumbersShown + which), x = (half(layout) * 5 >> 5) + 160 - slide; if (n == 4 && is_timed(weapon())) value = 0;
    const u32 colour = r32(layout + 12); u32 file = to::find_file(r32(layout + 4)); const u32 picture = r32(r32(Layout) + u32(n) * LAYOUT_BYTES + 8), sort = picture & 0xff000000, steps = r32(Steps);
    if (sort == 0x2000000) {
        s32 turn = 0;
        switch (picture) {
            case 0x200010c: turn = s32(0u - steps) * 64; break;
            case 0x2000189: case 0x2000160: turn = s32(steps * 64); break;
            case 0x20002ba: turn = swing((steps & 127) * 32); file = r32(r32(PlayerBody) + 0x58); break;       // the player's own head
            case 0x20002f3: turn = swing((steps & 127) * 32); break;
            case 0x20002cd: turn = swing((steps & 63) * 64); break;
        }
        w32(IconMesh, r + MESH); model(view, across(x - 160), middle(y + 120), away, file, picture, colour, u32(turn));
        if (n == 4 && (value == 0 || value == 1 || (value < 2 && value < half(Numbers + r8(r + NUMBER) * 2)))) return;      // a single weapon has no number
    }
    if (sort == 0x3000000) { if (picture == 0x300001c) file = r32(r32(PlayerBody) + 0x58); animated(view, across(x - 160), middle(y + 120), away, file, picture, colour); }
    else if (sort == 0x5000000) {
        sprite(view, (half(r32(Layout) + u32(n) * LAYOUT_BYTES) >> 2) - (times(word(r + OUT), byte(r + AWAY_TO)) - 224), y + 104, file, picture, 0, 409, doubled(colour));
        if (const u32 which_now = r8(r + NUMBER); which_now == 3 || which_now == 4) if (const s32 left = half(NumbersShown + which_now * 2); u32(left - 1) < 9 && r32(Beat) & (left < 4 ? 3 : 4)) return;     // nearly over: it blinks
    }
    if (!picture) x -= 16;
    const s32 count = write_number(value < 0 ? 0 : value), top = middle(y + 103); const u32 font = to::find_file(Digits);
    digits(view, top, font, count, [&](s32 i) { return x + 10 + i * 14 - 160; });
    if (r32(r32(Layout) + u32(n) * LAYOUT_BYTES + 8) != 0x2000189) return;
    sprite(view, across(count * 14 + x - 150), top, font, DigitPictures, 10, 0x100, White);                 // a stroke, and how many there are in all
    const s32 more = write_number(word(AllPieces)); digits(view, top, font, more, [&](s32 i) { return (i + count + 1) * 14 + x - 150; });
}
enum Wheres : u32 { InGame, InPause, InBackpack };
void draw_counters(u32 where) {
    if (r32(GameFlags) & 1 || (r32(Player) && r8(player_part(BODY) + 0x79) == 0x35)) return;
    setup_camera(52); const s32 now = level(); const bool own_places = now == 8 || now == 13 || now == 14 || now == 3 || now == 2 || now == 4;
    if (where == InPause) {
        u32 which = now == 2 || now == 3 ? 0x1b : 0x1f; if (now == 14) which = r32(LevelCounter) ? 0x5b : 0x1b;
        if (is_timed(weapon())) which &= ~0x10u; if (half(Numbers + 8) != 99) which |= 0x20; if (level() == 4 && !half(Numbers + 18)) which &= ~4u;
        if (!own_places) fifth_to_second_line(); show_rows(which); if (!own_places) stack_rows(); draw_pieces(false);
    }
    u32 view = LevelView, away = 0;
    if (where == InGame) {
        if (r32(PiecesSlide) && !own_places) { fifth_to_second_line(); stack_rows(); }
        view = FrontView; away = IconAway; draw_pieces(true);
        if (r8(HandMeter)) model(view, 71, middle(150), away, to::find_file(Things), 0x2000169, Grey);
        if (r32(CompassShown)) draw_compass(view);
    }
    w8(HandMeter, 0); w32(CompassShown, 0);
    for (s32 n = 0; n < row_count(); ++n) draw_row(view, away, n);
    if (weapon() == Compass || is_timed(weapon())) update_compass();
}

// ---- Texts and messages
u32 find_text(u32 id) { u32 t = r32(TextTables + u32(level()) * 4); while (half(t) != LastText && u32(half(t)) != (id & 0xffff)) t += TEXT_BYTES; return t; }
u32 now_said() { return find_text(r32(Line)); }
void break_lines() {                                    // a space becomes 0xff where the next line starts
    u32 a = r32(now_said() + LETTERS); s32 count = 0; bool space = false;
    for (u8 c; (c = r8(a)) != 0; ++a) {
        if (c == ' ') space = true;
        ++count; if (c != 0xff) { if (count < 40 || !space) continue; while (r8(a) != ' ') --a; w8(a, 0xff); }
        space = false; count = 1; add_to(Breaks, 1);
    }
    w32(LetterCount, 0); for (a = r32(now_said() + LETTERS); r8(a); ++a) add_to(LetterCount, 1);
}
void start_message(u32 id) {
    if (guest(load_queue_busy)) { w32(LaterLine, id); return; }
    w32(LaterLine, 0); w32(Speaking, 0); w32(Line, id & 0xffff); w32(Alone, 0); const Block found(8); to::speech_get_clip(id & 0xffff, found, Tick);
    enum : u32 { Stop = 4, WhilePaused = 0x41, WithTheGame = 0x81 };
    if (const s32 clip = word(found); clip != -1) {
        speech(Stop, 0); if (byte(now_said() + SPEAKER) == -1) { speech(WhilePaused, u32(clip)); w8(Busy, 0); return; }     // only heard
        if (r32(now_said() + HOLDS_GAME)) { speech(WhilePaused, u32(clip)); w32(Alone, 1); } else speech(WithTheGame, u32(clip));
    }
    for (u32 a : {StaysFor, Typed, LineNow, Ending, Breaks, ShownThing, ShownModel, TypeTime}) w32(a, 0);
    w8(Busy, 1); break_lines();
}
void update_message() {
    if (r32(LaterLine)) { if (guest(load_queue_busy)) return; guest(message_start, r32(LaterLine)); }
    if (r8(Paused)) return;
    if (const u32 scene = r32(SceneCamera); (pressed(Cancel) || (pressed(Accept) && !r8(Busy))) && scene && r32(scene + 4) & 0x2000000) {      // skips a scene
        guest(camera_end); w32(StaysFor, 0); w32(scene, r32(scene) | 0x200); w32(SceneCamera, 0); w32(Ending, 2); w32(r32(Player), r32(r32(Player)) | 0x20); w32(Pressed, 0); w32(Held, 0);
    }
    const bool odd = r16(PicturesDrawn) & 1; w8(Blinks, odd); w32(CanSkip, 0); if (!r8(Busy)) return;
    const s32 speaker = byte(now_said() + SPEAKER); auto skipped_by = [](u32 buttons) { return (r32(buttons) & Accept) && r32(now_said() + NOT_SKIPPED) != 1; };
    if (speaker != -1 && speaker != 0x1a && !r32(Alone) && odd) { w32(CanSkip, 1); if (pressed(Cancel) && r32(now_said() + NOT_SKIPPED) != 1) { w32(Pressed, 0); w32(Held, 0); w32(Ending, 2); w32(StaysFor, 0); } }
    if (r32(StaysFor)) { if (!odd) add_to(StaysFor, -1); if (skipped_by(Pressed)) w32(StaysFor, 0); }
    else if (r32(Ending) == 0) {                        // types: as many letters a step as end with the voice
        if (skipped_by(Held)) add_to(Typed, 1);
        if (!r32(Tick)) { w32(EveryOther, u32(1 - word(EveryOther))); if (r32(EveryOther)) add_to(Typed, 1); return; }
        while (word(TypeTime) > 0) { add_to(TypeTime, -word(Tick)); add_to(Typed, 1); }
        add_to(TypeTime, word(LetterCount));
    } else if (r32(Ending) == 2) { w8(Busy, 0); speech(4, 0); w32(Speaking, 0); }
}
s32 print_lines(s32 x, s32 y, u32 letters, s32 most, s32 skip) {       // returns how many whole lines there were
    s32 lines = 0, shown = 0; w8(AllTyped, 0);
    for (;; ++lines, --skip, y += 12) {
        u32 a = letters, wide = 0; u8 c; for (;;) { c = r8(a++); if (!c || c == '\n' || c == '\r' || c == 0xff || shown >= most) break; ++shown; ++wide; }
        if (skip < 0) print({(u32(tall(y)) & 0xffff) | AtY, (u32(x) & 0xffff) | AtX, (wide & 0xffff) | Most, How | Centred}, letters);
        if (!c) w8(AllTyped, 1); if (c != 0xff) return lines;
        letters = a;
    }
}
u32 with_own_buttons(u32 from) {                        // the lesson names the buttons of the layout that was chosen
    u32 to = Letters; for (; r8(from); ++from, ++to) { const u8 c = r8(from); w8(to, c); for (u32 i = 0; i < 12; ++i) if (r8(ButtonLetters + i * 3) == c) w8(to, r8(ButtonLetters + i * 3 + r8(Layout_))); }
    w8(to, 0); return Letters;
}
void draw_message() {
    s32 x = half(FrontView + ViewMiddle); w8(BoxOn, 0); if (r8(Paused) || !r8(Busy)) return;
    s32 up = to::view_get_top(LevelView) ? 19 : 0; if (byte(PackOpen) == 1) up = 160;
    w32(BoxEdges, 16 << 10); w32(BoxEdges + 4, u32(tall(180 - up) * 1024)); w32(BoxEdges + 8, 496 << 10); w32(BoxEdges + 12, u32(tall(220 - up) * 1024)); w8(BoxOn, 1);
    const s32 lines = word(Breaks), line = word(LineNow), y = lines == 0 ? 191 : lines == 1 ? 185 : lines == 2 || line < 3 ? 179 : 203 - line * 12;       // three lines fit
    if (const s32 who = byte(now_said() + SPEAKER)) {
        const u32 body = player_part(BODY); constexpr u32 Player_ = 1, NoFace = 2, Radio = 0x19, Thing = 0x1a, Face = 0x5000052; x -= 32; const s32 icon_y = tall(201 - up);
        if (who == Radio) animated(FrontView, 454, icon_y, IconAway, to::find_file(Things), 0x3000020, Grey);
        else if (who == Thing) { const u32 file = to::find_file(r32(ShownThing)); model(FrontView, 454, icon_y, IconAway, file, r32(ShownModel), Grey); }
        else if (who != NoFace) sprite(FrontView, 432, tall(185 - up), who == Player_ ? r32(body + 0x58) : to::find_file(u32(who) + 0x1000000), Face, 0, 0x100, White);
    }
    style(0xc0c0c0, OwnWidths | Centred); u32 letters = r32(now_said() + LETTERS); if (level() == 2 && r32(Line) != 0x2e && r32(Line) != 0x37) letters = with_own_buttons(letters);
    w32(LineNow, u32(print_lines(s16(x), s16(y - up), letters, word(Typed) - 6, word(LineNow) - 3)));
    if (r8(AllTyped) && r32(Ending) != 2) { w32(StaysFor, 20); w32(Ending, 2); }
}
void print_default(u32 x, u32 y, u32 letters) {
    set_font(FrontView, r32(BigFont), FontPictures); set_style(FrontView, 14, 14, 0x808080, 0);
    if (x == 0xffffffff) print({(y & 0xffff) | AtY, How | Centred}, letters); else print({(x & 0xffff) | AtX, (y & 0xffff) | AtY}, letters);
}
void old_item_message() {                               // names of items picked up; nothing starts it any more
    constexpr u32 ItemName = OldMessage, Other = OldMessage + 4, For = OldMessage + 8, NotDone = OldMessage + 12;
    if (word(For) < 1) { if (word(ItemName) != -1 || word(Other) != -1) w32(For, 50); return; }
    add_to(For, -1); if (word(ItemName) != -1) print_default(0xffffffff, 175, text(r32(item(word(ItemName)) + NAME)));
    if (word(Other) != -1) print_default(0xffffffff, 175, NotDone);
    if (!r32(For)) { w32(Other, 0xffffffff); w32(ItemName, 0xffffffff); }
}

// ---- The pause menu and the question at a radio
void leave_pause() { to::DrawSync(); w32(KeepPicture, 1); w8(PictureDrawn, 0); w8(NextMode, Playing); w8(NextIsNew, 0); }
void draw_question(u32 panel, u32 question, u32 first, u32 second, u32 chosen_row) {       // each a place in memory or a text: see the callers
    style(0); model(FrontView, 0x100, tall(128), IconAway, to::find_file(MenuThings), panel, Grey);
    auto line = [](s32 y, bool chosen, u32 id) { print(tall(y), chosen ? 0x00dede : 0xdedede, text(id)); };
    print(tall(205), 0xffffff, text(0x9000244)); print(tall(100), 0xffffff, text(question)); line(130, r32(chosen_row) == 0, first); line(143, r32(chosen_row) == 1, second);
}
void move_choice(u32 chosen, u32 moved) {               // one step for each push of the stick
    const s32 y = half(StickY); if (r32(moved)) { if (y > -Pushed && y < Pushed) w32(moved, 0); return; }
    auto to = [&](u32 n) { if (r32(chosen) == 1 - n) sound(MenuMoves); w32(chosen, n); w32(moved, 1); };
    if (pressed(Up) || half(StickY) > Pushed) to(0); if (pressed(Down) || half(StickY) < -Pushed) to(1);
}
void ask_to_save() { w32(SaveRow, 1); w32(SaveMoved, 0); w32(SaveAsked, 1); w32(SaveYes, 0); to::sound_pause_all(1); w8(NextIsNew, 1); w8(NextMode, PausedMode); }
void save_question() {
    draw_question(0x20002f2, 0x90002cb, 0x9000246, 0x9000247, SaveRow);
    auto answer = [](bool yes) { sound(MenuAccepts); w32(SaveAsked, 0); w32(SaveYes, yes && !r32(SaveRow)); to::sound_pause_all(0); leave_pause(); };
    if (pressed(Accept)) answer(true); if (pressed(Cancel)) answer(false);
    move_choice(SaveRow, SaveMoved);
}
void run_prompt() { if (!r32(SaveAsked)) return; save_question(); if (!r32(SaveAsked) && r32(SaveYes)) guest(leave_level_with_state_saved); }

void reset_pause_menu() { w32(PauseRow, 0); w32(PauseMoved, 0); w32(PauseSure, 0); }
void pause_menu() {
    const u32 texts = PauseTexts + (r32(PauseSure) ? 12 : 0); draw_question(0x20002c9, r32(texts), r32(texts + 4), r32(texts + 8), PauseRow); bool leave = false, quit = false;
    if (pressed(Accept)) { sound(MenuAccepts); if (!r32(PauseRow)) { leave = true; quit = r32(PauseSure) != 0; } else w32(PauseSure, !r32(PauseSure)); }
    if (pressed(Cancel) && (r32(PauseSure) || at(1, 0))) { sound(MenuAccepts); if (r32(PauseSure)) w32(PauseSure, 0); else leave = true; }        // Europe leaves the menu only by its first line or Start
    if (!pressed(Start) && !leave) { move_choice(PauseRow, PauseMoved); return; }
    w8(Paused, 0); to::sound_pause_all(0); leave_pause(); if (quit) to::run_after_fade(request_mode_change);
}
bool can_pause() {
    if (to::view_get_top(LevelView) || to::view_get_fade(FrontView) & 0xff || to::get_fade_state()) return false;
    const u32 state = player_part(STATE); return !is(r32(state + STATE_NOW), 14) && !is(r32(state + STATE_WANTED), 14);      // dying
}
void check_pause() {
    if (r8(PackOpen)) return; if (r8(Paused)) { guest(pause_menu_update); return; }
    if (pressed(Start) && can_pause()) { to::sound_pause_all(1); guest(pause_menu_reset); w8(Paused, 1); w8(NextMode, PausedMode); w8(NextIsNew, 1); }
}

// ---- The picture behind them: the level's last one, grey
u32 grey_part(u32 n) { return r32(TextureMemory) + u32(r16(TextureSize)) * (n & 1 ? 80 : 40) - 0x10000 + n / 2 * 0x4000; }      // in eight strips, before the ends of two parts of the texture memory
void rectangle(u32 a, u32 x, u32 y, u32 wide, u32 high) { w16(a, x); w16(a + 2, y); w16(a + 4, wide); w16(a + 6, high); }
void grab_picture() {
    const Block rect(8); const u32 raw = r32(TextureMemory) + u32(r16(TextureSize)) * 40 - 0x18000;
    for (u32 n = 0; n < 8; ++n) {
        rectangle(rect, n * 64, r8(Buffer) ? 0 : 256, 64, 256); guest(StoreImage, rect, raw); to::DrawSync();
        const u32 to = grey_part(n); for (u32 i = 0; i < 0x4000; ++i) { const u32 c = r16(raw + i * 2); w8(to + i, ((c & 0x1f) * 24 + (c & 0x3e0) + (c >> 6 & 0x1f0)) / 9); }
    }
    rectangle(rect, 0, u32(byte(Buffer)) << 8, 512, u32(tall(240))); to::MoveImage(rect, 0, r8(Buffer) ? 0 : 256);
}
void draw_picture(u32 tint_number) {
    const u32 other = !r8(Buffer), tint = PauseTints + tint_number * 3; const Block rect(8); constexpr u32 Clears = 0x18, TextureX = 480;
    w8(r32(FrontSettings) + other * SETTINGS_BYTES + Clears, 0); guest(PutDrawEnv, r32(LevelSettings) + other * SETTINGS_BYTES);
    send({0xe1000287 | other << 4, 0xe2000000}); const u32 palette = r16(GreyPalette), colour = r8(tint) | u32(r8(tint + 1)) << 8 | u32(r8(tint + 2)) << 16;
    for (u32 n = 0; n < 8; ++n) {
        rectangle(rect, TextureX, other << 8, 32, 256); to::LoadImage(rect, grey_part(n));
        send({0x64000000 | colour, n * 64, palette << 16 | 0x40, 0x1000040}); to::DrawSync();
    }
    to::DrawSync();
}
void enter_pause() { if (!r8(ModeIsNew)) return; if (!r8(RadioOpen)) to::tidy_memory(1, 0); to::stop_all_rumble(); guest(pause_grab_screen); w32(KeepPicture, 0); }
void begin_paused_picture(u32 tint) {
    constexpr u32 LevelFlags = LevelView + ViewFlags, OtherFlags = LevelFlags - 0x50; const u32 level_flags = r8(LevelFlags), other_flags = r8(OtherFlags);
    if (r8(ModeIsNew)) { w8(ModeIsNew, 0); nothing_new = true; }
    else { w8(LevelFlags, level_flags & 0xfe); w8(OtherFlags, other_flags & 0xf6); guest(pause_draw_background, tint); to::views_begin_frame(!r8(Buffer)); }
    w8(OtherFlags, other_flags); w8(LevelFlags, level_flags);
}
bool pad_problem() { return r16(PadProblem) & 3; }
void pad_message() { begin_paused_picture(2); style(0); print(90, 0xffffff, text(0x900023a)); print(110, 0xffffff, text(0x9000257)); w8(PadMessage, 4); }
void count_down_message() { w8(PadMessage, r8(PadMessage) - 1u); to::read_pad(); }           // so that the button pressed at it does nothing

void update_pause() { enter_pause(); if (pad_problem()) return; const OnScratchpad fast; update_rows(); }
void draw_pause() {
    if (pad_problem()) { pad_message(); return; }
    if (byte(PadMessage) > 0) { begin_paused_picture(0); count_down_message(); guest(pause_menu_reset); if (r32(SaveAsked)) { w8(Paused, 1); w32(SaveAsked, 0); } return; }
    if (r32(SaveAsked)) { begin_paused_picture(3); run_prompt(); return; }
    begin_paused_picture(0); { const OnScratchpad fast; to::view_select(LevelView); to::build_view_matrices(); guest(hud_draw, InPause); }
    check_pause();
}
void update_backpack_mode() { enter_pause(); if (pad_problem()) return; const OnScratchpad fast; update_message(); update_rows(); }
void draw_backpack_mode() {
    if (pad_problem()) { pad_message(); return; }
    begin_paused_picture(1); if (byte(PadMessage) > 0) { count_down_message(); return; }
    to::view_select(LevelView); setup_camera(52); to::update_world(); const OnScratchpad fast; guest(hud_draw, InBackpack); guest(message_draw); check_backpack_opens();
}
void draw_loading() { menu_page = true; const u32 file = to::find_file(0x1000082); if (!loaded(file)) return; setup_camera(52); model(LevelView, 0x100, tall(120), 2, file, r32(LoadingPictures + u32(byte(LevelNext)) * 16 + 8), Grey); }

// ---- The hooks: arguments from the registers, results to v0. backpack_find_slot, text_set_distance and hud_hide_items are called by the levels' own code only.
s32 number(int i) { return s32(arg(i)); }
template <void (*F)()> u32 plain() { F(); return 0; }
u32 h_text_print() { const u32 a = cpu->gpr[29]; for (u32 i = 0; i < 4; ++i) w32(a + i * 4, arg(int(i))); return draw_text(a); }      // the rest of its arguments is behind them already
u32 h_find_layer() { const u32 layer = arg(1), place = arg(2); const Where w = where_is(number(0)); w32(layer, u32(w.layer)); w32(place, u32(w.place)); return 0; }
u32 h_count_layer() { const LayerCount c = count_layer(number(0)); w32(arg(1), u32(c.all)); w32(arg(2), u32(c.usable)); if (c.usable) w32(arg(3), u32(c.first)); return 0; }
}
s32 carried(s32 id) { return count_of(id); }
bool give(s32 id, s32 count) { return give_item(id, count); }
s32 take(s32 id, s32 count, bool even_if_kept) { return take_item(id, count, even_if_kept); }
u32 text(u32 id) { return r32(find_text(id) + LETTERS); }
}

void add_hud() {
    using namespace hud;
    auto on = [](const char* name, u32 usa, u32 eu, Fn fn) { add("hud", name, at(usa, eu), fn); };
    on("update_poison_tint", 0x80013f30, 0x80013f30, plain<poison_tint>);
    on("update_compass", 0x80015ca4, 0x80015cec, plain<update_compass>);
    on("backpack_item_colour", 0x80019b14, 0x80019b94, [] { return item_colour(number(0), number(1)); });
    on("find_item_combination", 0x80019b7c, 0x80019bfc, [] { return u32(find_pair(number(0), number(1))); });
    on("combine_items", 0x80019c50, 0x80019cd0, [] { return u32(combine(number(0), number(1))); });
    on("backpack_add_item", 0x80019ffc, 0x8001a07c, by_table<to::backpack_add_item>);
    on("backpack_init", 0x8001a1c8, 0x8001a248, plain<empty_backpack>);
    on("backpack_give_start_items", 0x8001a340, 0x8001a3c0, plain<give_start_items>);
    on("backpack_remove_slot_item", 0x8001a4f0, 0x8001a570, [] { return u32(take_from(number(0), number(1), arg(2))); });
    on("backpack_remove_item", 0x8001a6c8, 0x8001a748, by_table<to::backpack_remove_item>);
    on("backpack_find_item_layer", 0x8001a728, 0x8001a7a8, h_find_layer);
    on("backpack_count_layer", 0x8001a824, 0x8001a8a4, h_count_layer);
    on("backpack_find_slot", 0x8001a920, 0x8001a9a0, by_table<to::backpack_find_slot>);
    on("backpack_build_ring", 0x8001a95c, 0x8001a9dc, plain<build_ring>);
    on("backpack_combine_success_anim", 0x8001aacc, 0x8001ab4c, plain<success_animation>);
    on("backpack_combine_slide_anim", 0x8001ac88, 0x8001ad08, plain<slide_animation>);
    on("backpack_top_layer", 0x8001ad5c, 0x8001addc, [] { return u32(top_layer()); });
    on("backpack_item_menu", 0x8001adfc, 0x8001ae7c, [] { return u32(item_menu(s8(arg(0)), arg(1) & 0xff)); });
    on("backpack_use_item", 0x8001b1fc, 0x8001b2bc, by_table<to::backpack_use_item>);
    on("choose_default_weapon", 0x8001b34c, 0x8001b40c, plain<choose_default_weapon>);
    on("check_weapon_allowed", 0x8001b5c0, 0x8001b680, plain<check_weapon>);
    on("backpack_get_count", 0x8001b620, 0x8001b6e0, by_table<to::backpack_get_count>);
    on("backpack_set_count", 0x8001b684, 0x8001b744, [] { set_count(number(0), arg(1)); return 0u; });
    on("apply_item_effect", 0x8001b6e0, 0x8001b7a0, [] { return u32(apply_item(number(0))); });
    on("set_weapon_icon_and_ammo", 0x8001b924, 0x8001b9e4, by_table<to::set_weapon_icon_and_ammo>);
    on("backpack_screen_update", 0x8001bd68, 0x8001be28, plain<backpack_screen>);
    on("backpack_open", 0x8001d000, 0x8001d0c0, plain<open_backpack>);
    on("backpack_close", 0x8001d038, 0x8001d0f8, plain<close_backpack>);
    on("movie_pieces_init", 0x80021c58, 0x80021d40, plain<init_pieces>);
    on("movie_pieces_draw", 0x80021cb0, 0x80021d98, [] { draw_pieces(arg(0)); return 0u; });
    on("pause_menu_reset", 0x80026b28, 0x80026c58, plain<reset_pause_menu>);
    on("save_prompt_open", 0x80026b60, 0x80026c90, plain<ask_to_save>);
    on("save_prompt_update", 0x80026bac, 0x80026cdc, plain<save_question>);
    on("pause_menu_update", 0x80026f00, 0x80027030, plain<pause_menu>);
    on("text_find_entry", 0x800294ac, 0x800295d0, by_table<to::text_find_entry>);
    on("text_get", 0x80029518, 0x8002963c, by_table<to::text_get>);
    on("speech_text_wrap", 0x8002953c, 0x80029660, plain<break_lines>);
    on("message_start", 0x80029800, 0x80029924, [] { start_message(arg(0)); return 0u; });
    on("message_update", 0x8002992c, 0x80029a50, plain<update_message>);
    on("message_draw", 0x80029c90, 0x80029db4, plain<draw_message>);
    on("can_pause", 0x8002aef0, 0x8002b0e4, by_table<to::can_pause>);
    on("pause_check_and_run", 0x8002af90, 0x8002b184, plain<check_pause>);
    on("backpack_check_open", 0x8002b020, 0x8002b214, plain<check_backpack_opens>);
    on("item_message_update", 0x8002b238, 0x8002b42c, plain<old_item_message>);
    on("prompt_screen_update", 0x8003e400, 0x8003e648, plain<run_prompt>);
    on("loading_screen_draw", 0x80040d28, 0x80040ee8, plain<draw_loading>);
    on("text_set_font", 0x800511f4, 0x800513c4, by_table<to::text_set_font>);
    on("text_set_font_by_id", 0x80051200, 0x800513d0, by_table<to::text_set_font_by_id>);
    on("text_set_style", 0x80051244, 0x80051414, by_table<to::text_set_style>);
    on("text_set_distance", 0x80051270, 0x80051440, by_table<to::text_set_distance>);
    on("text_print", 0x80051a34, 0x80051c04, h_text_print);
    on("text_print_default", 0x80051a94, 0x80051c64, by_table<to::text_print_default>);
    on("text_print_lines", 0x80051b60, 0x80051d30, [] { return u32(print_lines(number(0), s16(arg(1)), arg(2), number(3), s32(stacked(4)))); });
    on("hud_init_items", 0x80059578, 0x80059770, by_table<to::hud_init_items>);
    on("hud_show_items", 0x800596bc, 0x800598b4, by_table<to::hud_show_items>);
    on("hud_hide_items", 0x80059720, 0x80059918, by_table<to::hud_hide_items>);
    on("hud_reset_item5_row", 0x80059780, 0x80059978, plain<fifth_to_second_line>);
    on("hud_draw", 0x800597ec, 0x800599e4, [] { const u32 where = arg(0); draw_counters(where); if (where == InGame) draw_speed(); return 0u; });
    on("hud_item5_offset", 0x8005a3ac, 0x8005a65c, [] { return u32(fifth_height()); });
    on("hud_find_item5", 0x8005a410, 0x8005a6c0, fifth_row);
    on("hud_stack_rows", 0x8005a470, 0x8005a720, plain<stack_rows>);
    on("hud_take_free_row", 0x8005a570, 0x8005a820, [] { return u32(take_line(number(0))); });
    on("hud_release_row", 0x8005a644, 0x8005a8f4, [] { leave_line(number(0)); return 0u; });
    on("hud_slide_rows", 0x8005a764, 0x8005aa14, plain<slide_lines>);
    on("hud_update", 0x8005a7fc, 0x8005aaac, plain<update_rows>);
    on("icon_set_position", 0x8005abb8, 0x8005ae68, by_table<to::icon_set_position>);
    on("icon_setup_camera", 0x8005abd8, 0x8005ae88, by_table<to::icon_setup_camera>);
    on("icon_draw_mesh", 0x8005ad04, 0x8005afb4, plain<draw_icon_mesh>);
    on("icon_draw_model", 0x8005ae84, 0x8005b134, [] { draw_static(arg(0), arg(1), arg(2), arg(3), stacked(4), stacked(5), stacked(6), stacked(7)); return 0u; });
    on("icon_draw_animated", 0x8005afb8, 0x8005b268, [] { return u32(draw_moving(arg(0), arg(1), arg(2), arg(3), stacked(4), stacked(5), stacked(6), stacked(7), stacked(8))); });
    on("pause_grab_screen", 0x8005b180, 0x8005b430, plain<grab_picture>);
    on("pause_draw_background", 0x8005b320, 0x8005b5d0, [] { draw_picture(arg(0)); return 0u; });
    on("pause_leave", 0x8005b550, 0x8005b800, plain<leave_pause>);
    on("pause_enter_grab", 0x8005b594, 0x8005b844, plain<enter_pause>);
    on("pause_begin_draw", 0x8005b5ec, 0x8005b89c, [] { begin_paused_picture(arg(0)); return 0u; });
    on("pause_pad_problem_message", 0x8005b688, 0x8005b938, plain<pad_message>);
    on("pause_update", 0x8005b740, 0x8005b9f0, plain<update_pause>);
    on("pause_draw", 0x8005b7a0, 0x8005ba50, plain<draw_pause>);
    on("backpack_mode_update", 0x8005b8bc, 0x8005bb6c, plain<update_backpack_mode>);
    on("backpack_mode_draw", 0x8005b924, 0x8005bbd4, plain<draw_backpack_mode>);
    on("draw_model_icon", 0x8005b9e4, 0x8005bc94, [] { draw_icon(arg(0), arg(1)); return 0u; });
    on("draw_model_icon_fast_stack", 0x8005bbf8, 0x8005bea8, [] { draw_icon_fast(arg(0), arg(1)); return 0u; });
}
}

// For the other files: calls.h.
namespace atl::to {
using namespace hud;
u32 text_find_entry(u32 a0) { return find_text(a0); }
u32 backpack_add_item(u32 a0, u32 a1) { return u32(give_item(s32(a0), s32(a1))); }
void movie_pieces_init() { init_pieces(); }
u32 text_get(u32 a0) { return text(a0); }
u32 text_set_font_by_id(u32 a0, u32 a1, u32 a2) { const u32 view = a0, id = a2; set_font(view, to::find_file(a1), id); return 0u; }
u32 text_set_style(u32 a0, u32 a1, u32 a2, u32 a3, u32 a4) { set_style(a0, a1, a2, a3, a4); return 0u; }
u32 text_set_distance(u32 a0, u32 a1) { w16(a0 + 0x34, a1); return 0u; }
u32 icon_setup_camera(u32 a0) { setup_camera(a0); return 0u; }
u32 icon_set_position(u32 a0, u32 a1, u32 a2) { set_position(a0, a1, a2); return 0u; }
u32 can_pause() { return u32(hud::can_pause()); }
void backpack_init() { empty_backpack(); }
void choose_default_weapon() { hud::choose_default_weapon(); }
u32 hud_hide_items(u32 a0, u32 a1) { for (s32 n = 0; n < row_count(); ++n) if (a1 >> n & 1 && byte(row(n) + SHOWN)) { w32(row(n) + WAIT, 1); w8(row(n) + SHOWN, 0); } return 0u; }
u32 backpack_find_slot(u32 a0) { for (s32 n = 0; n < SLOTS - 1; ++n) if (item_in(n) == s32(a0)) return u32(n); return ~0u; }
u32 text_print_default(u32 a0, u32 a1, u32 a2) { print_default(a0, a1, a2); return 0u; }
u32 hud_init_items(u32 a0, u32 a1) { init_rows(a0, s16(a1)); return 0u; }
u32 hud_show_items(u32 a0, u32 a1) { show_rows(a1); return 0u; }
void pause_leave() { leave_pause(); }
u32 backpack_get_count(u32 a0) { return u32(count_of(s32(a0))); }
u32 backpack_remove_item(u32 a0, u32 a1, u32 a2) { return u32(take_item(s32(a0), s32(a1), a2)); }
u32 set_weapon_icon_and_ammo(u32 a0) { set_weapon_icon(s32(a0)); return 0u; }
u32 backpack_use_item(u32 a0, u32 a1) { return u32(use_item(s32(a0), s32(a1))); }
void check_weapon_allowed() { check_weapon(); }
void update_poison_tint() { poison_tint(); }
void save_prompt_open() { ask_to_save(); }
void backpack_give_start_items() { give_start_items(); }
u32 text_set_font(u32 a0, u32 a1, u32 a2) { set_font(a0, a1, a2); return 0u; }
void backpack_screen_update() { backpack_screen(); }
void item_message_update() { old_item_message(); }
void pause_check_and_run() { check_pause(); }
void backpack_check_open() { check_backpack_opens(); }
void message_update() { update_message(); }
void hud_update() { update_rows(); }
void pause_update() { update_pause(); }
void backpack_mode_update() { update_backpack_mode(); }
void pause_draw() { draw_pause(); }
void backpack_mode_draw() { draw_backpack_mode(); }
void loading_screen_draw() { draw_loading(); }
}
