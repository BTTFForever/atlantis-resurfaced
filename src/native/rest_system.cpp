// The game's skeleton: which mode runs, the steps of one frame, starting and leaving a level, checkpoints and the record that is saved, the directory of
// the game's file with its files and banks, the code blocks, and the sticks. Translated exactly; what reads, draws or sounds is called where it was.
#include "rest_system.h"
#include "calls.h"
#include "maths.h"
#include "motion.h"
#include "controls.h"
#include "wall.h"
#include <algorithm>
#include <cstdlib>
#include <vector>

namespace atl {
namespace {
using math::difference; using math::load_vector; using math::magnitude;

enum Mode : u32 { Playing = 2, InFrontEnd = 3, Paused = 4, InBackpack = 5, Loading = 6, GameOver = 7, Resuming = 8 };
constexpr u32 ModeStarts = at(0x80095c14, 0x80095f84), StartsNext = at(0x80095c15, 0x80095f85), ModeNow = at(0x80095c16, 0x80095f86), ModeNext = at(0x80095c17, 0x80095f87), ModeBefore = at(0x80095c18, 0x80095f88);      // bytes
constexpr u32 Updates = at(0x80095c08, 0x80095f78), Steps = at(0x80095c0c, 0x80095f7c), Pictures = at(0x80095c10, 0x80095f80), FramesNow = at(0x800963d8, 0x8009675c), FieldsNow = at(0x800963dc, 0x80096760);        // frames of this level: all, not paused, drawn, and the game's clocks
constexpr u32 MayCatchUp = at(0x80095c19, 0x80095f89), CatchingUp = at(0x800963e0, 0x80096764), CaughtUp = at(0x800963e1, 0x80096765), OutOfPackets = at(0x80096c48, 0x80096fc8), Fields = at(0x80091ce4, 0x80092054), LastField = at(0x80096a50, 0x80096dd0), FieldsLate = at(0x80096a54, 0x80096dd4), DrawingOn = at(0x800964d0, 0x80096854);
constexpr u32 LoadStep = at(0x80095edc, 0x80096248), LoadStepSeen = at(0x80095edd, 0x80096249), FadingNow = at(0x800964d4, 0x80096858), FadingIn = at(0x800964d6, 0x8009685a);

constexpr u32 Level = at(0x800956ad, 0x80095a1d), NextLevel = at(0x800956ae, 0x80095a1e), LevelChanged = at(0x800956af, 0x80095a1f), LevelSong = at(0x80096244, 0x800965c0);
constexpr u32 LevelFiles = at(0x8008a0f4, 0x8008a464), LevelFileBytes = 16, LEVEL_FILE = 4, LEVEL_PICTURE = 8, LEVEL_CODE = 0x0c, LEVEL_SONG = 0x0e, LEVEL_MODE = 0x0f;       // by level: +0 the number of its file
constexpr s32 LevelFileCount = 22;
enum LevelNumber : s32 { TitleMenus = 1, FirstLevel = 2, Level4 = 4, Level5 = 5, Level8 = 8, Level9 = 9, Level13 = 13, Level14 = 14, MapMenus = 15, LastMenus = 16 };
constexpr u32 Player = at(0x80095e84, 0x800961f0), Camera = at(0x80095e88, 0x800961f4), PlayerBody = at(0x80095c24, 0x80095f94), CameraBody = at(0x80095c28, 0x80095f98), PlayerModel = at(0x80095c2c, 0x80095f9c), KeptX = at(0x80096790, 0x80096b10);
constexpr u32 PictureView = at(0x8008a2a4, 0x8008a614), UpdateView = at(0x8008a2f4, 0x8008a664), FirstView = at(0x8008a254, 0x8008a5c4), LastView = at(0x8008a344, 0x8008a6b4), VIEW_FLAGS = 0x20;
constexpr u32 GamePaused = at(0x800958e1, 0x80095c51), BackpackOpen = at(0x800958e2, 0x80095c52), WorldStopped = at(0x800958e3, 0x80095c53), OnlyEntity = at(0x800958e4, 0x80095c54), DemoState = at(0x80095c1f, 0x80095f8f), DemoFrame = at(0x80095c20, 0x80095f90), DemoNumber = at(0x80095c1e, 0x80095f8e), DemoLevels = at(0x80095ee0, 0x8009624c);

// Entity: +0 flags, +0xc its body (place first, +0x28 its angles, +0x58 its model file, +0x6c the section, +0xaa radius), +0x14 its model, +0x18 its definition
constexpr u32 BODY = 0x0c, MODEL = 0x14, DEFINITION = 0x18, HERO_STATE = 0x20, HERO_KIND = 0xa7, ANGLES = 0x28, MODEL_FILE = 0x58, IN_SECTION = 0x6c, RADIUS = 0xaa;

// The record: options, then what a saved game holds, then the state of the level the player left for a moment
constexpr u32 Record = at(0x80098eb8, 0x80099238), RECORD_BYTES = 0x508, PadLayout = Record + 1, RumbleLevel = Record + 2, EffectsLevel = Record + 8, MusicLevel = Record + 9, PackMarks = Record + 0x0c, PackByte1 = Record + 0x1c, PackByte2 = Record + 0x1d,
              PackMark = Record + 0x20, Pack = Record + 0x24, LevelsDone = Record + 0x84, SavedValues = Record + 0x94, LevelToPlay = Record + 0x9c, LevelReached = Record + 0x9e, Seen = Record + 0xa2, SavedByte = Record + 0xb8,
              Story = Record + 0xbc, FirstTime = Record + 0xd8, Bests = Record + 0xdc, ComesBack = Record + 0x11c, BackCheckpoint = Record + 0x11d, BackLevel = Record + 0x11e, BackHero = Record + 0x11f, LevelState = Record + 0x120;
constexpr u32 HeldPack = at(0x80096cc0, 0x80097040), HeldMarks = at(0x80094bb4, 0x80094f24), HeldByte1 = at(0x8009653a, 0x800968ba), HeldByte2 = at(0x80096540, 0x800968c0), HeldMark = at(0x80094bd0, 0x80094f40), PACK_ITEMS = 24;
constexpr u32 Health = at(0x80096762, 0x80096ae2), Lives = at(0x80096760, 0x80096ae0), Crystals = at(0x8009676a, 0x80096aea), Pieces = at(0x8009676c, 0x80096aec), ShownHealth = at(0x80096778, 0x80096af8), ShownLives = at(0x80096776, 0x80096af6), ShownCrystals = at(0x80096780, 0x80096b00), ShownPieces = at(0x80096782, 0x80096b02), OtherSaved = at(0x80095ecc, 0x80096238);
constexpr u32 ExitStep = at(0x80095c34, 0x80095fa4), ExitTaken = at(0x80095c30, 0x80095fa0), Exits = at(0x80089e2c, 0x8008a19c), EXIT_BYTES = 0x18, Checkpoint = at(0x80095e8c, 0x800961f8), CheckpointPlaces = at(0x80096728, 0x80096aa8);
constexpr u32 AfterFade = at(0x80095e28, 0x80096198), Message = at(0x80096708, 0x80096a88), MessageTime = at(0x80095e24, 0x80096194), TextFont = at(0x80096048, 0x800963b4), MenuFont = at(0x8009604c, 0x800963b8);

// The game's file. Directory: +0 how many files, +4 how many that are not sounds, +8 how many sounds, from +0x20 the files.
// File: +0 sector, +4 its memory (bit 31: ready), +8 its number, +0xc size, state (bits 24 to 27) and how it was asked for (bits 28 to 30)
constexpr u32 Directory = at(0x80095f00, 0x8009626c), Lookup = at(0x80095f04, 0x80096270), LookupSize = at(0x80096798, 0x80096b18), FILES = 0x20, FILE_BYTES = 0x14, MEMORY = 4, NUMBER = 8, STATE = 0x0c, LoadedFiles = at(0x800993c0, 0x80099740);
constexpr u32 FileStart = at(0x80096388, 0x8009670c), DirectoryAt = at(0x8009638c, 0x80096710), DirectorySize = at(0x80096390, 0x80096714), TexturesTemporary = at(0x80095f08, 0x80096274), BuffersTemporary = at(0x80095f0c, 0x80096278), LoadedHow = at(0x80095f10, 0x8009627c), FirstScripts = at(0x80095f14, 0x80096280);
constexpr s32 MostLoaded = 32, MostBanks = 32; enum FileState : u32 { Away = 0, Asked = 1, Ready = 2, Reading = 3 }; constexpr u32 ReadyBit = 0x80000000, StateBits = 0x0f000000, KeepsState = 0xf0ffffff;
enum How : u32 { Wait = 1, InPieces = 2, Forever = 8 };
// What a file holds: +0x20 animations, +0x28 models, +0x34 the map (all counted from the start or their own place), +0x30 how many models, +0x32 how many banks, +0x3c flags, +0x3f its place among the loaded ones, +0x48 the banks
constexpr u32 ANIMATIONS = 0x20, MODELS = 0x28, BANK_TABLE = 0x2c, MODEL_COUNT = 0x30, BANK_COUNT = 0x32, MAP = 0x34, FILE_FLAGS = 0x3c, LOADED_AS = 0x3f, OWN_SECTOR = 0x40, BANKS = 0x48;
// Bank: +0 number, +4 where it starts in the file, +8 where it ends, +0xc where the pointer to its memory is, +0x12 state
constexpr u32 BANK_BYTES = 0x14, BANK_START = 4, BANK_END = 8, BANK_MEMORY = 0x0c, BANK_STATE = 0x12; constexpr u32 BankMemory = at(0x80099440, 0x800997c0);
constexpr u32 CommonFile = at(0x800967a0, 0x80096b20), Map = at(0x800967a4, 0x80096b24), SectionStates = at(0x800967a8, 0x80096b28), EntityList = at(0x80096694, 0x80096a14), Placements = at(0x80096690, 0x80096a10), HeroModel = at(0x8009675c, 0x80096adc), NoLevelBanks = at(0x80095c1d, 0x80095f8d);
enum FileNumber : u32 { MenuPicture = 0x1000001, HeroFile = 0x1000009, Fonts = 0x1000075, EndPicture = 0x1000078, LoadingPicture = 0x1000082, PlayerFile = 0x1000007 };

constexpr u32 Reader = at(0x8009a438, 0x8009a7b8), WaitFrames = Reader + 6, ReadSector = Reader + 8, ReadError = Reader + 0x18, Queue = Reader + 0x38, Current = Reader + 0x1b8, Handlers = at(0x80096310, 0x80096690); constexpr s32 QueueLength = 32; enum : u32 { Stopped = 4, FileQueue = 1, BankQueue = 2 };
constexpr u32 TidyWanted = at(0x800963e2, 0x80096767), TidiedLately = at(0x800963e3, 0x80096768), CodeLoaded = at(0x800963e4, 0x80096769), CodeMemory = at(0x80096354, 0x800966d4), CodeBlocks = at(0x8008c4ac, 0x8008c81c), CodePlace = at(0x8009d938, 0x8009dcb8), CodeSize = at(0xdcd0, 0xe318);
constexpr u32 FirstBlock = at(0x80096a58, 0x80096dd8), LastBlock = at(0x80096a5c, 0x80096ddc), MemoryStart = at(0x80096a60, 0x80096de0), MemoryEnd = at(0x80096a64, 0x80096de4);

constexpr u32 Held = at(0x800969d8, 0x80096d58), Pressed = at(0x80096a48, 0x80096dc8), StickX = at(0x800969c8, 0x80096d48), StickY = at(0x800969cc, 0x80096d4c), RightX = at(0x800969e0, 0x80096d60), RightY = at(0x800969e4, 0x80096d64), Sticks = at(0x80096f18, 0x80097298), STICK_BYTES = 24, PadBytes = at(0x800969f8, 0x80096d78), SecondPadBytes = at(0x80096a20, 0x80096da0), PadMissing = at(0x800969f4, 0x80096d74), PadChanged = at(0x800969f6, 0x80096d76);
constexpr u32 Layouts = at(0x800888f8, 0x80088c68), FixedButtons = at(0x800889e8, 0x80088d58), SineTable = at(0x8008cb9c, 0x8008cf0c), RumbleTimes = at(0x800963ac, 0x80096730), PadInterrupt = at(0x800963a8, 0x8009672c);
constexpr u32 DemoMemory = at(0x800963a0, 0x80096724), DemoEnds = at(0x800963a4, 0x80096728), DemoSectors = at(0x80096368, 0x800966e8), DemoText = at(0x800963b8, 0x8009673c), KeptLayout = at(0x800969e9, 0x80096d69), KeptRumble = at(0x800969ea, 0x80096d6a), KeptEffects = at(0x800969f0, 0x80096d70), KeptMusic = at(0x800969f1, 0x80096d71);

// Called where the original called them; most are native elsewhere
constexpr u32 place_player_at_checkpoint = at(0x800142ac, 0x800142ac), backpack_add_item = at(0x80019ffc, 0x8001a07c), backpack_init = at(0x8001a1c8, 0x8001a248),
              backpack_give_start_items = at(0x8001a340, 0x8001a3c0), backpack_screen_update = at(0x8001bd68, 0x8001be28), pause_menu_reset = at(0x80026b28, 0x80026c58),
              sound_pause_all = at(0x80028b80, 0x80028ca4), sfx_lower_entity_volume = at(0x80028c9c, 0x80028dc0), destroy_entities_using_pack = at(0x80029128, 0x8002924c),
              random_seed = at(0x80029484, 0x800295a8), message_start = at(0x80029800, 0x80029924), message_update = at(0x8002992c, 0x80029a50), message_draw = at(0x80029c90, 0x80029db4),
              trails_init = at(0x8002ab80, 0x8002ad74), can_pause = at(0x8002aef0, 0x8002b0e4), pause_check_and_run = at(0x8002af90, 0x8002b184), backpack_check_open = at(0x8002b020, 0x8002b214),
              item_message_update = at(0x8002b238, 0x8002b42c), music_play_for_checkpoint = at(0x8002b5dc, 0x8002b7d0), camera_reset_behind_player = at(0x8002b63c, 0x8002b830),
              placement_get_class = at(0x8002b788, 0x8002b97c), placement_get_type = at(0x8002b7d0, 0x8002b9c4), level_entities_reset = at(0x8002b938, 0x8002bb2c),
              level_entities_init = at(0x8002bf94, 0x8002c188), placement_unpack = at(0x8002c6c0, 0x8002c8b4), placement_write_back = at(0x8002c940, 0x8002cb34),
              entities_spawn_near = at(0x8002cc54, 0x8002ce48), placement_get_entity = at(0x8002d414, 0x8002d608), entity_fire_links = at(0x8002d814, 0x8002da08),
              static_entities_despawn_check = at(0x8002e89c, 0x8002eab0), entities_spawn_near_now = at(0x8002f15c, 0x8002f370), entities_store_all = at(0x8002f188, 0x8002f39c),
              camera_triggers_cancel = at(0x8002fe08, 0x8003001c), particles_alloc = at(0x80036bdc, 0x80036e1c), particles_update = at(0x800371c4, 0x80037404),
              move_and_collide_all = at(0x80037a80, 0x80037cc0), collide_pickups = at(0x80038378, 0x800385b8), collide_missiles = at(0x8003850c, 0x8003874c),
              collide_melee_attacks = at(0x80038748, 0x80038988), collide_bodies_push_apart = at(0x80038ad8, 0x80038d18), update_animation = at(0x80039fd8, 0x8003a220),
              entity_lists_clear = at(0x8003e220, 0x8003e468), entity_update = at(0x8003e738, 0x8003e8f8), update_active_entities = at(0x8003e858, 0x8003ea18),
              update_misc_entities = at(0x8003e8d8, 0x8003ea98), update_triggers = at(0x8003ea74, 0x8003ec34), update_platforms_first = at(0x8003eb24, 0x8003ece4),
              update_animated_entities = at(0x8003eb98, 0x8003ed58), carry_riders = at(0x8003ec98, 0x8003ee58), delete_finished_entities = at(0x8003ef3c, 0x8003f0fc),
              update_script_bones = at(0x8003f080, 0x8003f240), item_heap_reset = at(0x8003f340, 0x8003f500), select_hero_model = at(0x8003f9ec, 0x8003fbac),
              entities_drop_draw_data = at(0x80040208, 0x800403c8), hero_init = at(0x80040698, 0x80040858), world_setup_zones = at(0x800408f8, 0x80040ab8), loading_screen_draw = at(0x80040d28, 0x80040ee8),
              build_view_matrices = at(0x80041278, 0x80041438), underwater_draw_order = at(0x80041630, 0x800417f0), camera_start_section = at(0x80041700, 0x800418c0),
              section_free_object_data = at(0x8004217c, 0x8004233c), section_stop_sounds = at(0x8004228c, 0x8004244c), geo_download_gfx = at(0x80042ea4, 0x80043064),
              free_textures = at(0x80043470, 0x80043630), animate_all_files = at(0x800440a8, 0x80044268), model_index = at(0x80044558, 0x80044718), find_script = at(0x800447ac, 0x8004496c),
              resolve_anim_pointer = at(0x80044990, 0x80044b50), resolve_model_pointer = at(0x80044b60, 0x80044d20), draw_world = at(0x80044c74, 0x80044e34), section_at_position = at(0x80049658, 0x80049818),
              resolve_section = at(0x80049790, 0x80049950), section_record = at(0x8004981c, 0x800499dc), section_data = at(0x80049848, 0x80049a08), lights_clear = at(0x80049a20, 0x80049be0),
              bank_apply_ambient = at(0x80049a5c, 0x80049c1c), lights_expire = at(0x80049d14, 0x80049ed4), refresh_section_flags = at(0x8004a064, 0x8004a224), worlds_clear = at(0x8004a11c, 0x8004a2dc),
              worlds_refresh = at(0x8004a13c, 0x8004a2fc), world_remove = at(0x8004a280, 0x8004a440), object_draw = at(0x8004bfbc, 0x8004c17c), objects_draw_all = at(0x8004cb04, 0x8004ccc4),
              all_objects_free_on_reset = at(0x8004d37c, 0x8004d53c), objects_free_models = at(0x8004d3b4, 0x8004d574), weather_free_all = at(0x8004f930, 0x8004faf0),
              weather_create = at(0x8004f9f0, 0x8004fbb0), set_display_mask = at(0x80050680, 0x80050840), message_box_draw = at(0x80050714, 0x800508e8), view_create = at(0x80050c34, 0x80050e08),
              view_select = at(0x80050d80, 0x80050f54), views_compact_ordering_tables = at(0x80050f9c, 0x80051170), views_clear_tables = at(0x80051030, 0x80051204),
              view_set_borders = at(0x80051070, 0x80051244), views_draw_fades = at(0x800511b4, 0x80051384), text_set_font = at(0x800511f4, 0x800513c4), text_set_style = at(0x80051244, 0x80051414),
              text_print = at(0x80051a34, 0x80051c04), text_print_default = at(0x80051a94, 0x80051c64), sprites_draw_all = at(0x80051cac, 0x80051ea4), camera_update = at(0x8005538c, 0x80055584),
              camera_water_check = at(0x80055728, 0x80055920), camera_init_level = at(0x800559f0, 0x80055be8), hud_init_items = at(0x80059578, 0x80059770), hud_draw = at(0x800597ec, 0x800599e4),
              hud_update = at(0x8005a7fc, 0x8005aaac), icon_setup_camera = at(0x8005abd8, 0x8005ae88), icon_draw_model = at(0x8005ae84, 0x8005b134), pause_update = at(0x8005b740, 0x8005b9f0),
              pause_draw = at(0x8005b7a0, 0x8005ba50), backpack_mode_update = at(0x8005b8bc, 0x8005bb6c), backpack_mode_draw = at(0x8005b924, 0x8005bbd4),
              clear_section_visibility = at(0x8005bc54, 0x8005bf04), find_visible_sections = at(0x8005ca00, 0x8005ccb0), update_all_actor_floors = at(0x8005ebf4, 0x8005eea4),
              draw_all_shadows = at(0x8005f05c, 0x8005f30c), update_trails = at(0x80060ad0, 0x80060d80), draw_trails = at(0x80060e50, 0x80061100), copy_memory = at(0x800615f8, 0x800618a8),
              edl_unpack = at(0x80062c34, 0x80062ee4), play_movie_and_restore = at(0x80063b18, 0x80063dc8), front_end_draw = at(0x80063bf8, 0x80063ea8), front_end_update = at(0x80063c78, 0x80063f28),
              init_sound = at(0x80064128, 0x80064400), stop_bank_voices = at(0x80064378, 0x80064650), reset_sounds = at(0x80064418, 0x800646f0), request_level_banks = at(0x80064a94, 0x80064d6c),
              unload_matching_banks = at(0x80064c24, 0x80064efc), update_sound = at(0x800650cc, 0x800653a4), update_ambience = at(0x80065acc, 0x80065da4), clear_ambience = at(0x80065cb0, 0x80065f88),
              stream_command = at(0x80066044, 0x8006631c), fade_music = at(0x80066814, 0x80066aec), read_disc_now = at(0x800676cc, 0x800679a4), read_disc_start = at(0x800677a4, 0x80067a7c),
              read_disc_cancel = at(0x8006787c, 0x80067b54), load_queue_add = at(0x80067bb0, 0x80067e88), load_queue_remove = at(0x80067cf0, 0x80067fc8), load_queue_busy = at(0x80067d3c, 0x80068014),
              load_queue_wait = at(0x80067edc, 0x800681b4), read_pad = at(0x800684b8, 0x80068790), start_rumble = at(0x800687c4, 0x80068a9c), stop_all_rumble = at(0x80068aac, 0x80068d84),
              update_rumble = at(0x80068adc, 0x80068db4), detect_analogue_pad = at(0x80068bc8, 0x80068ea0), reset_memory_and_vram = at(0x80069310, 0x8006960c), init_projection = at(0x80069340, 0x8006963c),
              clear_stale_floors = at(0x80069378, 0x80069674), stop_all_audio_and_loading = at(0x80069568, 0x80069864), clear_screen_buffers = at(0x800695b4, 0x800698b0),
              flip_screen = at(0x80069604, 0x80069900), allocate_primitive_memory = at(0x80069728, 0x80069a24), reset_primitive_memory = at(0x80069790, 0x80069a8c), init_memory = at(0x80069a64, 0x80069d60),
              allocate_memory = at(0x80069aac, 0x80069da8), shrink_memory = at(0x80069ba4, 0x80069ea0), free_memory = at(0x80069c4c, 0x80069f48), free_memory_by_tag = at(0x80069cd4, 0x80069fd0),
              join_free_memory = at(0x80069ea4, 0x8006a1a0), defragment_memory = at(0x80069f24, 0x8006a220), update_released_memory = at(0x8006a170, 0x8006a46c),
              clear_screen_area = at(0x8006a9ec, 0x8006ace8), start_fade_in = at(0x8006aa4c, 0x8006ad48), start_fade_out = at(0x8006aa84, 0x8006ad80), get_fade_state = at(0x8006aab4, 0x8006adb0),
              update_fade = at(0x8006aadc, 0x8006add8), ResetGraph = at(0x8006bbc0, 0x8006bebc), SetGraphDebug = at(0x8006bd34, 0x8006c030), SetDispMask = at(0x8006bd90, 0x8006c08c),
              DrawSync = at(0x8006be28, 0x8006c124), SquareRoot0 = at(0x8006e334, 0x8006e630), SetRotMatrix = at(0x8006eba4, 0x8006eea0), FlushCache = at(0x8006fd38, 0x80070034),
              VSync = at(0x8006fd98, 0x80070094), ResetCallback = at(0x8006ffc8, 0x800702c4), SetVideoMode = at(0x80070a20, 0x80070d4c), CdInit = at(0x8007d568, 0x8007d894),
              CdReadyCallback = at(0x8007fbf0, 0x8007ff1c), MemCardInit = at(0x80080b10, 0x80080e3c), MemCardStart = at(0x80080bac, 0x80080ed8), PadStartCom = at(0x80084014, 0x80084340),
              PadInitDirect = at(0x800840e0, 0x80084450);

s32 half(u32 a) { return s16(r16(a)); }
s32 byte(u32 a) { return s8(r8(a)); }
s32 level() { return byte(Level); }
u32 level_file(u32 a) { return LevelFiles + u32(byte(a)) * LevelFileBytes; }
void go_to(u32 mode) { w8(ModeNext, mode); w8(StartsNext, 1); }
void go_to_level(u32 number) { w8(NextLevel, number); go_to(Loading); }
void fill(u32 to, u32 v, u32 bytes) { for (u32 i = 0; i < bytes; ++i) w8(to + i, v); }
void copy(u32 to, u32 from, u32 bytes) { for (u32 i = 0; i < bytes; ++i) w8(to + i, r8(from + i)); }

struct Block {                                          // room on the game's stack
    u32 before = cpu->gpr[29], place; explicit Block(u32 bytes) : place(before - bytes) { cpu->gpr[29] = place; } ~Block() { cpu->gpr[29] = before; } Block(const Block&) = delete; operator u32() const { return place; }
};
struct FastStack {                                      // the original moved the stack to the console's fast memory for its busiest calls; some of them look where it is
    u32 before = cpu->gpr[29]; FastStack() { cpu->gpr[29] = 0x1f8003f0; } ~FastStack() { cpu->gpr[29] = before; } FastStack(const FastStack&) = delete;
};
template <class... More> u32 call(u32 fn, u32 a, u32 b, u32 c, u32 d, More... more) {       // more than four arguments: on the stack, where guest() will leave them
    const u32 rest[] = {u32(more)...}; const Block room(0x20); u32 to = cpu->gpr[29] - 0x10; for (u32 v : rest) { w32(to, v); to += 4; } return guest(fn, a, b, c, d);
}
void free_block(u32 memory) { to::free_memory(memory); guest(join_free_memory); }

// ---- Files
u32 find_file(u32 number) {
    const u32 d = r32(Directory); if (number == 0xffffffff || !d) return 0;
    const bool sound = (number & 0x1100000) == 0x1100000; s32 i = 0, end = s32(r32(d + 4)); const u32 known = r32(Lookup) + (number & 0xffff) * 4;
    if (sound) { i = end; end = s32(u32(end) + r32(d + 8)); } else if (r32(Lookup)) if (const u32 file = r32(known)) return file;
    for (u32 file = d + FILES + u32(i) * FILE_BYTES; i < end; ++i, file += FILE_BYTES) if (r32(file + NUMBER) == number) { if (!sound) w32(known, file); return file; }
    return 0;
}
u32 find_bank(u32 memory, u32 number) {
    for (u32 i = 0; i < r16(memory + BANK_COUNT); ++i) if (r32(memory + BANKS + i * BANK_BYTES) == number) return i;
    return 0xffffffff;
}
u32 bank_index(u32 memory, u32 bank) { return (bank & 0xff000000) == 0x8000000 ? find_bank(memory, bank) : bank; }      // by number or by place
u32 file_state(u32 file) { return r32(file + STATE) & StateBits; }
void set_file_state(u32 file, u32 state) { w32(file + STATE, (r32(file + STATE) & KeepsState) | state << 24); }

void loaded_files_add(u32 file) {
    const u32 memory = file ? r32(file + MEMORY) : 0; if (!memory) return;
    for (u32 i = 0; i < u32(MostLoaded); ++i) if (!r32(LoadedFiles + i * 4)) { w32(LoadedFiles + i * 4, file); w8(memory + LOADED_AS, i); return; }
    w8(memory + LOADED_AS, 0xff);
}
void loaded_files_remove(u32 memory) { if (const s32 i = byte(memory + LOADED_AS); i != -1) w32(LoadedFiles + u32(i) * 4, 0); }

// The place of the entities in the loaded level
u32 level_entities() { const u32 map = r32(Map); if (!map || !r32(map + 0x18)) return 0; return map + 0x18 + r32(map + 0x18); }
void level_store_entities() { if (const u32 list = level_entities()) w32(EntityList, list); }

// Files move when memory is tidied, so the pointers between them are made anew
void file_fix_pointers(u32 file) {
    const u32 m = r32(file + MEMORY) | ReadyBit; w32(file + MEMORY, m);
    u32 p = m + r32(m + MODELS); for (u32 i = 0; i < r16(m + MODEL_COUNT); ++i, p += 0x28) w32(p + 0x0c, to::resolve_model_pointer(m, p));
    const u32 moves = m + r32(m + ANIMATIONS); for (u32 i = 0; i < r32(moves); ++i) w32(moves + i * 0x18 + 0x0c, to::resolve_anim_pointer(m, moves + 4 + i * 0x18));
    const u32 now = file ? r32(file + MEMORY) : 0, map = s32(now) < 0 && r32(now + MAP) ? now + MAP + r32(now + MAP) : 0; if (!map) return;
    for (u32 i = 0; i < r16(map); ++i) w32(map + i * 0x1c + 0x2c, to::resolve_section(m, i));
    level_store_entities();
}
template <class F> void each_loaded(F f) { for (u32 i = 0; i < u32(MostLoaded); ++i) if (const u32 file = r32(LoadedFiles + i * 4)) f(file); }
void fix_all_files() { each_loaded(file_fix_pointers); guest(worlds_refresh); }

// Makes room: throws away what can be made again and, if that is not enough for bytes, moves everything together. For now = false: counts down the frames since the last time.
void tidy_memory(bool now, u32 bytes) {
    if (!now) { if (byte(TidiedLately)) w8(TidiedLately, r8(TidiedLately) - 1u); return; }
    if (u32(r16(Reader)) - 1 < 2) guest(load_queue_wait);
    to::DrawSync(); to::free_memory_by_tag(5); to::free_memory_by_tag(6); to::free_memory_by_tag(1); to::clear_stale_floors(0);
    bool fits = false;
    if (bytes) { const Block owner(8); w32(owner, 0); fits = to::allocate_memory(owner, bytes, 0, 0) != 0; if (fits) free_block(r32(owner)); }
    if (!fits) guest(defragment_memory, 0);
    to::views_clear_tables(); to::reset_primitive_memory(); fix_all_files(); w8(TidyWanted, 0); w8(TidiedLately, 1);
}

void load_queue_reset(u32 how) {                        // 0: only the reader, 1: forget the queue, 2: cancel all that is in it
    if (how == 1) for (u32 i = 0; i < u32(QueueLength); ++i) w8(Queue + i * 12, 0xff);
    else if (how == 2) for (u32 i = 0; i < u32(QueueLength); ++i) {
        const u32 entry = Queue + i * 12; if (byte(entry) == -1) continue;
        if (r32(Handlers + u32(byte(entry)) * 16 + 8)) { w32(Current, entry); guest(r32(Handlers + u32(byte(entry)) * 16 + 12), r32(entry + 8)); }
        w8(entry, 0xff);
    }
    w16(ReadError, 0); w16(Reader, Stopped); w16(WaitFrames, 12); w32(Current, 0);
}
void load_queue_cancel_all() { if (u32(r16(Reader)) - 1 < 2) to::read_disc_cancel(); load_queue_reset(2); }
void load_queue_cancel_current() { if (u32(r16(Reader)) - 1 < 2) { to::read_disc_cancel(); w8(r32(Current), 0xff); } load_queue_reset(0); }
void load_queue_finish() { to::read_disc_cancel(); w16(ReadError, 0); w16(Reader, Stopped); w16(WaitFrames, 6); w8(r32(Current), 0xff); w32(ReadSector, 0); }
void add_to_queue(u32 sort, u32 file, u32 part, u32 where) { to::load_queue_add(sort, file << 8 | part, where); }

// Banks: parts of a file that come and go, mostly one for each section of a level
void bank_unload(u32 file, u32 bank) {
    const u32 m = file ? r32(file + MEMORY) : 0; if (!m) return;
    bank = bank_index(m, bank); if (!bank) return;
    const u32 b = m + bank * BANK_BYTES + BANKS;
    if (s32(bank) < s32(r16(m + BANK_COUNT)) && r16(b + BANK_STATE)) {
        to::objects_free_models(file);
        switch (r16(b + BANK_STATE)) {
        case 1: to::load_queue_remove(FileQueue, file); break;       // as in the original: not the queue of the banks
        case 3: load_queue_cancel_current(); break;
        case 2: case 4: to::free_textures(file, bank); to::section_free_object_data(m, bank); to::section_stop_sounds(m, bank); break;
        }
        if (const u32 owner = r32(b + BANK_MEMORY)) { free_block(r32(owner)); w32(b + BANK_MEMORY, 0); }
        w16(b + BANK_STATE, 0); to::clear_stale_floors(1);
    }
    to::refresh_section_flags(m); file_fix_pointers(file);
}
u32 bank_request(u32 file, u32 bank, u32 how) {         // 1: it is there, or needs no loading
    const u32 m = file ? r32(file + MEMORY) : 0; if (!m) return 0;
    bank = bank_index(m, bank); if (!bank) return 1;
    const u32 b = m + bank * BANK_BYTES + BANKS; if (r16(b + BANK_STATE)) return 0;
    if ((how & Wait) && !guest(load_queue_wait, 2)) return 0;
    add_to_queue(BankQueue, file, bank & 255, (r32(file) + (bank & 255)) | 0x40000000); w16(b + BANK_STATE, 1);
    if (!(how & Wait)) return 0;
    do guest(load_queue_wait); while (r16(b + BANK_STATE) != 2);
    return 1;
}
void file_unload_banks(u32 file) {
    const u32 m = file ? r32(file + MEMORY) : 0; if (s32(m) >= 0) return;
    for (u32 i = 1; i < r16(m + BANK_COUNT); ++i) bank_unload(file, i);
}
u32 bank_start_read(bool now, u32 file, u32 bank) {
    const u32 b = r32(file + MEMORY) + bank * BANK_BYTES + BANKS, bytes = r32(b + BANK_END) - r32(b + BANK_START);
    for (u32 i = 0; i < u32(MostBanks); ++i) {
        const u32 owner = BankMemory + i * 4; if (r32(owner)) continue;
        const u32 to = to::allocate_memory(owner, ((bytes >> 11) + 2) << 11, 4, 0); if (!to) { w8(TidyWanted, 1); return 0; }
        w32(b + BANK_MEMORY, owner); w16(b + BANK_STATE, 3);
        guest(now ? read_disc_now : read_disc_start, r32(file) + ((r32(b + BANK_START) + 0x7ff) >> 11), to, bytes); return 1;
    }
    return 0;
}
void bank_finish_read(u32 file, u32 bank) {
    const u32 m = r32(file + MEMORY), b = m + bank * BANK_BYTES + BANKS; w16(b + BANK_STATE, 2);
    const u32 data = r32(r32(b + BANK_MEMORY)); to::geo_download_gfx(file, data + r32(data), bank);
    to::refresh_section_flags(m); file_fix_pointers(file); to::bank_apply_ambient(m, bank); to::shrink_memory(data, r32(data) + 0x14);
}

void file_unload(u32 file) {
    if (!file) return;
    switch (r8(file + STATE + 3) & 15) {
    case 1: to::load_queue_remove(FileQueue, file); break;
    case 3: load_queue_cancel_current(); break;
    case 2: case 4:
        const u32 m = r32(file + MEMORY); if (r16(m + FILE_FLAGS) & 0x8000) return;                 // asked for with Forever
        to::section_free_object_data(m, 0); to::section_stop_sounds(m, 0); file_unload_banks(file); to::free_textures(file, 0); loaded_files_remove(m);
    }
    to::unload_matching_banks(file); to::world_remove(file, 0); free_block(r32(file + MEMORY) & ~ReadyBit); set_file_state(file, Away);
}
u32 file_load(u32 file, u32 how) {                      // 1: it is there
    if (!file) return 0;
    if (!byte(NoLevelBanks)) to::request_level_banks(r32(file + NUMBER), how & 7);
    if (s32(r32(file + MEMORY)) < 0) return 1;
    if (file_state(file)) return 0;
    if ((how & Wait) && !guest(load_queue_wait)) return 0;
    w32(file + STATE, (r32(file + STATE) & 0x8fffffff) | (how & 7) << 28); add_to_queue(FileQueue, file, 0, r32(file) | 0x20000000); set_file_state(file, Asked);
    if (!(how & Wait)) return 0;
    while (file_state(file) != Ready << 24) guest(load_queue_wait);
    if (how & Forever) { const u32 m = r32(file + MEMORY); w16(m + FILE_FLAGS, r16(m + FILE_FLAGS) | 0x8000); }
    return 1;
}
void load_number(u32 number, u32 how) { file_load(find_file(number), how); }

// A script's lines: +0 what, +1 length, +2 how many, +3 a flag, then the words. 6 with flag 0 names files, 7 ends the script.
template <class F> void each_file_in(u32 script, F f) {
    for (; r8(script) != 7; script += r8(script + 1)) if (r8(script) == 6 && !r8(script + 3)) for (u32 i = 0; i < r8(script + 2); ++i) f(r32(script + 4 + i * 4));
}
void preload_script_models(u32 script) {
    to::select_hero_model();
    each_file_in(script, [](u32 number) { if (number == HeroFile) number = r32(HeroModel); if (number && (number & 0xff000000) == 0x1000000) load_number(number, 0); });
}
// A file is read whole, or in pieces when there is no room for it and its textures at once: 0 the start, 1 the textures, 2 the rest. Piece 1 overwrites tables of piece 0's memory, which are put aside meanwhile.
u32 file_start_read(bool now, u32 file, u32 piece) {
    const u32 memory = file + MEMORY, size = r32(file + STATE) & 0xffffff, room = ((size >> 11) + 2) << 11, m = r32(memory); u32 owner = memory, bytes = size, sector = 0, tag = 3, from_top = 0, to = 0;
    if (r32(file + STATE) >> 28 & InPieces) {
        w8(LoadedHow, 2); tag = 0x43; from_top = 1;
        if (piece == 0) { to = to::allocate_memory(owner, room, tag, 0); if (to) w32(file + STATE, r32(file + STATE) & 0xdfffffff); else bytes = 0x1000; }
        else if (piece == 1) {
            to::allocate_memory(BuffersTemporary, 0x3000, 0x42, 1); fill(r32(BuffersTemporary), 0, 0x3000);
            owner = TexturesTemporary; bytes = r32(m + 0x0c) - r32(m + 0x14); sector = (r32(m + 0x14) + BANKS) >> 11;
        } else if (piece == 2) { bytes = r32(m + 0x14) + 0x14; free_block(r32(memory)); }
    } else w8(LoadedHow, 0);
    if (!to) to = to::allocate_memory(owner, room, tag, from_top);
    if (!to) { tidy_memory(true, room); to = to::allocate_memory(owner, room, tag, from_top); if (!to) return 0; }
    set_file_state(file, Reading); guest(now ? read_disc_now : read_disc_start, r32(file) + sector, to, bytes); return 1;
}
void restore_bank_table(u32 m) { copy(m + BANKS, m + BANK_TABLE + r32(m + BANK_TABLE), r16(m + BANK_COUNT) * BANK_BYTES); }
void file_finish_read(u32 file, u32 piece) {
    const u32 m = r32(file + MEMORY);
    if (r32(file + STATE) >> 28 & InPieces) {
        if (piece < 2) {
            if (piece == 1) { to::geo_download_gfx(file, r32(TexturesTemporary), 0xffffffff); free_block(r32(TexturesTemporary)); }
            if (!(r32(file + STATE) >> 28 & Wait)) add_to_queue(FileQueue, file, piece + 1, 0);
            return;
        }
        if (piece == 2) {                               // the tables that were put aside: textures, palettes, windows
            const u32 t = m + r32(m + 0x18), palettes = t + 0x10 + r32(t + 0x10), windows = t + 0x14 + r32(t + 0x14);
            copy(t + 0x0c + r32(t + 0x0c), r32(BuffersTemporary), r16(t + 2) * 16u); copy(palettes, r32(BuffersTemporary) + 0x1000, r16(t + 6) * 8u); copy(windows, r32(BuffersTemporary) + 0x2000, r16(t + 4) * 16u);
            free_block(r32(BuffersTemporary));
        }
    } else { to::geo_download_gfx(file, m + 0x14 + r32(m + 0x14), 0); to::shrink_memory(m, r32(m + 0x14) + 0x14); }
    loaded_files_add(file); w32(m + OWN_SECTOR, r32(file)); file_fix_pointers(file); to::bank_apply_ambient(m, 0); restore_bank_table(m); set_file_state(file, Ready);
    for (u32 i = 0; i < 2; ++i) if (const u32 script = to::find_script(file, r32(FirstScripts + i * 4))) preload_script_models(r32(file + MEMORY) + script);
}

void lookup_level_files() { for (u32 i = 0; i < u32(LevelFileCount); ++i) w32(LevelFiles + i * LevelFileBytes + LEVEL_FILE, find_file(r32(LevelFiles + i * LevelFileBytes))); }
void directory_load() {
    const u32 bytes = r32(DirectorySize);
    if (r32(Directory)) {
        for (s32 i = 0; i < s32(r32(r32(Directory))); ++i) file_unload(r32(Directory) + FILES + u32(i) * FILE_BYTES);
        free_block(r32(Directory)); free_block(r32(Lookup));
    }
    const u32 d = to::allocate_memory(Directory, ((bytes >> 11) + 2) << 11, 0x40, 0); if (!d) return;
    to::read_disc_now(r32(DirectoryAt), d, bytes);
    const u32 now = r32(Directory), start = r32(FileStart); w32(LookupSize, 0);
    for (s32 i = 0; i < s32(r32(now)); ++i) {
        const u32 file = now + FILES + u32(i) * FILE_BYTES, number = r16(file + NUMBER); if (r32(LookupSize) < number) w32(LookupSize, number + 1);
        w32(file, r32(file) + start);
    }
    to::shrink_memory(d, bytes); for (u32 i = 0; i < u32(MostLoaded); ++i) w32(LoadedFiles + i * 4, 0);
    to::allocate_memory(Lookup, r32(LookupSize) << 2, 0x40, 0); fill(r32(Lookup), 0, r32(LookupSize) << 2);
    w32(TextFont, find_file(Fonts)); w32(MenuFont, find_file(MenuPicture)); lookup_level_files();
    wall_pictures([](u32 number) { const u32 file = find_file(number); return file ? r32(file) : 0u; });
}
void directory_load_if_needed() { if (!r32(Directory)) directory_load(); }

// Loads the banks of the sections that can be seen from where the player and the camera are, drops the others
void stream_sections() {
    const u32 file = r32(CommonFile), m = file ? r32(file + MEMORY) : 0; if (s32(m) >= 0) return;
    const u32 count = std::min<u32>(r16(m + BANK_COUNT), 63); u32 wanted[8] = {};
    if (const u32 data = to::section_data(u32(half(r32(PlayerBody) + IN_SECTION)))) { wanted[0] = r32(data); wanted[1] = r32(data + 4); }
    for (u32 body : {PlayerBody, CameraBody}) { const u32 bank = r8(to::section_record(u32(half(r32(body) + IN_SECTION))) + 0x0e); wanted[bank >> 5] |= 1u << (bank & 31); }
    auto is_wanted = [&](u32 i) { return wanted[i >> 5] >> (i & 31) & 1; }; auto is_there = [&](u32 i) { return r32(m + BANKS + i * BANK_BYTES + BANK_MEMORY) != 0; };
    for (u32 i = 1; i < count; ++i) if (!is_wanted(i) && is_there(i)) bank_unload(file, i);
    for (u32 i = 1; i < count; ++i) if (is_wanted(i) && !is_there(i)) bank_request(file, i, 0);
}
bool bank_is_loaded(u32 file, u32 bank) {
    const u32 m = file ? r32(file + MEMORY) : 0; if (s32(m) >= 0) return false;
    const s32 i = s32(bank_index(m, bank)); return i < 1 || (i < s32(r16(m + BANK_COUNT)) && r16(m + BANKS + u32(i) * BANK_BYTES + BANK_STATE) == 2);
}

// Packed data with the letters EDL: +3 the method, bit 7 the order of bytes; then two sizes. What the unpacker works with: +0 to, +4 from, +8 +0xc the sizes, +0x10 method, +0x14 our order of bytes, +0x18 theirs, +0x1c error
u32 edl_word(u32 job, u32 v) { return r32(job + 0x18) == r32(job + 0x14) ? v : __builtin_bswap32(v); }
void edl_read_header(u32 job) {
    const u32 from = r32(job + 4); if (r8(from) != 'E' || r8(from + 1) != 'D' || r8(from + 2) != 'L') { w32(job + 0x1c, u32(-3)); return; }
    w32(job + 0x18, r8(from + 3) >> 7); w32(job + 0x10, r8(from + 3) & 0x7f); if ((r8(from + 3) & 0x7f) > 2) { w32(job + 0x1c, u32(-4)); return; }
    w32(job + 0x1c, 0); w32(job + 8, edl_word(job, r32(from + 4))); w32(job + 0x0c, edl_word(job, r32(from + 8)));
}
u32 edl_size(u32 from, u32 which) { const Block job(0x20); w32(job + 4, from); w32(job + 0x14, 0); edl_read_header(job); return r32(job + 0x1c) ? 0 : r32(job + which); }
void edl_decode(u32 job) { edl_read_header(job); if (!r32(job + 0x1c) && r32(job + 0x10) == 2) to::edl_unpack(job); }
bool edl_unpack_to(u32 to, u32 from) { const Block job(0x20); w32(job, to); w32(job + 4, from); w32(job + 0x14, 0); edl_decode(job); return !r32(job + 0x1c); }

// ---- Code blocks: the menus and the levels' own code take turns in one place of memory. Block 0 is none.
void code_block_read(u32 number) {
    const u32 room = ((CodeSize >> 11) + 2) << 11; to::allocate_memory(CodeMemory, room, 0, 0); fill(r32(CodeMemory), 0, room); to::read_disc_now(r32(CodeBlocks + number * 8), r32(CodeMemory), CodeSize);
}
void code_block_install(u32 number) {
    to::DrawSync(); guest(VSync, 0); guest(FlushCache); to::copy_memory(CodePlace, r32(CodeMemory), CodeSize); free_block(r32(CodeMemory)); w8(CodeLoaded, number);
}
void load_code_block(u32 number) {
    to::DrawSync(); guest(VSync, 0); guest(FlushCache);
    if (number && r8(CodeLoaded) != number) { code_block_read(number); code_block_install(number); }
}

// ---- Things that wait for the picture to be dark
void run_after_fade(u32 what) { w32(AfterFade, what); to::start_fade_out(16); to::fade_music(0, 16, 0); to::sfx_lower_entity_volume(r32(Player), 16); }
bool after_fade_update() {
    if (!r32(AfterFade)) return false;
    if (!to::get_fade_state()) { guest(r32(AfterFade)); w32(AfterFade, 0); }
    return true;
}

// ---- The record
void store_backpack() {
    move(Pack, HeldPack, PACK_ITEMS * 4); move(PackMarks, HeldMarks, 16); w8(PackByte1, r8(HeldByte1)); w8(PackByte2, r8(HeldByte2)); w32(PackMark, r32(HeldMark));
}
void restore_backpack() {
    to::backpack_init();
    for (u32 item = Pack; item < Pack + PACK_ITEMS * 4; item += 4) if (half(item) != -1 && byte(item + 2) > 0) to::backpack_add_item(u32(half(item)), u32(byte(item + 2)));
    move(HeldMarks, PackMarks, 16); w8(HeldByte1, r8(PackByte1)); w8(HeldByte2, r8(PackByte2)); w32(HeldMark, r32(PackMark));
}
void checkpoint_store_progress() {
    store_backpack(); w16(SavedValues, r16(Lives)); w16(SavedValues + 2, r16(Health)); w16(SavedValues + 4, r16(Crystals)); w16(SavedValues + 6, r16(Pieces)); w8(SavedByte, r8(OtherSaved));
}
void checkpoint_restore_progress() {
    restore_backpack(); const u32 lives = r16(SavedValues), health = r16(SavedValues + 2), crystals = r16(SavedValues + 4), pieces = r16(SavedValues + 6);
    w16(ShownLives, lives); w16(Lives, lives); w16(ShownHealth, health); w16(Health, health); w16(ShownCrystals, crystals); w16(Crystals, crystals); w16(ShownPieces, pieces); w16(Pieces, pieces); w8(OtherSaved, r8(SavedByte));
}
void new_game_progress_reset() {
    to::backpack_give_start_items();
    w32(FirstTime, 1); w16(Record + 0x90, 600); w16(Record + 0x92, 0); for (u32 i = 0; i < 7; ++i) w32(Story + i * 4, 0); w32(Record + 0x88, 0); w32(Record + 0x8c, 0);
    w16(ShownLives, 5); w16(Lives, 5); w16(SavedValues, 5); w16(ShownHealth, 50); w16(Health, 50); w16(SavedValues + 2, 50);
    w16(ShownCrystals, 0); w16(Crystals, 0); w16(SavedValues + 4, 0); w16(ShownPieces, 0); w16(Pieces, 0); w16(SavedValues + 6, 0);
    w16(LevelToPlay, 2); w16(LevelReached, 2); w32(LevelsDone, 4); for (u32 i = 0; i < 8; ++i) { w16(Bests + i * 8, 0); w32(Bests + i * 8 + 4, 0); }
    fill(Seen, 0, 22);
}
void start_chosen_level() { go_to_level(r8(LevelToPlay)); }                      // from the map
void game_state_init() {
    fill(Record, 0, RECORD_BYTES); w8(Record, 1); w8(EffectsLevel, 7); w8(MusicLevel, 5); w32(Record + 4, 1);
#ifdef ATLANTIS_EU
    w8(Record + 0x0b, 21);                              // Europe starts without rumble, and has an option more
#else
    w8(RumbleLevel, 2);
#endif
    w32(at(0x800966d0, 0x80096a50), 0); w8(at(0x80095c1c, 0x80095f8c), 1); w8(NoLevelBanks, 0); new_game_progress_reset();
}

// A short trip out of the level (the change of hero): what is left of each placement goes into a byte, and for two kinds of movable things the place as well
constexpr u32 P_FLAGS = 0x10, P_DOOR = 0x1a, P_HEADING = 0x34, P_VALUE = 0x36, PLACEMENT_BYTES = 0x14; enum : u32 { ValueBits = 15, Hidden = 0x10, Used = 0x20, Gone = 0x40 };
void level_state(bool save) {
    const Block p(0x40); u32 out = LevelState; s32 used = 0;
    for (u32 i = 0, row = r32(Placements); s32(i) < s32(r32(r32(EntityList) + 8)); ++i, row += PLACEMENT_BYTES) {
        to::placement_unpack(r32(row), p, i, row); u32 gone = r32(row + 8); const u32 kind = to::placement_get_class(p), type = to::placement_get_type(p);
        const bool moves = (kind == 2 && type == 0x17) || (kind == 4 && type == 0x58); const u32 e = save ? r32(row + 4) : 0;
        if (e) {
            const u32 own = r32(e + DEFINITION); move(p, own, 0x38); gone = r32(own + 0x38);
            if (moves) { const u32 at = r32(e + BODY); w32(p, u32(s32(r32(at)) >> 10)); w32(p + 8, u32(s32(r32(at + 4)) >> 10)); w32(p + 4, u32(s32(r32(at + 8)) >> 10)); w16(p + P_HEADING, r16(r32(e + 0x20) + 0x60)); }
        }
        if (moves) {                                    // the place in 16 bits for each axis and the low five bits of all three together; then half of the heading
            u32 low = 0; if (!save) low = u32(r8(out + 6)) << 8 | r8(out + 7);
            for (u32 k = 0; k < 3; ++k) {
                if (save) { const u32 v = r32(p + k * 4); w8(out + k * 2, v >> 13); w8(out + k * 2 + 1, v >> 5); low += (v & 31) << k * 5; }
                else w32(p + k * 4, (u32(r8(out + k * 2)) << 8 | r8(out + k * 2 + 1)) * 32 + (low >> k * 5 & 31));
            }
            if (save) { w8(out + 6, low >> 8); w8(out + 7, low); w8(out + 8, r8(p + P_HEADING)); } else w16(p + P_HEADING, r8(out + 8));
            out += 9; used += 9;
        }
        const bool door = kind == 5 && type == 2;
        if (save) {
            u32 v = (door ? r16(p + P_DOOR) : r8(p + P_VALUE)) & ValueBits; if (r16(row + 12) & 2) v |= Used; if (!(r16(p + P_FLAGS) & 0x40)) v |= Hidden; if (gone & 1) v |= Gone;
            w8(out, v);
        } else {
            const u32 v = r8(out); if (door) w16(p + P_DOOR, v & ValueBits); else w8(p + P_VALUE, v & ValueBits);
            if (!(kind == 5 && type == 6) && (v & Used)) w16(row + 12, r16(row + 12) | 2);
            if (v & Hidden) w16(p + P_FLAGS, r16(p + P_FLAGS) & 0xffbf);
            if (v & Gone) w32(row + 8, r32(row + 8) | 1);
        }
        ++out; if (++used >= 1000) return;              // no more room: the original stops for ever here
        if (!save) to::placement_write_back(r32(row), p, row);
    }
}
void level_state_save() { w8(BackCheckpoint, r8(Checkpoint)); w8(BackLevel, r8(Level)); w8(BackHero, r8(r32(Player) + HERO_KIND)); level_state(true); }
void leave_level_with_state_saved() { level_state_save(); w8(ComesBack, 1); run_after_fade(at(0x800145e8, 0x800145e8)); }
void request_mode_15() { go_to_level(MapMenus); }
void request_mode_change() { go_to_level(TitleMenus); }

// ---- Packs: the models each part of a level needs. A checkpoint's definition names up to four triggers, a trigger up to five packs.
using List = std::vector<u32>;
bool get_section_pack_list(u32 number, List& to) {
    const u32 file = r32(level_file(NextLevel) + LEVEL_FILE), script = to::find_script(file, number); if (!script) return false;
    u32 n = 0; each_file_in(r32(file + MEMORY) + script, [&](u32 v) { if ((v & 0xff000000) == 0x1000000) { if (n < to.size()) to[n] = v; else to.push_back(v); ++n; } }); return true;
}
u32 trigger_get_pack_id(u32 i, u32 trigger) { const s32 n = i < 5 ? half(trigger + 0x1c + i * 2) : 0; return n ? u32(n) + 0xffffff : 0; }
void unload_pack(u32 number) { to::destroy_entities_using_pack(number); file_unload(find_file(number)); }
constexpr u32 PackList = 25;
void swap_loaded_packs(const List& wanted, List& unwanted) {
    for (u32 i = 0; i < PackList; ++i) for (u32 k = 0; k < PackList; ++k) if (unwanted[k] == wanted[i]) unwanted[k] = 0;
    for (u32 i = 0; i < PackList; ++i) if (unwanted[i]) unload_pack(unwanted[i]);
    for (u32 i = 0; i < PackList; ++i) if (wanted[i]) load_number(wanted[i], 0);
}
enum : u32 { FirstPacks = 0x40080d8, AllPacks = 0x40080d9 };        // two scripts of a level's file
void restore_checkpoint_packs(s32 place, s32 checkpoint) {
    List wanted(PackList), unwanted(PackList); bool found = false;
    if (checkpoint) {
        const u32 own = r32(to::placement_get_entity(u32(place)) + DEFINITION); to::music_play_for_checkpoint(u32(half(own + 0x20))); u32 n = 0;
        for (u32 k = 0; k < 4; ++k) {
            const s32 id = half(own + 0x12 + k * 2); const u32 trigger = id == -1 ? 0 : r32(to::placement_get_entity(u32(id)) + DEFINITION); if (!trigger) continue;
            found = true; for (u32 i = 0; i < 5; ++i) if (const u32 pack = trigger_get_pack_id(i, trigger)) wanted[n++] = pack;
        }
    }
    if (found) { if (get_section_pack_list(AllPacks, unwanted)) swap_loaded_packs(wanted, unwanted); }
    else if (get_section_pack_list(FirstPacks, wanted) && get_section_pack_list(AllPacks, unwanted)) swap_loaded_packs(wanted, unwanted);
}
bool player_within(u32 own, u32 body) { return math::largest_axis(load_vector(body), load_vector(r32(r32(Player) + BODY))) >> 10 < half(own + 0x1a) * 128 / 10; }
void trigger_packs(u32 e, u32 body, bool load) {        // once each time the player comes near
    const u32 own = r32(e + DEFINITION); if (load && !half(own + 0x1a)) return;
    if (!player_within(own, body)) { w16(body + 0x6e, 0); return; }
    if (half(body + 0x6e)) return;
    w16(body + 0x6e, 1); for (u32 i = 0; i < 5; ++i) if (const u32 pack = trigger_get_pack_id(i, own)) { if (load) load_number(pack, 0); else unload_pack(pack); }
}

// ---- Back to the last checkpoint
constexpr u32 LivesOff = at(0x800959c0, 0x80095d30), OwnStart = at(0x800959c4, 0x80095d34), SpawningAll = at(0x80095940, 0x80095cb0), SpawnMore = at(0x80095944, 0x80095cb4), StartSong = at(0x80095930, 0x80095ca0), RestartMessage = at(0x80095928, 0x80095c98), Dying = at(0x80095938, 0x80095ca8), StartPlace = at(0x80096678, 0x800969f8), StartAngles = at(0x80096684, 0x80096a04),
              CameraState = at(0x80096608, 0x80096988), CameraTimer = at(0x80096604, 0x80096984), Level5Done = at(0x800a1380, 0x800a17d0), Level8Hero = at(0x800a24f0, 0x800a28f0);
void spawn_start(bool second) { to::entities_spawn_near(1, 0, 1, second); to::entities_spawn_near(1, 1, 0, second); }      // second: as after the event that changes the level
u32 checkpoint_place() { return u32(half(CheckpointPlaces + u32(byte(Checkpoint)) * 2)); }
void do_checkpoint_restart() {
    const s32 l = level(); const bool from_start = l == Level4 || l == Level13 || l == Level8 || l == Level14; w32(LivesOff, !from_start); w32(OwnStart, from_start);
    if (half(Lives) <= 0) { w32(ExitStep, 1); return; }
    const u32 eye = r32(r32(Camera) + BODY), body = r32(r32(Player) + BODY);
    to::stop_all_audio_and_loading(); w32(CameraState, 2); w32(CameraTimer, 0); to::camera_triggers_cancel(); restore_checkpoint_packs(half(CheckpointPlaces + u32(byte(Checkpoint)) * 2), byte(Checkpoint));
    w32(SpawningAll, 1); if (!byte(Checkpoint)) spawn_start((level() == Level9 && r32(Story)) || (level() == Level5 && r32(Level5Done)));
    w32(SpawningAll, 0); to::hero_init(r32(Player));
    if (body) if (const u32 file = r32(body + MODEL_FILE); !file || s32(r32(file + MEMORY)) >= 0) file_load(file, 5);
    if (byte(Checkpoint) > 0) if (const u32 stand = to::placement_get_entity(checkpoint_place())) to::place_player_at_checkpoint(stand);      // the original stops for ever if there is none
    if (r32(OwnStart)) {
        move(body, StartPlace, 12); const u32 song = r32(StartSong); w32(body + ANGLES, r32(StartAngles)); w16(body + ANGLES + 4, r16(StartAngles + 4));
        to::music_play_for_checkpoint(song); to::level_entities_reset(); if (level() == Level8) move(r32(r32(Player) + HERO_STATE), Level8Hero, 0x64);
        to::camera_reset_behind_player(0);
    }
    if (level() == Level5 && r32(Level5Done)) { to::level_entities_reset(); w32(SpawningAll, 1); to::entities_spawn_near(1, 0, 1, 1); w32(SpawningAll, 0); }
    for (u32 b : {body, eye}) w16(b + IN_SECTION, to::section_at_position(b, u32(half(b + RADIUS))));
    if (!byte(ComesBack)) go_to(Resuming); else if (r32(RestartMessage)) guest(message_start, 0x900022c);
    w32(Dying, 0); w32(SpawnMore, 1); if (!r32(OwnStart) && level() != Level5 && level() != FirstLevel) { to::entities_store_all(); to::delete_finished_entities(); }
}
void restart_at_checkpoint(bool faded) { if (faded) run_after_fade(at(0x8002ed6c, 0x8002ef80)); else do_checkpoint_restart(); }
void level_state_load() { w8(Checkpoint, r8(BackCheckpoint)); restart_at_checkpoint(false); level_state(false); }

// ---- Leaving a level: ExitStep 1 to 3 the game is over, 4 to 6 one frame each until the picture goes dark
void level_exit_trigger(u32 e) {
    const u32 own = r32(e + DEFINITION); const s32 what = half(own + 0x1a);
    if (what == 12) w32(Story, 1); if (what == 7) w32(Story + 4, 1); if (what == 8) w32(Story + 8, 1);
    if (what == 11 && !r32(Story)) return;
    w16(own + 0x1c, r16(own + 0x1c) - 1u); if (half(own + 0x1c) != -1) return;
    w32(ExitStep, 4); w32(e, r32(e) | 0x200); w32(ExitTaken, u32(what)); if (level() == FirstLevel) restore_backpack();
}
void level_exit_choose_next() {
    const u32 to = r32(Exits + r32(ExitTaken) * EXIT_BYTES); if (r32(FirstTime) && !(r32(LevelsDone) & 0x10000)) { w32(FirstTime, 0); w16(LevelReached, to); }
    go_to_level(MapMenus); w32(ExitStep, 0); w16(LevelToPlay, r16(LevelReached)); w32(LevelsDone, r32(LevelsDone) | 1u << (to & 31));
}
void level_exit_update() {
    const s32 step = s32(r32(ExitStep)); if (!step) return;
    if (step < 4) go_to(GameOver); else if (step < 6) w32(ExitStep, u32(step + 1)); else if (step == 6) run_after_fade(at(0x80039908, 0x80039b48));
}

// ---- One step of a level
void screen_message() {
    to::text_set_font(UpdateView, r32(TextFont), 0x5000068); to::text_set_style(UpdateView, 8, 8, 0, 0x106); guest(text_print, UpdateView, 0x2000064, 0x6808000, r32(Message));
}
void update_world() {
    auto step = [](u32 n) { if (at(1, 0)) w32(at(0x80095e2c, 0x00000000), n); };         // the USA version notes how far it has come
    step(0); if (after_fade_update()) return;
    step(1); if (r32(MessageTime)) { w32(MessageTime, r32(MessageTime) - 1); screen_message(); }
    step(2); level_exit_update(); if (byte(BackpackOpen)) { to::backpack_screen_update(); return; }
    step(3); w32(at(0x80094ff8, 0x80095368), 0); if (byte(at(0x800956b8, 0x80095a28)) == 2) w16(r32(r32(Player) + MODEL) + 0xa0, 1485);
    step(4); if (byte(WorldStopped) >= 15) { to::entity_update(r32(OnlyEntity)); return; }
    step(5); to::entities_spawn_near(0, 0, 0, 0); step(6); to::update_platforms_first(); step(7); to::carry_riders();
    step(8); { const FastStack fast; to::update_all_actor_floors(); }
    step(9); to::update_active_entities(); step(10); to::update_misc_entities(); step(11); to::update_triggers();
    step(12); to::collide_pickups(); to::collide_missiles(); to::collide_bodies_push_apart(); to::collide_melee_attacks(); to::move_and_collide_all();
    step(13); to::update_animated_entities(); step(14); to::static_entities_despawn_check(); step(15); to::delete_finished_entities();
    step(16); to::particles_update(); to::item_message_update();
    step(17); if (half(at(0x80096754, 0x80096ad4)) > 0) w16(at(0x80096754, 0x80096ad4), r16(at(0x80096754, 0x80096ad4)) - 1u); if (r32(MessageTime)) screen_message();
    step(18);
}
void pause_if_pad_missing() { if ((r16(PadMissing) & 3) && to::can_pause()) { guest(pause_menu_reset); w8(GamePaused, 1); go_to(Paused); to::sound_pause_all(1); } }
bool note_who_is_where() {
    const u32 eye = r32(Camera), player = eye ? r32(Player) : 0; if (!player) return false;
    w32(CameraBody, r32(eye + BODY)); w32(PlayerBody, r32(player + BODY)); w32(PlayerModel, r32(player + MODEL)); return true;
}
bool stays_in_level() { return u32(r8(ModeNext)) - Paused > 1; }        // not about to pause or open the backpack
void level_update_frame() {
    if (byte(ModeStarts) == 1) w8(at(0x80095f86, 0x800962f2), 0xff);
    to::view_select(UpdateView); if (!note_who_is_where()) return;
    const u32 body = r32(PlayerBody); if (!body) return;
    if (const u32 file = r32(body + MODEL_FILE); file && !file_state(file)) file_load(file, 5);
    if (!(r16(u32(half(r32(PlayerBody) + IN_SECTION)) * 10 + r32(SectionStates)) & 0xf00)) { const FastStack fast; stream_sections(); return; }     // the ground is not there yet
    if (byte(DemoState)) to::read_pad();
    to::pause_check_and_run(); to::backpack_check_open();
    if (stays_in_level()) {
        update_world(); const FastStack fast; to::camera_update(); to::camera_water_check(); to::update_trails(); to::message_update(); to::hud_update();
    }
    if (!byte(DemoState)) pause_if_pad_missing();
}
void level_draw_frame() {
    if (byte(ModeStarts)) w8(ModeStarts, 0);
    if (!note_who_is_where()) return;
    w32(KeptX, r32(r32(Player)));
    { const FastStack fast; to::view_select(PictureView);
      for (u32 part : {animate_all_files, lights_expire, build_view_matrices, underwater_draw_order, camera_start_section, clear_section_visibility, find_visible_sections, update_ambience,
                       draw_world, draw_trails, sprites_draw_all, draw_all_shadows, objects_draw_all}) guest(part);
      if (stays_in_level()) { guest(hud_draw, 0); to::message_box_draw(); guest(message_draw); } }
    w32(r32(Player), r32(KeptX));                       // the first word of the player: flags
}

// ---- Starting and ending a level
void reset_frame_counters() { w32(FieldsNow, 0); w32(Updates, 0); w32(Steps, 0); w32(FramesNow, 0); }
void set_screen_message(u32 text, u32 time) { w32(Message, text); w32(MessageTime, time); }
void level_objects_init() {
    w32(at(0x800949c8, 0x80094d38), 0); w32(AfterFade, 0); w32(Player, 0); w32(Camera, 0); w16(at(0x80096754, 0x80096ad4), 0); w32(at(0x80096758, 0x80096ad8), 0); to::item_heap_reset(); to::entities_drop_draw_data(); w32(at(0x8009671c, 0x80096a9c), at(0x80095e90, 0x800961fc));
    set_screen_message(at(0x80095e98, 0x80096204), 0); to::particles_alloc(); if (const u32 list = level_entities()) to::level_entities_init(list);
    if (level() == FirstLevel) store_backpack();
}
void level_objects_start() {
    to::view_set_borders(PictureView, 0, 0); w8(Checkpoint, 0); w8(at(0x800956b7, 0x80095a27), 2); spawn_start(level() == Level9 && r32(Story));
    const u32 body = r32(r32(Player) + BODY), eye = r32(r32(Camera) + BODY); w32(at(0x80096718, 0x80096a98), u32(math::distance_flat(load_vector(body), load_vector(eye)))); w32(at(0x80096720, 0x80096aa0), u32(difference(s32(r32(eye + 8)), s32(r32(body + 8))) >> 10));
    if (level() == Level4) w32(body + 8, r32(body + 8) + 0xfa000);
    move(StartPlace, body, 12); w32(StartAngles, r32(body + ANGLES)); w16(StartAngles + 4, r16(body + ANGLES + 4)); w32(Dying, 0);
    if (byte(ComesBack)) level_state_load();
    w8(ComesBack, 0); if (level() == FirstLevel && r32(LevelsDone) != 4) to::entity_fire_links(r32(Player));
}
void level_special_start() {                            // the mini games fill the screen with their own things
    u32 items = at(0x8008a394, 0x8008a704), count = 6; const s32 l = level();
    if (l == TitleMenus || l == MapMenus || l == LastMenus) return;
    switch (l) {
    case Level4: guest(at(0x8009f010, 0x8009f390)); items = at(0x800960e4, 0x80096450); count = 4; break;
    case Level5: guest(at(0x8009e674, 0x8009eaac)); break;
    case Level8: items = at(0x80096124, 0x80096490); count = 4; break;
    case Level13: items = at(0x80096164, 0x800964d0); count = 3; break;
    case Level14: items = at(0x8008a3f4, 0x8008a764); count = 7; break;
    }
    to::hud_init_items(items, count); to::entities_spawn_near(1, 0, 0, 0);
}
void level_view_start() {
    w32(CameraBody, r32(r32(Camera) + BODY)); w32(PlayerBody, r32(r32(Player) + BODY)); w32(PlayerModel, r32(r32(Player) + MODEL));
    for (u32 part : {clear_ambience, camera_init_level, build_view_matrices, underwater_draw_order, camera_start_section, clear_section_visibility, find_visible_sections, update_ambience, weather_free_all, trails_init}) guest(part);
    to::view_set_borders(PictureView, 0, 0); if (byte(at(0x80095ede, 0x8009624a))) to::weather_create(at(0x800967d0, 0x80096b50), at(0x80095fd4, 0x80096340));
}
bool has_entities() { const u32 list = level_entities(); return list && r32(list + 8); }
void level_start_normal() {
    to::random_seed(); to::trails_init(); to::entity_lists_clear(); if (!has_entities()) return;
    level_objects_init(); level_objects_start(); level_view_start(); stream_sections();
}
void level_start_special() {
    if (has_entities()) { level_special_start(); stream_sections(); }
    to::random_seed(); reset_frame_counters(); tidy_memory(true, 0); to::clear_stale_floors(0);
}
void shutdown_level() { to::DrawSync(); guest(VSync, 0); to::stop_all_audio_and_loading(); to::views_clear_tables(); to::all_objects_free_on_reset(); to::reset_primitive_memory(); }
void level_unload_files() {
    to::reset_sounds(); to::lights_clear(); shutdown_level(); to::free_memory_by_tag(9); to::weather_free_all();
    file_unload(r32(level_file(Level) + LEVEL_FILE)); tidy_memory(true, 0); directory_load_if_needed();
}
void level_shutdown() {
    to::DrawSync(); load_queue_cancel_all(); to::stop_all_rumble(); level_unload_files(); to::allocate_primitive_memory(); w32(CameraBody, 0); w32(PlayerBody, 0); w32(PlayerModel, 0);
}
void set_view_flags(bool on) { for (u32 v : {PictureView, FirstView}) w8(v + VIEW_FLAGS, on ? r8(v + VIEW_FLAGS) | 1u : r8(v + VIEW_FLAGS) & (v == PictureView ? 0xfeu : 0xf6u)); }
bool loading_picture = false; u32 loading_since = 0;       // a loading picture is up, and since which refresh
void loading_screen_load() {
    loading_picture = false;
    if (byte(at(0x80095c1c, 0x80095f8c))) return;
    const u32 file = find_file(LoadingPicture); file_load(file, Wait); const u32 picture = r32(level_file(NextLevel) + LEVEL_PICTURE); if (!picture) return;
    const s32 i = s32(to::model_index(file, picture)); if (i < 0) return;
    const u32 m = r32(file + MEMORY); bank_request(file, r8(m + r32(m + MODELS) + u32(i) * 0x28 + 0x10), Wait); set_view_flags(false); loading_picture = true;
}
// Ours, settings.ini: loading_screens. With "2s" a loading picture stays at least two seconds. The game stands still meanwhile, with all its counters, as while the console waited for its drive.
void loading_screen_stay() {
    if (!loading_picture || setting("loading_screens", "ATLANTIS_LOADING_SCREENS") != "2s") return;
    loading_picture = false; while (guest(VSync, u32(-1)) - loading_since < u32(at(120, 100))) guest(VSync, 0);
}
void demo_save_options() {                              // a demo plays with its own
    w8(KeptLayout, r8(PadLayout)); w8(KeptRumble, r8(RumbleLevel)); w8(KeptEffects, r8(EffectsLevel)); w8(KeptMusic, r8(MusicLevel)); w8(EffectsLevel, 7); w8(PadLayout, 0); w8(RumbleLevel, 0); w8(MusicLevel, 4);
}
void pick_next_demo() {
    if (byte(NextLevel) == TitleMenus) { w8(DemoState, 0); return; }
    const s32 n = (byte(DemoNumber) + 1) % 4; w8(DemoNumber, u32(n)); w8(NextLevel, r8(DemoLevels + u32(n))); reset_frame_counters(); demo_save_options();
}
void demo_restore_options() { w8(PadLayout, r8(KeptLayout)); w8(RumbleLevel, r8(KeptRumble)); w8(EffectsLevel, r8(KeptEffects)); w8(MusicLevel, r8(KeptMusic)); }
void demo_load_recording() {
    w32(DemoFrame, 0); w32(DemoEnds, 0xffffffff); to::allocate_memory(DemoMemory, 0x2000, 2, 0); if (const u32 to = r32(DemoMemory)) to::read_disc_now(r32(DemoSectors + u32(byte(DemoNumber)) * 8), to, 5400);
    w32(Held, 0); w16(StickY, 0); w16(StickX, 0); w16(RightY, 0); w8(DemoState, 2); w16(RightX, 0);
}
void level_load_update() {                              // the loading screen, a step at a time; each step waits until the reader has nothing to do
    const u32 file = r32(level_file(NextLevel) + LEVEL_FILE);
    if (byte(LoadStep) != byte(LoadStepSeen)) { if (guest(load_queue_busy)) return; w8(LoadStepSeen, r8(LoadStep)); }
    switch (r8(LoadStep)) {
    case 1: {
        w8(MayCatchUp, 0); to::set_display_mask(0); to::clear_screen_buffers(); if (byte(DemoState)) pick_next_demo();
        w8(LevelSong, r8(level_file(NextLevel) + LEVEL_SONG)); level_shutdown(); to::play_movie_and_restore(0xffffffff, 30); to::set_display_mask(0);
        load_code_block(r8(level_file(NextLevel) + LEVEL_CODE)); to::view_set_borders(PictureView, 0, 0); loading_screen_load();
        const s32 next = byte(NextLevel); if (next != TitleMenus && next != MapMenus && next != LastMenus) load_number(PlayerFile, 0);
        if (byte(NextLevel) > 22) w8(NextLevel, 0);
        w8(LevelChanged, level() != byte(NextLevel)); w8(Level, r8(NextLevel)); to::start_fade_in(32); to::set_display_mask(1); w8(LoadStep, 2); loading_since = guest(VSync, u32(-1)); break;
    }
    case 2: if (!half(FadingIn)) w8(LoadStep, 3); break;
    case 3: {
        file_unload(find_file(LoadingPicture)); const u32 code = r8(level_file(NextLevel) + LEVEL_CODE); if (code && r8(CodeLoaded) != code) break;
        if (file_load(file, InPieces)) w8(LoadStep, 4); break;
    }
    case 4: to::world_setup_zones(file); level_start_normal(); w8(LoadStep, 5); break;
    case 5: level_start_special(); loading_screen_stay(); to::start_fade_out(32); w8(LoadStep, 6); break;
    case 6:
        if (byte(FadingNow)) break;
        go_to(r8(level_file(NextLevel) + LEVEL_MODE)); w8(LoadStep, 1); w8(LoadStepSeen, 1); if (byte(DemoState)) demo_load_recording();
        set_view_flags(true); to::clear_screen_buffers(); to::set_display_mask(1); to::start_fade_in(16); w8(MayCatchUp, 1); break;
    }
}
void level_resume() {
    if (guest(load_queue_busy)) return;
    to::set_display_mask(0); go_to(r8(level_file(NextLevel) + LEVEL_MODE)); tidy_memory(true, 0); to::stop_bank_voices(0xffffffff); to::stop_all_rumble(); to::entities_spawn_near_now(); to::random_seed();
    level_view_start(); reset_frame_counters(); for (int twice = 0; twice < 2; ++twice) { stream_sections(); guest(load_queue_wait); }
    to::clear_screen_buffers(); to::set_display_mask(1); to::start_fade_in(16);
}

// ---- The game over screen, and the figures of the menus
constexpr u32 GameOverTime = at(0x80096218, 0x80096584);
void splash_update() {
    if (byte(ModeStarts)) {
        level_shutdown(); reset_frame_counters(); w8(ModeStarts, 0); load_number(EndPicture, Wait); to::stream_command(0x81, 0x1ec, 0xff, 0x20); to::start_fade_in(32); w32(GameOverTime, 150);
    }
    if (r32(GameOverTime) == 8) to::start_fade_out(8);
    if (s32(r32(GameOverTime)) < 0) { w32(ExitStep, 0); go_to_level(TitleMenus); }
    w32(GameOverTime, r32(GameOverTime) - 1);
}
void splash_draw() {
    to::view_set_borders(PictureView, 0, 0); to::view_select(PictureView); to::icon_setup_camera(52); menu_page = true;
    call(icon_draw_model, PictureView, 256, at(120, 128), 0, find_file(EndPicture), s32(r32(ExitStep)) < 4 ? 0x2000220 : 0x2000221, 0xff404040, 0);
}
constexpr u32 MenuEntities = at(0x800966dc, 0x80096a5c), MenuEye = at(0x80096c50, 0x80096fd0), MenuMatrix = at(0x80096ba8, 0x80096f28);
void front_end_draw_models() {
    menu_page = true;
    w32(MenuEye, 0); w32(MenuEye + 8, 0); w32(MenuEye + 4, 0xffe00000);
    for (u32 e = r32(MenuEntities); e; e = r32(e + 0x48)) {
        to::entity_update(e); to::update_script_bones(e); to::update_animation(e); const u32 body = r32(e + BODY); if ((r32(e) & 0x380) != 0x80 || !body) continue;
        guest(SetRotMatrix, MenuMatrix); w16(body + 0xb2, 0); w16(body + 0xb0, 0); guest(object_draw, e, body);
    }
}

void front_end_step() {
    guest(at(0x8009ea94, 0x8009eeb8)); if (byte(ModeStarts)) return;       // the pages
    w8(r32(SectionStates), 1); to::view_select(UpdateView); to::update_trails(); }
void front_end_picture() {
    w8(ModeStarts, 0); { const FastStack fast; to::view_select(PictureView); to::animate_all_files(); to::icon_setup_camera(52); front_end_draw_models(); }
    guest(at(0x800a0d44, 0x800a139c)); }

// ---- The sticks. A still stick is never quite at rest: 48 of 128 around the middle do not count; the rest goes from 0 to 64.
s32 stick(s32 v) { const s32 m = magnitude(v), far = m < 49 ? 0 : std::min(m - 48, 64); return v > 0 ? far : -far; }
void process_pad(s32 pad, bool right) {                 // pad 2 and 3: the demo's buttons, always in the first layout
    const u32 layout = pad < 2 ? r8(PadLayout) : 0, n = u32(pad) & 1, out = Sticks + n * STICK_BYTES;
    if (byte(ModeNow) == Playing && byte(FadingNow)) { w32(Held + n * 4, 0); w16(StickX + n * 2, 0); w16(StickY + n * 2, 0); w16(RightX + n * 2, 0); w16(RightY + n * 2, 0); }
    s32 x = stick(half((right ? RightX : StickX) + n * 2)), y = stick(half((right ? RightY : StickY) + n * 2)); u32 far = x || y ? to::SquareRoot0(u32(x * x + y * y)) : 0;
    if (s32(far) > 64) { const u32 row = SineTable + (u32(math::angle_of(y, x)) & 0xfff) * 4; far = 64; x = half(row + 2) >> 6; y = half(row) >> 6; }
    if (right) { w16(out + 8, u32(x)); w16(out + 10, u32(y)); return; }
    w16(out, u32(x)); w16(out + 2, u32(y)); w32(out + 4, far); u32 does = 0;
    auto look = [&](u32 row, u32 rows) { for (; rows; --rows, row += 8) if ((r32(Held + n * 4) & r32(row)) == r32(row)) does |= r32(row + 4); };
    const bool ours = pad == 0 && controls::direct(); if (!ours) look(Layouts + layout * 80, 10); look(FixedButtons, 17); if (ours && !(byte(ModeNow) == Playing && byte(FadingNow))) does = controls::actions(does);
    const u32 before = r32(out + 16); w32(out + 16, does); w32(out + 20, (before ^ does) & does);
}
void demo_playback(bool stop) {
    u32 buttons = 0;
    if (r32(DemoMemory) && byte(DemoState) == 2) {
        if (r8(PadBytes) == 0xff) stop = false;
        if ((stop || r32(DemoFrame) == 852) && !to::get_fade_state()) { to::start_fade_out(16); w32(DemoEnds, 16); }
        if (s32(r32(DemoEnds)) > 0) w32(DemoEnds, r32(DemoEnds) - 1);
        if (const u32 f = r32(DemoFrame); !r32(DemoEnds) || s32(f) >= 900) { free_block(r32(DemoMemory)); demo_restore_options(); go_to_level(TitleMenus); }
        else if (byte(DemoState) == 2) {
            const u32 row = r32(DemoMemory) + f * 6; buttons = r16(row); w32(FramesNow, f); w32(Updates, f); w32(Steps, f); w32(FieldsNow, f * 2); w16(StickX, r16(row + 2)); w32(DemoFrame, f + 1); w16(StickY, r16(row + 4));
            if (f & 16) to::text_print_default(0xffffffff, 60, DemoText);
        }
    }
    const u32 before = r32(Held); w32(Held, buttons); w32(Pressed, (before ^ buttons) & buttons); process_pad(2, false);
}
void rumble_at_position(u32 motor, s32 time, u32 strength, u32 where) {
    if (!r8(RumbleLevel)) return;
    if (where) {
        const u32 eye = r32(CameraBody); auto away = [&](u32 i) { return difference(s32(r32(eye + i)), s32(r32(where + i))) >> 10; };
        const s32 far = std::max(s32(u32(math::approximate_length(away(0), away(4), away(8))) - 0x400), 0); if (far > 0x1000) return;
        strength = strength * u32(0x1000 - far) >> 12;
    }
    const u32 slot = RumbleTimes + motor * 4; if (s32(r32(slot)) < 0) { to::start_rumble(motor, u32(time), strength); return; }
    if (!motor) controls::ask_rumble(time, s32(strength));
    const u32 much = r8(RumbleLevel); if (strength * much / 3) w32(slot, u32(std::max(s32(r32(slot)), std::clamp(math::times(time, s32(much)) / 3, 3, 128))));
}
void init_pads() {
    to::PadInitDirect(PadBytes, SecondPadBytes); to::MemCardInit(); to::MemCardStart(); guest(PadStartCom); to::stop_all_rumble();
    w32(r32(PadInterrupt), 7); guest(VSync, 6); to::detect_analogue_pad(); to::detect_analogue_pad(); w16(PadMissing, 0); w16(PadChanged, 0);
}

// ---- One frame
void update_mode() {
    switch (r8(ModeNow)) {
    case Playing: level_update_frame(); break;
    case InFrontEnd: guest(front_end_update); break;
    case Paused: to::pause_update(); break;
    case InBackpack: to::backpack_mode_update(); break;
    case Loading: level_load_update(); break;
    case GameOver: splash_update(); break;
    case Resuming: level_resume(); break;
    }
    w32(Updates, r32(Updates) + 1); if (!byte(GamePaused)) w32(Steps, r32(Steps) + 1);
}
void draw_mode() {
    switch (r8(ModeNow)) {
    case Playing: level_draw_frame(); break;
    case InFrontEnd: guest(front_end_draw); break;
    case Paused: to::pause_draw(); break;
    case InBackpack: to::backpack_mode_draw(); break;
    case Loading: to::loading_screen_draw(); break;
    case GameOver: splash_draw(); break;
    }                                                   // nothing while a level resumes
    w32(Pictures, r32(Pictures) + 1);
}
void frame_services(bool drawn) {
    if (!byte(GamePaused)) { w32(FramesNow, r32(FramesNow) + 1); w32(FieldsNow, r32(FieldsNow) + 2); }
    const FastStack fast; if (drawn) guest(update_sound);
    guest(update_rumble); if (!byte(DemoState)) to::read_pad();
    if (drawn) { to::update_released_memory(); tidy_memory(byte(TidyWanted) != 0, 0); }
}
void run_mode(bool drawn) {                             // not drawn: a step to catch up. Something other than a level is drawn all the same.
    if (byte(ModeNext)) { w8(ModeNow, r8(ModeNext)); w8(ModeNext, 0); }
    if (byte(StartsNext)) { w8(ModeStarts, 1); w8(StartsNext, 0); }
    to::view_select(UpdateView); w8(ModeBefore, r8(ModeNow)); update_mode();
    if (!drawn && (byte(ModeNext) || byte(ModeNow) != Playing)) { w8(CatchingUp, 0); to::view_select(PictureView); to::reset_primitive_memory(); drawn = true; }
    for (u32 i = 0; i < 4; ++i) w16(0x1f800034 + i * 2, 0);
    if (r32(DrawingOn) && byte(ModeNow) == byte(ModeBefore)) { if (drawn) draw_mode(); to::update_fade(); } else nothing_new = true;
}
void finish_picture() { const FastStack fast; to::views_draw_fades(); to::views_compact_ordering_tables(); }
// Waits until the picture has been up for two fields. If the last one took longer, a level makes the next step at once, without a picture.
void frame_timing() {
    guest(VSync, u32(-1));                              // brings the count of refreshes up to date
    bool behind = byte(MayCatchUp) && !byte(TidiedLately) && !byte(ModeNext) && byte(ModeNow) == Playing && !byte(WorldStopped) && !r16(Reader);
    if (behind) { const s32 late = difference(s32(r32(Fields)), s32(r32(LastField))) / 2; w32(FieldsLate, u32(late)); behind = late != 0; }
    if (!behind) { guest(VSync, 2); step_boundary(); w8(CaughtUp, 0); w32(LastField, r32(Fields)); return; }
    guest(VSync, 0); guest(flip_screen, 1); w32(OutOfPackets, 0); w8(CatchingUp, 1); frame_services(true); run_mode(false);
    if (byte(CatchingUp)) { w8(CatchingUp, 0); to::view_select(PictureView); to::reset_primitive_memory(); frame_services(false); run_mode(true); }
    finish_picture(); do guest(VSync, 0); while (s32(r32(Fields)) < s32(r32(LastField) + 6));
    to::DrawSync(); w8(CaughtUp, 1); w32(LastField, r32(Fields));
}

// ---- Start-up. These three never return, see add_rest_system.
void item_heap_init() { to::allocate_memory(at(0x80095e3c, 0x800961a8), 0x20000, 0x40, 0); to::item_heap_reset(); }
void set_memory_limits(u32 from, u32 bytes) {           // and moves the stack for good: the caller goes on with the new one
    cpu->gpr[29] = 0x1ffff0; w32(MemoryStart, (from + CodeSize + 8) & 0xfffff8); w32(MemoryEnd, (bytes - (CodeSize + 0x10)) & ~7u); }
void main_loop() {
    to::init_memory(r32(MemoryStart), r32(MemoryEnd)); to::init_sound(); to::init_projection(); to::reset_memory_and_vram(); item_heap_init();
    for (u32 v : {FirstView, PictureView, UpdateView, LastView}) to::view_create(v);
    to::allocate_primitive_memory(); load_queue_reset(1); directory_load(); to::view_select(PictureView); reset_frame_counters();
    load_number(MenuPicture, Wait | Forever); load_number(Fonts, Wait | Forever); to::worlds_clear(); load_code_block(1); game_state_init(); go_to_level(TitleMenus); to::set_display_mask(1);
    w32(FieldsLate, 0); w32(LastField, r32(Fields));
    constexpr u32 Quit = at(0, 0x80096766); if (Quit) w8(Quit, 0);         // the Europe version can end: it is on a disc of demos as well
    do { guest(flip_screen, 1); frame_services(true); run_mode(true); finish_picture(); to::DrawSync(); frame_timing(); } while (!Quit || !byte(Quit));
    to::set_display_mask(0);
}
u32 main_program() {
#ifdef ATLANTIS_EU
    guest(ResetCallback); guest(ResetGraph, 0); w8(at(0x80096b48, 0x80096ec8), 1); guest(SetVideoMode, 1);
#else
    guest(ResetGraph, 0); w8(at(0x80096b48, 0x80096ec8), 0); guest(SetVideoMode, 0);
#endif
    to::SetDispMask(0); guest(ResetCallback); guest(SetGraphDebug, 0); to::clear_screen_area(0x400); init_pads();
    w8(at(0x8009630c, 0x8009668c), guest(CdInit)); if (byte(at(0x8009630c, 0x8009668c))) guest(CdReadyCallback, 0);
    main_loop();
#ifdef ATLANTIS_EU
    guest(0x8008440c); guest(0x800703b8); guest(ResetCallback);
#endif
    return 0;
}
u32 program_entry() {                                   // clears the variables, puts the stack at the end of memory
    const u32 top = r32(0x800100b8), place = CodePlace & 0x1fffffff; constexpr u32 Variables = at(0x800964e8, 0x80096868); for (u32 a = Variables; a < CodePlace; a += 4) w32(a, 0);
    w32(Variables, cpu->gpr[31]);
    cpu->gpr[29] = cpu->gpr[30] = top | 0x80000000; cpu->gpr[28] = at(0x8009489c, 0x80094c0c); set_memory_limits((place | 0x80000000) + 4, top - r32(at(0x80090b9c, 0x80090f0c)) - place); return main_program();
}

void for_blocks_with_tag(u32 tag, u32 what) {
    auto tag_of = [](u32 b) { return r32(b) >> 24 & 63; }; auto after = [](u32 b) { return b + (r32(b) & 0xffffff) * 4; }; const u32 end = r32(LastBlock);
    for (u32 b = r32(FirstBlock); b < end;) {
        u32 next = after(b); while (next < end && tag_of(next) != tag) next = after(next);
        if (tag_of(b) == tag && r32(r32(b + 4))) guest(what, r32(b + 4));
        b = next;
    }
}

template <auto F> u32 h() {                             // the original's arguments are whole registers
    [&]<class R, class... A, size_t... I>(R (*)(A...), std::index_sequence<I...>) {
        if constexpr (std::is_void_v<R>) { F(A(arg(int(I)))...); cpu->gpr[2] = 0; } else cpu->gpr[2] = u32(F(A(arg(int(I)))...));
    }([]<class R, class... A>(R (*f)(A...)) { return f; }(F), []<class R, class... A>(R (*)(A...)) { return std::index_sequence_for<A...>{}; }(F));
    return cpu->gpr[2];
}
u32 nothing() { return cpu->gpr[2]; }
}

// For main.cpp: may the screen go to sleep? In a level that is no demo somebody plays
bool in_play() { return byte(ModeNow) == Playing && !byte(DemoState); }
bool button_held() { return r32(Held) || std::abs(half(StickX)) > 0x30 || std::abs(half(StickY)) > 0x30; }

void add_rest_system() {
    auto on = [](const char* name, u32 usa, u32 eu, Fn fn) { add("system", name, at(usa, eu), fn); };
    // The outermost loops never return, and no state can be saved or loaded while a native function is running: with them on, saving would never work. Only for trying out.
    { on("program_entry", 0x80010008, 0x80010008, program_entry); on("main", 0x80064020, 0x800642d0, main_program); on("main_loop", 0x80068d50, 0x80069028, h<main_loop>); on("set_memory_limits", 0x80069a00, 0x80069cfc, h<set_memory_limits>); }
    on("frame_services", 0x80068edc, 0x800691d8, h<frame_services>);
    on("run_mode", 0x80068fcc, 0x800692c8, h<run_mode>);
    on("frame_timing", 0x80069104, 0x80069400, h<frame_timing>);
    on("mode_update_dispatch", 0x80039af4, 0x80039d34, h<update_mode>);
    on("mode_draw_dispatch", 0x80039a34, 0x80039c74, h<draw_mode>);
    on("item_heap_init", 0x8003f30c, 0x8003f4cc, h<item_heap_init>);
    on("init_pads", 0x80068178, 0x80068450, h<init_pads>);
    on("shutdown_level", 0x80069520, 0x8006981c, h<shutdown_level>);
    on("tidy_memory", 0x80069890, 0x80069b8c, h<tidy_memory>);
    on("reset_frame_counters", 0x800699c8, 0x80069cc4, h<reset_frame_counters>);
    on("for_blocks_with_tag", 0x80069dc8, 0x8006a0c4, h<for_blocks_with_tag>);
    on("level_load_update", 0x80040dc0, 0x80040f80, h<level_load_update>);
    on("level_resume", 0x800411a0, 0x80041360, h<level_resume>);
    on("level_update_frame", 0x80041ba0, 0x80041d60, h<level_update_frame>);
    on("level_draw_frame", 0x80041a44, 0x80041c04, h<level_draw_frame>);
    on("update_world", 0x8003e45c, 0x8003e6a4, h<update_world>);
    on("pause_if_pad_missing", 0x80068760, 0x80068a38, h<pause_if_pad_missing>);
    on("level_view_start", 0x80040a10, 0x80040bd0, h<level_view_start>);
    on("level_shutdown", 0x80040ae4, 0x80040ca4, h<level_shutdown>);
    on("level_start_normal", 0x80040b38, 0x80040cf8, h<level_start_normal>);
    on("level_start_special", 0x80040bb0, 0x80040d70, h<level_start_special>);
    on("level_objects_init", 0x8003f6bc, 0x8003f87c, h<level_objects_init>);
    on("level_objects_start", 0x8003f760, 0x8003f920, h<level_objects_start>);
    on("level_special_start", 0x8003f918, 0x8003fad8, h<level_special_start>);
    on("level_unload_files", 0x80041120, 0x800412e0, h<level_unload_files>);
    on("loading_screen_load", 0x80040c24, 0x80040de4, h<loading_screen_load>);
    on("loading_screen_free", 0x80040cfc, 0x80040ebc, [] { file_unload(find_file(LoadingPicture)); return 0u; });
    on("pick_next_demo", 0x80040860, 0x80040a20, h<pick_next_demo>);
    on("demo_save_options", 0x800681e8, 0x800684c0, h<demo_save_options>);
    on("demo_restore_options", 0x80068230, 0x80068508, h<demo_restore_options>);
    on("demo_load_recording", 0x8006825c, 0x80068534, h<demo_load_recording>);
    on("demo_playback", 0x800682f8, 0x800685d0, h<demo_playback>);
    on("pad_process_stick_buttons", 0x800267a4, 0x800268d4, h<process_pad>);
    on("rumble_at_position", 0x800688f4, 0x80068bcc, h<rumble_at_position>);
    on("level_exit_trigger", 0x80039820, 0x80039a60, h<level_exit_trigger>);
    on("level_exit_choose_next", 0x80039908, 0x80039b48, h<level_exit_choose_next>);
    on("level_exit_update", 0x800399a4, 0x80039be4, h<level_exit_update>);
    on("run_after_fade", 0x8003e364, 0x8003e5ac, h<run_after_fade>);
    on("after_fade_update", 0x8003e3a8, 0x8003e5f0, h<after_fade_update>);
    on("set_screen_message", 0x8003e348, 0x8003e590, h<set_screen_message>);
    on("cancel_after_fade", 0x8003e358, 0x8003e5a0, [] { w32(AfterFade, 0); return 0u; });
    on("restart_at_checkpoint", 0x8002ed34, 0x8002ef48, h<restart_at_checkpoint>);
    on("do_checkpoint_restart", 0x8002ed6c, 0x8002ef80, h<do_checkpoint_restart>);
    on("restore_checkpoint_packs", 0x800261a8, 0x800262d8, [] { restore_checkpoint_packs(s16(arg(0)), s32(arg(1))); return 0u; });
    on("trigger_get_pack_id", 0x80025f94, 0x800260c4, h<trigger_get_pack_id>);
    on("trigger_load_packs_near", 0x80026380, 0x800264b0, [] { trigger_packs(arg(0), arg(1), true); return 0u; });
    on("trigger_unload_packs_near", 0x80026464, 0x80026594, [] { trigger_packs(arg(0), arg(1), false); return 0u; });
    on("level_state_pack_unpack", 0x8002bab4, 0x8002bca8, h<level_state>);
    on("level_state_save", 0x8002bf0c, 0x8002c100, h<level_state_save>);
    on("level_state_load", 0x8002bf5c, 0x8002c150, h<level_state_load>);
    on("leave_level_with_state_saved", 0x80014614, 0x80014614, h<leave_level_with_state_saved>);
    on("request_mode_15", 0x800145e8, 0x800145e8, h<request_mode_15>);
    on("request_mode_change", 0x80026b3c, 0x80026c6c, h<request_mode_change>);
    on("store_backpack", 0x800199dc, 0x80019a5c, h<store_backpack>);
    on("restore_backpack", 0x80019a58, 0x80019ad8, h<restore_backpack>);
    on("checkpoint_store_progress", 0x8003973c, 0x8003997c, h<checkpoint_store_progress>);
    on("checkpoint_restore_progress", 0x800397a0, 0x800399e0, h<checkpoint_restore_progress>);
    on("new_game_progress_reset", 0x80039608, 0x80039848, h<new_game_progress_reset>);
    on("game_state_init", 0x80039bd8, 0x80039e18, h<game_state_init>);
    on("load_chosen_level", 0x80039714, 0x80039954, h<start_chosen_level>);
    on("splash_update", 0x80063e38, 0x800640e8, h<splash_update>);
    on("splash_draw", 0x80063d94, 0x80064044, h<splash_draw>);
    on("front_end_update_all", 0x80063c78, 0x80063f28, h<front_end_step>); on("front_end_draw_all", 0x80063bf8, 0x80063ea8, h<front_end_picture>);      // menu.cpp adds our pages around them
    on("front_end_draw_models", 0x80063ccc, 0x80063f7c, h<front_end_draw_models>);
    on("find_file", 0x80043660, 0x80043820, h<find_file>);
    on("find_sound_file", 0x80043748, 0x80043908, by_table<to::find_sound_file>);
    on("find_bank", 0x8004376c, 0x8004392c, h<find_bank>);
    on("bank_is_loaded", 0x80044bd0, 0x80044d90, h<bank_is_loaded>);
    on("file_load", 0x80042a74, 0x80042c34, h<file_load>);
    on("file_load_by_id", 0x80042a44, 0x80042c04, h<load_number>);
    on("file_unload", 0x80042d90, 0x80042f50, h<file_unload>);
    on("file_unload_by_id", 0x80042d68, 0x80042f28, by_table<to::file_unload_by_id>);
    on("file_unload_from_field", 0x80042d48, 0x80042f08, [] { file_unload(arg(0) - 4); return 0u; });
    on("file_unload_banks", 0x80042cd4, 0x80042e94, h<file_unload_banks>);
    on("file_restore_bank_table", 0x80042510, 0x800426d0, h<restore_bank_table>);
    on("file_start_read", 0x8004254c, 0x8004270c, h<file_start_read>);
    on("file_finish_read", 0x8004277c, 0x8004293c, h<file_finish_read>);
    on("file_fix_pointers", 0x80044110, 0x800442d0, h<file_fix_pointers>);
    on("fix_all_files", 0x80044274, 0x80044434, h<fix_all_files>);
    on("for_each_loaded_file", 0x800442a0, 0x80044460, by_table<to::for_each_loaded_file>);
    on("preload_script_models", 0x80042bd4, 0x80042d94, h<preload_script_models>);
    on("loaded_files_add", 0x800435dc, 0x8004379c, h<loaded_files_add>);
    on("loaded_files_remove", 0x80043638, 0x800437f8, h<loaded_files_remove>);
    on("directory_load", 0x800437b4, 0x80043974, h<directory_load>);
    on("directory_load_if_needed", 0x80043974, 0x80043b34, h<directory_load_if_needed>);
    on("lookup_level_files", 0x80049744, 0x80049904, h<lookup_level_files>);
    on("bank_request", 0x80042064, 0x80042224, h<bank_request>);
    on("bank_request_by_id", 0x80042024, 0x800421e4, by_table<to::bank_request_by_id>);
    on("bank_unload", 0x80042390, 0x80042550, h<bank_unload>);
    on("bank_start_read", 0x80041d9c, 0x80041f5c, h<bank_start_read>);
    on("bank_finish_read", 0x80041eb8, 0x80042078, h<bank_finish_read>);
    on("cb_bank_start", 0x80041f5c, 0x8004211c, [] { return cpu->gpr[2] = bank_start_read(false, arg(0) >> 8, arg(0) & 255); });
    on("cb_bank_finish", 0x80041f88, 0x80042148, [] { bank_finish_read(arg(0) >> 8, arg(0) & 255); return 0u; });
    on("cb_bank_retry", 0x80041fb0, 0x80042170, [] { const u32 file = arg(0) >> 8, bank = arg(0) & 255; bank_unload(file, bank); bank_request(file, bank, Wait); return 0u; });
    on("cb_bank_cancel", 0x80041ffc, 0x800421bc, [] { bank_unload(arg(0) >> 8, arg(0) & 255); return 0u; });
    on("cb_file_start", 0x80042998, 0x80042b58, [] { return cpu->gpr[2] = file_start_read(false, arg(0) >> 8, arg(0) & 255); });
    on("cb_file_finish", 0x80042a1c, 0x80042bdc, [] { file_finish_read(arg(0) >> 8, arg(0) & 255); return 0u; });
    on("cb_file_retry", 0x800429c4, 0x80042b84, [] { const u32 file = arg(0) >> 8; file_unload(file); file_load(file, r8(LoadedHow) | Wait); return 0u; });
    on("cb_file_cancel", 0x800429fc, 0x80042bbc, [] { file_unload(arg(0) >> 8); return 0u; });
    on("stream_sections", 0x80049e50, 0x8004a010, h<stream_sections>);
    on("level_get_entity_list", 0x8004a31c, 0x8004a4dc, h<level_entities>);
    on("level_store_entity_list", 0x8004a354, 0x8004a514, h<level_store_entities>);
    on("load_queue_finish", 0x800678d4, 0x80067bac, h<load_queue_finish>);
    on("load_queue_reset", 0x80067a90, 0x80067d68, h<load_queue_reset>);
    on("load_queue_cancel_all", 0x80067c64, 0x80067f3c, h<load_queue_cancel_all>);
    on("load_queue_cancel_current", 0x80067ca0, 0x80067f78, h<load_queue_cancel_current>);
    on("code_block_read", 0x80067f80, 0x80068258, h<code_block_read>);
    on("code_block_install", 0x80068018, 0x800682f0, h<code_block_install>);
    on("code_block_start_callback", 0x80068090, 0x80068368, h<code_block_read>);
    on("code_block_done_callback", 0x800680b0, 0x80068388, h<code_block_install>);
    on("code_block_error_callback", 0x800680d0, 0x800683a8, [] { const u32 number = arg(0); free_block(r32(CodeMemory)); load_code_block(number); return 0u; });
    on("load_code_block", 0x80068110, 0x800683e8, h<load_code_block>);
    on("edl_decode", 0x80063924, 0x80063bd4, h<edl_decode>);
    on("edl_read_header", 0x80063970, 0x80063c20, h<edl_read_header>);
    on("edl_swap_word", 0x80063a30, 0x80063ce0, h<edl_word>);
    on("edl_first_size", 0x80063aac, 0x80063d5c, by_table<to::edl_first_size>);
    on("edl_second_size", 0x80063a70, 0x80063d20, by_table<to::edl_second_size>);
    on("edl_unpack_to", 0x80063ae8, 0x80063d98, h<edl_unpack_to>);
    // Left over from the makers' own tools: they were empty in the finished game
    on("empty_stub", 0x80010000, 0x80010000, nothing);
    on("debug_message_stub", 0x80013b4c, 0x80013b4c, nothing);
    on("debug_message_stub_backpack", 0x8001d084, 0x8001d144, nothing);
    on("debug_message_stub_search", 0x8001dde8, 0x8001dea8, nothing);
    on("debug_message_stub_objects", 0x8002025c, 0x80020344, nothing);
    on("debug_message_stub_monsters", 0x80024a14, 0x80024b44, nothing);
    on("debug_print_stub_a", 0x80025e84, 0x80025fb4, nothing);
    on("debug_print_stub_b", 0x800284c0, 0x800285e4, nothing);
    on("debug_print_stub_c", 0x800291f8, 0x8002931c, nothing);
    on("debug_print_stub_f", 0x8002fee0, 0x800300f4, nothing);
    on("debug_printf_stub", 0x8003e208, 0x8003e450, nothing);
    on("debug_printf_stub2", 0x8003f6a4, 0x8003f864, nothing);
    on("debug_printf_stub3", 0x80044c5c, 0x80044e1c, nothing);
    on("empty_stub_d", 0x8002aee8, 0x8002b0dc, nothing);
    on("empty_stub_e", 0x8002cf30, 0x8002d124, nothing);
    on("empty_stub_g", 0x80030e68, 0x80031084, nothing);
    on("mode_draw_none", 0x80041198, 0x80041358, nothing);
    on("startup_empty_hook", 0x800640ac, 0x80064384, nothing);
    on("return_argument", 0x800640e4, 0x800643bc, [] { return cpu->gpr[2] = arg(0); });
    on("empty_hook_frame_start", 0x800692f8, 0x800695f4, nothing);
    on("empty_hook_update_end", 0x80069300, 0x800695fc, nothing);
    on("empty_hook_frame_end", 0x80069308, 0x80069604, nothing);
    on("empty_error_print", 0x800699e8, 0x80069ce4, nothing);
}
}

// For the other files: calls.h.
namespace atl::to {
void for_blocks_with_tag(u32 a0, u32 a1) { atl::for_blocks_with_tag(a0, a1); }
void restart_at_checkpoint(u32 a0) { atl::restart_at_checkpoint(a0); }
void rumble_at_position(u32 a0, u32 a1, u32 a2, u32 a3) { atl::rumble_at_position(a0, a1, a2, a3); }
u32 file_load(u32 a0, u32 a1) { return u32(atl::file_load(a0, a1)); }
u32 find_file(u32 a0) { return u32(atl::find_file(a0)); }
void file_unload(u32 a0) { atl::file_unload(a0); }
u32 file_unload_by_id(u32 a0) { atl::file_unload(atl::find_file(a0)); return 0u; }
void file_load_by_id(u32 a0, u32 a1) { load_number(a0, a1); }
void checkpoint_store_progress() { atl::checkpoint_store_progress(); }
u32 bank_is_loaded(u32 a0, u32 a1) { return u32(atl::bank_is_loaded(a0, a1)); }
u32 bank_request(u32 a0, u32 a1, u32 a2) { return u32(atl::bank_request(a0, a1, a2)); }
void bank_unload(u32 a0, u32 a1) { atl::bank_unload(a0, a1); }
u32 bank_request_by_id(u32 a0, u32 a1, u32 a2) { const u32 bank = a1, how = a2; return atl::bank_request(atl::find_file(a0), bank, how); }
void new_game_progress_reset() { atl::new_game_progress_reset(); }
void load_chosen_level() { start_chosen_level(); }
void checkpoint_restore_progress() { atl::checkpoint_restore_progress(); }
void tidy_memory(u32 a0, u32 a1) { atl::tidy_memory(a0, a1); }
void run_after_fade(u32 a0) { atl::run_after_fade(a0); }
void update_world() { atl::update_world(); }
void demo_playback(u32 a0) { atl::demo_playback(a0); }
void pad_process_stick_buttons(u32 a0, u32 a1) { process_pad(a0, a1); }
u32 find_sound_file(u32 a0) { return atl::find_file(a0 | 0x1100000); }
void load_queue_cancel_current() { atl::load_queue_cancel_current(); }
void load_queue_cancel_all() { atl::load_queue_cancel_all(); }
u32 edl_first_size(u32 a0) { return edl_size(a0, 8); }
u32 edl_second_size(u32 a0) { return edl_size(a0, 12); }
u32 edl_unpack_to(u32 a0, u32 a1) { return u32(atl::edl_unpack_to(a0, a1)); }
u32 for_each_loaded_file(u32 a0) { const u32 what = a0; each_loaded([&](u32 file) { guest(what, file); }); return 0u; }
void stream_sections() { atl::stream_sections(); }
}
