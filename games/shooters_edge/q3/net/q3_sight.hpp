// WHAT AN EYE ON A QUAKE III ARENA MAP MAY BE SENT: the shared server sight (kits/gen3/sight.hpp)
// under the names the game's serving code uses.
//
// ge:summary Quake III Arena's visibility for a server: the shared sight under the game's names
// ge:keywords q3 sight visibility pvs cluster area area-portal door group area-bits areamask
// ge:keywords q3_sight_start q3_sight_join q3_sight_reach q3_sight_eye q3_sight_sees q3_sight_show
// ge:skill net shooter gen3
// ge:test tests/shooters_edge_q3_serve_test.cpp
#pragma once

#include <cstdint>
#include <span>

#include "gen3/sight.hpp"

namespace shooters_edge::net {

inline constexpr int kQ3ReachClusters = ge::gen3::kSightClusters;
using Q3Sight = ge::gen3::Sight;
using Q3Reach = ge::gen3::SightReach;
using Q3Eye = ge::gen3::SightEye;

inline void q3_sight_start(Q3Sight& sight, const ge::brush::Map* map) {
  ge::gen3::sight_start(sight, map);
}
inline void q3_sight_join(Q3Sight& sight, int32_t a, int32_t b, bool open) {
  ge::gen3::sight_join(sight, a, b, open);
}
inline bool q3_sight_joined(const Q3Sight& sight, int32_t a, int32_t b) {
  return ge::gen3::sight_joined(sight, a, b);
}
inline Q3Reach q3_sight_reach(const Q3Sight& sight, ge::shooter::Vec3f lo, ge::shooter::Vec3f hi) {
  return ge::gen3::sight_reach(sight, lo, hi);
}
inline Q3Eye q3_sight_eye(const Q3Sight& sight, ge::shooter::Vec3f at) {
  return ge::gen3::sight_eye(sight, at);
}
inline bool q3_sight_sees(const Q3Sight& sight, const Q3Eye& eye, const Q3Reach& reach) {
  return ge::gen3::sight_sees(sight, eye, reach);
}
inline int q3_sight_show(const Q3Sight& sight, const Q3Eye& eye, std::span<uint8_t> mask) {
  return ge::gen3::sight_show(sight, eye, mask);
}

}  // namespace shooters_edge::net
