// The game's sound logic. Library and system calls stay in the original's order: our player (audio.cpp, speech.cpp) and its saved states depend on it.
#include "rest_sound.h"
#include "calls.h"
#include "collision.h"

namespace atl {
namespace sounds {
namespace {
using math::Vector; using math::load_vector; using math::store_vector; using math::difference;

constexpr u32 Slots = at(0x80096f78, 0x800972f8), Ambience = at(0x8009a3e8, 0x8009a768), Lookup = at(0x80096958, 0x800965c8), LockedVoices = at(0x8009695c, 0x80096cd8);
constexpr u32 Listener = at(0x80096960, 0x80096ce0), ListenerSection = at(0x80096928, 0x80096ca8), EyeHeading = at(0x8009607c, 0x800963e8), PlayerBody = at(0x80095c24, 0x80095f94), Player = at(0x80095e84, 0x800961f0);
constexpr u32 SectionStates = at(0x800967a8, 0x80096b28), Map = at(0x800967a4, 0x80096b24), CommonFile = at(0x800967a0, 0x80096b20), Steps = at(0x80095c08, 0x80095f78), Directory = at(0x80095f00, 0x8009626c);
constexpr u32 Options = at(0x80098eb8, 0x80099238), StereoWanted = Options + 4, EffectsVolume = Options + 8, MusicVolume = Options + 9, StereoNow = at(0x80096240, 0x800965bc);
constexpr u32 KeepsSong = at(0x80095c1c, 0x80095f8c), StartKind = at(0x80098fd4, 0x80099354), LevelSong = at(0x80096244, 0x800965c0);
// The song: number, open handle, two reasons for half volume, level, volume sent, its bank; the one wanted next
constexpr u32 SongNow = at(0x8009624c, 0x800965cc), SongOpen = SongNow + 1, SongPaused = SongNow + 3, SongMuted = SongNow + 4, SongLevel = SongNow + 6, SongSent = SongNow + 0xc, SongRow = SongNow + 0x10,
              SongNext = SongNow + 0x14, SongChanges = SongNow + 0x16, SongTarget = SongNow + 0x1a, SongNextVolume = SongNow + 0x1c, SongStep = SongNow + 0x1e, SongNextRow = SongNow + 0x24;
// The stream from the disc (speech.cpp uses the same words)
constexpr u32 First = at(0x80096930, 0x80096cb0), End = First + 4, HeldAt = First + 8, Unused0c = First + 0xc, TrackRow = First + 0x10, TrackChannel = First + 0x12, Track = First + 0x14, StreamSent = First + 0x16, StreamState = First + 0x18,
              TrackWanted = First + 0x1a, StreamLevel = First + 0x1c, StreamStep = First + 0x20, MayPause = First + 0x22, Filter = First + 0x24, Tracks = at(0x8008c65c, 0x8008c9cc), DiscReady = at(0x8009630c, 0x8009668c);
constexpr u32 SequencerTable = at(0x8009a338, 0x8009a6b8), OldTick = at(0x80096274, 0x800965f4);

// Other parts of the game
constexpr u32 light_code1 = at(0x8001d9f8, 0x8001dab8), light_code2 = at(0x80048c54, 0x80048e14), text_find_entry = at(0x800294ac, 0x800295d0), find_sound_file = at(0x80043748, 0x80043908),
              copy_memory = at(0x800615f8, 0x800618a8), stream_command = at(0x80066044, 0x8006631c), open_sound_bank = at(0x80064520, 0x800647f8), update_music_ = at(0x8006643c, 0x80066714),
              tidy_memory = at(0x80069890, 0x80069b8c), join_free = at(0x80069ea4, 0x8006a1a0), read_now = at(0x800676cc, 0x800679a4), read_start = at(0x800677a4, 0x80067a7c), queue_wait = at(0x80067edc, 0x800681b4);
// Our own code as the library knows it
constexpr u32 tick_code = at(0x80064108, 0x800643e0), sector_code = at(0x80065d30, 0x80066008);
// Sony's library. With our own player the ones marked * are answered by audio.cpp.
constexpr u32 VSync = at(0x8006fd98, 0x80070094), SpuReserveReverbWorkArea = at(0x80071bd8, 0x80071f04), SpuGetAllKeysStatus /* * */ = at(0x80071cb8, 0x80071fe4), SpuSetVoiceLoopStartAddr /* * */ = at(0x80071d44, 0x80072070),
              SpuGetVoiceLoopStartAddr /* * */ = at(0x80071dc4, 0x800720f0), SsSeqCalledTbyT = at(0x80071df4, 0x80072120), SsSeqClose /* * */ = at(0x80072dc0, 0x800730ec), SsInit = at(0x80072e84, 0x800731b0), SsSeqOpen /* * */ = at(0x80073094, 0x800733c0),
              SsSeqPlay /* * */ = at(0x80075444, 0x80075770), SsSetSerialAttr = at(0x800755a4, 0x800758d0), SsSetMVol = at(0x800759e4, 0x80075d10), SsStart = at(0x80075c64, 0x80075f90), SsSepStop /* * */ = at(0x80075f98, 0x800762c4),
              SsSetSerialVol = at(0x80075fd0, 0x800762fc), SsSetTableSize = at(0x800760e0, 0x8007640c), SsSetTickMode = at(0x80076300, 0x8007662c), SsSetTickCallback = at(0x80076450, 0x8007677c), SsSeqSetVol /* * */ = at(0x80076480, 0x800767ac),
              lock_voices /* * */ = at(0x80076708, 0x80076a34), SsUtChangePitch /* * */ = at(0x80076718, 0x80076a44), SsUtGetProgAtr /* * */ = at(0x80076848, 0x80076b74), SsUtGetVagAtr /* * */ = at(0x80076958, 0x80076c84),
              SsUtKeyOn /* * */ = at(0x80076b98, 0x80076ec4), SsUtKeyOffV /* * */ = at(0x80076f04, 0x80077230), SsUtSetReverbDepth = at(0x80077968, 0x80077c94), SsUtSetReverbType = at(0x800779f8, 0x80077d24), SsUtReverbOn = at(0x80077be8, 0x80077f14),
              SsUtSetDetVVol /* * */ = at(0x80077dd8, 0x80078104), SsUtSetVVol /* * */ = at(0x80077e48, 0x80078174), SsSetMono = at(0x8007bd34, 0x8007c060), SsSetStereo = at(0x8007bd44, 0x8007c070), SsVabClose /* * */ = at(0x8007bd54, 0x8007c080),
              SsQueueReverb /* * */ = at(0x8007c624, 0x8007c950), CdPosToInt = at(0x8007d6b8, 0x8007d9e4), CdIntToPos = at(0x8007fad0, 0x8007fdfc), CdReadyCallback = at(0x8007fc50, 0x8007ff7c), CdControlF = at(0x8007fdac, 0x800800d8),
              CdControlB = at(0x8007fee0, 0x8008020c), CdGetSector2 = at(0x80080030, 0x8008035c);

// Ambience, 10 bytes; there are 8: the map section it is heard from, its sound number, depth, the zones' bits it stands for, the step it was last wanted, its slot, its state
constexpr u32 FROM = 0, SOUND = 2, DEPTH = 4, ZONES = 5, WANTED_AT = 6, SLOT = 7, STATE = 8, AMBIENCE_BYTES = 10; constexpr s32 AMBIENCE_COUNT = 8;
enum AmbienceState : s32 { Here = 1, ThroughDoor = 2, Leaving = 3 };
constexpr u32 SECTION_STATE_BYTES = 10, SEEN_BITS = 0xf000, SEEN = 0x1000, LOADED_BITS = 0xf00;      // the bits other code sets for sections in use
constexpr u32 ZONE_SOUNDS = 0x0f, ZONE_VOLUMES = 0x10, DOORWAYS = 8, DOORWAY_BYTES = 0x40, DOORWAY_TO = 2, DOORWAY_CORNERS = 8, PLACED_SOUNDS = 0x28;
// A sound the level places, 24 bytes behind their count: position first
constexpr u32 PLACED_ID = 0x0c, PLACED_SLOT = 0x0e, PLACED_NEAR = 0x10, PLACED_FAR = 0x12, PLACED_VOLUME = 0x14, PLACED_KIND = 0x15, PLACED_STEPS = 0x16, PLACED_BYTES = 24; constexpr u32 PLACED_SONG = 2;
constexpr u32 BODY = 0x0c, PLACEMENT = 0x18, SOUNDS_OF_ENTITY = 0xaa, IN_SECTION = 0x6c, HERO = 0xa7;
// The directory of sound banks: rows of sector, memory, id, state and size, the library's number
constexpr u32 ROW_MEMORY = 4, ROW_ID = 8, ROW_STATE = 0x0c, ROW_NUMBER = 0x10, ROW_BYTES = 20, ANY_BANK = 0x1100000;
enum BankState : u32 { NotLoaded = 0, Queued = 1, Loaded = 2, Reading = 3 };
constexpr s32 STEP = 16;                                // volumes change by this much a game step

s32 half(u32 a) { return s16(r16(a)); }
s32 byte(u32 a) { return s8(r8(a)); }
s32 whole(s32 v) { return v >> 10; }
s32 clamp_volume(s32 v) { return v < 0 ? 0 : v < 128 ? v : 127; }
s32 divide(s32 a, s32 b) { return b ? s32(s64(a) / b) : a < 0 ? 1 : -1; }                   // by zero as the console does it
struct Block { u32 a, n; explicit Block(u32 bytes) : n(bytes) { a = cpu->gpr[29] -= n; } ~Block() { cpu->gpr[29] += n; } Block(const Block&) = delete; operator u32() const { return a; } };     // on the game's stack
template <class... T> u32 call(u32 fn, u32 a, u32 b, u32 c, u32 d, T... more) {            // more than four arguments
    const u32 rest[] = {u32(more)...}; Block room(0x40); u32 to = cpu->gpr[29] - 0x20 + 0x10; for (u32 v : rest) { w32(to, v); to += 4; } return guest(fn, a, b, c, d);
}
u32 stacked(int i) { return r32(cpu->gpr[29] + u32(i) * 4); }                                // an argument after the fourth

u32 slot_at(s32 n) { return Slots + u32(n) * SLOT_BYTES; }
u32 ambience_at(s32 n) { return Ambience + u32(n) * AMBIENCE_BYTES; }
u32 lookup_of(u32 id) { return r32(Lookup) + id * 2; }                                      // the bank's number (0xff: not loaded), then program and tone, 4 bits each
u32 state_of_section(s32 section) { return r32(SectionStates) + u32(section) * SECTION_STATE_BYTES; }
bool seen(s32 section) { return r16(state_of_section(section)) & SEEN_BITS; }
void one_less(u32 entity) { w8(entity + SOUNDS_OF_ENTITY, r8(entity + SOUNDS_OF_ENTITY) - 1u); }
void forget_banks() { for (u32 i = 0; i < ID_LIMIT; ++i) w8(lookup_of(i), 0xff); }
void set_state(u32 row, u32 state) { w32(row + ROW_STATE, (r32(row + ROW_STATE) & 0xf0ffffff) | state << 24); }
u32 state_of(u32 row) { return r32(row + ROW_STATE) >> 24 & 15; }
void stream_off() { to::stream_command(4, 0, 0xff, 0x20); }
u32 near_volume(u32 a, u32 volume) { return u32(math::step_towards(s32(r8(a)), s32(volume), STEP)); }
u32 bank_rows() { return r32(Directory) + 0x20 + r32(r32(Directory) + 4) * ROW_BYTES; }
s32 bank_count() { return s32(r32(r32(Directory) + 8)); }

// ---- Slots
void clear_ambience() { for (s32 i = 0; i < AMBIENCE_COUNT; ++i) { const u32 a = ambience_at(i); w8(a + STATE, 0); w8(a + DEPTH, 0xff); w16(a + FROM, 0xffff); } }
void clear_slots() {
    clear_ambience(); for (s32 i = 0; i < SLOT_COUNT; ++i) { const u32 s = slot_at(i); w8(s + PLAYING, 0); w8(s + SORT, Free); w16(s + PLACED, 0xffff); w16(s + SECTION, 0xffff); }
}
s32 free_slot() { for (s32 i = 0; i < SLOT_COUNT; ++i) if (!r8(slot_at(i) + SORT)) return i; return -1; }

// The section a thing is heard from; -1 if that is not in use. A door stands between two: the listener's if it is one of them, else one that is in use.
s32 section_of(u32 entity, u32 body) {
    if (r32(entity) & 0x40) {
        const u32 placement = r32(entity + PLACEMENT), doors = coll::linked(coll::section_record(0) + DOORWAYS); const s32 here = r16(ListenerSection);
        const s32 one = half(doors + u32(half(placement + 0x48)) * 4); const bool one_seen = seen(one); if (here == one && one_seen) return here;
        const s32 other = half(doors + u32(half(placement + 0x4a)) * 4); const bool other_seen = seen(other); if (here == other && other_seen) return here;
        if (one_seen) return one;
        if (other_seen) return other;
    }
    const s32 section = half(body + IN_SECTION); return seen(section) ? section : -1;
}
void start_slot(u32 s, u32 id, u32 entity, Vector place, u32 volume, s32 near, s32 far, s32 section, Sort sort) {
    store_vector(s + PLACE, place); w8(s + VOICE, 0xff); w8(s + PAUSED, 0); w16(s + PITCH, 0); w8(s + 1, 0); w16(s + ID, id); w32(s + ENTITY, entity); w16(s + PLACED, 0xffff); w8(s + BONE, 0xff);
    w8(s + VOLUME, volume); w16(s + SECTION, u32(section)); w16(s + NEAR_, u32(near >> 3)); w16(s + FAR_, u32(far >> 3)); w8(s + PLAYING, 0); w8(s + SORT, sort);
}
bool matches(u32 slot, u32 entity, u32 id) { return r32(slot + ENTITY) == entity && (id == u32(-1) || r16(slot + ID) == id); }
void set_pitch_on(u32 entity, u32 pitch, u32 id) { for (s32 i = 0; i < SLOT_COUNT; ++i) if (const u32 s = slot_at(i); matches(s, entity, id)) w16(s + PITCH, pitch); }      // note times 512 plus 128ths; 60 is as recorded, 0 leaves it alone
void lower_volume_on(u32 entity, s32 by) {
    for (s32 i = 0; i < SLOT_COUNT; ++i) if (const u32 s = slot_at(i); r32(s + ENTITY) == entity) { const s32 v = r8(s + VOLUME); w8(s + VOLUME, u32(s32(u32(by) + 1) < v ? v - by : 1)); }
}
void release_entity(u32 entity) {                       // it goes away: what still sounds fades out where it was
    Block loops(8);
    for (s32 i = 0; i < SLOT_COUNT; ++i) {
        const u32 s = slot_at(i); if (!r8(s + SORT) || r32(s + ENTITY) != entity) continue;
        w32(s + ENTITY, 0); one_less(entity); w32(loops, 1);
        if (r8(s + PLAYING)) to::SpuGetVoiceLoopStartAddr(u32(byte(s + VOICE)), loops);
        if (r32(loops)) { w8(s + SORT, FadingOut); w8(s + FADE, STEP); }                    // a sound that ends by itself is left to do so
    }
}
void stop_all() {
    for (s32 i = 0; i < SLOT_COUNT; ++i) { const u32 s = slot_at(i); if (!r8(s + SORT)) continue; if (r8(s + PLAYING)) { w8(s + SORT, FadingOut); w8(s + FADE, 0xff); } else stop_slot(i); }
}
void pause_all(u32 on) {
    w8(SongPaused, on); if (on & 0xff) to::stream_command(2, 0, 0xff, 0x20);
    for (s32 i = SLOT_COUNT; i--;) w8(slot_at(i) + PAUSED, on);
}
void stop_bank_sounds(u32 bank) {                       // -1: all
    for (s32 i = 0; i < SLOT_COUNT; ++i) if (const u32 s = slot_at(i); bank == u32(-1) || (r8(s + PLAYING) && r8(lookup_of(r16(s + ID))) == bank)) stop_slot(i);
    w32(LockedVoices, 0); guest(lock_voices, 0);
}

// ---- One sound, each step: where it is, how loud on both sides
void set_sides(s32 voice, s32 left, s32 right) { to::SsUtSetVVol(u32(s32(s16(voice))), u32(left), u32(right)); }
void update_slot(u32 s, s32 number, s32 voice) {
    if (r8(s + PAUSED)) return set_sides(voice, 0, 0);
    s32 left, right; const s32 sort = byte(s + SORT); const u32 entity = r32(s + ENTITY);
    if (sort == Everywhere) left = right = r8(s + VOLUME) >> 1;
    else {
        if (sort == OnEntity && entity) {
            const u32 body = r32(entity + BODY); if (!body) return set_sides(voice, 0, 0);
            const s32 section = section_of(entity, body); if (section < 0) return stop_slot(number);
            w16(s + SECTION, u32(section)); const s32 bone = byte(s + BONE);
            if (bone >= 0) { Block at_(24); to::get_bone_position_and_angle(entity, at_, u32(bone)); store_vector(s + PLACE, load_vector(at_)); } else store_vector(s + PLACE, load_vector(body));
        } else if (sort == FadingOut) {
            const s32 volume = r8(s + VOLUME), fade = r8(s + FADE); if (volume <= fade) return stop_slot(number);
            w8(s + VOLUME, u32(volume - fade));
        }
        const Vector way = math::minus(load_vector(Listener), load_vector(s + PLACE)); const s32 distance = math::approximate_length(whole(way.x), whole(way.y), whole(way.z)), near = r16(s + NEAR_), beyond = distance - near;
        const s32 loud = 4096 - (beyond < 0 ? 0 : divide(math::times(beyond, 4096), r16(s + FAR_) - near));      // 4096: all of it
        if (loud < 16) {                                // out of hearing: over, unless it lasts and its entity may come back
            u32 lasts = 0; if (byte(s + SORT) == OnEntity) { Block loops(8); w32(loops, 0); to::SpuGetVoiceLoopStartAddr(u32(voice), loops); lasts = r32(loops); }
            if (!lasts) return stop_slot(number);
        }
        s32 side = s32((u32(s32(s16(math::angle_of(way.x, way.y)))) - r32(EyeHeading) + 1024) & 0xfff); if (side >= 2048) side = 4096 - side;       // 0 and 2048: right beside us; 1024: ahead or behind
        if (distance < 256) side = ((side - 1024) * distance >> 8) + 1024;
        const s32 all = math::times(loud, r8(s + VOLUME)), fine = all >> 7; left = right = all >> 13;
        if (side < 1024) right = math::times(side, fine) >> 16; else left = math::times(2048 - side, fine) >> 16;     // only the far ear hears less
    }
    if (!r32(StereoWanted)) left = right = s32(u32(left) + u32(right)) / 2;
    const s32 setting = r8(EffectsVolume); left = clamp_volume(math::times(left, setting) / 7); right = clamp_volume(math::times(right, setting) / 7);
    if (const u32 pitch = r16(s + PITCH)) { const u32 where = lookup_of(r16(s + ID)); call(SsUtChangePitch, u32(s32(s16(voice))), r8(where), r8(where + 1) >> 4, 60, 0, pitch >> 9, pitch & 0x7f); }
    set_sides(voice, left, right);
}
bool start_voice(u32 s, s32 number, u32& dry) {
    const u32 id = r16(s + ID); if (id >= ID_LIMIT) return false;
    const u32 where = lookup_of(id), bank = r8(where), tone = r8(where + 1); if (bank == 0xff) return false;
    const s32 voice = s16(to::SsUtKeyOn(bank, tone >> 4, tone & 15)); if (voice == -1) return false;
    w32(LockedVoices, r32(LockedVoices) | 1u << (voice & 31)); guest(lock_voices, r32(LockedVoices)); guest(SpuSetVoiceLoopStartAddr, u32(voice), 0);
    w8(s + PLAYING, 1); w8(s + VOICE, u32(voice)); update_slot(s, number, voice);
    if (const s32 section = half(s + SECTION); section >= 0 && r8(coll::section_zone(u32(section)) + ZONE_SOUNDS) & 4) dry |= 1u << (byte(s + VOICE) & 31);      // no echo there
    return true;
}
void update_all() {
    u32 dry = 0;
    {
        Block sounding(24); to::SpuGetAllKeysStatus(sounding);
        for (s32 i = 0; i < SLOT_COUNT; ++i) {
            const u32 s = slot_at(i); if (!r8(s + SORT)) continue;
            if (r8(s + PLAYING)) { const s32 voice = byte(s + VOICE); if (r8(sounding + u32(voice)) == 1) update_slot(s, i, voice); else stop_slot(i); }
            else if (!start_voice(s, i, dry)) { if (const u32 entity = r32(s + ENTITY)) one_less(entity); w8(s + PLAYING, 0); w8(s + SORT, Free); w32(s + ENTITY, 0); }
        }
        if (dry) to::SsQueueReverb(dry, 0);
    }
    guest(update_music_);                               // by its address: a test listens there
    if (const u32 wanted = r32(StereoWanted); wanted != r32(StereoNow)) { w32(StereoNow, wanted); guest(wanted ? SsSetStereo : SsSetMono); }
}

// ---- The sounds around the listener
// A sound that is already there moves 60% of the way to its new place each step: no jump when the listener goes through a doorway
void glide(u32 ambience, Vector to) {
    const u32 place = slot_at(byte(ambience + SLOT)) + PLACE;
    for (u32 i = 0; i < 3; ++i) { const s32 now = s32(r32(place + i * 4)), goal = i == 0 ? to.x : i == 1 ? to.y : to.z; w32(place + i * 4, u32(now) + u32(math::multiply_16_16(difference(goal, now), 0x9999))); }
}
Vector middle_of(u32 door) {                            // of a doorway, as high as the listener where it reaches
    u32 x = 0, y = 0; s32 low = s32(r32(door + DOORWAY_CORNERS + 8)), high = low;
    for (u32 c = door + DOORWAY_CORNERS, i = 0; i < 4; ++i, c += 12) { x += r32(c); y += r32(c + 4); const s32 z = s32(r32(c + 8)); if (z < low) low = z; if (high < z) high = z; }
    s32 z = whole(s32(r32(Listener + 8))); if (z < low) z = low; else if (high < z) z = high;
    return {s32(u32(s32(x) / 4) << 10), s32(u32(s32(y) / 4) << 10), s32(u32(z) << 10)};
}
s32 ambience_of(s32 sound, u32 section, u32 depth) {
    for (s32 i = 0; i < AMBIENCE_COUNT; ++i) { const u32 a = ambience_at(i); if (r8(a + STATE) && half(a + SOUND) == sound && ((!depth && !r8(a + DEPTH)) || r16(a + FROM) == section)) return i; }
    return -1;
}
s32 free_ambience() { for (s32 i = 0; i < AMBIENCE_COUNT; ++i) if (!r8(ambience_at(i) + STATE)) return i; return -1; }
void hear_zone(u32 door, u32 record, u32 section, s32 which, u32 depth) {      // which: a bit for each of the level's zone sounds
    const u32 map = r32(Map); if (!map) return;
    const u32 sounds = coll::linked(map + 0x1c);
    for (u32 i = 0; which; ++i, which >>= 1) {
        if (!(which & 1)) continue;
        const s32 sound = r16(sounds + i * 2); s32 n = ambience_of(sound, section, depth); const bool fresh = n < 0; if (fresh && (n = free_ambience()) < 0) continue;
        const u32 a = ambience_at(n), volume = r8(record + i + ZONE_VOLUMES); const bool here = section == r16(ListenerSection); const Vector place = here ? load_vector(Listener) : middle_of(door);
        if (fresh) {
            const s32 slot = here ? play_at(u32(sound), &place, volume, 0x7c00, 0x8000) : play_at(u32(sound), &place, volume, 0x2000, 0x3000);
            if (slot < 0) { if (here) return; continue; }
            w8(a + SLOT, u32(slot)); w16(a + SOUND, u32(sound));
        }
        w8(a + STATE, here ? Here : ThroughDoor); if (!fresh) glide(a, place);
        w16(a + FROM, section); w8(a + ZONES, u32(which)); w8(a + DEPTH, depth); w8(a + WANTED_AT, r32(Steps));
        if (const u32 s = slot_at(byte(a + SLOT)); r8(s + VOLUME) != volume) w8(s + VOLUME, near_volume(s + VOLUME, volume));
    }
}
void hear_placed(u32 section) {                         // the sounds the level places in a section, and its changes of song
    const u32 data = coll::section_data(section); if (!data) return;
    const u32 list = coll::linked(data + PLACED_SOUNDS);
    for (u32 i = 0; i < r32(list); ++i) {
        const u32 p = list + 4 + i * PLACED_BYTES; const bool song = r8(p + PLACED_KIND) == PLACED_SONG; const Vector place = load_vector(p), way = math::minus(load_vector(song ? r32(PlayerBody) : Listener), place);
        const s32 far = r16(p + PLACED_FAR), slot = half(p + PLACED_SLOT); const bool heard = math::approximate_length(whole(way.x), whole(way.y), whole(way.z)) < far; const u32 volume = r8(p + PLACED_VOLUME);
        if (slot != -1) {
            const u32 s = slot_at(slot); w8(s + SORT, heard ? AtPlace : FadingOut);
            if (!heard) w8(s + FADE, STEP); else if (r8(s + VOLUME) != volume) w8(s + VOLUME, near_volume(s + VOLUME, volume));
        } else if (!heard) continue;
        else if (song) {
            const s32 number = s32(r16(p + PLACED_ID)) - 1; const u32 bank = to::find_sound_file(r32(r32(CommonFile) + 8));
            if (bank != r32(SongRow) || byte(SongNow) != number) request_music(bank, number, s32(volume), r8(p + PLACED_STEPS), true);
        } else {
            const s32 n = play_at(r16(p + PLACED_ID), &place, volume, r16(p + PLACED_NEAR) << 3, far << 3); if (n < 0) return;
            w16(p + PLACED_SLOT, u32(n)); w16(slot_at(n) + SECTION, section); w16(slot_at(n) + PLACED, i);
        }
    }
}
void visit(u32 record, s32 section, s32 depth, u32 heard) {        // heard: zone sounds already found on the way
    const u32 state = state_of_section(section); const u32 now = r16(state); if (now & SEEN_BITS) return;
    w16(state, (now & 0xfff) | SEEN); hear_placed(u32(section)); ++depth;
    for (u32 door = coll::linked(record + DOORWAYS);; door += DOORWAY_BYTES) {
        const s32 to = half(door + DOORWAY_TO); if (to == -1) return;
        if (to == -2 || to == section) continue;
        const u32 there = r16(state_of_section(to)); if (there & SEEN_BITS || !(there & LOADED_BITS)) continue;
        const u32 next = coll::section_record(u32(to)), more = r8(next + ZONE_SOUNDS) & ~heard;
        if (more) hear_zone(door, next, u32(to), s32(more), u32(depth));
        if (depth < 3) visit(next, to, depth, heard | more);
    }
}
void update_ambience() {
    const u32 section = r16(ListenerSection); if (!(r16(state_of_section(s32(section))) & LOADED_BITS)) return;
    const u32 record = coll::section_record(section); if (!record) return;
    const u32 here = r8(record + ZONE_SOUNDS); if (here) hear_zone(coll::linked(record + DOORWAYS), record, section, s32(here), 0);
    visit(record, s32(section), 0, here);
    if (here) for (s32 i = 0; i < AMBIENCE_COUNT; ++i) if (const u32 a = ambience_at(i); r8(a + ZONES) & here && r8(a + STATE) == ThroughDoor) w8(a + WANTED_AT, 0xff);      // now all around, no longer through a door
    for (s32 i = 0; i < AMBIENCE_COUNT; ++i) {
        const u32 a = ambience_at(i); const s32 state = byte(a + STATE);
        if (state == Here || state == ThroughDoor) { if (r8(a + WANTED_AT) != r8(Steps)) w8(a + STATE, Leaving); }
        else if (state == Leaving) {
            const s32 slot = byte(a + SLOT); s32 volume = r8(slot_at(slot) + VOLUME) - STEP;
            if (volume <= 0) { stop_slot(slot); volume = 0; w8(a + STATE, 0); w8(a + DEPTH, 0xff); }
            w8(slot_at(slot) + VOLUME, u32(volume));
        }
    }
}
void stop_sections_of(u32 level, u32 bank) {            // a part of the level goes out of memory
    if (!r32(level + 0x34)) return;
    const u32 map = coll::linked(level + 0x34);
    for (u32 n = 0; n < r16(map); ++n) {
        const u32 record = map + 0x2c + n * 0x1c; if (r8(record + 0x0e) != bank) continue;
        const u32 data = r32(record); if (!data) continue;
        const u32 list = coll::linked(data + PLACED_SOUNDS); for (u32 i = 0; i < r32(list); ++i) if (const s32 slot = half(list + 4 + i * PLACED_BYTES + PLACED_SLOT); slot >= 0) stop_slot(slot);
    }
}

// ---- Things that make a sound
s32 volume_by_distance(u32 speaker, u32 listener) {
    const s32 d = math::distance_flat(load_vector(listener), load_vector(speaker)); if (d > 2000) return 64;
    const s32 v = (2000 - d) * 191 / 2000 + 64; return v > 255 ? 255 : v;
}
void emitter_with_light(u32 entity, u32 body) {         // a trigger the level places: a fire or a machine, some with a flickering light
    const u32 placement = r32(entity + PLACEMENT);
    if (r32(entity) & 0x100) {                          // just made
        w32(body + 0xa8, (r32(body + 0xa8) & 0xffff0003) | (u32(s32(u32(half(placement + 0x1a)) << 7) / 10) & 0x3fff) << 2); w16(body + 0x6e, r16(placement + 0x1c));
        if (half(placement + 0x1e) == 1) to::set_nearest_colour_effect(body, light_code1, light_code2);
        if (half(placement + 0x20) == 3) { play_at(0x620, nullptr, 0xff, 0x2000, 0x8000); w32(entity, r32(entity) | 0x200); }
    }
    if (half(placement + 0x20) == 1 && !r8(entity + SOUNDS_OF_ENTITY)) play_on(0x270, entity, 0xff, 0x2800, 0x3c00);
    if (half(placement + 0x20) == 2 && !r8(entity + SOUNDS_OF_ENTITY)) play_on(0x26e, entity, 0xff, 0x3c00, 0x5000);
}

// ---- Sound banks
void open_library() {
    guest(SsInit); guest(SsSetTableSize, SequencerTable, 1, 1); w32(OldTick, guest(SsSetTickCallback, tick_code)); guest(SsSetTickMode, 5); guest(SsSetMVol, 0x7f, 0x7f); guest(SsStart); guest(SsSetStereo);
    guest(SpuReserveReverbWorkArea, 1); guest(SsUtSetReverbType, 4); guest(SsUtSetReverbDepth, 0x20, 0x20); guest(SsUtReverbOn);
    if (!r32(Lookup)) to::allocate_memory(Lookup, 5006, 0x40, 0);
    forget_banks(); w16(StreamState, 4); w16(TrackWanted, 0xffff); w16(StreamLevel, 0); w32(Unused0c, 0); w16(StreamStep, 16); w8(MayPause, 0xff);
    stream_off(); clear_slots(); w32(LockedVoices, 0);
}
void stop_music() {
    if (byte(SongOpen) >= 0) { w16(SongSent, 0); to::SsSeqSetVol(u32(byte(SongOpen)), 0, 0); guest(SsSeqClose, u32(byte(SongOpen))); guest(SsSepStop, u32(byte(SongOpen)), 0); }
    w32(SongRow, 0); w8(SongNow, 0xff); w8(SongOpen, 0xff);
}
void reset_sounds() {
    stop_bank_sounds(u32(-1)); stop_music(); guest(VSync, 2); for (u32 i = 0; i < 24; ++i) to::SsUtSetDetVVol(i);
    guest(VSync, 2); forget_banks(); clear_slots();
}
void close_bank(u32 number) {
    number &= 0xffff; stop_bank_sounds(number); to::SsVabClose(u32(s32(s16(number)))); for (u32 i = 0; i < ID_LIMIT; ++i) if (r8(lookup_of(i)) == number) w8(lookup_of(i), 0xff);
}
bool read_bank(bool now, u32 row) {
    const u32 bytes = r32(row + ROW_STATE) & 0xffffff, room = ((bytes >> 11) + 2) << 11;
    u32 to = to::allocate_memory(row + ROW_MEMORY, room, 7, 0); if (!to) { to::tidy_memory(1, room); to = to::allocate_memory(row + ROW_MEMORY, room, 7, 0); if (!to) return false; }
    set_state(row, Reading); guest(now ? read_now : read_start, r32(row), to, bytes); return true;
}
void learn_ids(s32 number) {                            // sound number -> tone. Banks keep the number where a tone's range of notes should be
    Block facts(0x30); const u32 program = facts, tone = facts + 0x10; w8(program, 0);      // (if the library knows no such bank, the original reads old values of the stack)
    for (u32 i = 0; i < 255; ++i) {
        to::SsUtGetProgAtr(u32(number), i >> 4, program); if (!r8(program)) continue;
        to::SsUtGetVagAtr(u32(number), i >> 4, i & 15, tone); const u32 id = r8(tone + 6) | u32(r8(tone + 7)) << 8; if (!id) continue;
        if (id >= ID_LIMIT) return;                     // a bank of instruments
        w8(lookup_of(id), u32(number)); w8(lookup_of(id) + 1, i);
    }
}
void finish_bank(u32 row) {                             // it is read: the samples go to the sound chip, the rest to a smaller place in memory
    to::tidy_memory(1, 0); const u32 bank = row ? r32(row + ROW_MEMORY) : 0, was = r32(row + ROW_MEMORY), kind = r32(bank + 4); to::free_memory_later(was);
    const u32 offset = r32(bank + 0x14), block = bank + 0x14 + offset, bytes = (((r32(bank + 0x0c) >> 11) + 2) << 11) - offset - 0x10, samples = block + r32(block);
    const u32 to = to::allocate_memory(row + ROW_MEMORY, bytes, 0x47, 1); to::copy_memory(to, block, bytes);
    const u32 number = to::open_sound_bank(row, coll::linked(to + 0x2c), samples, kind); w16(row + ROW_NUMBER, number); learn_ids(s16(number)); set_state(row, Loaded);
    if (!r8(KeepsSong) && r8(StartKind) != 2) if (const u32 kept = row ? r32(row + ROW_MEMORY) : 0; kept && r32(kept + 4)) request_music(row, r8(LevelSong), 0xff, 20, true);     // it has songs
    to::free_memory(was); guest(join_free);
}
void unload_bank(u32 row) {
    if (!row) return;
    switch (state_of(row)) {
    case Queued: to::load_queue_remove(0, row); break;
    case Loaded: case 4: if (const u32 number = r16(row + ROW_NUMBER); number != 0xffff) close_bank(number); break;
    case Reading: to::load_queue_cancel_current(); break;
    }
    if (const u32 memory = r32(row + ROW_MEMORY)) { to::free_memory(memory); guest(join_free); }
    set_state(row, NotLoaded);
}
u32 request_bank(u32 row, u32 how) {                    // 1: it is there. how & 1: at once, else through the queue
    if (!row) return 0;
    if (const u32 state = state_of(row)) return state == Loaded;
    if (!(how & 1)) { to::load_queue_add(0, row, r32(row)); set_state(row, Queued); return 0; }
    if (!guest(queue_wait) || !read_bank(true, row)) return 0;
    finish_bank(row); return 1;
}
u32 request_banks(u32 id, u32 how) {
    if (id == u32(-1)) return 0;
    u32 row = bank_rows(); for (s32 i = 0; i < bank_count(); ++i, row += ROW_BYTES) if (r32(row + ROW_ID) == (id | ANY_BANK) && !request_bank(row, how)) return 0;
    return 1;
}
void unload_banks(u32 id) { u32 row = bank_rows(); for (s32 i = 0; i < bank_count(); ++i, row += ROW_BYTES) if (r32(row + ROW_ID) == (id | ANY_BANK)) unload_bank(row); }

// ---- Music
bool open_song() {                                      // the wanted one, if its bank has it
    const s32 song = byte(SongNext); const u32 row = r32(SongNextRow), bank = song >= 0 && song < 10 && row ? r32(row + ROW_MEMORY) : 0; if (!bank || !r32(bank + 4 + u32(song) * 4)) return false;
    w8(SongOpen, to::SsSeqOpen(coll::linked(bank + 4 + u32(song) * 4), u32(half(row + ROW_NUMBER)))); guest(SsSeqPlay, u32(byte(SongOpen)), 1, 0); to::SsSeqSetVol(u32(byte(SongOpen)), 0, 0);
    w16(SongSent, 0); w32(SongRow, row); return true;
}
void update_music() {
    const s32 target = half(SongTarget), level = half(SongLevel); bool arrived = true;
    if (level != target) {
        const s32 step = r16(SongStep), now = s16(target < level ? level - step : level + step); arrived = target < level ? now <= target : now >= target; w16(SongLevel, u32(arrived ? target : now));
    }
    if (arrived && r8(SongChanges)) {                   // the old song has faded away: it stops in one step and the new one starts in the next
        if (byte(SongOpen) >= 0) return stop_music();
        const u32 song = r8(SongNext); open_song(); w8(SongNow, song); w16(SongStep, 0); w8(SongChanges, 0); w16(SongLevel, r16(SongNextVolume)); w16(SongTarget, r16(SongNextVolume)); return;
    }
    s32 volume = math::times(half(SongLevel), r8(MusicVolume)) / 14;
    if (r8(SongMuted) || r8(SongPaused)) volume /= 2;
    else if (r8(EffectsVolume) && half(StreamState) == 1 && half(SongTarget) > 220) volume = volume * 3 / 4;       // someone speaks
    w16(SongSent, u32(volume)); if (byte(SongOpen) >= 0) to::SsSeqSetVol(u32(byte(SongOpen)), u32(s32(s16(volume))), u32(s32(s16(volume))));
}
void play_from_bank(u32 id, s32 song, s32 volume, s32 steps, bool only_if_on) {
    u32 row = bank_rows(); for (s32 i = 0; i < bank_count(); ++i, row += ROW_BYTES) if (r32(row + ROW_ID) == (id | ANY_BANK) && request_music(row, song, volume, steps, only_if_on)) return;
}
void play_for_checkpoint(s32 song) { const u32 bank = to::find_sound_file(r32(r32(CommonFile) + 8)); stop_music(); request_music(bank, song, 0xff, 20, true); }

// ---- The stream from the disc, as the console plays it. Not used: speech.cpp stands in for its callers, stream_command and stream_update.
void send_stream_volume(s32 volume) { if (byte(DiscReady) <= 0) return; guest(SsSetSerialAttr, 0, 0, 1); guest(SsSetSerialVol, 0, u32(s32(s16(volume))), u32(s32(s16(volume)))); w16(StreamSent, u32(volume)); }
void seek_and_read(u32 command) { Block place(8); guest(CdIntToPos, r32(First), place); guest(CdControlF, command & 0xff, place); w16(StreamState, 1); w32(HeldAt, r32(First)); }
void sector_arrived(u32 status) {                       // called by the library: the sector with the end mark of our channel?
    if (status != 1) return;
    Block head(0x20); guest(CdGetSector2, head, 8); if (r16(head + 0x0c) != 0x160 || (r16(head + 0x0e) >> 10 & 31) != r8(Filter + 1)) return;
    w16(StreamLevel, 0); stream_off();
}
void prepare_drive() { Block mode(8); guest(CdControlB, 9, mode, 0); w8(mode, 0xe8); guest(CdControlB, 14, mode, 0); guest(CdControlF, 9, 0); }
void wait_until_started() {
    Block answer(8);
    while (guest(CdControlB, 0x11, 0, answer)) if (const s32 sector = s32(guest(CdPosToInt, answer + 5)); s32(r32(First)) < sector && sector < s32(r32(End))) return;
}
void start_stream(u32 first, u32 end, s32 track) {
    w32(First, first); w32(End, end); w16(TrackRow, u32(track / 32)); w16(TrackChannel, u32(track & 31)); w16(Track, u32(track)); w16(StreamLevel, 0); w8(Filter, 1); w8(Filter + 1, u32(track & 31));
    send_stream_volume(0); guest(CdControlF, 13, Filter); seek_and_read(6); if (track >= 480) wait_until_started();
}
void play_track(s32 track) {
    const u32 row = Tracks + u32(track / 32) * 8, first = r32(row), end = first + r32(row + 4); if (!(r16(StreamState) & 1)) prepare_drive();
    start_stream(first, end, track); guest(CdReadyCallback, sector_code);
}
void resume_stream() {
    if (byte(DiscReady) <= 0 || half(StreamState) != 2) return;
    prepare_drive(); w8(Filter, 1); w8(Filter + 1, r8(TrackChannel)); guest(CdControlF, 13, Filter);
    { Block place(8); guest(CdIntToPos, r32(HeldAt), place); guest(CdControlF, 6, place); }
    send_stream_volume(half(StreamLevel) * r8(half(Track) < 491 ? EffectsVolume : MusicVolume) / 14); guest(CdReadyCallback, sector_code); w16(StreamState, 1);
}
void stop_everything() { to::load_queue_cancel_all(); stream_off(); stop_bank_sounds(u32(-1)); stop_music(); to::stop_all_rumble(); }
}

// ---- For other parts
s32 play_at(u32 id, const Vector* place, u32 volume, s32 near, s32 far) {
    const s32 n = r8(EffectsVolume) ? free_slot() : -1; if (n < 0) return -1;
    start_slot(slot_at(n), id, 0, place ? *place : Vector{0, 0, 0}, volume, near, far, -1, place ? AtPlace : Everywhere); return n;
}
s32 play_on(u32 id, u32 entity, u32 volume, s32 near, s32 far) {
    const s32 n = r8(EffectsVolume) ? free_slot() : -1; if (n < 0) return -1;
    const u32 body = r32(entity + BODY); s32 section = -1;
    if (entity) { section = section_of(entity, body); if (section < 0) return -1; w8(entity + SOUNDS_OF_ENTITY, r8(entity + SOUNDS_OF_ENTITY) + 1u); }
    start_slot(slot_at(n), id, entity, load_vector(body), volume, near, far, section, OnEntity); return n;
}
bool is_playing_on(u32 entity, u32 id) { for (s32 i = 0; i < SLOT_COUNT; ++i) if (const u32 s = slot_at(i); r8(s + SORT) && r32(s + ENTITY) == entity && r16(s + ID) == id) return true; return false; }
void stop_on(u32 entity, u32 fade, u32 id) {
    for (s32 i = 0; i < SLOT_COUNT; ++i) {
        const u32 s = slot_at(i); if (!r8(s + SORT) || !matches(s, entity, id)) continue;
        if (r8(s + PLAYING)) { w32(s + ENTITY, 0); w8(s + SORT, FadingOut); w8(s + FADE, fade); one_less(entity); } else stop_slot(i);
    }
}
void set_volume_on(u32 entity, u32 volume, u32 id) { for (s32 i = 0; i < SLOT_COUNT; ++i) if (const u32 s = slot_at(i); matches(s, entity, id)) w8(s + VOLUME, volume); }
void stop_slot(s32 n) {
    const u32 s = slot_at(n); if (const u32 entity = r32(s + ENTITY)) one_less(entity);
    if (r8(s + PLAYING)) { const s32 voice = byte(s + VOICE); to::SsUtKeyOffV(u32(voice)); w32(LockedVoices, r32(LockedVoices) & ~(1u << (byte(s + VOICE) & 31))); guest(lock_voices, r32(LockedVoices)); }
    const s32 placed = half(s + PLACED); w8(s + SORT, Free); w8(s + PLAYING, 0); w32(s + ENTITY, 0);
    if (placed >= 0) if (const u32 data = coll::section_data(u32(half(s + SECTION)))) w16(coll::linked(data + PLACED_SOUNDS) + 4 + u32(placed) * PLACED_BYTES + PLACED_SLOT, 0xffff);      // so that it may start again
    for (s32 i = 0; i < AMBIENCE_COUNT; ++i) if (const u32 a = ambience_at(i); r8(a + STATE) && byte(a + SLOT) == n) { w8(a + STATE, 0); w8(a + DEPTH, 0xff); return; }
}
Clip clip_of(u32 message) {
    const u32 entry = to::text_find_entry(message); u32 own = 0;     // the other heroes speak some lines themselves
    switch (r8(r32(Player) + HERO)) { case 5: own = 0x0c; break; case 4: own = 0x10; break; case 2: own = 0x14; break; case 1: own = 0x18; break; }
    const u32 from = entry + (own && half(entry + own) != -1 ? own : 8); return {half(from), half(from + 2)};
}
void fade_music(s32 volume, s32 steps, bool then_stop) {
    w16(SongTarget, u32(volume)); w16(SongStep, u32(divide(512, s32(u32(steps) + 1)))); if (then_stop) { w8(SongNext, 0xff); w8(SongChanges, 1); }
}
u32 request_music(u32 bank, s32 song, s32 volume, s32 steps, bool only_if_on) {
    if (only_if_on && !r8(MusicVolume)) return 0;
    if (song == 8) { fade_music(0, steps, false); return 1; }           // 8: silence
    if (bank == r32(SongRow) && song == byte(SongNow)) fade_music(volume, steps, false);
    else { fade_music(0, steps, false); w8(SongNext, u32(song)); w8(SongChanges, 1); w32(SongNextRow, bank); }
    w16(SongNextVolume, u32(volume)); return 1;
}
}

void add_rest_sound() {
    using namespace sounds; const auto on = [](const char* name, u32 usa, u32 eu, Fn fn) { add("sound_logic", name, at(usa, eu), fn); };
    on("sound_emitter_with_light", 0x8001e508, 0x8001e5cc, [] { emitter_with_light(arg(0), arg(1)); return 0u; });
    on("speech_volume_by_distance", 0x80022d44, 0x80022e5c, by_table<to::speech_volume_by_distance>);
    on("sfx_channels_init", 0x800284d8, 0x800285fc, [] { clear_slots(); return 0u; });
    on("sfx_find_free_channel", 0x80028528, 0x8002864c, [] { return u32(free_slot()); });
    on("sfx_play_on_entity", 0x80028564, 0x80028688, [] { return u32(play_on(arg(0), arg(1), arg(2), s32(arg(3)), s32(stacked(4)))); });
    on("sfx_play", 0x8002869c, 0x800287c0, [] { const Vector place = arg(1) ? load_vector(arg(1)) : Vector{0, 0, 0}; return u32(play_at(arg(0), arg(1) ? &place : nullptr, arg(2), s32(arg(3)), s32(stacked(4)))); });
    on("sfx_get_entity_section", 0x800287ac, 0x800288d0, [] { return u32(section_of(arg(0), arg(1))); });
    on("sfx_release_entity", 0x800288f8, 0x80028a1c, by_table<to::sfx_release_entity>);
    on("sfx_stop_on_entity", 0x800289c0, 0x80028ae4, by_table<to::sfx_stop_on_entity>);
    on("sfx_is_playing_on_entity", 0x80028a9c, 0x80028bc0, by_table<to::sfx_is_playing_on_entity>);
    on("sfx_stop_all", 0x80028b00, 0x80028c24, by_table<to::sfx_stop_all>);
    on("sound_pause_all", 0x80028b80, 0x80028ca4, by_table<to::sound_pause_all>);
    on("sfx_set_entity_volume", 0x80028bf4, 0x80028d18, by_table<to::sfx_set_entity_volume>);
    on("sfx_set_entity_pitch", 0x80028c48, 0x80028d6c, by_table<to::sfx_set_entity_pitch>);
    on("sfx_lower_entity_volume", 0x80028c9c, 0x80028dc0, by_table<to::sfx_lower_entity_volume>);
    on("speech_get_clip", 0x80029648, 0x8002976c, by_table<to::speech_get_clip>);
    on("speech_has_clip", 0x800297d8, 0x800298fc, by_table<to::speech_has_clip>);
    on("music_play_for_checkpoint", 0x8002b5dc, 0x8002b7d0, by_table<to::music_play_for_checkpoint>);
    on("section_stop_sounds", 0x8004228c, 0x8004244c, by_table<to::section_stop_sounds>);
    on("sound_zone_table", 0x80049d88, 0x80049f48, [] { const u32 map = r32(Map); return map ? coll::linked(map + 0x1c) : 0; });
    on("sound_tick_callback", 0x80064108, 0x800643e0, [] { return guest(SsSeqCalledTbyT); });
    on("init_sound", 0x80064128, 0x80064400, by_table<to::init_sound>);
    on("stop_voice", 0x80064240, 0x80064518, [] { stop_slot(s32(arg(0))); return 0u; });
    on("stop_bank_voices", 0x80064378, 0x80064650, by_table<to::stop_bank_voices>);
    on("reset_sounds", 0x80064418, 0x800646f0, by_table<to::reset_sounds>);
    on("close_sound_bank", 0x800644a8, 0x80064780, [] { close_bank(arg(0)); return 0u; });
    on("read_sound_bank", 0x80064634, 0x8006490c, [] { return u32(read_bank(arg(0) != 0, arg(1))); });
    on("finish_sound_bank_load", 0x80064724, 0x800649fc, [] { finish_bank(arg(0)); return 0u; });
    on("bank_load_start_callback", 0x80064950, 0x80064c28, [] { return u32(read_bank(false, arg(0))); });
    on("bank_load_done_callback", 0x80064974, 0x80064c4c, [] { finish_bank(arg(0)); return 0u; });
    on("bank_load_error_callback", 0x80064994, 0x80064c6c, [] { const u32 row = arg(0); unload_bank(row); return request_bank(row, 1); });
    on("bank_load_cancel_callback", 0x800649c4, 0x80064c9c, [] { unload_bank(arg(0)); return 0u; });
    on("request_sound_bank", 0x800649e4, 0x80064cbc, [] { return request_bank(arg(0), arg(1)); });
    on("request_level_banks", 0x80064a94, 0x80064d6c, by_table<to::request_level_banks>);
    on("unload_sound_bank", 0x80064b5c, 0x80064e34, [] { unload_bank(arg(0)); return 0u; });
    on("unload_matching_banks", 0x80064c24, 0x80064efc, by_table<to::unload_matching_banks>);
    on("update_voice", 0x80064cc4, 0x80064f9c, [] { update_slot(arg(0), s32(arg(1)), s32(arg(2))); return 0u; });
    on("update_sound", 0x800650cc, 0x800653a4, [] { update_all(); return 0u; });            // audio.cpp watches it, for its own work of the step
    on("update_ambient_through_portal", 0x8006530c, 0x800655e4, [] { hear_zone(arg(0), arg(1), arg(2), s32(arg(3)), stacked(4)); return 0u; });
    on("update_section_sounds", 0x80065750, 0x80065a28, [] { hear_placed(arg(0)); return 0u; });
    on("visit_sections_for_sound", 0x80065964, 0x80065c3c, [] { visit(arg(0), s32(arg(1)), s32(arg(2)), arg(3)); return 0u; });
    on("update_ambience", 0x80065acc, 0x80065da4, [] { update_ambience(); return 0u; });
    on("clear_ambience", 0x80065cb0, 0x80065f88, [] { clear_ambience(); return 0u; });
    on("stream_seek_and_read", 0x80065ce8, 0x80065fc0, [] { seek_and_read(arg(0)); return 0u; });
    on("stream_sector_callback", 0x80065d30, 0x80066008, [] { sector_arrived(arg(0)); return 0u; });
    on("stream_prepare_drive", 0x80065da0, 0x80066078, [] { prepare_drive(); return 0u; });
    on("stream_wait_until_started", 0x80065dec, 0x800660c4, [] { wait_until_started(); return 0u; });
    on("stream_start", 0x80065e4c, 0x80066124, [] { start_stream(arg(0), arg(1), s32(arg(2))); return 0u; });
    on("stream_play_track", 0x80065ed4, 0x800661ac, [] { play_track(s32(arg(0))); return 0u; });
    on("stream_resume", 0x80065f64, 0x8006623c, [] { resume_stream(); return 0u; });
    on("set_stream_volume", 0x800663e8, 0x800666c0, [] { send_stream_volume(s32(arg(0))); return 0u; });
    on("update_music", 0x8006643c, 0x80066714, [] { update_music(); return 0u; });
    on("play_music_from_bank", 0x80066664, 0x8006693c, by_table<to::play_music_from_bank>);
    on("request_music", 0x80066744, 0x80066a1c, [] { return request_music(arg(0), s32(arg(1)), s32(arg(2)), s32(arg(3)), stacked(4) != 0); });
    on("fade_music", 0x80066814, 0x80066aec, by_table<to::fade_music>);
    on("stop_music", 0x80066848, 0x80066b20, [] { stop_music(); return 0u; });
    on("set_music_half_pause", 0x8006689c, 0x80066b74, [] { w8(SongPaused, arg(0)); return 0u; });
    on("set_music_mute_view", 0x800668a8, 0x80066b80, by_table<to::set_music_mute_view>);
    on("stop_all_audio_and_loading", 0x80069568, 0x80069864, by_table<to::stop_all_audio_and_loading>);
}
}

// For the other files: calls.h.
namespace atl::to {
using namespace sounds;
u32 play_music_from_bank(u32 a0, u32 a1, u32 a2, u32 a3, u32 a4) { play_from_bank(a0, s32(a1), s32(a2), s32(a3), a4 != 0); return 0u; }
u32 sfx_stop_on_entity(u32 a0, u32 a1, u32 a2) { stop_on(a0, a1, a2); return 0u; }
u32 speech_volume_by_distance(u32 a0, u32 a1) { return u32(volume_by_distance(a0, a1)); }
u32 sfx_release_entity(u32 a0) { release_entity(a0); return 0u; }
u32 music_play_for_checkpoint(u32 a0) { play_for_checkpoint(s32(a0)); return 0u; }
u32 sfx_is_playing_on_entity(u32 a0, u32 a1) { return u32(is_playing_on(a0, a1)); }
u32 fade_music(u32 a0, u32 a1, u32 a2) { sounds::fade_music(s32(a0), s32(a1), a2 != 0); return 0u; }
u32 sound_pause_all(u32 a0) { pause_all(a0); return 0u; }
u32 speech_get_clip(u32 a0, u32 a1, u32 a2) { const u32 number = a1, length = a2; const Clip c = clip_of(a0); w32(number, u32(c.number)); w32(length, u32(c.length)); return 0u; }
u32 sfx_stop_all() { stop_all(); return 0u; }
u32 sfx_set_entity_volume(u32 a0, u32 a1, u32 a2) { set_volume_on(a0, a1, a2); return 0u; }
u32 sfx_set_entity_pitch(u32 a0, u32 a1, u32 a2) { set_pitch_on(a0, a1, a2); return 0u; }
u32 sfx_lower_entity_volume(u32 a0, u32 a1) { lower_volume_on(a0, s32(a1)); return 0u; }
u32 stop_all_audio_and_loading() { stop_everything(); return 0u; }
u32 speech_has_clip(u32 a0) { return u32(clip_of(a0).length != 0); }
u32 section_stop_sounds(u32 a0, u32 a1) { stop_sections_of(a0, a1); return 0u; }
u32 unload_matching_banks(u32 a0) { unload_banks(r32(a0 + 8)); return 0u; }
u32 request_level_banks(u32 a0, u32 a1) { return request_banks(a0, a1); }
u32 reset_sounds() { sounds::reset_sounds(); return 0u; }
u32 stop_bank_voices(u32 a0) { stop_bank_sounds(a0); return 0u; }
u32 init_sound() { open_library(); return 0u; }
u32 set_music_mute_view(u32 a0) { w8(SongMuted, a0); return 0u; }
}
