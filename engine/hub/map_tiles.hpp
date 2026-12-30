// MAPS CHOSEN BY THEIR PICTURE (the Play page, docs/hub.md § A look per game): a tile a map, its
// still (stills.hpp: the map from its intermission view, drawn by its game) with its name over it
// in the game's own letters, each tile in its own game's look. The pictures wait behind the live
// matches' ones, so a front page never waits for a list of maps; a map whose picture is not made
// yet shows its hue, and `waiting` tells the page to ask again.
//
//   map_tiles(stills, maps, waiting)   `<ul class="maps">`, a link a map
//
// ge:summary The hub's map tiles: each map's still with its name in the game's letters, a link each
// ge:keywords hub map-tiles play maps picture still intermission lazy grid
// ge:skill net
// ge:test tests/hub_skin_test.cpp
#pragma once

#include <string>
#include <vector>

namespace ge::hub {

class Stills;

struct MapTile {
  std::string game;  // the id of the game it is a map of ("" when no content holds it)
  std::string map;
  std::string href;
};

// `stills` null: the names alone. `waiting`: how many of the pictures are still to be drawn.
std::string map_tiles(const Stills* stills, const std::vector<MapTile>& maps, int& waiting);

}  // namespace ge::hub
