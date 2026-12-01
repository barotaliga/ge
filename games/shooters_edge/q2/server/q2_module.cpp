// Quake II's row of the game module table (server/game_module.hpp): its rules run a map that
// carries brushes (the families 38 and 46; a program's rules trace clip hulls), made with the
// server's numbers and the mission pack its folder names (`q2_pack_of_folder`).
//
// ge:summary Quake II's row of the game module table: its rules for a map that carries brushes
// ge:keywords game-module q2 module-row make_rules takes_map brush-map q2_pack_of_folder
// ge:skill shooter
// ge:test tests/shooters_edge_game_module_test.cpp
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>

#include "shooters_edge/q2/server/q2_native.hpp"
#include "shooters_edge/q2/server/q2_pack.hpp"
#include "shooters_edge/q2/server/q2_save.hpp"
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

// Its own save's map, or a mod's game library's save's.
std::string save_map(std::span<const uint8_t> bytes, std::string_view name, std::string& error) {
  std::string map = q2_save_map(bytes, name, error);
  if (!map.empty()) return map;
  std::string why;
  map = native_q2_save_map(bytes, name, why);
  if (!map.empty()) error.clear();
  return map;
}

std::string pack_start_map(const std::string& folder) {
  return std::string(q2_pack_start_map(q2_pack_of_folder(folder)));
}

}  // namespace

extern const GameModule q2_game_module;
const GameModule q2_game_module{.id = "q2",
                                .name = "Quake II",
                                .takes_map = &takes_map,
                                .make_rules = &make_rules,
                                .save_map = &save_map,
                                .pack_start_map = &pack_start_map,
                                .find_library = &find_native_library};

}  // namespace shooters_edge::server
