// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later): where the game keeps a figure's
// pictures, and how its model setting is spelt.
// Changed for gameengine2: read through this engine's content files; every routine is ours.
//
// THE FIGURES QUAKE III ARENA'S PLAYER PAGE OFFERS (`q3_figure_book`, the menu's `FigureBook`):
// every folder under `models/players/` with a head picture `icon_<skin>` (a `.tga` or a `.jpg`),
// each picture one skin of that figure. Figures by name; a figure's `default` skin first, the rest
// by name. The `model` setting names one as `<figure>/<skin>`, or the figure alone for its
// first skin; with nothing named, `sarge`.
//
// ge:summary Quake III Arena's player figures and skins read off its packs' head pictures
// ge:keywords q3-menu player-setup figures skins models-players icon head-picture model-setting
// ge:keywords q3_player_figures q3_figure_book q3_head_picture
// ge:skill ui classic
// ge:test tests/shooters_edge_q3_menu_test.cpp
#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/menu/figures.hpp"
#include "vfs/search.hpp"

namespace shooters_edge::menu {

std::vector<Figure> q3_player_figures(const ge::vfs::SearchPath& files);
const FigureBook& q3_figure_book();
// A figure's head picture, without its extension, for a `model` value (`<figure>/<skin>` or the
// figure alone): its skin's, else the figure's first skin's when the files lack that one; "" for
// an empty value.
std::string q3_head_picture(const ge::vfs::SearchPath& files, std::string_view look);

}  // namespace shooters_edge::menu
