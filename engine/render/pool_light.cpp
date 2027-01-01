// ge:summary Defines show_pool: a pool's irradiance as the walls beside it show theirs, packed
// ge:keywords pool-light show_pool relight_eye rgb9e5 pack
// ge:skill render water
// ge:test tests/render_pool_light_test.cpp
#include "render/pool_light.hpp"

#include <algorithm>

#include "relight/store.hpp"

namespace ge::render {

PoolGpu show_pool(const relight::PoolLight& pool, std::span<const float> light, float bright,
                  float dark) {
  constexpr float kDusk = 0.06f;  // wgsl/relight.wgsl's kRelightDusk
  PoolGpu out;
  const size_t points = std::min(pool.points.size(), light.size() / 3);
  if (points == 0 || points != pool.points.size()) return out;
  out.info[0] = static_cast<float>(pool.nx);
  out.info[1] = static_cast<float>(pool.nz);
  out.info[2] = 1;
  for (size_t i = 0; i < points; i++) {
    const float* e = &light[i * 3];
    const float seen = (0.2126f * e[0] + 0.7152f * e[1] + 0.0722f * e[2]) * bright;
    const float gain = bright * (1 + dark * kDusk / (kDusk + seen));
    const float shown[3] = {e[0] * gain, e[1] * gain, e[2] * gain};
    out.light[i] = relight::pack_light(shown);
    out.info[3] +=
        (0.2126f * shown[0] + 0.7152f * shown[1] + 0.0722f * shown[2]) / static_cast<float>(points);
  }
  return out;
}

}  // namespace ge::render
