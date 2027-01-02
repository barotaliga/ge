// THE ORDER THINGS TAKE THEIR TURNS IN: one list of everything in a level that acts by itself,
// bodies and moving rooms alike, oldest first. What is made during a tic goes to the end and takes
// its first turn in that same tic. Who goes first decides who is hit, so the list is part of a
// level's state.
//
// ge:summary One list of everything that acts in a level, in the order it was made
// ge:keywords order thinker thinkers turn tic run-list take_turns turnlist append removed
// ge:skill gen1
// ge:test tests/gen1_move_test.cpp
#pragma once

#include <algorithm>
#include <cstddef>
#include <vector>

namespace ge::gen1 {

inline constexpr int kBodyTurn = 0;  // the actor is a body (cast.hpp makes these)

// `kind` is the game's but for `kBodyTurn`: each kind of moving room has one. `index` is the place
// in that kind's own store.
struct Actor {
  int kind = 0, index = 0;
  template <class Io>
  friend void describe(Io& io, Actor& v) {
    io(v.kind);
    io(v.index);
  }
};

// Calls `act(actor)` for each in turn. One that answers false is gone from the list when all have
// had their turn; whatever held its place can be given up at once.
template <class Act>
void take_turns(std::vector<Actor>& actors, Act&& act) {
  constexpr int kGone = -1;
  bool any_gone = false;
  for (size_t i = 0; i < actors.size(); ++i) {
    const Actor actor = actors[i];
    if (act(actor)) continue;
    actors[i].kind = kGone;
    any_gone = true;
  }
  if (any_gone) std::erase_if(actors, [](const Actor& a) { return a.kind == kGone; });
}

}  // namespace ge::gen1
