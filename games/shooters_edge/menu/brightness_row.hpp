// THE BRIGHTNESS ROW'S TEST PICTURE, in every game's menu: while the row has the focus, the
// engine's picture of marks near black and near white (ui/brightness.hpp) stands beside the page's
// rows, in the brightness the game is drawn with (`Host::tone`), and the line under the page says
// what should just be seen. A row is known by its setting: `gamma`, or a game's own name for it.
//
// The picture is as large as the room beside the rows lets it be, up to two fifths of the window's
// height. Under `vid_classic` the games' own pages, drawn as they first were, have none; the modern
// menu's page has it in every look.
//
// ge:summary The menu's Brightness row: the engine's test picture beside it in the game's own tone
// ge:keywords menu brightness gamma vid_gamma r_gamma test-picture near-black near-white tone
// ge:keywords brightness_place dress_brightness draw_brightness_picture
// ge:skill ui
// ge:test tests/shooters_edge_menu_brightness_test.cpp
#pragma once

#include <cstddef>
#include <vector>

#include "shooters_edge/menu/main_menu.hpp"
#include "ui/draw.hpp"
#include "ui/menu.hpp"

namespace shooters_edge::menu {

// Gives the page's brightness row the picture and its line; after every reading of the settings.
void dress_brightness(ge::ui::Menu& menu, const Host& host);

// Where the picture stands on a `width` x `height` window: beside the page's rows (`rows`, their
// boxes as drawn) where there is most room, level with the focused one; else, on a page as wide as
// the window, at its right edge under the focused row and the next. Empty when that is off the
// window.
ge::ui::Rect brightness_place(const std::vector<ge::ui::Rect>& rows, size_t focus, int width,
                              int height);

// The focused row's picture, for the looks that draw their own pages (the shell's own page shows
// it by itself).
void draw_brightness_picture(ge::ui::DrawList& list, const ge::ui::Menu& menu,
                             const std::vector<ge::ui::Rect>& rows, int width, int height);

}  // namespace shooters_edge::menu
