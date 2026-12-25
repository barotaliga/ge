// A WALL PUT UP FOR GOOD (campaigns): a brush that is not in the map until something brings it
// there, a wreck lying where the thing blown up stood. The nav was laid without it: its floor nodes
// inside the wreck, and the links through its sides, are still there. strike's fuel pod: he stepped
// off its broken top into the hole in its middle, walked at its sides, and stood in it to the end.
//
// ge:summary The links a wreck puts itself across once it lies there, and those into its holes
// ge:keywords way_wreck wreck func_wall appears put-up pocket hole strike campaign
// ge:skill shooterbots bots
// ge:test tests/shooterbots_way_wreck_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "bot/brain/bot_view.hpp"
#include "bot/brain/buttons.hpp"
#include "bot/brain/map_nav.hpp"
#include "shooterbots/nav.hpp"

namespace ge::shooterbots {

// A wall still to be put up, or up already: its model (`*37`) and the links it shuts when it is,
// each with the node it leaves from.
struct WayWreck {
  std::string model;
  std::vector<int32_t> links, froms;
};

// The links of `g` that `shape`, the wreck alone in a world of its own and `lo`..`hi` its box,
// lies across: a walk through it (a step's height is stepped over), a fall or a jump that ends in
// it, a fall that ends on it instead. And the links into a hole of it: a place in its box that no
// open link leads out of any more.
void way_wreck_links(const NavGraph& g, const ge::shooter::MoveWorld& shape, ge::shooter::Vec3f lo,
                     ge::shooter::Vec3f hi, WayWreck& w);

// The map's wrecks: its named walls that appear once and stay, but for those the nav has as floors.
std::vector<WayWreck> way_wrecks(const MapNav& nav, const ge::shooter::MapSpec& spec,
                                 const std::vector<EntityBlock>& blocks);

// The links of those that lie there now, added to `shut` and `from`.
void way_wrecks_shut(const std::vector<WayWreck>& wrecks, const BotView& s,
                     std::vector<int32_t>& shut, std::vector<int32_t>& from);

}  // namespace ge::shooterbots
