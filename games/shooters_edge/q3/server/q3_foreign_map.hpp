// ANOTHER GAME'S MAP ON QUAKE III ARENA'S RULES (classic remix): the entity text of a Quake or
// Quake II map as these rules read it. Its items stand as this game's by role
// (`q3_dressed_entities`); what the map itself does is rewritten here:
//
// - **Left out of a match**: what the map's own game leaves out of deathmatch, and every class
//   these rules know nothing of (monsters, speakers, lights that hum).
// - **Pads**: another game's `trigger_push` pushes along an angle at ten times its speed; it is
//   given a target at the top of that flight, which is how a pad is aimed here.
// - **Teleporters**: a landing is raised to where a player's origin stands (Quake's lies on the
//   floor), and Quake II's teleporter, which has no brushes, is a box above its disc.
// - **Movers**: the speeds, waits and lips the map's own game gives a door, a button or a lift that
//   names none are written out; Quake's doors that touch move as one team
//   (classic/hosted_movers.hpp). A wall that only
//   stands is a static model; doors that turn or hide (this game has none) are open.
// - **Relays** and triggers that go off once take this game's names.
// - **The intermission's view** looks the way Quake's `mangle` says.
//
// ge:summary Another game's map's entity text as Quake III Arena's rules read it
// ge:keywords q3 foreign-map remix q1-map q2-map entity-text q3_foreign_entities jump-pad
// ge:keywords trigger_push teleporter door-team mover-defaults func_wall
// ge:skill shooter
// ge:test tests/shooters_edge_q3_foreign_map_test.cpp
#pragma once

#include <string>
#include <string_view>

#include "brush/map.hpp"

namespace shooters_edge::server {

// The entities of `map`, a map of game `game` ("q1", "q2", or "rtcw" once `rtcw_map_entities` has
// written its text in this family's words), as Quake III Arena's rules read them,
// into `out`. False with `error` when the game is not known or the text does not read.
bool q3_foreign_entities(const ge::brush::Map& map, std::string_view game, std::string& out,
                         std::string& error);

}  // namespace shooters_edge::server
