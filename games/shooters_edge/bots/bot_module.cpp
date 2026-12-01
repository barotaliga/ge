// The bots' module table's lookups (bot_module.hpp); the rows are bot_modules.cpp's.
//
// ge:summary The bots' module table's lookup by rules
// ge:keywords bot-module module-table bot_module_of
// ge:skill bots shooter
// ge:test tests/shooters_edge_game_module_test.cpp
#include "shooters_edge/bots/bot_module.hpp"

namespace shooters_edge::bots {

const BotModule* bot_module_of(const server::RulesRunner& rules) {
  if (!rules) return nullptr;
  for (const BotModule* m : bot_modules())
    if (m->runs(rules)) return m;
  return nullptr;
}

}  // namespace shooters_edge::bots
