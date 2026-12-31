// See rtcw_grounds.hpp.
//
// ge:summary The unseen brushes round a match's objectives as the shooter's marked areas
// ge:keywords rtcw objective-ground near-objective trigger-touch marked-area
// ge:skill shooter
// ge:test tests/rtcw_grounds_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_grounds.hpp"

#include <cstddef>
#include <cstdlib>
#include <string>
#include <string_view>
#include <utility>

#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"

namespace shooters_edge::client {

namespace {

namespace br = ge::bsp;
namespace gc = ge::classic;
namespace sh = ge::shooter;

// A brush as an area: its upright and level sides are the box, the rest cut it.
sh::LocArea area_of(const br::Map& map, const br::Brush& brush) {
  constexpr float kEndless = 1e6f;  // a brush open on a side reaches past any map
  float lo[3] = {-kEndless, -kEndless, -kEndless}, hi[3] = {kEndless, kEndless, kEndless};
  sh::LocArea a;
  for (size_t s = 0; s < brush.sides; ++s) {
    const br::Plane& side = map.planes[map.brush_sides[brush.first_side + s].plane];
    size_t axis = 0;
    while (axis < 3 && side.n[axis] != 1 && side.n[axis] != -1) ++axis;
    if (axis == 3)
      a.sides.push_back({.normal = {side.n[0], side.n[1], side.n[2]}, .dist = side.d});
    else if (side.n[axis] > 0)
      hi[axis] = side.d;
    else
      lo[axis] = -side.d;
  }
  a.mins = {lo[0], lo[1], lo[2]};
  a.maxs = {hi[0], hi[1], hi[2]};
  return a;
}

bool reads(const gc::RtcwPlayerState& ps) {
  if (ps.stats[gc::kRtcwStatHealth] <= 0) return false;
  return ps.move_type == gc::kRtcwMoveNormal || ps.move_type == gc::kRtcwMoveSpectator ||
         (ps.move_flags & gc::kRtcwFlagLimbo) != 0;
}

}  // namespace

std::vector<RtcwGroundBrush> rtcw_map_grounds(const br::Map& map) {
  std::vector<RtcwGroundBrush> out;
  for (const br::Entity& e : map.entities) {
    if (e.get("classname") != "trigger_objective_info") continue;
    const std::string& part = e.get("model");
    const int m = part.starts_with('*') ? std::atoi(part.c_str() + 1) : 0;
    if (m < 1 || size_t(m) >= map.models.size()) continue;
    const br::Model& model = map.models[size_t(m)];
    for (size_t n = 0; n < model.brush_count; ++n) {
      const br::Brush& brush = map.brushes[model.first_brush + n];
      if (brush.contents == 0 || brush.sides == 0) continue;
      out.push_back({.model = m, .area = area_of(map, brush)});
    }
  }
  return out;
}

void RtcwGroundsTold::take(std::span<const RtcwGroundBrush> brushes,
                           std::span<const gc::RtcwEntityState> entities,
                           std::span<const std::string> texts) {
  const auto each = [&](const auto& visit) {
    for (const gc::RtcwEntityState& e : entities) {
      if (e.type != kRtcwTypeGround || e.team < 0 || e.team >= kRtcwMostGrounds) continue;
      const size_t row = size_t{kRtcwTextGrounds} + size_t(e.team);
      if (row >= texts.size()) continue;
      for (size_t n = 0; n < brushes.size(); ++n)
        if (brushes[n].model == e.model) visit(int32_t(n), std::string_view(texts[row]));
    }
  };
  size_t at = 0;
  bool same = true;
  each([&](int32_t n, std::string_view name) {
    same = same && at < of_.size() && of_[at] == n && locs_.areas[at].name == name;
    ++at;
  });
  if (same && at == of_.size()) return;
  locs_.areas.clear();
  of_.clear();
  each([&](int32_t n, std::string_view name) {
    locs_.areas.push_back(brushes[size_t(n)].area);
    locs_.areas.back().name = name;
    of_.push_back(n);
  });
}

sh::PlaceHere RtcwGroundsTold::near(const gc::RtcwPlayerState& ps) const {
  if (!reads(ps)) return {};
  return sh::place_here(
      locs_, {ps.origin[0], ps.origin[1], ps.origin[2]}, 0, {},
      {.lo = {ps.mins[0], ps.mins[1], ps.mins[2]}, .hi = {ps.maxs[0], ps.maxs[1], ps.maxs[2]}});
}

}  // namespace shooters_edge::client
