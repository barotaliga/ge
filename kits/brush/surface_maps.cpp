// A surface's own maps (surface_maps.hpp).
//
// ge:summary Resizes a surface's own maps and lays them over its picture and relief
// ge:keywords surface-maps lay_surface_maps resized_picture normals_from_height luma
// ge:skill brush
// ge:test tests/brush_surface_maps_test.cpp
#include "brush/surface_maps.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace ge::brush {

namespace {

// A height's whole range is this many texels of depth.
constexpr float kDeep = 4.0f;
// A glow this strong is a whole one: a lamp to those who look for lamps.
constexpr int kWholeGlow = 230;

// What one texel of the new side reads: `count` of the old from `first` on, repeating, each by
// `share`; the last by `rest`, the shares summing to 1.
struct Taps {
  uint32_t first = 0, count = 1;
  float share = 0, rest = 1;
};

std::vector<Taps> taps_of(uint32_t from, uint32_t to) {
  std::vector<Taps> out(to);
  for (uint32_t i = 0; i < to; ++i) {
    Taps& t = out[i];
    if (to <= from) {
      t.first = uint32_t(uint64_t(i) * from / to);
      t.count = std::max(1u, uint32_t(uint64_t(i + 1) * from / to) - t.first);
      t.share = t.rest = 1.0f / float(t.count);
    } else {
      const float at = (float(i) + 0.5f) * float(from) / float(to) - 0.5f;
      const float whole = std::floor(at);
      t.first = whole < 0 ? from - 1 : uint32_t(whole);
      t.count = 2;
      t.rest = at - whole;
      t.share = 1.0f - t.rest;
    }
  }
  return out;
}

}  // namespace

std::vector<uint8_t> resized_picture(std::span<const uint8_t> rgba, uint32_t w, uint32_t h,
                                     uint32_t to_w, uint32_t to_h) {
  if (w == to_w && h == to_h) return {rgba.begin(), rgba.end()};
  if (w == 0 || h == 0) return std::vector<uint8_t>(size_t(to_w) * to_h * 4);
  // Across first, then down.
  const std::vector<Taps> across = taps_of(w, to_w), down = taps_of(h, to_h);
  std::vector<float> rows(size_t(to_w) * h * 4, 0.0f);
  for (uint32_t y = 0; y < h; ++y)
    for (uint32_t x = 0; x < to_w; ++x) {
      const Taps& t = across[x];
      float* to = &rows[(size_t(y) * to_w + x) * 4];
      for (uint32_t n = 0; n < t.count; ++n) {
        const float by = n + 1 == t.count ? t.rest : t.share;
        const uint8_t* s = &rgba[(size_t(y) * w + (t.first + n) % w) * 4];
        for (size_t c = 0; c < 4; ++c) to[c] += by * float(s[c]);
      }
    }
  std::vector<uint8_t> out(size_t(to_w) * to_h * 4);
  std::vector<float> line(size_t(to_w) * 4);
  for (uint32_t y = 0; y < to_h; ++y) {
    const Taps& t = down[y];
    std::fill(line.begin(), line.end(), 0.5f);
    for (uint32_t n = 0; n < t.count; ++n) {
      const float by = n + 1 == t.count ? t.rest : t.share;
      const float* s = &rows[size_t((t.first + n) % h) * to_w * 4];
      for (size_t i = 0; i < line.size(); ++i) line[i] += by * s[i];
    }
    for (size_t i = 0; i < line.size(); ++i)
      out[size_t(y) * line.size() + i] = uint8_t(std::clamp(line[i], 0.0f, 255.0f));
  }
  return out;
}

void normals_from_height(std::vector<uint8_t>& relief, uint32_t w, uint32_t h) {
  const auto height = [&](uint32_t x, uint32_t y) {
    return float(relief[(size_t(y % h) * w + x % w) * 4 + 2]) / 255.0f;
  };
  const auto packed = [](float v) { return uint8_t(std::lround(127.5f + 127.5f * v)); };
  for (uint32_t y = 0; y < h; ++y)
    for (uint32_t x = 0; x < w; ++x) {
      const float east = (height(x + 1, y) - height(x + w - 1, y)) * 0.5f * kDeep;
      const float south = (height(x, y + 1) - height(x, y + h - 1)) * 0.5f * kDeep;
      const float whole = 1.0f / std::sqrt(1.0f + east * east + south * south);
      uint8_t* to = &relief[(size_t(y) * w + x) * 4];
      to[0] = packed(-east * whole);
      to[1] = packed(south * whole);
    }
}

void lay_surface_maps(const SurfaceMaps& maps, uint32_t w, uint32_t h, std::vector<uint8_t>& rgba,
                      std::vector<uint8_t>& relief) {
  const size_t bytes = size_t(w) * h * 4;
  if (maps.relief() && maps.rgba.size() == size_t(maps.width) * maps.height * 4) {
    std::vector<uint8_t> given = resized_picture(maps.rgba, maps.width, maps.height, w, h);
    if (relief.size() != bytes) {
      relief = std::move(given);  // what was not given is flat in it already
    } else {
      const bool takes[4] = {maps.normal, maps.normal, maps.tall, maps.rough};
      for (size_t i = 0; i < bytes; ++i)
        if (takes[i % 4]) relief[i] = given[i];
    }
  }
  if (maps.glow.empty() || rgba.size() != bytes ||
      maps.glow.size() != size_t(maps.glow_width) * maps.glow_height * 4)
    return;
  const std::vector<uint8_t> glow =
      resized_picture(maps.glow, maps.glow_width, maps.glow_height, w, h);
  for (size_t i = 0; i < bytes; i += 4) {
    const int a = std::max({glow[i], glow[i + 1], glow[i + 2]});
    rgba[i + 3] = uint8_t(a >= kWholeGlow ? 255 : a);
    if (a == 0) continue;
    for (size_t c = 0; c < 3; ++c)
      rgba[i + c] = uint8_t((int(rgba[i + c]) * (255 - a) + int(glow[i + c]) * 255 + 127) / 255);
  }
}

}  // namespace ge::brush
