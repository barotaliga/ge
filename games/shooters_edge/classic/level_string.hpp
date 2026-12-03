// A CLASSIC LEVEL STRING, as an exit or a `map` command names the next level
// (`eou1_.cin+*bunk1$start`, `end.cin+victory.pcx`): the movies and pictures shown first, the map,
// the spawn spot, and whether a new unit starts. Quake II's campaign reads it at every exit, and
// the shared client reads its `newgame` alias's first map with it.
//
// ge:summary A classic level string read: the shows first, the map, the spawn spot, a new unit
// ge:keywords level-string exit changelevel unit spawn-spot cinematic newgame level_string
// ge:skill classic shooter
// ge:test tests/shooters_edge_q2_campaign_test.cpp
#pragma once

#include <string>

namespace ge::classic {

// A level string as an exit names it (`eou1_.cin+*bunk1$start`, `end.cin+victory.pcx`): the
// movies and pictures shown first (`+` joined), the map ("" none: the game is over), the spawn
// spot after `$`, and whether a `*` starts a new unit.
struct LevelString {
  std::string shows, map, spawn;
  bool unit = false;
};
LevelString level_string(const std::string& text);

}  // namespace ge::classic
