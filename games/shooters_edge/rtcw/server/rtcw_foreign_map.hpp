// ANOTHER GAME'S MAP IN A MATCH of Return to Castle Wolfenstein (classic remix): the entities of a
// Quake, Quake II or Quake III Arena map as these rules read them, and the script a match needs,
// which such a map has none of. Two sides fight for kills until the time is up; there is nothing to
// blow up and nothing to carry.
//
// - **Where the sides appear.** The starts of a map for everyone are split in two halves by the two
//   that lie farthest apart, the Axis about one, the Allies about the other; a capture map's sides
//   keep their own. Each start serves the first body and every wave.
// - **Items** lie as this game's by role (defs/rtcw_item_roles.hpp), on the floor their own game
//   had them on; of things that take turns in one place the first stays. Powerups, keys and flags
//   go.
// - **Movers** run by this game's keys: a door's flags, its speed, wait and lip where the map left
//   them to its own game; a lift is a door that opens upwards; a button is pressed by walking into
//   it. A door nothing names, and every lift, opens to whoever comes near
//   (rtcw_foreign_parts.hpp).
// - **Pads** that push along an angle are given the top of that flight as the place they aim at.
// - **Triggers** answer every player; one that waits, or takes something out of the level, does so
//   through a delay and a kill of this game's.
// - **What is left out**: monsters, lights, sounds, and whatever its own game leaves out of a match
//   of sides.
//
// ge:summary Another game's map's entities, and a match script, as RtCW's match rules read them
// ge:keywords rtcw foreign-map remix q1-map q2-map q3-map entity-text rtcw_foreign_level sides
// ge:keywords start-split jump-pad func_plat teleporter game_manager door-defaults
// ge:skill shooter classic
// ge:test tests/rtcw_foreign_map_test.cpp
#pragma once

#include <string>
#include <string_view>

#include "brush/map.hpp"

namespace shooters_edge::server {

struct RtcwForeignLevel {
  std::string entities;  // the map's entity text, rewritten
  std::string script;    // the match's script (rtcw_match_script.hpp)
};

// `map`, a map of game `game` ("q1", "q2", "q3") called `name` whose cells are brushes
// (brush/cells.hpp), for a match. False with `why` when the game is not known, its text does not
// read, or it has no place to start from.
bool rtcw_foreign_level(const ge::brush::Map& map, std::string_view game, std::string_view name,
                        RtcwForeignLevel& out, std::string& why);

}  // namespace shooters_edge::server
