// The light of a field leaned on its lamps (living_lean.hpp).
//
// ge:summary A field's soft light handed to its lamps, corner by corner, brightness and hue kept
// ge:keywords bsp brush living-light lean_on_lamps soft-light lamp-share shadow-contrast gain rest
// ge:skill brush render
// ge:test tests/brush_living_test.cpp
#include "brush/living_lean.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace ge::brush {

void lean_on_lamps(relight::Field& field, const bake::Scene& scene, double share) {
  if (share <= 0) return;
  constexpr size_t kSide = relight::kRestPoints, kRest = kSide * kSide;
  using Colour = std::array<double, 3>;
  std::vector<Colour> of_lamp(scene.lights.size());
  for (size_t i = 0; i < of_lamp.size(); ++i) {
    const bake::Light l = relight::field_lamp(field, scene.lights, i);
    of_lamp[i] = {double{l.colour[0]}, double{l.colour[1]}, double{l.colour[2]}};
  }
  // What the lamps and the soft light give at each corner, over the tiles that meet there.
  std::vector<Colour> lamps(field.nodes.size(), Colour{}), rest = lamps;
  for (size_t t = 0; t < field.tiles.size(); ++t) {
    const relight::Tile& tile = field.tiles[t];
    const double gain = (double{tile.gain[0]} + tile.gain[1] + tile.gain[2] + tile.gain[3]) / 4;
    for (size_t c = 0; c < 3; ++c) {
      double d = 0, r = 0;
      for (size_t s = 0; s < tile.named; ++s)
        d += of_lamp[tile.lamps[s]][c] * double{tile.share[s]} * gain;
      for (size_t k = 0; k < kRest; ++k) r += double{field.rest[(t * kRest + k) * 3 + c]} / kRest;
      for (const uint32_t n : tile.node) {
        lamps[n][c] += d;
        rest[n][c] += r;
      }
    }
  }
  // How much brighter the lamps get: never more than the soft light can give of any one colour, so
  // the spot keeps its hue, and never twice as bright, however little a lamp gives there.
  std::vector<double> more(field.nodes.size(), 0);
  for (size_t n = 0; n < more.size(); ++n) {
    double least = 1e9;
    for (size_t c = 0; c < 3; ++c)
      if (lamps[n][c] > 1e-9) least = std::min(least, rest[n][c] / lamps[n][c]);
    if (least < 1e9) more[n] = share * least / (1 + least);
    for (size_t c = 0; c < 3; ++c)  // from here the share of the soft light given away
      rest[n][c] = rest[n][c] > 1e-9 ? std::min(more[n] * lamps[n][c] / rest[n][c], 1.0) : 0;
  }
  for (size_t t = 0; t < field.tiles.size(); ++t) {
    relight::Tile& tile = field.tiles[t];
    for (size_t c = 0; c < 4; ++c) tile.gain[c] *= static_cast<float>(1 + more[tile.node[c]]);
    for (size_t k = 0; k < kRest; ++k) {
      const size_t row = k / kSide;
      const double x = double(k % kSide) / (kSide - 1), y = double(row) / (kSide - 1);
      const double at[4] = {(1 - x) * (1 - y), x * (1 - y), (1 - x) * y, x * y};
      for (size_t c = 0; c < 3; ++c) {
        double given = 0;
        for (size_t n = 0; n < 4; ++n) given += rest[tile.node[n]][c] * at[n];
        field.rest[(t * kRest + k) * 3 + c] *= static_cast<float>(1 - given);
      }
    }
  }
}

}  // namespace ge::brush
