// QUAKE III ARENA'S MAPS MADE ANOTHER GAME'S (classic remix, client/remix/remix.hpp): the entities
// of a Quake III Arena map written as Quake's or Quake II's rules read them, after its items have
// been swapped (`remix_entities`). What each part becomes:
//
// - **Jump pads** (`trigger_push` aimed at a target): the pad's own aim solved once under the
//   game's gravity, the angle and the speed the other rules push along. Those rules push for as
//   long as a player is in the pad's box, so the flight starts at the box's top.
// - **Teleporters**: the place a `trigger_teleport` names, whatever class it has, is the other
//   rules' destination.
// - **Movers**: doors, buttons and lifts keep their brushes with this game's own defaults
//   written out (its doors are four times as fast as Quake's); what only bobs, swings or turns
//   for show stands still as a wall.
// - **Relays and delays** are the other rules' relay, so a button that opens a door through one
//   still does.
// - **Views and starts**: the intermission's camera looks at its target; a map with team starts
//   alone gives them to everyone; the first start of the match is a game alone's too.
// - A Return to Castle Wolfenstein map comes here in the same words (classic/rtcw_map.hpp), with
//   Quake II's own hinged doors and breaking walls when that game plays it.
// - What a match of free for all leaves out, and what no other rules know (speakers, shooters,
//   team flags), is left out.
//
// ge:summary Classic remix: a Quake III Arena map's entities as Quake's and Quake II's rules read
// ge:keywords remix classic-remix arena_map_entities other-game-map q3-map jump-pad trigger_push
// ge:keywords trigger_teleport misc_teleporter_dest func_static mover-defaults info_intermission
// ge:skill shooter
// ge:test tests/shooters_edge_remix_test.cpp
#pragma once

#include <string>
#include <string_view>

#include "bsp/map.hpp"

namespace shooters_edge::client {

// `text` (the entities of the Quake III Arena map `map`, for its brush models' boxes) as game
// `to`'s ("q1", "q2") rules read them, into `out`. False with `error` when it does not parse.
bool arena_map_entities(std::string_view text, const ge::bsp::Map& map, std::string_view to,
                        std::string& out, std::string& error);

}  // namespace shooters_edge::client
