// A drawer that only repeats texels (`EnhanceOptions::draw`), for the tests of what is done with a
// picture once it is drawn large: the grower reads every picture with its network, seconds of a
// debug build each.
//
// ge:summary A quick stand-in for the texture grower in the enhancer's tests: texels repeated
// ge:keywords test classicenhance drawer stand-in quick grower nearest map-set
// ge:skill classicenhance testing
#pragma once

#include <cstdint>
#include <vector>

#include "assets/image.hpp"
#include "blueprint/picture.hpp"

namespace ge::test {

inline blueprint::MapSet quick_drawer(const assets::Image& rgba,
                                      const blueprint::PictureOptions& how,
                                      const std::vector<uint8_t>& glow) {
  const int k = how.grow.scale;
  blueprint::MapSet m;
  m.w = rgba.width * k, m.h = rgba.height * k;
  const auto put = [](std::vector<uint8_t>& map, int r, int g, int b, int a) {
    for (const int v : {r, g, b, a}) map.push_back(uint8_t(v));
  };
  for (int y = 0; y < m.h; y++) {
    for (int x = 0; x < m.w; x++) {
      const size_t from = size_t(y / k) * size_t(rgba.width) + size_t(x / k);
      const uint8_t* p = &rgba.rgba[from * 4];
      put(m.colour, p[0], p[1], p[2], how.cut ? p[3] : 255);
      put(m.normal, 128, 128, 255, 255);
      put(m.orm, 255, 200, 0, 255);
      put(m.height, 128, 128, 128, 255);
      if (glow.empty()) continue;
      const bool lit = glow[from] > 127;
      put(m.glow, lit ? p[0] : 0, lit ? p[1] : 0, lit ? p[2] : 0, 255);
    }
  }
  return m;
}

}  // namespace ge::test
