// The game's own memory managers: movable tagged blocks, and the 128 KB item memory.
#include "native.h"
#include "calls.h"
namespace atl {
namespace {
constexpr u32 first = at(0x80096a58, 0x80096dd8), last = at(0x80096a5c, 0x80096ddc), limits = at(0x80096a60, 0x80096de0),
              walk = at(0x80096a68, 0x80096de8), walk_size = at(0x80096a6c, 0x80096dec), first_free = at(0x80096a70, 0x80096df0),
              no_owner = at(0x80096a74, 0x80096df4), release_pending = at(0x80096a78, 0x80096df8);
// Block header: size in words (24 bits), tag (6 bits), locked, free. Next word: where the owner keeps its pointer.
constexpr u32 FREE = 0x80000000, LOCKED = 0x40000000, SIZE = 0xffffff;
u32 size_of(u32 head) { return (head & SIZE) * 4; }
u32 tag_of(u32 head) { return head >> 24 & 0x3f; }

u32 allocate(u32 owner, u32 bytes, u32 tag, bool from_top) {
    const u32 want = (bytes + 7 >> 3) * 2 + 2, end = r32(last);
    u32 found = 0, found_size = 0, lowest = 0;
    for (u32 b = r32(first_free); b < end;) {
        const u32 head = r32(b);
        if (head & FREE) {
            if (!lowest) lowest = b;
            if (want <= (head & SIZE)) { found = b; found_size = head & SIZE; if (!from_top) break; }
        }
        b += size_of(head);
    }
    if (!found) { w32(owner, 0); return 0; }
    w32(first_free, lowest);
    u32 block = found;
    if (found_size != want) {
        const u32 rest = from_top ? found : found + want * 4;
        if (from_top) block = found + (found_size - want) * 4;
        w32(rest, found_size - want | FREE);
    }
    w32(block, want | tag << 24); w32(block + 4, owner); w32(owner, block + 8);
    return block + 8;
}

u32 join() {
    const u32 end = r32(last);
    for (u32 b = r32(first); b < end;) {
        const u32 head = r32(b), next = b + size_of(head), after = head & FREE ? r32(next) : 0;
        if (after & FREE) w32(b, head + (after & SIZE)); else b = next;
    }
    return 0;
}

void release(u32 p) {
    if (!p || p <= r32(first) || p >= r32(last)) return;
    const u32 b = p - 8;
    w32(b, (r32(b) & SIZE) | FREE);
    if ((b & SIZE) < (r32(first_free) & SIZE)) w32(first_free, b);
    if (const u32 owner = r32(p - 4)) w32(owner, 0);
}

u32 held_by_owner(u32 b) { const u32 owner = r32(b + 4), p = owner ? r32(owner) : 0; return p ? p : b + 8; }
void start_walk() { const u32 b = r32(first); w32(walk, b); w32(walk_size, r32(b) & SIZE); }

u32 defragment() {
    const u32 end = r32(last);
    for (u32 b = r32(first), gap = b; b < end;) {
        const u32 head = r32(b), hole = r32(gap);
        if (!(head & (FREE | LOCKED)) && (hole & FREE)) {
            const u32 owner = r32(b + 4);
            move(gap, b, size_of(head));
            b = gap + size_of(head);
            w32(b, hole); w32(b + 4, 0);
            w32(gap, head); w32(gap + 4, owner); w32(owner, gap + 8);
            join();
        }
        gap = b; b += size_of(r32(b));
    }
    return 1;
}

u32 age(u32 old_tag, u32 new_tag) {                     // frees blocks of old_tag; new_tag becomes old_tag
    const u32 end = r32(last); u32 more = 0;
    start_walk();
    for (u32 b = r32(first), head; b < end; b += size_of(head)) {
        head = r32(b);
        if (head & (FREE | LOCKED)) continue;
        if (tag_of(head) == old_tag) release(held_by_owner(b));
        else if (tag_of(head) == new_tag) { w32(b, (head & 0xc0ffffff) | old_tag << 24); more = 1; }
    }
    join(); return more;
}
u32 age_released() { return age(arg(0), arg(1)); }

// Item memory: size * 8 in the header, two flag bits, bit 0 = free.
constexpr u32 items = at(0x80095e3c, 0x800961a8), items_free = at(0x80096710, 0x80096a90), ITEMS_SIZE = 0x20000;
u32 items_find(u32 bytes, bool clear, u32 flags) {
    if (s32(bytes) < 1) return 0;                       // the original stopped the game here
    const u32 want = (bytes + 3 & ~3u) + 4, end = r32(items) + ITEMS_SIZE;
    for (u32 b = r32(items_free); b < end; b += r32(b) >> 3) {
        const u32 head = r32(b), have = head >> 3;
        if (!(head & 1) || have < want) { if (!have) return 0; continue; }
        if (have - want > 4) {
            const u32 rest = b + want;
            w32(rest, (r32(rest) & 7) | (have - want) * 8 | 1);
            w32(items_free, rest); w32(b, (head & 7) | want * 8);
        }
        const u32 size = r32(b);
        w32(b, (size & ~7u) | (flags & 3) << 1);
        if (clear) for (u32 i = 0; i + 4 < size >> 3; i += 4) w32(b + 4 + i, 0);
        return b + 4;
    }
    return 0;
}
u32 items_find_block() { return items_find(arg(0), arg(1) != 0, arg(2)); }
u32 items_merge() {
    const u32 start = r32(items), end = start + ITEMS_SIZE;
    for (u32 b = start; b < end; b += r32(b) >> 3) {
        if (!(r32(b) >> 3)) break;
        while (r32(b) & 1) {
            const u32 next = b + (r32(b) >> 3);
            if (next >= end || !(r32(next) & 1) || !(r32(next) >> 3)) break;
            w32(b, (r32(b) & 7) | ((r32(b) >> 3) + (r32(next) >> 3)) * 8);
        }
    }
    w32(items_free, start);
    return 0;
}
}

void add_mem() {
    add("mem", "init_memory", at(0x80069a64, 0x80069d60), by_table<to::init_memory>);
    add("mem", "allocate_memory", at(0x80069aac, 0x80069da8), by_table<to::allocate_memory>);
    add("mem", "shrink_memory", at(0x80069ba4, 0x80069ea0), by_table<to::shrink_memory>);
    add("mem", "free_memory", at(0x80069c4c, 0x80069f48), by_table<to::free_memory>);
    add("mem", "free_memory_by_tag", at(0x80069cd4, 0x80069fd0), by_table<to::free_memory_by_tag>);
    add("mem", "join_free_memory", at(0x80069ea4, 0x8006a1a0), join);
    add("mem", "defragment_memory", at(0x80069f24, 0x8006a220), defragment);
    add("mem", "defragment_step", at(0x80069f48, 0x8006a244), defragment);
    add("mem", "age_released_memory", at(0x8006a044, 0x8006a340), age_released);
    add("mem", "update_released_memory", at(0x8006a170, 0x8006a46c), by_table<to::update_released_memory>);
    add("mem", "free_memory_later", at(0x8006a1a0, 0x8006a49c), by_table<to::free_memory_later>);
    add("mem", "item_heap_reset", at(0x8003f340, 0x8003f500), by_table<to::item_heap_reset>);
    add("mem", "item_heap_find_block", at(0x8003f370, 0x8003f530), items_find_block);
    add("mem", "item_heap_alloc", at(0x8003f500, 0x8003f6c0), by_table<to::item_heap_alloc>);
    add("mem", "item_heap_free", at(0x8003f55c, 0x8003f71c), by_table<to::item_heap_free>);
    add("mem", "item_heap_merge", at(0x8003f5c8, 0x8003f788), items_merge);
}
}

// For the other files: calls.h.
namespace atl::to {
u32 allocate_memory(u32 a0, u32 a1, u32 a2, u32 a3) { return allocate(a0, a1, a2, a3 != 0); }
u32 free_memory_later(u32 a0) {
    const u32 p = a0;
    if (!p || p <= r32(first) || p >= r32(last)) return 0;
    w32(p - 8, (r32(p - 8) & 0xc0ffffff) | 6u << 24);
    const u32 owner = r32(p - 4);
    w16(release_pending, 1); w32(p - 4, no_owner); w32(owner, 0);
    return 0;
}
u32 item_heap_alloc(u32 a0, u32 a1, u32 a2) {
    const u32 bytes = a0, clear = a1, flags = a2;
    if (const u32 p = items_find(bytes, clear != 0, flags)) return p;
    items_merge(); return items_find(bytes, clear != 0, flags);
}
u32 item_heap_free(u32 a0) {
    const u32 b = a0 - 4, head = r32(b), next = b + (head >> 3);
    w32(b, head | 1);
    if (next < r32(items) + ITEMS_SIZE && (r32(next) & 1)) {
        w32(b, (head & 7) | 1 | ((head >> 3) + (r32(next) >> 3)) * 8);
        if (r32(items_free) == next) w32(items_free, b);
    }
    return 0;
}
void free_memory(u32 a0) { release(a0); }
void update_released_memory() { if (r16(release_pending)) w16(release_pending, age(5, 6)); }
u32 free_memory_by_tag(u32 a0) {
    const u32 tag = a0, end = r32(last);
    start_walk();
    for (u32 b = r32(first), head; b < end; b += size_of(head)) {
        head = r32(b);
        if (!(head & (FREE | LOCKED)) && (tag == 0xffffffff || tag_of(head) == tag)) release(held_by_owner(b));
    }
    return join();
}
u32 shrink_memory(u32 a0, u32 a1) {
    const u32 p = a0, want = a1 + 3;
    if (!p) return 0;
    const u32 head = r32(p - 8), have = head * 4 - 8;
    if ((want & ~3u) == have) return 0;
    if ((want & ~3u) < have) {
        const u32 words = (want >> 2) + 2;
        w32(p - 8, words | (head & 0xff000000));
        w32(p - 8 + words * 4, (head & SIZE) - words | FREE);
        join(); w32(first_free, r32(limits));
    }
    return p;
}
void item_heap_reset() { const u32 b = r32(items); w32(items_free, b); w32(b, ITEMS_SIZE * 8 | 1); }
u32 init_memory(u32 a0, u32 a1) {
    const u32 start = a0, words = u32(s32(a1) >> 2) - 2;
    w32(last, start + words * 4); w32(first_free, start); w32(first, start);
    w32(start, words | FREE);
    for (u32 i = 0; i < words - 1; ++i) w32(start + 8 + i * 4, 0);
    return 0;
}
}
