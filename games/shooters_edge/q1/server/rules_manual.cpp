// The rules' own settings for the reference manual, made with no map (rules_manual.hpp).
//
// ge:summary The rules' own settings made with no map for the reference manual: Quake's
// ge:summary and each game module's
// ge:keywords rules-settings manual rules_manual add_mod_settings game_module
// ge:skill console shooter
// ge:test tests/shooters_edge_manual_test.cpp
#include "shooters_edge/q1/server/rules_manual.hpp"

#include <memory>
#include <string>

#include "shooters_edge/server/game_module.hpp"
#include "shooters_edge/server/rules_runner.hpp"

namespace shooters_edge::server {

void rules_manual(std::string_view games, std::vector<ge::console::ManualEntry>& out) {
  const std::string first(games.substr(0, games.find(',')));
  const std::string layer = "game:" + first;
  std::vector<ge::console::ManualEntry> made;
  if (first == "q1" || first == "qw") {
    auto rules = std::make_unique<RulesCommon>();
    add_mod_settings(*rules, ge::shooter::ServerSettings{});
    made = ge::console::describe_settings(rules->cvars, layer);
  } else if (const GameModule* m = game_module(first); m != nullptr) {
    ModuleRules no_server;
    no_server.clients_take_view = false;
    const RulesRunner rules = m->make_rules(no_server);
    made = ge::console::describe_settings(rules->cvars, layer);
  }
  out.insert(out.end(), made.begin(), made.end());
}

}  // namespace shooters_edge::server
