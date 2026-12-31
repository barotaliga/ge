// Quake's row of the bots' module table (bots/bot_module.hpp): its programs' rules (a progs, a
// match mod's module, our own rules in C++) are its own, and their bots read Quake's arsenal. Its
// maps are clip hulls, walked with the programs' own move, so the row names no nav move (a map of
// brushes under its rules, a remix's, plays without bots), and the rules hand a client its view.
//
// ge:summary Quake's row of the bots' module table: its programs' rules and its arsenal
// ge:keywords bot-module q1 module-row q1_bot_module programs-rules
// ge:skill bots shooter
// ge:test tests/shooters_edge_game_module_test.cpp
#include "shooters_edge/bots/bot_module.hpp"
#include "shooters_edge/games/q1/bots/q1_arsenal.hpp"
#include "shooters_edge/games/q1/server/qc_server.hpp"
#include "shooters_edge/games/q1/server/qvm_server.hpp"

namespace shooters_edge::bots {

namespace {

bool runs(const server::RulesRunner& rules) {
  return server::qc_of(rules) != nullptr || server::qvm_of(rules) != nullptr;
}

const BotArsenal& arsenal(const server::RulesRunner&) { return first_arsenal(); }

}  // namespace

extern const BotModule q1_bot_module;
const BotModule q1_bot_module{.id = "q1", .runs = &runs, .arsenal = &arsenal};

}  // namespace shooters_edge::bots
