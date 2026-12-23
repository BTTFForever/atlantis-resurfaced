// Atlantis.exe: starts the game from the player's own disc, USA or Europe.
// First run: asks for the disc image (.cue, .bin, .img, .iso). It is recognised by the game program on it, not by the whole
// image, so a copy from a worn disc still counts if its program is intact. Then the matching program is started:
//   usa\Atlantis.exe   or   europe\Atlantis-Europe.exe   with --disc <image>
// Saves are in %APPDATA%\Atlantis\saves. Cards in a "saves" folder beside this program are copied there once, if there are none yet.
// The window's icon is made from the disc once, icon.ico beside the choice: it is the game's art, so our programs come without it.
// Its messages go to log.txt beside the choice, the time before that to log-before.txt.
// The choice is kept in %APPDATA%\Atlantis\disc.txt.   --choose  ask again   <image>  play this one from now on   --check <image>  only report (exit 0 usa, 1 europe, 2 no)
//   --icon <image> <program>...  puts the game's icon, made from the disc, into these programs (not itself while it runs)
// For tests: ATLANTIS_DATA = folder used instead of %APPDATA%\Atlantis; everything after "--" goes to the game.
#ifndef UNICODE
#define UNICODE
#endif
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <bcrypt.h>
#include <commdlg.h>
#include <shellapi.h>
#include <shlobj.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
#include <algorithm>
#include "icon.h"
namespace fs = std::filesystem;

static const wchar_t TITLE[] = L"Atlantis: ReSurfaced";
struct Release { const wchar_t *name, *program; const char *boot, *sha1; uint32_t letters, colours; };     // where GFXFILE.BIN has the golden letters
static const Release RELEASES[] = {
    {L"USA", L"usa\\Atlantis.exe", "SCUS_946.36", "2624afb5283fe42dd6a651401532d0a36dadb7b4", 0x1c97c28, 0x1c989fc},
    {L"Europe", L"europe\\Atlantis-Europe.exe", "SCES_035.33", "c857f7dcf60e3c49f4850231ac4c6dc516dd67de", 0x1c6e428, 0x1c6f1fc},
};

// The data track of an image, as 2048-byte sectors.
struct Image {
    std::ifstream f; int raw = 0, head = 0;
    bool open(const fs::path &p) {
        f.open(p, std::ios::binary); if (!f) return false;
        static const struct { int raw, head; } kinds[] = {{2352, 24}, {2352, 16}, {2048, 0}, {2336, 8}};
        for (auto k : kinds) { raw = k.raw; head = k.head; Bytes b = read(16, 1); if (b.size() == 2048 && !std::memcmp(&b[1], "CD001", 5)) return true; }
        return false;
    }
    Bytes read(uint32_t sector, uint32_t count) {
        Bytes out(size_t(count) * 2048); f.clear();
        for (uint32_t i = 0; i < count; ++i) {
            f.seekg(std::streamoff(sector + i) * raw + head);
            if (!f.read(reinterpret_cast<char *>(&out[size_t(i) * 2048]), 2048)) return {};
        }
        return out;
    }
    // From the top folder: the whole file, or some bytes of it
    Bytes file(const std::string &name, uint32_t from = 0, uint32_t wanted = 0) {
        Bytes v = read(16, 1); if (v.empty()) return {};
        auto u32 = [](const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | uint32_t(p[3]) << 24; };
        uint32_t size = u32(&v[156 + 10]); if (size > 1 << 20) return {};
        Bytes d = read(u32(&v[156 + 2]), (size + 2047) / 2048);
        for (size_t o = 0; o + 33 < d.size();) {
            uint8_t len = d[o]; if (!len) { o = (o / 2048 + 1) * 2048; continue; }
            uint8_t n = d[o + 32]; if (o + 33 + n > d.size()) break;
            std::string s(reinterpret_cast<char *>(&d[o + 33]), n); s = s.substr(0, s.find(';'));
            if (!_stricmp(s.c_str(), name.c_str())) {
                uint32_t bytes = u32(&d[o + 10]), sector = u32(&d[o + 2]);
                if (wanted) { if (from + wanted > bytes) return {}; Bytes r = read(sector + from / 2048, (from % 2048 + wanted + 2047) / 2048); return r.empty() ? r : Bytes(r.begin() + from % 2048, r.begin() + from % 2048 + wanted); }
                if (bytes > 16u << 20) return {};
                Bytes r = read(u32(&d[o + 2]), (bytes + 2047) / 2048); if (r.size() >= bytes) r.resize(bytes); return r;
            }
            o += len;
        }
        return {};
    }
};

static std::string sha1(const Bytes &b) {
    BCRYPT_ALG_HANDLE a; uint8_t h[20]; char s[41] = {};
    if (BCryptOpenAlgorithmProvider(&a, BCRYPT_SHA1_ALGORITHM, nullptr, 0)) return {};
    NTSTATUS r = BCryptHash(a, nullptr, 0, const_cast<uint8_t *>(b.data()), ULONG(b.size()), h, 20); BCryptCloseAlgorithmProvider(a, 0);
    if (r) return {};
    for (int i = 0; i < 20; ++i) std::snprintf(s + i * 2, 3, "%02x", h[i]);
    return s;
}

static fs::path dataTrack(const fs::path &p) {                  // the first FILE of a .cue
    if (_wcsicmp(p.extension().c_str(), L".cue")) return p;
    std::ifstream f(p); std::string l;
    while (std::getline(f, l)) {
        size_t a = l.find('"'), b = l.rfind('"');
        if (l.find("FILE") != std::string::npos && a != std::string::npos && b > a) {
            std::string s = l.substr(a + 1, b - a - 1);
            for (UINT cp : {UINT(CP_UTF8), UINT(CP_ACP)}) {
                int n = MultiByteToWideChar(cp, MB_ERR_INVALID_CHARS, s.c_str(), -1, nullptr, 0); if (!n) continue;
                std::wstring w(n, 0); MultiByteToWideChar(cp, 0, s.c_str(), -1, &w[0], n); w.resize(n - 1);
                std::error_code e; if (fs::exists(p.parent_path() / w, e)) return p.parent_path() / w;
            }
        }
    }
    return {};
}

static const Release *recognise(const fs::path &p, std::wstring &why) {
    fs::path t = dataTrack(p); Image im;
    if (t.empty()) { why = L"The .bin file named in that .cue file isn't beside it."; return nullptr; }
    if (!im.open(t)) { why = L"That file isn't a PlayStation disc image."; return nullptr; }
    for (auto &r : RELEASES) {
        Bytes b = im.file(r.boot); if (b.empty()) continue;
        if (sha1(b) == r.sha1) return &r;
        why = std::wstring(L"This is the ") + r.name + L" release, but its game program is damaged or changed, so it can't be used.";
        return nullptr;
    }
    why = L"That disc isn't Atlantis: The Lost Empire. The USA (SCUS-94636) and Europe (SCES-03533) releases work.";
    return nullptr;
}

static fs::path choose() {
    wchar_t name[4096] = {}; OPENFILENAMEW o = {}; o.lStructSize = sizeof o; o.lpstrFile = name; o.nMaxFile = 4096;
    o.lpstrFilter = L"Disc images (*.cue;*.bin;*.img;*.iso)\0*.cue;*.bin;*.img;*.iso\0All files\0*.*\0";
    o.lpstrTitle = L"Atlantis: ReSurfaced - choose your Atlantis: The Lost Empire disc image (USA or Europe)";
    o.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY;
    return GetOpenFileNameW(&o) ? fs::path(name) : fs::path();
}

// The game's icon, from the disc; empty if it isn't there
static Picture letter_on(const fs::path &disc) {
    std::wstring why; const Release *r = recognise(disc, why); if (!r) return {};
    Image im; if (!im.open(dataTrack(disc))) return {};
    const Bytes packed = im.file("GFXFILE.BIN", r->letters, r->colours - r->letters), colours = im.file("GFXFILE.BIN", r->colours, 32);
    if (packed.size() < 16 || std::memcmp(packed.data(), "EDL", 3) || colours.size() != 32) return {};
    return spiral(unpack_edl(packed.data(), packed.size()), colours.data());
}
// Gives programs that icon: exit 0 if all is well
static int icons(const fs::path &disc, wchar_t **programs, int count) {
    const Picture letter = letter_on(disc); if (letter.bgra.empty()) return 3;
    for (int i = 0; i < count; ++i) if (!set_icon(programs[i], letter)) return 4;
    return 0;
}

static std::wstring extra;                              // test arguments for the game
static int start(const Release &r, const fs::path &disc, const fs::path &here, const fs::path &folder) {
    fs::path exe = here / r.program; std::error_code e;
    if (!fs::exists(exe, e)) { MessageBoxW(nullptr, (std::wstring(L"The ") + r.name + L" part of the game is missing:\n" + exe.wstring()).c_str(), TITLE, MB_ICONERROR); return 3; }
    std::wstring line = L"\"" + exe.wstring() + L"\" --disc \"" + disc.wstring() + L"\"" + extra;
    fs::create_directories(folder, e); fs::rename(folder / L"log.txt", folder / L"log-before.txt", e);
    for (const wchar_t *c : {L"card1.mcd", L"card2.mcd"}) if (fs::exists(here / L"saves" / c, e) && !fs::exists(folder / L"saves" / c, e)) { fs::create_directories(folder / L"saves", e); fs::copy_file(here / L"saves" / c, folder / L"saves" / c, e); }
    if (!fs::exists(folder / L"icon.ico", e)) if (const Picture letter = letter_on(disc); !letter.bgra.empty()) { const Bytes b = icon_file(letter); std::ofstream(folder / L"icon.ico", std::ios::binary).write(reinterpret_cast<const char *>(b.data()), std::streamsize(b.size())); }     // for the game's window
    SECURITY_ATTRIBUTES sa = {sizeof sa, nullptr, TRUE}; HANDLE log = CreateFileW((folder / L"log.txt").c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, &sa, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    STARTUPINFOW si = {}; si.cb = sizeof si; PROCESS_INFORMATION pi; const bool logged = log != INVALID_HANDLE_VALUE;
    if (logged) { si.dwFlags = STARTF_USESTDHANDLES; si.hStdOutput = si.hStdError = log; }
    const BOOL started = CreateProcessW(exe.c_str(), &line[0], nullptr, nullptr, logged, CREATE_NO_WINDOW, nullptr, exe.parent_path().c_str(), &si, &pi); if (logged) CloseHandle(log);
    if (!started) {
        MessageBoxW(nullptr, L"The game could not be started.", TITLE, MB_ICONERROR); return 3; }
    AllowSetForegroundWindow(pi.dwProcessId); CloseHandle(pi.hThread); CloseHandle(pi.hProcess); return 0;
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR all, int) {
    int n; wchar_t **v = CommandLineToArgvW(GetCommandLineW(), &n); std::wstring why, tail = all;
    if (size_t at = tail.find(L"-- "); at != tail.npos && (!at || tail[at - 1] == L' ')) extra = tail.substr(at + 2);
    if (n > 2 && !wcscmp(v[1], L"--check")) { const Release *r = recognise(v[2], why); return r ? int(r - RELEASES) : 2; }
    if (n > 1 && !wcscmp(v[1], L"--icon")) return n > 3 ? icons(v[2], v + 3, n - 3) : 2;
    wchar_t self[32768]; GetModuleFileNameW(nullptr, self, 32768); fs::path here = fs::path(self).parent_path(), keep;
    PWSTR ap = nullptr; if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, nullptr, &ap))) keep = fs::path(ap) / L"Atlantis" / L"disc.txt";
    if (const wchar_t *t = _wgetenv(L"ATLANTIS_DATA")) keep = fs::path(t) / L"disc.txt";
    CoTaskMemFree(ap); fs::path disc; std::error_code e;
    if (!(n > 1 && !wcscmp(v[1], L"--choose"))) { std::ifstream f(keep, std::ios::binary); std::string s((std::istreambuf_iterator<char>(f)), {}); if (!s.empty()) disc = fs::u8path(s); }
    if (n == 2 && v[1][0] != L'-') {                        // a disc image alone, as a game launcher may give it
        fs::path given = fs::absolute(v[1], e);
        if (const Release *r = recognise(given, why)) { fs::create_directories(keep.parent_path(), e); std::ofstream(keep, std::ios::binary) << given.u8string(); return start(*r, given, here, keep.parent_path()); }
        MessageBoxW(nullptr, why.c_str(), TITLE, MB_ICONINFORMATION); disc.clear();
    }
    if (!disc.empty() && fs::exists(disc, e)) if (const Release *r = recognise(disc, why)) return start(*r, disc, here, keep.parent_path());
    for (;;) {
        disc = choose(); if (disc.empty()) return 0;
        if (const Release *r = recognise(disc, why)) {
            fs::create_directories(keep.parent_path(), e); std::ofstream(keep, std::ios::binary) << disc.u8string();
            return start(*r, disc, here, keep.parent_path());
        }
        if (MessageBoxW(nullptr, why.c_str(), TITLE, MB_RETRYCANCEL | MB_ICONINFORMATION) != IDRETRY) return 0;
    }
}
