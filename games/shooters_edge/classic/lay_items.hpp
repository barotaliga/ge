// ITEMS LAID OVER A MAP THAT HAS NONE: a match map of a game whose players bring their weapons with
// them (sides, classes and goals) holds nothing to pick up, and a game that lives off its items has
// nothing to play there. A set is laid once, offline, and kept as rows (rtcw_laid_items.hpp);
// the search takes seconds, so no game does this as it loads a map.
//
// - **Where**: every place a player reaches on foot from any start is found (`way_map.hpp`). The
//   wet ones, those with hardly room and those beside a deep drop are left out, and those too near
//   a start. The rest are parted into as many groups of near places as there are things to lay,
//   each thing lying at the place nearest its group's middle, so a wide field gets as many as its
//   size asks and no two lie together. A floor over another counts as further off than it is.
// - **What**: the kinds in the order given (the strongest first), each at the free place furthest
//   from what already lies there of its own sort, so weapons part from weapons and health from
//   health.
//
// The same map and kinds give the same set.
//
// ge:summary A set of items laid evenly over the places a player can reach on a map that has none
// ge:keywords lay_items laid-items item-layout no-items match-map even-spread reach places offline
// ge:skill classic shooterbots
// ge:test tests/classic_lay_items_test.cpp
#pragma once

#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "shooter/world.hpp"

namespace ge::brush {
struct Map;
}

namespace ge::classic {

// A kind to lay: its class, and the sort it keeps apart from (a weapon from weapons).
struct ItemKind {
  std::string_view class_name;
  int sort = 0;
};

struct LaidItem {
  std::string_view class_name;
  ge::shooter::Vec3f floor;  // the middle of its floor
};

// One item a kind, in the kinds' order. False with `error`: the map has no start or no such places.
bool lay_items(const ge::brush::Map& map, std::span<const ItemKind> kinds,
               std::vector<LaidItem>& out, std::string& error);

}  // namespace ge::classic
