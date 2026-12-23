// Options pages and the settings behind them.
#pragma once
#include "draw.h"

namespace atl {
struct Font {
    u32 file, id; int space, high, away;                // a loaded texture file and the font in it; width of a space, height of a line, depth
    const char* marks; u32 other = 0;                   // what it has besides letters ("0": digits); the font in the same file that has the rest
};
float text_width(const Font& f, const std::string& s, float scale = 1);
void text_write(u32 view, const Font& f, float x, int y, u32 colour, const std::string& s, float scale = 1);   // x: left edge, y: middle of the line, colour: bbggrr
void flat_box(u32 view, int x0, int y0, int x1, int y1, u32 colour, bool see_through, int deep);
u32 in_layer(int which, Fn draw);                       // what "draw" makes belongs to this layer (rec::Pin)

void change(const std::string& name, const std::string& value);   // a setting: kept in settings.ini and used at once
bool is_fullscreen();
extern int settings_version;                            // counts the changes
void hold_options();                                    // the game's own options (volumes, vibration, layout) as settings.ini has them; every step
void add_menu();
}
