// The map nav's killing boxes (bot/brain/map_nav.hpp): the nodes a crusher pins or a
// killing box takes in, the links through a killing box, a current that carries into one, and the
// killing field something removes (`hurt_gate`, the way's gate rather than harm).
//
// ge:summary The map nav's killing boxes: crusher pins, hurt boxes, their links, removable fields
// ge:keywords mark_crusher_harm mark_hurt_harm cut_hurt_links push_carries_into hurt_gate harm
// ge:keywords killing-box trigger-hurt crusher killtarget shy_of_tips corner-tip catwalk
// ge:skill shooterbots bots
// ge:test tests/shooterbots_way_gates_test.cpp
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <span>
#include <utility>
#include <vector>

#include "bot/brain/entities.hpp"
#include "bot/brain/map_nav.hpp"

namespace ge::shooterbots {

int64_t mark_crusher_harm(const NavGraph& g, const std::vector<NavMover>& movers,
                          std::vector<uint8_t>& harm) {
  int64_t marked = 0;
  for (const NavMover& mv : movers) {
    if (mv.dmg <= 0 || mv.end_stop < 0 || static_cast<size_t>(mv.end_stop) >= mv.stops.size())
      continue;
    const Vec3f a = mv.stops[static_cast<size_t>(mv.end_stop)] - mv.rest;
    const Vec3f lo = mv.absmin + a, hi = mv.absmax + a;
    for (size_t n = 0; n < g.nodes.size() && n < harm.size(); n++) {
      const Vec3f o = g.nodes[n].origin;  // a standing player's box: 16 round, 24 down, 32 up
      if (o.x + 16 > lo.x && o.x - 16 < hi.x && o.y + 16 > lo.y && o.y - 16 < hi.y &&
          o.z + 32 > lo.z && o.z - 24 < hi.z - 1 && harm[n] == 0) {
        harm[n] = 1;
        marked++;
      }
    }
  }
  return marked;
}

int64_t clear_covered_harm(const NavGraph& g, const std::vector<NavMover>& movers,
                           const ge::shooter::MoveWorld& w, std::vector<uint8_t>& harm) {
  int64_t cleared = 0;
  for (const NavMover& mv : movers) {
    // A plat that waits at the bottom; one that only comes down for a while covers nothing.
    if (!ridden(mv) || moving_platform(mv) || mv.sinks || mv.travel.z <= 0) continue;
    for (size_t n = 0; n < g.nodes.size() && n < harm.size(); n++) {
      const Vec3f o = g.nodes[n].origin;
      if (harm[n] == 0 || o.x < mv.absmin.x || o.x > mv.absmax.x || o.y < mv.absmin.y ||
          o.y > mv.absmax.y || o.z - 24 < mv.absmin.z || o.z - 24 > mv.absmax.z)
        continue;
      const int c = ge::shooter::water_contents(w, {o.x, o.y, mv.absmax.z + 2});
      if (c == ge::shooter::kContentsSlime || c == ge::shooter::kContentsLava) continue;
      harm[n] = 0;
      cleared++;
    }
  }
  return cleared;
}

int64_t shy_of_tips(NavGraph& g, const ge::shooter::MoveWorld& w) {
  constexpr float kOff = 6;         // a walker is no surer of his feet than this, units
  constexpr float kStair = 20;      // floor this far down is still the way's
  constexpr float kPit = 400;       // how far down a pit is looked for
  constexpr float kTipCost_s = 3;   // rather this much further round
  constexpr float kGapCost_s = 12;  // and this much sooner than a step with the pit under it
  const auto falls = [&](Vec3f o) {
    const ge::shooter::HullTrace d = ge::shooter::player_trace(w, o, {o.x, o.y, o.z - kPit});
    if (d.startsolid || d.fraction >= 1 || o.z - d.endpos.z <= kStair) return false;
    const int c = ge::shooter::water_contents(w, d.endpos + Vec3f{0, 0, -20});
    return c == ge::shooter::kContentsSlime || c == ge::shooter::kContentsLava;
  };
  const auto tip = [&](Vec3f o) {
    return falls(o + Vec3f{kOff, 0, 0}) || falls(o + Vec3f{-kOff, 0, 0}) ||
           falls(o + Vec3f{0, kOff, 0}) || falls(o + Vec3f{0, -kOff, 0});
  };
  // A corner cut over the pit itself, from one floor's edge to the next one's (city1's trapdoor,
  // hung open: from the floor's edge slantwise to the lip, with the lava between).
  const auto gap = [&](Vec3f a, Vec3f b) {
    const float z = std::fmax(a.z, b.z);
    for (const float s : {0.25f, 0.5f, 0.75f}) {
      const Vec3f at = a + (b - a) * s;
      if (falls({at.x, at.y, z})) return true;
    }
    return false;
  };
  std::vector<uint8_t> on_tip(g.nodes.size(), 0);
  for (size_t n = 0; n < g.nodes.size(); n++)
    on_tip[n] = !g.nodes[n].swim && tip(g.nodes[n].origin) ? 1 : 0;
  int64_t shy = 0;
  for (size_t n = 0; n < g.nodes.size(); n++)
    for (int32_t k = 0; k < g.nodes[n].links; k++) {
      NavLink& l = g.links[static_cast<size_t>(g.nodes[n].first_link) + static_cast<size_t>(k)];
      if (l.kind != NavKind::walk) continue;
      const Vec3f a = g.nodes[n].origin, b = g.nodes[static_cast<size_t>(l.to)].origin;
      const bool level = std::fabs(a.z - b.z) < 1;
      if (on_tip[static_cast<size_t>(l.to)] == 0 && !(level && tip((a + b) * 0.5f))) continue;
      l.time_s += gap(a, b) ? kGapCost_s : kTipCost_s;
      shy++;
    }
  return shy;
}

bool hurt_gate(std::span<const EntityBlock> blocks, const EntityBlock& b) {
  const char* cn = block_value(b, "classname");
  const char* name = block_value(b, "targetname");
  const char* dmg = block_value(b, "dmg");
  const char* sf = block_value(b, "spawnflags");
  if (!cn || std::strcmp(cn, "trigger_hurt") != 0 || !name || !name[0] ||
      (sf && (std::atoi(sf) & 1) != 0))
    return false;
  const auto kills = [](const char* v) { return v != nullptr && std::atof(v) >= kHurtKills; };
  const auto named = [&](const EntityBlock& d, const char* key) {
    const char* v = block_value(d, key);
    return v != nullptr && std::strcmp(v, name) == 0;
  };
  // One that only stings kills all the same where a killing beam goes by its name: the two are one
  // guard, off together (boss1's north button: its field's `dmg` was left out).
  if (!kills(dmg) && std::none_of(blocks.begin(), blocks.end(), [&](const EntityBlock& d) {
        const char* dc = block_value(d, "classname");
        return dc != nullptr && std::strcmp(dc, "target_laser") == 0 && named(d, "targetname") &&
               kills(block_value(d, "dmg"));
      }))
    return false;
  // One that its name turns on and off (flag 2) is as good as taken away by what fires it.
  const bool turns_off = sf != nullptr && (std::atoi(sf) & 2) != 0;
  for (const EntityBlock& d : blocks)
    if (named(d, "killtarget") || (turns_off && named(d, "target"))) return true;
  return false;
}

int64_t drop_covered_wheels(std::vector<HurtBox>& boxes, const ge::shooter::MoveWorld& w) {
  constexpr float kFlush = 4;  // a floor this little under the wheel's top still covers it, units
  const auto covered = [&](const HurtBox& b) {
    if (!b.wheel) return false;
    // Over its middle and half way out to each corner.
    const Vec3f mid = (b.mins + b.maxs) * 0.5f, half = (b.maxs - b.mins) * 0.25f;
    static constexpr float kAt[5][2] = {{0, 0}, {1, 1}, {1, -1}, {-1, 1}, {-1, -1}};
    return std::all_of(std::begin(kAt), std::end(kAt), [&](const float* at) {
      const Vec3f feet{mid.x + at[0] * half.x, mid.y + at[1] * half.y, b.maxs.z};
      const ge::shooter::HullTrace d = ge::shooter::player_trace(w, feet + Vec3f{0, 0, 24 + kFlush},
                                                                 feet + Vec3f{0, 0, 24 - kFlush});
      return !d.startsolid && d.fraction < 1;
    });
  };
  return static_cast<int64_t>(std::erase_if(boxes, covered));
}

int64_t mark_hurt_harm(const NavGraph& g, const std::vector<HurtBox>& boxes,
                       std::vector<uint8_t>& harm) {
  int64_t marked = 0;
  for (const HurtBox& b : boxes)
    for (size_t n = 0; n < g.nodes.size() && n < harm.size(); n++) {
      const Vec3f o = g.nodes[n].origin;
      // Across: `kHurtMargin`; round a killing strip in a floor (a box 32 or less high), on the
      // floor round it (feet under its top and a step), `kHurtFloor`: that floor is the pit's.
      const bool low = b.maxs.z - b.mins.z <= 32 && o.z - 24 < b.maxs.z + 18;
      const float m = !b.near ? 0 : low ? kHurtFloor : kHurtMargin;
      const bool near = o.x + 16 + m > b.mins.x && o.x - 16 - m < b.maxs.x &&
                        o.y + 16 + m > b.mins.y && o.y - 16 - m < b.maxs.y && o.z + 32 > b.mins.z;
      // How high over its top: up to `kHurtLip` (the lip round a pit, the slope down into it;
      // a bridge higher over it is free), a wheel's top stood on.
      const float up = b.near ? kHurtLip : kHurtOnTop;
      if (near && o.z - 24 < b.maxs.z + up && harm[n] == 0) {
        harm[n] = 1;
        marked++;
      }
    }
  return marked;
}

bool push_carries_into(const HurtBox& push, int angle, const HurtBox& kill) {
  if (angle < 0 || angle % 90 != 0) return false;  // up, down, or not along an axis
  // The four ways along the floor, a quarter turn apart from +x.
  static constexpr float kWays[4][2] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}};
  const float* way = kWays[(angle / 90) % 4];
  // The box moved on by its own length that way.
  const Vec3f length = push.maxs - push.mins;
  const Vec3f carried{way[0] * length.x, way[1] * length.y, 0};
  const HurtBox landed{push.mins + carried, push.maxs + carried};
  const auto apart = [](float lo, float hi, float other_lo, float other_hi) {
    return lo > other_hi || hi < other_lo;
  };
  return !apart(landed.mins.x, landed.maxs.x, kill.mins.x, kill.maxs.x) &&
         !apart(landed.mins.y, landed.maxs.y, kill.mins.y, kill.maxs.y) &&
         !apart(landed.mins.z, landed.maxs.z, kill.mins.z, kill.maxs.z);
}

int64_t clear_take_offs(const NavGraph& g, const std::vector<HurtBox>& boxes,
                        std::vector<uint8_t>& harm) {
  // Whether his own box, stood at `o`, is clear of every killing box seen from above, or high
  // enough over it that no slope beside him leads down to it.
  const auto on_the_lip = [&](Vec3f o) {
    for (const HurtBox& b : boxes)
      if (o.z + 32 > b.mins.z && o.z - 24 < b.maxs.z + kTakeOffOver && o.x + 16 > b.mins.x - 8 &&
          o.x - 16 < b.maxs.x + 8 && o.y + 16 > b.mins.y - 8 && o.y - 16 < b.maxs.y + 8)
        return false;
    return true;
  };
  // Whether `o` stands on something laid across the killing box: well over it, and it under him.
  const auto on_a_bridge = [&](Vec3f o) {
    bool under = false;
    for (const HurtBox& b : boxes) {
      if (o.x < b.mins.x || o.x > b.maxs.x || o.y < b.mins.y || o.y > b.maxs.y ||
          o.z + 32 <= b.mins.z)
        continue;
      if (o.z - 24 < b.maxs.z + kTakeOffOver) return false;
      under = true;
    }
    return under;
  };
  int64_t bridges = 0;
  for (size_t n = 0; n < g.nodes.size() && n < harm.size(); n++)
    if (harm[n] != 0 && on_a_bridge(g.nodes[n].origin)) {
      harm[n] = 0;
      bridges++;
    }
  std::vector<int32_t> clear;
  for (size_t n = 0; n < g.nodes.size() && n < harm.size(); n++) {
    if (harm[n] == 0 || !on_the_lip(g.nodes[n].origin)) continue;
    bool stands = false, over = false;  // floor beside it that is no lip, a jump to such a floor
    for (int32_t k = 0; k < g.nodes[n].links; k++) {
      const NavLink& l =
          g.links[static_cast<size_t>(g.nodes[n].first_link) + static_cast<size_t>(k)];
      if (harm[static_cast<size_t>(l.to)] != 0) continue;
      stands = stands || l.kind == NavKind::walk;
      over = over || l.kind == NavKind::jump;
    }
    if (stands && over) clear.push_back(static_cast<int32_t>(n));
  }
  for (const int32_t n : clear) harm[static_cast<size_t>(n)] = 0;
  return bridges + static_cast<int64_t>(clear.size());
}

int64_t cut_hurt_links(NavGraph& g, const std::vector<HurtBox>& boxes) {
  if (boxes.empty()) return 0;
  const auto meets = [&](Vec3f o) {
    for (const HurtBox& b : boxes)
      if (o.x + 16 > b.mins.x && o.x - 16 < b.maxs.x && o.y + 16 > b.mins.y &&
          o.y - 16 < b.maxs.y && o.z + 32 > b.mins.z && o.z - 24 < b.maxs.z)
        return true;
    return false;
  };
  std::vector<NavLink> links;
  links.reserve(g.links.size());
  int64_t cut = 0;
  for (NavNode& n : g.nodes) {
    const int32_t first = static_cast<int32_t>(links.size());
    for (int32_t k = 0; k < n.links; k++) {
      const NavLink& l = g.links[static_cast<size_t>(n.first_link) + static_cast<size_t>(k)];
      bool hit = false;
      if (l.kind == NavKind::walk || l.kind == NavKind::drop || l.kind == NavKind::jump) {
        const Vec3f A = n.origin, B = g.nodes[static_cast<size_t>(l.to)].origin;
        const float dx = B.x - A.x, dy = B.y - A.y;
        const int steps = 1 + static_cast<int>((dx < 0 ? -dx : dx) / 16 + (dy < 0 ? -dy : dy) / 16);
        // Across at the higher end's height; a drop anywhere down to its floor's height under
        // the line too (where the floor ends under it is not known here, and a fall carries on
        // only so far: rboss's grinder pit, its strip under the lip, was dropped into).
        const float top = A.z > B.z ? A.z : B.z;
        for (int q = 0; q <= steps && !hit; q++) {
          const float f = static_cast<float>(q) / static_cast<float>(steps);
          hit = meets({A.x + dx * f, A.y + dy * f, top});
          for (float z = top - 32; l.kind == NavKind::drop && !hit && z > B.z - 32; z -= 32)
            hit = meets({A.x + dx * f, A.y + dy * f, z < B.z ? B.z : z});
        }
        // A jump down comes down over its landing: mine1's into the shaft under the rock crusher's
        // drums went through them.
        for (float z = top - 32; l.kind == NavKind::jump && !hit && z > B.z; z -= 32)
          hit = meets({B.x, B.y, z});
        // A fall lands past its node: on its floor up to `kDropCarry` on (rboss's grinder pit,
        // its strip 100 units past the ring a drop off the lip was meant for).
        const float len = std::sqrt(dx * dx + dy * dy);
        for (float d = 16; l.kind == NavKind::drop && !hit && len > 1 && d <= kDropCarry; d += 16)
          hit = meets({B.x + dx / len * d, B.y + dy / len * d, B.z});
      }
      if (hit) {
        cut++;
        continue;
      }
      links.push_back(l);
    }
    n.first_link = first;
    n.links = static_cast<int32_t>(links.size()) - first;
  }
  g.links = std::move(links);
  return cut;
}

}  // namespace ge::shooterbots
