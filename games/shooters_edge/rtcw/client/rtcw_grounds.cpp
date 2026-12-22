// ge:summary Return to Castle Wolfenstein's objective grounds read off a map and met by a box
// ge:keywords rtcw multiplayer rtcw_grounds rtcw_in_ground objective-ground box-in-brush
// ge:skill shooter
// ge:test tests/rtcw_grounds_test.cpp
#include "shooters_edge/rtcw/client/rtcw_grounds.hpp"

#include <algorithm>
#include <cstdlib>
#include <string>

#include "brush/map.hpp"

namespace shooters_edge::client {

namespace br = ge::brush;

std::vector<RtcwGroundPart> rtcw_grounds(const br::Map& map) {
  std::vector<RtcwGroundPart> out;
  for (const br::Entity& e : map.entities) {
    if (e.get("classname") != "trigger_objective_info") continue;
    const std::string& model = e.get("model");
    const int part = model.starts_with('*') ? std::atoi(model.c_str() + 1) : 0;
    if (part <= 0 || size_t(part) >= map.models.size()) continue;
    RtcwGroundPart& ground = out.emplace_back();
    ground.part = part;
    const br::Model& of = map.models[size_t(part)];
    for (uint32_t b = of.first_brush; b < of.first_brush + of.brush_count; ++b) {
      std::vector<RtcwGroundPart::Side>& solid = ground.solids.emplace_back();
      const br::Brush& brush = map.brushes[b];
      for (uint32_t n = brush.first_side; n < brush.first_side + brush.sides; ++n) {
        const br::Plane& plane = map.planes[map.brush_sides[n].plane];
        solid.push_back({.n = {plane.n[0], plane.n[1], plane.n[2]}, .d = plane.d});
      }
    }
  }
  return out;
}

bool rtcw_in_ground(const std::vector<RtcwGroundPart>& grounds, int32_t part, const float (&at)[3],
                    const float (&mins)[3], const float (&maxs)[3]) {
  // How far the box's innermost corner stands outside a side; not at all is inside it.
  const auto behind = [&](const RtcwGroundPart::Side& side) {
    float out = -side.d;
    for (size_t k = 0; k < 3; ++k) out += side.n[k] * (at[k] + (side.n[k] < 0 ? maxs[k] : mins[k]));
    return out <= 0;
  };
  for (const RtcwGroundPart& ground : grounds) {
    if (ground.part != part) continue;
    for (const std::vector<RtcwGroundPart::Side>& solid : ground.solids)
      if (!solid.empty() && std::all_of(solid.begin(), solid.end(), behind)) return true;
  }
  return false;
}

}  // namespace shooters_edge::client
