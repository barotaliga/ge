// ge:summary Defines held_as_walls: the light at the grip, and the share of it the walls would show
// ge:keywords held_as_walls held-weapon painted_light display-values
// ge:skill render shooter
// ge:test tests/shooters_edge_held_light_test.cpp
#include "shooters_edge/client/held_light.hpp"

#include <algorithm>
#include <cmath>

namespace shooters_edge::client {

namespace vm = ge::viewmodel;

namespace {

// The most a coloured light is raised to be seen as bright as a grey (bsp.wgsl's kColourLift).
constexpr double kColourLift = 1.8;

// The light (linear) a face of any colour needs to show it at `shown` of its painted value.
double as_shown(double shown) {
  return shown <= 0.04045 ? shown / 12.92 : std::pow((shown + 0.055) / 1.055, 2.4);
}

}  // namespace

void held_as_walls(vm::Lighting& light, const float grip[3], const WallLight& walls) {
  // The light a face at the grip turned to it all would hold.
  double at[3];
  for (int k = 0; k < 3; ++k) at[k] = double{light.ambient[k]} + double{light.direct[k]};
  for (int i = 0; i < light.count; ++i) {
    const vm::HeldLight& l = light.lights[i];
    const float d = std::hypot(l.at[0] - grip[0], l.at[1] - grip[1], l.at[2] - grip[2]);
    const double fall = vm::light_falloff(d, l.range_m, l.radius_m);
    for (int k = 0; k < 3; ++k) at[k] += double{l.rgb[k]} * fall;
  }
  double gain = walls.gain;
  if (walls.brightest) {
    const double seen = 0.2126 * at[0] + 0.7152 * at[1] + 0.0722 * at[2];
    gain *= std::min(std::max({at[0], at[1], at[2]}) / std::max(seen, 1e-4), kColourLift);
  }
  for (int k = 0; k < 3; ++k) {
    // Past a full light the gun's own roll-off holds it (viewmodel::tone_held).
    const double shown = std::clamp(at[k] * gain, 1e-6, 1.0);
    const float share = static_cast<float>(gain * as_shown(shown) / shown);
    light.ambient[k] *= share;
    light.direct[k] *= share;
    for (int i = 0; i < light.count; ++i) light.lights[i].rgb[k] *= share;
  }
}

}  // namespace shooters_edge::client
