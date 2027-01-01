// THE OLDER GAMES' NAMES for the modern menu's rows, so a search finds a row by what a player typed
// in the console of another game for twenty years (*picmip*, *cg_fov*, *cl_gun*), whichever game is
// loaded. A game's own spellings are synonyms in the console while it is loaded, and the search
// reads those too (`ModernMenu::refresh`); this table is for the names of the games that are not.
//
// A setting's plain words ("jagged" for Anti-Aliasing) stand on its row (`also`, modern_rows.hpp).
//
// ge:summary The older games' console names for each setting and key, for the menu's search
// ge:keywords modern-menu menu_modern search old-names synonyms picmip cg_fov cl_gun find-setting
// ge:skill ui console
// ge:test tests/shooters_edge_menu_search_test.cpp
#pragma once

#include <string_view>

namespace shooters_edge::menu::modern {

// The other names of a setting, a command or a row's id, a space between each; "" when it has none.
std::string_view old_names(std::string_view setting);

}  // namespace shooters_edge::menu::modern
