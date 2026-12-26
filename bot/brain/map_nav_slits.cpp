// THE DROP THROUGH A NARROW FLOOR DOOR (`slit_drops`): a hole hardly wider than the player lies
// between two of the grid's columns, so no node stands on the door over it and nothing leads down
// (hangar2's two hatches in the floor of its fan room, 40 units wide, the only way on). The hole is
// found by letting the player's box fall through it with the door gone; whoever stands at its rim
// drops from the line down its middle (`NavGraph::slits`, taken by `slit_middle` in the pilot).
// The same for a hole that lies open in the map's own floor (`floor_slits`), looked for only over
// what the main part of the graph does not lead to.
//
// ge:summary The nav's drops through floor doors too narrow for a node, and the holes' middles
// ge:keywords nav floor_slits hatch slit narrow-hole floor-door slit_drops nav_slit drop trapdoor
// ge:skill shooterbots bots
// ge:test tests/shooterbots_map_nav_test.cpp
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <map>
#include <utility>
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

namespace {

// The open hole round `at` (a player's middle over it), felt for every 4 units in the square
// `kFelt` round it: its box, or nothing when it is as wide as a grid step both ways (a node's own
// drop finds that one) or no hole at all.
struct Hole {
  ge::shooter::Vec3f lo, hi;
  bool narrow = false;
};
Hole hole_round(const ge::shooter::MoveWorld& w, ge::shooter::Vec3f at, float fall_min) {
  constexpr int kStep = 4, kFelt = 32;
  constexpr float kNarrow = 28;  // the middle has less than this to stand in, one way or the other
  Hole h{at, at, false};
  for (int i = -kFelt; i <= kFelt; i += kStep)
    for (int j = -kFelt; j <= kFelt; j += kStep) {
      const ge::shooter::Vec3f p{at.x + static_cast<float>(i), at.y + static_cast<float>(j), at.z};
      const ge::shooter::HullTrace d = ge::shooter::player_trace(w, p, {p.x, p.y, p.z - fall_min});
      if (d.startsolid || d.fraction < 1) continue;
      h.lo = {std::min(h.lo.x, p.x), std::min(h.lo.y, p.y), at.z};
      h.hi = {std::max(h.hi.x, p.x), std::max(h.hi.y, p.y), at.z};
    }
  h.narrow = std::min(h.hi.x - h.lo.x, h.hi.y - h.lo.y) < kNarrow;
  return h;
}

}  // namespace

std::vector<NavExtraLink> floor_slits(NavGraph& g, const ge::shooter::MoveWorld& w,
                                      const std::vector<uint8_t>& main,
                                      const std::vector<uint8_t>& harm) {
  using ge::shooter::Vec3f;
  constexpr float kFallMin = 64, kFallMax = 480;  // how far down the floor under it lies
  constexpr float kRim = 40;                      // the hole's middle from who stands at its rim
  constexpr float kLevel = 18;                    // a step
  constexpr int kStep = 4, kAround = 24;          // felt for over each node under it, units
  constexpr float kOver = 28;                     // a player's middle over his feet, and a little
  std::map<std::pair<int32_t, int32_t>, std::vector<int32_t>> over;  // the main part's, by column
  for (size_t n = 0; n < g.nodes.size() && n < main.size(); n++)
    if (main[n] != 0 && !g.nodes[n].swim && (n >= harm.size() || harm[n] == 0))
      over[{g.nodes[n].col, g.nodes[n].row}].push_back(static_cast<int32_t>(n));
  std::vector<NavExtraLink> out;
  std::vector<Vec3f> found;  // the holes had, by their middles
  // The hole over node `u` that who stands on node `n` steps to: its middle in `at`.
  const auto hole_over = [&](Vec3f u, Vec3f n, Vec3f& at) {
    for (int i = -kAround; i <= kAround; i += kStep)
      for (int j = -kAround; j <= kAround; j += kStep) {
        const Vec3f p{u.x + static_cast<float>(i), u.y + static_cast<float>(j), n.z};
        const float dx = p.x - n.x, dy = p.y - n.y;
        if (dx * dx + dy * dy > kRim * kRim) continue;
        const ge::shooter::HullTrace go = ge::shooter::player_trace(w, n, p);
        if (go.startsolid || go.fraction < 1) continue;
        const ge::shooter::HullTrace down =
            ge::shooter::player_trace(w, p, {p.x, p.y, u.z - kLevel});
        if (down.startsolid || std::fabs(down.endpos.z - u.z) > kLevel) continue;
        at = p;
        return true;
      }
    return false;
  };
  for (size_t k = 0; k < g.nodes.size() && k < main.size(); k++) {
    const NavNode under = g.nodes[k];
    if (main[k] != 0 || under.swim || (k < harm.size() && harm[k] != 0)) continue;
    const bool had = std::any_of(found.begin(), found.end(), [&](Vec3f f) {
      return std::fabs(f.x - under.origin.x) < 2 * kRim &&
             std::fabs(f.y - under.origin.y) < 2 * kRim;
    });
    for (int32_t c = under.col - 1; c <= under.col + 1 && !had; c++)
      for (int32_t r = under.row - 1; r <= under.row + 1; r++) {
        const auto col = over.find({c, r});
        if (col == over.end()) continue;
        for (const int32_t n : col->second) {
          const Vec3f o = g.nodes[static_cast<size_t>(n)].origin;
          const float fall = o.z - under.origin.z;
          Vec3f at;
          if (fall < kFallMin || fall > kFallMax || !hole_over(under.origin, o, at)) continue;
          const Hole h = hole_round(w, at, kFallMin);
          if (!h.narrow) continue;
          const std::vector<NavExtraLink> drops =
              slit_drops(g, w, {h.lo.x, h.lo.y, o.z - kOver}, {h.hi.x, h.hi.y, o.z - kOver}, harm);
          if (drops.empty()) continue;
          out.insert(out.end(), drops.begin(), drops.end());
          found.push_back(at);
          c = under.col + 1, r = under.row + 1;  // one hole a node
          break;
        }
      }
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
