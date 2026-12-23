// Animation, translated exactly from the console's code. The names and layouts are in animation.h.
// Code of other parts is called with guest(), in the original's order: it sees the same memory at each call.
// Where the original stops the game for good on bad data (its error printer is empty), this goes on without the step.
#include "animation.h"
#include "calls.h"
#include "draw.h"
#include <algorithm>
#include <type_traits>
#include <cmath>
#include <unordered_map>
#include <vector>
#include <utility>

namespace atl {
namespace anim {
namespace {
using math::plus; using math::difference; using math::times; using math::magnitude; using math::Vector; using math::Matrix; using math::Angles; using math::load_vector; using math::store_vector; using math::load_matrix; using math::store_matrix;
constexpr u32 Player = at(0x80095e84, 0x800961f0), Camera = at(0x80095e88, 0x800961f4), Lists = at(0x800966d8, 0x80096a58), GameMode = at(0x800956ad, 0x80095a1d), PadHeld = at(0x80096f28, 0x800972a8), Eye = at(0x80095c28, 0x80095f98),
              Classes = at(0x80089fc4, 0x8008a334), Commands = at(0x8008a028, 0x8008a398), CommandWords = at(0x80095cc4, 0x80096034), Sines = at(0x8008cb9c, 0x8008cf0c), Voices = at(0x80096f78, 0x800972f8), Textures = at(0x800967a0, 0x80096b20),
              Nodes = at(0x80099680, 0x80099a00), Unpacked1 = at(0x80099b38, 0x80099eb8), Unpacked2 = at(0x80099f38, 0x8009a2b8), Spawning = at(0x800948c4, 0x80094c34);
// The cutscene: whose script moves the camera, the camera from before, then where it is, from where and to where it looks, both now and at the end of the move
constexpr u32 Scene = at(0x80099920, 0x80099ca0), SCENE_CAMERA = 4, SCENE_AT = 0x54, SCENE_AT_END = 0x60, SCENE_TO = 0x6c, SCENE_TO_END = 0x78, SCENE_ZOOM = 0x84, SCENE_ZOOM_END = 0x86, SCENE_FLAGS = 0x88, SCENE_LEFT = 0x8c, SCENE_STEPS = 0x8e,
              SCENE_FADE_STEPS = 0x90, SCENE_FADE_BY = 0x92, SCENE_FADE = 0x93, SCENE_FADE_END = 0x94;
enum SceneFlags : u32 { Running = 1, Held = 2, Fresh = 4, PlayerDrawn = 8, PlayerMoves = 0x10 };
constexpr u32 SpeechBusy = at(0x80095879, 0x80095be9), Subtitle = at(0x800965e0, 0x80096960), SubtitleOn = at(0x800965f0, 0x80096970), BoxState = at(0x80096608, 0x80096988), BoxSteps = at(0x80096604, 0x80096984);
constexpr u32 LevelState = at(0x80095c17, 0x80095f87), LevelChange = at(0x80095c15, 0x80095f85), LevelNext = at(0x800956ae, 0x80095a1e), Health = at(0x80096762, 0x80096ae2), HealthSeen = at(0x80096778, 0x80096af8),
              CaughtSwitch = at(0x80095240, 0x800955b0), HurtFlash = at(0x80095ecc, 0x80096238), StepSurface = at(0x80095d50, 0x800960c0), StepSounds = at(0x80095c6c, 0x80095fdc), StepSplashes = at(0x80095cac, 0x8009601c), JumpSpeeds = at(0x80095dc0, 0x80096130),
              Weapon = at(0x80094bb4, 0x80094f24), WeaponShots = at(0x80094938, 0x80094ca8), Items = at(0x8008757c, 0x800878ec), ItemName = at(0x800965dc, 0x8009695c), ItemText = at(0x800965fc, 0x8009697c), Counters = at(0x80098eb8, 0x80099238);

constexpr u32 skeleton_create = at(0x8004e1e8, 0x8004e3a8), skeleton_create_blank = at(0x8004e280, 0x8004e440), skeleton_free = at(0x8004e360, 0x8004e520), spawn_owned_units = at(0x8003fc3c, 0x8003fdfc), entity_delete = at(0x80040318, 0x800404d8),
              particle_spawn = at(0x800370e4, 0x80037324), play_sound = at(0x80028564, 0x80028688), stream_command = at(0x80066044, 0x8006631c), show_message = at(0x80029800, 0x80029924), camera_mode = at(0x80055ad0, 0x80055cc8), camera_snap = at(0x800530e0, 0x800532d8),
              fire_links = at(0x8002d814, 0x8002da08), fire_one_link = at(0x8002d8b0, 0x8002daa4), find_file = at(0x80043660, 0x80043820), file_load = at(0x80042a74, 0x80042c34), file_unload = at(0x80042d90, 0x80042f50), door_portals = at(0x8005cc14, 0x8005cec4), line_of_sight = at(0x800562e8, 0x800564e0), turn_towards = 0x80012308;
constexpr u32 EffectModels = 0x1000024, Puff = 0x40080ca, PuffInWater = 0x4008100, PuffInAir = 0x4008101, Splash = 0x4008036, HitFlash = 0x40080cd, TooFarMessage = 0x9000043;

s32 word(u32 a) { return s32(r32(a)); }
s32 half(u32 a) { return s16(r16(a)); }
s32 byte(u32 a) { return s8(r8(a)); }
void add_half(u32 a, s32 v) { w16(a, u32(r16(a)) + u32(v)); }
void set_bits(u32 a, u32 v) { w32(a, r32(a) | v); }
void clear_bits(u32 a, u32 v) { w32(a, r32(a) & ~v); }
void choose(u32 a, u32 bits, bool on) { on ? set_bits(a, bits) : clear_bits(a, bits); }
s32 left(s32 a, int n) { return s32(u32(a) << n); }
s32 quotient(s32 a, s32 b) { return !b ? (a < 0 ? 1 : -1) : b == -1 ? s32(0u - u32(a)) : a / b; }     // the console divides by zero without a fault
s32 field(u32 v, int low, int bits) { return s32(v << (32 - low - bits)) >> (32 - bits); }             // some bits of a word, with their sign
s32 twelve(s32 v) { return left(v, 20) >> 20; }          // the short way round: -2048 to 2047
s32 sine(u32 a) { return half(Sines + (a & 0xfff) * 4); }
s32 cosine(u32 a) { return half(Sines + 2 + (a & 0xfff) * 4); }
s32 direction(s32 x, s32 y) { return s16(math::angle_of(x, y)); }
s32 flat_length(s32 x, s32 y) { const s32 sum = s32(u32(times(x, x)) + u32(times(y, y))); return sum > 0 ? math::square_root(sum) : 0; }
s32 distance(u32 a, u32 b) { return math::distance(load_vector(a), load_vector(b)); }
s32 chance(s32 limit) { return limit ? math::below(math::gameplay_random(), limit) : 0; }              // 0 to limit - 1
u32 player_body() { return r32(r32(Player) + BODY); }
u32 table(u32 data, u32 which) { return data + r32(data + which); }
u32 loaded_data(u32 file) { const u32 data = file ? r32(file + 4) : 0; return s32(data) < 0 ? data : 0; }
void copy_angles(u32 to, u32 from) { w32(to + ROLL, r32(from + ROLL)); w16(to + HEADING, r16(from + HEADING)); }

struct Block { u32 a, n; explicit Block(u32 bytes) : n(bytes) { a = cpu->gpr[29] -= n; } ~Block() { cpu->gpr[29] += n; } Block(const Block&) = delete; operator u32() const { return a; } };     // on the game's stack
template <class... More> u32 call(u32 fn, u32 a, u32 b, u32 c, u32 d, More... more) {       // more than four arguments: the rest goes on the stack, where guest() will leave it
    const u32 rest[] = {u32(more)...}; Block room(0x40); u32 to = cpu->gpr[29] - 0x20 + 0x10; for (u32 v : rest) { w32(to, v); to += 4; } return guest(fn, a, b, c, d);
}
u32 input(size_t i) { return i < 4 ? arg(int(i)) : r32(cpu->gpr[29] + u32(i) * 4); }

void relink(u32 e) { to::entity_lists_relink(e); }
u32 sound(u32 which, u32 e, s32 volume, u32 near = 0x2000, u32 far = 0x8000) { return call(play_sound, which, e, u32(volume), near, far); }
void effect(Vector p, u32 script) { to::spawn_effect_model(u32(p.x), u32(p.y), u32(p.z), EffectModels, script, 0xffffffff, 1); }

// ---- Tables of a model file. Not found is -2, no file -1.
template <class Id> s32 place_in(u32 count, Id id_of, u32 id) { for (u32 n = 0; n < count; ++n) if (r32(id_of(n)) == id) return s32(n); return -2; }

s32 animation_index(u32 file, u32 id) {                 // or already a number
    const u32 data = loaded_data(file); if (!data) return -1; if (id >> 24 != 3) return s32(id);
    const u32 t = table(data, ANIMS); return place_in(r32(t), [&](u32 n) { return t + 4 + n * ANIM_BYTES; }, id);
}
s32 skin_index(u32 file, u32 id) {
    const u32 data = loaded_data(file); if (!data) return -1;
    const u32 t = table(data, SKINS); return place_in(r32(t), [&](u32 n) { return t + 4 + n * 12; }, id);
}
// The scripts: count, then the place of what they share, then for each its id, its bones and its place. They count from 1.
constexpr u32 SCRIPT_BONES = 4, SCRIPT_PLACE = 8;
u32 script_entry(u32 t, s32 n) { return t + 8 + u32(n - 1) * 12; }
s32 script_index(u32 t, u32 id) {
    if (id >> 24 != 4) return s32(id);
    const s32 n = place_in(r32(t), [&](u32 i) { return t + 8 + i * 12; }, id); return n < 0 ? n : n + 1;
}
u32 script_id_at(u32 file, u32 id) {
    const u32 data = loaded_data(file); if (!data) return 0;
    const u32 t = table(data, SCRIPTS); const s32 n = script_index(t, id); return id >> 24 == 4 && n < 0 ? 0 : r32(script_entry(t, n));
}
u32 script_shared_data(u32 file, u32 which) {
    const u32 data = loaded_data(file); if (!data) return 0;
    const u32 first = table(data, SCRIPTS) + 4, t = first + r32(first), place = t + 4 + which * 4; return which < r32(t) ? place + r32(place) : 0;
}
s32 script_bone_count(u32 file, u32 id) {
    if (!file) return -1;
    const u32 t = table(r32(file + 4), SCRIPTS); const s32 n = script_index(t, id); return n < 0 ? -2 : r16(script_entry(t, n) + SCRIPT_BONES);
}
u32 skin_record(u32 file, u32 skin) { return table(r32(file + 4), SKINS) + 4 + skin * 12; }
u32 resolve(u32 file, u32 place) {                      // a place in this file, or in one of the files it needs, if that is loaded
    const u32 other = place & 0xff; if (!other) return file + (place >> 8);
    const u32 link = file + 0x48 + other * 20; return r16(link + 0x12) == 2 ? r32(r32(link + 12)) + (place >> 8) - r32(link + 4) : 0;
}
u32 animation_place(u32 file, u32 entry) { return resolve(file, r32(entry + 12)); }
u32 model_place(u32 file, u32 entry) { return resolve(file, r32(entry + 16)); }
u32 frame_of(u32 animation, s32 frame) {                // after the last frame: the last
    const u32 frames = r32(animation + FRAMES); if (!frames) return 0;
    const s32 count = r16(animation + FRAME_COUNT); return frames + 4 + u32(frame < count ? frame : count - 1) * 4;
}
u32 frame_count(u32 file, u32 id) { return r16(find_animation(file, u32(animation_index(file, id)), 0, 0) + FRAME_COUNT); }
u32 frame_data(u32 file, u32 id, s32 frame) {
    const s32 n = animation_index(file, id); const u32 a = n < 0 ? 0 : find_animation(file, u32(n), 0, 0); if (!a) return 0;
    const u32 f = frame_of(a, frame); return f + u32(word(f) >> 8);
}

// ---- Poses. A frame: weight of the next frame in the low byte, the place of its data above. The data: centre, radius, 1 = angles in full, the size of it all, then for each
// bone its angles with two flags: 1 its own position follows, 2 it may be hidden: a byte, and the bytes come in fours.
struct Turn { s32 x, y, z; };
Turn turn_at(u32 a, bool full) { if (full) return {half(a + 4), half(a + 6), half(a + 2)}; const u32 v = r32(a); return {s32(v & 0xffc), s32(v >> 10 & 0xffc), s32(v >> 22 << 2)}; }
Turn part_of_turn(Turn from, Turn to, s16 weight) {     // weight 4096 for all of it
    auto part = [&](s32 a, s32 b) { return twelve(b - a) * weight >> 12; }; return {part(from.x, to.x), part(from.y, to.y), part(from.z, to.z)};
}
Vector offset_at(u32 a) { const u32 v = r32(a); return {field(v, 0, 11), field(v, 11, 11), field(v, 22, 10)}; }
void set_turn(u32 bone, Turn t) { w16(bone + TURNED, u32(t.x)); w16(bone + TURNED + 2, u32(t.y)); w16(bone + TURNED + 4, u32(t.z)); }
void set_offset(u32 bone, Vector v, Vector more) { store_vector(bone, {s32(plus(u32(left(v.x, 10)), u32(more.x))), s32(plus(u32(left(v.y, 10)), u32(more.y))), s32(plus(u32(left(v.z, 10)), u32(more.z)))}); }
void rest(u32 bone, u32 place) { set_offset(bone, {half(place + 4), half(place + 6), half(place + 8)}, {0, 0, 0}); }
u32 rest_places(u32 body, u32 skeleton) { const u32 a = skin_record(r32(body + FILE_), r32(skeleton + 4)) + 8; return a + r32(a); }
void set_model_size(u32 body, u32 data) {
    w16(body + MODEL_CENTRE, r16(data)); w16(body + MODEL_CENTRE + 2, r16(data + 2));
    w16(body + MODEL_RADIUS, u32(times(half(data + 4), half(body + SCALE)) >> 10)); w16(body + MODEL_RADIUS + 2, u32(times(half(data + 6), half(body + SCALE)) >> 10));
}

// The same pose without the rounding, for our renderer: slow movements then do not go in small jumps. Here the weights are used as they were meant (see unpack below).
struct FinePart { double turn[3], place[3]; bool own; double step; };        // step: the smallest turn its data can hold
std::unordered_map<u32, FineBone> fine_bones;
std::vector<FinePart> fine_pose(u32 skeleton, u32 frame) {
    const double weight = r8(frame) / 256.0; const u32 data = frame + u32(word(frame) >> 8), next = weight > 0 ? data + 8 + u32(half(data + 10)) : data; const bool full = r16(data + 8) & 1; u32 at_ = 12, seen = 0;
    std::vector<FinePart> out(r16(skeleton));
    for (FinePart& p : out) {
        const u32 flags = r32(data + at_); const Turn a = turn_at(data + at_, full), b = turn_at(next + at_, full); const s32 from[3] = {a.x, a.y, a.z}, to[3] = {b.x, b.y, b.z};
        for (int i = 0; i < 3; ++i) p.turn[i] = from[i] + twelve(to[i] - from[i]) * weight;
        at_ += full ? 8 : 4; p.own = flags & 1; p.step = full ? 1 : 4;
        if (p.own) { const Vector v = offset_at(data + at_), w = offset_at(next + at_); p.place[0] = (v.x + (w.x - v.x) * weight) * 1024; p.place[1] = (v.y + (w.y - v.y) * weight) * 1024; p.place[2] = (v.z + (w.z - v.z) * weight) * 1024; at_ += 4; }
        if (flags & 2) { if (!seen) at_ += 4; seen = (seen + 1) & 3; }
    }
    return out;
}
// The poses on the disc have steps too: most angles a third of a degree, places a whole unit. A slow movement, such as breathing, ticks from one to the next.
// So what is shown follows with a little delay, but never further behind than one such step: in anything faster that is not to be seen.
double follow(double shown, double target, double step) { return target + std::clamp((shown - target) * 0.85, -step, step); }
void keep_fine(u32 skeleton, const std::vector<FinePart>& pose) {       // beside what the bones have just been given
    if (fine_bones.size() > 16384) fine_bones.clear();
    for (u32 n = 0; n < pose.size(); ++n) {
        const u32 bone = skeleton + BONES + n * BONE_BYTES; const Angles t = math::load_angles(bone + TURNED); const Vector v = load_vector(bone); const auto [f, fresh] = fine_bones.try_emplace(bone); FineBone& b = f->second; const FinePart& p = pose[n];
        b.turned[0] = t.x; b.turned[1] = t.y; b.turned[2] = t.z; b.at[0] = v.x; b.at[1] = v.y; b.at[2] = v.z;
        for (int i = 0; i < 3; ++i) {
            const double place = p.own ? p.place[i] : b.at[i]; if (fresh) { b.turn[i] = p.turn[i]; b.place[i] = place; continue; }
            b.turn[i] = follow(p.turn[i] + std::remainder(b.turn[i] - p.turn[i], 4096.0), p.turn[i], p.step); b.place[i] = follow(b.place[i], place, 1024);
        }
    }
}

void apply_frame(u32 body, u32 skeleton, u32 frame) {
    const u32 data = frame + u32(word(frame) >> 8), count = r16(skeleton); u32 place = rest_places(body, skeleton); const s32 weight = r8(frame);
    const u32 next = weight ? data + 8 + u32(half(data + 10)) : 0; set_model_size(body, data);
    const bool full = r16(data + 8) & 1; u32 at_ = 12, hidden = 0, seen = 0;
    for (u32 n = 0, bone = skeleton + BONES; n < count; ++n, bone += BONE_BYTES, place += 12) {
        const u32 flags = r32(data + at_); Turn t = turn_at(data + at_, full), more{0, 0, 0};
        if (weight) more = part_of_turn(t, turn_at(next + at_, full), s16(weight * 16));
        set_turn(bone, {t.x + more.x, t.y + more.y, t.z + more.z}); at_ += full ? 8 : 4;
        if (flags & 1) {
            const Vector v = offset_at(data + at_); Vector by{0, 0, 0};
            if (weight) { const Vector to = offset_at(next + at_); by = {(to.x - v.x) * weight * 4, (to.y - v.y) * weight * 4, (to.z - v.z) * weight * 4}; }
            set_offset(bone, v, by); at_ += 4;
        } else rest(bone, place);
        if (flags & 2) { if (!seen) { hidden = data + at_; at_ += 4; } w16(bone + BONE_MODEL, r8(bone + BONE_MODEL) | u32(r8(hidden + seen)) << 8); seen = (seen + 1) & 3; }
    }
    keep_fine(skeleton, fine_pose(skeleton, frame));
}

// A frame between two others, for blending. Two mistakes of the original are kept: angles that are not in full get the whole way to the next frame, whatever the weight,
// and full ones are written in the short form while the reader still takes them for full. The hiding is left out, but not its room.
u32 unpack(u32 skeleton, u32 frame, u32 to) {
    const s32 weight = r8(frame); const u32 data = frame + u32(word(frame) >> 8); if (!weight) return data;
    const u32 next = data + 8 + u32(half(data + 10)), full = r16(data + 8) & 1; u32 at_ = 12, seen = 0;
    w16(to + 8, full); { const u32 a = r32(data), b = r32(data + 4); w32(to, a); w32(to + 4, b); }
    for (u32 n = 0, count = r16(skeleton); n < count; ++n) {
        const u32 flags = r32(data + at_) & 3; const Turn a = turn_at(data + at_, full), b = turn_at(next + at_, full); Turn t;
        if (full) { t = part_of_turn(a, b, s16(weight * 16)); t = {t.x + a.x, t.y + a.y, t.z + a.z}; }
        else t = {(a.x + twelve(b.x - a.x)) >> 2, (a.y + twelve(b.y - a.y)) >> 2, (a.z + twelve(b.z - a.z)) >> 2};
        w32(to + at_, flags | (u32(t.x) & 0x3ff) << 2 | (u32(t.y) & 0x3ff) << 12 | u32(t.z) << 22); at_ += full ? 8 : 4;
        if (flags & 1) {
            const Vector v = offset_at(data + at_), w = offset_at(next + at_);
            const u32 x = u32(v.x + ((w.x - v.x) * weight >> 10)), y = u32(v.y + ((w.y - v.y) * weight >> 10)), z = u32(v.z + ((w.z - v.z) * weight >> 10));
            w32(to + at_, (x & 0x7ff) | (y & 0x7ff) << 11 | z << 22); at_ += 4;
        }
        if (flags & 2) { if (!seen) at_ += 4; seen = (seen + 1) & 3; }
    }
    return to;
}
void apply_blended(u32 body, u32 skeleton, u32 frame_a, u32 frame_b, s32 blend_left) {
    const u32 a = unpack(skeleton, frame_a, Unpacked1), b = unpack(skeleton, frame_b, Unpacked2); u32 place = rest_places(body, skeleton); const s32 weight = 0x400 - blend_left;
    set_model_size(body, a); const bool full_a = r16(a + 8) & 1, full_b = r16(b + 8) & 1; u32 pa = a + 12, pb = b + 12;
    for (u32 n = 0, count = r16(skeleton), bone = skeleton + BONES; n < count; ++n, bone += BONE_BYTES, place += 12) {
        const u32 own_a = r32(pa) & 1, own_b = r32(pb) & 1; const Turn t = turn_at(pa, full_a), more = part_of_turn(t, turn_at(pb, full_b), s16(weight * 4));
        set_turn(bone, {t.x + more.x, t.y + more.y, t.z + more.z}); pa += full_a ? 8 : 4; pb += full_b ? 8 : 4;
        if (own_a && own_b) { const Vector v = offset_at(pa), w = offset_at(pb); set_offset(bone, v, {times(w.x - v.x, weight), times(w.y - v.y, weight), times(w.z - v.z, weight)}); } else rest(bone, place);
        pa += own_a * 4; pb += own_b * 4;
    }
    std::vector<FinePart> from = fine_pose(skeleton, frame_a); const std::vector<FinePart> to = fine_pose(skeleton, frame_b); const double w = weight / 1024.0;
    for (size_t n = 0; n < from.size(); ++n) {
        FinePart& p = from[n]; const FinePart& q = to[n]; p.own = p.own && q.own; p.step = std::max(p.step, q.step);
        for (int i = 0; i < 3; ++i) { p.turn[i] += std::remainder(q.turn[i] - p.turn[i], 4096.0) * w; p.place[i] += (q.place[i] - p.place[i]) * w; }
    }
    keep_fine(skeleton, from);
}

u32 skeleton_with(u32 body, u32 skin) {                 // the body's skeleton, made anew if it is for another skin; 0 if a script made it: that one moves it too
    if (const u32 s = r32(body + SKELETON)) { if (r32(s + 4) & MadeByScript) return 0; if (r32(s + 4) == skin) return s; to::skeleton_free(body); }
    return to::skeleton_create(body, skin) ? r32(body + SKELETON) : 0;
}
// Animations have simpler ones, with a plain model, for things far away. Full detail: everything is as if near, so also what the game reads from the pose (where a hand is that throws).
s32 eye_distance(u32 body) { return full_detail() ? 0 : math::largest_axis(load_vector(body), load_vector(r32(Eye))) >> 10; }
void set_frame(u32 body, u32 animation, s32 frame) {
    const u32 a = find_animation(r32(body + FILE_), animation, eye_distance(body), r16(body + VARIANT)), f = a ? frame_of(a, frame) : 0; if (!f) return;
    if (const u32 s = skeleton_with(body, r8(a + SKIN_CHOSEN))) apply_frame(body, s, f);
}
void set_blend(u32 body, u32 animation, s32 frame, u32 animation_to, s32 frame_to, s32 blend_left) {
    const s32 far = eye_distance(body); const u32 file = r32(body + FILE_), a = find_animation(file, animation, far, r16(body + VARIANT)); if (!a) return;
    const u32 b = find_animation(file, animation_to, far, 0); if (!b) return;
    const u32 f = frame_of(a, frame), g = f ? frame_of(b, frame_to) : 0; if (!g) return;
    if (const u32 s = skeleton_with(body, r8(a + SKIN_CHOSEN))) apply_blended(body, s, f, g, blend_left);
}
// Skeletons made by scripts: bit 1 hangs a bone on the one before it. With the last bone comes the end of the outermost bones.
void link_bone(u32 skeleton, s32 bone, u32 how) {
    auto flags = [&](s32 n) { return skeleton + BONES + u32(n) * BONE_BYTES + BONE_FLAGS; };
    if (how & 1) { if (bone <= 0 || r16(flags(bone - 1)) & HasChildren) return; w16(flags(bone - 1), r16(flags(bone - 1)) | HasChildren); w16(flags(bone), r16(flags(bone)) | LastChild); }
    if (!bone || bone != r16(skeleton) - 1) return;
    do --bone; while (bone > 0 && r16(flags(bone)) & HasChildren);
    w16(flags(bone), r16(flags(bone)) | LastChild);
}

// ---- The matrices of the bones: a stack of nodes of 32 bytes: matrix, flags of the bone, position. The vector unit (GTE) holds the matrix of the bone at hand:
// the functions called for each bone, and those that draw, take it from there. Its registers 0 to 4 are the matrix, 5 to 7 the position, 13 to 15 a second position.
constexpr u32 NODE = 0x20, NODE_FLAGS = 0x12, NODE_PLACE = 0x14, Deepest = 18, CurrentFile = 0x1f800004, CurrentData = 0x1f800008, CurrentScale = 0x1f800018;
void load_unit(const Matrix& m) { u32* c = cpu->gte_ctrl; for (int i = 0; i < 4; ++i) c[i] = u16(m.m[i * 2]) | u32(u16(m.m[i * 2 + 1])) << 16; c[4] = u32(s32(m.m[8])); }
Matrix unit() { Matrix m; for (int i = 0; i < 9; ++i) m.m[i] = s16(cpu->gte_ctrl[i / 2] >> (i & 1) * 16); return m; }
Vector unit_place() { return {s32(cpu->gte_ctrl[5]), s32(cpu->gte_ctrl[6]), s32(cpu->gte_ctrl[7])}; }
void set_unit_place(Vector v) { cpu->gte_ctrl[5] = u32(v.x); cpu->gte_ctrl[6] = u32(v.y); cpu->gte_ctrl[7] = u32(v.z); }
void save_unit(u32 node) { for (u32 i = 0; i < 8; ++i) w32(node + i * 4, cpu->gte_ctrl[i]); }
Vector through(s32 x, s32 y, s32 z, Vector more) {      // a short vector through the unit's matrix
    const Matrix m = unit(); auto row = [&](int r, s32 plus_) { return s32((s64(plus_) * 4096 + s64(m.m[r]) * s16(x) + s64(m.m[r + 1]) * s16(y) + s64(m.m[r + 2]) * s16(z)) >> 12); };
    return {row(0, more.x), row(3, more.y), row(6, more.z)};
}

void heading_matrix(u32 a, u32 angle) {
    const u32 s = r16(Sines + (angle & 0xfff) * 4), c = r16(Sines + (angle & 0xfff) * 4 + 2);
    w32(a, c + ((0 - s) << 16)); w32(a + 4, s << 16); w32(a + 8, c); w32(a + 12, 0); w32(a + 16, 0x1000);
}
void body_matrix(u32 body) {                            // to the first node
    const Angles turned{s16(-half(body + PITCH)), s16(-half(body + ROLL)), s16(-half(body + HEADING))};
    if (!turned.x && !turned.y) heading_matrix(Nodes, u32(turned.z)); else store_matrix(Nodes, math::rotation_zxy(turned));
}
void scale_first_node(u32 body) { Matrix m = load_matrix(Nodes); math::scale(m, s16(half(body + SCALE) * 4), s16(half(body + SCALE + 2) * 4), s16(half(body + SCALE + 4) * 4)); store_matrix(Nodes, m); }
Vector units(u32 a) { return {word(a) >> 10, word(a + 4) >> 10, word(a + 8) >> 10}; }
void build_actor_matrix(u32 body) {
    store_vector(Nodes + NODE_PLACE, units(body)); body_matrix(body);
    for (u32 i = 0; i < 6; i += 2) w16(CurrentScale + i, u32(r16(body + SCALE + i)) << 2);
    scale_first_node(body); load_unit(load_matrix(Nodes));
}
Matrix bone_matrix(u32 bone, u32 flags, u32 node, u32 child) {         // its own turn and size, to the child node; its position to the unit
    const Vector p = units(bone), base = load_vector(node + NODE_PLACE); for (int i = 0; i < 3; ++i) cpu->gte_ctrl[13 + i] = u32((&base.x)[i]);
    set_unit_place(through(p.x, p.y, p.z, base));
    const s32 size = half(bone + GROWN) * 4;
    if (!r32(bone + TURNED) && !r16(bone + TURNED + 4)) for (u32 i = 0; i < 5; ++i) w32(child + i * 4, i & 1 ? 0 : u32(size));
    else {
        const Angles turned = math::load_angles(bone + TURNED); Matrix m = (flags & TurnKind) == TurnsXyz ? math::rotation_xyz_fast(turned) : math::rotation_yzx(turned);
        if (size != 0x1000) math::scale(m, s16(size), s16(size), s16(size));
        store_matrix(child, m);
    }
    return load_matrix(child);
}
struct Nesting {                                        // where in the stack; false when the walk is over
    u32 node = Nodes; s32 depth = 0;
    bool down() { node += NODE; return ++depth < s32(Deepest); }
    bool next() { if (r16(node + NODE_FLAGS) & LastChild) do { node -= NODE; if (--depth < 0) return false; } while (r16(node + NODE_FLAGS) & LastChild); load_unit(load_matrix(node)); return true; }
};
// All bones with a model that is wanted, and those that have other bones on them. visit(model) returns true to stop.
template <class Wanted, class Visit> void walk_bones(u32 skeleton, u32 data, u32 masked, Wanted wanted, Visit visit) {
    Nesting at_;
    for (u32 bone = skeleton + BONES;; bone += BONE_BYTES) {
        const u32 flags = r16(bone + BONE_FLAGS), which = r16(bone + BONE_MODEL), model = !(flags & NoModel) && which != 0xffff ? table(data, MODELS) + (which & 0xff) * MODEL_BYTES : 0; const bool parent = flags & HasChildren;
        w16(at_.node + NODE_FLAGS, flags);
        if (!(flags & masked) && (parent || (model && wanted(model)))) {
            const u32 child = at_.node + NODE; const Matrix m = math::multiply(unit(), bone_matrix(bone, flags, at_.node, child)); store_matrix(child, m); load_unit(m);
            if (model && wanted(model) && visit(model)) return;
            if (parent) save_unit(child);
        }
        if (parent ? !at_.down() : !at_.next()) return;
    }
}

void for_single_part(u32 body, u32 fn, u32 param, u32 kinds) {
    const u32 file = r32(body + FILE_), data = r32(file + 4); w32(CurrentFile, file); w32(CurrentData, data);
    const u32 model = table(data, MODELS) + u32(half(body + PART)) * MODEL_BYTES; if (kinds && !(r32(model + MODEL_FLAGS) & kinds)) return;
    body_matrix(body); load_unit(load_matrix(Nodes)); set_unit_place(units(body)); guest(fn, model, param);
}
void for_each_bone_part(u32 e, u32 fn, u32 param, u32 kinds, u32 masked) {
    const u32 body = r32(e + BODY), file = r32(body + FILE_), data = loaded_data(file); if (!data) return;
    w32(CurrentFile, file); w32(CurrentData, data); if (!r32(e + SCRIPT)) return for_single_part(body, fn, param, kinds);
    const u32 skeleton = r32(body + SKELETON); if (!skeleton) return;
    const u32 first = r16(skeleton + BONES + BONE_FLAGS); if (first & masked && first & LastChild) return;
    build_actor_matrix(body);
    walk_bones(skeleton, data, masked, [&](u32 model) { return !kinds || r32(model + MODEL_FLAGS) & kinds; }, [&](u32 model) { return guest(fn, model, param) != 0; });
}

struct OnBone { Vector place; s16 pitch, heading; };
bool bone_place(u32 e, s32 bones, OnBone& out) {        // of the bone with this number, and which way it points
    const u32 body = r32(e + BODY), file = r32(body + FILE_), data = loaded_data(file), skeleton = data ? r32(body + SKELETON) : 0; if (!skeleton) return false;
    w32(CurrentFile, file); w32(CurrentData, data); build_actor_matrix(body); Nesting at_;
    for (u32 bone = skeleton + BONES;; bone += BONE_BYTES) {
        const u32 flags = r16(bone + BONE_FLAGS), child = at_.node + NODE; const Matrix own = bone_matrix(bone, flags, at_.node, child);
        w16(at_.node + NODE_FLAGS, flags); load_unit(math::multiply(unit(), own));
        if (!bones--) {
            save_unit(child); const Vector way = through(0, 0x1000, 0x1000, {0, 0, 0}), p = unit_place();
            out = {{left(p.x, 10), left(p.y, 10), left(p.z, 10)}, s16(math::angle_of(way.y, way.z) + 0x100), s16(math::angle_of(way.x, way.y))}; return true;
        }
        if (flags & HasChildren) { save_unit(child); if (!at_.down()) return false; } else if (!at_.next()) return false;
    }
}

// ---- Markers: named points on models, for hands, feet, muzzles
u32 marker_in(u32 model, u32 marker) {
    const u32 place = r32(model + MODEL_MARKERS); if (!place) return 0;
    const u32 t = model + MODEL_MARKERS + place; for (u32 n = 0, count = r16(t); n < count; ++n) if (r16(t + 4 + n * 12) == u16(marker)) return t + 4 + n * 12;
    return 0;
}
bool marker_on_bone(u32 body, u32 marker, Marker& out) {               // measured from the body
    const u32 skeleton = r32(body + SKELETON); if (!skeleton || r16(skeleton + BONES + BONE_FLAGS) >> 8 == 0xff) return false;
    store_vector(Nodes + NODE_PLACE, {0, 0, 0}); heading_matrix(Nodes, 0); load_unit(load_matrix(Nodes)); scale_first_node(body);       // the first bone does not get the scale; after going back up, the scaled matrix is loaded. As the original
    bool found = false; const u32 data = r32(r32(body + FILE_) + 4);
    walk_bones(skeleton, data, 0x100u << (marker & 7), [](u32 model) { return r32(model + MODEL_MARKERS) != 0; }, [&](u32 model) {
        const u32 m = marker_in(model, marker); if (!m) return false;
        auto held = [](s32 v) { return s16(v < -0x8000 ? -0x8000 : v > 0x7fff ? 0x7fff : v); };
        const Vector p = through(half(m + 4), half(m + 6), half(m + 2), unit_place()); out = {held(p.x), held(p.y), held(p.z), r32(m + 8)}; return found = true;
    });
    return found;
}
bool marker_in_frame(u32 file, u32 marker, u32 state, Marker& out) {   // kept beside the frames, which costs no walk over the bones
    const u32 a = find_animation(file, r32(state + ANIM), 0, 0), frames = a ? r32(a + FRAMES) : 0; if (!frames) return false;
    const u32 names = frames + u32(word(frames) >> 8), frame = frames + 4 + r32(state + FRAME) * 4, places = frame + u32(word(frame) >> 8);     // the places count down from the frame
    for (u32 n = 0, count = r8(frames); n < count; ++n) if (r16(names + n * 2) == u16(marker)) {
        const Vector v = offset_at(places - 4 - n * 4); out = {s16(v.x), s16(v.y), s16(v.z), r32(places - 8 - n * 4)}; return true;
    }
    return false;
}
bool marker_on_part(u32 body, u32 marker, Marker& out) {
    const u32 data = r32(r32(body + FILE_) + 4), m = marker_in(table(data, MODELS) + u32(half(body + PART)) * MODEL_BYTES, marker); if (!m) return false;
    out = {s16(half(m + 4)), s16(half(m + 6)), s16(half(m + 2)), r32(m + 8)}; return true;
}
void leave(u32 a, const Marker& m) { w16(a, u32(m.x)); w16(a + 2, u32(m.y)); w16(a + 4, u32(m.z)); w32(a + 8, m.word); }
bool marker_at(u32 e, u32 marker, Vector& out, u32 flags) { u32 word_; return find_marker(e, marker, flags | 1, out, word_); }
u32 leave_marker(u32 e, u32 marker, u32 to, u32 flags) {
    Vector p; u32 word_; const bool found = find_marker(e, marker, flags, p, word_); store_vector(to, p); w32(to + 12, word_); return found ? marker : 0xffffffff;
}

// ---- The scripts. An instruction: what to do, its size, then up to 18 bytes.
enum Op : u8 { OpWait = 1, OpFrames, OpMoveBone, OpCommand = 6, OpEnd, OpBone, OpFade, OpSpawn, OpGrow, OpHide, OpLink, OpModelSize, OpCamera, OpNothing, OpTexture, OpScreenFade, OpSound, OpHideMany = 20, OpIdle };
enum After : s32 { Leave = 0, GoOn = 1, Stop = 2 };     // Leave: wait here for the next step. Stop: another script has started

u32 unpack_command(u32 from, u32 to) {                  // what is missing at the end counts as 0
    for (u32 i = 0; i < 4; ++i) w8(to + i, r8(from + i));
    const u32 count = r8(to + 2), least = r8(CommandWords + r8(to + 3)); if (!least) return 0;
    for (u32 i = 0; i < count; ++i) w32(to + 4 + i * 4, r32(from + 4 + i * 4));
    for (u32 i = count; i < least; ++i) w32(to + 4 + i * 4, 0);
    return 0;
}

void move_bone(u32 skeleton, u32 a) {                   // at once, or in some steps
    const u32 n = r8(a + 2), steps = r8(a + 3), bone = skeleton + BONES + n * BONE_BYTES, speed = bone + r16(skeleton) * BONE_BYTES;
    for (u32 i = 0; i < 3; ++i) {
        const s32 place = half(a + 10 + i * 2) * 1024, turned = half(a + 4 + i * 2);
        if (!steps) { w32(speed + i * 4, 0); w16(speed + TURNED + i * 2, 0); w32(bone + i * 4, u32(place)); w16(bone + TURNED + i * 2, u32(turned)); continue; }
        w32(speed + i * 4, u32(difference(place, word(bone + i * 4)) / s32(steps)));
        const s32 turn = twelve(turned - half(bone + TURNED + i * 2)); w16(speed + TURNED + i * 2, u32((turn + (turn > 0 ? 6 : turn < 0 ? -6 : 0)) / s32(steps)));
    }
    w8(speed + MOVE_STEPS, steps);
}
void hide_bone(u32 skeleton, u32 n) { const u32 bone = skeleton + BONES + n * BONE_BYTES; w16(bone + BONE_FLAGS, r16(bone + BONE_FLAGS) | NoModel); w16(bone + GROWN, 0x400); }

bool create_bone(u32 body, u32 state, u32 a) {
    const u32 script = r32(state + NOW), skin = script & MadeByScript ? script : script | MadeByScript | 0x8000, file = r32(body + FILE_);
    if (const u32 s = r32(body + SKELETON); s && r32(s + 4) != skin) to::skeleton_free(body);
    const u32 count = u32(s32(s8(script_bone_count(file, script)))); if (!r32(body + SKELETON) && !to::skeleton_create_blank(body, count, count, 0, skin)) return false;
    const u32 s = r32(body + SKELETON), bone = s + BONES + r8(a + 2) * BONE_BYTES, speed = bone + r16(s) * BONE_BYTES; for (u32 i = 0; i < BONE_BYTES; i += 4) w32(speed + i, 0);
    w16(bone + BONE_FLAGS, r16(bone + BONE_FLAGS) & ~u32(NoModel)); w16(bone + BONE_MODEL, r8(a + 3)); w8(bone + FADED, 127); store_vector(bone, {0, 0, 0}); set_turn(bone, {0, 0, 0}); w16(bone + GROWN, 0x400); return true;
}
void fade_bone(u32 skeleton, u32 a) {
    const u32 bone = skeleton + BONES + r8(a + 2) * BONE_BYTES, speed = bone + r16(skeleton) * BONE_BYTES, steps = r16(a + 4); w8(speed + FADE_STEPS, steps);
    if (!steps) { w8(bone + FADED, r8(a + 6)); w8(speed + FADED, 0); return; }
    const s32 hundredths = (s32(r16(a + 6)) - byte(bone + FADED)) * 100 / s32(steps); w8(speed + FADED, u32((hundredths + (hundredths > 0 ? 50 : -50)) / 100));
}
void grow_bone(u32 skeleton, u32 a) {
    const u32 bone = skeleton + BONES + r8(a + 2) * BONE_BYTES, speed = bone + r16(skeleton) * BONE_BYTES, steps = r16(a + 4);
    if (!steps) { w16(speed + GROWN, 0); w16(bone + GROWN, r16(a + 6)); } else w16(speed + GROWN, u32(quotient(s32(r16(a + 6)) - half(bone + GROWN), s32(steps) - 1)));
    w8(speed + GROW_STEPS, steps);
}
void spawn_piece(u32 e, u32 body, u32 a) {
    const u32 model = r32(Spawning); w32(model + 0x3c, r32(r32(body + FILE_) + 8)); w32(model + 0x40, r8(a + 15) | 0x4100000);
    s32 x, y; math::rotate_2d(half(body + HEADING), half(a + 8), half(a + 10), x, y); const Vector p = units(body); x = p.x - x; y = p.y - y; const s32 z = p.z + half(a + 12), bone = byte(a + 14);
    const u32 made = bone == -1 ? to::spawn_entity_units(u32(x), u32(y), u32(z), 4, 10) : to::spawn_owned_units(u32(x), u32(y), u32(z), 4, 10, e); if (!made) return;
    const u32 to = r32(made + BODY); w32(to + TINT_WANTED, r32(body + TINT_WANTED)); w32(to + TINT, r32(body + TINT_WANTED));
    if (bone == -1) w16(to + HEADING, r16(body + HEADING)); else { for (u32 i = 0; i < 6; i += 2) w16(to + ROLL + i, r16(a + 2 + i)); w16(to + ON_BONE, u32(bone + 1)); }
}

void hold_player() {                                    // for a cutscene
    const u32 player = r32(Player), state = r32(player + SCRIPT), body = r32(player + BODY);
    w32(state + WANTED, Idle); if (r8(body + ACTION) != 0x21) w8(body + ACTION, 0); w8(body + STEP, 0); if (!script_is(r32(state + NOW), Dies)) set_script(r32(Player), 1, 1, 4);
    if (!(r32(Scene + SCENE_FLAGS) & (Fresh | PlayerMoves))) clear_bits(r32(Player), 0x20);
    choose(r32(Player), Drawn, !(r32(Scene + SCENE_FLAGS) & PlayerDrawn));
}
void aim_camera(u32 e, u32 body, u32 a) {               // from and to are measured from the body, along its heading
    if (const s32 size = half(body + SCALE); size != 0x400) for (u32 i = 8; i < 20; i += 2) w16(a + i, u32(times(half(body + SCALE), half(a + i)) >> 10));     // the script itself is changed, and again each time. As the original
    auto place = [&](u32 b) -> Vector {
        const s32 x = half(b), y = half(b + 2), far = flat_length(x, y); const u32 way = u32(direction(x, y) + half(body + HEADING));
        return {s32(plus(r32(body), u32(times(sine(way) * 4, far) >> 4))), s32(plus(r32(body + 4), u32(times(cosine(way) * 4, far) >> 4))), s32(plus(r32(body + 8), u32(half(b + 4) * 1024)))};
    };
    const Vector from = place(a + 8), to = place(a + 14);
    if (r16(a + 4)) {
        w16(Scene + SCENE_ZOOM, r16(Scene + SCENE_ZOOM_END)); w16(Scene + SCENE_ZOOM_END, r8(a + 2));
        store_vector(Scene + SCENE_AT, load_vector(Scene + SCENE_AT_END)); store_vector(Scene + SCENE_AT_END, from); store_vector(Scene + SCENE_TO, load_vector(Scene + SCENE_TO_END)); store_vector(Scene + SCENE_TO_END, to);
        w16(Scene + SCENE_LEFT, r16(a + 4)); w16(Scene + SCENE_STEPS, r16(a + 4)); return;
    }
    const u32 control = r32(r32(Player) + CONTROL); w32(Scene + SCENE_FLAGS, (r32(Scene + SCENE_FLAGS) & ~u32(Held)) | Fresh); w32(Scene, e); w8(Scene + SCENE_FADE, 0);
    if (!(r32(Scene + SCENE_FLAGS) & Running)) {
        to::camera_copy_state(Scene + SCENE_CAMERA, control + 0x1c);
        if (const u32 text = to::text_find_entry(r32(Subtitle)); byte(text + 2) != 25 && !r32(SubtitleOn) && r8(GameMode) != 2) { w32(BoxState, 2); w32(BoxSteps, 0); }
    }
    for (u32 i : {SCENE_AT, SCENE_AT_END}) store_vector(Scene + i, from);
    for (u32 i : {SCENE_TO, SCENE_TO_END}) store_vector(Scene + i, to);
    w16(Scene + SCENE_ZOOM, r8(a + 2)); w16(Scene + SCENE_ZOOM_END, r8(a + 2)); w16(Scene + SCENE_STEPS, 0); set_bits(Scene + SCENE_FLAGS, Running); w16(Scene + SCENE_LEFT, u32(-999));
    hold_player();
    call(camera_mode, 5, Scene + SCENE_AT, 0, Scene + SCENE_TO, 1, r16(Scene + SCENE_ZOOM)); guest(camera_snap); to::entities_spawn_near_now();
}
void script_sound(u32 e, u32 a) {
    const u32 kind = r16(a + 2) >> 8, volume = r8(a + 2), which = r16(a + 6);
    if ((kind & 3) == 1) to::stream_command(0x81, which, volume, 0x20);
    else if ((kind & 3) == 2) to::play_music_from_bank(r32(r32(Textures) + 8), which - 1, volume, r8(a + 4), 1);
    else if ((kind & 3) == 3) return;
    else if (kind & 4) to::sfx_stop_on_entity(e, 0x10, which);
    else {
        const u32 near = r16(a + 8), far = r16(a + 10), voice = sound(which, e, s32(volume), near ? near * 8 : 0x2000, far ? far * 8 : 0x8000);
        if (voice && byte(a + 5) >= 0) w8(Voices + voice * 0x28 + 9, r8(a + 5));
    }
}
After run_command(u32 a, u32& at_, u32 e, u32 body, u32 state) {
    Block room(0x90); unpack_command(a, room); const u32 fn = r32(Commands + r8(room + 3) * 4); const s32 result = fn ? s8(guest(fn, e, room)) : 0;
    if (result == 1) return Stop;
    at_ = result == 2 ? find_script(r32(body + FILE_), r32(state + NOW)) : result == 3 ? r32(state + AT) : at_ + 4 + r8(a + 2) * 4u;
    return GoOn;
}
After run_op(u32 op, u32 a, u32& at_, u32 e, u32 body, u32 state) {
    const u32 skeleton = r32(body + SKELETON);
    switch (op) {
    case OpWait: w32(state + WAIT, u32(r16(a + 2)) - 1); at_ += 4; return Leave;
    case OpFrames: {
        const u32 was = r32(state + ANIM); w32(state + ANIM_BEFORE, was); w32(state + FRAME, r16(a + 2)); w32(state + FIRST, r16(a + 2)); w32(state + LAST, r16(a + 4)); w32(state + ANIM, r16(a + 6));
        if (was != r16(a + 6)) w32(state + BLEND_LEFT, 0x400);
        if (!skeleton) set_frame(body, r32(state + ANIM), word(state + FRAME));
        at_ += 8; break; }
    case OpMoveBone: if (!skeleton) return GoOn; move_bone(skeleton, a); at_ += 16; break;
    case OpCommand: return run_command(a, at_, e, body, state);
    case OpBone: if (!create_bone(body, state, a)) return Stop; at_ += 4; break;
    case OpFade: if (!skeleton) return GoOn; fade_bone(skeleton, a); at_ += 8; break;
    case OpSpawn: spawn_piece(e, body, a); at_ += 16; break;
    case OpGrow: if (!skeleton) return GoOn; grow_bone(skeleton, a); at_ += 8; break;
    case OpHide: if (skeleton) hide_bone(skeleton, r8(a + 2)); at_ += 4; break;
    case OpLink: if (r8(a + 3) & 1 && skeleton) link_bone(skeleton, r8(a + 2), r8(a + 3)); at_ += 4; break;
    case OpModelSize: { const s32 size = half(body + SCALE) ? half(body + SCALE) : 0x400; for (u32 i = 0; i < 4; ++i) w16(body + MODEL_CENTRE + i * 2, u32(times(half(a + 4 + i * 2), size) >> 10)); at_ += 12; break; }
    case OpCamera: aim_camera(e, body, a); at_ += 20; break;
    case OpNothing: at_ += 12; break;
    case OpTexture: to::object_swap_texture(e, r16(a + 2), r16(a + 4), r16(a + 6), 1); at_ += 8; break;
    case OpScreenFade: w8(Scene + SCENE_FADE, r8(a + 2)); w8(Scene + SCENE_FADE_BY, u32(quotient(r8(a + 3) - r8(a + 2), r16(a + 4) - 1))); w8(Scene + SCENE_FADE_END, r8(a + 3)); w16(Scene + SCENE_FADE_STEPS, r16(a + 4)); at_ += 8; break;
    case OpSound: script_sound(e, a); at_ += 12; break;
    case OpHideMany: if (skeleton) for (u32 i = 0, count = r8(a + 2); i < count; ++i) hide_bone(skeleton, r8(a + 3 + i)); at_ += r8(a + 1); break;
    case OpIdle: set_script(e, 1, 0, 4); return Stop;
    }
    return GoOn;
}

void skip_to_label(u32 e, s32 label, bool with_pieces) {               // as if the script had come this far: what stays is done at once, waits and sounds are left out
    const u32 state = r32(e + SCRIPT), body = r32(e + BODY); u32 at_ = r32(state + AT); s32 met = 0;
    for (;;) {
        const u32 a = r32(r32(body + FILE_) + 4) + at_, op = r8(a), size = r8(a + 1);
        if (op == OpEnd) return set_bits(e, Finished);
        const u32 was = at_;
        if (op == OpCommand) { at_ += size; if (r8(a + 3) == 31 && ++met >= label) { w32(state + WAIT, 0); w32(state + AT, at_); return; } }
        else if (op == OpWait || op == OpCamera || op == OpSound || (op == OpSpawn && !with_pieces)) at_ += size;
        else {
            if (op == OpMoveBone) w8(a + 3, 0);         // no steps: in the file, so from now on it always jumps there. As the original
            run_op(op, a, at_, e, body, state);
        }
        if (at_ == was) return;                         // bad data: the original would try for ever
    }
}
void start_queued(u32 e) { if (r32(r32(e + SCRIPT) + NOW) != r32(r32(e + SCRIPT) + WANTED)) set_script(e, 1, 1, 4); }
void force_idle(u32 e) { const u32 s = r32(e + SCRIPT); w32(s + BEFORE, Idle); w32(s + WANTED, Idle); w32(s + BLEND_LEFT, 0); w32(s + BLEND_STEPS, 4); set_script(e, 1, 0, 4); }
void nothing() {}

// ---- The commands of the scripts, by their number. They get the entity and the unpacked command.
enum Result : u32 { Next = 0, Wait = 1, FromStart = 2, FromState = 3 };        // Wait also ends the script's step after another script has started
u32 value(u32 c, u32 n) { return r32(c + 4 + n * 4); }
Result go_to(u32 e, u32 script, u32 blend = 0, u32 steps = 4) { w32(r32(e + SCRIPT) + WANTED, script); set_script(e, 1, blend, steps); return Wait; }
bool in_scene(u32 e) { return r32(Scene) == e; }
void scene_waits(u32 e, bool on) { const s32 steps = half(Scene + SCENE_LEFT); if ((on ? steps > 0 : steps >= 0) && in_scene(e)) choose(Scene + SCENE_FLAGS, Held, on); }

Result goto_script(u32 e, u32 c) { if (value(c, 0) != 0x4000000) w32(r32(e + SCRIPT) + WANTED, value(c, 0)); set_script(e, 1, 0, 4); return Wait; }
Result goto_script_blend(u32 e, u32 c) {
    const u32 state = r32(e + SCRIPT), steps = value(c, 1); w32(state + WANTED, value(c, 0)); if (s32(steps) > 0) w32(state + BLEND_LEFT, 0x400); set_script(e, 1, 1, s32(steps) > 0 ? steps : 4); return Wait;
}
Result blend_to_script(u32 e, u32 c) {                  // not while the button is held: then the script starts again
    if (r32(PadHeld) & 0x10) return go_to(e, r32(r32(e + SCRIPT) + NOW));
    return goto_script_blend(e, c);
}
Result random_script(u32 e, u32 c) {                    // pairs of a script and a number: the last one whose number came out higher than the one before it
    u32 count = 0; while (count < 5 && value(c, count * 2)) ++count;
    if (!count) return Wait;
    u32 chosen = 0; s32 before = 0; for (u32 i = 0; i < count; ++i) { const s32 drawn = chance(s32(value(c, i * 2 + 1))); if (i && before < drawn) chosen = i; before = drawn; }
    return go_to(e, value(c, chosen * 2));
}
Result repeat_step(u32 e, u32 c) { const u32 state = r32(e + SCRIPT); w32(state + AT, r32(state + AT) - 4 - r8(c + 2) * 4u); w32(state + FRAME, r32(state + FRAME) - 1); return Wait; }
Result end_step(u32, u32) { return Wait; }
Result no_command(u32, u32) { return Next; }            // two of these. One is the label that skip_to_label counts
Result crouch(u32 e, u32) {                             // stays in the frame, and half as high, while the button is held
    const u32 body = r32(e + BODY), state = r32(e + SCRIPT); const bool held = r32(PadHeld) & 4; choose(body + SIZE, 2, held); const s32 radius = half(body + SIZE) >> 2;
    w16(body + CENTRE, u32(held ? radius / 2 : radius)); if (!held) return Next;
    w32(state + FRAME, r32(state + FRAME) - 1); return Wait;
}
Result jump_takeoff(u32 e, u32) {
    const u32 body = r32(e + BODY), state = r32(e + SCRIPT), now = r32(state + NOW); if (r8(body + ACTION) == 0x29 || (now != 0x400000b && now != 0x400000e)) return Next;
    const bool stands = now == 0x400000b, high = !stands || r32(PadHeld) & 1; if (stands) w32(state + WANTED, high ? 0x400000d : 0x400000c);
    w8(body + ACTION, 0x29); w32(body + SPEED + 8, r32(JumpSpeeds + r8(e + KIND) * 4)); w8(r32(e + CONTROL) + 0xa3, high ? 15 : 0); if (stands) set_script(e, 1, 0, 4);
    return Next;
}
Result pick_climb(u32 e, u32) {
    const u32 body = r32(e + BODY), state = r32(e + SCRIPT), now = r32(state + NOW), action = r8(body + ACTION); const bool between = now - 0x4000049 < 2, hangs = now == 0x4000040;
    const u32 next = action == 10 ? (between ? 0x4000060 : 0x400004a) : action == 11 ? (between ? 0x4000049 : 0x4000061) : action == 0x33 ? (hangs ? 0x4000040 : 0x4000041) : action == 0x34 ? (hangs ? 0x4000044 : 0x400005e) : 0;
    if (next) w32(state + WANTED, next);
    set_script(e, 1, 0, 4); return Wait;
}
Result combo_next(u32 e, u32) {                         // the step counts the presses of the attack button
    const u32 body = r32(e + BODY), wanted = r32(e + SCRIPT) + WANTED, step = r8(body + STEP); auto over = [&](u32 script) { w32(wanted, script); w8(body + ACTION, 0); w8(body + STEP, 0); };
    switch (r8(body + ACTION)) {
    case 0: w32(wanted, Idle); break;
    case 5: if (step > 5) { w32(wanted, 0x4000019); w8(body + ACTION, 6); } else over(0x400001c); break;
    case 6: if (step > 6) { w32(wanted, 0x400001a); w8(body + ACTION, 7); } else over(0x400001d); break;
    case 7: over(Idle); break;
    case 0x15: over(step == 0x15 ? 0x4000018u : Idle); break;
    }
    set_script(e, 1, 1, 4); return Wait;
}
Result swim_push(u32 e, u32 c) {                        // along the heading and the pitch
    const u32 body = r32(e + BODY); if (r8(body + ACTION) == 24) return Next;
    const s32 push = word(c + 4), up = s16(sine(r16(body + PITCH)) * 4), steep = s16(magnitude(up)); s32 x = sine(r16(body + HEADING)) * 4, y = cosine(r16(body + HEADING)) * 4; w8(body + STEP, 2);
    x = s16(x - (s16(x) * steep >> 14)); y = s16(y - (s16(y) * steep >> 14));
    w32(body + SPEED, r32(body + SPEED) - u32(times(push, x) >> 4)); w32(body + SPEED + 4, r32(body + SPEED + 4) - u32(times(push, y) >> 4)); w32(body + SPEED + 8, r32(body + SPEED + 8) + u32(times(push, up) >> 4)); return Next;
}
Result set_combat_flags(u32 e, u32 c) {
    const u32 body = r32(e + BODY); choose(e, 0x4000000, value(c, 0)); choose(e, 0x2000, value(c, 1)); choose(e, 0x10000, value(c, 2));
    w16(body + DAMAGE, value(c, 3)); if (half(body + DAMAGE) == 555) set_bits(e + FLAGS2, 0x100);
    w32(r32(e + SCRIPT) + WHEN_HIT, value(c, 4)); const bool can_be_hit = value(c, 5) == 1; choose(e + FLAGS2, CanBeHit, can_be_hit); if (can_be_hit) w16(e + LISTED, r16(e + LISTED) | 0x40);
    if (value(c, 6)) w8(body + STEP, value(c, 6));
    choose(e + FLAGS2, FacesCamera, value(c, 7) == 1); if (value(c, 8)) w16(e + LISTED, r16(e + LISTED) & 0xffbf);
    choose(e, 2, value(c, 9) != 1); if (r8(c + 2) > 10 && value(c, 10) == 1) set_bits(e + FLAGS2, 0x2000000);      // the original reads this one even if the command has fewer: whatever was on the stack
    relink(e); return Next;
}
Result melee_strike(u32 e, u32 c) {
    if (r8(e + SIDE) != 1) { if (to::melee_hit_scan(e, 2) & 0xff && r16(r32(e + MIND) + 0x84) & 0x80 && byte(HurtFlash) < 1) w8(HurtFlash, 15); return Next; }
    w16(r32(e + BODY) + DAMAGE, value(c, 0)); if (!(to::melee_hit_scan(e, 1) & 0xff) && value(c, 1) != 1) return Next;
    sound(math::gameplay_random() & 1 ? 461 : 460, r32(Player), 255); if (Vector p; marker_at(e, 0x6000002, p, 8)) effect(p, HitFlash);
    return Next;
}
Result fire_missile(u32 e, u32 c) {                     // the hero's shot. It flies to the first thing on a line twice as long as the arm
    const u32 body = r32(e + BODY); Vector hand; if (!marker_at(e, value(c, 0), hand, 8)) return Next;
    Block from(16), to(16), hit(16); const Vector me = load_vector(body); store_vector(from, {me.x, me.y, hand.z}); store_vector(to, {s32(u32(hand.x) * 2 - u32(me.x)), s32(u32(hand.y) * 2 - u32(me.y)), hand.z});
    const bool blocked = to::line_of_sight(from, to, hit) != 0; if (blocked) hand = load_vector(hit);
    const u32 shot = r32(WeaponShots + r32(Weapon) * 4) & 0xff; const s32 count = r8(e + KIND) == Mole ? 3 : 1;
    for (s32 i = 0; i < count; ++i) if (const u32 made = to::spawn_owned_entity(u32(hand.x), u32(hand.y), u32(hand.z), 4, shot, e)) {
        const u32 b = r32(made + BODY); if (r8(e + KIND) == Mole) w16(b + HEALTH, u32(i));
        copy_angles(b, body); w16(b + ON_BONE, blocked ? 0xffff : 0);
    }
    return Next;
}
Result enemy_fire_missile(u32 e, u32 c) {
    const u32 body = r32(e + BODY); Vector p; if (!marker_at(e, value(c, 0), p, 0)) return Next;
    static constexpr u8 shots[][2] = {{0, 24}, {8, 28}, {13, 29}, {17, 31}, {18, 61}, {20, 65}, {24, 69}, {27, 76}, {40, 91}, {41, 92}, {53, 20}, {57, 20}};                 // by the kind of enemy
    u32 shot = 0; for (const auto& [kind, its] : shots) if (r8(e + KIND) == kind) shot = its;
    Block place(16); store_vector(place, p); if (const u32 made = to::spawn_owned_at_joint(place, 4, shot, e)) { to::copy_actor_light(made, body); copy_angles(r32(made + BODY), body); }
    return Next;
}
Result action_activate(u32 e, u32) {                    // what the hero does at a place for him: Mole's digging is over at once, Vinny lays his charge
    const u32 place = r32(r32(r32(Player) + CONTROL) + 0x7c); if (!place) return Next;
    if (r8(e + KIND) == Mole) to::entity_fire_links(place);
    else if (r8(e + KIND) == Vinny) if (Vector p; marker_at(e, 0x6000016, p, 0)) { Block at_(16); store_vector(at_, p); to::spawn_owned_at_joint(at_, 4, 11, place); }
    return Next;
}

Result wait_until_hit(u32 e, u32 c) {
    const u32 body = r32(e + BODY);
    if (!(r32(e) & 8)) {                                // the first time: becomes something that can be hit
        const bool only_hit = value(c, 0) == 1; set_bits(e, 0x40800b); set_bits(e + FLAGS2, only_hit ? 0x80000 : 0x1080000); w16(e + LISTED, r16(e + LISTED) | (only_hit ? 0x28 : 8)); relink(e);
        Vector p; u32 size; if (find_marker(e, 0x7008003, 9, p, size)) { w32(body + SIZE, (r32(body + SIZE) & 0xffff0003) | (size & 0x3fff) << 2); w16(body + CENTRE, size); }
    }
    if (!r32(body + HIT_WITH)) return Wait;
    w32(body + HIT_WITH, 0); w16(e + LISTED, r16(e + LISTED) & 0xffb7); relink(e); return Next;
}
u32 puff(u32 e) { return r32(e + FLAGS2) & StaysBelowSurface ? PuffInWater : r32(e) & MovesFreely ? PuffInAir : Puff; }
Result break_apart(u32 e, u32 c) {                      // into up to eight pieces
    const u32 body = r32(e + BODY);
    if (const u32 made = to::spawn_entity_like(body, 4, 0)) {
        const u32 b = r32(made + BODY), pieces = r32(made + SCRATCH); w16(b + HEADING, r16(body + HEADING)); w32(b + TINT, r32(body + TINT)); w32(b + TINT_WANTED, r32(body + TINT_WANTED));
        for (u32 i = 0; i < 8; ++i) w32(pieces + i * 4, value(c, i));
        u32 count = 0; while (count < 8 && value(c, count)) ++count;
        w16(b + DAMAGE, count); w32(b + SIZE, (r32(b + SIZE) & 0xffff0003) | (value(c, 8) == 1 ? 0x194 : 0x190)); w32(b + FILE_, r32(body + FILE_)); w16(b + PART, r16(body + PART)); set_bits(e, Finished);
    }
    effect(load_vector(body), puff(e)); return Next;
}
Result fade_out_die(u32 e, u32 c) {
    const u32 body = r32(e + BODY), state = r32(e + SCRIPT); const bool hero = r8(e + SIDE) == 1;
    if (hero && r32(state + NOW) == 0x4000017 && r8(e + KIND) < 6) {       // caught by a guard: back at the checkpoint with the health of before
        const u32 health = r16(HealthSeen); w32(CaughtSwitch, 0); go_to(e, Idle); to::restart_at_checkpoint(1); w16(HealthSeen, health); w16(Health, health); return FromStart;
    }
    if (!hero && value(c, 1) && r16(body + OPACITY) == 255) {
        w32(c + 8, 0); set_bits(e + FLAGS2, 0x1020000); set_bits(e, Off); w16(e + LISTED, r16(e + LISTED) & 0xfff7); relink(e); effect(load_vector(body), puff(e));
    }
    add_half(body + OPACITY, -8); const bool gone = r16(body + OPACITY) < 9;
    if (!hero) { if (gone || value(c, 0) == 1) set_bits(e, Finished); return Wait; }
    if (!gone) return Wait;
    go_to(e, Idle); to::restart_at_checkpoint(1); return FromStart;
}

u32 trigger(u32 e) { return r32(e + TRIGGER); }          // +0x36 how often its message came, +0x38 bit 1: it came
bool take_message(u32 t) { const bool came = r32(t + 0x38) & 1; clear_bits(t + 0x38, 1); return came; }
Result until_no_message(u32 e, u32) { return trigger(e) && take_message(trigger(e)) ? Wait : Next; }
Result until_message(u32 e, u32 c) {
    const u32 t = trigger(e), body = r32(e + BODY); if (!t) return Next;
    if (value(c, 0) == 1) { if (distance(player_body(), body) >= 350) w8(body + STEP, 0x31); else if (r8(body + STEP) == 0x31) { w8(body + STEP, 0x32); guest(show_message, TooFarMessage); } }
    if (!(r32(t + 0x38) & 1)) { scene_waits(e, true); return Wait; }
    w8(t + 0x36, r8(t + 0x36) + 1u); clear_bits(t + 0x38, 1); if (r32(e + CLASS) >> 16 == 0xc04 && r16(t + 0x1c)) w16(Counters + u32(half(t + 0x1c)) * 8 + 0xdc, u32(byte(t + 0x36)));
    scene_waits(e, false); return Next;
}
Result until_speech_ends(u32 e, u32) { const bool busy = r8(SpeechBusy) != 0; scene_waits(e, busy); return busy ? Wait : Next; }
Result until_milo_far(u32 e, u32 c) { return distance(player_body(), r32(e + BODY)) <= times(s32(value(c, 0)), 10) ? Wait : Next; }
Result until_ridden(u32 e, u32) {
    const u32 t = trigger(e); if (r32(player_body() + STANDS_ON) != e) return Wait;
    to::entity_fire_links(e); w8(t + 0x36, r8(t + 0x36) + 1u); return Next;
}
Result trigger_if_ridden(u32 e, u32) { if (r32(player_body() + STANDS_ON) != e) return Next; to::entity_fire_links(e); return Wait; }
Result resume_at_label(u32 e, u32 c) {                  // as many labels on as messages came
    const u32 t = trigger(e); if (!t || !r8(t + 0x36)) return Next;
    skip_to_label(e, byte(t + 0x36), value(c, 0) == 1); return FromState;
}
Result fire_targets(u32 e, u32 c) { guest(value(c, 0) - 1 < 4 ? fire_one_link : fire_links, e, value(c, 0)); return Next; }

// Doors. The trigger: +0x1a and +0x1c how near opens and keeps open, +0x1e opens without a message, +0x20 who counts: 0 the hero, 1 other characters, 2 both, 3 only Mole and Audrey; +0x22 1 = says nothing
s32 door_distance(u32 e, u32 t, bool closing) {
    const s32 who = half(t + 0x20), hero = distance(player_body(), r32(e + BODY)); auto others = [&] { return s32(to::nearest_character_distance(e)); };
    if (who == 0) return hero;
    if (who == 1) return others();
    if (who == 2) return others() < hero ? others() : hero;
    if (who == 3) return closing || 6 >> (r8(r32(Player) + KIND) & 31) & 1 ? hero : 9999;
    return 0;
}
bool door_works(u32 t) { return r32(t + 0x38) & 1 || r16(t + 0x1e); }
Result until_door_opens(u32 e, u32 c) {
    const u32 t = trigger(e), body = r32(e + BODY);
    if (!door_works(t)) { if (half(body + HEALTH) == 20 && r16(t + 0x22) != 1 && distance(player_body(), body) < 350) { w16(body + HEALTH, 0); guest(show_message, TooFarMessage); } return Wait; }
    if (const s32 away = door_distance(e, t, false), near = half(t + 0x1a) * 10; away >= (near ? near : 400)) return Wait;
    if (r32(e) & HasDoor) guest(door_portals, t, 1);
    if (!value(c, 0)) return Next;
    const Vector way = math::minus(load_vector(player_body()), load_vector(body));                         // from the other side another script opens it
    return magnitude(twelve(half(body + HEADING) - direction(way.x, way.y))) < 0x400 ? Next : go_to(e, value(c, 0));
}
Result until_door_clear(u32 e, u32) {
    const u32 t = trigger(e), body = r32(e + BODY); if (!door_works(t)) return Wait;
    const s32 near = door_distance(e, t, true), seen = distance(r32(r32(Camera) + BODY), body), far = half(t + 0x1c) ? half(t + 0x1c) * 10 : 600;
    return far < near && far < seen ? Next : Wait;      // nor may it close in view
}
Result door_goto(u32 e, u32 c) { if (r32(e) & HasDoor) guest(door_portals, trigger(e), 0); return go_to(e, value(c, 0)); }

Result spawn_trigger_item(u32 e, u32) {
    const u32 body = r32(e + BODY), t = trigger(e), made = to::spawn_entity_like(body, 4, 2); if (!made) return Next;
    const u32 b = r32(made + BODY); w16(b + HEADING, r16(body + HEADING)); w16(b + DAMAGE, r16(t + 0x1a));
    if (half(t + 0x12) != -1) store_vector(b, load_vector(r32(to::placement_get_entity(u32(half(t + 0x12))) + 0x24)));
    set_bits(made + FLAGS2, 0x10000); return Next;
}
Result give_item(u32 e, u32) { const u32 item = u32(half(trigger(e) + 0x1a)); w32(ItemName, r32(Items + item * 28)); w32(ItemText, r32(Items + item * 28 + 4)); to::backpack_add_item(item, 1); return Next; }
Result camera_shake(u32 e, u32 c) {
    const u32 control = r32(r32(Player) + CONTROL); w32(control + 0x4c, value(c, 0)); w32(control + 0x50, value(c, 0)); w32(control + 0x54, value(c, 1)); w32(control + 0x58, value(c, 2));
    if (!value(c, 3)) to::rumble_at_position(0, 10, 100, r8(GameMode) == 4 ? 0 : r32(e + BODY));
    return Next;
}
Result save_camera(u32, u32) { to::camera_copy_state(Scene + SCENE_CAMERA, r32(r32(Player) + CONTROL) + 0x1c); to::entities_spawn_near_now(); return Next; }
Result scene_flags(u32, u32 c) { for (u32 i = 0; i < 4; ++i) if ((i < 3 || r8(c + 2) > 3) && value(c, i) == 1) set_bits(Scene + SCENE_FLAGS, 4u << i); return Next; }    // the fourth: see set_combat_flags
Result change_level(u32, u32 c) { w8(LevelState, 6); w8(LevelChange, 1); w8(LevelNext, value(c, 0)); return Next; }
Result set_step_surface(u32 e, u32 c) { const u32 control = r32(e + CONTROL); if (control && (r8(GameMode) == 6 || r8(control + 0xa7) == 7)) w8(control + 0xa9, value(c, 0)); return Next; }
Result set_trails(u32 e, u32 c) { choose(e, Trail1, value(c, 0)); choose(e, Trail2, value(c, 1)); return Next; }
Result set_hand(u32 e, u32 c) { w32(r32(e + CONTROL) + 0x6c, value(c, 0)); return Next; }
Result play_speech(u32, u32 c) { guest(show_message, value(c, 0)); return Next; }
Result stop_stream(u32, u32) { to::stream_command(4, 0, 255, 0x20); return Next; }
Result stop_entity_sounds(u32 e, u32 c) { to::sfx_stop_on_entity(e, value(c, 0) - 1 < 255 ? value(c, 0) : 128, 0xffffffff); return Next; }
Result load_models(u32, u32 c) { for (u32 i = 0; i < r8(c + 2) && value(c, i); i += 2) to::file_load(to::find_file(value(c, i)), 0); return Next; }
Result unload_models(u32, u32 c) {                      // and all that use them
    for (u32 i = 0; i < r8(c + 2) && value(c, i); i += 2) {
        const u32 file = to::find_file(value(c, i));
        for (u32 e = r32(Lists); e;) { const u32 next = r32(e + NEXT_IN_ALL), body = r32(e + BODY); if (body && r32(body + FILE_) == file) to::entity_delete(e); e = next; }
        to::file_unload(file);
    }
    return Next;
}
Result spawn_particles(u32 e, u32 c) {                  // two pairs: which, how many
    const u32 body = r32(e + BODY);
    for (u32 i = 0; i < 4; i += 2) { const u32 which = value(c, i); if (which - 1 < 2) for (s32 n = 0; n < s32(value(c, i + 1)); ++n) to::particle_spawn(0x33 + which, body, u32(half(body + SECTION)), e); }
    return Next;
}
Result water_splash(u32 e, u32 c) {
    const u32 body = r32(e + BODY); if ((!value(c, 1) && !value(c, 2)) || r8(body + WATER) != 1) return Next;
    Vector p; if (!marker_at(e, value(c, 0), p, 8) || magnitude(difference(p.z, word(body + SURFACE))) > 0x5000) return Next;
    p.z = word(body + SURFACE); if (value(c, 1) == 1) effect(p, Splash);
    if (value(c, 2) == 1) { Block place(16); store_vector(place, p); for (int i = 0; i < 10; ++i) to::particle_spawn(15, place, 0xffffffff, 0); }
    return Next;
}
Result start_particles(u32 e, u32 c) {                  // a maker of particles. Its settings, in the order of the command:
    const u32 body = r32(e + BODY), made = to::spawn_entity_like(body, 4, value(c, 24) ? 4 : 3); if (!made) return Next;
    const u32 b = r32(made + BODY), p = r32(made + PARTICLES), file = r32(body + FILE_); w32(b + TINT_WANTED, r32(body + TINT_WANTED)); w32(b + TINT, r32(body + TINT_WANTED));
    if (value(c, 29) == 1) set_bits(made + FLAGS2, FacesCamera);
    w32(b + FILE_, file); w16(b + PART, u32(model_index(file, value(c, 6)))); w32(p + 0x24, 0);
    struct Setting { u8 from, to; }; auto degrees = [&](u32 n) { return u32(times(s32(value(c, n)), 4096) / 360); };
    for (Setting s : {Setting{0, 0x3e}, {1, 0x3f}, {2, 0x40}, {4, 0x45}, {5, 0x46}, {7, 0x41}, {18, 0x3a}, {19, 0x3b}, {20, 0x3c}, {21, 0x3d}, {23, 0x44}, {24, 0x42}, {25, 0x43}}) w8(p + s.to, value(c, s.from));
    for (Setting s : {Setting{6, 0}, {12, 4}, {13, 8}, {15, 0x10}, {16, 0x14}, {17, 0x18}, {22, 0x28}, {26, 0x1c}, {27, 0x20}}) w32(p + s.to, value(c, s.from));
    for (Setting s : {Setting{8, 0x32}, {9, 0x34}, {10, 0x36}, {11, 0x38}}) w16(p + s.to, degrees(s.from));
    w16(p + 0x30, value(c, 3)); w32(p + 12, 0 - value(c, 14)); w32(p + 0x2c, r8(c + 2) < 29 ? 0 : value(c, 28)); return Next;
}

// Sound and splash of a step of the hero, by what is under it. +0xab of his control block: how wet he still is.
void footstep(u32 e, u32 foot, s32 volume) {
    foot &= 0xff; const u32 body = player_body(), control = r32(r32(Player) + CONTROL), ground = r8(control + 0xa7); const bool on_ground = r8(body + GROUND) != 0;
    if (on_ground) w32(StepSurface, ground < 7 ? ground : 7);
    const u32 surface = r8(GameMode) == 14 ? 2 : r32(StepSurface); if (magnitude(difference(word(body + 8), word(body + FLOOR))) >= 0x3c00 && !on_ground) return;
    sound(r32(StepSounds + surface * 8 + foot * 4), r32(Player), volume & 0xff); if (surface != 3 && surface != 7 && !r8(control + 0xab)) return;
    Vector p; if (!marker_at(e, 0x700001d + foot, p, 8)) return;
    Block place(16); store_vector(place, p);
    auto splash = [&](u32 kind) { const u32 s = to::particle_spawn(kind, place, 0xffffffff, 0); if (s) { w32(s + 0x10, r32(body + 8)); } return s; };
    auto lie_flat = [&](u32 s) { w32(s + 0x28, r32(body + ON_FLOOR)); w16(s + 0x2c, r16(body + ON_FLOOR + 4)); };
    const u32 print = r32(StepSplashes + r8(r32(Player) + KIND) * 4);
    if (surface == 3) { const u32 s = splash(12); if (r8(control + 0xab) < 100) w8(control + 0xab, 100); if (s) lie_flat(s); }
    else if (surface == 7) { if (const u32 s = splash(print)) { lie_flat(s); w16(s + 0x46, 30); } }
    else if (r8(control + 0xab) && r8(body + GROUND)) {
        sound(r32(StepSounds + 24 + foot * 4), r32(Player), (r8(control + 0xab) + 0x37) & 0xff);
        if (const u32 s = splash(print)) { lie_flat(s); w16(s + 0x42, r16(s + 0x42) | 0x60); w16(s + 0x46, u32(((r8(control + 0xab) >> 1) + 0x9b) >> 3)); }
    }
}
Result footstep_command(u32 e, u32 c) {                 // left, right, and both at full volume
    const s32 speed = word(player_body() + RUN_SPEED) / 4 + 0x40; if (const u32 which = value(c, 0); which < 4) footstep(e, which & 1, which < 2 ? s16(speed > 255 ? 255 : speed) : 255);
    return Next;
}

// ---- Each step
void update_animated() {                                // all in the list of animated things
    for (u32 e = r32(Lists + 4); e; e = r32(e + NEXT_ANIMATED)) {
        if (r32(e) & Animated) update(e);
        const u32 flags = r32(e), from = flags & TrailsFromFrame ? 0x6000000 : 0x7000000, body = r32(e + BODY); if (flags & JustMade) continue;
        if (flags & Trail1) to::add_trail_segment_fast_stack(e, from | 9, from | 10, u32(byte(body + TRAIL_LENGTH)));
        if (flags & Trail2) to::add_trail_segment_fast_stack(e, from | 11, from | 12, u32(byte(body + TRAIL_LENGTH + 1)));
    }
}
bool place_on_parent(u32 e, u32 body, OnBone& p) {
    const u32 parent = r32(e + PARENT); if (!parent || half(body + ON_BONE) <= 0 || !bone_place(parent, half(body + ON_BONE) - 1, p)) return false;
    store_vector(body, p.place); return true;
}
void attach_to_parent(u32 e) { const u32 body = r32(e + BODY); if (OnBone p; place_on_parent(e, body, p)) w16(body + ROLL, u32(p.pitch)); }
void move_bones(u32 e) {                                // the bones that scripts made: on by their speeds
    const u32 body = r32(e + BODY); if (r32(e + FLAGS2) & FacesCamera) guest(turn_towards, body, r32(r32(Camera) + BODY), body, 0x400);
    const u32 skeleton = r32(body + SKELETON), state = r32(e + SCRIPT); if (!skeleton || !r32(state + WANTED)) return;
    if (r32(e) & JustMade) { w16(body + DAMAGE, 0); w32(state + WHEN_HIT, 0); }
    if (!(r32(skeleton + 4) & MadeByScript)) return attach_to_parent(e);
    const u32 count = r16(skeleton);
    for (u32 n = 0, bone = skeleton + BONES; n < count; ++n, bone += BONE_BYTES) {
        const u32 speed = bone + count * BONE_BYTES; if (byte(speed + MOVE_STEPS) < 1) { store_vector(speed, {0, 0, 0}); set_turn(speed, {0, 0, 0}); }
        w8(speed + MOVE_STEPS, r8(speed + MOVE_STEPS) - 1u); for (u32 i = 0; i < 12; i += 4) w32(bone + i, r32(bone + i) + r32(speed + i));
        for (u32 i = TURNED; i < TURNED + 6; i += 2) add_half(bone + i, half(speed + i));
        w8(speed + GROW_STEPS, r8(speed + GROW_STEPS) - 1u); if (byte(speed + GROW_STEPS) < 1) w16(speed + GROWN, 0); else add_half(bone + GROWN, half(speed + GROWN));
        if (byte(speed + FADE_STEPS) < 1) w8(speed + FADED, 0);
        else { const s32 now = byte(bone + FADED) + byte(speed + FADED); w8(speed + FADE_STEPS, r8(speed + FADE_STEPS) - 1u); w8(bone + FADED, u32(now < 0 ? 0 : now > 127 ? 127 : now)); }
    }
    if (OnBone p; place_on_parent(e, body, p)) w16(body + HEADING, u32(p.heading));
}

// ---- Hooks: the arguments and the result as the console's code passes them
template <class R, class... A, size_t... I> u32 pass(R (*f)(A...), std::index_sequence<I...>) { if constexpr (std::is_void_v<R>) { f(A(input(I))...); return cpu->gpr[2]; } else return u32(f(A(input(I))...)); }
template <auto F> struct Hook;
template <class R, class... A, R (*F)(A...)> struct Hook<F> { static u32 run() { return pass(F, std::index_sequence_for<A...>{}); } };
template <auto F> constexpr Fn hook = Hook<F>::run;

u32 h_run_op(u32 op, u32 a, u32 at_, u32 e, u32 body, u32 state) { u32 now = r32(at_); const After r = run_op(op & 0xff, a, now, e, body, state); w32(at_, now); return u32(r); }
void h_skip_to_label(u32 e, s32 label, u32 with_pieces) { skip_to_label(e, label, u8(with_pieces) != 0); }
void h_start(u32 e, u32 again, u32 blend, u32 steps) { set_script(e, again, blend, steps); }
void h_request(u32 e, u32 again) { set_script(e, again, 1, 4); }
u32 h_marker_on_bone(u32 body, u32 marker, u32 to) { Marker m; if (!marker_on_bone(body, marker, m)) return 0; leave(to, m); return 1; }
u32 h_marker_in_frame(u32 file, u32 marker, u32 state, u32 to) { Marker m; if (!marker_in_frame(file, marker, state, m)) return 0; leave(to, m); return 1; }
u32 h_marker_on_part(u32 body, u32 marker, u32 to) { Marker m; if (!marker_on_part(body, marker, m)) return 0; leave(to, m); return 1; }
u32 h_marker(u32 e, u32 marker, u32 to, u32 flags) { return leave_marker(e, marker, to, flags); }
u32 h_marker_turned(u32 e, u32 marker, u32 to, u32 flags) { return leave_marker(e, marker, to, flags | 1); }            // the original moves its stack to the fast memory for this
void h_bone_place(u32 e, u32 to, s32 bone) { OnBone p; if (!bone_place(e, bone, p)) return; store_vector(to, p.place); w16(to + 12, u32(p.pitch)); w16(to + 14, 0); w16(to + 16, u32(p.heading)); }
}

// ---- What other parts may call
u32 find_animation(u32 file, u32 number, s32 distance, u32 variant) {
    const u32 data = loaded_data(file), t = data ? table(data, ANIMS) : 0; if (!t || number >= r32(t)) return 0;
    u32 a = t + 4 + number * ANIM_BYTES; s32 other = 0; if (variant) if (const s32 skin = skin_index(file, variant | 0x3000000); skin >= 0) other = skin - r8(a + SKIN);
    while (r16(a + FAR_FROM) && r16(a + FAR_FROM) < distance) a = t + 4 + r16(a + FAR_ANIM) * ANIM_BYTES;      // a simpler one for far away
    w8(a + SKIN_CHOSEN, u32(r8(a + SKIN) + other)); return a;
}
u32 find_script(u32 file, u32 id) {
    const u32 data = loaded_data(file); if (!data) return 0;
    const u32 t = table(data, SCRIPTS); const s32 n = script_index(t, id); if (id >> 24 == 4 && n < 0) return 0;
    const u32 place = script_entry(t, n) + SCRIPT_PLACE; return place + r32(place) - data;
}
s32 model_index(u32 file, u32 id) {
    const u32 data = loaded_data(file); if (!data) return -1;
    const u32 t = table(data, MODELS); return place_in(r16(data + MODEL_COUNT), [&](u32 n) { return t + n * MODEL_BYTES; }, id);
}
bool script_is(u32 script, u32 kind) { return script >> 24 == 4 && r8(Classes + (script & 0xffffff)) == kind; }

bool find_marker(u32 e, u32 marker, u32 flags, Vector& out, u32& word_) {
    const u32 body = r32(e + BODY), file = r32(body + FILE_), state = r32(e + SCRIPT); Marker m{0, 0, 0, 0}; Vector p{0, 0, 0}; bool found = false;
    if (loaded_data(file)) found = !state || flags & 2 ? marker_on_part(body, marker, m) : marker >> 24 == 7 ? marker_on_bone(body, marker, m) : marker_in_frame(file, marker, state, m);
    if (found) {
        if (flags & 1) load_unit(math::rotation_zxy({s16(-half(body + PITCH)), s16(-half(body + ROLL)), s16(-half(body + HEADING))}));
        auto sized = [&](s16 v, u32 axis) { return s16(times(v, half(body + SCALE + axis * 2)) >> 10); };
        p = through(sized(m.x, 0), sized(m.y, 1), sized(m.z, 2), {0, 0, 0});
    }
    word_ = found ? m.word : 0; const Vector fine{s32(plus(r32(body), u32(left(p.x, 10)))), s32(plus(r32(body + 4), u32(left(p.y, 10)))), s32(plus(r32(body + 8), u32(left(p.z, 10))))};
    out = flags & 8 ? fine : Vector{fine.x >> 10, fine.y >> 10, fine.z >> 10}; return found;
}

void set_script(u32 e, u32 again, u32 blend, u32 steps) {
    const u32 state = r32(e + SCRIPT), body = r32(e + BODY), now = r32(state + NOW), wanted = r32(state + WANTED), kind = r8(Classes + (now & 0xffffff)), next = r8(Classes + (wanted & 0xffffff));
    w32(state + BLEND_STEPS, steps); auto end_action = [&] { w8(body + ACTION, 0); w8(body + STEP, 0); };
    if (kind == Hurts) end_action();
    if (next == Dies && r8(body + ACTION) != 0x21) { end_action(); set_bits(e, 0x8001); }
    if (!again && (kind == Hurts || kind == Dies || kind == Fixed || (kind == next ? now == wanted : next < kind))) return;       // the higher kind matters more
    if (!script_is(now, Swings) && r8(body + ACTION) == 0x29) w8(body + ACTION, 0);
    w32(body + HIT_WITH, 0); const u32 place = find_script(r32(body + FILE_), wanted); if (!place) { if (now <= 0x7800000) w32(state + WANTED, now); return; }
    w32(state + AT, place); w32(state + WAIT, 0); w32(state + BEFORE, now); w32(state + NOW, wanted); update(e);
    if (!blend) { w32(state + BEFORE, r32(state + NOW)); w32(state + ANIM_BEFORE, r32(state + ANIM)); }
}

void update(u32 e) {
    if (r32(e) & Finished) return;
    const u32 state = r32(e + SCRIPT), body = r32(e + BODY); if (script_is(r32(state + NOW), Dies) && r8(body + WATER) == 2) { clear_bits(e, Falls); w16(body + FALL, 0x366); }
    if (!r32(state + WANTED)) {                         // no script: the animation goes round
        set_frame(body, r32(state + ANIM), word(state + FRAME)); w32(state + FRAME, r32(state + FRAME) + 1);
        if (r16(find_animation(r32(body + FILE_), r32(state + ANIM), 0, 0) + FRAME_COUNT) <= r32(state + FRAME)) w32(state + FRAME, 0);
        return;
    }
    if (r32(state + NOW) != r32(state + WANTED)) set_script(e, 0, 1, 4);
    if (r32(state + ANIM_BEFORE) != r32(state + ANIM)) {
        const s32 step = quotient(0x400, word(state + BLEND_STEPS));
        if (step < word(state + BLEND_LEFT)) {
            w32(state + BLEND_LEFT, r32(state + BLEND_LEFT) - u32(step));
            return set_blend(body, r32(state + ANIM_BEFORE), word(state + FRAME_BEFORE), r32(state + ANIM), word(state + FRAME), word(state + BLEND_LEFT));
        }
        w32(state + BLEND_LEFT, 0); w32(state + BLEND_STEPS, 4); w32(state + ANIM_BEFORE, r32(state + ANIM));
    }
    if (r32(state + FRAME) <= r32(state + LAST)) {
        if (r32(body + SKELETON)) set_frame(body, r32(state + ANIM), word(state + FRAME));
        w32(state + FRAME_BEFORE, r32(state + FRAME)); w32(state + FRAME, r32(state + FRAME) + 1);
    }
    if (word(state + WAIT) > 0) { w32(state + WAIT, r32(state + WAIT) - 1); return; }
    for (u32 at_ = r32(state + AT);;) {
        const u32 data = loaded_data(r32(body + FILE_)); if (!data) return;
        const u32 a = data + at_, op = r8(a), was = at_;
        if (op == OpEnd) { if (r8(e + SIDE) == 4 && (r8(e + KIND) == 10 || r8(e + KIND) == 12)) return set_bits(e, Finished); w32(state + AT, at_); return; }
        const After next = run_op(op, a, at_, e, body, state); if (next == Leave) { w32(state + AT, at_); return; }
        if (next == Stop || (at_ == was && op != OpCommand)) return;       // an instruction that cannot be done: the original would try for ever
    }
}
}

const anim::FineBone* anim::fine_bone(u32 bone) {
    const auto i = anim::fine_bones.find(bone); if (i == anim::fine_bones.end()) return nullptr;
    const anim::FineBone& f = i->second; const math::Angles t = math::load_angles(bone + anim::TURNED); const math::Vector v = math::load_vector(bone);
    return t.x == f.turned[0] && t.y == f.turned[1] && t.z == f.turned[2] && v.x == f.at[0] && v.y == f.at[1] && v.z == f.at[2] ? &f : nullptr;
}
void add_animation() {
    using namespace anim;
    auto on = [](const char* name, u32 usa, u32 eu, Fn fn) { add("animation", name, at(usa, eu), fn); };
    on("force_idle_animation", 0x80039d68, 0x80039fb0, hook<force_idle>);
    on("stub_39db0", 0x80039db0, 0x80039ff8, hook<nothing>);
    on("start_queued_animation", 0x80039dc0, 0x8003a008, hook<start_queued>);
    on("request_animation", 0x80039e00, 0x8003a048, hook<h_request>);
    on("set_animation_script", 0x80039e24, 0x8003a06c, hook<h_start>);
    on("update_animation", 0x80039fd8, 0x8003a220, hook<update>);
    on("unpack_script_command", 0x8003a298, 0x8003a4e0, hook<unpack_command>);
    on("run_script_opcode", 0x8003a378, 0x8003a5c0, hook<h_run_op>);
    on("cmd_blend_to_script", 0x8003b59c, 0x8003b7e4, hook<blend_to_script>);
    on("cmd_stop_stream", 0x8003b628, 0x8003b870, hook<stop_stream>);
    on("cmd_pick_climb_transition", 0x8003b654, 0x8003b89c, hook<pick_climb>);
    on("cmd_stop_sounds", 0x8003b758, 0x8003b9a0, hook<stop_entity_sounds>);
    on("cmd_scene_flags", 0x8003b794, 0x8003b9dc, hook<scene_flags>);
    on("cmd_wait_until_speech_ends", 0x8003b82c, 0x8003ba74, hook<until_speech_ends>);
    on("cmd_play_speech", 0x8003b8bc, 0x8003bb04, hook<play_speech>);
    on("cmd_wait_until_hit", 0x8003b8e0, 0x8003bb28, hook<wait_until_hit>);
    on("footstep_effect", 0x8003ba04, 0x8003bc4c, hook<footstep>);
    on("cmd_footstep", 0x8003bd28, 0x8003bf70, hook<footstep_command>);
    on("cmd_change_level", 0x8003be0c, 0x8003c054, hook<change_level>);
    on("cmd_restore_camera", 0x8003be38, 0x8003c080, hook<save_camera>);
    on("cmd_random_script", 0x8003be74, 0x8003c0bc, hook<random_script>);
    on("cmd_fire_targets", 0x8003bfe0, 0x8003c228, hook<fire_targets>);
    on("cmd_set_step_surface", 0x8003c028, 0x8003c270, hook<set_step_surface>);
    on("cmd_trigger_if_milo_on", 0x8003c078, 0x8003c2c0, hook<trigger_if_ridden>);
    on("cmd_wait_until_no_message", 0x8003c0c4, 0x8003c30c, hook<until_no_message>);
    on("cmd_wait_until_milo_far", 0x8003c130, 0x8003c378, hook<until_milo_far>);
    on("cmd_set_trails", 0x8003c180, 0x8003c3c8, hook<set_trails>);
    on("cmd_water_splash", 0x8003c1e8, 0x8003c430, hook<water_splash>);
    on("cmd_set_hand", 0x8003c30c, 0x8003c554, hook<set_hand>);
    on("cmd_enemy_fire_missile", 0x8003c324, 0x8003c56c, hook<enemy_fire_missile>);
    on("cmd_action_activate", 0x8003c448, 0x8003c690, hook<action_activate>);
    on("cmd_fade_out_die", 0x8003c510, 0x8003c758, hook<fade_out_die>);
    on("cmd_set_combat_flags", 0x8003c718, 0x8003c960, hook<set_combat_flags>);
    on("cmd_swim_push", 0x8003c8f4, 0x8003cb3c, hook<swim_push>);
    on("cmd_melee_strike", 0x8003ca10, 0x8003cc58, hook<melee_strike>);
    on("cmd_break_apart", 0x8003cb68, 0x8003cdb0, hook<break_apart>);
    on("cmd_combo_next", 0x8003cd4c, 0x8003cf94, hook<combo_next>);
    on("cmd_goto_script", 0x8003ce58, 0x8003d0a0, hook<goto_script>);
    on("cmd_goto_script_blend", 0x8003ce98, 0x8003d0e0, hook<goto_script_blend>);
    on("cmd_repeat_step", 0x8003cef8, 0x8003d140, hook<repeat_step>);
    on("cmd_crouch", 0x8003cf28, 0x8003d170, hook<crouch>);
    on("cmd_player_fire_missile", 0x8003cfa8, 0x8003d1f0, hook<fire_missile>);
    on("cmd_end_step", 0x8003d180, 0x8003d3c8, hook<end_step>);
    on("cmd_jump_takeoff", 0x8003d190, 0x8003d3d8, hook<jump_takeoff>);
    on("cmd_spawn_trigger_item", 0x8003d2a4, 0x8003d4ec, hook<spawn_trigger_item>);
    on("cmd_give_item", 0x8003d360, 0x8003d5a8, hook<give_item>);
    on("cmd_camera_shake", 0x8003d3cc, 0x8003d614, hook<camera_shake>);
    on("cmd_nothing", 0x8003d464, 0x8003d6ac, hook<no_command>);
    on("cmd_label", 0x8003d46c, 0x8003d6b4, hook<no_command>);
    on("script_skip_to_label", 0x8003d474, 0x8003d6bc, hook<h_skip_to_label>);
    on("cmd_resume_at_label", 0x8003d5f4, 0x8003d83c, hook<resume_at_label>);
    on("cmd_wait_for_message", 0x8003d658, 0x8003d8a0, hook<until_message>);
    on("cmd_wait_until_ridden", 0x8003d7f8, 0x8003da40, hook<until_ridden>);
    on("cmd_start_particle_system", 0x8003d854, 0x8003da9c, hook<start_particles>);
    on("cmd_door_goto_script", 0x8003db34, 0x8003dd7c, hook<door_goto>);
    on("cmd_wait_open_door", 0x8003dba0, 0x8003dde8, hook<until_door_opens>);
    on("cmd_wait_door_clear", 0x8003dde4, 0x8003e02c, hook<until_door_clear>);
    on("cmd_load_models", 0x8003df50, 0x8003e198, hook<load_models>);
    on("cmd_unload_models", 0x8003dfc8, 0x8003e210, hook<unload_models>);
    on("script_is_class", 0x8003e098, 0x8003e2e0, hook<script_is>);
    on("cmd_spawn_particles", 0x8003e0dc, 0x8003e324, hook<spawn_particles>);
    on("update_animated_entities", 0x8003eb98, 0x8003ed58, hook<update_animated>);
    on("attach_to_parent_joint", 0x8003f014, 0x8003f1d4, hook<attach_to_parent>);
    on("update_script_bones", 0x8003f080, 0x8003f240, hook<move_bones>);
    on("model_index", 0x80044558, 0x80044718, hook<model_index>);
    on("skin_anim_index", 0x800445c0, 0x80044780, hook<animation_index>);
    on("anim_frame_count", 0x80044640, 0x80044800, hook<frame_count>);
    on("skin_index", 0x8004467c, 0x8004483c, hook<skin_index>);
    on("anim_frame_offset_data", 0x800446e4, 0x800448a4, hook<frame_data>);
    on("script_index", 0x80044754, 0x80044914, hook<script_index>);
    on("find_script", 0x800447ac, 0x8004496c, hook<find_script>);
    on("script_id_at", 0x80044840, 0x80044a00, hook<script_id_at>);
    on("script_shared_data", 0x800448bc, 0x80044a7c, hook<script_shared_data>);
    on("script_bone_count", 0x80044924, 0x80044ae4, hook<script_bone_count>);
    on("resolve_anim_pointer", 0x80044990, 0x80044b50, hook<animation_place>);
    on("find_anim_lod", 0x80044a00, 0x80044bc0, hook<find_animation>);
    on("anim_frame", 0x80044af4, 0x80044cb4, hook<frame_of>);
    on("skin_record", 0x80044b34, 0x80044cf4, hook<skin_record>);
    on("resolve_model_pointer", 0x80044b60, 0x80044d20, hook<model_place>);
    on("anim_apply_frame", 0x8004d4b4, 0x8004d674, hook<apply_frame>);
    on("object_set_anim_frame", 0x8004d878, 0x8004da38, hook<set_frame>);
    on("anim_unpack_interpolated", 0x8004d94c, 0x8004db0c, hook<unpack>);
    on("anim_apply_blended", 0x8004dccc, 0x8004de8c, hook<apply_blended>);
    on("object_set_anim_blend", 0x8004e010, 0x8004e1d0, hook<set_blend>);
    on("skeleton_link_bone", 0x8004e148, 0x8004e308, hook<link_bone>);
    on("find_part_marker", 0x8005f1bc, 0x8005f46c, hook<marker_in>);
    on("get_bone_marker_position", 0x8005f214, 0x8005f4c4, hook<h_marker_on_bone>);
    on("get_frame_marker_position", 0x8005f794, 0x8005fa44, hook<h_marker_in_frame>);
    on("get_static_marker_position", 0x8005f8b8, 0x8005fb68, hook<h_marker_on_part>);
    on("get_marker_world_position", 0x8005f96c, 0x8005fc1c, hook<h_marker>);
    on("get_marker_world_position_fast_stack", 0x8005fbc8, 0x8005fe78, hook<h_marker_turned>);
    on("build_actor_matrix", 0x8005fc10, 0x8005fec0, hook<build_actor_matrix>);
    on("for_single_part", 0x8005fd58, 0x80060008, hook<for_single_part>);
    on("for_each_bone_part", 0x8005fed4, 0x80060184, hook<for_each_bone_part>);
    on("get_bone_position_and_angle", 0x800603c4, 0x80060674, hook<h_bone_place>);
}
}

// For the other files: calls.h.
namespace atl::to {
using namespace anim;
u32 skin_anim_index(u32 a0, u32 a1) { return u32(animation_index(a0, a1)); }
u32 find_anim_lod(u32 a0, u32 a1, u32 a2, u32 a3) { return u32(find_animation(a0, a1, a2, a3)); }
void anim_apply_frame(u32 a0, u32 a1, u32 a2) { apply_frame(a0, a1, a2); }
u32 anim_frame(u32 a0, u32 a1) { return u32(frame_of(a0, a1)); }
u32 skin_record(u32 a0, u32 a1) { return u32(anim::skin_record(a0, a1)); }
u32 script_is_class(u32 a0, u32 a1) { return u32(script_is(a0, a1)); }
void set_animation_script(u32 a0, u32 a1, u32 a2, u32 a3) { h_start(a0, a1, a2, a3); }
void for_single_part(u32 a0, u32 a1, u32 a2, u32 a3) { anim::for_single_part(a0, a1, a2, a3); }
u32 get_marker_world_position_fast_stack(u32 a0, u32 a1, u32 a2, u32 a3) { return u32(h_marker_turned(a0, a1, a2, a3)); }
void request_animation(u32 a0, u32 a1) { h_request(a0, a1); }
void start_queued_animation(u32 a0) { start_queued(a0); }
u32 model_index(u32 a0, u32 a1) { return u32(anim::model_index(a0, a1)); }
void force_idle_animation(u32 a0) { force_idle(a0); }
u32 find_script(u32 a0, u32 a1) { return u32(anim::find_script(a0, a1)); }
void update_script_bones(u32 a0) { move_bones(a0); }
u32 script_id_at(u32 a0, u32 a1) { return u32(anim::script_id_at(a0, a1)); }
u32 anim_frame_count(u32 a0, u32 a1) { return u32(frame_count(a0, a1)); }
u32 anim_frame_offset_data(u32 a0, u32 a1, u32 a2) { return u32(frame_data(a0, a1, a2)); }
void update_animation(u32 a0) { update(a0); }
void stub_39db0() { nothing(); }
u32 get_marker_world_position(u32 a0, u32 a1, u32 a2, u32 a3) { return u32(h_marker(a0, a1, a2, a3)); }
u32 find_part_marker(u32 a0, u32 a1) { return u32(marker_in(a0, a1)); }
void get_bone_position_and_angle(u32 a0, u32 a1, u32 a2) { h_bone_place(a0, a1, a2); }
u32 resolve_model_pointer(u32 a0, u32 a1) { return u32(model_place(a0, a1)); }
u32 resolve_anim_pointer(u32 a0, u32 a1) { return u32(animation_place(a0, a1)); }
void update_animated_entities() { update_animated(); }
}
