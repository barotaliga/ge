// Quake's and QuakeWorld's adapter (client/module/game_adapter.hpp): the shared parts the window
// reads Quake's content with (mods, programs, maps, models, demos), Quake's client row's `adapter`
// (q1_module.cpp).
//
// ge:summary Quake's adapter: the shared parts the window reads Quake's content with
// ge:keywords qw-adapter quake adapter game-adapter mods maps demos
// ge:skill shooter
// ge:test tests/shooters_edge_game_adapter_test.cpp
#pragma once

#include "shooters_edge/client/module/game_adapter.hpp"

namespace shooters_edge::client {

const GameAdapter& qw_adapter();

extern const PageFiles kQwPageFiles;  // q1_page_files.cpp

}  // namespace shooters_edge::client
