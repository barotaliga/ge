// Points held by pressing (held_points.hpp).
//
// ge:summary Presses counted toward a flag, undone by the other side, and slipping back
// ge:keywords held-point capture-point flag press slip held_press held_frame
// ge:skill shooter
// ge:test tests/shooter_held_points_test.cpp
#include "shooter/held_points.hpp"

#include <algorithm>

namespace ge::shooter {

HeldChange held_press(HeldPoint& p, const HeldPointRule& rule, int32_t side, int64_t now_ms) {
  const bool soon = p.last_ms >= 0 && now_ms - p.last_ms < rule.gap_ms;
  if (side <= 0 || soon || (side == p.side && p.presses == 0)) return HeldChange::none;
  p.last_ms = now_ms;
  if (p.presses > 0 && p.by != side) {  // another side's work first, the holder's own way back
    if (--p.presses == 0) p.by = 0;
    return HeldChange::undone;
  }
  p.by = side;
  if (++p.presses < rule.presses) return HeldChange::pressed;
  p.presses = 0;
  p.by = 0;
  const bool freed = rule.freed_first && p.side != 0;
  p.side = freed ? 0 : side;
  return freed ? HeldChange::freed : HeldChange::taken;
}

HeldChange held_frame(HeldPoint& p, const HeldPointRule& rule, int64_t now_ms) {
  if (p.presses == 0 || rule.slip_ms <= 0 || now_ms - p.last_ms < rule.slip_ms)
    return HeldChange::none;
  p.presses = 0;
  p.by = 0;
  return HeldChange::slipped;
}

float held_share(const HeldPoint& p, const HeldPointRule& rule) {
  return rule.presses > 0
             ? static_cast<float>(p.presses) / static_cast<float>(std::max(rule.presses, p.presses))
             : 0.0f;
}

}  // namespace ge::shooter
