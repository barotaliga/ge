// Quake II's row of the bots' module table (bots/bot_module.hpp): its own rules' bots read its
// arsenal (its mission pack's on top), walk its maps' nav with its rules' air acceleration, and
// turn with the delta its rules add to a view.
//
// ge:summary Quake II's row of the bots' module table: its arsenal, nav move and seat view
// ge:keywords bot-module q2 module-row q2_bot_module seat_view
// ge:skill bots shooter
// ge:test tests/shooters_edge_q2_bots_server_test.cpp
#include "shooters_edge/bots/bot_module.hpp"
#include "shooters_edge/games/q2/bots/q2_arsenal.hpp"
#include "shooters_edge/games/q2/server/q2_server.hpp"

namespace shooters_edge::bots {

namespace {

bool runs(const server::RulesRunner& rules) { return server::q2_of(rules) != nullptr; }

const BotArsenal& arsenal(const server::RulesRunner& rules) {
  return server::q2_of(rules)->worn_ours ? q2_own_arsenal() : q2_arsenal();
}

SeatView seat_view(const server::RulesRunner& rules, int slot) {
  const server::Q2Server& q = *server::q2_of(rules);
  SeatView v;
  v.takes_view = q.opt.clients_take_view;
  v.forced = q.players[slot].forced;
  v.delta = q.players[slot].move.delta_angles;
  return v;
}

}  // namespace

extern const BotModule q2_bot_module;
const BotModule q2_bot_module{
    .id = "q2", .runs = &runs, .arsenal = &arsenal, .seat_view = &seat_view};

}  // namespace shooters_edge::bots
