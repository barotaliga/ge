// Where the fuse of one of our own bombs burns: the lit end stands out of the bomb behind its
// middle, and turns with it as it tumbles. No GPU: the window's trails and a game's own drawer both
// ask.
//
// ge:summary Where one of our own bombs' fuses burns behind its middle as it tumbles
// ge:keywords fuse fuse_end bomb grenade strand.fuse trail own-things
// ge:skill shooter
// ge:test tests/shooters_edge_trails_test.cpp
#pragma once

#include "shooter/pmove.hpp"

namespace shooters_edge::client {

inline constexpr float kFuseBackU = 7;  // map units from the bomb's middle back to the burning end

// The burning end (map units) of a bomb whose middle is `at`, turned by `angles` (degrees;
// `pitch_up`: a pitch above 0 lifts its nose, as Quake's models tip).
inline ge::shooter::Vec3f fuse_end(const ge::shooter::Vec3f& at, const ge::shooter::Vec3f& angles,
                                   bool pitch_up) {
  const ge::shooter::Vec3f ahead =
      ge::shooter::angle_vectors({pitch_up ? -angles.x : angles.x, angles.y, angles.z}).forward;
  return ge::shooter::mad(at, -kFuseBackU, ahead);
}

}  // namespace shooters_edge::client
