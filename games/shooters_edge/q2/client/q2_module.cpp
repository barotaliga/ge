// QUAKE II'S ROW of the client's game module table (client/client_module.hpp): its answers for
// the shared client.
//
// ge:summary Quake II's row of the client's game module table
// ge:keywords q2 client-module module-table q2_client_module
// ge:skill shooter
// ge:test tests/shooters_edge_game_module_test.cpp
#include "shooters_edge/client/client_module.hpp"
#include "shooters_edge/q2/client/q2_shells.hpp"

namespace shooters_edge::client {

extern const ClientModule q2_client_module;
const ClientModule q2_client_module{
    .id = "q2",
    .flash_ejection = &q2_flash_ejection,
};

}  // namespace shooters_edge::client
