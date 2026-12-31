// QUAKE'S MENU: the shell's classic pages (main_menu.hpp's `classic_menu()`, laid out in the
// classic look's places, classic_view.hpp, which Quake II's own look falls back on for a page it
// does not place) with what only Quake's menu has: its quit box, one of its eight jokes picked at
// random each time QUIT opens, and the host page's episodes and levels (q1_episodes.hpp). Handed
// out by Quake's adapter (games/q1/client/qw_adapter.cpp's `menu`).
//
// ge:summary Quake's menu table: the shell's classic pages with its quit jokes and episodes
// ge:keywords q1 menu q1_menu quit-box quit-joke menu-table classic-menu
// ge:skill ui
// ge:test tests/shooters_edge_q1_menu_test.cpp
#pragma once

#include <span>

#include "shooters_edge/menu/main_menu.hpp"

namespace shooters_edge::menu {

// Quake's save slots, `s0` to `s11` on LOAD and SAVE alike, and the words of an empty one.
inline constexpr int kSaveSlots = 12;
inline constexpr std::string_view kUnusedSlot = "--- UNUSED SLOT ---";
// A save's line on Quake's classic page: the whole comment line, 39 characters from x 16, as its
// saves write it.
inline constexpr size_t kSlotCharsQuake = 39;

const MenuTable& q1_menu();
// Its part of the modern menu (q1_modern.cpp).
const ModernParts& q1_modern_parts();
// Its eight quit boxes, four lines of 24 characters each.
std::span<const QuitJoke> q1_quit_jokes();

}  // namespace shooters_edge::menu
