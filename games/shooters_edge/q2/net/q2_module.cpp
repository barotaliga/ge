// Quake II's row of the game modules' network table (net/net_module.hpp): its own protocol's
// server game (q2_game.hpp), which the dedicated server runs on `fs_basegame q2`.
//
// ge:summary Quake II's row of the network module table: its own protocol's server game
// ge:keywords net-module q2 module-row server-game fs_basegame
// ge:skill shooter net
// ge:test tests/shooters_edge_game_module_test.cpp
#include "shooters_edge/net/net_module.hpp"
#include "shooters_edge/q2/net/q2_game.hpp"

namespace shooters_edge::net {

extern const NetModule q2_net_module;
const NetModule q2_net_module{"q2", "Quake II", &q2_game};

}  // namespace shooters_edge::net
