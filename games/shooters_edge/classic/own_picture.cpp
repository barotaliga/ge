// The picture on a model of our own (own_picture.hpp).
//
// ge:summary A model of our own's picture read with its marks, and halved by kind of texel
// ge:keywords own-picture marked_picture halved own_picture_step glow dye alpha-mark
// ge:skill classic assets
// ge:test tests/classic_own_figure_test.cpp
#include "shooters_edge/classic/own_picture.hpp"

#include <algorithm>
#include <numbers>
#include <utility>

namespace ge::classic {

namespace {

constexpr uint8_t kAlphaGlow = 254;

// `from` halved a side: each texel the four's colour in the kind (plain, glowing, a dye) most of
// them are, its step theirs. A texel nothing reads (`used` 0) counts for nothing, so a chart's edge
// keeps its colour. `used` is halved with it.
OwnPicture halved(const OwnPicture& from, std::vector<uint8_t>& used) {
  OwnPicture to;
  const int w = from.image.width, h = from.image.height;
  to.image.width = std::max(1, w / 2);
  to.image.height = std::max(1, h / 2);
  const size_t n = size_t(to.image.width) * size_t(to.image.height);
  to.image.rgba.assign(n * 4, 255);
  to.marks.assign(n, kOwnPlain);
  std::vector<uint8_t> kept(n, 0);
  const auto kind = [](uint8_t mark) { return mark >= kOwnShirt ? mark & 0xf0 : int(mark); };
  for (size_t i = 0; i < n; i++) {
    const int x = int(i % size_t(to.image.width)) * 2, y = int(i / size_t(to.image.width)) * 2;
    std::array<size_t, 4> four{};
    for (int k = 0; k < 4; k++)
      four[size_t(k)] =
          size_t(std::min(y + k / 2, h - 1)) * size_t(w) + size_t(std::min(x + k % 2, w - 1));
    int most = 0, of = kOwnPlain;
    for (const size_t f : four) {
      if (used[f] == 0) continue;
      const auto same = int(std::count_if(four.begin(), four.end(), [&](size_t g) {
        return used[g] != 0 && kind(from.marks[g]) == kind(from.marks[f]);
      }));
      if (same > most) most = same, of = kind(from.marks[f]);
    }
    std::array<int, 4> sum{};  // red, green, blue, the step
    for (const size_t f : four) {
      if (most > 0 && (used[f] == 0 || kind(from.marks[f]) != of)) continue;
      for (size_t c = 0; c < 3; c++) sum[c] += from.image.rgba[f * 4 + c];
      sum[3] += of >= kOwnShirt ? from.marks[f] & 15 : 0;
    }
    const int share = most > 0 ? most : 4;
    for (size_t c = 0; c < 3; c++) to.image.rgba[i * 4 + c] = uint8_t((sum[c] + share / 2) / share);
    to.marks[i] = uint8_t(of + (sum[3] + share / 2) / share);
    kept[i] = most > 0 ? 1 : 0;
  }
  used = std::move(kept);
  return to;
}

}  // namespace

MarkedPicture marked_picture(const assets::Image& in) {
  MarkedPicture out;
  out.whole.image = in;
  const size_t n = size_t(in.width) * size_t(in.height);
  out.whole.marks.assign(n, kOwnPlain);
  std::vector<uint8_t> used(n, 1);
  for (size_t i = 0; i < n; i++) {
    uint8_t& a = out.whole.image.rgba[i * 4 + 3];
    const bool dyed = (a & 0xf0) == kOwnShirt || (a & 0xf0) == kOwnPants;
    out.whole.marks[i] = dyed ? a : a == kAlphaGlow ? kOwnGlow : kOwnPlain;
    used[i] = a != 0 ? 1 : 0;
    a = 255;
  }
  for (size_t k = 0; k < kOwnSmaller; k++)
    out.smaller[k] = halved(k == 0 ? out.whole : out.smaller[k - 1], used);
  return out;
}

int own_picture_step(double texels_a_metre, double px_a_metre) {
  // A third of a step finer than a texel a pixel: sharper, for a sparkle too faint to see.
  constexpr double kFiner = 1.26;
  int step = 0;
  double texels = texels_a_metre;
  while (step < int(kOwnSmaller) && texels > px_a_metre * kFiner * std::numbers::sqrt2) {
    texels /= 2;
    step++;
  }
  return step;
}

}  // namespace ge::classic
