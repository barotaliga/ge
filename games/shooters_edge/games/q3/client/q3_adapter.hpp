// Quake III Arena's adapter: how the window finds the game's maps, models, sounds, configs and
// recordings in its packs (client/module/game_adapter.hpp), and which recordings it opens as its
// own.
//
// ge:summary Quake III Arena's game adapter: its files and recordings for the window
// ge:keywords q3 q3_adapter game-adapter client-module playdemo dm_68 install
// ge:skill shooter
// ge:test tests/shooters_edge_q3_adapter_test.cpp
#pragma once

#include <string>
#include <vector>

#include "shooters_edge/client/module/game_adapter.hpp"

namespace shooters_edge::client {

// Quake III Arena's adapter (the game row "q3").
const GameAdapter& q3_adapter();

// The lines the game prints as it looks for the demo `name`: each protocol's file under `demos/`
// in the game's order, "Not found: <path>" until "Demo file: <path>"; first "Protocol <n> not
// supported for demos" for a name in another protocol; none for a path or a name in its own.
void q3_demo_tries(const GameAdapter& self, const SearchPath& files, const std::string& name,
                   std::vector<std::string>& lines);

extern const PageFiles kQ3PageFiles;  // q3_page_files.cpp

}  // namespace shooters_edge::client
