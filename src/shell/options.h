// What the program was started with. One for both regions' code.
#pragma once
#include <string>
namespace program {
struct Options { std::string disc, cards, data; bool hidden = false; int control_port = 0; };
extern Options options;
}
