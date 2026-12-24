// The threads of light in a portal's water: one small repeating volume, worked out at load.
//
// ge:summary The repeating volume of threads, clouds and motes in a teleporter's water
// ge:keywords render portal teleporter water threads motes volume tile-noise ridged portal_threads
// ge:skill render
// ge:test tests/render_portal_water_test.cpp
#include <algorithm>
#include <cmath>

#include "render/portal_water.hpp"

namespace ge::render {

namespace {

uint32_t scrambled(uint32_t x, uint32_t y, uint32_t z, uint32_t seed) {
  uint32_t h = x * 374761393u + y * 668265263u + z * 2147483647u + seed * 3266489917u;
  h = (h ^ (h >> 15)) * 2246822519u;
  h = (h ^ (h >> 13)) * 3266489917u;
  return h ^ (h >> 16);
}

float unit(uint32_t h) { return static_cast<float>(h & 0xffffffu) / 16777216.0f; }

// Gradient noise that repeats every `period` cells, about -0.7..0.7.
float gradient_noise(float x, float y, float z, uint32_t period, uint32_t seed) {
  const float at[3] = {x, y, z};
  uint32_t low[3];
  float part[3], ease[3];
  for (int k = 0; k < 3; ++k) {
    const float f = std::floor(at[k]);
    low[k] = static_cast<uint32_t>(f) % period;
    part[k] = at[k] - f;
    ease[k] = part[k] * part[k] * part[k] * (part[k] * (part[k] * 6 - 15) + 10);
  }
  float sum = 0;
  for (uint32_t c = 0; c < 8; ++c) {
    const uint32_t step[3] = {c & 1, (c >> 1) & 1, c >> 2};
    const uint32_t h = scrambled((low[0] + step[0]) % period, (low[1] + step[1]) % period,
                                 (low[2] + step[2]) % period, seed);
    float weight = 1, along = 0;
    for (int k = 0; k < 3; ++k) {
      const float s = static_cast<float>(step[k]);
      weight *= step[k] ? ease[k] : 1 - ease[k];
      along += (static_cast<float>((h >> (10 * k)) & 1023u) / 511.5f - 1) * (part[k] - s);
    }
    sum += weight * along;
  }
  return sum;
}

float ridge(float n, float thin) { return std::max(1 - std::fabs(n) * thin, 0.0f); }

// How near the nearest of the motes, one in each of `period`^3 cells, is: 1 at its middle.
float motes(float x, float y, float z, uint32_t period, uint32_t seed) {
  const int cell[3] = {static_cast<int>(std::floor(x)), static_cast<int>(std::floor(y)),
                       static_cast<int>(std::floor(z))};
  const float at[3] = {x, y, z};
  float best = 0;
  for (int i = 0; i < 27; ++i) {
    const int step[3] = {i % 3 - 1, i / 3 % 3 - 1, i / 9 - 1};
    uint32_t c[3];
    for (int k = 0; k < 3; ++k)
      c[k] = static_cast<uint32_t>(cell[k] + step[k] + static_cast<int>(period)) % period;
    float d2 = 0;
    for (uint32_t k = 0; k < 3; ++k) {
      const float o = 0.15f + 0.7f * unit(scrambled(c[0], c[1], c[2], seed + k));
      const float d = static_cast<float>(cell[k] + step[k]) + o - at[k];
      d2 += d * d;
    }
    const float size = 0.10f + 0.16f * unit(scrambled(c[0], c[1], c[2], seed + 7));
    best = std::max(best, 1 - std::sqrt(d2) / size);
  }
  return best;
}

uint8_t byte_of(float v) {
  return static_cast<uint8_t>(std::lround(std::clamp(v, 0.0f, 1.0f) * 255));
}

}  // namespace

std::vector<uint8_t> portal_threads(uint32_t side) {
  std::vector<uint8_t> out(size_t{4} * side * side * side);
  size_t i = 0;
  const auto at = [side](uint32_t k) {
    return (static_cast<float>(k) + 0.5f) / static_cast<float>(side);
  };
  for (uint32_t z = 0; z < side; ++z)
    for (uint32_t y = 0; y < side; ++y)
      for (uint32_t x = 0; x < side; ++x) {
        const float p[3] = {at(x), at(y), at(z)};
        const auto noise = [&](uint32_t period, uint32_t seed, float push) {
          const auto f = static_cast<float>(period);
          return gradient_noise(p[0] * f + push + f, p[1] * f + push + f, p[2] * f + f, period,
                                seed);
        };
        const float bent = 0.55f * noise(3, 11, 0);
        // A thread lies where two slow noises are both nought: a line, not a sheet.
        const float a = noise(5, 1, bent), b = noise(5, 2, -bent);
        const float thread = ridge(a, 3.6f) * ridge(b, 3.6f);
        const float c = noise(9, 3, bent), d = noise(9, 4, -bent);
        const float fine = ridge(c, 3.4f) * ridge(d, 3.4f);
        const float cloud = 0.5f + 0.75f * noise(3, 5, 0) + 0.35f * noise(7, 6, bent);
        out[i++] = byte_of(std::max(thread, 0.6f * fine));
        out[i++] = byte_of(cloud);
        out[i++] = byte_of(motes(p[0] * 9, p[1] * 9, p[2] * 9, 9, 21));
        out[i++] = byte_of(fine);
      }
  return out;
}

}  // namespace ge::render
