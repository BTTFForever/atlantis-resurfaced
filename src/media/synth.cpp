#include "synth.h"
#include <algorithm>
#include <cmath>

namespace media {
namespace {
constexpr double Pi = 3.14159265358979; constexpr int Chip = 44100, Fine = 8, Shared = 24, Effects = 32;     // Fine: steps a refresh that clean music moves on in; voices: 0 to 23 the console's, 0 to 31 clean music, 32 on clean effects

// The chip's 4-point filter. This formula gives its documented table of 512 numbers to within 2 of 32,768.
const std::array<int16_t, 512>& gauss() {
    static const auto table = [] {
        std::array<double, 512> t; std::array<int16_t, 512> out;
        for (int i = 0; i < 512; ++i) { const double k = i + 0.5; t[size_t(511 - i)] = std::sin(Pi * k * 0.002) * ((std::cos(Pi * k * 2 / 1023) - 1) * 0.5 + (std::cos(Pi * k * 4 / 1023) - 1) * 0.08 + 1) / k; }
        for (size_t i = 0; i < 128; ++i) {
            const size_t four[] = {i, i + 256, 511 - i, 255 - i}; double sum = 0; for (size_t n : four) sum += t[n];
            for (size_t n : four) out[n] = int16_t(std::lround(t[n] * 0x7F80 / sum));
        }
        return out;
    }();
    return table;
}

// The pitch register for a note, 0x1000 = 44,100 Hz, as libsnd works it out: 128 steps a semitone, at most two octaves up
int register_for(int note, int fine, int centre, int shift) {
    static const auto table = [] {
        std::array<int, 140> t; for (int i = 0; i < 12; ++i) t[size_t(i)] = int(32768 * std::pow(2, i / 12.0));
        for (int i = 0; i < 128; ++i) t[size_t(12 + i)] = int(32768 * std::pow(2, i / 1536.0));
        return t;
    }();
    fine += shift; const int semitones = note + (fine >> 7) - centre, octave = (semitones + 1200) / 12 - 100, down = 2 - octave; fine &= 127;
    if (down <= 0) return 0x3FFF;
    return down > 16 ? 0 : int((uint32_t(table[size_t(semitones - octave * 12)]) * uint32_t(table[size_t(12 + fine)]) >> 16) + (1u << (down - 1))) >> down;
}
}

// A windowed sinc filter for any speed up to 4 values a step; the faster, the lower it cuts, so that nothing folds back
class Resampler {
    struct Table { int half; std::vector<float> taps; }; std::vector<Table> tables; static constexpr int Phases = 256;
public:
    explicit Resampler(double most, int width) {
        auto bessel = [](double x) { double sum = 1, term = 1; for (int i = 1; i < 30; ++i) { term *= x / 2 / i; sum += term * term; } return sum; };
        for (int n = 0; n <= int(std::ceil(std::log2(std::max(most, 1.0)) * 8)); ++n) {
            const double slower = std::pow(2, n / 8.0), cut = 0.96 / slower; Table t{int(std::ceil(width * slower)), {}};
            for (int phase = 0; phase <= Phases; ++phase) {
                std::vector<double> row; double sum = 0;
                for (int i = 0; i < t.half * 2; ++i) {
                    const double x = i - t.half + 1 - double(phase) / Phases, inside = 1 - x * x / (t.half * t.half);
                    row.push_back(inside <= 0 ? 0 : (std::abs(x) < 1e-9 ? cut : std::sin(Pi * cut * x) / (Pi * x)) * bessel(6.5 * std::sqrt(inside)) / bessel(6.5)); sum += row.back();
                }
                for (double v : row) t.taps.push_back(float(v / sum));
            }
            tables.push_back(std::move(t));
        }
    }
    const Table& table(double speed) const { return tables[std::min(speed <= 1.0001 ? size_t(0) : size_t(std::ceil(std::log2(speed) * 8 - 0.01)), tables.size() - 1)]; }
    template <class Get> static float at(const Table& t, double part, Get get) {        // get(n): the value n places after the current one; part: how far on to the next, 0 to 1
        const double p = part * Phases; const int phase = std::min(int(p), Phases - 1); const float blend = float(p - phase); const float *a = &t.taps[size_t(phase * t.half * 2)], *b = a + t.half * 2; float sum = 0;
        for (int i = 0; i < t.half * 2; ++i) sum += get(i - t.half + 1) * (a[i] + (b[i] - a[i]) * blend);
        return sum;
    }
};

Synth::Synth(int rate_, int refresh_, double ticks_) : clean(new Resampler(4, 12)), out(new Resampler(double(Chip) / rate_, 24)), rate(rate_), refresh(refresh_), ticks(ticks_ > 0 ? ticks_ : refresh_) { echo.buffer.resize(0x6FE0 / 2); }
Synth::~Synth() = default;

// ---- Voices

// libsnd's choice: a free voice, or else of those not above the priority the lowest, then the quietest, then the oldest. Effects are locked against both.
int Synth::allocate(int from, int to, int priority) {
    int found = -1, level = 0xFFFF, age = 0;
    for (int i = from; i < to; ++i) {
        const Voice& v = all[size_t(i)]; if (v.locked) continue;
        if (!v.held && !v.seen) { found = i; break; }
        if (v.priority < priority || (v.priority == priority && (v.seen < level || (v.seen == level && v.age > age)))) { found = i; priority = v.priority; level = v.seen; age = v.age; }
    }
    if (found < 0) return -1;
    for (int i = from; i < to; ++i) if (!all[size_t(i)].locked) ++all[size_t(i)].age;
    if (const Voice& v = all[size_t(found)]; v.held && v.owner == Voice::Song) ++notes_cut;
    return found;
}

void Synth::key_on(int voice, const Bank& bank, int tone, int pitch, int slower) {
    Voice& v = all[size_t(voice)]; const Tone& t = bank.tones[size_t(tone)];
    v.set = {&bank.samples[size_t(t.sample)], pitch, v.set.left, v.set.right, t.adsr1, uint16_t((t.adsr2 & 0xFFE0) | std::min((t.adsr2 & 31) + slower, 31)), (t.mode & 4) != 0};
    v.key_on = v.changed = v.held = true; v.key_off = v.locked = false; v.bank = &bank; v.tone = tone; v.priority = t.priority; v.age = v.quiet = 0; v.seen = 0x7FFF;
}
void Synth::key_off(Voice& v) { v.held = v.key_on = false; v.key_off = true; }

int Synth::play(const Bank& bank, int tone, float left, float right, int note, int fine) {
    if (tone < 0 || size_t(tone) >= bank.tones.size() || bank.tones[size_t(tone)].sample < 0) return -1;
    const Tone& t = bank.tones[size_t(tone)]; const int i = allocate(original ? 0 : Effects, original ? Shared : int(all.size()), t.priority); if (i < 0) return -1;
    key_on(i, bank, tone, register_for(note, fine, t.centre, t.fine), damper); Voice& v = all[size_t(i)]; v.owner = Voice::Effect; v.locked = true; volume(i, left, right); return i;
}
const Synth::Voice* Synth::effect(int voice) const { return voice >= 0 && size_t(voice) < all.size() && all[size_t(voice)].locked ? &all[size_t(voice)] : nullptr; }
void Synth::stop(int voice) { if (Voice* v = effect(voice)) { key_off(*v); v->locked = false; } }
void Synth::volume(int voice, float left, float right) { Voice* v = effect(voice); if (!v) return; auto to = [&](float x) { x = std::clamp(x, 0.f, 127.f); return (original ? std::floor(x) : x) * 129; }; v->set.left = to(left); v->set.right = to(right); v->changed = true; }
void Synth::pitch(int voice, int note, int fine) { if (Voice* v = effect(voice)) { const Tone& t = v->bank->tones[size_t(v->tone)]; v->set.pitch = register_for(note, fine, t.centre, t.fine); v->changed = true; } }
void Synth::reverb(int voice, bool on) { if (Voice* v = effect(voice)) { v->set.reverb = on; v->changed = true; } }
bool Synth::ended(int voice) const { const Voice* v = effect(voice); return !v || (!v->key_on && (v->phase == Voice::Off || !v->level)); }
bool Synth::loops(int voice) const { const Voice* v = effect(voice); return v && !v->key_on && v->looping; }
int Synth::voices() const { return int(std::count_if(all.begin(), all.end(), [](const Voice& v) { return v.phase != Voice::Off && v.level; })); }
void Synth::forget(const Bank& bank) { if (song.bank == &bank) song = {}; for (Voice& v : all) if (v.bank == &bank) v = {}; }
void Synth::silence() { song = {}; damper = 0; for (Voice& v : all) v = {}; echo = {}; echo.buffer.resize(0x6FE0 / 2); }

void Synth::flush() {                                   // once a tick: what was asked for since the last one reaches the voices
    for (Voice& v : all) {
        v.seen = v.key_on && !original ? 0x7FFF : v.level; v.quiet = v.seen ? 0 : v.quiet + 1; if (v.quiet > 15 && !v.locked) v.held = false;
        if (v.changed) { const Sample* old = v.now.sample; v.now = v.set; if (!v.key_on) v.now.sample = old; }
        if (v.key_off && v.phase != Voice::Off) { v.phase = Voice::Release; v.counter = 0; }
        if (v.key_on) { v.phase = Voice::Attack; v.level = v.counter = v.place = v.part = 0; v.looping = v.again = false; v.left = v.now.left; v.right = v.now.right; }
        v.changed = v.key_on = v.key_off = false;
    }
}

void Synth::Voice::envelope() {                         // one step at 44,100 Hz
    int speed, step; bool down, curved; const int keep = ((now.adsr1 & 15) + 1) << 11;       // speed: the higher the slower; step 0 to 3
    if (phase == Attack && level >= 0x7FFF) phase = Decay;
    switch (phase) {
        case Off: return;
        case Attack: speed = now.adsr1 >> 10 & 31; step = now.adsr1 >> 8 & 3; down = false; curved = now.adsr1 >> 15; break;
        case Decay: speed = now.adsr1 >> 4 & 15; step = 0; down = curved = true; break;
        case Sustain: speed = now.adsr2 >> 8 & 31; step = now.adsr2 >> 6 & 3; down = now.adsr2 >> 14 & 1; curved = now.adsr2 >> 15; break;
        default: speed = now.adsr2 & 31; step = 0; down = true; curved = now.adsr2 >> 5 & 1;
    }
    const bool never = speed == 31 && (step == 3 || phase == Release); int add = (down ? step - 8 : 7 - step) * (1 << std::max(0, 11 - speed)), count = 0x8000 >> std::max(0, speed - 11);
    if (curved && down) add = add * level >> 15;
    if (curved && !down && level > 0x6000) { if (speed <= 10) add >>= speed < 10 ? 2 : 1; if (speed >= 10) count >>= speed > 10 ? 2 : 1; }
    counter += never ? 0 : std::max(count, 1); if (counter < 0x8000) return;
    counter = 0; level = std::clamp(level + add, 0, 0x7FFF); if (phase == Release && !level) phase = Off;
    if (phase == Decay && level < keep) phase = Sustain;         // so one step of decay always happens: with the fastest, half the level is gone, as in some effects of bank 19
}

// ---- Music

int64_t Synth::delta() {                                // a time in the song, in 80ths of its own ticks
    int64_t v = 0; for (int i = 0; i < 4 && song.at < song.end; ++i) { const int c = *song.at++; v = v << 7 | (c & 127); if (c < 128) break; }
    return v * 10 * Fine;
}
void Synth::tempo(int64_t beats) {                      // tenths of a song tick a refresh, rounded as in libsnd
    const int64_t all_ = song.resolution * beats * 10, per = refresh * 60; song.step = int(std::max<int64_t>(all_ / per + (all_ % per > per / 2), 1));
}

bool Synth::start_song(const Bank& bank, int number, int level) {
    stop_song(); if (number < 0 || number > 9 || bank.songs[size_t(number)].empty()) return false;
    const auto& data = bank.songs[size_t(number)]; const uint8_t* p = data.data(); const int64_t beat = std::max(p[10] << 16 | p[11] << 8 | p[12], 1);
    song = {}; song.bank = &bank; song.data = p; song.end = p + data.size(); song.at = p + 15; song.resolution = p[8] << 8 | p[9];
    for (int i = 0; i < 16; ++i) song.channels[size_t(i)].program = i;
    for (size_t i = 0; i < 128; ++i) song.volumes[i] = bank.programs[i].volume;
    tempo(60000000 / beat + (60000000 % beat > beat / 2)); song.wait = delta(); song.start = song.loop = song.at; song.left = song.right = std::clamp(level, 0, 127); return true;
}
void Synth::stop_song() { for (Voice& v : all) if (v.owner == Voice::Song && !v.locked) key_off(v); damper = 0; song = {}; }
void Synth::pause_song(bool paused) { if (paused && !song.paused) for (Voice& v : all) if (v.owner == Voice::Song) key_off(v); song.paused = paused; }

void Synth::tick() {
    flush(); if (!song_playing()) return;
    auto step = [&] { return int64_t(song.step) * (original ? Fine : 1); }; if (song.wait > step()) { song.wait -= step(); return; }
    int64_t at = song.wait; int events = 0;             // libsnd's rule: a note due exactly now is played now if it is the first, or else on the next tick
    do { do { event(); if (!song.bank || ++events > 20000) { if (song.bank) stop_song(); return; } } while (!song.wait); at += song.wait; } while (at < step());
    song.wait = at - step();
}

void Synth::event() {
    if (song.end - song.at < 3) { stop_song(); return; }
    int first = *song.at++; if (first & 0x80) { song.channel = first & 15; song.status = first & 0xF0; first = *song.at++; }
    const int channel = song.channel, second = song.at < song.end ? *song.at : 0;
    switch (song.status) {
        case 0x90: ++song.at; song.wait = delta(); if (second) note_on(first, second); else notes_off(first); return;
        case 0xB0: ++song.at; controller(first, second); return;
        case 0xC0: song.channels[size_t(channel)].program = first & 127; break;
        case 0xE0: ++song.at; bend(second); break;
        case 0xF0:
            if (first == 0x2F) { song.at = song.start; song.wait = 0; song.loop_open = false; ++song.rounds; return; }
            if (song.end - song.at < 3) { stop_song(); return; }
            tempo(60000000 / std::max(song.at[0] << 16 | song.at[1] << 8 | song.at[2], 1)); song.at += 3; break;
        default: stop_song(); return;
    }
    song.wait = delta();
}

// Left out, as no song of the game uses them: bank change (0), reset (121), and the numbers that change tones on the way, other than the depth of the reverb.
void Synth::controller(int number, int value) {
    Channel& c = song.channels[size_t(song.channel)]; song.wait = delta();
    switch (number) {
        case 7: revolume(value, c.pan); c.volume = value; break;
        case 10: revolume(c.volume, value); c.pan = value; break;
        case 11: song.volumes[size_t(c.program)] = uint8_t(value); revolume(c.volume, c.pan); break;       // sets the program's volume, for every channel that uses it
        case 64: damper = value < 64 ? 0 : 2; break;    // new notes die away more slowly: all that libsnd makes of the pedal
        case 91: reverb_depth = value; break;
        case 98: if (song.parameter != 20 && song.parameter != 30) { song.value = value; song.loop_open = false; ++song.given; } break;
        case 99:
            song.parameter = value;
            if (value == 20) { song.loop_open = true; song.loop = song.at; }
            else if (value == 30) {                     // the end of the loop: 127 = for ever
                if (song.loops > 126) { song.at = song.loop; song.wait = 0; ++song.rounds; }
                else if (song.loops && --song.loops) { song.at = song.loop; ++song.rounds; }
                else song.loop_set = false;
            }
            else ++song.given;
            break;
        case 6:
            if (song.loop_open && !song.loop_set) { song.loops = value; song.loop_open = false; song.loop_set = true; }
            else if (song.given == 2) { if (song.value == 16) reverb_depth = value; song.given = 0; }
            break;
        default: break;
    }
}

// Volume and pan of channel, tone, program and bank come together; the result is squared
void Synth::music_volume(Voice& v, int channel_volume, int pan) {
    const Bank& b = *v.bank; const Tone& t = b.tones[size_t(v.tone)];
    uint32_t both = uint32_t(v.velocity * channel_volume / 127) * b.volume * 0x3FFF / 0x3F01; both = both * song.volumes[size_t(v.program)] * t.volume / 0x3F01;
    uint32_t left = both * uint32_t(song.left) / 127, right = both * uint32_t(song.right) / 127;
    for (int p : {int(t.pan), int(b.programs[size_t(v.program)].pan), pan}) if (p < 64) right = right * uint32_t(p) / 63; else left = left * uint32_t(127 - p) / 63;
    if (mono) left = right = std::max(left, right);
    v.set.left = float(left * left / 0x3FFF); v.set.right = float(right * right / 0x3FFF); v.changed = true;
}

void Synth::note_on(int note, int velocity) {
    const Channel& c = song.channels[size_t(song.channel)]; const Program& p = song.bank->programs[size_t(c.program)];
    for (int i = p.first; i < p.first + p.tones; ++i) {
        const Tone& t = song.bank->tones[size_t(i)]; if (note < t.low || note > t.high || t.sample < 0) continue;
        const int n = allocate(0, original ? Shared : Effects, t.priority); if (n < 0) continue;
        key_on(n, *song.bank, i, register_for(note, 0, t.centre, std::min<int>(t.fine, 127)), damper); Voice& v = all[size_t(n)];
        v.owner = Voice::Song; v.program = c.program; v.note = note; v.velocity = velocity; v.channel = song.channel; v.pan = c.pan; music_volume(v, c.volume, c.pan);
    }
}
void Synth::notes_off(int note) { const int program = song.channels[size_t(song.channel)].program; for (Voice& v : all) if (v.owner == Voice::Song && v.bank == song.bank && v.note == note && v.program == program) key_off(v); }
void Synth::revolume(int volume, int pan) { const int program = song.channels[size_t(song.channel)].program; for (Voice& v : all) if (v.owner == Voice::Song && v.bank == song.bank && v.program == program) music_volume(v, std::max(volume, 1), std::max(pan, 1)); }
void Synth::song_volume(int left, int right) {          // goes back to the pan each note began with, as in libsnd
    song.left = std::clamp(left, 0, 127); song.right = std::clamp(right, 0, 127); if (!song_playing()) return;
    for (Voice& v : all) if (v.owner == Voice::Song && v.bank == song.bank) music_volume(v, song.channels[size_t(v.channel)].volume, v.pan);
}
void Synth::bend(int value) {                           // moves the notes that sound now; later ones start unbent
    const int program = song.channels[size_t(song.channel)].program;
    for (Voice& v : all) if (v.owner == Voice::Song && v.bank == song.bank && v.program == program) {
        const Tone& t = v.bank->tones[size_t(v.tone)]; int note = v.note, fine = 0, by = value - 64;
        if (by > 0) { by *= t.bend_up; note += by / 63; fine = by % 63 * 2; } else if (by < 0) { by *= t.bend_down; note += by / 64 - 1; fine = by % 64 * 2 + 127; }
        v.set.pitch = register_for(note, fine, t.centre, t.fine); v.changed = true;
    }
}

// ---- Mixing, at the chip's 44,100 Hz

void Synth::mix(float* stereo) {
    float dry[2]{}, wet[2]{}; const float cut = original ? 32767.f : 1e9f, glide = 1 / 200.f;       // glide: about 5 ms
    for (Voice& v : all) {
        if (v.phase == Voice::Off || !v.now.sample) continue;
        const Sample& s = *v.now.sample; const int size = int(s.pcm.size()); float value;
        auto get = [&](int n) { int i = v.place + n; if (s.loop >= 0) { if (i >= size) i = s.loop + (i - size) % (size - s.loop); else if (v.again && i < s.loop) i += size - s.loop; } return i < 0 || i >= size ? 0 : int(s.pcm[size_t(i)]); };
        v.envelope(); if (v.place >= s.mark && s.mark >= 0) v.looping = true;
        if (original) {
            const auto& g = gauss(); const size_t i = size_t(v.part >> 4);
            const int four = (g[255 - i] * get(-3) >> 15) + (g[511 - i] * get(-2) >> 15) + (g[256 + i] * get(-1) >> 15) + (g[i] * get(0) >> 15); value = float(four * v.level >> 15);
            v.left = v.now.left; v.right = v.now.right;
        } else {
            value = Resampler::at(clean->table(v.now.pitch / 4096.0), v.part / 4096.0, get) * float(v.level) / 32768;
            v.left += std::clamp(v.now.left - v.left, -16383 * glide, 16383 * glide); v.right += std::clamp(v.now.right - v.right, -16383 * glide, 16383 * glide);
        }
        const float left = value * v.left / 16384, right = value * v.right / 16384; dry[0] += left; dry[1] += right; if (v.now.reverb) { wet[0] += left; wet[1] += right; }
        v.part += std::min(v.now.pitch, 0x4000); v.place += v.part >> 12; v.part &= 4095;
        if (v.place >= size) { if (s.loop < 0) { v.phase = Voice::Off; v.level = 0; } else { v.place = s.loop + (v.place - size) % (size - s.loop); v.again = true; } }
    }
    for (float& x : wet) x = std::clamp(x, -cut, cut);
    for (float& x : dry) x = std::clamp(x, -cut, cut);
    reverberate(wet, dry); for (int i = 0; i < 2; ++i) stereo[i] = dry[i] / 32768;
}

// The chip's reverb with Sony's setting "Studio C" (large): a walk through one long delay line at half the rate, with its 39-point filter on the way in and out
void Synth::reverberate(const float* in, float* add) {
    static constexpr float half[] = {-1, 2, -10, 35, -103, 266, -616, 1332, -2960, 10246};      // every other point, from the edge; the middle one is 16384, the rest 0
    Echo& e = echo; const float cut = original ? 32767.f : 1e9f; for (int i = 0; i < 2; ++i) e.in[i][e.in_at & 63] = in[i];
    ++e.in_at; e.odd = !e.odd;
    if (!e.odd) {
        const size_t size = e.buffer.size(); float to[2], out_[2]; auto cell = [&](int at) -> float& { return e.buffer[(e.at + size + size_t(at)) % size]; }; auto keep = [&](float x) { return std::clamp(x, -cut, cut); };
        for (int i = 0; i < 2; ++i) {
            auto old = [&](int back) { return e.in[i][(e.in_at - 1 - size_t(back)) & 63]; }; float sum = old(19) * 16384;
            for (int k = 0; k < 10; ++k) sum += half[k] * (old(k * 2) + old(38 - k * 2));
            to[i] = -sum / 32768;                       // the setting turns the input over
        }
        struct Side { int same, other, same_from, other_from, comb[4], pass1, pass2; };       // places in the line, in values
        static constexpr Side sides[2] = {{0xDFB * 4, 0x8D9 * 4, 0xB59 * 4, 0x5EA * 4, {0xD09 * 4, 0xBD9 * 4, 0x7EC * 4, 0x6EF * 4}, 0x31C * 4, 0x154 * 4}, {0xB58 * 4, 0x5E9 * 4, 0x8DA * 4, 0x31D * 4, {0xA3C * 4, 0x973 * 4, 0x4B0 * 4, 0x3D2 * 4}, 0x238 * 4, 0xAA * 4}};
        constexpr float Bend = 0x6F60 / 32768.f, Wall = (0xA680 - 65536) / 32768.f, Pass1 = 0x5680 / 32768.f, Pass2 = 0x52C0 / 32768.f, Comb[4] = {0x4FA8 / 32768.f, (0xBCE0 - 65536) / 32768.f, 0x4510 / 32768.f, (0xBEF0 - 65536) / 32768.f};
        for (int i = 0; i < 2; ++i) { const Side& s = sides[i]; const float last = cell(s.same - 1); cell(s.same) = keep((to[i] + cell(s.same_from) * Wall - last) * Bend + last); }
        for (int i = 0; i < 2; ++i) { const Side& s = sides[i]; const float last = cell(s.other - 1); cell(s.other) = keep((to[i] + cell(sides[1 - i].other_from) * Wall - last) * Bend + last); }
        for (int i = 0; i < 2; ++i) {
            const Side& s = sides[i]; float x = 0; for (int k = 0; k < 4; ++k) x += Comb[k] * cell(s.comb[k]);
            for (auto [place, by, gain] : {std::tuple{s.pass1, 0xE3 * 4, Pass1}, std::tuple{s.pass2, 0xA9 * 4, Pass2}}) { const float before = cell(place - by); x = keep(x - gain * before); cell(place) = x; x = keep(x * gain + before); }
            out_[i] = x;
        }
        for (int i = 0; i < 2; ++i) { std::copy_backward(e.back[i], e.back[i] + 31, e.back[i] + 32); e.back[i][0] = out_[i]; }
        e.at = (e.at + 1) % size;
    }
    const float depth = float(std::clamp(reverb_depth, 0, 127) * 0x7FFF / 127) / 32768;
    for (int i = 0; i < 2; ++i) {
        float sum = 0; if (!e.odd) for (int k = 0; k < 10; ++k) sum += half[k] / 16384 * (e.back[i][k] + e.back[i][19 - k]); else sum = e.back[i][9];
        add[i] += sum * depth;
    }
}

void Synth::render(float* stereo, int frames) {
    auto next = [&](float* to) { if (to_tick <= 0) { tick(); to_tick += Chip / ticks / (original ? 1 : Fine); } --to_tick; mix(to); };
    auto put = [&](float& to, float v) { clipped += std::abs(v) > 1; to = std::clamp(v, -1.f, 1.f); };
    if (rate == Chip) { for (int i = 0; i < frames; ++i) { float both[2]; next(both); put(stereo[i * 2], both[0]); put(stereo[i * 2 + 1], both[1]); } return; }
    const double step = double(Chip) / rate; const auto& table = out->table(step); const size_t half = size_t(table.half);        // the filter needs some values either side
    if (made.empty()) { made.resize(half * 2); out_at = double(half) - 1; }
    const size_t had = made.size(), need = (size_t(out_at + step * frames) + half + 2) * 2; if (need > had) made.resize(need);
    for (size_t i = had; i < need; i += 2) next(&made[i]);
    for (int i = 0; i < frames; ++i, out_at += step) for (size_t side = 0; side < 2; ++side) {
        const size_t place = size_t(out_at); put(stereo[size_t(i) * 2 + side], Resampler::at(table, out_at - double(place), [&](int n) { return made[(place + size_t(n)) * 2 + side]; }));
    }
    const size_t drop = size_t(out_at) - std::min(size_t(out_at), half); made.erase(made.begin(), made.begin() + std::ptrdiff_t(drop * 2)); out_at -= double(drop);
}
}
