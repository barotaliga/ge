// THE DEAD PITS (bot/brain/map_nav_parts.hpp `mark_dead_pits`): a pit a fall leads into and nothing
// leads out of, with nothing in it to use (mine4's under its first ramp, 270 deep). To a player who
// must get to the end of the map it is as final as lava, so its floor is marked as harm, and every
// guard against lava (the brink, the risky jumps, the falls) keeps him off its edge as well.
//
// ge:summary The dead pits: floors only falls lead to, with no way out, marked as harm
// ge:keywords mark_dead_pits dead-pit no-way-out pit fall trap harm brink campaign
// ge:skill shooterbots bots
// ge:test tests/shooterbots_dead_pits_test.cpp
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "bot/brain/map_nav_parts.hpp"

namespace ge::shooterbots::map_nav_parts {
namespace {

constexpr float kDeepFall = 48;   // a floor less far down is a step he may be put back up by a jump
constexpr float kUsable = 48;     // a thing this near a pit's floor may be the way out of it
constexpr float kBeside = 96;     // a floor this near across is over the pit's edge
constexpr float kFar = 512;       // and no further over it
constexpr size_t kPitNodes = 40;  // more floor than this is a part of the map, not a pit

// Whether entity `b` is something a player in a pit could use to get out.
bool usable(const EntityBlock& b) {
  const char* cn = block_value(b, "classname");
  if (cn == nullptr || std::strcmp(cn, "trigger_hurt") == 0) return false;
  for (const char* k : {"trigger_", "func_button", "func_door", "func_plat", "func_explosive"})
    if (std::strncmp(cn, k, std::strlen(k)) == 0) return true;
  return false;
}

}  // namespace

std::vector<NavBox> usable_boxes(const ge::shooter::MapSpec& spec,
                                 const std::vector<EntityBlock>& blocks) {
  std::vector<NavBox> out;
  for (const EntityBlock& b : blocks) {
    const char* model = block_value(b, "model");
    if (!usable(b) || model == nullptr || model[0] != '*' || std::atoi(model + 1) <= 0) continue;
    const ModelBox box = model_box(spec, std::atoi(model + 1));
    if (box.ok) out.push_back({box.mins, box.maxs});
  }
  return out;
}

int64_t mark_dead_pits(const NavGraph& g, const std::vector<uint8_t>& trap,
                       const std::vector<NavBox>& use, std::vector<uint8_t>& harm) {
  const size_t count = g.nodes.size();
  if (trap.size() != count || harm.size() != count) return 0;
  // A floor he only walks on: no water, no mover, nothing to use beside it.
  const auto plain = [&](size_t n) {
    const NavNode& a = g.nodes[n];
    if (trap[n] == 0 || a.swim || a.wet || a.mover >= 0 || a.ride >= 0 || a.stop >= 0) return false;
    const Vec3f lo = a.origin + kPlayerMins, hi = a.origin + kPlayerMaxs;
    for (const NavBox& b : use)
      if (hi.x + kUsable > b.mins.x && lo.x - kUsable < b.maxs.x && hi.y + kUsable > b.mins.y &&
          lo.y - kUsable < b.maxs.y && hi.z + kUsable > b.mins.z && lo.z - kUsable < b.maxs.z)
        return false;
    return true;
  };
  // Each floor's pit: all it leads to, while that is small and plain.
  std::vector<uint8_t> pit(count, 0);
  std::vector<int32_t> all;
  std::vector<uint32_t> seen(count, 0);
  for (size_t n = 0; n < count; n++) {
    if (pit[n] != 0 || harm[n] != 0 || !plain(n)) continue;
    const uint32_t mark = static_cast<uint32_t>(n) + 1;
    all.assign(1, static_cast<int32_t>(n));
    seen[n] = mark;
    bool dead = true;
    for (size_t at = 0; at < all.size() && dead; at++) {
      const NavNode& a = g.nodes[static_cast<size_t>(all[at])];
      for (int32_t k = 0; k < a.links && dead; k++) {
        const NavLink& l = g.links[static_cast<size_t>(a.first_link) + static_cast<size_t>(k)];
        const size_t to = static_cast<size_t>(l.to);
        if (harm[to] != 0 || pit[to] != 0 || seen[to] == mark) continue;  // no way out there either
        seen[to] = mark;
        dead = !l.teleport && !l.ladder && l.mover < 0 && plain(to) && all.size() < kPitNodes;
        all.push_back(l.to);
      }
    }
    if (!dead) continue;
    for (const int32_t p : all) pit[static_cast<size_t>(p)] = 1;
  }
  // Whether a fall from `from` down to `to` passes a thing to touch, all of it well under his feet
  // (a lid over the hole is not).
  const auto passes = [&](const Vec3f& from, const Vec3f& to) {
    return std::any_of(use.begin(), use.end(), [&](const NavBox& b) {
      return b.maxs.z <= from.z + kPlayerMins.z - kUsable && b.maxs.z > to.z &&
             to.x + kPlayerMaxs.x > b.mins.x && to.x + kPlayerMins.x < b.maxs.x &&
             to.y + kPlayerMaxs.y > b.mins.y && to.y + kPlayerMins.y < b.maxs.y;
    });
  };
  // Only what falls alone lead to: a floor walked or climbed onto is an end of the map's own, and
  // so is all that floor leads on to.
  all.clear();
  std::vector<uint8_t> fallen(count, 0);
  for (size_t n = 0; n < count; n++) {
    const NavNode& a = g.nodes[n];
    if (pit[n] != 0) continue;
    for (int32_t k = 0; k < a.links; k++) {
      const size_t to = static_cast<size_t>(
          g.links[static_cast<size_t>(a.first_link) + static_cast<size_t>(k)].to);
      if (pit[to] == 0) continue;
      if (a.origin.z - g.nodes[to].origin.z >= kDeepFall) {
        // One whose fall passes something that touches him is no pit but the way there (base2's
        // exit, hung half way down the shaft under its two hatches).
        if (passes(a.origin, g.nodes[to].origin)) {
          pit[to] = 2;
          all.push_back(static_cast<int32_t>(to));
        } else {
          fallen[to] = 1;
        }
      } else if (harm[n] == 0) {
        pit[to] = 2;
        all.push_back(static_cast<int32_t>(to));
      }
    }
  }
  // The pit's floors hang together by their links either way; one entered on foot opens them all.
  const auto spread = [&](std::vector<uint8_t>& of, uint8_t from, uint8_t value) {
    for (bool more = true; more;) {
      more = false;
      for (size_t n = 0; n < count; n++) {
        if (pit[n] == 0) continue;
        const NavNode& a = g.nodes[n];
        for (int32_t k = 0; k < a.links; k++) {
          const size_t to = static_cast<size_t>(
              g.links[static_cast<size_t>(a.first_link) + static_cast<size_t>(k)].to);
          if (pit[to] == 0 || (of[n] == from) == (of[to] == from)) continue;
          of[n] = of[to] = value;
          more = true;
        }
      }
    }
  };
  spread(pit, 2, 2);
  // One the proofs lead no fall into, beside a floor of the map's he may yet go over the edge of.
  for (size_t n = 0; n < count; n++) {
    if (pit[n] != 1 || fallen[n] != 0) continue;
    const Vec3f p = g.nodes[n].origin;
    for (size_t m = 0; m < count && fallen[n] == 0; m++) {
      const Vec3f o = g.nodes[m].origin;
      if (trap[m] == 0 && harm[m] == 0 && o.z - p.z >= kDeepFall && o.z - p.z <= kFar &&
          std::fabs(o.x - p.x) <= kBeside && std::fabs(o.y - p.y) <= kBeside)
        fallen[n] = 1;
    }
  }
  spread(fallen, 1, 1);
  int64_t marked = 0;
  for (size_t n = 0; n < count; n++) {
    if (pit[n] != 1 || fallen[n] == 0) continue;
    harm[n] = 1;
    marked++;
  }
  return marked;
}

}  // namespace ge::shooterbots::map_nav_parts
