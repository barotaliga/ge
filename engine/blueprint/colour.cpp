// The colour conversions (colour.hpp).
//
// ge:summary The colour conversions' definitions: the sRGB table, OKLab both ways
// ge:keywords srgb linear oklab conversion table blueprint
// ge:skill textures
// ge:test tests/blueprint_grow_test.cpp
#include "blueprint/colour.hpp"

#include <algorithm>

#include "core/libm/libm.hpp"

namespace ge::blueprint {
namespace {

// An sRGB value to linear light, both 0..1.
float decoded(double c) {
  return static_cast<float>(c <= 0.04045 ? c / 12.92 : core::libm::pow((c + 0.055) / 1.055, 2.4));
}

template <size_t kCount>
std::array<float, kCount> table_from(double offset) {
  std::array<float, kCount> t{};
  for (size_t i = 0; i < kCount; ++i) t[i] = decoded((static_cast<double>(i) + offset) / 255.0);
  return t;
}
const std::array<float, 256> kLinear = table_from<256>(0);
// The linear value halfway to each next sRGB step, so encoding is a search and never a pow.
const std::array<float, 255> kSteps = table_from<255>(0.5);

float cube_root(float x) {
  return static_cast<float>(core::libm::cbrt(static_cast<double>(std::max(x, 0.0f))));
}

}  // namespace

float to_linear(uint8_t srgb) { return kLinear[srgb]; }

uint8_t to_srgb(float linear) {
  return static_cast<uint8_t>(std::upper_bound(kSteps.begin(), kSteps.end(), linear) -
                              kSteps.begin());
}

Lab lab_of(Rgb c) {
  const float l = cube_root(0.4122214708f * c.r + 0.5363325363f * c.g + 0.0514459929f * c.b);
  const float m = cube_root(0.2119034982f * c.r + 0.6806995451f * c.g + 0.1073969566f * c.b);
  const float s = cube_root(0.0883024619f * c.r + 0.2817188376f * c.g + 0.6299787005f * c.b);
  return {0.2104542553f * l + 0.7936177850f * m - 0.0040720468f * s,
          1.9779984951f * l - 2.4285922050f * m + 0.4505937099f * s,
          0.0259040371f * l + 0.7827717662f * m - 0.8086757660f * s};
}

Rgb rgb_of(Lab c) {
  const float l = c.l + 0.3963377774f * c.a + 0.2158037573f * c.b;
  const float m = c.l - 0.1055613458f * c.a - 0.0638541728f * c.b;
  const float s = c.l - 0.0894841775f * c.a - 1.2914855480f * c.b;
  const float l3 = l * l * l, m3 = m * m * m, s3 = s * s * s;
  return {std::max(0.0f, 4.0767416621f * l3 - 3.3077115913f * m3 + 0.2309699292f * s3),
          std::max(0.0f, -1.2684380046f * l3 + 2.6097574011f * m3 - 0.3413193965f * s3),
          std::max(0.0f, -0.0041960863f * l3 - 0.7034186147f * m3 + 1.7076147010f * s3)};
}

}  // namespace ge::blueprint
