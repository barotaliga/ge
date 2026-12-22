// RETURN TO CASTLE WOLFENSTEIN'S MENU TABLE: the shell's pages (main_menu.hpp) with the game's own
// doors: its root (PLAY, LOAD GAME, OPTIONS and the rest on one line), the strip ESCAPE opens in a
// level, the four pages of its keys, its saves and its sounds, all drawn in its look
// (rtcw_look.hpp). What the packs lay out themselves (the briefing, the notebook) is
// rtcw_pages.hpp.
//
// ge:summary Return to Castle Wolfenstein's menu table: root, in-level strip, controls, saves
// ge:keywords rtcw menu rtcw_menu menu-table root ingame leave controls look move shoot misc
// ge:keywords quicksave save-slots
// ge:skill ui
// ge:test tests/rtcw_look_test.cpp
#pragma once

#include "shooters_edge/menu/main_menu.hpp"

namespace shooters_edge::menu {

const MenuTable& rtcw_menu();

}  // namespace shooters_edge::menu
