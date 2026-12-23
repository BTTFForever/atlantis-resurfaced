#include "journal.h"
#include "calls.h"
#include "menu.h"
#include <cstdlib>

namespace atl {
bool cheat_on[Cheats], lost_creatures = false;
const LostCreature lost_creature[3] = {{0x100002d, "Leviathan", 115, 1150}, {0x100006e, "Moray Eel", 80, 500}, {0x100007c, "Crawler", 115, 500}};
namespace {
constexpr u32 NoHits = at(0x800956b3, 0x80095a23), Lives = at(0x80096760, 0x80096ae0), Health = Lives + 2, LivesSeen = at(0x80096776, 0x80096af6), HealthSeen = LivesSeen + 2, Level = at(0x800956ad, 0x80095a1d),
              Unlocked = at(0x800966d0, 0x80096a50), LevelBlock = at(0x800963e4, 0x80096769), Player = at(0x80095e84, 0x800961f0), Checkpoint = at(0x80095e8c, 0x800961f8), Radios = at(0x80096728, 0x80096aa8),
              Models = at(0x800aaa48, 0x800ab410), AllCrystals = at(0x800aacd8, 0x800ab6a0), PauseFont = at(0x80096048, 0x800963b4), FrontView = at(0x8008a2a4, 0x8008a614);
enum : u32 { LevelSelector = 1, Films = 2, ArtAndModels = 4 };
bool held[Cheats]; int level = -1; u32 most[2]; bool skip = false; u32 list_before[16];

void hold_number(u32 at_, u32 seen, u32& highest) { const u32 now = r16(at_); if (now >= highest) highest = now; else { w16(at_, highest); w16(seen, highest); } }
void hold_bits(Cheat c, u32 bits) {
    if (cheat_on[c]) { if ((r32(Unlocked) & bits) != bits) w32(Unlocked, r32(Unlocked) | bits); }
    else if (held[c]) w32(Unlocked, r32(Unlocked) & ~bits);
    if (c == AllExtras && r8(LevelBlock) == 1 && (cheat_on[c] || held[c])) w8(AllCrystals, cheat_on[c]);
    held[c] = cheat_on[c];
}
}

void journal_pad() {
    if (cheat_on[NoDamage] || held[NoDamage]) { w8(NoHits, cheat_on[NoDamage]); held[NoDamage] = cheat_on[NoDamage]; }
    hold_bits(AllLevels, LevelSelector); hold_bits(AllExtras, Films | ArtAndModels);
    static int seen = -1; static s32 near_ = 1; if (seen != settings_version) { seen = settings_version; const std::string v = setting("camera_distance", "ATLANTIS_CAMERA"); near_ = v.empty() ? 1 : std::max(-1, std::min(4, std::atoi(v.c_str()))); }
    if (block_loaded(FrontEnd) || !r32(Player)) return;
    static bool changed = false; if (near_ != 1 || changed) { camera_nearness(near_); changed = near_ != 1; }
}

void journal_step() {
    if (block_loaded(FrontEnd) || !r32(Player)) { level = -1; return; }
    if (level != r8(Level)) { level = r8(Level); most[0] = most[1] = 0; }
    if (cheat_on[EndlessLives]) hold_number(Lives, LivesSeen, most[0]); else most[0] = 0;
    if (cheat_on[NoDamage]) hold_number(Health, HealthSeen, most[1]); else most[1] = 0;       // falls, the vehicles: they do not ask the developers' switch
    if (skip) { skip = false; if (has_next_checkpoint()) { w8(Checkpoint, r8(Checkpoint) + 1u); to::restart_at_checkpoint(1); } }
}
bool has_next_checkpoint() { const u32 next = r8(Checkpoint) + 1u; return next < 16 && r16(Radios + next * 2) != 0; }
void go_to_next_checkpoint() { skip = true; }

void draw_speed() {
    static int seen = -1; static bool on = false; if (seen != settings_version) { seen = settings_version; on = setting("show_speed", "ATLANTIS_SHOW_SPEED") == "on"; }
    const u32 letters = r32(PauseFont); if (!on || !letters) return;
    const Font f{letters, 0x5000068, 8, 8, 20, nullptr}; const std::string s = std::to_string(int(shown_rate() + 0.5f)) + " FPS";
    const int before = pin; pin = rec::HudLayer | rec::PinRight | rec::PinBottom; text_write(FrontView, f, 496 - text_width(f, s), at(228, 244), 0x00dede, s); pin = before;
}

void open_lost_creatures() {
    lost_creatures = true;
    for (u32 i = 0; i < 16; ++i) list_before[i] = r32(Models + i * 4);
    for (u32 i = 0; i < 4; ++i) { const u32 a = Models + i * 16; w32(a, i < 3 ? lost_creature[i].file : 0); if (i < 3) { w32(a + 8, u32(lost_creature[i].y)); w32(a + 12, u32(lost_creature[i].away)); } }
}
void lost_creatures_closed() { lost_creatures = false; for (u32 i = 0; i < 16; ++i) w32(Models + i * 4, list_before[i]); }
}
