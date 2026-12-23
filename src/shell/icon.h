// The Windows icon: the golden Atlantean "A" from the game's own lettering, taken from the player's disc and put into a program's resources.
#pragma once
#include <windows.h>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
using Bytes = std::vector<uint8_t>;

// EDL type 2, the game's packing: bits are taken lowest first from big-endian words. Stops at the end of the input.
inline Bytes unpack_edl(const uint8_t *in, size_t size) {
    size_t at = 12; uint64_t bits = 0; unsigned have = 0; bool over = false; Bytes out;
    auto take = [&](unsigned n) {
        if (have < n) { if (at + 4 > size) { over = true; return 0u; } bits |= uint64_t(uint32_t(in[at]) << 24 | in[at + 1] << 16 | in[at + 2] << 8 | in[at + 3]) << have; at += 4; have += 32; }
        const unsigned v = unsigned(bits & ((1ull << n) - 1)); bits >>= n; have -= n; return v;
    };
    while (!over && out.size() < 1 << 20) {
        if (!take(1)) { out.push_back(uint8_t(take(8))); continue; }
        unsigned length, high = 0; bool has_high = true;
        if (!take(1)) {
            const unsigned a = take(1); length = take(1) ? (a + 3) * 2 + take(1) : a + 4;
            if (length == 9) { for (unsigned n = take(4) * 4 + 12; n; --n) out.push_back(uint8_t(take(8))); continue; }
        } else if (!take(1)) { length = 2; has_high = false; }
        else if (!take(1)) length = 3;
        else { length = take(8); if (!length) break; length += 8; }
        if (has_high && take(1)) {
            high = take(1);
            if (take(1)) { high = high * 2 + take(1) + 4; if (!take(1)) high = high * 2 + take(1); }
            else if (!high) high = take(1) + 2;
        }
        const size_t back = high * 256 + take(8) + 1; if (back > out.size()) return {};
        for (; length; --length) out.push_back(out[out.size() - back]);
    }
    return over ? Bytes{} : out;
}

struct Picture { int size; std::vector<uint8_t> bgra; };
// The letter is 32 x 32 with 16 colours, 64 points into a page 128 wide; colour 0 is clear.
inline Picture spiral(const Bytes &page, const uint8_t *palette) {
    Picture p{32, Bytes(32 * 32 * 4)}; if (page.size() < 32 * 64) return {};
    for (int y = 0; y < 32; ++y) for (int x = 0; x < 32; ++x) {
        const int i = page[size_t(y * 64 + 32 + x / 2)] >> (x & 1) * 4 & 15, c = palette[i * 2] | palette[i * 2 + 1] << 8; uint8_t *to = &p.bgra[size_t(y * 32 + x) * 4]; if (!c) continue;
        to[0] = uint8_t((c >> 10 & 31) * 255 / 31); to[1] = uint8_t((c >> 5 & 31) * 255 / 31); to[2] = uint8_t((c & 31) * 255 / 31); to[3] = 255;
    }
    return p;
}
// Another size in the letter's own points, stairs and all: each new point takes the one its middle falls on, nothing is blended.
inline Picture stepped(const Picture &from, int size) {
    Picture p{size, Bytes(size_t(size * size) * 4)}; const int n = from.size;
    for (int y = 0; y < size; ++y) for (int x = 0; x < size; ++x) std::memcpy(&p.bgra[size_t(y * size + x) * 4], &from.bgra[size_t((y * 2 + 1) * n / (size * 2) * n + (x * 2 + 1) * n / (size * 2)) * 4], 4);
    return p;
}
inline Bytes icon_image(const Picture &p) {             // a bitmap header with twice the height, colours from the bottom up, then a mask
    const int n = p.size, row = (n + 31) / 32 * 4; BITMAPINFOHEADER h{}; h.biSize = sizeof h; h.biWidth = n; h.biHeight = n * 2; h.biPlanes = 1; h.biBitCount = 32;
    Bytes b(sizeof h + size_t(n * n) * 4 + size_t(row * n)); std::memcpy(b.data(), &h, sizeof h);
    for (int y = 0; y < n; ++y) {
        std::memcpy(&b[sizeof h + size_t((n - 1 - y) * n) * 4], &p.bgra[size_t(y * n) * 4], size_t(n) * 4);
        for (int x = 0; x < n; ++x) if (p.bgra[size_t(y * n + x) * 4 + 3] < 128) b[sizeof h + size_t(n * n) * 4 + size_t((n - 1 - y) * row + x / 8)] |= uint8_t(0x80 >> (x & 7));
    }
    return b;
}
// As an .ico file, for the game's window
inline Bytes icon_file(const Picture &p) {
    const int sizes[] = {256, 96, 64, 48, 32, 24, 16}; Bytes head = {0, 0, 1, 0, 7, 0}, body;
    for (int n : sizes) {
        const Bytes b = icon_image(stepped(p, n)); const uint32_t s = uint32_t(b.size()), at = uint32_t(6 + 7 * 16 + body.size());
        const uint8_t e[16] = {uint8_t(n), uint8_t(n), 0, 0, 1, 0, 32, 0, uint8_t(s), uint8_t(s >> 8), uint8_t(s >> 16), uint8_t(s >> 24), uint8_t(at), uint8_t(at >> 8), uint8_t(at >> 16), uint8_t(at >> 24)};
        head.insert(head.end(), e, e + 16); body.insert(body.end(), b.begin(), b.end());
    }
    head.insert(head.end(), body.begin(), body.end()); return head;
}
// Takes out the icons a program has and puts this one in.
inline bool set_icon(const wchar_t *program, const Picture &letter) {
    struct Old { std::wstring name; WORD id, language; }; std::vector<Old> old;
    if (HMODULE m = LoadLibraryExW(program, nullptr, LOAD_LIBRARY_AS_DATAFILE)) {
        EnumResourceNamesW(m, reinterpret_cast<LPCWSTR>(RT_GROUP_ICON), [](HMODULE h, LPCWSTR type, LPWSTR name, LONG_PTR to) -> BOOL {
            return EnumResourceLanguagesW(h, type, name, [](HMODULE, LPCWSTR, LPCWSTR n, WORD language, LONG_PTR list) -> BOOL {
                const bool number = IS_INTRESOURCE(n); reinterpret_cast<std::vector<Old> *>(list)->push_back({number ? L"" : n, number ? WORD(ULONG_PTR(n)) : WORD(0), language}); return TRUE; }, to); }, LONG_PTR(&old));
        FreeLibrary(m);
    }
    HANDLE u = BeginUpdateResourceW(program, FALSE); if (!u) return false;
    const LPCWSTR group = reinterpret_cast<LPCWSTR>(RT_GROUP_ICON), icon = reinterpret_cast<LPCWSTR>(RT_ICON);
    for (auto &o : old) UpdateResourceW(u, group, o.name.empty() ? MAKEINTRESOURCEW(o.id) : o.name.c_str(), o.language, nullptr, 0);     // only what is there: anything else spoils the whole change
    const int sizes[] = {256, 96, 64, 48, 32, 24, 16}; Bytes list = {0, 0, 1, 0, 7, 0}; bool ok = true; WORD id = 101;
    for (int n : sizes) {
        Bytes b = icon_image(stepped(letter, n)); const uint32_t s = uint32_t(b.size()); ok &= !!UpdateResourceW(u, icon, MAKEINTRESOURCEW(id), 0, b.data(), s);
        const uint8_t e[14] = {uint8_t(n), uint8_t(n), 0, 0, 1, 0, 32, 0, uint8_t(s), uint8_t(s >> 8), uint8_t(s >> 16), uint8_t(s >> 24), uint8_t(id), uint8_t(id >> 8)}; list.insert(list.end(), e, e + 14); ++id;
    }
    ok &= !!UpdateResourceW(u, group, MAKEINTRESOURCEW(1), 0, list.data(), DWORD(list.size())); return EndUpdateResourceW(u, !ok) && ok;
}
