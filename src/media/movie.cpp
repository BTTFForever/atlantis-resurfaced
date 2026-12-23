#include "movie.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace media {
namespace {
uint16_t half(const uint8_t* p) { return uint16_t(p[0] | p[1] << 8); }
uint32_t word(const uint8_t* p) { return half(p) | uint32_t(half(p + 2)) << 16; }
uint8_t byte(float v) { return uint8_t(std::clamp(int(std::lround(v)), 0, 255)); }

// The codes of MPEG-1 (table B.5c, without the sign): run of zeros, value, bits
struct Code { uint8_t run, level; const char* bits; };
constexpr Code codes[] = {
    {0, 1, "11"}, {1, 1, "011"}, {0, 2, "0100"}, {2, 1, "0101"}, {0, 3, "00101"}, {3, 1, "00111"}, {4, 1, "00110"}, {1, 2, "000110"}, {5, 1, "000111"}, {6, 1, "000101"}, {7, 1, "000100"},
    {0, 4, "0000110"}, {2, 2, "0000100"}, {8, 1, "0000111"}, {9, 1, "0000101"}, {0, 5, "00100110"}, {0, 6, "00100001"}, {1, 3, "00100101"}, {3, 2, "00100100"}, {10, 1, "00100111"}, {11, 1, "00100011"},
    {12, 1, "00100010"}, {13, 1, "00100000"}, {0, 7, "0000001010"}, {1, 4, "0000001100"}, {2, 3, "0000001011"}, {4, 2, "0000001111"}, {5, 2, "0000001001"}, {14, 1, "0000001110"}, {15, 1, "0000001101"},
    {16, 1, "0000001000"}, {0, 8, "000000011101"}, {0, 9, "000000011000"}, {0, 10, "000000010011"}, {0, 11, "000000010000"}, {1, 5, "000000011011"}, {2, 4, "000000010100"}, {3, 3, "000000011100"},
    {4, 3, "000000010010"}, {6, 2, "000000011110"}, {7, 2, "000000010101"}, {8, 2, "000000010001"}, {17, 1, "000000011111"}, {18, 1, "000000011010"}, {19, 1, "000000011001"}, {20, 1, "000000010111"},
    {21, 1, "000000010110"}, {0, 12, "0000000011010"}, {0, 13, "0000000011001"}, {0, 14, "0000000011000"}, {0, 15, "0000000010111"}, {1, 6, "0000000010110"}, {1, 7, "0000000010101"}, {2, 5, "0000000010100"},
    {3, 4, "0000000010011"}, {5, 3, "0000000010010"}, {9, 2, "0000000010001"}, {10, 2, "0000000010000"}, {22, 1, "0000000011111"}, {23, 1, "0000000011110"}, {24, 1, "0000000011101"}, {25, 1, "0000000011100"},
    {26, 1, "0000000011011"}, {0, 16, "00000000011111"}, {0, 17, "00000000011110"}, {0, 18, "00000000011101"}, {0, 19, "00000000011100"}, {0, 20, "00000000011011"}, {0, 21, "00000000011010"},
    {0, 22, "00000000011001"}, {0, 23, "00000000011000"}, {0, 24, "00000000010111"}, {0, 25, "00000000010110"}, {0, 26, "00000000010101"}, {0, 27, "00000000010100"}, {0, 28, "00000000010011"},
    {0, 29, "00000000010010"}, {0, 30, "00000000010001"}, {0, 31, "00000000010000"}, {0, 32, "000000000011000"}, {0, 33, "000000000010111"}, {0, 34, "000000000010110"}, {0, 35, "000000000010101"},
    {0, 36, "000000000010100"}, {0, 37, "000000000010011"}, {0, 38, "000000000010010"}, {0, 39, "000000000010001"}, {0, 40, "000000000010000"}, {1, 8, "000000000011111"}, {1, 9, "000000000011110"},
    {1, 10, "000000000011101"}, {1, 11, "000000000011100"}, {1, 12, "000000000011011"}, {1, 13, "000000000011010"}, {1, 14, "000000000011001"}, {1, 15, "0000000000010011"}, {1, 16, "0000000000010010"},
    {1, 17, "0000000000010001"}, {1, 18, "0000000000010000"}, {6, 3, "0000000000010100"}, {11, 2, "0000000000011010"}, {12, 2, "0000000000011001"}, {13, 2, "0000000000011000"}, {14, 2, "0000000000010111"},
    {15, 2, "0000000000010110"}, {16, 2, "0000000000010101"}, {27, 1, "0000000000011111"}, {28, 1, "0000000000011110"}, {29, 1, "0000000000011101"}, {30, 1, "0000000000011100"}, {31, 1, "0000000000011011"}};
constexpr uint8_t zigzag[64] = {0, 1, 8, 16, 9, 2, 3, 10, 17, 24, 32, 25, 18, 11, 4, 5, 12, 19, 26, 33, 40, 48, 41, 34, 27, 20, 13, 6, 7, 14, 21, 28, 35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23, 30, 37, 44, 51, 58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63};
constexpr uint8_t weight[64] = {2, 16, 19, 22, 26, 27, 29, 34, 16, 16, 22, 24, 27, 29, 34, 37, 19, 22, 26, 27, 29, 34, 34, 38, 22, 22, 26, 27, 29, 34, 37, 40, 22, 26, 27, 29, 32, 35, 40, 48, 26, 27, 29, 32, 35, 40, 48, 58, 26, 27, 29, 34, 38, 46, 56, 69, 27, 29, 35, 38, 46, 56, 69, 83};

enum : uint8_t { None, Value, End, Escape };
struct Entry { uint8_t kind = None, bits = 0, run = 0; int8_t level = 0; };
struct Tables {
    std::vector<Entry> code = std::vector<Entry>(1 << 17); float wave[8][8];
    Tables() {
        auto put = [&](const char* bits, uint32_t extra, int more, Entry e) {
            const int n = int(std::strlen(bits)) + more; uint32_t v = 0; for (const char* b = bits; *b; ++b) v = v * 2 + uint32_t(*b - '0');
            v = v << more | extra; e.bits = uint8_t(n); for (uint32_t i = 0; i < 1u << (17 - n); ++i) code[v << (17 - n) | i] = e;
        };
        for (const Code& c : codes) { put(c.bits, 0, 1, {Value, 0, c.run, int8_t(c.level)}); put(c.bits, 1, 1, {Value, 0, c.run, int8_t(-c.level)}); }
        put("10", 0, 0, {End}); put("000001", 0, 0, {Escape});
        for (int x = 0; x < 8; ++x) for (int u = 0; u < 8; ++u) wave[x][u] = float((u ? 0.5 : std::sqrt(0.125)) * std::cos((2 * x + 1) * u * 3.14159265358979 / 16));
    }
};
const Tables& tables() { static const Tables t; return t; }

struct Bits {                                           // 16-bit words, lowest byte first; the highest bit of each comes first
    const uint8_t* p; const uint8_t* end; uint64_t held = 0; int have = 0; bool over = false;
    void fill() { while (have <= 32) { uint16_t v = 0; if (p + 2 <= end) v = half(p); else if (p > end + 8) over = true; p += 2; held = held << 16 | v; have += 16; } }
    uint32_t look(int n) { fill(); return uint32_t(held >> (have - n)) & ((1u << n) - 1); }
    uint32_t take(int n) { const uint32_t v = look(n); have -= n; return v; }
};

bool block(Bits& in, int scale, uint8_t* to, int stride) {
    const Tables& t = tables(); float f[64]{}; const int dc = int(in.take(10) ^ 0x200) - 0x200; f[0] = float(dc * 2); bool flat = true;
    for (int k = 0;;) {
        const Entry& e = t.code[in.look(17)]; int run = e.run, level = e.level; if (e.kind == None || in.over) return false; in.take(e.bits);
        if (e.kind == End) break;
        if (e.kind == Escape) { const uint32_t v = in.take(16); run = int(v >> 10); level = int((v & 0x3ff) ^ 0x200) - 0x200; }
        k += run + 1; if (k > 63) return false;
        const int at = zigzag[k]; f[at] = float(level * weight[at] * scale) / 8; flat = false;
    }
    if (flat) { const uint8_t v = byte(f[0] / 8 + 128); for (int y = 0; y < 8; ++y) std::memset(to + y * stride, v, 8); return true; }
    float rows[64];
    for (int v = 0; v < 8; ++v) for (int x = 0; x < 8; ++x) { float s = 0; for (int u = 0; u < 8; ++u) s += t.wave[x][u] * f[v * 8 + u]; rows[v * 8 + x] = s; }
    for (int y = 0; y < 8; ++y) for (int x = 0; x < 8; ++x) { float s = 128; for (int v = 0; v < 8; ++v) s += t.wave[y][v] * rows[v * 8 + x]; to[y * stride + x] = byte(s); }
    return true;
}
}

bool unpack(const uint8_t* data, size_t bytes, Picture& to) {
    if (bytes < 8 || half(data + 2) != 0x3800 || half(data + 6) != 2 || to.wide <= 0 || to.high <= 0) return false;
    const int scale = half(data + 4), across = (to.wide + 15) / 16, down = (to.high + 15) / 16, w = across * 16; Bits in{data + 8, data + bytes};
    to.y.assign(size_t(w) * down * 16, 0); to.cb.assign(size_t(w) * down * 4, 128); to.cr = to.cb;
    for (int x = 0; x < across; ++x) for (int y = 0; y < down; ++y) {               // column by column
        uint8_t* const l = &to.y[size_t(y) * 16 * w + x * 16]; const size_t c = size_t(y) * 8 * (w / 2) + x * 8;
        if (!block(in, scale, &to.cr[c], w / 2) || !block(in, scale, &to.cb[c], w / 2) || !block(in, scale, l, w) || !block(in, scale, l + 8, w) || !block(in, scale, l + 8 * w, w) || !block(in, scale, l + 8 * w + 8, w)) return false;
    }
    return true;
}

std::vector<uint8_t> Picture::rgb() const {
    const int w = (wide + 15) / 16 * 16, cw = w / 2, ch = (high + 15) / 16 * 8; std::vector<uint8_t> out(size_t(wide) * high * 3); uint8_t* o = out.data();
    for (int j = 0; j < high; ++j) {
        const int far = std::clamp(j / 2 + (j & 1 ? 1 : -1), 0, ch - 1) * cw, near = j / 2 * cw;       // each colour sample lies in the middle of four pixels
        for (int i = 0; i < wide; ++i, o += 3) {
            const int a = i / 2, b = std::clamp(a + (i & 1 ? 1 : -1), 0, cw - 1); auto mix = [&](const std::vector<uint8_t>& c) { return (9 * c[near + a] + 3 * c[near + b] + 3 * c[far + a] + c[far + b]) / 16.0f - 128; };
            const float l = y[size_t(j) * w + i], u = mix(cb), v = mix(cr); o[0] = byte(l + 1.402f * v); o[1] = byte(l - 0.344136f * u - 0.714136f * v); o[2] = byte(l + 1.772f * u);
        }
    }
    return out;
}

void from_iso(const uint8_t* data, uint8_t* raw) {
    std::memset(raw, 0, RawSector); raw[0] = 1; raw[15] = 2; std::memcpy(raw + 24, data, 2048); int like = 0;
    for (int g = 0; g < 16; ++g) { const uint8_t* const p = data + g * 128; like += !std::memcmp(p, p + 4, 4) && !std::memcmp(p + 8, p + 12, 4) && std::any_of(p, p + 128, [](uint8_t b) { return b != 0; }); }      // each group says its settings twice
    if (like >= 14 && word(data) != 0x80010160) raw[18] = 0x64;
}

// One channel of a sector's first groups. old: the two samples before, newest first. Get: called with each sample
namespace {
constexpr int K0[4] = {0, 60, 115, 98}, K1[4] = {0, 0, -52, -55};
struct Unit { int filter, down; const uint8_t* p; int u; int step(int i) const { const int n = p[16 + i * 4 + u / 2] >> (u & 1) * 4 & 15; return ((n ^ 8) - 8) * 4096 / (1 << down); } };
Unit unit(const uint8_t* raw, int number) { const uint8_t* const p = raw + 24 + number / 8 * 128; const int u = number % 8, head = p[4 + u]; return {head >> 4 & 3, (head & 15) > 12 ? 9 : head & 15, p, u}; }
}

// The hole at the end of the last sector of an .iso, 1/9 of it: the samples that fit best between those before and after it. "Best": least surprise for a predictor made from the sound before
// (autoregressive interpolation). What follows depends on the hole's last two samples, because each sample of XA sound is stored as a step from the two before; that is taken into account.
void XaSound::bridge(const uint8_t* next, int c) {
    constexpr int Look = 2048, Order = 32, After = 336; std::vector<int16_t>& had = past[c]; const int hole = 2 * 8 * 28 / channels, n = hole; if (int(had.size()) < Order * 2) { had.insert(had.end(), size_t(n), 0); return; }
    const int look = std::min(Look, int(had.size())); std::vector<double> w(static_cast<size_t>(look)), r(Order + 1), a(Order + 1), old; double sum = 0;
    for (int i = 0; i < look; ++i) { w[size_t(i)] = had[had.size() - size_t(look) + size_t(i)] * (0.5 - 0.5 * std::cos((i + 0.5) / look * 6.283185307)); sum += w[size_t(i)] * w[size_t(i)]; }
    if (sum < look * 4.0) { had.insert(had.end(), size_t(n), 0); return; }
    for (int k = 0; k <= Order; ++k) for (int i = k; i < look; ++i) r[size_t(k)] += w[size_t(i)] * w[size_t(i - k)];
    r[0] *= 1.0001; double left = r[0]; a[0] = 1;       // Levinson: e[t] = sum of a[k] x[t-k]
    for (int m = 1; m <= Order; ++m) { double v = r[size_t(m)]; for (int k = 1; k < m; ++k) v += a[size_t(k)] * r[size_t(m - k)]; v = -v / left; old = a; for (int k = 1; k < m; ++k) a[size_t(k)] = old[size_t(k)] + v * old[size_t(m - k)]; a[size_t(m)] = v; left *= 1 - v * v; }
    // x: the last Order samples, the hole (0 for now), what follows if the hole ends with 0, 0; by[]: what follows more, for each 1 of the last sample and the one before it
    std::vector<double> x(size_t(Order + n + After)), by[2] = {std::vector<double>(After), std::vector<double>(After)}; for (int i = 0; i < Order; ++i) x[size_t(i)] = had[had.size() - size_t(Order) + size_t(i)];
    { double s[3][2] = {{0, 0}, {1, 0}, {0, 1}}; for (int t = 0; t < After; ++t) { const Unit u = unit(next, t / 28 * channels + c); for (int q = 0; q < 3; ++q) { const double v = (q ? 0 : u.step(t % 28)) + (s[q][0] * K0[u.filter] + s[q][1] * K1[u.filter]) / 64; s[q][1] = s[q][0]; s[q][0] = v; (q ? by[q - 1][size_t(t)] : x[size_t(Order + n + t)]) = v; } } }
    const int rows = n + After; std::vector<double> e(static_cast<size_t>(rows)); for (int t = 0; t < rows; ++t) for (int k = 0; k <= Order; ++k) e[size_t(t)] += a[size_t(k)] * x[size_t(Order + t - k)];
    std::vector<double> wide[2]; for (int q = 0; q < 2; ++q) { std::vector<double> one(static_cast<size_t>(rows)); one[size_t(n - 1 - q)] = 1; for (int t = 0; t < After; ++t) one[size_t(n + t)] = by[q][size_t(t)]; wide[q].resize(size_t(rows)); for (int t = n - 1 - q; t < rows; ++t) for (int k = 0; k <= std::min(Order, t); ++k) wide[q][size_t(t)] += a[size_t(k)] * one[size_t(t - k)]; }
    std::vector<double> same(Order + 1); for (int k = 0; k <= Order; ++k) for (int i = k; i <= Order; ++i) same[size_t(k)] += a[size_t(i)] * a[size_t(i - k)];
    std::vector<double> N(size_t(n) * size_t(n)), g(static_cast<size_t>(n)); const auto at = [&](int i, int j) -> double& { return N[size_t(i) * size_t(n) + size_t(j)]; };
    for (int i = 0; i < n; ++i) {
        if (i < n - 2) { for (int j = std::max(0, i - Order); j <= i; ++j) at(i, j) = same[size_t(i - j)]; for (int k = 0; k <= Order && i + k < rows; ++k) g[size_t(i)] -= a[size_t(k)] * e[size_t(i + k)]; continue; }
        const auto& mine = wide[n - 1 - i]; for (int t = i; t < rows; ++t) g[size_t(i)] -= mine[size_t(t)] * e[size_t(t)];
        for (int j = 0; j < std::min(i, n - 2); ++j) for (int k = std::max(0, i - j); k <= Order && j + k < rows; ++k) at(i, j) += a[size_t(k)] * mine[size_t(j + k)];
        for (int j = n - 2; j <= i; ++j) for (int t = j; t < rows; ++t) at(i, j) += mine[size_t(t)] * wide[n - 1 - j][size_t(t)];
    }
    for (int i = 0; i < n; ++i) {                       // Cholesky, row by row
        for (int j = 0; j <= i; ++j) { double v = at(i, j); const double *const p = &at(i, 0), *const q = &at(j, 0); for (int k = 0; k < j; ++k) v -= p[k] * q[k]; at(i, j) = i == j ? std::sqrt(std::max(v, 1e-9)) : v / at(j, j); }
    }
    for (int i = 0; i < n; ++i) { for (int k = 0; k < i; ++k) g[size_t(i)] -= at(i, k) * g[size_t(k)]; g[size_t(i)] /= at(i, i); }
    for (int i = n; i--;) { for (int k = i + 1; k < n; ++k) g[size_t(i)] -= at(k, i) * g[size_t(k)]; g[size_t(i)] /= at(i, i); }
    for (double v : g) had.push_back(int16_t(std::lround(std::clamp(v, -32768.0, 32767.0))));
}
void XaSound::finish(std::vector<int16_t>& out) { out.insert(out.end(), late.begin(), late.end()); late.clear(); }

bool XaSound::sector(const uint8_t* raw, std::vector<int16_t>& out, int coding) {
    const bool cut = raw[0] == 1; if (!cut) coding = raw[19];
    if (!(raw[18] & 4) || coding & 0x10) return false;                      // not sound, or the 8-bit kind, which this game has none of
    channels = coding & 1 ? 2 : 1; rate = coding & 4 ? 18900 : 37800; const size_t all = 18 * 8 * 28;
    if (cut && !late.empty()) for (int c = 0; c < channels; ++c) {
        bridge(raw, c); auto& had = past[c]; const size_t hole = 2 * 8 * 28 / size_t(channels), from = had.size() - hole; for (size_t i = 0; i < hole; ++i) late[all - 448 + i * size_t(channels) + size_t(c)] = had[from + i];
        before[c][0] = had.back(); before[c][1] = had[had.size() - 2];
    }
    finish(out); std::vector<int16_t>& to = cut ? late : out; const size_t begin = to.size(); to.resize(begin + all);
    for (int k = 0; k < (cut ? 16 : 18) * 8; ++k) {
        const Unit u = unit(raw, k); const int c = channels == 2 ? k & 1 : 0; int32_t* const old = before[c]; size_t at = begin + (channels == 2 ? size_t(k / 2 * 56 + c) : size_t(k * 28));
        for (int i = 0; i < 28; ++i, at += size_t(channels)) { const int32_t s = std::clamp(u.step(i) + ((old[0] * K0[u.filter] + old[1] * K1[u.filter] + 32) >> 6), -32768, 32767); old[1] = old[0]; old[0] = s; to[at] = int16_t(s); if (cut) past[c].push_back(int16_t(s)); }
    }
    if (cut) for (auto& p : past) if (p.size() > 8192) p.erase(p.begin(), p.end() - 4096);
    return true;
}

bool Clip::sector(const uint8_t* raw, std::vector<int16_t>& out) {
    next += apart; const uint8_t* const d = raw + 24;
    if (raw[18] & 4) { if (raw[17] == channel || raw[0] == 1) xa.sector(raw, out, apart == 16 ? 5 : 4); return true; }
    if (half(d) == 0x0160 && (half(d + 2) >> 10 & 31) == channel) { xa.finish(out); return false; }
    xa.finish(out); out.insert(out.end(), 18 * 8 * 28, 0); return true;          // a scratch: silence, as long as what was there
}

void Movie::sector(const uint8_t* raw) {
    if (xa.sector(raw, sound, 1)) { silent = 0; return; }
    if (++silent == 8) { silent = 0; xa.finish(sound); sound.insert(sound.end(), 18 * 8 * 28, 0); }      // a scratch, or an .iso made without the sound: the pictures keep their time
    const uint8_t* const d = raw + 24; if (raw[18] & 0x20 || word(d) != 0x80010160) return;
    const int part = half(d + 4);
    if (int(word(d + 8)) != number) { if (parts && have != parts) ++damaged; number = int(word(d + 8)); parts = half(d + 6); bytes = word(d + 12); wide = half(d + 16); high = half(d + 18); have = 0; packed.assign(size_t(parts) * 2016, 0); }
    if (part >= parts) return;
    std::memcpy(&packed[size_t(part) * 2016], d + 32, 2016);
    if (++have == parts) { Picture p; p.number = number; p.wide = wide; p.high = high; if (wide <= 1024 && high <= 512 && unpack(packed.data(), std::min(bytes, packed.size()), p)) pictures.push_back(std::move(p)); else ++damaged; }
}
}
