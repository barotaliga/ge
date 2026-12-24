// The hashed lattice the morph pass's CPU twins share: wgsl/warp.wgsl's `warp_hash` and
// `warp_noise`.
//
// ge:summary The morph pass's noise on the CPU: a hashed lattice, value noise, smooth steps
// ge:keywords render morph value-noise lattice cell_hash clamp01 smooth01 cpu-twin
// ge:skill render
// ge:test tests/render_morph_test.cpp
#pragma once

#include <cmath>
#include <cstdint>

namespace ge::render::morph_noise {

// wgsl/warp.wgsl's `warp_hash` and `warp_noise`: a lattice of hashed values, blended smoothly.
inline float cell_hash(int32_t x, int32_t y, int32_t z) {
  uint32_t h = static_cast<uint32_t>(x) * 0x8da6b343u ^ static_cast<uint32_t>(y) * 0xd8163841u ^
               static_cast<uint32_t>(z) * 0xcb1ab31fu;
  h ^= h >> 16;
  h *= 0x7feb352du;
  h ^= h >> 15;
  h *= 0x846ca68bu;
  h ^= h >> 16;
  return static_cast<float>(h >> 8) / 16777216.0f;
}

inline float value_noise(float x, float y, float z) {
  const float fx = std::floor(x), fy = std::floor(y), fz = std::floor(z);
  const int32_t ix = static_cast<int32_t>(fx), iy = static_cast<int32_t>(fy),
                iz = static_cast<int32_t>(fz);
  const float ux = x - fx, uy = y - fy, uz = z - fz;
  const float sx = ux * ux * (3 - 2 * ux), sy = uy * uy * (3 - 2 * uy), sz = uz * uz * (3 - 2 * uz);
  auto lerp = [](float a, float b, float t) { return a + (b - a) * t; };
  float face[2];
  for (int k = 0; k < 2; ++k) {
    const float a = lerp(cell_hash(ix, iy, iz + k), cell_hash(ix + 1, iy, iz + k), sx);
    const float b = lerp(cell_hash(ix, iy + 1, iz + k), cell_hash(ix + 1, iy + 1, iz + k), sx);
    face[k] = lerp(a, b, sy);
  }
  return lerp(face[0], face[1], sz);
}

inline float clamp01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }

inline float smooth01(float lo, float hi, float v) {
  const float t = clamp01((v - lo) / (hi - lo));
  return t * t * (3 - 2 * t);
}

}  // namespace ge::render::morph_noise
