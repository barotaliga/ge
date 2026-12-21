// The classic picture's distance fog (distance_fog.hpp): the words read, the share by distance,
// which stages take it, the fogs each view of a frame is drawn in.
//
// ge:summary The distance fog's words, its share by distance, its stages, each view's fogs
// ge:keywords distance-fog distance_fog view_fog fog_share stage_takes_fog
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
  if (out.draws_sky && out.air.on()) out.sky = frame.sky;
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

}  // namespace ge::brush::app
