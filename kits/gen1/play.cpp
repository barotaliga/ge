// Movers and lights take their turns in a level (play.hpp).
//
// ge:summary Joins the machine that moves rooms to the bodies and the list of turns
// ge:keywords play mover light turn fits squeezed settle squash
// ge:skill gen1
// ge:test tests/gen1_orders_test.cpp
#include "gen1/play.hpp"

#include <utility>

#include "gen1/fit.hpp"

namespace ge::gen1 {

namespace {

bool everybody_fits(void* p, int room, bool harms) {
  Play& play = *static_cast<Play*>(p);
  const PlayHooks& on = play.hooks;
  bool all = true;
  room_moved(play.level, room, [&](Body& body) {
    if (on.squeezed == nullptr || !on.squeezed(on.game, play, body, harms)) all = false;
  });
  return all;
}

void tell_moved(void* p, sectors::Mover& mover, sectors::MoverEvent event) {
  Play& play = *static_cast<Play*>(p);
  if (play.hooks.moved != nullptr) play.hooks.moved(play.hooks.game, play, mover, event);
}

}  // namespace

Play make_play(Level level) {
  Play play;
  play.level = std::move(level);
  play.movers = sectors::make_movers(play.level.map.form);
  return play;
}

int start_mover(Play& play, const sectors::Mover& mover) {
  const int place = sectors::add_mover(play.movers, mover);
  play.turns.push_back({kMoverTurn, place});
  return place;
}

void start_light(Play& play, const sectors::Light& light) {
  play.turns.push_back({kLightTurn, int(play.lights.size())});
  play.lights.push_back(light);
}

bool act_room(Play& play, const Actor& actor) {
  Level& level = play.level;
  if (actor.kind == kLightTurn) {
    sectors::step_light(play.lights[size_t(actor.index)], level.map.form, level.changes,
                        [&] { return play.chance.play(); });
    return true;
  }
  return sectors::step_mover(play.movers, actor.index, level.map.form, level.changes,
                             {&play, everybody_fits, tell_moved});
}

void squash(Body& body) {
  body.flags &= ~kSolid;
  body.height = {};
  body.radius = {};
}

}  // namespace ge::gen1
