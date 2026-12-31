// QUAKE'S MENU IN ITS OWN PICTURES (its `OwnLook`, over `OwnLook::classic`): the pages that stood
// in places of their own, drawn on the classic 320 x 200 screen (classic_view.hpp):
//
// - the root, SINGLE PLAYER and MULTIPLAYER as the pack's strips of 20 px rows at (72, 32), each
//   row its own band of the picture, the spinning cursor (six frames, ten a second) at
//   (54, 32 + 20 x the row), a dimmed row darkened; a row the strip has no words for (SELECT GAME,
//   DEMOS) in its own band, cut from the strips' carved letters, or in big glyphs on strips they
//   were not measured on;
// - HELP as the pack's help pages, one at a time (left and right turn them).
//
// Every other page is left to the shared classic layout.
//
// ge:summary Quake's menu look: the strips' root, single and multiplayer pages, the help pictures
// ge:keywords q1-menu quake menu look strip band cursor menudot help pages classic-pages
// ge:skill ui
// ge:test tests/shooters_edge_menu_pages_test.cpp
#pragma once
#include "shooters_edge/menu/classic_view.hpp"
#include "shooters_edge/menu/own_look.hpp"

namespace shooters_edge::menu {

// Quake's menu look (`MenuTable::look`): no pictures of its own, its pages in the classic set's.
const OwnLook& q1_look();
// The pages it places itself, the hook its look hands the menu.
const ClassicPages& q1_classic_pages();
// A strip page laid out (`l.strip`, `l.bands`), or the bare screen when the page is not one or the
// pack has no strip for it.
ClassicLayout q1_strip_layout(const ge::ui::Menu& menu, const ClassicArt& art, int width,
                              int height);

// The mouse pointers its menus offer (`OwnLook::pointers`, q1_pointers.cpp).
std::span<const PointerRow> q1_pointers();

}  // namespace shooters_edge::menu
