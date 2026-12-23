// ge:summary A held set's skins drawn smaller by area average until the set fits the atlas
// ge:keywords held-skins fit_skins fit_width area-average linear-light
// ge:skill held-weapons render
// ge:test tests/shooters_edge_held_skins_test.cpp
#include "shooters_edge/view/skins.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

#include "assets/image.hpp"

namespace shooters_edge::view {

namespace {

namespace as = ge::assets;

int height_at(int w, int width, int height) {
  return std::max(1, static_cast<int>(static_cast<int64_t>(height) * w / width));
}

// What each pixel of a row drawn smaller covers of the row it is drawn from.
struct Cover {
  int first = 0;
  std::vector<float> share;  // of the pixels from `first`, adding up to 1
};

std::vector<Cover> covers(int from, int to) {
  std::vector<Cover> out(static_cast<size_t>(to));
  const double step = double(from) / to;
  for (int i = 0; i < to; ++i) {
    const double a = i * step, b = std::min<double>(from, (i + 1) * step);
    Cover& c = out[static_cast<size_t>(i)];
    c.first = static_cast<int>(a);
    for (int p = c.first; p < from && p < b; ++p)
      c.share.push_back(float((std::min<double>(b, p + 1) - std::max<double>(a, p)) / (b - a)));
  }
  return out;
}

uint8_t srgb_byte(float v) {
  // The darkest byte whose light is nearest `v`: the table the reader decodes with, searched.
  static const std::array<float, 256> kLight = [] {
    std::array<float, 256> t{};
    for (int i = 0; i < 256; ++i)
      t[static_cast<size_t>(i)] = as::srgb_to_linear(static_cast<uint8_t>(i));
    return t;
  }();
  const auto it = std::lower_bound(kLight.begin(), kLight.end(), v);
  if (it == kLight.begin()) return 0;
  if (it == kLight.end()) return 255;
  const auto k = static_cast<uint8_t>(it - kLight.begin());
  return v - *(it - 1) < *it - v ? static_cast<uint8_t>(k - 1) : k;
}

// `n` bytes a pixel, `width` across, drawn at `w` by `h`; the first `light` of them are sRGB.
std::vector<uint8_t> smaller(const std::vector<uint8_t>& px, int width, int height, int n, int w,
                             int h, int light) {
  const std::vector<Cover> across = covers(width, w), down = covers(height, h);
  const auto nn = static_cast<size_t>(n);
  std::vector<uint8_t> out(static_cast<size_t>(w) * static_cast<size_t>(h) * nn);
  std::vector<float> row(static_cast<size_t>(width) * nn);
  for (int y = 0; y < h; ++y) {
    std::fill(row.begin(), row.end(), 0.0f);
    const Cover& d = down[static_cast<size_t>(y)];
    for (size_t k = 0; k < d.share.size(); ++k) {
      const uint8_t* from =
          px.data() + (static_cast<size_t>(d.first) + k) * static_cast<size_t>(width) * nn;
      for (size_t i = 0; i < row.size(); ++i) {
        const float v = static_cast<int>(i % nn) < light ? as::srgb_to_linear(from[i]) : from[i];
        row[i] += v * d.share[k];
      }
    }
    for (int x = 0; x < w; ++x) {
      const Cover& a = across[static_cast<size_t>(x)];
      for (size_t c = 0; c < nn; ++c) {
        float v = 0;
        for (size_t k = 0; k < a.share.size(); ++k)
          v += row[(static_cast<size_t>(a.first) + k) * nn + c] * a.share[k];
        out[(static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x)) * nn + c] =
            static_cast<int>(c) < light
                ? srgb_byte(v)
                : static_cast<uint8_t>(std::lround(std::clamp(v, 0.f, 255.f)));
      }
    }
  }
  return out;
}

void shrink(as::Image& img, int w, int h, int light) {
  if (img.rgba.empty() || img.width <= w) return;
  img.rgba = smaller(img.rgba, img.width, img.height, 4, w, h, light);
  img.width = w;
  img.height = h;
}

}  // namespace

int fit_width(int count, int width, int height, int side) {
  for (int columns = std::max(1, side / std::max(1, width)); columns <= side; ++columns) {
    const int w = std::min(width, (side - (columns - 1)) / columns);
    if (w < 1) break;
    const int rows = (count + columns - 1) / columns;
    if (int64_t{rows} * (height_at(w, width, height) + 1) - 1 <= side) return w;
  }
  return 1;
}

void fit_skins(std::span<ge::viewmodel::HeldModel> set) {
  int width = 0, height = 0;
  for (const ge::viewmodel::HeldModel& m : set) {
    width = std::max(width, m.skin.image.width);
    height = std::max(height, m.skin.image.height);
  }
  if (width == 0) return;
  const int most = fit_width(static_cast<int>(set.size()), width, height);
  for (ge::viewmodel::HeldModel& m : set) {
    ge::viewmodel::Skin& s = m.skin;
    const int from_w = s.image.width, from_h = s.image.height;
    if (from_w <= most) continue;
    const int h = height_at(most, from_w, from_h);
    // The byte a texel lays beside the picture: a glow's is a yes or no, a shine's a share.
    if (!s.glow.empty()) {
      std::vector<uint8_t> lit(s.glow.size());
      std::ranges::transform(s.glow, lit.begin(), [](uint8_t g) -> uint8_t { return g ? 255 : 0; });
      s.glow = smaller(lit, from_w, from_h, 1, most, h, 0);
      for (uint8_t& g : s.glow) g = g >= 128 ? 1 : 0;
    }
    if (!s.shine.empty()) s.shine = smaller(s.shine, from_w, from_h, 1, most, h, 0);
    shrink(s.image, most, h, 3);
    shrink(s.normal, most, h, 0);
    shrink(s.surface, most, h, 0);
    shrink(s.emissive, most, h, 3);
  }
}

}  // namespace shooters_edge::view
