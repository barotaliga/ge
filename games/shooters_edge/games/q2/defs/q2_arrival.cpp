// Quake II's arrival on its packed move state (q2_arrival.hpp).
//
// ge:summary Quake II's teleport and push arrival written into the packed move state
// ge:keywords q2_teleport_state q2_push_state teleport-arrival
// ge:skill classic shooter
// ge:test tests/classic_teleporters_test.cpp
#include "shooters_edge/games/q2/defs/q2_arrival.hpp"

#include "core/num.hpp"

namespace ge::classic {

namespace sh = ge::shooter;
namespace num = ge::core::num;

void q2_teleport_state(Q2State& s, const sh::Teleporter& t, const int16_t cmd_angles[3]) {
  const float at[3] = {t.dest.x, t.dest.y, t.dest.z};
  const float v[3] = {t.velocity.x, t.velocity.y, t.velocity.z};
  for (int i = 0; i < 3; i++) {
    s.origin[i] = static_cast<int16_t>(num::to_int32(static_cast<double>(at[i]) * 8));
    s.velocity[i] = num::to_int32(static_cast<double>(v[i]) * 8);
  }
  if (t.hold_ms > 0) {
    s.flags = static_cast<uint16_t>(s.flags | kSqTimeTeleport);
    s.time = static_cast<uint16_t>(t.hold_ms / 8);
  } else {  // Quake's, on one of its maps: no hold
    s.flags = static_cast<uint16_t>(s.flags & ~kSqTimeTeleport);
    s.time = 0;
  }
  const float ang[3] = {t.angles.x, t.angles.y, 0};
  for (int i = 0; i < 3; i++) {
    const auto want =
        static_cast<int16_t>(num::to_int32(static_cast<double>(ang[i]) * (65536.0 / 360.0)));
    s.delta_angles[i] = static_cast<int16_t>(want - cmd_angles[i]);
  }
}

void q2_push_state(Q2State& s, const sh::Teleporter& t) {
  const float v[3] = {t.velocity.x, t.velocity.y, t.velocity.z};
  for (int i = 0; i < 3; i++) s.velocity[i] = num::to_int32(static_cast<double>(v[i]) * 8);
  s.flags = static_cast<uint16_t>(s.flags & ~kSqOnGround);
}

}  // namespace ge::classic
