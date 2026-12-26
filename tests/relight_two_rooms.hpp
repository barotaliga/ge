// Two rooms side by side and the doorway between them: what the closed-door tests light.
//
// ge:summary Test scene: two rooms, a doorway between, a lamp in one, the doorway walled up or not
// ge:keywords test relight two-rooms doorway door scene fixture
// ge:skill render testing
#pragma once

#include <cstdint>
#include <vector>

#include "bake/scene.hpp"

namespace ge::test {

// The doorway's box: x is through it.
inline constexpr bake::DoorBox kDoorway = {{-0.15f, 0, -0.6f}, {0.15f, 2.2f, 0.6f}};

// Rooms of 4 x 3 x 4 m at either side of x = 0, the lamp in the one at -x. `walled`: the doorway
// holds a black block of its own size, which is what a shut door is to the light.
inline bake::Scene two_rooms(bool walled) {
  bake::Scene s;
  s.materials.push_back({{0.3f, 0.3f, 0.3f}, {0, 0, 0}, false});
  s.materials.push_back({{0, 0, 0}, {0, 0, 0}, false});
  const auto quad = [&](std::vector<float> p, std::vector<float> a, std::vector<float> c,
                        uint32_t m) {
    const auto at = static_cast<uint32_t>(s.positions.size() / 3);
    const float shares[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
    for (const auto& w : shares)
      for (size_t k = 0; k < 3; k++) s.positions.push_back(p[k] + a[k] * w[0] + c[k] * w[1]);
    for (const uint32_t i : {0u, 1u, 2u, 0u, 2u, 3u}) s.indices.push_back(at + i);
    s.tri_material.insert(s.tri_material.end(), 2, m);
    s.tri_chart.insert(s.tri_chart.end(), 2, bake::kNoChart);
  };
  // A block's six faces, turned out or in.
  const auto block = [&](const float(&l)[3], const float(&h)[3], bool in, uint32_t m) {
    for (size_t k = 0; k < 3; k++) {
      const size_t i = (k + 1) % 3, j = (k + 2) % 3;
      std::vector<float> a(3, 0.0f), c(3, 0.0f);
      a[i] = h[i] - l[i];
      c[j] = h[j] - l[j];
      std::vector<float> low(l, l + 3), high(l, l + 3);
      high[k] = h[k];
      in ? quad(low, a, c, m) : quad(low, c, a, m);
      in ? quad(high, c, a, m) : quad(high, a, c, m);
    }
  };
  const bake::DoorBox& d = kDoorway;
  block({-4, 0, -2}, {4, 3, 2}, true, 0);
  block({d.low[0], 0, -2}, {d.high[0], 3, d.low[2]}, false, 0);
  block({d.low[0], 0, d.high[2]}, {d.high[0], 3, 2}, false, 0);
  block({d.low[0], d.high[1], d.low[2]}, {d.high[0], 3, d.high[2]}, false, 0);
  if (walled) block(d.low, d.high, false, 1);
  bake::Light l;
  l.pos[0] = -2.2;
  l.pos[1] = 2.3;
  l.pos[2] = 0.3;
  l.colour[0] = 6;
  l.colour[1] = 5;
  l.colour[2] = 4;
  l.radius = 0.1;
  l.core = 0.3;
  l.reach = 15;
  s.lights.push_back(l);
  return s;
}

}  // namespace ge::test
