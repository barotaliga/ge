// The field read back at a point: the shader's sums on the CPU, and a lamp as the field has it.
//
// ge:summary Defines field_light, lamp_fall, field_lamp:
// ge:summary the field's light at a point of a face, as the shader sums it
// ge:keywords relight field_light cpu-twin read bilinear
// ge:skill render testing
// ge:test tests/relight_field_test.cpp
#include <algorithm>
#include <cmath>

#include "relight/field.hpp"
#include "relight/lattice.hpp"

namespace ge::relight {

double lamp_fall(const bake::Light& light, double dist) {
  if (light.kind == bake::LightKind::sun) return 1;
  if (light.reach > 0 && dist >= light.reach) return 0;
  const double near = std::max(light.radius, light.core);
  double fall = 1 / (dist * dist + near * near);
  if (light.reach > 0) {
    const double q = dist / light.reach, w = 1 - q * q * q * q;
    fall *= w * w;
  }
  return fall;
}

double lamp_turn(const bake::Light& light, double off, double dist) {
  if (off <= 0) return 0;
  // wgsl/relight_types.wgsl's relight_glow.
  const double glow = light.kind == bake::LightKind::point
                          ? std::max(light.radius, light.core) * 0.25
                          : (light.kind == bake::LightKind::spot ? light.radius : 0.0);
  return (off + glow) / (dist + glow);
}

void learnt_lamp(const Learnt& learnt, size_t i, bake::Light& l) {
  if (i >= learnt.lamps.size()) return;
  const LearntLamp& lamp = learnt.lamps[i];
  std::copy(lamp.colour.begin(), lamp.colour.end(), l.colour);
  l.core = lamp.core;
  l.reach = lamp.reach;
}

bake::Light field_lamp(const Field& field, std::span<const bake::Light> lights, size_t i) {
  bake::Light l = lights[i];
  if (i < field.fixtures.size()) fit_lamp(field.fixtures[i], l);
  learnt_lamp(field.learnt, i, l);
  return l;
}

void field_light(const Field& field, const bake::Scene& scene, uint32_t tri, const double p[3],
                 const float* levels, float out[3]) {
  out[0] = out[1] = out[2] = 0;
  const uint32_t sheet = field.tri_sheet[tri];
  if (sheet == kNone) return;
  double at[2];
  const uint32_t t = tile_under(field, sheet, p, at);
  if (t == kNone) return;
  const Tile& tile = field.tiles[t];
  const Sheet& sh = field.sheets[sheet];
  // Four neighbours of a grid of `side` points and their weights.
  auto around = [&](int side, size_t which[4], double weight[4]) {
    const double x = at[0] / kCells * (side - 1), y = at[1] / kCells * (side - 1);
    const int i = std::min(static_cast<int>(x), side - 2),
              j = std::min(static_cast<int>(y), side - 2);
    const double fx = x - i, fy = y - j;
    for (int c = 0; c < 4; c++) {
      which[c] = size_t(j + (c >> 1)) * size_t(side) + size_t(i + (c & 1));
      weight[c] = ((c & 1) != 0 ? fx : 1 - fx) * ((c >> 1) != 0 ? fy : 1 - fy);
    }
  };
  size_t w[4];
  double a[4];
  around(2, w, a);
  double gain = 0, sum[3] = {0, 0, 0};
  for (int c = 0; c < 4; c++) gain += tile.gain[w[c]] * a[c];
  around(kRestPoints, w, a);
  for (int c = 0; c < 4; c++)
    for (int k = 0; k < 3; k++)
      sum[k] +=
          field.rest[(size_t{t} * kRestPoints * kRestPoints + w[c]) * 3 + static_cast<size_t>(k)] *
          a[c];
  around(kPoints, w, a);
  for (int s = 0; s < tile.named; s++) {
    const bake::Light l = field_lamp(field, scene.lights, tile.lamps[s]);
    double seen = 1;
    if (s < tile.partial) {
      seen = 0;
      const uint8_t* page =
          &field.pages[size_t{tile.page[s / kPageLamps]} * kPoints * kPoints * kPageLamps];
      for (int c = 0; c < 4; c++)
        seen += page[w[c] * kPageLamps + static_cast<size_t>(s % kPageLamps)] / 255.0 * a[c];
    }
    double to[3], d2 = 0, cosn = 0;
    for (int k = 0; k < 3; k++) {
      to[k] = l.kind == bake::LightKind::sun ? -l.dir[k] : l.pos[k] - p[k];
      d2 += to[k] * to[k];
      cosn += to[k] * sh.n[k];
    }
    const double dist = std::sqrt(d2);
    if (dist < 1e-6 || cosn <= 0) continue;
    double fall = lamp_fall(l, dist) * lamp_turn(l, cosn, dist);
    if (l.kind == bake::LightKind::spot) {
      const double c = -(to[0] * l.dir[0] + to[1] * l.dir[1] + to[2] * l.dir[2]) / dist;
      const double q = std::clamp((c - l.cone_cos[1]) / (l.cone_cos[0] - l.cone_cos[1]), 0.0, 1.0);
      fall *= q * q * (3 - 2 * q);
    }
    const double level = levels != nullptr ? levels[tile.lamps[s]] : 1.0;
    for (int k = 0; k < 3; k++) sum[k] += l.colour[k] * fall * seen * level * gain;
  }
  for (int k = 0; k < 3; k++) out[k] = static_cast<float>(sum[k]);
}

}  // namespace ge::relight
