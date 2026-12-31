// Quake II's effect bits as the shared effects' missile (q2_missile.hpp).
//
// ge:summary Quake II's effect bits read into the shared effects' missile
// ge:keywords q2 missile trail q2_missile
// ge:skill render shooter
// ge:test tests/shooters_edge_q2_world_fx_test.cpp
#include "shooters_edge/games/q2/client/q2_missile.hpp"

#include <cstdint>

#include "shooters_edge/games/q2/defs/q2_look.hpp"
#include "shooters_edge/games/q2/server/q2_own_arms.hpp"

namespace shooters_edge::client {

bool q2_missile(int effects, Missile& m) {
  using Kind = ge::classic::Q2Look::Missile;
  const ge::classic::Q2Look look = ge::classic::q2_look(static_cast<uint32_t>(effects), 0);
  const Kind kind = look.missile;
  m.q2_spin = look.spinning;
  if (kind == Kind::none) return m.q2_spin;
  m.rocket = kind == Kind::rocket || kind == Kind::grenade;
  m.grenade = kind == Kind::grenade;
  m.bolt = kind == Kind::bolt;
  m.bfg = kind == Kind::bfg;
  // Our plasma rifle's ball (server/q2_own_arms.hpp): a glowing ball of its own.
  if ((effects & server::kSqOwnPlasmaEffects) == server::kSqOwnPlasmaEffects) {
    m.bolt = m.plasma = true;
    return true;
  }
  m.tint = ge::classic::q2_bolt_tint(static_cast<uint32_t>(effects));
  if (kind >= Kind::flag1) m.q2_mark = static_cast<uint8_t>(kind);
  return true;
}

}  // namespace shooters_edge::client
