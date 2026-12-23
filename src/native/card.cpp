// Saves: Sony's memory card library, answered from the PC file at once. The file stays an ordinary 128 KB card image,
// so saves made by the original code, by this one and by PS1 emulators can be exchanged.
#include "native.h"
#include "calls.h"
namespace atl {
namespace {
constexpr u32 v = at(0x8009d270, 0x8009d5f0), done_what = v, done_result = v + 4, busy = v + 0x10, result = v + 0x14, finished = v + 0x18,
              known = v + 0x1c, channel = v + 0x20, handle = v + 0x24, callback = v + 0x54;
enum { NONE = 0, NO_CARD = 1, NEW_CARD = 3, NOT_FORMATTED = 4, NO_FILE = 5, EXISTS = 6, FULL = 7 };
constexpr int FRAME = 128, BLOCK_FRAMES = 64, BLOCKS = 15;
int card_of(u32 chan) { return int(chan >> 4) & 1; }

struct Frame {
    u8 b[FRAME];
    bool read(int card, int n) { return shell::card_read(card, n, b); }
    bool write(int card, int n) { b[127] = 0; for (int i = 0; i < 127; ++i) b[127] ^= b[i]; return shell::card_write(card, n, b); }
    u32 word(int at) const { u32 x; std::memcpy(&x, b + at, 4); return x; }
    void set(int at, u32 x) { std::memcpy(b + at, &x, 4); }
    bool first() const { return b[0] == 0x51; }
    bool empty() const { return (b[0] & 0xf0) == 0xa0; }
    int next() const { return b[8] | b[9] << 8; }       // block 0-14, 0xffff = last
    void set_next(int n) { b[8] = u8(n); b[9] = u8(n >> 8); }
    const char* name() const { return reinterpret_cast<const char*>(b + 10); }
};
struct Directory {
    Frame f[BLOCKS]; int card;
    u32 load(u32 chan) {
        card = card_of(chan); Frame head;
        if (!shell::card_there(card) || !head.read(card, 0)) return NO_CARD;
        if (head.b[0] != 'M' || head.b[1] != 'C') return NOT_FORMATTED;
        for (int i = 0; i < BLOCKS; ++i) if (!f[i].read(card, i + 1)) return NO_CARD;
        return NONE;
    }
    int find(const char* name) const { for (int i = 0; i < BLOCKS; ++i) if (f[i].first() && !std::strncmp(f[i].name(), name, 20)) return i; return -1; }
};
struct Name { char s[21]{}; explicit Name(u32 a) { for (int i = 0; i < 20 && (s[i] = char(r8(a + i))); ++i) {} } };
bool like(const char* pattern, const char* name) {      // as the BIOS: * matches the rest, ? one letter
    for (; *pattern; ++pattern, ++name) { if (*pattern == '*') return true; if (!*name || (*pattern != '?' && *pattern != *name)) return false; }
    return !*name;
}

u32 finish(u32 what, u32 r) {                           // the game picks this up with MemCardSync, as before
    w32(done_what, what); w32(done_result, r); w32(finished, 1); w32(busy, 0); w32(result, 0);
    return 1;
}
bool is_known(u32 chan) { return r32(known) >> (chan & 31) & 1; }
void set_known(u32 chan) { w32(known, r32(known) | 1u << (chan & 31)); }

u32 transfer(bool writing) {
    const u32 memory = arg(0), offset = arg(1), bytes = arg(2);
    if (s32(r32(handle)) < 0 || (offset | bytes) & 127) return 0;
    Directory d; u32 r = d.load(r32(handle) >> 8 << 4);
    int block = int(r32(handle) & 0xff);
    for (u32 skip = offset / 8192; skip && block < BLOCKS; --skip) block = d.f[block].next();
    for (u32 at = 0; !r && at < bytes; at += FRAME) {
        const u32 n = offset + at;
        if (at && n % 8192 == 0 && block < BLOCKS) block = d.f[block].next();
        if (block >= BLOCKS) { r = NO_FILE; break; }
        const int frame = (block + 1) * BLOCK_FRAMES + int(n % 8192 / FRAME); u8 data[FRAME];
        if (writing) { copy_out(data, memory + at, FRAME); if (!shell::card_write(d.card, frame, data)) r = NO_CARD; }
        else if (!shell::card_read(d.card, frame, data)) r = NO_CARD;
        else copy_in(memory + at, data, FRAME);
    }
    return finish(writing ? 6 : 5, r);
}
u32 read_data() { return transfer(false); }
u32 write_data() { return transfer(true); }

u32 list() {                                            // (channel, pattern, 40-byte entries, how many, skip, most)
    const u32 chan = arg(0), to = arg(2), count = arg(3), sp = cpu->gpr[29], skip = r32(sp + 16), most = r32(sp + 20);
    const Name pattern(arg(1)); Directory d; const u32 r = d.load(chan);
    set_known(chan);
    u32 seen = 0, given = 0;
    for (int i = 0; !r && i < BLOCKS && seen < skip + most; ++i) {
        if (!d.f[i].first() || !like(pattern.s, d.f[i].name()) || seen++ < skip) continue;
        if (!to) continue;
        const u32 e = to + given++ * 40;
        copy_in(e, d.f[i].name(), 20);
        w32(e + 20, 0x50); w32(e + 24, d.f[i].word(4)); w32(e + 28, 0); w32(e + 32, u32(i + 1) * BLOCK_FRAMES); w32(e + 36, 0);
    }
    if (count && !r) w32(count, given);
    return r;
}

}

void add_card() {
    add("card", "MemCardInit", at(0x80080b10, 0x80080e3c), by_table<to::MemCardInit>);
    add("card", "MemCardStart", at(0x80080bac, 0x80080ed8), by_table<to::MemCardStart>);
    add("card", "MemCardExist", at(0x80080c1c, 0x80080f48), by_table<to::MemCardExist>);
    add("card", "MemCardAccept", at(0x80080fa0, 0x800812cc), by_table<to::MemCardAccept>);
    add("card", "MemCardOpen", at(0x800812b0, 0x800815dc), by_table<to::MemCardOpen>);
    add("card", "MemCardClose", at(0x80081438, 0x80081764), by_table<to::MemCardClose>);
    add("card", "MemCardReadData", at(0x8008147c, 0x800817a8), read_data);
    add("card", "MemCardWriteData", at(0x800816e4, 0x80081a10), write_data);
    add("card", "MemCardGetDirentry", at(0x80081948, 0x80081c74), list);
    add("card", "MemCardCreateFile", at(0x80081cd4, 0x80082000), by_table<to::MemCardCreateFile>);
    add("card", "MemCardDeleteFile", at(0x8008343c, 0x80083768), by_table<to::MemCardDeleteFile>);
    add("card", "MemCardFormat", at(0x80081dd0, 0x800820fc), by_table<to::MemCardFormat>);
}
}

// For the other files: calls.h.
namespace atl::to {
u32 MemCardCreateFile(u32 a0, u32 a1, u32 a2) {
    const Name name(a1); const u32 blocks = a2; Directory d; const u32 r = d.load(a0);
    set_known(a0);
    if (r) return r;
    if (d.find(name.s) >= 0) return EXISTS;
    int use[BLOCKS]; u32 n = 0;
    for (int i = 0; i < BLOCKS && n < blocks; ++i) if (d.f[i].empty()) use[n++] = i;
    if (!blocks || n < blocks) return FULL;
    for (u32 k = 0; k < n; ++k) {
        Frame& f = d.f[use[k]]; std::memset(f.b, 0, FRAME);
        f.set(0, !k ? 0x51 : k + 1 == n ? 0x53 : 0x52); f.set_next(k + 1 == n ? 0xffff : use[k + 1]);
        if (!k) { f.set(4, blocks * 8192); std::memcpy(f.b + 10, name.s, 20); }
        if (!f.write(d.card, use[k] + 1)) return NO_CARD;
    }
    shell::card_keep(d.card);
    return NONE;
}
u32 MemCardOpen(u32 a0, u32 a1) {                                            // handle: card and first block
    if (s32(r32(handle)) >= 0) return 0xffffffff;
    Directory d; const u32 r = d.load(a0); if (r) return r;
    const int i = d.find(Name(a1).s); if (i < 0) return NO_FILE;
    w32(channel, a0); w32(handle, u32(d.card << 8 | i));
    return NONE;
}
u32 MemCardClose() { if (s32(r32(handle)) >= 0) { shell::card_keep(int(r32(handle) >> 8)); w32(handle, 0xffffffff); } return 0; }
u32 MemCardExist(u32 a0) { w32(channel, a0); return finish(1, !shell::card_there(card_of(a0)) ? NO_CARD : is_known(a0) ? NONE : NEW_CARD); }
u32 MemCardAccept(u32 a0) {
    Directory d; const u32 r = d.load(a0); const bool was_known = is_known(a0);
    w32(channel, a0);
    if (r != NO_CARD) set_known(a0);
    return finish(2, r ? r : was_known ? NONE : NEW_CARD);
}
u32 MemCardFormat(u32 a0) {
    const int card = card_of(a0); if (!shell::card_there(card)) return NO_CARD;
    Frame f; std::memset(f.b, 0, FRAME); f.b[0] = 'M'; f.b[1] = 'C';
    f.write(card, 0); f.write(card, 63);
    std::memset(f.b, 0, FRAME); f.b[0] = 0xa0; f.set_next(0xffff);
    for (int i = 1; i <= BLOCKS; ++i) f.write(card, i);
    std::memset(f.b, 0, FRAME); f.set(0, 0xffffffff); f.set_next(0xffff);
    for (int i = 16; i < 36; ++i) f.write(card, i);
    shell::card_keep(card);
    return NONE;
}
u32 MemCardDeleteFile(u32 a0, u32 a1) {
    Directory d; const u32 r = d.load(a0); if (r) return r;
    int i = d.find(Name(a1).s); if (i < 0) return NO_FILE;
    for (int guard = 0; i < BLOCKS && guard < BLOCKS; ++guard) {
        Frame& f = d.f[i]; const int next = f.next();
        f.b[0] = 0xa0 | (f.b[0] & 0x0f);
        if (!f.write(d.card, i + 1)) return NO_CARD;
        i = next;
    }
    shell::card_keep(d.card);
    return NONE;
}
u32 MemCardInit() { return 0; }
u32 MemCardStart() {
    for (u32 a : {known, callback, busy, result, finished}) w32(a, 0);
    w32(handle, 0xffffffff);
    return 0;
}
}
