// Sheets and covers for a painted carving drawn large (carved_sheet.hpp).
//
// ge:summary The cubic sheet through a painting's texels, edges, parts, hollows and noise
// ge:keywords carved stone hollow cover spline level-set trace speck pit noise grain enlarge
// ge:skill classic ui
// ge:test tests/shooters_edge_letters_relief_test.cpp
#include "shooters_edge/classic/carved_sheet.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace ge::classic {

Sheet::Sheet(int width, int height)
    : w(width), h(height), v(static_cast<size_t>(width) * static_cast<size_t>(height), 0) {}

float stone_noise(float x, float y, float cell, uint32_t seed) {
  const auto at = [seed](int a, int b) {
    uint32_t n = static_cast<uint32_t>(a + 4096) * 0x8da6b343u;
    n ^= static_cast<uint32_t>(b + 4096) * 0xd8163841u;
    n = (n + seed * 0xcb1ab31fu) * 0x9e3779b1u;
    n = (n ^ (n >> 16)) * 0x85ebca6bu;
    return static_cast<float>((n >> 12) & 0xfffu) / 2047.5f - 1;
  };
  const auto ease = [](float t) { return t * t * (3 - 2 * t); };
  const float fx = x / cell, fy = y / cell;
  const float gx = std::floor(fx), gy = std::floor(fy);
  const float u = ease(fx - gx), v = ease(fy - gy);
  const int cx = static_cast<int>(gx), cy = static_cast<int>(gy);
  const float nw = at(cx, cy), sw = at(cx, cy + 1);
  const float top = nw + (at(cx + 1, cy) - nw) * u, low = sw + (at(cx + 1, cy + 1) - sw) * u;
  return top + (low - top) * v;
}

void rub_out(Sheet& field, size_t speck, size_t pit) {
  for (const bool on : {true, false}) {
    std::vector<uint8_t> met(field.v.size(), 0);
    std::vector<int> part;
    for (int from = 0; from < static_cast<int>(met.size()); from++) {
      part.clear();
      const auto take = [&](int x, int y) {
        if (x < 0 || y < 0 || x >= field.w || y >= field.h) return;
        const int i = y * field.w + x;
        if (met[static_cast<size_t>(i)] != 0 || (field.v[static_cast<size_t>(i)] >= .5f) != on)
          return;
        met[static_cast<size_t>(i)] = 1;
        part.push_back(i);
      };
      take(from % field.w, from / field.w);
      for (size_t k = 0; k < part.size(); k++) {
        const int x = part[k] % field.w, y = part[k] / field.w;
        take(x - 1, y), take(x + 1, y), take(x, y - 1), take(x, y + 1);
      }
      if (part.size() < (on ? speck : pit))
        for (const int i : part) field.v[static_cast<size_t>(i)] = on ? .2f : 1;
    }
  }
}

Sheet enlarge(const Sheet& field, int d) {
  Sheet out(field.w * d, field.h * d);
  // The four texels' shares at each of a texel's `d` pixels: a curve that leans on them.
  std::vector<std::array<float, 4>> shares(static_cast<size_t>(d));
  for (int k = 0; k < d; k++) {
    const float at = (static_cast<float>(k) + .5f) / static_cast<float>(d) + .5f;
    const float t = at - std::floor(at), a = 1 - t;
    shares[static_cast<size_t>(k)] = {a * a * a / 6, (3 * t * t * t - 6 * t * t + 4) / 6,
                                      (3 * a * a * a - 6 * a * a + 4) / 6, t * t * t / 6};
  }
  const auto first = [d](int px) { return px / d - (2 * (px % d) + 1 < d ? 2 : 1); };
  Sheet wide(out.w, field.h);
  for (int y = 0; y < field.h; y++)
    for (int x = 0; x < out.w; x++)
      for (int k = 0; k < 4; k++)
        wide.at(x, y) +=
            shares[static_cast<size_t>(x % d)][static_cast<size_t>(k)] * field.get(first(x) + k, y);
  for (int y = 0; y < out.h; y++)
    for (int k = 0; k < 4; k++) {
      const int from = first(y) + k;
      if (from < 0 || from >= field.h) continue;
      const float share = shares[static_cast<size_t>(y % d)][static_cast<size_t>(k)];
      for (int x = 0; x < out.w; x++) out.at(x, y) += share * wide.at(x, from);
    }
  return out;
}

Sheet edge_at(const Sheet& sheet, float level) {
  Sheet out(sheet.w, sheet.h);
  for (int y = 0; y < out.h; y++)
    for (int x = 0; x < out.w; x++) {
      const float gx = sheet.get(x + 1, y) - sheet.get(x - 1, y);
      const float gy = sheet.get(x, y + 1) - sheet.get(x, y - 1);
      const float run = std::max(.5f * std::sqrt(gx * gx + gy * gy), .001f);
      out.at(x, y) = std::clamp((sheet.get(x, y) - level) / run + .5f, 0.0f, 1.0f);
    }
  return out;
}

Sheet under_edge(const Sheet& hollow, int d, bool upper) {
  Sheet out(hollow.w, hollow.h);
  for (int x = 0; x < out.w; x++) {
    float run = 0;
    for (int k = 0; k < out.h; k++) {
      const int y = upper ? k : out.h - 1 - k;
      const float in = hollow.get(x, y);
      run = in > 0 ? run + in / static_cast<float>(d) : 0;
      out.at(x, y) = run;
    }
  }
  return out;
}

}  // namespace ge::classic
