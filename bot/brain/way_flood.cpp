// Out of a pit a mover has flooded (way_flood.hpp).
//
// ge:summary Out of a flooded pit: whose water it is, the shore he can reach, the keys to it
// ge:keywords way_flood_out way_flooded way_flood_shore world-contents trace swim
// ge:skill shooterbots bots
// ge:test tests/bot_way_flood_test.cpp
#include "bot/brain/way_flood.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>

#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "shooter/trace.hpp"
#include "shooter/usercmd.hpp"

namespace ge::shooterbots {

bool way_flooded(const BotView& s, int me) {
  const sh::WorldEntity& self = s.world.entities[static_cast<size_t>(me)];
  if (self.waterlevel < 2) return false;
  // A little under his middle: Quake II reads its waist a unit below it, so a swimmer bobbing at a
  // still pool's top was waist deep with his middle in the air (cool1: turned back to the bank he
  // came from on every bob, two minutes in one pool).
  constexpr float kUnderWaist = 4;
  const sh::Vec3f waist = self.origin - sh::Vec3f{0, 0, kUnderWaist};
  return sh::world_contents(s.sv, waist) == sh::kContentsEmpty;
}

int32_t way_flood_shore(const NavGraph& g, const BotView& s, int me, sh::Vec3f self) {
  int32_t best = -1;
  float best_d2 = kFloodReach * kFloodReach;
  for (size_t i = 0; i < g.nodes.size(); i++) {
    const sh::Vec3f at = g.nodes[i].origin;
    if (at.z > self.z + kFloodUp || at.z < self.z - kFloodDown) continue;
    const float dx = at.x - self.x, dy = at.y - self.y;
    const float d2 = dx * dx + dy * dy;
    if (d2 >= best_d2 || sh::world_contents(s.sv, at) != sh::kContentsEmpty) continue;
    const float z = std::fmax(self.z, at.z);
    if (sh::trace_move(s.sv, self, sh::kPlayerMins, sh::kPlayerMaxs, {self.x, self.y, z},
                       sh::kTraceNoMonsters, me)
            .fraction < 1)
      continue;
    if (sh::trace_move(s.sv, {self.x, self.y, z}, sh::kPlayerMins, sh::kPlayerMaxs, {at.x, at.y, z},
                       sh::kTraceNoMonsters, me)
            .fraction < 1)
      continue;
    best = static_cast<int32_t>(i);
    best_d2 = d2;
  }
  return best;
}

bool way_flood_out(const WayThrough& w, const MapNav& nav, const BotView& s, int me,
                   sh::MoveCmd& cmd) {
  if (w.kind != WayKind::explore || !way_flooded(s, me)) return false;
  const sh::Vec3f self = s.world.entities[static_cast<size_t>(me)].origin;
  cmd.buttons |= sh::kButtonJump;
  cmd.up = 0;
  cmd.forward = 0;
  cmd.side = 0;
  const int32_t shore = way_flood_shore(nav.graph, s, me, self);
  if (shore < 0) return true;  // up first
  const sh::Vec3f to = nav.graph.nodes[static_cast<size_t>(shore)].origin;
  cmd.angles.y =
      static_cast<float>(core::libm::atan2(to.y - self.y, to.x - self.x) * (180.0 / core::kPi));
  cmd.angles.x = 0;
  cmd.forward = sh::quantize_axis(320);
  return true;
}

}  // namespace ge::shooterbots
