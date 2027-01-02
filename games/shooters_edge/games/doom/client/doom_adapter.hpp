// DOOM'S GAME ADAPTER: what the shared client asks the game for (client/module/game_adapter.hpp).
//
// This far it says which maps an install has; what its archives hold (maps, pictures, sounds,
// recordings) is read by the rows after it (docs/goals/M61.md), and until then each ask is refused
// in words a player reads.
//
// ge:summary Doom's game adapter: the maps an install has, and what this version reads of it
// ge:keywords doom doom_adapter game-adapter list_maps map_info
// ge:skill shooter
// ge:test tests/doom_install_test.cpp
#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "shooters_edge/client/module/game_adapter.hpp"

namespace shooters_edge::client {

// Doom's adapter (the game row "doom").
const GameAdapter& doom_adapter();

// The maps of the game the install at `root` is played as, in the order they are played.
std::vector<std::string> doom_install_maps(const std::filesystem::path& root);

}  // namespace shooters_edge::client
