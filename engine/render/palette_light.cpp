// Palette light's arithmetic: a sloped rule's rows, the step of a distance, the row it takes.
//
// ge:summary Palette light: a sloped rule filled, a distance's step, the row, the number drawn
// ge:keywords render palette light-row slope step number
// ge:skill render
// ge:test tests/render_palette_light_test.cpp
#include "render/palette_light.hpp"

#include <algorithm>
#include <cmath>

namespace ge::render {

PaletteLightRule sloped_rule(const PaletteSlope& slope) {
  PaletteLightRule r;
  r.lights = std::max(slope.lights, 1u);
  r.steps = std::max(slope.steps, 1u);
  r.scale = slope.scale;
  r.inverse = slope.inverse;
  r.rows.reserve(size_t{r.lights} * r.steps);
  for (uint32_t l = 0; l < r.lights; ++l) {
    for (uint32_t s = 0; s < r.steps; ++s) {
      const double row = std::floor(slope.first + slope.per_light * l + slope.per_step * s);
      r.rows.push_back(static_cast<uint8_t>(
          std::max<double>(std::min<double>(row, slope.highest), slope.lowest)));
    }
  }
  return r;
}

uint32_t distance_step(const PaletteLightRule& rule, float distance_m) {
  const float d = std::max(distance_m, 1e-4f);
  const float step = rule.inverse ? rule.scale / d : rule.scale * d;
  return static_cast<uint32_t>(std::min(step, static_cast<float>(rule.steps - 1)));
}

uint8_t light_row(const PaletteLightRule& rule, uint32_t light, float distance_m) {
  const size_t at =
      size_t{std::min(light, rule.lights - 1)} * rule.steps + distance_step(rule, distance_m);
  return at < rule.rows.size() ? rule.rows[at] : uint8_t{0};
}

uint8_t lit_number(std::span<const uint8_t> table, uint32_t row, uint8_t number) {
  const size_t at = size_t{row} * 256 + number;
  return at < table.size() ? table[at] : number;
}

}  // namespace ge::render
