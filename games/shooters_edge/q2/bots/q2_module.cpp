// Quake II's row of the bots' module table (bots/bot_module.hpp): its own rules' bots read its
// arsenal (its mission pack's on top), walk its maps' nav with its rules' air acceleration, and
// turn with the delta its rules add to a view.
//
// ge:summary Quake II's row of the bots' module table: its arsenal, nav move and seat view
// ge:keywords bot-module q2 module-row q2_bot_module seat_view nav_move
// ge:skill bots shooter
// ge:test tests/shooters_edge_q2_bots_server_test.cpp
#include "shooterbots/map_nav.hpp"
#include "shooters_edge/bots/bot_module.hpp"
#include "shooters_edge/q2/bots/q2_arsenal.hpp"
#include "shooters_edge/q2/server/q2_server.hpp"

namespace shooters_edge::bots {

namespace {

bool runs(const server::RulesRunner& rules) { return server::q2_of(rules) != nullptr; }

const BotArsenal& arsenal(const server::RulesRunner&) { return q2_arsenal(); }

ge::shooter::MoveSettings nav_move(const server::RulesRunner& rules) {
  return q2_nav_move(server::q2_air_accelerate(*server::q2_of(rules)));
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
    .id = "q2", .runs = &runs, .arsenal = &arsenal, .nav_move = &nav_move, .seat_view = &seat_view};

}  // namespace shooters_edge::bots
