// How the front end (the menus) runs, translated exactly from the console's code: its start, the doors, loading and entering each screen, the
// input of the pages, the talking figure, the logos and intro films. Drawing is in fe_pages, the memory card in fe_save. What the screens are: docs/MENUS.md.
#pragma once
#include "native.h"

namespace atl {
void add_fe_flow();                                     // family "fe_flow"

namespace fe {
enum Screens : u32 {
    NoScreen = 0, Logo1 = 1, Logo1Out, FirstFilm, FirstFilmOver, Logo2, Logo2Shown, Logo2Out, Logo3, Logo3Shown, Logo3Out, IntroFilm, IntroFilmOver, MainMenu, Options, LoadGame, SaveGame,
    LevelList, LevelListSure, Personnel, LevelSelector, NewGame, ChosenLevel, BackToLevel, ControllerPage, LayoutPage, SoundPage, MovieList, AfterEnding, EndingFilm, Credits, IntroAgain,
    ModelViewer, ConceptArt, Features, CrystalNote, QuitProgram, ScreenAdjust      // the last two only in Europe
};
enum DoorStates : u32 { Shut, Shaking, Waiting, Opening, Open, Closing, Leaving };     // Waiting: for the files of the next screen. Leaving: no doors, the front end ends
constexpr s32 Second = at(30, 25);                      // steps

void menu_say(bool interrupt, u32 list);                 // a line of the list, at random. The list: how many, then their numbers, all halves
bool movie_unlocked(u32 number);
bool level_reached(u32 row);
extern bool asks_to_quit;                               // ours: the main menu shows "Are you sure" instead of its rows
u32 quit_row();                                         // the last row of the main menu
}
}
