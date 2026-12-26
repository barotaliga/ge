// Off a still fan or a box: rules and declarations in perch.hpp.
//
// ge:summary The nearest edge of the still thing a bot stands on, by traces round him
// ge:keywords perch_edge perch_keys fan func_rotating blade edge step-off shaft
// ge:skill shooterbots bots
// ge:test tests/bot_perch_test.cpp
#include "bot/brain/perch.hpp"

#include <cmath>

#include "bot/brain/way_through.hpp"
#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "shooter/trace.hpp"

namespace ge::shooterbots {

namespace {

namespace sh = ge::shooter;

constexpr int kWays = 16;      // looked at all round him
constexpr float kStride = 8;   // each this far at a time,
constexpr float kReach = 256;  // and as far as this
constexpr float kFall = 4096;  // the longest fall looked down
constexpr float kPace = 200;   // the walk off it
constexpr float kNearby = 48;  // he comes down by a node: within this across
constexpr float kStepUp = 18;  // no floor of the graph's: its node further than this up or down

// A floor to come down to at `at`: by a node, and one he may stand on.
bool lands(const NavGraph& g, sh::Vec3f at) {
  const int32_t n = nav_nearest(g, at);
  if (n < 0) return false;
  const auto i = static_cast<size_t>(n);
  if (i < g.harm.size() && g.harm[i] != 0) return false;
  const sh::Vec3f d = g.nodes[i].origin - at;
  return d.x * d.x + d.y * d.y < kNearby * kNearby && std::fabs(d.z) <= kStepUp;
}

}  // namespace

bool perch_edge(const BotView& s, const NavGraph& g, int me, sh::Vec3f& edge) {
  const sh::Edict& e = s.sv.edicts[static_cast<size_t>(me)];
  if ((e.flags & sh::kFlagOnGround) == 0) return false;
  const int on = e.groundentity > 0 ? e.groundentity : way_ground_mover(s, me);
  if (on > 0) {
    const sh::Edict& top = s.sv.edicts[static_cast<size_t>(on)];
    if (dot(top.avelocity, top.avelocity) > 0 || dot(top.velocity, top.velocity) > 0) return false;
    for (const NavMover& m : g.movers)
      if (m.ent == on && (m.model != nullptr || m.tracer != nullptr)) return false;  // his way
  }
  // (On the world itself with no node near at all, he is lost, not perched: fighter.cpp.)
  const int32_t at = nav_nearest(g, e.origin);
  if (at < 0 ? on <= 0
             : std::fabs(g.nodes[static_cast<size_t>(at)].origin.z - e.origin.z) <= kStepUp)
    return false;
  const auto trace = [&](sh::Vec3f from, sh::Vec3f to) {
    return sh::trace_move(s.sv, from, sh::kPlayerMins, sh::kPlayerMaxs, to, sh::kTraceNoMonsters,
                          me);
  };
  float best = kReach + kStride;
  for (int w = 0; w < kWays; w++) {
    const double a = 2 * ge::core::kPi * w / kWays;
    const sh::Vec3f way{static_cast<float>(ge::core::libm::cos(a)),
                        static_cast<float>(ge::core::libm::sin(a)), 0};
    for (int i = 1; kStride * static_cast<float>(i) < best; i++) {
      const float d = kStride * static_cast<float>(i);
      const sh::Vec3f to = e.origin + way * d;
      const sh::HullTrace over = trace(e.origin, to);
      if (over.startsolid || over.fraction < 1) break;
      const sh::HullTrace down = trace(to, {to.x, to.y, to.z - kFall});
      if (down.startsolid || down.fraction >= 1 || down.endpos.z > to.z - kStepUp ||
          !lands(g, down.endpos))
        continue;
      best = d;
      edge = to;
      break;
    }
  }
  return best <= kReach;
}

bool perch_keys(const BotView& s, const NavGraph& g, int me, sh::MoveCmd& cmd) {
  sh::Vec3f edge;
  if (!perch_edge(s, g, me, edge)) return false;
  const sh::Vec3f at = s.sv.edicts[static_cast<size_t>(me)].origin;
  const double rel =
      ge::core::libm::atan2(edge.y - at.y, edge.x - at.x) - cmd.angles.y * (ge::core::kPi / 180.0);
  cmd.forward = sh::quantize_axis(static_cast<float>(ge::core::libm::cos(rel) * kPace));
  cmd.side = sh::quantize_axis(static_cast<float>(-ge::core::libm::sin(rel) * kPace));
  cmd.buttons = static_cast<uint8_t>(cmd.buttons & ~sh::kButtonJump);
  return true;
}

}  // namespace ge::shooterbots
