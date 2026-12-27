// engine/ui/pointer: a pointer made of a small picture keeps only the cells it was told to, is as
// big as asked at each of its sizes with its cells still whole colours, leans the way it was
// told, wears its rim, clicks with its tip, and is refused when nothing is left of it.
//
// ge:summary Tests the mouse pointer's maker: cut, size, sharp cells, lean, rim, hot spot, choice
// ge:keywords test ui pointer cursor make_pointer cut-out tilt rim hot-spot hidpi choose_pointer
// ge:skill ui testing
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

#include "check.hpp"
#include "ui/pointer.hpp"

using namespace ge::ui;

namespace {

std::array<int, 4> px(const Image& img, int x, int y) {
  const size_t i = (static_cast<size_t>(y) * static_cast<size_t>(img.width) + x) * 4;
  return {img.rgba[i], img.rgba[i + 1], img.rgba[i + 2], img.rgba[i + 3]};
}

void put(Image& img, int x, int y, std::array<uint8_t, 4> c) {
  const size_t i = (static_cast<size_t>(y) * static_cast<size_t>(img.width) + x) * 4;
  std::copy(c.begin(), c.end(), img.rgba.begin() + static_cast<std::ptrdiff_t>(i));
}

// 4 x 10 on a blue background: a red shaft in columns 1 and 2, its top row green.
PointerArt shaft() {
  PointerArt art;
  art.picture = make_image(4, 10, hex(0x0000ff));
  for (int y = 0; y < 10; ++y) {
    for (int x = 1; x < 3; ++x) {
      put(art.picture, x, y,
          y == 0 ? std::array<uint8_t, 4>{0, 200, 0, 255} : std::array<uint8_t, 4>{200, 0, 0, 255});
    }
    art.keep.push_back({y, 1, 3});
  }
  art.size = 44;  // 40 for ten cells of 4 px, 2 of rim each side
  return art;
}

}  // namespace

TEST(a_pointer_is_the_kept_cells_at_the_size_asked_with_a_rim_round_them) {
  const PointerPicture p = make_pointer(shaft());
  CHECK(p.sizes.size() == kPointerScales.size());
  if (p.empty()) return;
  const Image& one = p.sizes[0].image;
  CHECK(one.height == 44);
  CHECK(one.width == 2 * 4 + 4);
  // Upright, each cell is whole pixels of its own colour, right up to its edges.
  CHECK((px(one, 2, 2) == std::array<int, 4>{0, 200, 0, 255}));
  CHECK((px(one, 9, 5) == std::array<int, 4>{0, 200, 0, 255}));
  CHECK((px(one, 2, 6) == std::array<int, 4>{200, 0, 0, 255}));
  CHECK((px(one, 9, 41) == std::array<int, 4>{200, 0, 0, 255}));
  // The rim: dark beside the shaft, and none of the background came along.
  CHECK((px(one, 1, 20) == std::array<int, 4>{12, 10, 8, 255}));
  CHECK(px(one, 0, 20)[3] > 100);
  int blue = 0;
  for (size_t i = 0; i < one.rgba.size(); i += 4) blue += one.rgba[i + 2] > 60 ? 1 : 0;
  CHECK(blue == 0);
}

TEST(the_larger_sizes_are_the_same_picture_drawn_anew) {
  PointerArt art = shaft();
  art.tilt = -30;
  const PointerPicture p = make_pointer(art);
  if (p.empty()) return;
  const Image& one = p.sizes[0].image;
  int whole_at_one = 0;
  for (const PointerSize& size : p.sizes) {
    const double k = size.scale;
    CHECK(size.image.width == std::lround(one.width * k));
    CHECK(size.image.height == std::lround(one.height * k));
    CHECK(size.hot_x == static_cast<int>(p.sizes[0].hot_x * k));
    int whole = 0;
    for (size_t i = 0; i < size.image.rgba.size(); i += 4) {
      const uint8_t* c = &size.image.rgba[i];
      if (c[3] == 255 && c[0] == 200 && c[1] == 0) ++whole;
    }
    // Pixels wholly inside a cell grow faster than the picture's area: the edges stay a pixel
    // wide, where a picture merely enlarged would have as large a share of blurred ones.
    if (k == 1) whole_at_one = whole;
    if (k > 1) CHECK(whole > whole_at_one * k * k);
  }
  CHECK(p.nearest(1) == 0);
  CHECK(p.sizes[p.nearest(2)].scale == 2);
  CHECK(p.sizes[p.nearest(1.6)].scale == 1.5);
  CHECK(p.sizes[p.nearest(8)].scale == 3);
}

TEST(a_pointer_leans_and_clicks_with_its_tip) {
  PointerArt art = shaft();
  art.tilt = -30;  // to the left, as an arrow does
  const PointerPicture left = make_pointer(art);
  art.tilt = 30;
  const PointerPicture right = make_pointer(art);
  CHECK(!left.empty() && !right.empty());
  if (left.empty() || right.empty()) return;
  const int w = left.sizes[0].image.width, h = left.sizes[0].image.height;
  CHECK(left.sizes[0].hot_x < w / 4 && left.sizes[0].hot_y < h / 4);
  CHECK(px(left.sizes[0].image, left.sizes[0].hot_x, left.sizes[0].hot_y)[3] >= 128);
  // Leaning the other way its top is at the right.
  int top_x = 0;
  for (int x = 0; x < w; ++x) {
    if (px(right.sizes[0].image, x, 2)[3] >= 128) top_x = x;
  }
  CHECK(top_x > w / 2);
  // A tip named in the picture's own cells is where those cells went: the shaft's middle.
  art.tip = CellPoint{2, 5};
  const PointerPicture middle = make_pointer(art);
  CHECK(std::abs(middle.sizes[0].hot_x - w / 2) <= 1 &&
        std::abs(middle.sizes[0].hot_y - h / 2) <= 1);
}

TEST(alpha_cuts_brightness_lifts_and_size_is_held) {
  PointerArt art;
  art.picture = make_image(6, 6, {0, 0, 0, 0});
  for (int y = 1; y < 5; ++y) {
    for (int x = 1; x < 5; ++x) put(art.picture, x, y, {100, 180, 40, 255});
  }
  art.brightness = 1.5;
  art.rim = 0;
  art.size = 1000;
  const PointerPicture p = make_pointer(art);
  CHECK(!p.empty());
  if (p.empty()) return;
  CHECK(p.sizes[0].image.width == kMaxPointerSize && p.sizes[0].image.height == kMaxPointerSize);
  CHECK((px(p.sizes[0].image, 64, 64) == std::array<int, 4>{150, 255, 60, 255}));
  CHECK(p.sizes[0].hot_x == 0 && p.sizes[0].hot_y == 0);
}

TEST(nothing_kept_is_no_pointer) {
  CHECK(make_pointer({}).empty());
  PointerArt art = shaft();
  art.keep = {{3, 2, 2}, {-1, 0, 4}, {99, 0, 4}};
  CHECK(make_pointer(art).empty());
  art.keep.clear();
  std::fill(art.picture.rgba.begin(), art.picture.rgba.end(), uint8_t{0});
  CHECK(make_pointer(art).empty());
}

TEST(a_setting_picks_one_of_the_offered) {
  const std::vector<PointerArt> offered(2);
  CHECK(choose_pointer(offered, 0) == nullptr);
  CHECK(choose_pointer(offered, 1) == &offered[0]);
  CHECK(choose_pointer(offered, 2) == &offered[1]);
  CHECK(choose_pointer(offered, 3) == nullptr);
  CHECK(choose_pointer(offered, -1) == nullptr);
}
