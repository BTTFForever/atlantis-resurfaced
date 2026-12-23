// Atlantis: ReSurfaced. Starts the game from the player's own disc, USA or Europe: the code of both is in this one program (CMakeLists.txt builds it twice).
// First run: copies the player's CD (cd.cpp) to %APPDATA%\Atlantis\disc, or asks for a disc image (.cue, .chd, .bin, .img, .iso). It is recognised by the game program on it, not by the whole
// image, so a copy from a worn disc still counts if its program is intact.
// Or it plays from the disc in the drive; the choice is then the drive, D:\ for example.
// The choice is kept in %APPDATA%\Atlantis\disc.txt, messages go to log.txt beside it, the time before that to log-before.txt.
// Saves are in %APPDATA%\Atlantis\saves. Cards in a "saves" folder beside this program are copied there once, if there are none yet.
// The window's icon is made from the disc once, icon.ico beside the choice: it is the game's art, so our program comes without it.
//   --choose  ask again   <image>  play this one from now on   --check <image>  only report (exit 0 USA, 1 Europe, 2 no)
//   --icon <image> <program>...  puts the game's icon, made from the disc, into these programs (not itself while it runs)
//   --copy-disc <file>  copies the CD in the first drive that has one, without questions (exit 0 complete, 1 with holes from scratches, 2 no)
//   --disc <image>  play this one, remember nothing, messages to where they go already   --memcard-dir <folder>  the card files
//   Tests: --hidden-window, --control-port N (control.cpp); ATLANTIS_TEST_PORT=N is both. ATLANTIS_DATA: folder used instead of %APPDATA%\Atlantis
#ifndef UNICODE
#define UNICODE
#endif
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <bcrypt.h>
#include <commctrl.h>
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
#include <thread>
#include "cd.h"
#include "icon.h"
#include "options.h"
#define shell shell_usa                                 // either region's will do
#include "disc.h"
#undef shell
namespace shell_usa { int play(); } namespace shell_eu { int play(); }
program::Options program::options;
namespace fs = std::filesystem;

static const wchar_t TITLE[] = L"Atlantis: ReSurfaced";
struct Release { const wchar_t *name; int (*play)(); const char *boot, *sha1; uint32_t letters, colours; };     // where GFXFILE.BIN has the golden letters
static const Release RELEASES[] = {
    {L"USA", shell_usa::play, "SCUS_946.36", "2624afb5283fe42dd6a651401532d0a36dadb7b4", 0x1c97c28, 0x1c989fc},
    {L"Europe", shell_eu::play, "SCES_035.33", "c857f7dcf60e3c49f4850231ac4c6dc516dd67de", 0x1c6e428, 0x1c6f1fc},
};

static std::string utf8(const fs::path &p) { const auto s = p.u8string(); return std::string(s.begin(), s.end()); }
// From the top folder of an image: the whole file, or some bytes of it
static Bytes file_of(shell_usa::Disc &d, const char *name, uint32_t from = 0, uint32_t wanted = 0) {
    uint32_t sector, bytes; if (!d.find(name, sector, bytes) || (wanted ? from + wanted > bytes : bytes > 16u << 20)) return {}; if (!wanted) { from = 0; wanted = bytes; }
    Bytes b((size_t(from) % 2048 + wanted + 2047) / 2048 * 2048); if (!d.data(sector + from / 2048, uint32_t(b.size() / 2048), b.data())) return {};
    return Bytes(b.begin() + from % 2048, b.begin() + from % 2048 + wanted);
}

static std::string sha1(const Bytes &b) {
    BCRYPT_ALG_HANDLE a; uint8_t h[20]; char s[41] = {};
    if (BCryptOpenAlgorithmProvider(&a, BCRYPT_SHA1_ALGORITHM, nullptr, 0)) return {};
    NTSTATUS r = BCryptHash(a, nullptr, 0, const_cast<uint8_t *>(b.data()), ULONG(b.size()), h, 20); BCryptCloseAlgorithmProvider(a, 0);
    if (r) return {};
    for (int i = 0; i < 20; ++i) std::snprintf(s + i * 2, 3, "%02x", h[i]);
    return s;
}

static const Release *recognise(const fs::path &p, std::wstring &why) {
    shell_usa::Disc d;
    if (!d.open(utf8(p))) { why = _wcsicmp(p.extension().c_str(), L".cue") ? L"That file isn't a PlayStation disc image, or it is damaged." : L"The .bin file named in that .cue file isn't beside it, or it isn't a PlayStation disc."; return nullptr; }
    for (auto &r : RELEASES) {
        Bytes b = file_of(d, r.boot); if (b.empty()) continue;
        if (sha1(b) == r.sha1) return &r;
        why = std::wstring(L"This is the ") + r.name + L" release, but its game program is damaged or changed, so it can't be used.";
        return nullptr;
    }
    why = L"That disc isn't Atlantis: The Lost Empire. The USA (SCUS-94636) and Europe (SCES-03533) releases work.";
    return nullptr;
}

static fs::path choose() {
    wchar_t name[4096] = {}; OPENFILENAMEW o = {}; o.lStructSize = sizeof o; o.lpstrFile = name; o.nMaxFile = 4096;
    o.lpstrFilter = L"Disc images (*.cue;*.chd;*.bin;*.img;*.iso)\0*.cue;*.chd;*.bin;*.img;*.iso\0All files\0*.*\0";
    o.lpstrTitle = L"Atlantis: ReSurfaced - choose your Atlantis: The Lost Empire disc image (USA or Europe)";
    o.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY;
    return GetOpenFileNameW(&o) ? fs::path(name) : fs::path();
}

static int ask(const wchar_t *title, const std::wstring &text, const std::vector<TASKDIALOG_BUTTON> &buttons, int standard) {      // the button pressed; IDCANCEL: closed
    TASKDIALOGCONFIG c = {}; c.cbSize = sizeof c; c.dwFlags = TDF_USE_COMMAND_LINKS | TDF_ALLOW_DIALOG_CANCELLATION | TDF_SIZE_TO_CONTENT; c.dwCommonButtons = TDCBF_CANCEL_BUTTON; c.pszWindowTitle = TITLE; c.pszMainInstruction = title; c.pszContent = text.c_str();
    c.cButtons = UINT(buttons.size()); c.pButtons = buttons.data(); c.nDefaultButton = standard; int got = IDCANCEL; TaskDialogIndirect(&c, &got, nullptr, nullptr); return got;
}

// ---- The player's CD, once, into a file of ours
struct Copying { cd::Progress p; std::atomic<bool> over{false}; bool good = false; cd::Drive drive{}; ULONGLONG began = GetTickCount64(); };
static std::wstring thousands(uint32_t n) { std::wstring s = std::to_wstring(n); for (int i = int(s.size()) - 3; i > 0; i -= 3) s.insert(size_t(i), L","); return s; }
static HRESULT CALLBACK each_moment(HWND w, UINT what, WPARAM, LPARAM, LONG_PTR data) {
    Copying &c = *reinterpret_cast<Copying *>(data); enum { Bar = TDM_SET_PROGRESS_BAR_POS };
    if (what == TDN_BUTTON_CLICKED && !c.over) { c.p.stop = true; return S_FALSE; }      // it closes when the drive has come back
    if (what != TDN_TIMER) return S_OK;
    if (c.over) { SendMessageW(w, TDM_CLICK_BUTTON, IDCANCEL, 0); return S_OK; }
    const uint32_t all = std::max(1u, c.p.all.load()), left = c.p.left; static std::wstring before; std::wstring s;
    if (c.p.stop) s = L"Stopping...";
    else if (!c.p.second) { const double part = double(c.p.done) / all, gone = double(GetTickCount64() - c.began) / 1000; s = std::to_wstring(int(part * 100)) + L"% copied"; if (part > 0.05) { const int m = int(gone * (1 - part) / part / 60 + 1); s += L", about " + std::to_wstring(m) + (m == 1 ? L" minute left" : L" minutes left"); } }
    else s = L"Everything that reads well is copied. Trying the scratched places again: " + thousands(left) + L" small pieces left. This can take a while. Cancel stops trying and keeps what there is.";
    if (!c.p.second && left) s += L"\nScratches found. They are left for the end.";
    SendMessageW(w, Bar, WPARAM(double(c.p.done) / all * 100), 0); if (s != before) { before = s; SendMessageW(w, TDM_SET_ELEMENT_TEXT, TDE_CONTENT, LPARAM(s.c_str())); }
    return S_OK;
}
static bool copy_shown(Copying &c, const fs::path &to, std::vector<uint32_t> &missing) {
    std::thread t([&] { c.good = cd::copy(c.drive, to.wstring(), missing, c.p); c.over = true; });
    TASKDIALOGCONFIG d = {}; d.cbSize = sizeof d; d.dwFlags = TDF_SHOW_PROGRESS_BAR | TDF_CALLBACK_TIMER | TDF_ALLOW_DIALOG_CANCELLATION | TDF_SIZE_TO_CONTENT; d.dwCommonButtons = TDCBF_CANCEL_BUTTON; d.pszWindowTitle = TITLE;
    const std::wstring title = std::wstring(L"Copying the disc in drive ") + c.drive.letter + L":"; d.pszMainInstruction = title.c_str(); d.pszContent = L"Starting..."; d.pfCallback = each_moment; d.lpCallbackData = LONG_PTR(&c);
    TaskDialogIndirect(&d, nullptr, nullptr, nullptr); t.join(); return c.good;
}
static uint32_t speech_from(const fs::path &image) {        // the first sector of the speech and movies; all before it is the game itself
    shell_usa::Disc d; uint32_t sector = 0, size; return d.open(utf8(image)) && d.find("XADATA.STR", sector, size) ? sector : 0xffffffff;
}
static const Release *in_drive(const cd::Drive &d, std::wstring &why) {
    for (auto &r : RELEASES) {
        std::ifstream f(fs::path(std::wstring(1, d.letter) + L":\\") / r.boot, std::ios::binary); if (!f) continue;
        const Bytes b((std::istreambuf_iterator<char>(f)), {}); if (sha1(b) == r.sha1) return &r;
        why = std::wstring(L"The ") + r.name + L" disc is in drive " + d.letter + L":, but its game program can't be read. Cleaning the disc may help: wipe from the middle straight outward."; return nullptr;
    }
    why = std::wstring(L"The disc in drive ") + d.letter + L": isn't Atlantis: The Lost Empire for PlayStation."; return nullptr;
}
static const Release *find_disc(cd::Drive &drive) {         // asks for it until it is there; nothing: given up
    for (;;) {
        std::wstring why = L"The game disc isn't in any drive. Put it in, wait until the drive is quiet, and try again.";
        for (const cd::Drive &d : cd::drives()) if (const Release *r = in_drive(d, why)) { drive = d; return r; }
        if (program::options.hidden || MessageBoxW(nullptr, why.c_str(), TITLE, MB_RETRYCANCEL | MB_ICONINFORMATION) != IDRETRY) return nullptr;
    }
}
static bool is_drive(const fs::path &p) { return !p.empty() && p == p.root_path(); }
static fs::path copy_disc(const fs::path &folder) {           // empty: not done
    std::wstring why; cd::Drive drive{}; const Release *const r = find_disc(drive); if (!r) return {};
    std::error_code e; const fs::path dir = folder / L"disc", to = dir / (std::wstring(L"Atlantis-") + r->name + L".bin"); fs::path part = to; part += L"~"; fs::create_directories(dir, e);
    for (std::vector<uint32_t> missing;;) {
        Copying c; c.drive = drive;
        if (!copy_shown(c, part, missing)) {
            fs::remove(part, e); if (!c.p.stop) MessageBoxW(nullptr, L"The disc could not be copied. It needs about 330 MB of free space, and the disc has to stay in the drive.", TITLE, MB_ICONWARNING); return {};
        }
        if (missing.empty()) break;
        const uint32_t speech = speech_from(part); const size_t game = size_t(std::lower_bound(missing.begin(), missing.end(), speech) - missing.begin());
        const std::wstring n = thousands(uint32_t(missing.size())) + L" of " + thousands(drive.sectors) + L" small pieces could not be read because of scratches. ";
        const int got = ask(L"The disc is copied, with some holes", n + (game ? L"Some of them belong to the game itself, so a level may look wrong or stop." : L"All of them are in the speech and the movies: the game itself is complete. Here and there a line or a moment of a film will be missing."),
                            {{101, L"Play"}, {102, L"Try those pieces again\nClean the disc first: wipe from the middle straight outward"}}, game ? 102 : 101);
        if (got == 101) break; if (got != 102) { fs::remove(part, e); return {}; }
    }
    if (!recognise(part, why)) { MessageBoxW(nullptr, why.c_str(), TITLE, MB_ICONWARNING); fs::remove(part, e); return {}; }
    fs::remove(to, e); fs::rename(part, to, e); return e ? fs::path() : to;
}
static bool sound_is_cut(const fs::path &image) { shell_usa::Disc d; return d.open(utf8(image)) && d.cut(); }
static fs::path ask_for_disc(const fs::path &folder, bool &quit) {
    for (;;) {
        std::wstring why, there; for (const cd::Drive &d : cd::drives()) if (const Release *r = in_drive(d, why)) { there = std::wstring(L"\nThe ") + r->name + L" disc is in drive " + d.letter + L":. Takes a few minutes and 330 MB; after that the disc isn't needed"; break; }
        if (there.empty()) there = L"\nPut it in a CD or DVD drive. Takes a few minutes and 330 MB; after that the disc isn't needed"; there = L"Copy my game disc" + there;
        const int got = ask(L"Your copy of the game", L"Atlantis: ReSurfaced plays from your own PlayStation disc of Atlantis: The Lost Empire, USA or Europe. This is asked only once.",
                            {{101, there.c_str()}, {103, L"Play from the disc\nNothing is copied, but the disc has to be in the drive every time. Loading takes longer, and at a scratch speech and films can stop for some seconds"},
                             {102, L"Choose a disc image\n.cue, .chd, .bin, .img or .iso"}}, 101);
        if (got == 101) { const fs::path p = copy_disc(folder); if (!p.empty()) return p; continue; }
        if (got == 103) { cd::Drive d{}; if (find_disc(d)) return std::wstring(1, d.letter) + L":\\"; continue; }
        if (got != 102) { quit = true; return {}; }
        const fs::path p = choose(); if (p.empty()) continue;
        if (sound_is_cut(p)) MessageBoxW(nullptr, L"An .iso file has no room for all of the sound. The movies play, but speech and film sound can be rougher or missing. For everything as it should be, copy the disc itself or use a .chd or a .cue with its .bin.", TITLE, MB_ICONINFORMATION);
        return p;
    }
}

// The game's icon, from the disc; empty if it isn't there
static Picture letter_on(const fs::path &disc) {
    std::wstring why; const Release *r = recognise(disc, why); if (!r) return {};
    shell_usa::Disc d; if (!d.open(utf8(disc))) return {};
    const Bytes packed = file_of(d, "GFXFILE.BIN", r->letters, r->colours - r->letters), colours = file_of(d, "GFXFILE.BIN", r->colours, 32);
    if (packed.size() < 16 || std::memcmp(packed.data(), "EDL", 3) || colours.size() != 32) return {};
    return spiral(unpack_edl(packed.data(), packed.size()), colours.data());
}
// Gives programs that icon: exit 0 if all is well
static int icons(const fs::path &disc, wchar_t **programs, int count) {
    const Picture letter = letter_on(disc); if (letter.bgra.empty()) return 3;
    for (int i = 0; i < count; ++i) if (!set_icon(programs[i], letter)) return 4;
    return 0;
}

static int start(const Release &r, const fs::path &disc, const fs::path &here, const fs::path &folder) {
    std::error_code e; fs::create_directories(folder, e); fs::rename(folder / L"log.txt", folder / L"log-before.txt", e);
    if (_wfreopen((folder / L"log.txt").c_str(), L"w", stderr)) std::setvbuf(stderr, nullptr, _IONBF, 0);
    for (const wchar_t *c : {L"card1.mcd", L"card2.mcd"}) if (fs::exists(here / L"saves" / c, e) && !fs::exists(folder / L"saves" / c, e)) { fs::create_directories(folder / L"saves", e); fs::copy_file(here / L"saves" / c, folder / L"saves" / c, e); }
    if (!fs::exists(folder / L"icon.ico", e)) if (const Picture letter = letter_on(disc); !letter.bgra.empty()) { const Bytes b = icon_file(letter); std::ofstream(folder / L"icon.ico", std::ios::binary).write(reinterpret_cast<const char *>(b.data()), std::streamsize(b.size())); }
    program::options.disc = utf8(disc); return r.play();
}

int main(int, char **) {
    int n; wchar_t **v = CommandLineToArgvW(GetCommandLineW(), &n); std::wstring why; program::Options &o = program::options;
    if (n > 2 && !wcscmp(v[1], L"--check")) { const Release *r = recognise(v[2], why); return r ? int(r - RELEASES) : 2; }
    if (n > 2 && !wcscmp(v[1], L"--copy-disc")) {
        const auto d = cd::drives(); std::vector<uint32_t> missing; cd::Progress p; if (d.empty() || !cd::copy(d[0], v[2], missing, p)) return 2;
        for (uint32_t s : missing) std::fprintf(stderr, "missing: sector %u\n", s); return missing.empty() ? 0 : 1;
    }
    if (n > 1 && !wcscmp(v[1], L"--icon")) return n > 3 ? icons(v[2], v + 3, n - 3) : 2;
    wchar_t self[32768]; GetModuleFileNameW(nullptr, self, 32768); const fs::path here = fs::path(self).parent_path(); fs::path folder, given, only; bool ask = false;
    PWSTR ap = nullptr; if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, nullptr, &ap))) folder = fs::path(ap) / L"Atlantis"; CoTaskMemFree(ap);
    if (const wchar_t *t = _wgetenv(L"ATLANTIS_DATA")) folder = t;
    if (const wchar_t *t = _wgetenv(L"ATLANTIS_TEST_PORT")) { o.hidden = true; o.control_port = _wtoi(t); }
    for (int i = 1; i < n; ++i) {
        const auto is = [&](const wchar_t *name) { return !wcscmp(v[i], name); }; const auto next = [&] { return i + 1 < n ? v[++i] : L""; };
        if (is(L"--choose")) ask = true; else if (is(L"--disc")) only = next(); else if (is(L"--memcard-dir")) o.cards = utf8(next()); else if (is(L"--hidden-window")) o.hidden = true;
        else if (is(L"--control-port")) o.control_port = _wtoi(next()); else if (v[i][0] != L'-') given = v[i];
    }
    o.data = utf8(folder); if (o.cards.empty()) o.cards = o.data + "\\saves";
    const auto tell = [&](UINT how) { if (o.hidden) { std::fprintf(stderr, "[start] %ls\n", why.c_str()); return int(IDCANCEL); } return MessageBoxW(nullptr, why.c_str(), TITLE, how | MB_ICONINFORMATION); };
    if (!only.empty()) { const Release *r = recognise(only, why); if (!r) { tell(MB_OK); return 2; } o.disc = utf8(only); return r->play(); }

    const fs::path keep = folder / L"disc.txt"; fs::path disc; std::error_code e;
    const auto remember = [&] { fs::create_directories(folder, e); std::ofstream(keep, std::ios::binary) << utf8(disc); };
    if (!ask) { std::ifstream f(keep, std::ios::binary); std::string s((std::istreambuf_iterator<char>(f)), {}); if (!s.empty()) disc = fs::path(std::u8string(s.begin(), s.end())); }
    if (!given.empty()) {                                   // a disc image alone, as a game launcher may give it
        disc = fs::absolute(given, e); if (const Release *r = recognise(disc, why)) { remember(); return start(*r, disc, here, folder); }
        tell(MB_OK); disc.clear();
    }
    if (is_drive(disc)) {                                   // plays from the disc, whichever drive it is in today
        if (const Release *r = recognise(disc, why)) return start(*r, disc, here, folder);
        cd::Drive d{}; if (const Release *r = find_disc(d)) return start(*r, std::wstring(1, d.letter) + L":\\", here, folder);
        disc.clear();
    }
    if (!disc.empty() && fs::exists(disc, e)) if (const Release *r = recognise(disc, why)) return start(*r, disc, here, folder);
    if (o.hidden) return 2;                                 // nobody to ask
    for (bool quit = false;;) {
        disc = ask_for_disc(folder, quit); if (quit) return 0;
        if (const Release *r = recognise(disc, why)) { remember(); return start(*r, disc, here, folder); }
        if (tell(MB_RETRYCANCEL) != IDRETRY) return 0;
    }
}
