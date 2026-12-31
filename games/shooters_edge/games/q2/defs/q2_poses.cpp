// Quake II's pose tables (q2_poses.hpp): whether a gesture may start, a kind's runs by name.
//
// ge:summary Quake II's pose tables: a gesture's start and a monster kind's runs by class name
// ge:keywords q2 poses sq_can_gesture sq_monster_poses frame-table
// ge:skill classic shooter
// ge:test tests/shooters_edge_q2_poses_test.cpp
#include "shooters_edge/games/q2/defs/q2_poses.hpp"

#include <string_view>

#include "shooters_edge/games/q2/defs/q2_monster_poses.hpp"

namespace ge::classic {

using P = SqPriority;

bool sq_can_gesture(const SqPose& p, bool on_ground) {
  return on_ground && !p.ducked && p.priority <= P::gesture;
}

const SqMonsterPoses* sq_monster_poses(std::string_view classname) {
  for (const SqMonsterPoses& p : kSqMonsterPoses)
    if (classname == p.classname) return &p;
  return nullptr;
}

}  // namespace ge::classic
