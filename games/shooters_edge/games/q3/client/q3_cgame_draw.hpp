// A HOSTED MODULE'S 2D LAYER DRAWN (a client game, q3_cgame_host.hpp, or menus, q3_ui_host.hpp):
// each picture the module asked for is the part of its material's picture it named, stretched over
// its rectangle in screen pixels and tinted by the colour it set, through the same art the HUD
// reads (q3_hud_draw.hpp: a material's first picture, plain-white materials lit `white_gain` times
// and left untinted). `white` is the renderer's own plain white, a tinted fill; any other material
// the files lack draws nothing. A film the module plays (gen3/films.hpp) is drawn as the picture it
// has reached, untinted, over its square.
//
// A view it asked for with no world (a figure on the HUD: the player's head, the ammunition's
// box, the armour) has its models turned on the CPU as the HUD's own figures are
// (q3_hud_figures.hpp): each model stands where the view's eye sees it, turned as its axes say,
// drawn over the view's square in its place among the pictures. Its surfaces that only add light
// (the main menu's flaming banner) are drawn apart by the banner's drawer (q3_banner.hpp), placed
// by the same eye and played at the view's clock, and laid over it as light. A view of the world
// is the 3D drawer's and is left out here.
//
// ge:summary A hosted Quake III Arena client game's 2D pictures drawn on the 2D layer
// ge:keywords q3 cgame draw_q3_cgame_2d stretch-pic 2d-layer mod-hud material-part
// ge:keywords q3_cgame_widen cg_widehud widescreen hud-aspect
// ge:keywords draw_q3_cgame_frame hud-figure figure-scene no-world-view additive-glow
// ge:skill ui shooter
// ge:test tests/shooters_edge_q3_cgame_host_test.cpp
#pragma once

#include <span>

#include "shooters_edge/games/q3/client/q3_hud_draw.hpp"
#include "shooters_edge/games/q3/client/q3_hud_figures.hpp"
#include "shooters_edge/games/q3/client/q3_screen_module.hpp"

namespace shooters_edge::client {

// `module` names the handles (null: none). `pictures` (the module's, in screen pixels) drawn into
// `dl`; how many had no picture to draw.
int draw_q3_cgame_2d(ge::ui::DrawList& dl, Q3HudArt& art, const Q3ScreenModule* module,
                     std::span<const Q3CgamePicture> pictures);

// The models of a view with no world drawn into `dl` over the view's square; `place` counts the
// figures drawn this frame (the picture each keeps in `figures`). How many models were not drawn.
int draw_q3_cgame_figures(ge::ui::DrawList& dl, Q3HudFigures& figures, Q3HudArt& art,
                          const Q3ScreenModule* module, const Q3CgameScene& scene, int& place);

// A frame a module drew for a screen `told_w` wide moved onto one `screen_w` wide: each picture and
// figure view shifted to the middle, and a picture across the whole told width stretched across
// the screen (a fade, a board's backing). The HUD keeps its shape on a wide screen this way
// (cg_widehud, q3_hud_draw.hpp); the same widths leave the frame as it is.
void q3_cgame_widen(Q3CgameFrame& frame, float told_w, float screen_w);

// A whole frame: its pictures, and each figure view in its place among them. How many pictures
// and models had nothing to draw.
int draw_q3_cgame_frame(ge::ui::DrawList& dl, Q3HudFigures& figures, Q3HudArt& art,
                        const Q3ScreenModule* module, const Q3CgameFrame& frame);

}  // namespace shooters_edge::client
