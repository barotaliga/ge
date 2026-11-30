// The client's game module table's lookups (client_module.hpp).
//
// ge:summary The client's game module table's lookups: a row by its game's id
// ge:keywords client-module client_module module-table
// ge:skill shooter
// ge:test tests/shooters_edge_game_module_test.cpp
#include "shooters_edge/client/client_module.hpp"

namespace shooters_edge::client {

const ClientModule* client_module(std::string_view id) {
  for (const ClientModule* m : client_modules())
    if (id == m->id) return m;
  return nullptr;
}

}  // namespace shooters_edge::client
