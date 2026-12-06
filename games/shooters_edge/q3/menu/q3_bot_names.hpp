// QUAKE III ARENA'S BOTS BY NAME, FOR THE MENUS: the names the packs' bot lists give (the list
// `g_botsFile` names, or `scripts/bots.txt`, then every `scripts/*.bot`), each once, in the order
// of the alphabet with letters of either size alike. ADD BOTS offers them.
//
// ge:summary Quake III Arena's bot names read from the packs for the ADD BOTS page
// ge:keywords q3-menu add-bots bots-txt bot-files g_botsfile bot-names sorted q3_bot_names
// ge:skill ui classic
// ge:test tests/shooters_edge_q3_menu_test.cpp
#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "vfs/search.hpp"

namespace shooters_edge::menu {

// The bots' names in `files`: `bots_file`'s list (empty: `scripts/bots.txt`), then each
// `scripts/*.bot`; a name met again is dropped. Sorted with letters of either size alike.
std::vector<std::string> q3_bot_names(const ge::vfs::SearchPath& files,
                                      std::string_view bots_file = {});

}  // namespace shooters_edge::menu
