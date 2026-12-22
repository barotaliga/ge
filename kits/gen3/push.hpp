// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// A MOVER'S PUSH: what a moving brush model takes along and what it shoves, for every game on the
// technology. The game says what can be pushed and keeps its own places; the kit moves, tests and
// puts back.
//
// - **One part's move** (`push_part`): the part is unlinked, everything near the box it sweeps
//   (a ball round its pivot when it is turned or turning) is listed, then the part is moved and
//   linked where it ends. Each listed entity the game calls pushable that rides the part or ends
//   inside it is carried; one that cannot be carried and cannot stay stops the part, and
//   everything the push moved goes back. A part the game says crushes never stops: what blocks
//   it is crushed instead.
// - **Carried** (`carry`): moved by the part's move plus the shift its turn gives a point at that
//   arm from the pivot, its view's yaw turned with it; one that does not ride the part loses its
//   ground. A pusher that stops at what it meets carries only its riders. Inside something where
//   it lands, a game that asks searches spots round the landing (below), else the body goes back
//   to where it stood: that is fine too when the old place is free (a rider a trapdoor slides
//   from under), and it then loses its ground and is no longer counted as moved.
// - **The search round a landing** (a game's `push_search()`): the reach is half the body's
//   `maxs.x`, the search runs only when that is over 4. Up and down is the outer loop (0, then
//   -4, +4, -8, +8, ...), then x, then y innermost (each -4, +4, -8, +8, ...), every value
//   strictly inside the reach; x and y are never 0. The first spot where the body is not stuck
//   wins and stays moved.
// - **A team's move** (`push_team`): the parts move lead first along the game's chain until one
//   is stopped. Then every part loses the frame (the game shifts its paths and links it where
//   they put it), and the game hears which entity was in the way. True when the team moved.
// - **Stuck**: the body's box at its place, traced where it stands with its clip mask, starts
//   solid. A game may name bodies tested by the capsule their box stands for: on a floor that
//   tilts as it moves a box's corner digs in, and its rider would be left behind.
//
// THE GAME comes in as a value `game` whose members the push calls (`G` is the space's game):
//
//   bool pushable(Ent& check, const Ent& pusher, Vec3f by)   may it be pushed? (`by`: how far
//                                                       the part's move and turn take its origin;
//                                                       a game may act on it here and say no)
//   Vec3f body_at(const Ent&)                           where it is (a client: its player state)
//   void body_push(Ent&, Vec3f move, Vec3f shift)       add the move, then the shift, to every
//                                                       place the game keeps for it
//   void body_put(Ent&, Vec3f at)                       every place it keeps set to `at`
//   int32_t turn_view(Ent&, float yaw)                  turn a client's view by `yaw` degrees,
//                                                       returning the view's turn as it was (0
//                                                       and nothing done for any other)
//   void set_view_turn(Ent&, int32_t turn)              the view's turn put back
//   int32_t clip_mask(const Ent&)                       what stops it
//   int32_t ground_of(const Ent&); void lose_ground(Ent&)
//   bool stops(const Ent& pusher)                       carries only its riders
//   bool crushes(const Ent& pusher); void crush(Ent& victim, Ent& by)
//   void fault(const char* what)                        more moved in a frame than there are slots
//   bool push_search() const                            optional: search round a landing
//   bool capsule(const Ent&) const                      optional: stuck is tested by its capsule
//
// For `push_team` also: `int32_t next_part(const Ent&)` (-1 after the last),
// `void part_move(const Ent&, Vec3f& move, Vec3f& amove)` (this frame's move and turn),
// `void lose_frame(Ent& part)`, `void blocked(Ent& lead, Ent& obstacle)`.
//
// ge:summary A mover's push: riders carried, bodies shoved, a blocked team put back, crushing
// ge:keywords mover-push push_part push_team carry put-back mover-team blocked crush rider
// ge:keywords mover-stop stuck push-search ground-lost swing turned-mover
// ge:keywords tilting-floor capsule-rider
// ge:skill gen3 shooter
// ge:test tests/gen3_push_test.cpp
#pragma once

#include <algorithm>
#include <cstdint>

#include "gen3/body_move.hpp"
#include "gen3/space.hpp"

namespace ge::gen3 {

// What a push moved, kept to put it back.
struct PushMoved {
  int32_t slot = 0;
  sh::Vec3f origin;
  int32_t view_turn = 0;
};

template <class G, class Game>
struct Push {
  Push(Space<G>& s, typename G::Ent* e, Game& g) : space(s), ents(e), game(g) {}
  Space<G>& space;
  typename G::Ent* ents;
  Game& game;
  int count = 0;
  int32_t obstacle = -1;             // what stopped the last part, -1 when none
  PushMoved moved[G::kMaxEntities];  // filled as far as `count`
};

namespace push_detail {

constexpr float mag(float v) { return v < 0 ? -v : v; }

template <class G, class Game>
bool stuck(Push<G, Game>& push, const typename G::Ent& e) {
  const sh::Vec3f at = push.game.body_at(e);
  if constexpr (requires { push.game.capsule(e); }) {
    if (push.game.capsule(e))
      return space_trace_capsule(push.space, push.ents, at, e.r.mins, e.r.maxs, at, e.s.number,
                                 push.game.clip_mask(e))
          .start_solid;
  }
  return space_trace(push.space, push.ents, at, e.r.mins, e.r.maxs, at, e.s.number,
                     push.game.clip_mask(e))
      .start_solid;
}

// How far a turn of `amove` carries a point at `arm` from the pivot.
inline sh::Vec3f swing(sh::Vec3f arm, sh::Vec3f amove) {
  const float turn[3] = {amove.x, amove.y, amove.z};
  const sh::ViewAxes to = view_axes(turn);
  return to.forward * arm.x - to.right * arm.y + to.up * arm.z - arm;
}

template <class G, class Game>
void settle(Push<G, Game>& push, typename G::Ent& e) {
  e.r.origin = push.game.body_at(e);
  space_link(push.space, e);
}

// The spots round a landing, in the order above; true when one is free (the body left there).
template <class G, class Game>
bool search(Push<G, Game>& push, typename G::Ent& e, sh::Vec3f landed) {
  const float reach = e.r.maxs.x / 2;
  if (!(reach > 4)) return false;
  const auto free_at = [&](sh::Vec3f offset) {
    push.game.body_put(e, landed + offset);
    return !stuck(push, e);
  };
  for (float zm = 0; zm < reach; zm += 4)
    for (int zs = zm == 0 ? 1 : 0; zs < 2; ++zs) {
      const float z = zs ? zm : -zm;
      for (float xm = 4; xm < reach; xm += 4)
        for (const float x : {-xm, xm})
          for (float ym = 4; ym < reach; ym += 4)
            for (const float y : {-ym, ym})
              if (free_at({x, y, z})) return true;
    }
  return false;
}

}  // namespace push_detail

// Moves `check` with `pusher` by `move` and the turn `amove`. False when it cannot be moved and
// cannot stay.
template <class G, class Game>
bool push_carry(Push<G, Game>& push, typename G::Ent& check, const typename G::Ent& pusher,
                sh::Vec3f move, sh::Vec3f amove) {
  Game& game = push.game;
  const bool rides = game.ground_of(check) == pusher.s.number;
  if (!rides && game.stops(pusher)) return false;
  if (push.count == G::kMaxEntities) {
    game.fault("a mover's team moved more things in one frame than there are entities");
    return false;
  }
  const sh::Vec3f from = game.body_at(check);
  PushMoved& was = push.moved[push.count++];
  was.slot = check.s.number;
  was.origin = from;
  const sh::Vec3f shift = push_detail::swing(from - pusher.r.origin, amove);
  game.body_push(check, move, shift);
  was.view_turn = game.turn_view(check, amove.y);
  if (!rides) game.lose_ground(check);
  if (!push_detail::stuck(push, check)) {
    push_detail::settle(push, check);
    return true;
  }
  if constexpr (requires { game.push_search(); }) {
    if (game.push_search() && push_detail::search(push, check, game.body_at(check))) {
      push_detail::settle(push, check);
      return true;
    }
  }
  game.body_put(check, from);
  if (push_detail::stuck(push, check)) return false;
  --push.count;
  game.lose_ground(check);
  return true;
}

// Everything the push moved, back where it was, last first.
template <class G, class Game>
void push_put_back(Push<G, Game>& push) {
  for (int i = push.count; i-- > 0;) {
    const PushMoved& was = push.moved[i];
    typename G::Ent& e = push.ents[was.slot];
    push.game.body_put(e, was.origin);
    push.game.set_view_turn(e, was.view_turn);
    space_link(push.space, e);
  }
}

// One part's move for the frame. False when something would not give way (`push.obstacle`):
// everything the push moved is back where it was.
template <class G, class Game>
bool push_part(Push<G, Game>& push, typename G::Ent& pusher, sh::Vec3f move, sh::Vec3f amove) {
  using push_detail::mag;
  Game& game = push.game;
  const auto& box = pusher.r;
  // (mins, maxs): the part's box where it ends; (swept_mins, swept_maxs): all it passes through.
  sh::Vec3f mins, maxs, swept_mins, swept_maxs;
  if (const sh::Vec3f still{}; !(box.angles == still) || !(amove == still)) {
    sh::Vec3f corner;
    for (int i = 0; i < 3; ++i) corner[i] = std::max(mag(box.maxs[i]), mag(box.mins[i]));
    const float radius = sh::length(corner);
    for (int i = 0; i < 3; ++i) {
      const float middle = box.origin[i] + move[i];
      mins[i] = middle - radius, maxs[i] = middle + radius;
      swept_mins[i] = mins[i] - move[i], swept_maxs[i] = maxs[i] - move[i];
    }
  } else {
    swept_mins = box.absmin, swept_maxs = box.absmax;
    mins = box.absmin + move, maxs = box.absmax + move;
    for (int i = 0; i < 3; ++i) (move[i] > 0 ? swept_maxs : swept_mins)[i] += move[i];
  }

  int32_t near[G::kMaxEntities];
  space_unlink(push.space, pusher);
  const int found =
      space_entities_in_box(push.space, push.ents, swept_mins, swept_maxs, near, G::kMaxEntities);
  pusher.r.angles = pusher.r.angles + amove;
  pusher.r.origin = pusher.r.origin + move;
  space_link(push.space, pusher);

  const auto clear_of_end = [&](const typename G::Ent& e) {
    for (int i = 0; i < 3; ++i)
      if (e.r.absmin[i] >= maxs[i] || e.r.absmax[i] <= mins[i]) return true;
    return !push_detail::stuck(push, e);
  };
  const bool crushes = game.crushes(pusher);
  for (int k = 0; k < found; ++k) {
    const int32_t n = near[k];
    typename G::Ent& check = push.ents[n];
    const sh::Vec3f arm = game.body_at(check) - pusher.r.origin;
    if (!game.pushable(check, pusher, move + push_detail::swing(arm, amove))) continue;
    if (game.ground_of(check) != pusher.s.number && clear_of_end(check)) continue;
    if (push_carry(push, check, pusher, move, amove)) continue;
    if (!crushes) {
      push.obstacle = n;
      push_put_back(push);
      return false;
    }
    game.crush(check, pusher);
  }
  return true;
}

// A team's move for the frame from `lead` (above). True when every part moved.
template <class G, class Game>
bool push_team(Push<G, Game>& push, typename G::Ent& lead) {
  Game& game = push.game;
  const auto first = static_cast<int32_t>(&lead - push.ents);
  for (int32_t n = first; n >= 0; n = game.next_part(push.ents[n])) {
    typename G::Ent& part = push.ents[n];
    sh::Vec3f move, amove;
    game.part_move(part, move, amove);
    if (push_part(push, part, move, amove)) continue;
    for (int32_t m = first; m >= 0; m = game.next_part(push.ents[m])) game.lose_frame(push.ents[m]);
    game.blocked(lead, push.ents[push.obstacle]);
    return false;
  }
  return true;
}

}  // namespace ge::gen3
