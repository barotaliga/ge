// `secli hotspots`: A MAP'S HOT SPOT FILE MADE FROM RECORDED GAMES
// (kits/shooterbots/hotspots.hpp the file, client/demos/demo_hotspots.hpp the reading,
// livemap/hot_map.hpp the pictures).
//
//   hotspots build <recording|folder>...   every recording named or found under a folder (any
//       format the demo reader opens, packed or archived) read; one `<map>.hot` a map written in
//       `--out` (default `hotspots`), added to the one already there (a recording it names is not
//       read in twice); `--map=<name>` keeps one map's recordings, told by each recording's own
//       first frames, not its file name. With the map found in the game's install: the deaths in a
//       liquid named, and the pictures `<map>.png` (danger, attack, camping spots, liquid deaths,
//       rocket jumps), `<map>-danger.png`, `<map>-attack.png`, `<map>-rate.png` (the circles by
//       weight a minute spent there) and `<map>-stay.png` (the time spent).
//   hotspots draw <file.hot>               the pictures drawn again from a file (`--merge`,
//       `--size`), beside it or in `--out`.
//   hotspots maps <recording|folder>...    each recording's map, read off its first frames.
//
// The answer tables each map's counts and its hottest spots (their numbers are the pictures').
// The pictures need the live map's library (built with the GPU's brush scene); without it the
// files are written alone.
//
// ge:summary secli hotspots: recordings read into each map's hot spot file and its pictures
// ge:keywords secli hotspots hotspots-build hotspots-draw hotspots-maps hot-file waypoints demos
// ge:keywords folder map-name danger attack rocket-jump pictures
// ge:skill agent-interface bots replay
// ge:test tests/shooters_edge_cli_hotspots_test.cpp
#pragma once

#include <vector>

#include "cli/game/gamecli.hpp"

namespace shooters_edge::cli {

// The commands' rows and their flags, for the Spec.
std::vector<ge::gamecli::Command> hotspots_commands();
std::vector<ge::gamecli::CommandFlags> hotspots_flags();

}  // namespace shooters_edge::cli
