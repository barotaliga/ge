// Quake II's row of the game module table (server/game_module.hpp): its rules run a map that
// carries brushes (the families 38 and 46; a program's rules trace clip hulls), made with the
// server's numbers and the mission pack its folder names (`q2_pack_of_folder`).
//
// ge:summary Quake II's row of the game module table: its rules for a map that carries brushes
// ge:keywords game-module q2 module-row make_rules takes_map brush-map q2_pack_of_folder
// ge:skill shooter
// ge:test tests/shooters_edge_game_module_test.cpp
#include <memory>

#include "shooters_edge/q2/server/q2_pack.hpp"
#include "shooters_edge/q2/server/q2_server.hpp"
#include "shooters_edge/server/game_module.hpp"

namespace shooters_edge::server {

namespace {

bool takes_map(const MapSpec& map) { return map.brushes != nullptr; }

RulesRunner make_rules(const ModuleRules& opt) {
  Q2ServerOptions so;
  so.seed = opt.seed;
  so.clients_take_view = opt.clients_take_view;
  so.speedjump = opt.speedjump;
  so.pack = q2_pack_of_folder(opt.folder);
  std::unique_ptr<Q2Server> s = make_q2_server(so);
  if (opt.max_clients > 0) s->sv.set.maxclients = opt.max_clients;
  return q2_runner(std::move(s));
}

}  // namespace

extern const GameModule q2_game_module;
const GameModule q2_game_module{"q2", "Quake II", &takes_map, &make_rules};

}  // namespace shooters_edge::server
