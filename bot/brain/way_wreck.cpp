// A wall put up for good: rules in way_wreck.hpp.
//
// ge:summary A wreck's links found on its own shape, and shut while it lies there
// ge:keywords way_wreck wreck func_wall appears put-up pocket hole strike campaign
// ge:skill shooterbots bots
// ge:test tests/shooterbots_way_wreck_test.cpp
#include "bot/brain/way_wreck.hpp"

#include <algorithm>
#include <cstdlib>
#include <cstring>

#include "bot/brain/map_nav_parts.hpp"
#include "bot/brain/way_parts.hpp"
#include "shooter/world.hpp"

namespace ge::shooterbots {

namespace sh = ge::shooter;

namespace {

bool in_box(sh::Vec3f p, sh::Vec3f lo, sh::Vec3f hi) {
  return p.x > lo.x && p.x < hi.x && p.y > lo.y && p.y < hi.y && p.z > lo.z && p.z < hi.z;
}

// No room for him at `p`, nor a step higher.
bool filled(const sh::MoveWorld& shape, sh::Vec3f p) {
  constexpr float kStep = 18;
  const sh::Vec3f up{p.x, p.y, p.z + kStep};
  return sh::player_trace(shape, p, p).startsolid && sh::player_trace(shape, up, up).startsolid;
}

bool lies_across(const sh::MoveWorld& shape, NavKind kind, sh::Vec3f a, sh::Vec3f b) {
  if (kind == NavKind::ride) return false;
  if (kind != NavKind::walk) {
    if (filled(shape, b)) return true;
    const sh::Vec3f over{b.x, b.y, a.z};
    return a.z > b.z && !sh::player_trace(shape, over, over).startsolid &&
           sh::player_trace(shape, over, b).fraction < 1;
  }
  constexpr int kParts = 4;
  for (int i = 1; i <= kParts; i++)
    if (filled(shape, a + (b - a) * (static_cast<float>(i) / kParts))) return true;
  return false;
}

}  // namespace

void way_wreck_links(const NavGraph& g, const sh::MoveWorld& shape, sh::Vec3f lo, sh::Vec3f hi,
                     WayWreck& w) {
  const sh::Vec3f wide_lo = lo - sh::kPlayerMaxs, wide_hi = hi - sh::kPlayerMins;
  std::vector<uint8_t> across(g.links.size(), 0);
  std::vector<int32_t> inside;  // the nodes in its box
  const auto at = [&](int32_t n) { return g.nodes[static_cast<size_t>(n)].origin; };
  for (size_t a = 0; a < g.nodes.size(); a++) {
    const NavNode& n = g.nodes[a];
    const bool near = in_box(n.origin, wide_lo, wide_hi);
    if (near) inside.push_back(static_cast<int32_t>(a));
    for (int32_t li = n.first_link; li < n.first_link + n.links; li++) {
      const NavLink& l = g.links[static_cast<size_t>(li)];
      if (!near && !in_box(at(l.to), wide_lo, wide_hi)) continue;
      across[static_cast<size_t>(li)] = lies_across(shape, l.kind, n.origin, at(l.to));
    }
  }
  // The holes: what no open link leads out of.
  std::vector<uint8_t> hole(g.nodes.size(), 0);
  for (const int32_t n : inside) hole[static_cast<size_t>(n)] = 1;
  for (bool more = true; more;) {
    more = false;
    for (const int32_t a : inside) {
      const NavNode& n = g.nodes[static_cast<size_t>(a)];
      for (int32_t li = n.first_link; hole[static_cast<size_t>(a)] && li < n.first_link + n.links;
           li++) {
        const auto i = static_cast<size_t>(li);
        if (across[i] || hole[static_cast<size_t>(g.links[i].to)]) continue;
        hole[static_cast<size_t>(a)] = 0;
        more = true;
      }
    }
  }
  for (size_t a = 0; a < g.nodes.size(); a++) {
    const NavNode& n = g.nodes[a];
    for (int32_t li = n.first_link; li < n.first_link + n.links; li++) {
      const auto i = static_cast<size_t>(li);
      if (!across[i] && (hole[a] || !hole[static_cast<size_t>(g.links[i].to)])) continue;
      w.links.push_back(li);
      w.froms.push_back(static_cast<int32_t>(a));
    }
  }
}

std::vector<WayWreck> way_wrecks(const MapNav& nav, const sh::MapSpec& spec,
                                 const std::vector<EntityBlock>& blocks) {
  constexpr int kAppears = 1, kToggle = 2, kStartOn = 4;
  std::vector<WayWreck> out;
  if (!nav.tracer) return out;
  for (const EntityBlock& b : blocks) {
    const char* cn = block_value(b, "classname");
    const char* model = block_value(b, "model");
    const char* flags = block_value(b, "spawnflags");
    if (!cn || !model || model[0] != '*' || !flags || !block_value(b, "targetname") ||
        std::strcmp(cn, "func_wall") != 0 ||
        (std::atoi(flags) & (kAppears | kToggle | kStartOn)) != kAppears)
      continue;
    const int m = std::atoi(model + 1);
    if (std::any_of(nav.bridges.begin(), nav.bridges.end(),
                    [&](const NavBridge& br) { return br.wall == m; }))
      continue;
    sh::MoveWorld shape;
    shape.solids[shape.count++] = map_nav_parts::model_solid(spec, nav.tracer.get(), m, {});
    const sh::Solid& so = shape.solids[0];
    WayWreck w;
    w.model = model;
    way_wreck_links(nav.graph, shape, so.mins, so.maxs, w);
    if (!w.links.empty()) out.push_back(std::move(w));
  }
  return out;
}

void way_wrecks_shut(const std::vector<WayWreck>& wrecks, const BotView& s,
                     std::vector<int32_t>& shut, std::vector<int32_t>& from) {
  for (const WayWreck& w : wrecks) {
    if (way_parts::edict_of(s, w.model.c_str()) < 0) continue;
    shut.insert(shut.end(), w.links.begin(), w.links.end());
    from.insert(from.end(), w.froms.begin(), w.froms.end());
  }
}

}  // namespace ge::shooterbots
