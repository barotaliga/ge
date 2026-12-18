// Quake's row of the game module table (server/game_module.hpp): its rules are a program's, run on
// the program server, which plays every map no other row takes (`takes_map` false). Its rules are
// made from the program the server was handed (`ModuleRules::program`: the packs' `progs.dat`, a
// mod's, or our own rules as a native program), and every program's rules, the QC program's and a
// compiled module's, are its own (`runs`).
//
// ge:summary Quake's row of the game module table: a program's rules on the program server
// ge:keywords game-module q1 module-row make_rules program-rules qc-server q1_game_module
// ge:skill shooter progs
// ge:test tests/shooters_edge_game_module_test.cpp
#include <memory>
#include <string>

#include "shooters_edge/q1/server/qc_server.hpp"
#include "shooters_edge/q1/server/qvm_server.hpp"
#include "shooters_edge/server/game_module.hpp"

namespace shooters_edge::server {

namespace {

bool takes_map(const MapSpec& /*map*/) { return false; }  // the fallback: no row takes it

RulesRunner make_rules(const ModuleRules& opt) {
  if (opt.program == nullptr) return {};
  QcServerOptions so;
  so.seed = opt.seed;
  if (opt.max_clients > 0) so.loop.maxclients = opt.max_clients;
  if (opt.max_entities > 0) so.loop.max_edicts = opt.max_entities;
  so.loop.move.speedjump = opt.speedjump;
  std::string error;
  std::unique_ptr<QcServer> qc = make_qc_server(*opt.program, so, error);
  if (!qc) return {};
  return qc_runner(std::move(qc));
}

bool runs(const RulesRunner& rules) { return qc_of(rules) != nullptr || qvm_of(rules) != nullptr; }

}  // namespace

extern const GameModule q1_game_module;
const GameModule q1_game_module{
    .id = "q1", .name = "Quake", .takes_map = &takes_map, .make_rules = &make_rules, .runs = &runs};

}  // namespace shooters_edge::server
