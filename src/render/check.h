// Tests: does anything jump between two steps of the game? The start of a step (nothing on its way yet) must look like the end of the one before; what differs jumps.
// Writes DIR/steps.txt, a line for each step: number, smooth or not, how much changes in the whole step, how much of it at once (percent of the pixels, average brightness out of
// 255), the box around what jumps, and a sum of the last picture, to compare two builds; and DIR/<k>_<step>.ppm, the worst steps: end of the step before, start of this one, end of it.
// ATLANTIS_CHECK_KEEP=N: so many pictures instead of 6; ATLANTIS_CHECK_FROM=S: the N steps from S on instead of the worst. ATLANTIS_CHECK_BETWEEN=1: instead of
// the start, the pictures at 25, 50 and 75% of the way. tools/jumps.py makes the table.
#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace gfx {
class StepCheck {
public:
    using Picture = std::vector<uint8_t>;               // RGBA
    explicit StepCheck(const char* dir) : folder(dir ? dir : "") { if (!folder.empty()) file = std::fopen((folder + "/steps.txt").c_str(), "w"); if (const char* e = std::getenv("ATLANTIS_CHECK_KEEP")) kept.resize(size_t(std::clamp(std::atoi(e), 1, 40))); else kept.resize(6); if (const char* e = std::getenv("ATLANTIS_CHECK_FROM")) from = std::strtoul(e, nullptr, 10); }
    bool on() const { return file != nullptr; }
    std::vector<Picture> between; const bool wants_between = std::getenv("ATLANTIS_CHECK_BETWEEN") != nullptr;      // filled before step()
    void step(unsigned long number, bool smooth, const Picture& start, Picture&& end, int wide, int high) {
        if (last.size() == end.size()) {
            const Differs all = compare(last, end, wide, high), jump = compare(last, start, wide, high);
            std::fprintf(file, "%lu %d %.3f %.3f %.3f %.3f %d %d %d %d %08x\n", number, int(smooth), all.share, jump.share, all.mean, jump.mean, jump.x0, jump.y0, jump.x1, jump.y1, sum(end)); std::fflush(file);
            keep(number, jump.mean, start, end, wide, high);
        }
        last = std::move(end);
    }
private:
    static uint32_t sum(const Picture& p) { uint32_t h = 2166136261u; for (uint8_t b : p) h = (h ^ b) * 16777619u; return h; }
    struct Differs { double share = 0, mean = 0; int x0 = 9999, y0 = 9999, x1 = 0, y1 = 0; };
    static Differs compare(const Picture& a, const Picture& b, int wide, int high) {
        Differs d; size_t n = 0; uint64_t sum = 0;
        for (int y = 0, i = 0; y < high; ++y) for (int x = 0; x < wide; ++x, i += 4) {
            const int v = std::max({std::abs(a[i] - b[i]), std::abs(a[i + 1] - b[i + 1]), std::abs(a[i + 2] - b[i + 2])}); sum += v;
            if (v > 16) { ++n; d.x0 = std::min(d.x0, x); d.x1 = std::max(d.x1, x); d.y0 = std::min(d.y0, y); d.y1 = std::max(d.y1, y); }
        }
        d.share = 100.0 * double(n) / (wide * high); d.mean = double(sum) / (wide * high); return d;
    }
    struct Kept { double how = 0; unsigned long step = 0; };
    void keep(unsigned long number, double how, const Picture& start, const Picture& end, int wide, int high) {      // the worst, at least 12 steps apart
        if (from) { if (number < from || number >= from + kept.size()) return; kept[number - from] = {}; how = 1; }
        size_t k = kept.size(); for (size_t i = 0; i < kept.size(); ++i) if (kept[i].how > 0 && number - kept[i].step < 12 && !from) k = i;
        if (k == kept.size()) { k = 0; for (size_t i = 1; i < kept.size(); ++i) if (kept[i].how < kept[k].how) k = i; }
        if (how <= kept[k].how) return;
        auto name = [&] { return folder + "/" + std::to_string(k) + "_" + std::to_string(kept[k].step) + ".ppm"; }; if (kept[k].how > 0) std::remove(name().c_str());
        kept[k] = {how, number}; std::FILE* f = std::fopen(name().c_str(), "wb"); if (!f) return; std::fprintf(f, "P6 %d %d 255\n", wide * int(2 + (between.empty() ? 1 : between.size())), high); std::vector<uint8_t> row(size_t(wide) * 3 * (2 + (between.empty() ? 1 : between.size())));
        std::vector<const Picture*> all{&last}; if (between.empty()) all.push_back(&start); else for (const Picture& p : between) all.push_back(&p); all.push_back(&end);
        for (int y = 0; y < high; ++y) { uint8_t* to = row.data(); for (const Picture* p : all) for (int x = 0; x < wide; ++x) { const uint8_t* q = &(*p)[(size_t(y) * wide + x) * 4]; *to++ = q[0]; *to++ = q[1]; *to++ = q[2]; } std::fwrite(row.data(), 1, row.size(), f); }
        std::fclose(f);
    }
    std::string folder; std::FILE* file = nullptr; Picture last; std::vector<Kept> kept; unsigned long from = 0;
};
}
