// See rtcw_grounds.hpp.
//
// ge:summary The unseen brushes round a match's objectives, and the player's box held against them
// ge:keywords rtcw objective-ground near-objective trigger-touch box-in-brush
// ge:skill shooter
// ge:test tests/rtcw_grounds_test.cpp
#include "shooters_edge/rtcw/client/rtcw_grounds.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <string>
#include <utility>

#include "shooters_edge/rtcw/defs/rtcw_move.hpp"

namespace shooters_edge::client {

namespace {

namespace br = ge::brush;
namespace gc = ge::classic;

// How far the corner of the player's box deepest behind the side stands from it; above 0: outside.
float deepest(const br::Plane& side, const gc::RtcwPlayerState& ps) {
  float far = -side.d;
  for (size_t k = 0; k < 3; ++k)
    far += side.n[k] * (ps.origin[k] + (side.n[k] < 0 ? ps.maxs[k] : ps.mins[k]));
  return far;
}

bool touches(const RtcwGroundBrush& b, const gc::RtcwPlayerState& ps) {
  return std::none_of(b.sides.begin(), b.sides.end(),
                      [&](const br::Plane& side) { return deepest(side, ps) > 0; });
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
      RtcwGroundBrush b{.model = m, .sides = {}};
      for (size_t s = 0; s < brush.sides; ++s)
        b.sides.push_back(map.planes[map.brush_sides[brush.first_side + s].plane]);
      out.push_back(std::move(b));
    }
  }
  return out;
}

int32_t rtcw_near_ground(std::span<const RtcwGroundBrush> brushes,
                         std::span<const gc::RtcwEntityState> entities,
                         const gc::RtcwPlayerState& ps) {
  int32_t near = -1;
  if (!reads(ps)) return near;
  for (const gc::RtcwEntityState& e : entities) {
    if (e.type != kRtcwTypeGround || e.team < 0 || e.team >= kRtcwMostGrounds) continue;
    for (const RtcwGroundBrush& b : brushes)
      if (b.model == e.model && touches(b, ps)) near = e.team;
  }
  return near;
}

}  // namespace shooters_edge::client
