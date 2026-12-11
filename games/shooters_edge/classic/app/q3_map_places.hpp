// WHERE A QUAKE III MAP'S OWN THINGS STAND AT REST, read off its entities: the brush models
// (doors, lifts, buttons) each at its entity's origin, and what stands at its portal surfaces
// (a mirror, or a camera with the way it looks). A game that plays the map moves the first and
// sends the second each frame; a picture of the map with no game running (a lab's, the window
// before a match's first frame) stands them here.
//
//   std::vector<ba::PlacedModel> doors = app::q3_rest_models(map);
//   std::vector<ba::PortalPlace> portals = app::q3_rest_portals(map);
//   view.models = doors;  view.portals = portals;     // material_draw.hpp's MaterialView
//
// A camera's direction is the one a game would send: the nearest of the protocol's 162
// directions, and its roll in 256ths of a turn.
//
// AND THE MATERIALS THE RULES MAY SWAP IN while the map plays (a button that repaints a wall,
// the team pack's team colours on its team textures): `q3_swap_targets` names them so a draw adds
// them before it is made, `q3_read_swaps` reads the server's swap text ("from=to:time@" each)
// and `q3_swap_rows` turns it into the draw's rows (material_draw.hpp's MaterialView::swaps).
//
// ge:summary A 46 map's brush models and portal cameras at rest, from its entities
// ge:keywords q3 map-places rest brush-model door portal mirror camera misc_portal_surface
// ge:keywords q3_rest_models q3_rest_portals placed-model portal-place entities classic-picture
// ge:keywords material-swap remap-shader shader-state q3_swap_targets q3_read_swaps q3_swap_rows
// ge:keywords q3_swap_sources
// ge:keywords targetshadernewname team-textures
// ge:skill classic brush
// ge:test tests/classic_q3_map_places_test.cpp
#pragma once

#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "brush/app/material_draw.hpp"
#include "brush/app/material_portal.hpp"
#include "brush/app/material_scene.hpp"
#include "brush/map.hpp"

namespace ge::classic::app {

// Every entity of `map` that names a brush model of its own ("*n", n over 0), at its origin.
std::vector<brush::app::PlacedModel> q3_rest_models(const brush::Map& map);

// Every portal surface entity of `map`: one with no target mirrors; one with a target shows its
// camera's view (the camera aimed at its own target, else by its angle: −1 straight up, −2
// straight down), swaying, spinning or still by its flags.
std::vector<brush::app::PortalPlace> q3_rest_portals(const brush::Map& map);

// Every material the rules may swap into `map`: each entity's `targetShaderNewName`, and where
// the map wears a team texture (the teams' names repaint it), each of `team_pictures` (the
// files under the team pictures' folder, `kQ3TeamPictures`). Lower case, no extension, each once.
inline constexpr std::string_view kQ3TeamPictures = "team_icon/";
std::vector<std::string> q3_swap_targets(const brush::Map& map,
                                         std::span<const std::string> team_pictures);
// The textures of `map` a swap may name (a button's own, the team textures), by their index in
// the map's list: a draw that leaves a texture out keeps those, so a swap has a place to draw.
std::vector<uint32_t> q3_swap_sources(const brush::Map& map);

// One swap of the server's text: `from` drawn as `to` from `since` seconds of the game's clock.
struct Q3MaterialSwap {
  std::string from, to;  // lower case, no extension
  float since = 0;
};
// The server's swap text read ("from=to:time@" each; a piece without both names is skipped).
std::vector<Q3MaterialSwap> q3_read_swaps(std::string_view text);
// Those swaps as `scene`'s rows: every row of the `from` name drawn by the row of the `to` name.
// A swap whose `to` the scene does not hold (not added before the draw was made) is left out.
std::vector<brush::app::MaterialSwap> q3_swap_rows(const brush::app::MaterialScene& scene,
                                                   std::span<const Q3MaterialSwap> swaps);

}  // namespace ge::classic::app
