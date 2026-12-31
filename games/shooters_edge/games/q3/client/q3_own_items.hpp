// OUR OWN THINGS IN QUAKE III ARENA'S WINDOW (`cr_items se`, shooters_edge/classic/own_items.hpp
// and own_weapons.hpp): one of ours, by the name the rules' row gives it, read as a thing of this
// game's drawer, one surface in a material of our own: the item's picture in the light grid's
// light, and over it, on the health, what burns in the glass, breathing slowly. In the modern look
// with `r_relief` on that light falls on its dents and its metal (bsp/app/material_surface.hpp).
//
// ge:summary Our own items, weapons and ammunition as Quake III things, lit and glowing
// ge:keywords q3 own-items cr_items se q3_read_own_thing ember glow-stage pickup health
// ge:skill render shooter classic
// ge:test tests/shooters_edge_q3_own_items_test.cpp
#pragma once

#include <cstdint>
#include <string_view>

#include "shooters_edge/client/world/world_things.hpp"
#include "shooters_edge/games/q3/client/q3_thing_read.hpp"

namespace shooters_edge::client {

// Ours by its own name (classic/own_items.hpp's, own_weapons.hpp's) when the rules play with ours
// (`sv_wear se`), for each of the ways this game draws one: carried, its grip at the origin; a
// weapon lying; any other item in its place; or what a weapon throws, flying. False: not read, or
// none is named so.
enum class Q3OwnPlace : uint8_t { held, weapon, item, shot };
bool q3_read_own_thing(const ThingsRead& r, std::string_view name, Q3OwnPlace place, Q3Thing& out);

}  // namespace shooters_edge::client
