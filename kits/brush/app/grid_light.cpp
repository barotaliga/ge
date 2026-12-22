// The light grid read at a place and an entity's light from it (grid_light.hpp).
//
// ge:summary Reads a 46 map's light grid at a place and lights an entity's vertices from it
// ge:keywords light-grid grid_light entity_light lit_colour diffuse-light ambient directed q3
// ge:skill brush render
// ge:test tests/brush_grid_light_test.cpp
#include "brush/app/grid_light.hpp"

#include <cmath>

namespace ge::brush::app {

namespace {

constexpr int kQuarter = 256;        // a quarter turn in the wave table's steps
constexpr float kNoGridLight = 150;  // both lights where a map stores none
constexpr float kLeastLight = 32;    // added all round to everything
constexpr float kLightAtReach = 16;  // a moving light's one-sided light at its own radius
constexpr float kNearestLight = 16;  // a moving light is never counted nearer than this
constexpr int kPointBytes = 8;

float length_of(const float v[3]) {
  return float(std::sqrt(double(v[0] * v[0] + v[1] * v[1] + v[2] * v[2])));
}

// `v` at unit length into `out`; a vector of no length stays none.
void unit_into(const float v[3], float out[3]) {
  const float length = length_of(v);
  const float shrink = length != 0 ? 1 / length : 0.0f;
  for (int k = 0; k < 3; ++k) out[k] = v[k] * shrink;
}

// The way a point's one-sided light comes from, off its two angle bytes.
void way_of(uint8_t round, uint8_t from_pole, float out[3]) {
  const int about = int(round) * 4, tip = int(from_pole) * 4;
  out[0] = sine_step(about + kQuarter) * sine_step(tip);
  out[1] = sine_step(about) * sine_step(tip);
  out[2] = sine_step(tip + kQuarter);
}

}  // namespace

bool grid_light(const LightGrid& grid, const MaterialLook& look, const float at[3],
                GridLight* out) {
  *out = GridLight{};
  if (grid.points.empty()) return false;
  // The cell the place lies in and how far across it, each way.
  int cell[3];
  float across[3];
  for (int k = 0; k < 3; ++k) {
    const float in_cells = (at[k] - grid.origin[k]) * (1.0f / grid.cell[k]);
    cell[k] = int(std::floor(double(in_cells)));
    across[k] = in_cells - float(cell[k]);
    const int last = grid.count[k] - 1;
    cell[k] = cell[k] < 0 ? 0 : cell[k] >= last ? last : cell[k];
  }
  const size_t stride[3] = {size_t(kPointBytes), size_t(kPointBytes) * size_t(grid.count[0]),
                            size_t(kPointBytes) * size_t(grid.count[0]) * size_t(grid.count[1])};
  const size_t base =
      size_t(cell[0]) * stride[0] + size_t(cell[1]) * stride[1] + size_t(cell[2]) * stride[2];
  float weighed = 0;
  float way[3] = {};
  for (int corner = 0; corner < 8; ++corner) {
    float weight = 1.0f;
    size_t point = base;
    for (int k = 0; k < 3; ++k) {
      const bool far_side = (corner >> k & 1) != 0;
      weight *= far_side ? across[k] : 1.0f - across[k];
      if (far_side) point += stride[k];
    }
    // The far side of the last layer runs on into the next row of points; past the last
    // point there is nothing.
    if (point + kPointBytes > grid.points.size()) continue;
    const uint8_t* stored = &grid.points[point];
    if (stored[0] + stored[1] + stored[2] == 0) continue;  // in a wall
    uint8_t all_round[3], one_side[3];
    lift_light(stored, look.light_bits, all_round);
    lift_light(stored + 3, look.light_bits, one_side);
    weighed += weight;
    float from[3];
    way_of(stored[7], stored[6], from);
    for (int k = 0; k < 3; ++k) {
      out->ambient[k] += weight * float(all_round[k]);
      out->directed[k] += weight * float(one_side[k]);
      way[k] = way[k] + from[k] * weight;
    }
  }
  if (weighed > 0 && double(weighed) < 0.99) {
    const float up = 1.0f / weighed;
    for (int k = 0; k < 3; ++k) {
      out->ambient[k] *= up;
      out->directed[k] *= up;
    }
  }
  for (int k = 0; k < 3; ++k) {  // what each kind of light counts (MaterialLook)
    out->ambient[k] *= look.ambient_scale;
    out->directed[k] *= look.directed_scale;
  }
  unit_into(way, out->toward);
  return true;
}

EntityLight entity_light(const LightGrid& grid, const MaterialLook& look, const float at[3],
                         const float axis[3][3], std::span<const MovingLight> lights,
                         float least_light) {
  EntityLight light;
  GridLight here;
  if (!grid_light(grid, look, at, &here)) {
    for (int k = 0; k < 3; ++k)
      here.ambient[k] = here.directed[k] = look.light_scale * kNoGridLight;
    const float sky[3] = {0.45f, 0.3f, 0.9f};
    unit_into(sky, here.toward);
  }
  const auto white = float(int(255.0f * look.light_scale));
  const float least = look.light_scale * kLeastLight * least_light;
  for (int k = 0; k < 3; ++k) {
    const float lifted = here.ambient[k] + least;
    light.ambient[k] = lifted > white ? white : lifted;
    light.ambient_bytes[k] = uint8_t(int(light.ambient[k]));
    light.directed[k] = here.directed[k];
  }
  // The way the light comes from, as long as the light is strong, then at unit length again and
  // in the entity's own axes.
  const float strength = length_of(light.directed);
  float way[3], unit[3];
  for (int k = 0; k < 3; ++k) way[k] = here.toward[k] * strength;
  // Each moving light then adds to the one-sided light by the square of how near it is, and
  // pulls the way the light comes from toward itself as hard.
  for (const MovingLight& moving : lights) {
    if (moving.darkens || !(moving.radius > 0)) continue;
    float to[3], from[3];
    for (int k = 0; k < 3; ++k) to[k] = moving.origin[k] - at[k];
    const float apart = length_of(to);
    unit_into(to, from);
    const float reach = apart < kNearestLight ? kNearestLight : apart;
    const float gain = kLightAtReach * (moving.radius * moving.radius) / (reach * reach);
    for (int k = 0; k < 3; ++k) {
      light.directed[k] += gain * moving.colour[k];
      way[k] += gain * from[k];
    }
  }
  unit_into(way, unit);
  for (int k = 0; k < 3; ++k) {
    light.toward[k] = unit[0] * axis[k][0] + unit[1] * axis[k][1] + unit[2] * axis[k][2];
  }
  if (look.grey_light) {  // r_colored_lights 0: the grid's light and the moving lights' grey
    grey_light(light.ambient);
    grey_light(light.directed);
    for (int k = 0; k < 3; ++k) light.ambient_bytes[k] = uint8_t(int(light.ambient[k]));
  }
  return light;
}

void lit_colour(const EntityLight& light, const float direction[3], uint8_t rgba[4]) {
  const float facing = direction[0] * light.toward[0] + direction[1] * light.toward[1] +
                       direction[2] * light.toward[2];
  for (int k = 0; k < 3; ++k) {
    if (facing <= 0) {
      rgba[k] = light.ambient_bytes[k];
      continue;
    }
    const int level = int(light.ambient[k] + facing * light.directed[k]);
    rgba[k] = uint8_t(level > 255 ? 255 : level);
  }
  rgba[3] = 255;
}

}  // namespace ge::brush::app
