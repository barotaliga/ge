// A HOSTED CLIENT GAME'S 2D LAYER DRAWN (q3_cgame_host.hpp): each picture the module asked for is
// the part of its material's picture it named, stretched over its rectangle in screen pixels and
// tinted by the colour it set, through the same art the HUD reads (q3_hud_draw.hpp: a material's
// first picture, plain-white materials lit `white_gain` times and left untinted). `white` is the
// renderer's own plain white, a tinted fill; any other material the files lack draws nothing.
//
// ge:summary A hosted Quake III Arena client game's 2D pictures drawn on the 2D layer
// ge:keywords q3 cgame draw_q3_cgame_2d stretch-pic 2d-layer mod-hud material-part
// ge:skill ui shooter
// ge:test tests/shooters_edge_q3_cgame_host_test.cpp
#pragma once

#include <span>

#include "shooters_edge/q3/client/q3_cgame_host.hpp"
#include "shooters_edge/q3/client/q3_hud_draw.hpp"

namespace shooters_edge::client {

// `pictures` (the module's, in screen pixels) drawn into `dl`; how many had no picture to draw.
int draw_q3_cgame_2d(ge::ui::DrawList& dl, Q3HudArt& art, const Q3Cgame& cg,
                     std::span<const Q3CgamePicture> pictures);

}  // namespace shooters_edge::client
