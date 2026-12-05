// Quake III Arena's row of the bots' module table (bots/bot_module.hpp): its own rules' bots read
// its arsenal, walk its maps' nav with its move (top speed 320, friction 6, the air barely
// steered, its swim and water jump) and turn with the view its rules hold.
//
// ge:summary Quake III Arena's row of the bots' module table: its arsenal, nav move and seat view
// ge:keywords bot-module q3 module-row q3_bot_module seat_view nav_move q3_nav_move
// ge:skill bots shooter
// ge:test tests/shooters_edge_q3_bots_test.cpp
#include "shooterbots/map_nav.hpp"
#include "shooters_edge/bots/bot_module.hpp"
#include "shooters_edge/q3/bots/q3_arsenal.hpp"
#include "shooters_edge/q3/defs/q3_move.hpp"
#include "shooters_edge/q3/server/q3_server.hpp"

namespace shooters_edge::bots {

namespace {

namespace gc = ge::classic;

bool runs(const server::RulesRunner& rules) { return server::q3_of(rules) != nullptr; }

const BotArsenal& arsenal(const server::RulesRunner&) { return q3_arsenal(); }

// The game's move as the nav plans with it: Quake II's ground and air (its friction, a jump's
// flight steered by an acceleration of 1 against the whole wish, its swim and water jump), at the
// game's own top speed.
ge::shooter::MoveSettings nav_move(const server::RulesRunner&) {
  ge::shooter::MoveSettings m = q2_nav_move(0);
  m.maxspeed = static_cast<float>(gc::kQ3DefaultSpeed);
  m.friction = gc::kQ3Friction;
  return m;
}

SeatView seat_view(const server::RulesRunner& rules, int slot) {
  const server::Q3Server& q = *server::q3_of(rules);
  SeatView v;
  v.takes_view = q.opt.clients_take_view;
  v.forced = q.hands[slot].forced;
  v.delta = q.hands[slot].delta;
  return v;
}

}  // namespace

extern const BotModule q3_bot_module;
const BotModule q3_bot_module{
    .id = "q3", .runs = &runs, .arsenal = &arsenal, .nav_move = &nav_move, .seat_view = &seat_view};

}  // namespace shooters_edge::bots
