// ANOTHER GAME'S MAP DRESSED AS QUAKE III ARENA'S: the entity text of a Quake or Quake II map with
// each item the map's game reads standing as the Quake III Arena item of the same role (the
// classic remix's swap, classic/item_swap.hpp), so Quake III Arena's rules and bots read the map.
// The item's floor stays where it was (a Quake III Arena item is a box 15 each way about its
// origin, the map's game's own may stand on a corner), a unit above it; an item with no role in
// Quake III Arena is left out; Quake's teleporter landing takes Quake III Arena's name.
//
// The bots' guest match (q3_guest.hpp) and the labs that play another game's map on Quake III
// Arena's rules read it.
//
// ge:summary Another game's map's entity text with Quake III Arena's items by role
// ge:keywords q3 dressed-items foreign-map item-swap q1-map q2-map entity-text cr-bots guest
// ge:skill shooter bots
// ge:test tests/shooters_edge_q3_guest_test.cpp
#pragma once

#include <string>
#include <string_view>

namespace shooters_edge::server {

// `text` (the entity text of a map of game `game`, "q1" or "q2") dressed into `out`; false with
// `error` when the game is not known or the text does not read.
bool q3_dressed_entities(std::string_view text, std::string_view game, std::string& out,
                         std::string& error);

}  // namespace shooters_edge::server
