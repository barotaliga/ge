// ARMOUR AND HEALTH OF OUR OWN IN QUAKE III ARENA'S WINDOW (`r_item_models`,
// shooters_edge/classic/own_items.hpp): the item one of ours stands in for read as a thing of this
// game's drawer, one surface in a material of our own: the item's picture in the light grid's
// light, and over it, on the health, what burns in the glass, breathing slowly. In the modern look
// with `r_relief` on that light falls on its dents and its metal (brush/app/material_surface.hpp).
//
// It is asked for by the file the game would draw, so another game's look in an item's place
// (classic remix's `cr_items`) wears ours the same way.
//
// ge:summary Our own armour and health items as Quake III things, in a lit and glowing material
// ge:keywords q3 own-items r_item_models vitals q3_read_own_item ember glow-stage pickup health
// ge:skill render shooter classic
// ge:test tests/shooters_edge_q3_own_items_test.cpp
#pragma once

#include <string_view>

#include "shooters_edge/client/world_things.hpp"
#include "shooters_edge/q3/client/q3_thing_read.hpp"

namespace shooters_edge::client {

// The item drawn in place of `path`'s model in its picture `skin`, its material joined to the
// read's scene; false: the game's own items are drawn (`ThingsRead::own_items` null), or none of
// ours stands in for that file.
bool q3_read_own_item(const ThingsRead& r, std::string_view path, int skin, Q3Thing& out);

}  // namespace shooters_edge::client
