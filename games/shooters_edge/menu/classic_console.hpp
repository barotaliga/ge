// THE CONSOLE IN A CLASSIC GAME'S OWN LOOK, FROM THE MENU'S PICTURES: the look itself is the
// classic layer's (shooters_edge/classic/console_look.hpp); the shell hands it the pictures its
// menu read off the game's packs (ClassicArt).
//
// ge:summary The menu's pictures handed to the classic layer's console look
// ge:keywords console classic conback conchars glyph-sheet console-background charset look
// ge:keywords classic-console draw_console
// ge:skill ui console
// ge:test tests/shooters_edge_menu_test.cpp
#pragma once

#include "shooters_edge/classic/console_look.hpp"
#include "shooters_edge/menu/classic_art.hpp"

namespace shooters_edge::menu {

using ge::classic::ClassicConsole;
using ge::classic::draw_game_centre;
using ge::classic::draw_game_console;

// The console's look from `art` (which must outlive `out`: the background is a view into it).
void classic_console(const ClassicArt& art, ClassicConsole& out);

}  // namespace shooters_edge::menu
