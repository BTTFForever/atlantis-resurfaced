// The drawing of the front end's pages, translated exactly: main menu, Options, level lists, Personnel Files, movie list, viewers, credits, doors, buttons and the
// figure. The Load and Save page is drawn elsewhere. How the pages are used: docs/MENUS.md. Places are in the console's 512 x 240 (Europe 256).
#pragma once
#include "native.h"

namespace atl {
void add_fe_pages();                                    // family "fe_pages"

namespace fe_pages {
enum Screen : s32 {                                     // the page shown now
    Logo1 = 1, Logo1Goes = 2, Logo2 = 6, Logo2Goes = 7, Logo3 = 8, Logo3Waits = 9, Logo3Goes = 0xa, LastLogo = 0xb, MainMenu = 0xd, Options = 0xe, LoadGame = 0xf, SaveGame = 0x10, LevelList = 0x11, LeaveQuestion = 0x12,
    Personnel = 0x13, LevelSelector = 0x14, Controller = 0x18, Layout = 0x19, SoundPage = 0x1a, MovieList = 0x1b, EndingFilm = 0x1c, EndingFilmGoes = 0x1d, Credits = 0x1e, ModelViewer = 0x20, ConceptArt = 0x21, Features = 0x22,
    FeaturesNote = 0x23, ScreenAdjust = 0x25            // Europe only
};
enum Doors : s32 { DoorsShut = 0, DoorsShaking = 1, DoorsWaiting = 2, DoorsOpening = 3, DoorsOpen = 4, DoorsClosing = 5, DoorsLeaving = 6 };

// The save block, as far as these pages read it
constexpr u32 LAYOUT = 1, VIBRATION = 2, STEREO = 4, SFX_VOLUME = 8, MUSIC_VOLUME = 9, ALL_PIECES = 0x88, PIECES_FOUND = 0xa2;    // ALL_PIECES: a bit for each level; PIECES_FOUND: a byte for each level, a bit for each movie piece

// Tables of the front end
constexpr u32 LEVEL_BYTES = 12, LEVEL_NUMBER = 0, LEVEL_NAME = 4;                                                                // the level lists; the last has no name
constexpr u32 MOVIE_BYTES = 32, MOVIE_ID = 4, MOVIE_LOCKED = 8, MOVIE_PICTURE = 0x10, MOVIE_NAME = 0x18;                         // two pictures side by side, locked and seen; the last has id -1
constexpr u32 PIECE_BYTES = 12, PIECE_PICTURE = 0, PIECE_X = 4, PIECE_Y = 8;                                                     // the pieces of a movie found in a level, and as the ninth the whole
constexpr u32 PERSON_BYTES = 12, ART_BYTES = 8, ART_MODEL = 4, CREDIT_BYTES = 8, CREDIT_MODEL = 4;
constexpr u32 VIEWED_BYTES = 16, VIEWED_FILE = 0, VIEWED_NAME = 4, VIEWED_Y = 8, VIEWED_DISTANCE = 12;                           // the model viewer; the last has no file

void menu_button(int x, int y, u32 picture, u32 text);  // the picture of a button, and right of it what it does; no text: 0
void menu_slider(int x, int y, int value);              // value: 0 to 7; 0 to -3 for a short slider with four steps
void font_title(); void font_small(); void font_board(); void font_board_small();   // the letters that follow
}
}
