// The classic picture's distance fog (distance_fog.hpp): the words read, the share by distance,
// which stages take it, how far a view reaches.
//
// ge:summary The distance fog's words, its share by distance, its stages, a view's reach
// ge:keywords distance-fog distance_fog view_fog fog_share stage_takes_fog sky_reach visible-leaves
// ge:skill brush render
// ge:test tests/brush_distance_fog_test.cpp
#include "brush/app/distance_fog.hpp"

#include <algorithm>
#include <cmath>

namespace ge::brush::app {

DistanceFog distance_fog(const FogVars& words) {
  DistanceFog fog;
  if (!words.set || !(words.value > 0)) return fog;
  fog.form = words.linear ? FogForm::linear : FogForm::exponential;
  std::copy_n(words.colour, 3, fog.colour);
  (words.linear ? fog.end : fog.density) = words.value;
  return fog;
}

ViewFog view_fog(const FrameFog& frame, bool scene) {
  ViewFog out;
  out.air = scene ? frame.scene.fog : frame.air;
  // Linear air hides the sky; a sky scene has it to itself.
  out.draws_sky = frame.air.form != FogForm::linear && scene == frame.scene.on;
  if (!out.draws_sky || !out.air.on()) return out;
  out.near_sky = frame.sky.on();
  out.sky = out.near_sky ? frame.sky : frame.air;
  return out;
}

float fog_share(const DistanceFog& fog, float distance) {
  switch (fog.form) {
    case FogForm::linear:
      if (!(fog.end > fog.start)) return distance >= fog.end ? 1.0f : 0.0f;
      return std::clamp((distance - fog.start) / (fog.end - fog.start), 0.0f, 1.0f);
    case FogForm::exponential:
      return 1.0f - std::exp(-fog.density * std::max(distance, 0.0f));
    case FogForm::none:
      break;
  }
  return 0;
}

bool stage_takes_fog(const Material& m, int stage) {
  return !m.no_fog ||
         (stage >= 0 && size_t(stage) < m.stages.size() && m.stages[size_t(stage)].fog_on);
}

float sky_reach(const Map& map, const float eye[3], std::span<const uint8_t> areas,
                std::span<const float[4]> edges) {
  if (map.leaves.empty()) return 0;
  const int32_t from = map.leaves[leaf_at(map, eye)].cluster;
  float mins[3], maxs[3];
  bool any = false;
  for (const Leaf& leaf : map.leaves) {
    if (leaf.cluster < 0 || (from >= 0 && !cluster_sees(map, from, leaf.cluster))) continue;
    if (!areas.empty() && leaf.area >= 0) {
      const auto area = size_t(leaf.area);
      if (area / 8 >= areas.size() || (areas[area / 8] >> (area % 8) & 1) == 0) continue;
    }
    const bool outside = std::any_of(edges.begin(), edges.end(), [&](const float(&plane)[4]) {
      float most = -plane[3];
      for (int k = 0; k < 3; ++k) most += plane[k] * (plane[k] > 0 ? leaf.maxs[k] : leaf.mins[k]);
      return most < 0;
    });
    if (outside) continue;
    for (int k = 0; k < 3; ++k) {
      mins[k] = any ? std::min(mins[k], leaf.mins[k]) : leaf.mins[k];
      maxs[k] = any ? std::max(maxs[k], leaf.maxs[k]) : leaf.maxs[k];
    }
    any = true;
  }
  if (!any) return 0;
  double sum = 0;
  for (int k = 0; k < 3; ++k) {
    const double out =
        std::max(std::abs(double(mins[k]) - eye[k]), std::abs(double(maxs[k]) - eye[k]));
    sum += out * out;
  }
  return float(std::sqrt(sum));
}

}  // namespace ge::brush::app
