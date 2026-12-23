// engine/glass/picture: a dark, even picture of a pane is clear glass, untouched. Blood on it is a
// coat of its own colour; grey lines on it are etched, no coat. A painted window's leads hold no
// glass, the panes between them do, and each is a piece at a lean of its own. The maps are four
// times the picture's size and the same every time.
//
// ge:summary Tests for a window's picture read as glass: clear, coat, etched, leads and pieces
// ge:keywords test glass read_picture coat etched blood leads pieces stained-glass tint
// ge:skill render testing
#include "glass/picture.hpp"

#include <cstdint>
#include <functional>
#include <vector>

#include "check.hpp"

namespace {

namespace gl = ge::glass;

struct Rgb {
  uint8_t r, g, b;
};

constexpr uint32_t kSide = 32;

gl::Picture read(const std::function<Rgb(uint32_t, uint32_t)>& at, gl::Read how) {
  std::vector<uint8_t> px;
  for (uint32_t y = 0; y < kSide; y++)
    for (uint32_t x = 0; x < kSide; x++) {
      const Rgb c = at(x, y);
      px.insert(px.end(), {c.r, c.g, c.b, 255});
    }
  return gl::read_picture(px, kSide, kSide, how);
}

// Channel `k` of a map at the middle of the picture's texel (x, y).
int of(const std::vector<uint8_t>& map, uint32_t x, uint32_t y, int k) {
  const uint32_t w = kSide * gl::kGrow, mid = gl::kGrow / 2;
  return map[((y * gl::kGrow + mid) * w + x * gl::kGrow + mid) * 4 + k];
}

constexpr Rgb kPane{52, 58, 56};

}  // namespace

TEST(clear) {
  const gl::Picture p = read([](uint32_t, uint32_t) { return kPane; }, gl::Read::clear);
  CHECK(p.width == kSide * gl::kGrow && p.height == kSide * gl::kGrow);
  CHECK(p.coat.size() == size_t{p.width} * p.height * 4 && p.form.size() == p.coat.size());
  CHECK(of(p.coat, 16, 16, 3) < 8);
  CHECK(of(p.form, 16, 16, 2) < 8);
  CHECK(p.tint[1] >= p.tint[0] && p.tint[0] > 0.5f);
}

TEST(blood_and_etching) {
  const auto draw = [](uint32_t x, uint32_t y) -> Rgb {
    if (x >= 4 && x < 12 && y >= 4 && y < 12) return {130, 14, 8};
    if (x >= 20 && x < 28 && y >= 8 && y < 24) return {150, 152, 150};
    return kPane;
  };
  const gl::Picture p = read(draw, gl::Read::clear);
  CHECK(of(p.coat, 8, 8, 3) > 160);
  CHECK(of(p.coat, 8, 8, 0) > of(p.coat, 8, 8, 1) + 60);
  CHECK(of(p.form, 24, 16, 2) > 160);
  CHECK(of(p.coat, 24, 16, 3) < 40);
  CHECK(of(p.coat, 16, 28, 3) < 16 && of(p.form, 16, 28, 2) < 40);
}

TEST(leads) {
  // A stone border and a cross of lead round four coloured panes.
  const auto draw = [](uint32_t x, uint32_t y) -> Rgb {
    if (x < 3 || y < 3 || x >= 29 || y >= 29) return {96, 88, 76};
    if ((x >= 15 && x < 17) || (y >= 15 && y < 17)) return {14, 13, 12};
    return x < 15 ? Rgb{40, 60, 170} : Rgb{170, 120, 30};
  };
  const gl::Picture p = read(draw, gl::Read::painted);
  CHECK(p.pieces == 4);
  CHECK(of(p.form, 9, 9, 3) > 160);
  CHECK(of(p.form, 22, 22, 3) > 160);
  CHECK(of(p.form, 16, 9, 3) < 90);
  const bool same =
      of(p.form, 9, 9, 0) == of(p.form, 22, 9, 0) && of(p.form, 9, 9, 1) == of(p.form, 22, 9, 1);
  CHECK(!same);
  const gl::Picture again = read(draw, gl::Read::painted);
  CHECK(again.form == p.form && again.coat == p.coat);
}
