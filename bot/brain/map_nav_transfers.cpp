// FROM ONE MOVING PLATFORM TO ANOTHER (`platform_transfers`): two platforms that run for ever, each
// on its own round, pass within a jump of one another at a stop of each (hangar2's blocks in the
// water: one across the hall, one down the channel beyond it, and no other way to the button at the
// channel's end). Each pair of stops is stood up in the world, and the jumps from the one top to
// the other proven there. The pilot rides the one till both are in step (pilot_transfer.cpp).
//
// ge:summary The nav's jumps from one moving platform to another where their stops come close
// ge:keywords nav platform_transfers moving-platform train transfer jump two-platforms hangar2
// ge:skill shooterbots bots
// ge:test tests/shooterbots_map_nav_test.cpp
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "bot/brain/map_nav_parts.hpp"

namespace ge::shooterbots::map_nav_parts {

namespace {

using ge::shooter::Vec3f;

// How far apart two spans of a line stand, 0 when they meet.
float apart(float alo, float ahi, float blo, float bhi) {
  return std::fmax(0.f, std::fmax(blo - ahi, alo - bhi));
}

// Whether `m` runs round on its own: nothing of the bot's need start it.
bool runs_free(const NavMover& m) { return moving_platform(m) && !elevator(m) && m.calls.empty(); }

}  // namespace

std::vector<NavExtraLink> platform_transfers(const NavGraph& g, const ge::shooter::MoveWorld& world,
                                             const ge::shooter::MoveSettings& move) {
  constexpr float kGap = 96;      // the water between two platforms at most this wide, units
  constexpr float kUp = 40;       // the other's floor this much higher, a jump, units
  constexpr float kDown = 64;     // or lower
  constexpr float kWait_s = 15;   // his ride till the two are in step, and the risk of a miss
  constexpr float kAcross = 160;  // from node to node at most this far
  constexpr float kShares[] = {0.5f, 0.75f, 1};  // the leap's speeds, of the running speed
  std::vector<NavExtraLink> out;
  // The nodes on each platform's top.
  std::vector<std::vector<int32_t>> tops(g.movers.size());
  for (size_t m = 0; m < g.movers.size(); m++) {
    if (!runs_free(g.movers[m])) continue;
    for (size_t n = 0; n < g.nodes.size(); n++)
      if (g.nodes[n].mover == g.movers[m].ent && g.nodes[n].stop >= 0)
        tops[m].push_back(static_cast<int32_t>(n));
  }
  const auto near = [&](const NavMover& a, size_t i, const NavMover& b, size_t j) {
    const Vec3f da = a.stops[i] - a.rest, db = b.stops[j] - b.rest;
    const float gx =
        apart(a.absmin.x + da.x, a.absmax.x + da.x, b.absmin.x + db.x, b.absmax.x + db.x);
    const float gy =
        apart(a.absmin.y + da.y, a.absmax.y + da.y, b.absmin.y + db.y, b.absmax.y + db.y);
    return gx <= kGap && gy <= kGap;
  };
  for (size_t ma = 0; ma < g.movers.size(); ma++)
    for (size_t mb = 0; mb < g.movers.size(); mb++) {
      if (ma == mb || tops[ma].empty() || tops[mb].empty()) continue;
      const NavMover &a = g.movers[ma], &b = g.movers[mb];
      for (size_t i = 0; i < a.stops.size(); i++)
        for (size_t j = 0; j < b.stops.size(); j++) {
          if (!near(a, i, b, j) || world.count + 2 > ge::shooter::kMaxSolids) continue;
          ge::shooter::MoveWorld there = world;
          there.solids[there.count++] = mover_solid(a, a.stops[i]);
          there.solids[there.count++] = mover_solid(b, b.stops[j]);
          for (const int32_t na : tops[ma]) {
            if (g.nodes[static_cast<size_t>(na)].stop != static_cast<int32_t>(i)) continue;
            // The quickest one off each node is enough: the rest of the top is walked.
            const Vec3f from = g.nodes[static_cast<size_t>(na)].origin;
            NavExtraLink best;
            best.time_s = 0;
            for (const int32_t nb : tops[mb]) {
              if (g.nodes[static_cast<size_t>(nb)].stop != static_cast<int32_t>(j)) continue;
              const Vec3f to = g.nodes[static_cast<size_t>(nb)].origin, d = to - from;
              if (d.x * d.x + d.y * d.y > kAcross * kAcross || d.z > kUp || d.z < -kDown) continue;
              for (const float share : kShares) {
                const float speed = move.maxspeed * share;
                const NavProof pr = prove_link(there, move, from, to, NavKind::jump, speed, g.set);
                if (!pr.reached) continue;
                if (best.time_s <= 0 || pr.time_s + kWait_s < best.time_s) {
                  best.from = na;
                  best.to = nb;
                  best.kind = NavKind::jump;
                  best.speed = speed;
                  best.time_s = pr.time_s + kWait_s;
                  best.mover = b.ent;
                  best.stop = static_cast<int32_t>(j);
                }
                break;
              }
            }
            if (best.time_s > 0) out.push_back(best);
          }
        }
    }
  return out;
}

}  // namespace ge::shooterbots::map_nav_parts
