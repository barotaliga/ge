// The melt (engine/ui/melt.hpp): a strip's drop by its wait and its falls, how long it lasts, the
// seeded waits, and the picture it leaves held pixel by pixel to the drops.
//
// ge:summary Tests for the melt: drops, length, uneven waits, the strips' pixels
// ge:keywords test melt screen-melt strips drop waits draw_melt
// ge:skill ui testing
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

#include "check.hpp"
#include "ui/draw.hpp"
#include "ui/melt.hpp"
#include "ui/raster.hpp"

using namespace ge::ui;

TEST(a_strip_waits_then_falls_by_its_list) {
  Melt m;
  m.height = 20;
  m.waits = {0, 3};
  m.falls = {1, 2, 4};
  CHECK(melt_drop(m, 0, 0) == 0 && melt_drop(m, 0, 1) == 1 && melt_drop(m, 0, 2) == 3);
  CHECK(melt_drop(m, 0, 3) == 7 && melt_drop(m, 0, 5) == 15 && melt_drop(m, 0, 7) == 20);
  CHECK(melt_drop(m, 1, 3) == 0 && melt_drop(m, 1, 4) == 1);
  CHECK(melt_drop(m, 2, 2) == 3);    // the waits come round again
  CHECK(melt_drop(m, 0, 1.5) == 2);  // half way between 1 and 3
  CHECK(melt_ticks(m) == 3 + 7);     // 1 2 4 4 4 4 4: past 20 at the seventh
  CHECK(melt_drop(m, 1, melt_ticks(m)) == 20 && melt_drop(m, 1, melt_ticks(m) - 1) < 20);
}

TEST(waits_walk_a_tick_at_a_time) {
  const std::vector<uint16_t> w = uneven_waits(7, 160, 15);
  CHECK(w.size() == 160 && w == uneven_waits(7, 160, 15) && w != uneven_waits(8, 160, 15));
  bool moved = false;
  for (size_t i = 1; i < w.size(); ++i) {
    CHECK(w[i] <= 15 && std::abs(w[i] - w[i - 1]) <= 1);
    moved = moved || w[i] != w[i - 1];
  }
  CHECK(moved);
}

TEST(the_old_picture_stands_as_far_down_as_its_strip) {
  constexpr int kW = 32, kH = 20;
  Image old;
  old.width = kW;
  old.height = kH;
  for (int y = 0; y < kH; ++y) {
    for (int x = 0; x < kW; ++x) {
      old.rgba.insert(old.rgba.end(),
                      {static_cast<uint8_t>(x * 7), static_cast<uint8_t>(y * 11), 90, 255});
    }
  }
  Melt m;
  m.width = kW;
  m.height = kH;
  m.waits = uneven_waits(3, 16, 4);
  m.falls = {1, 2, 3};
  for (uint32_t tick : {0u, 3u, 6u, melt_ticks(m)}) {
    DrawList list;
    list.begin(kW, kH);
    list.rect({0, 0, kW, kH}, {0, 1, 0, 1});
    draw_melt(list, old, m, tick, {0, 0, kW, kH});
    Image got;
    got.width = kW;
    got.height = kH;
    got.rgba.assign(size_t{kW} * kH * 4, 0);
    render(list, got);
    int off = 0;
    for (int y = 0; y < kH; ++y) {
      for (int x = 0; x < kW; ++x) {
        const int from = y - static_cast<int>(melt_drop(m, static_cast<uint32_t>(x / 2), tick));
        const uint8_t new_one[3] = {0, 255, 0};
        const uint8_t* want =
            from < 0 ? new_one : &old.rgba[static_cast<size_t>(from * kW + x) * 4];
        const uint8_t* is = &got.rgba[static_cast<size_t>(y * kW + x) * 4];
        for (int k = 0; k < 3; ++k) off += is[k] != want[k] ? 1 : 0;
      }
    }
    CHECK(off == 0);
  }
}

TEST(a_window_of_any_size_has_no_seams) {
  Image old = make_image(40, 25, {1, 1, 1, 1});
  Melt m;  // 320 x 200: strips narrower and wider than a pixel, never a whole number of them
  m.waits = uneven_waits(3, 160, 4);
  for (const int w : {77, 333, 1001}) {
    DrawList list;
    list.begin(w, 50);
    draw_melt(list, old, m, 0, {0, 0, static_cast<float>(w), 50});
    Image got = make_image(w, 50, {0, 0, 0, 1});
    render(list, got);
    bool whole = true;
    for (size_t i = 0; i < got.rgba.size(); i += 4) whole = whole && got.rgba[i] == 255;
    CHECK(whole);
  }
}
