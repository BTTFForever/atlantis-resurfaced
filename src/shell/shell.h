// The program around the game: the disc, the clock, the window and the tests' door.
#pragma once
#include <cstdint>
#include <string>
#include "machine.h"
#include "options.h"
namespace shell {
using program::options;
int play();                                             // one region's game, from opening the window to its end
bool open_disc(std::string& why);                       // finds the game program on it and puts it into memory
void run();                                             // the game; never comes back
[[noreturn]] void fail(const std::string& what);
[[noreturn]] void leave();

uint32_t wait_for_refresh(int32_t mode);                // Sony's VSync
void restart_clock();                                   // after the game's memory was replaced
extern bool in_a_hurry;                                 // tests: do not wait
void each_refresh();                                    // window events, tests

void watch_for_faults();                                // crash.cpp
void test_fault();

// Tests, control.cpp: questions on a port of this computer only
void control();
}
