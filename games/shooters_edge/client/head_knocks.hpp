// WHAT STRUCK THE PLAYER, told to his view (view_jolt.hpp, v_jolt): a game's code that knows of a
// blow or a hard landing tells it here, in map units; the view reads what it has not seen by the
// count and nobody clears the list. Tell a blow only when it came from somewhere (a fall, slime
// and drowning have no side), a landing at the speed the feet met the floor with.
//
// ge:summary The blows and landings a game tells its player's view, for v_jolt to move the head by
// ge:keywords HeadKnocks HeadKnock knock_blow knock_landing head-knock view-jolt v_jolt blow landing
// ge:skill camera shooter
// ge:test tests/shooters_edge_view_jolt_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "shooter/vec.hpp"

namespace shooters_edge::client {

// One thing that struck him: a blow along `way` (map axes, the way it travelled, any length) of
// `amount` points, or a landing at `amount` map units a second.
struct HeadKnock {
  enum class Kind : uint8_t { blow, landing };
  Kind kind = Kind::blow;
  ge::shooter::Vec3f way{};
  float amount = 0;
};

// How a blast is felt: not at all, as a rocket's, or as a great one's.
enum class BlastFeel : uint8_t { none, common, great };

inline constexpr size_t kKeptKnocks = 16;

// The last `kKeptKnocks`, and how many were ever told.
struct HeadKnocks {
  std::vector<HeadKnock> last;
  int64_t taken = 0;
};

inline void knock(HeadKnocks& k, const HeadKnock& one) {
  if (!(one.amount > 0)) return;
  if (k.last.size() >= kKeptKnocks) k.last.erase(k.last.begin());
  k.last.push_back(one);
  k.taken++;
}
inline void knock_blow(HeadKnocks& k, ge::shooter::Vec3f way, float points) {
  knock(k, {HeadKnock::Kind::blow, way, points});
}
inline void knock_landing(HeadKnocks& k, float fall_ups) {
  knock(k, {HeadKnock::Kind::landing, {}, fall_ups});
}

}  // namespace shooters_edge::client
