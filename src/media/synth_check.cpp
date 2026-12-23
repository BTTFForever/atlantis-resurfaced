// Tests bank.h and synth.h on a GFXFILE.BIN taken out of a disc with tools/disc_files.py. Banks are named by the low part of their id (hex), and m for music or e for effects.
//   synth_check FILE                                 reads every bank and says what is in it
//   synth_check FILE dump OUT                        writes every sample: OUT.vagN.raw (packed), OUT.vagN.pcm; the first round only
//   synth_check FILE 68m 2 OUT.wav [options]         a song; 34e 402 OUT.wav: an effect by its sound number; 34e tone:5 OUT.wav: by its place in the bank
//   synth_check FILE all [OUT_DIR] [options]         every song (and with it every effect), without files if no folder is given
// Options: original, clean (default), mono, rate=48000, refresh=50, seconds=20 (default: a song to its loop and 5 s more, an effect to its end), volume=127, dry, block=441
//   g++ -O2 -std=c++20 src/media/synth_check.cpp src/media/synth.cpp src/media/bank.cpp -o build/synth_check.exe
#include "synth.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
using namespace media;

struct Options { bool original = false, mono = false, dry = false; int rate = 44100, refresh = 60, volume = 127, block = 441; double seconds = 0; };
struct Result { std::vector<float> sound; float peak = 0; double level = 0; int most = 0; long clipped = 0, cut = 0; bool over = false; };

static uint32_t word(const uint8_t* p) { return p[0] | p[1] << 8 | p[2] << 16 | uint32_t(p[3]) << 24; }
static bool save(const std::string& path, const std::vector<float>& sound, int rate) {
    std::FILE* f = std::fopen(path.c_str(), "wb"); if (!f) { std::printf("cannot write %s\n", path.c_str()); return false; }
    const uint32_t bytes = uint32_t(sound.size() * 2), head[] = {0x46464952, bytes + 36, 0x45564157, 0x20746D66, 16, 0x20001, uint32_t(rate), uint32_t(rate * 4), 0x100004, 0x61746164, bytes}; std::fwrite(head, 4, 11, f);
    for (float v : sound) { const int16_t s = int16_t(std::lround(v * 32767)); std::fwrite(&s, 2, 1, f); } std::fclose(f); return true;
}

static Result render(const Bank& bank, int song, int tone, const Options& o) {
    Synth s(o.rate, o.refresh); s.original = o.original; s.mono = o.mono; Result r; int voice = -1; std::vector<float> part(size_t(o.block) * 2); double tail = song < 0 ? 0.3 : 5, at = 0; long after = -1; double sum = 0;
    if (song >= 0) r.over = !s.start_song(bank, song, o.volume); else r.over = (voice = s.play(bank, tone, float(o.volume), float(o.volume))) < 0;
    for (const double limit = o.seconds > 0 ? o.seconds : song < 0 ? 30 : 400; at < limit && !r.over;) {
        if (o.dry) s.reverb_depth = 0;
        s.render(part.data(), o.block); at += double(o.block) / o.rate; r.sound.insert(r.sound.end(), part.begin(), part.end()); r.most = std::max(r.most, s.voices());
        for (float v : part) { r.peak = std::max(r.peak, std::abs(v)); sum += double(v) * v; if (!std::isfinite(v)) r.over = true; }
        if (o.seconds > 0) continue;
        if (song < 0 && after < 0 && s.loops(voice) && at > 3) s.stop(voice);
        if (after < 0 && (song < 0 ? s.ended(voice) : s.song_rounds() > 0)) after = long(at * 1000);
        if (after >= 0 && at * 1000 > double(after) + tail * 1000) break;
        if (song >= 0 && !s.song_playing()) r.over = true;
    }
    r.level = std::sqrt(sum / double(std::max<size_t>(r.sound.size(), 1))); r.clipped = s.clipped; r.cut = s.notes_cut; return r;
}
static double db(double v) { return 20 * std::log10(std::max(v, 1e-6)); }

int main(int argc, char** argv) {
    if (argc < 2) return 2;
    std::FILE* in = std::fopen(argv[1], "rb"); if (!in) return 2; std::vector<uint8_t> file; std::fseek(in, 0, SEEK_END); file.resize(size_t(std::ftell(in))); std::rewind(in); const bool whole = std::fread(file.data(), 1, file.size(), in) == file.size(); std::fclose(in); if (!whole) return 2;
    Options o; std::vector<std::string> names;
    for (int i = 2; i < argc; ++i) {
        const std::string a = argv[i]; auto number = [&](const char* name, auto& to) { const size_t n = std::strlen(name); if (a.compare(0, n, name)) return false; to = std::remove_reference_t<decltype(to)>(std::atof(a.c_str() + n)); return true; };
        if (a == "original") o.original = true; else if (a == "clean") o.original = false; else if (a == "mono") o.mono = true; else if (a == "dry") o.dry = true;
        else if (!number("rate=", o.rate) && !number("refresh=", o.refresh) && !number("seconds=", o.seconds) && !number("volume=", o.volume) && !number("block=", o.block)) names.push_back(a);
    }
    if (o.rate < 8000 || o.block < 1 || o.refresh < 1) return 2;
    struct Found { std::string name; std::unique_ptr<Bank> bank; }; std::vector<Found> banks; int damaged = 0, songs = 0;
    for (size_t at = 0; at + 0x18 < file.size(); at += 2048) {
        const uint8_t* p = &file[at]; if (std::memcmp(p, "XFSA", 4) || word(p + 8) >> 20 != 0x11) continue;
        auto b = std::make_unique<Bank>(); if (!b->read(p, file.size() - at)) { std::printf("bank %x at %zx: damaged\n", word(p + 8), at); ++damaged; continue; }
        char name[16]; std::snprintf(name, sizeof name, "%02x%c", b->id & 0xFFFFF, b->kind == 4 ? 'm' : 'e'); banks.push_back({name, std::move(b)});
    }
    if (names.empty()) {
        for (auto& [name, b] : banks) {
            int loops = 0, bad = 0, ids = 0, tones = 0; size_t values = 0; for (auto& s : b->samples) { loops += s.loop >= 0; bad += s.bad; values += s.pcm.size(); }
            for (auto& t : b->tones) tones += t.sample >= 0;
            for (int i = 1; i <= 2500; ++i) ids += b->sound(i) >= 0;
            std::string list; for (int i = 0; i < 10; ++i) if (!b->songs[size_t(i)].empty()) { list += " " + std::to_string(i); ++songs; }
            std::printf("%s kind %u volume %d: %zu samples (%d loop, %d odd blocks, %zu values), %d tones, %d sound numbers, songs%s\n", name.c_str(), b->kind, b->volume, b->samples.size() - 1, loops, bad, values, tones, ids, list.empty() ? " none" : list.c_str());
        }
        std::printf("%zu banks, %d damaged, %d songs\n", banks.size(), damaged, songs); return damaged != 0;
    }
    if (names[0] == "dump" && names.size() == 2) {
        for (size_t at = 0, n = 0; at + 0x18 < file.size(); at += 2048) {
            Bank b; const uint8_t* p = &file[at]; if (std::memcmp(p, "XFSA", 4) || word(p + 8) >> 20 != 0x11 || !b.read(p, file.size() - at)) continue;
            const uint8_t *block = p + 0x14 + int32_t(word(p + 0x14)), *packed = block + int32_t(word(block)), *vab = block + 0x2C + int32_t(word(block + 0x2C)), *sizes = vab + 0x820 + (vab[18] | vab[19] << 8) * 512;
            for (size_t i = 1; i < b.samples.size(); ++i, ++n) {
                packed += (sizes[i * 2 - 2] | sizes[i * 2 - 1] << 8) * 8; const auto& s = b.samples[i]; const size_t blocks = size_t(s.blocks); const std::string to = names[1] + ".vag" + std::to_string(n);
                std::FILE* f = std::fopen((to + ".raw").c_str(), "wb"); if (!f) return 2; std::fwrite(packed, 16, blocks, f); std::fclose(f);
                f = std::fopen((to + ".pcm").c_str(), "wb"); if (!f) return 2; std::fwrite(s.pcm.data(), 2, blocks * 28, f); std::fclose(f);
            }
        }
        return 0;
    }
    const bool all = names[0] == "all"; int failed = 0, done = 0, silent = 0; const auto began = std::chrono::steady_clock::now(); double seconds = 0;
    auto one = [&](const std::string& name, const Bank& b, int song, int tone, const std::string& to) {
        const Result r = render(b, song, tone, o); const double length = double(r.sound.size() / 2) / o.rate; ++done; seconds += length; const bool blank = tone >= 0 && std::all_of(b.samples[size_t(b.tones[size_t(tone)].sample)].pcm.begin(), b.samples[size_t(b.tones[size_t(tone)].sample)].pcm.end(), [](int16_t v) { return !v; }), bad = r.over || !(r.peak > 0 || blank); silent += blank; failed += bad;
        if (song >= 0 || !all || bad) std::printf("%s %s %d: %.2f s, peak %.1f dB, level %.1f dB, %ld values cut off, at most %d voices, %ld held notes cut%s\n", name.c_str(), song >= 0 ? "song" : "tone", song >= 0 ? song : tone, length, db(r.peak), db(r.level), r.clipped, r.most, r.cut, r.over ? ", FAILED" : bad ? ", SILENT" : "");
        if (!to.empty() && !save(to, r.sound, o.rate)) ++failed;
    };
    if (!all && names.size() < 3) return 2;
    for (auto& [name, b] : banks) {
        if (all) {
            for (int i = 0; i < 10; ++i) if (!b->songs[size_t(i)].empty()) one(name, *b, i, -1, names.size() > 1 ? names[1] + "/" + name + std::to_string(i) + ".wav" : "");
            if (b->kind != 4) for (int i = 0; i < int(b->tones.size()); ++i) if (b->tones[size_t(i)].sample >= 0) one(name, *b, -1, i, "");
        } else if (name == names[0]) {
            const bool place = !names[1].compare(0, 5, "tone:"); const int n = std::atoi(names[1].c_str() + (place ? 5 : 0));
            one(name, *b, b->kind == 4 ? n : -1, b->kind == 4 ? -1 : place ? n : b->sound(n), names[2]);
        }
    }
    std::printf("%d rendered, %d failed, %d blank on purpose, %.0f s of sound in %.1f s\n", done, failed, silent, seconds, std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count()); return failed || !done;
}
