// QUAKE II'S ADAPTER (client/module/game_adapter.hpp): its files, maps, recordings and console's
// table, reached by the shared client through Quake II's row of the client's module table.
//
// ge:summary Quake II's adapter: the shared client's table of its files, maps and recordings
// ge:keywords q2 q2_adapter game-adapter client-module
// ge:skill shooter
// ge:test tests/shooters_edge_game_adapter_test.cpp
#pragma once

#include "shooters_edge/client/module/game_adapter.hpp"

namespace shooters_edge::client {

const GameAdapter& q2_adapter();

extern const PageFiles kQ2PageFiles;  // q2_page_files.cpp

}  // namespace shooters_edge::client
