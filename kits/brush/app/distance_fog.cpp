// The classic picture's distance fog (distance_fog.hpp): the words read, the share by distance,
// which stages take it, the fogs each view of a frame is drawn in.
//
// ge:summary The distance fog's words, its share by distance, its stages, each view's fogs
// ge:keywords sky_share
// ge:keywords flat_distance_fog distance-fog distance_fog view_fog fog_share stage_takes_fog
// ge:skill brush render
// ge:test tests/brush_distance_fog_test.cpp
#include "brush/app/distance_fog.hpp"

#include <algorithm>
#include <cmath>

#include "brush/map.hpp"
#include "brush/srgb.hpp"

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
  out.sky = frame.sky;
  out.sky_near = out.sky.on();
  if (!out.sky_near && frame.air_over_sky && frame.air.form == FogForm::exponential)
    out.sky = frame.air;
  return out;
}

float sky_share(const ViewFog& view, float clouds_away) {
  if (!view.draws_sky) return 1;
  return fog_share(view.sky, view.sky_near ? kSkyFogReach : clouds_away);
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

render::FlatFog flat_distance_fog(const FrameFog& frame, float brightening, float clouds_away) {
  // Where the flat fog's own curve, 1 - e^-(t^2), hides a half and nine tenths.
  constexpr double kHalf = 0.8325546, kMost = 1.5174271;
  render::FlatFog flat;
  const DistanceFog& air = frame.air;
  double slope = 0;  // of t, a map unit
  if (air.form == FogForm::linear) {
    slope = (kMost - kHalf) / (0.4 * std::max(double(air.end) - double(air.start), 1.0));
    flat.bias = std::max(slope * (double(air.start) + double(air.end)) / 2 - kHalf, 0.0);
    flat.sky = 1;
  } else if (air.form == FogForm::exponential) {
    slope = kHalf / std::log(2.0) * double(air.density);
    // With a scene behind it the sky stands in that scene, clear where nothing there is fogged.
    flat.sky = double(sky_share(view_fog(frame, frame.scene.on), clouds_away));
  }
  flat.density = slope / kUnitM;
  for (size_t k = 0; k < 3; ++k)
    flat.colour[k] = srgb_decode(std::clamp(double(air.colour[k] * brightening), 0.0, 1.0));
  return flat;
}

bool stage_takes_fog(const Material& m, int stage) {
  return !m.no_fog ||
         (stage >= 0 && size_t(stage) < m.stages.size() && m.stages[size_t(stage)].fog_on);
}

}  // namespace ge::brush::app
