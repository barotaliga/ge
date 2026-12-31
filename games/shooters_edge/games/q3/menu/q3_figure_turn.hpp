// QUAKE III ARENA'S FIGURE ON THE PLAYER PAGE'S TURNTABLE (the figure book's `mesh`,
// menu/figures.hpp): the figure the `model` setting names, built whole as the game builds a
// player (games/q3/defs/q3_figure_files.hpp opens its legs, torso, head, skin files and clips;
// games/q3/defs/q3_figure.hpp poses and places them), the machinegun in its hand on the torso's
// `tag_weapon`, standing idle: the legs' idle clip and the torso's stand, played at their own
// pace. Each part dressed by its skin file's pictures (`skinned_mesh`, classic/figure_art.hpp),
// the parts joined into one mesh facing +x, its origin where the figure stands; the player page
// turns, drags and fits it as every game's figure (player_view.hpp). A figure the files lack
// stands in as the game's default figure; none at all answers false.
//
// The opened figure and its pictures are kept for the next call while the files and the look
// stay the same; a call earlier than the last starts the clips afresh.
//
// ge:summary Quake III Arena's figure built whole, armed and standing for the player page
// ge:keywords q3-menu player-page turntable figure legs torso head tag_weapon machinegun idle
// ge:keywords q3_built_figure skinned_mesh player-model live-figure
// ge:skill ui classic
// ge:test tests/shooters_edge_q3_menu_test.cpp
#pragma once

#include <string_view>

#include "overview/mesh_picture.hpp"
#include "vfs/search.hpp"

namespace shooters_edge::menu {

bool q3_built_figure(const ge::vfs::SearchPath& files, std::string_view model,
                     std::string_view skin, double time_s, ge::overview::Mesh& out);

}  // namespace shooters_edge::menu
