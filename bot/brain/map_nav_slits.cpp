// THE DROP THROUGH A NARROW FLOOR DOOR (`slit_drops`): a hole hardly wider than the player lies
// between two of the grid's columns, so no node stands on the door over it and nothing leads down
// (hangar2's two hatches in the floor of its fan room, 40 units wide, the only way on). The hole is
// found by letting the player's box fall through it with the door gone; whoever stands at its rim
// drops from the line down its middle (`NavGraph::slits`, taken by `slit_middle` in the pilot).
//
// ge:summary The nav's drops through floor doors too narrow for a node, and the holes' middles
// ge:keywords nav hatch slit narrow-hole floor-door slit_drops nav_slit drop trapdoor
// ge:skill shooterbots bots
// ge:test tests/shooterbots_map_nav_test.cpp
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <vector>

#include "bot/brain/map_nav_parts.hpp"
#include "bot/brain/way_parts.hpp"
#include "shooter/trace.hpp"
#include "shooter/world.hpp"

namespace ge::shooterbots::map_nav_parts {

std::vector<NavExtraLink> slit_drops(NavGraph& g, const ge::shooter::MoveWorld& w,
                                     ge::shooter::Vec3f lo, ge::shooter::Vec3f hi,
                                     const std::vector<uint8_t>& harm) {
  using ge::shooter::Vec3f;
  constexpr int kStep = 4;         // the hole is felt for this finely, units
  constexpr float kOver = 30;      // a player's middle over a floor at the door's top, and a little
  constexpr float kFallMin = 64;   // the floor under it this far down or more
  constexpr float kFallMax = 512;  // and at most this
  constexpr float kRim = 40;       // whoever stands within this of the hole drops into it
  constexpr float kUnderBy = 32;   // the node under it at most this far from where he lands
  constexpr float kLevel = 18;     // a step: floors no further apart are the same one
  constexpr float kWalk_ups = 200;  // into it no faster than this
  std::vector<NavExtraLink> out;
  Vec3f from{0, 0, hi.z + kOver}, to = from;
  float bottom = 0;
  bool open = false;
  const int nx = static_cast<int>(hi.x - lo.x) / kStep, ny = static_cast<int>(hi.y - lo.y) / kStep;
  for (int i = 0; i <= nx; i++)
    for (int j = 0; j <= ny; j++) {
      const Vec3f at{lo.x + static_cast<float>(i * kStep), lo.y + static_cast<float>(j * kStep),
                     hi.z + kOver};
      const ge::shooter::HullTrace d =
          ge::shooter::player_trace(w, at, {at.x, at.y, at.z - kFallMax});
      if (d.startsolid || d.fraction >= 1 || at.z - d.endpos.z < kFallMin) continue;
      from = open ? Vec3f{std::min(from.x, at.x), std::min(from.y, at.y), at.z} : at;
      to = open ? Vec3f{std::max(to.x, at.x), std::max(to.y, at.y), at.z} : at;
      bottom = open ? std::max(bottom, d.endpos.z) : d.endpos.z;
      open = true;
    }
  if (!open) return out;
  // The line down its middle, clear of its ends by as much as of its sides.
  const float half = std::min(to.x - from.x, to.y - from.y) * 0.5f;
  const Vec3f a{from.x + half, from.y + half, from.z}, b{to.x - half, to.y - half, to.z};
  const auto on_line = [&](Vec3f p) {
    return Vec3f{std::clamp(p.x, a.x, b.x), std::clamp(p.y, a.y, b.y), p.z};
  };
  const auto off = [](Vec3f p, Vec3f q) {
    return std::sqrt((p.x - q.x) * (p.x - q.x) + (p.y - q.y) * (p.y - q.y));
  };
  for (size_t n = 0; n < g.nodes.size(); n++) {
    const Vec3f o = g.nodes[n].origin;
    const Vec3f in = on_line(o);
    if (std::fabs(o.z - from.z) > kLevel || (n < harm.size() && harm[n] != 0) ||
        off(o, in) > half + kRim)
      continue;
    int32_t under = -1;
    float best = kUnderBy;
    for (size_t m = 0; m < g.nodes.size(); m++) {
      const Vec3f u = g.nodes[m].origin;
      const float d = off(u, in);
      if (std::fabs(u.z - bottom) > kLevel || d >= best || (m < harm.size() && harm[m] != 0))
        continue;
      under = static_cast<int32_t>(m);
      best = d;
    }
    if (under < 0) continue;
    const float fall = o.z - g.nodes[static_cast<size_t>(under)].origin.z;
    out.push_back({static_cast<int32_t>(n), under, NavKind::drop,
                   off(o, in) / kWalk_ups + 0.3f + fall / 800});
    g.slits.push_back({static_cast<int32_t>(n), under, in});
  }
  return out;
}

std::vector<NavExtraLink> leaf_drops(const BotView& s, const ge::shooter::MapSpec& spec,
                                     const std::vector<EntityBlock>& blocks, NavGraph& g,
                                     const ge::shooter::MoveWorld& w,
                                     const std::vector<uint8_t>& harm, std::vector<int>& doors) {
  constexpr int kStartOpen = 1, kAlong = 64 | 128;  // hinged along x or along y
  constexpr float kThick = 24;                      // a leaf is this thick or less, units
  std::vector<NavExtraLink> out;
  for (const EntityBlock& b : blocks) {
    const char* cn = block_value(b, "classname");
    const char* model = block_value(b, "model");
    const char* sf = block_value(b, "spawnflags");
    const int flags = sf != nullptr ? std::atoi(sf) : 0;
    if (cn == nullptr || model == nullptr || model[0] != '*' ||
        std::strcmp(cn, "func_door_rotating") != 0 || (flags & kAlong) == 0 ||
        (flags & kStartOpen) != 0 || block_value(b, "targetname") == nullptr)
      continue;
    const ModelBox box = model_box(spec, std::atoi(model + 1));
    const int e = way_parts::edict_of(s, model);
    if (!box.ok || e < 0 || box.maxs.z - box.mins.z > kThick) continue;
    const ge::shooter::Vec3f at = s.sv.edicts[static_cast<size_t>(e)].origin;
    for (const NavExtraLink& l : slit_drops(g, w, at + box.mins, at + box.maxs, harm)) {
      out.push_back(l);
      doors.push_back(e);
    }
  }
  return out;
}

namespace {

// Whether wheel `b` stands upright, hurts nobody and turns 60 degrees a second or less.
bool slow_wheel(const EntityBlock& b) {
  constexpr int kLying = 12;      // turning round x or y: a roller, no fan
  constexpr double kSlow = 60;    // degrees a second, or less
  constexpr double kTurns = 100;  // a wheel's speed unless it says
  const char* sf = block_value(b, "spawnflags");
  const char* dmg = block_value(b, "dmg");
  const char* speed = block_value(b, "speed");
  return (sf == nullptr || (std::atoi(sf) & kLying) == 0) &&
         (dmg == nullptr || std::atof(dmg) <= 0) &&
         (speed != nullptr ? std::atof(speed) : kTurns) <= kSlow;
}

}  // namespace

bool slow_fan(const EntityBlock& b, const ModelBox& box) {
  const ge::shooter::Vec3f size = box.maxs - box.mins;  // flat: half as high as wide, or less
  return box.ok && slow_wheel(b) && 2 * size.z <= std::min(size.x, size.y);
}

bool slow_disc(const EntityBlock& b, const ge::shooter::Solid& wheel) {
  using ge::shooter::Vec3f;
  constexpr float kWide = 128;  // a wheel worth standing on is this wide or more, units
  constexpr float kLevel = 18;  // its hub at most a step over the rest of its top
  const Vec3f size = wheel.maxs - wheel.mins;
  if (!slow_wheel(b) || std::min(size.x, size.y) < kWide) return false;
  // A player stands on it half way out to its rim, all round: a fan's blades leave gaps there.
  constexpr Vec3f kFeet{-16, -16, 0}, kFeetTo{16, 16, 0};
  const Vec3f mid = wheel.origin + (wheel.mins + wheel.maxs) * 0.5f;
  const float r = std::min(size.x, size.y) * 0.25f, d = r * 0.7071f;
  const float top = wheel.origin.z + wheel.maxs.z;
  const float at[8][2] = {{r, 0}, {d, d}, {0, r}, {-d, d}, {-r, 0}, {-d, -d}, {0, -r}, {d, -d}};
  return std::all_of(std::begin(at), std::end(at), [&](const float* o) {
    const Vec3f over{mid.x + o[0], mid.y + o[1], top + 1};
    const ge::shooter::HullTrace down =
        ge::shooter::solid_box_trace(wheel, over, kFeet, kFeetTo, over - Vec3f{0, 0, kLevel + 1});
    return !down.startsolid && down.fraction < 1;
  });
}

}  // namespace ge::shooterbots::map_nav_parts
