// PLAYER MODEL, Quake III Arena's page of figures by their heads: every figure in every skin the
// packs hold a head picture of (`q3_player_figures`), sixteen heads a page in SELECT BOT's grid
// (q3_look.hpp draws both), the arrows paging through them, the head worn now marked. A head
// picked is worn at once: the `model` setting and the book's other settings (`headmodel`,
// `team_model`, `team_headmodel`) all name it. Opened from the player page's PLAYER MODEL row; the
// page of heads that holds the worn one is shown first.
//
// ge:summary Quake III Arena's PLAYER MODEL page: every figure and skin by its head, sixteen a page
// ge:keywords q3-menu player-model playermodel head-grid model-page q3_fill_model_page
// ge:keywords q3_act_model_page headmodel team_model team_headmodel
// ge:skill ui classic
// ge:test tests/shooters_edge_q3_menu_test.cpp
#pragma once

#include "shooters_edge/menu/main_menu.hpp"
#include "ui/menu.hpp"

namespace shooters_edge::menu {

// The page's heads from the shown page on, the arrows dimmed at the ends; other pages untouched.
void q3_fill_model_page(const Host& host, ge::ui::Page& page);
// The player page's door (the page of the worn head shown first), a head picked, the arrows:
// true when the event was one of these.
bool q3_act_model_page(const Host& host, ge::ui::Menu& menu, const ge::ui::MenuEvent& e);

}  // namespace shooters_edge::menu
