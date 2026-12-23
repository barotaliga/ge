// ge:summary The inside of a body as a picture: muscle, fat, bone, guts and a machine's works
// ge:keywords ragdoll flesh texture gore bone muscle fat guts stump noise picture
// ge:skill assets
// ge:test tests/ragdoll_carve_test.cpp
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

#include "core/libm/libm.hpp"
#include "ragdoll/carve.hpp"

namespace ge::ragdoll {

namespace {

using Colour = std::array<double, 3>;

double lattice(int32_t x, int32_t y, uint32_t seed) {
  uint32_t h =
      static_cast<uint32_t>(x) * 0x9E3779B1u ^ static_cast<uint32_t>(y) * 0x85EBCA6Bu ^ seed;
  h = (h ^ (h >> 15)) * 0x2C1B3C6Du;
  h = (h ^ (h >> 13)) * 0x297A2D39u;
  return static_cast<double>((h ^ (h >> 16)) & 0xFFFFu) / 65535.0;
}

// Smooth noise 0..1 that meets itself after `wrap` cells across.
double noise(double x, double y, int32_t wrap, uint32_t seed) {
  const auto xi = static_cast<int32_t>(std::floor(x)), yi = static_cast<int32_t>(std::floor(y));
  const double fx = x - xi, fy = y - yi;
  const double sx = fx * fx * (3 - 2 * fx), sy = fy * fy * (3 - 2 * fy);
  const auto at = [&](int32_t i, int32_t k) {
    return lattice(((i % wrap) + wrap) % wrap, k, seed);
  };
  const double a = at(xi, yi) + (at(xi + 1, yi) - at(xi, yi)) * sx;
  const double b = at(xi, yi + 1) + (at(xi + 1, yi + 1) - at(xi, yi + 1)) * sx;
  return a + (b - a) * sy;
}

Colour mix(const Colour& a, const Colour& b, double t) {
  t = std::clamp(t, 0.0, 1.0);
  return {a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, a[2] + (b[2] - a[2]) * t};
}
double ramp(double lo, double hi, double x) { return std::clamp((x - lo) / (hi - lo), 0.0, 1.0); }

constexpr Colour kBlood{52, 5, 4}, kMeat{106, 18, 15}, kPale{142, 48, 40}, kFat{172, 118, 80};
constexpr Colour kBone{222, 205, 170}, kMarrow{96, 14, 12}, kSkin{58, 8, 7};
constexpr Colour kGut{152, 74, 64}, kGutDark{62, 12, 15};
constexpr Colour kSteel{66, 66, 70}, kDark{14, 13, 14}, kCopper{150, 84, 40}, kOil{26, 14, 10};

// `u` round the stump and `d` from the bone's middle to the skin, both 0..1.
Colour bone_of(double u, double d, uint32_t seed) {
  const double spot = noise(u * 24, d * 60, 24, seed + 1);
  if (d < 0.11) return mix(kMarrow, kBlood, spot);
  const Colour bone = mix(kBone, kPale, 0.55 * ramp(0.55, 0.95, spot));
  return mix(bone, kBlood,
             0.85 * ramp(0.2, 0.33, d) + 0.35 * ramp(0.5, 1, noise(u * 7, d * 20, 7, seed + 2)));
}

Colour flesh_of(double u, double d, uint32_t seed) {
  if (d < 0.33) return bone_of(u, d, seed);
  // Muscle in bundles, their sheaths pale between them, dark where blood stands.
  const double bend = noise(u * 5, d * 4, 5, seed + 3);
  const double bundle = noise(u * 18 + bend * 1.5, d * 5, 18, seed + 4);
  const double strand = noise(u * 72, d * 9, 72, seed + 5);
  const double pool = noise(u * 6, d * 6, 6, seed + 6);
  Colour c = mix(kMeat, kBlood, 0.9 * ramp(0.45, 0.8, pool));
  c = mix(c, kPale, 0.7 * ramp(0.62, 0.9, bundle) + 0.25 * (strand - 0.5));
  const double edge = 0.86 + 0.07 * (noise(u * 14, 3, 14, seed + 7) - 0.5);
  const double lumps = noise(u * 40, d * 30, 40, seed + 8);
  c = mix(c, mix(kFat, kMeat, 0.55 * lumps + 0.25 * ramp(0.4, 0.8, pool)),
          ramp(edge, edge + 0.03, d));
  return mix(c, kSkin, ramp(0.925, 0.95, d));
}

Colour guts_of(double u, double d, uint32_t seed) {
  if (d < 0.33) return bone_of(u, d, seed + 20);
  if (d > 0.78) return flesh_of(u, d, seed + 21);
  // Coils: bright along their backs, dark in the folds between them.
  const double w = noise(u * 6, d * 6, 6, seed + 22) * 6 + noise(u * 12, d * 12, 12, seed + 23) * 2;
  const double coil = 0.5 + 0.5 * core::libm::sin(w * 6.0);
  Colour c = mix(kGutDark, kGut, ramp(0.15, 0.85, coil));
  c = mix(c, kFat, 0.35 * ramp(0.93, 1, coil));
  return mix(c, kBlood, 0.8 * ramp(0.5, 0.8, noise(u * 8, d * 7, 8, seed + 24)));
}

Colour works_of(double u, double d, uint32_t seed) {
  const double grain = noise(u * 48, d * 48, 48, seed + 30);
  if (d > 0.86) return mix(kSteel, kOil, 0.6 * grain);
  if (d < 0.33) return mix(kSteel, kDark, 0.5 * grain + 0.6 * ramp(0.2, 0.33, d));
  // Cable ends in the dark.
  const double cx = u * 14, cy = (d - 0.33) * 7;
  const double fx = cx - std::floor(cx) - 0.5, fy = cy - std::floor(cy) - 0.5;
  const double r = std::sqrt(fx * fx + fy * fy);
  const double kind = lattice(static_cast<int32_t>(cx) % 14, static_cast<int32_t>(cy), seed + 31);
  if (kind < 0.45) return mix(kDark, kOil, grain);
  const Colour core = kind > 0.75 ? kCopper : Colour{120, 24, 18};
  return mix(mix(core, kSteel, 0.3 * grain), kDark, ramp(0.24, 0.36, r));
}

}  // namespace

std::vector<uint8_t> flesh_texture(uint32_t seed) {
  const auto size = static_cast<size_t>(kFleshSize);
  std::vector<uint8_t> px(size * size * 4);
  for (size_t y = 0; y < size; ++y)
    for (size_t x = 0; x < size; ++x) {
      const double u = (static_cast<double>(x) + 0.5) / static_cast<double>(size);
      const double v = (static_cast<double>(y) + 0.5) / static_cast<double>(size) * 3;
      const double d = std::clamp((v - std::floor(v) - 0.02) / 0.96, 0.0, 1.0);
      const Colour c = v < 1   ? flesh_of(u, d, seed)
                       : v < 2 ? guts_of(u, d, seed)
                               : works_of(u, d, seed);
      for (size_t k = 0; k < 3; ++k)
        px[(y * size + x) * 4 + k] = static_cast<uint8_t>(std::clamp(c[k], 0.0, 255.0));
      px[(y * size + x) * 4 + 3] = 255;
    }
  return px;
}

}  // namespace ge::ragdoll
