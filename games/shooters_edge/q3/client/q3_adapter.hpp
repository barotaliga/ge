// Quake III Arena's adapter: how the window finds the game's maps, models, sounds, configs and
// recordings in its packs (client/game_adapter.hpp), and which recordings it opens as its own.
//
// ge:summary Quake III Arena's game adapter: its files and recordings for the window
// ge:keywords q3 q3_adapter game-adapter client-module playdemo dm_68 install
// ge:skill shooter
// ge:test tests/shooters_edge_q3_adapter_test.cpp
#pragma once

#include "shooters_edge/client/game_adapter.hpp"

namespace shooters_edge::client {

// Quake III Arena's adapter (the game row "q3").
const GameAdapter& q3_adapter();

}  // namespace shooters_edge::client
