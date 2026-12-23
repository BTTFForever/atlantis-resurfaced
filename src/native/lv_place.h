// Code that is loaded with one level only, translated exactly: Fire (block 18), Ice (19), Cove (21), Inner City (23), Ulysses (24), Outer City (26),
// Treachery (27) and Swim (29). Nearly all of it is the special update of one kind of object or monster; Cove holds the digger Milo drives, Ice the
// beast that hunts him, Inner City the puzzle of the falling stones.
// Units: positions and speeds are 22.10 fixed point, angles 4096 a turn. Several blocks take turns at the same addresses.
#pragma once
#include "native.h"

namespace atl {
void add_lv_place();                                    // family "lv_place"
}
