// The game modules' network table's lookup (net_module.hpp); the rows are net_modules.cpp's.
//
// ge:summary The game modules' network table's lookup by id
// ge:keywords net-module module-table net_module
// ge:skill shooter net
// ge:test tests/shooters_edge_game_module_test.cpp
#include "shooters_edge/net/net_module.hpp"

namespace shooters_edge::net {

const NetModule* net_module(std::string_view id) {
  for (const NetModule* m : net_modules())
    if (id == m->id) return m;
  return nullptr;
}

}  // namespace shooters_edge::net
