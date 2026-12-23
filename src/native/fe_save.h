// The front end's Load Game and Save Game pages and everything they do with the memory card, translated exactly. What is on the card stays the same byte
// for byte: saves of the original load here and ours load there. The card library itself is below this (card.cpp).
#pragma once
#include "native.h"

namespace atl {
void add_fe_save();                                     // family "fe_save"

namespace fe_save {
// A save is one file of one block. Its first 256 bytes are what the console's own card screen shows: "SC", kind of icon, blocks, title, palette, icon.
constexpr u32 FILE_BYTES = 0x680, KIND = 2, BLOCKS = 3, TITLE = 4, ICON_PALETTE = 0x60, ICON = 0x80, HEADER_BYTES = 0x100;
constexpr u32 PROGRESS = HEADER_BYTES, PROGRESS_BYTES = 0x508, CHECKSUM = PROGRESS + PROGRESS_BYTES;      // the progress record, then two bytes; zeros to the end
constexpr u32 LEVEL = 0x9c;                             // in the progress record, 16 bit: where the player is
constexpr s32 TITLE_LETTERS = 32, CARD_BLOCKS = 15;
constexpr u32 NEW_SAVE = 0x6180;                        // behind room for 15 files: the one to be written
// An entry of the card's directory: name, ..., size at 0x18. Our files are named with the disc's number, a letter A, B, C... that is free, and five at random.
constexpr u32 ENTRY_BYTES = 40, SIZE = 0x18; constexpr s32 BLOCK_SHIFT = 13;

// What the page shows
enum Shown : s32 { Unknown = -1, NoCard, NewCard, NotFormatted, Formatting, BadCard, Ready, Reading, MayOverwrite, Writing, Fault9, Fault10, Fault11 };
// What the card code does now
enum State : s32 { Idle, Watching, Checking, Accepting, Format, List, OpenFile, ReadFile, MayWrite, Checking2, Delete, Write, Written, Stop, Stopped, Fail9, Fail10, Fail11, ShowFault };
enum Wanted : s32 { Nothing, WantFormat, WantList, WantWrite };

u32 checksum(u32 from, u32 bytes);                      // CRC-16 as in X.25, the two bytes swapped
s32 letter(s32 file);                                   // of a file on the card: 1 for A; 0 when it isn't ours
}
}
