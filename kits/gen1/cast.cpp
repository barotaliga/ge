// Things made and sent through their states (cast.hpp).
//
// ge:summary Making a thing of a kind, entering a state with its action, and the clock
// ge:keywords make_body enter_state count_down hurry state action remove
// ge:skill gen1
// ge:test tests/gen1_monster_test.cpp
#include "gen1/cast.hpp"

#include <algorithm>

namespace ge::gen1 {

Body& make_body(Cast& cast, int kind, Fixed x, Fixed y) {
  const Kind& k = cast.kinds[size_t(kind)];
  Body made;
  made.x = x;
  made.y = y;
  made.radius = k.radius;
  made.height = k.height;
  made.flags = k.flags;
  made.kind = kind;
  made.health = k.health;
  made.reaction = cast.no_reaction ? 0 : k.reaction;
  made.last_looked = cast.chance->play() % kMostPlayers;
  made.state = k.first;
  if (k.first != kNone) made.ticks = cast.states[size_t(k.first)].ticks;
  Body& body = add_body(*cast.level, made);
  body.z = body.floor;
  cast.turns->push_back({kBodyTurn, body.self});
  return body;
}

bool enter_state(Cast& cast, Body& body, int state) {
  do {
    if (state == kNone) {
      body.state = kNone;
      remove_body(*cast.level, body);
      return false;
    }
    const State& entered = cast.states[size_t(state)];
    body.state = state;
    body.ticks = entered.ticks;
    if (entered.act != nullptr) entered.act(cast, body);
    if (!body.live) return false;
    state = entered.next;
  } while (body.ticks == 0);
  return true;
}

bool count_down(Cast& cast, Body& body) {
  if (body.ticks == kForEver) return true;
  body.ticks -= 1;
  if (body.ticks != 0) return true;
  return enter_state(cast, body, cast.states[size_t(body.state)].next);
}

void hurry(Cast& cast, Body& body) {
  body.ticks = std::max(body.ticks - (cast.chance->play() & 3), 1);
}

}  // namespace ge::gen1
