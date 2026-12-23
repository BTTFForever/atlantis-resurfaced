// The game's own sound logic, translated exactly: which effect plays where and how loud, the sounds around the listener, sound banks, which song when,
// music under speech and in pause, and the console's way of playing speech from the disc. How it all works: docs/SOUND.md.
// It decides; it makes no sound. What is heard comes from Sony's library, whose calls audio.cpp answers with our own player.
#pragma once
#include "maths.h"

namespace atl {
void add_rest_sound();                                  // family "sound_logic"

namespace sounds {
// A sound, 40 bytes; there are 16. audio.cpp and saved states read them too.
constexpr u32 PLAYING = 0, SORT = 3, VOLUME = 4, FADE = 5, PAUSED = 7, VOICE = 8, BONE = 9, NEAR_ = 0x0a, FAR_ = 0x0c, SECTION = 0x0e, PLACED = 0x10, PITCH = 0x12, ID = 0x14, PLACE = 0x18, ENTITY = 0x24, SLOT_BYTES = 40;
constexpr s32 SLOT_COUNT = 16;
enum Sort : u8 { Free = 0, OnEntity = 1, AtPlace = 2, FadingOut = 3, Everywhere = 4 };
constexpr u32 ID_LIMIT = 2501;                          // sound numbers are below this

// All return the slot, or -1 if there is no free one, effects are off, or the entity is out of the loaded map. Full volume within near, nothing beyond far (fine units: 1024 a unit of distance).
s32 play_at(u32 id, const math::Vector* place, u32 volume, s32 near, s32 far);      // no place: the same everywhere
s32 play_on(u32 id, u32 entity, u32 volume, s32 near, s32 far);
bool is_playing_on(u32 entity, u32 id);
void stop_on(u32 entity, u32 fade, u32 id);             // id -1: all of them
void set_volume_on(u32 entity, u32 volume, u32 id);
void stop_slot(s32 slot);
struct Clip { s32 number, length; };                    // length 0: nothing recorded
Clip clip_of(u32 message);                              // as the character being played says it
void fade_music(s32 volume, s32 steps, bool then_stop);
u32 request_music(u32 bank, s32 song, s32 volume, s32 steps, bool only_if_on);
}
}
