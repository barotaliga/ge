// Pixels in, maps out (maps.hpp).
//
// ge:summary Reads RGBA8 into OKLab planes and packs a grown texture's maps as RGBA8
// ge:keywords maps rgba8 pack albedo normal orm height digest blueprint
// ge:skill textures
// ge:test tests/blueprint_grow_test.cpp
#include "blueprint/maps.hpp"

#include <cmath>

namespace ge::blueprint {
namespace {

uint8_t byte_of(float x) { return static_cast<uint8_t>(std::lround(255.0f * clamp01(x))); }

void put(std::vector<uint8_t>& map, size_t pixel, uint8_t r, uint8_t g, uint8_t b) {
  uint8_t* q = &map[4 * pixel];
  q[0] = r, q[1] = g, q[2] = b, q[3] = 255;
}

}  // namespace

LabPlanes planes_of(const std::vector<uint8_t>& rgba, int w, int h) {
  LabPlanes p(w, h);
  for (size_t i = 0; i < p.l.v.size(); ++i)
    p.set(i,
          lab_of({to_linear(rgba[4 * i]), to_linear(rgba[4 * i + 1]), to_linear(rgba[4 * i + 2])}));
  return p;
}

MapSet pack(const Grown& g) {
  MapSet m;
  m.w = g.w;
  m.h = g.h;
  const size_t count = g.height.v.size();
  for (std::vector<uint8_t>* map : {&m.colour, &m.normal, &m.orm, &m.height})
    map->resize(4 * count);
  // A stray peak would squeeze all the rest into a few greys, so the last hundredth is clipped.
  m.low = quantile(g.height, 0.01f);
  m.high = quantile(g.height, 0.99f);
  const float span = 1.0f / (m.high - m.low + 1e-6f);
  for (size_t i = 0; i < count; ++i) {
    const Rgb c = rgb_of(g.colour.get(i));
    put(m.colour, i, to_srgb(c.r), to_srgb(c.g), to_srgb(c.b));
    const float* n = &g.normal[3 * i];
    put(m.normal, i, byte_of(0.5f + 0.5f * n[0]), byte_of(0.5f - 0.5f * n[1]),
        byte_of(0.5f + 0.5f * n[2]));
    put(m.orm, i, byte_of(g.occlusion.v[i]), byte_of(g.rough.v[i]), byte_of(g.metal.v[i]));
    const uint8_t z = byte_of((g.height.v[i] - m.low) * span);
    put(m.height, i, z, z, z);
  }
  return m;
}

uint64_t map_digest(const std::vector<uint8_t>& map) {
  uint64_t hash = 0xcbf29ce484222325ull;
  for (const uint8_t b : map) hash = (hash ^ b) * 0x100000001b3ull;
  return hash;
}

}  // namespace ge::blueprint
