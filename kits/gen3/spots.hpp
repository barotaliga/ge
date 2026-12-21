// A LEVEL'S START SPOTS: the pieces every game on the technology picks a player's start with. The
// game keeps its own pick (which class, nearest or farthest, a draw among them); the kit gives
// the walk over a class and the test that a spot is free.
//
// - **The spots of a class** (`each_of_class`): every entity of one class in the level's order,
//   through the game's own find (`find(after, class_name)`: the next after `after`, -1 for the
//   first; -1 when none is left), until the visit says stop.
// - **A spot free** (`space_spot_free`): no entity the game calls a player has a box that meets
//   the body's box stood on the spot. Starting on a taken spot would kill whoever stands there.
//
// ge:summary A level's start spots: the walk over a class and whether a spot is free for a body
// ge:keywords spawn-spot spawn-point start-spot telefrag each_of_class space_spot_free spot-free
// ge:keywords player-start body-box
// ge:skill gen3
// ge:test tests/shooters_edge_q3_game_test.cpp
#pragma once

#include <cstdint>
#include <string_view>

#include "gen3/space.hpp"

namespace ge::gen3 {

// Every entity of `class_name`, in the level's order, handed to `visit(n)`; a visit that returns
// false stops the walk.
template <class Find, class Visit>
void each_of_class(Find&& find, std::string_view class_name, Visit&& visit) {
  for (int32_t at = find(-1, class_name); at >= 0; at = find(at, class_name))
    if (!visit(at)) return;
}

// Whether a body of box (`mins`, `maxs`) stood at `at` meets no entity `is_player(ent)` names.
template <class G, class IsPlayer>
bool space_spot_free(const Space<G>& space, const typename G::Ent* ents, ge::shooter::Vec3f at,
                     ge::shooter::Vec3f mins, ge::shooter::Vec3f maxs, IsPlayer&& is_player) {
  int32_t touch[G::kMaxEntities];
  const int count =
      space_entities_in_box(space, ents, at + mins, at + maxs, touch, G::kMaxEntities);
  for (int i = 0; i < count; ++i)
    if (is_player(ents[touch[i]])) return false;
  return true;
}

}  // namespace ge::gen3
