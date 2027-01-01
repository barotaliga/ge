// The big menu letters drawn large (games/shooters_edge/classic/letters_relief.hpp): a stroke's
// edge is straight and smooth, its rim whole and its light from above, pits and specks of a texel
// are gone, a letter set in another size keeps its rim's width; and Quake II's capitals
// (games/q2/menu/q2_steel_letters.hpp) all stand on one line and reach one height in their cells;
// Quake's (games/q1/menu/q1_copper_letters.hpp) fill their boxes, in as many pieces as each is
// parted in.
//
// ge:summary Tests letters in relief: outline, rim, light from above, wear; both sets of capitals
// ge:keywords test letters relief rim ramp smooth_relief draw_relief steel_letter
// ge:keywords copper_letter menu
// ge:skill ui testing
#include <algorithm>
#include <cstdlib>
#include <utility>
#include <vector>

#include "check.hpp"
#include "shooters_edge/classic/letters_relief.hpp"
#include "shooters_edge/games/q1/menu/q1_copper_letters.hpp"
#include "shooters_edge/games/q2/menu/q2_steel_letters.hpp"

namespace gc = ge::classic;
using ge::assets::Image;

namespace {

constexpr int kD = 8;

// A box of metal in a room of 12 x 12 texels, from (3, 2) to (8, 9).
gc::ReliefLetter box() {
  gc::ReliefLetter l;
  l.w = l.h = 12;
  l.in.assign(144, 0);
  l.light.assign(144, 0);
  for (int y = 2; y < 10; y++)
    for (int x = 3; x < 9; x++)
      l.in[size_t(y) * 12 + size_t(x)] = 1, l.light[size_t(y) * 12 + size_t(x)] = 80;
  return l;
}

gc::ReliefLook look() {
  gc::ReliefLook out;
  for (int v = 0; v < 256; v += 8) {
    const uint8_t c[] = {uint8_t(v), uint8_t(v), uint8_t(v)};
    out.metal.take(c);
  }
  out.rim = {10, 5, 0};
  return out;
}

const uint8_t* at(const Image& img, int x, int y) {
  return &img.rgba[(size_t(y) * size_t(img.width) + size_t(x)) * 4];
}

}  // namespace

TEST(a_stroke_is_straight_with_a_whole_rim_and_lit_from_above) {
  const Image img = gc::draw_relief(box(), look(), 12 * kD, 12 * kD, {0, 0, 96, 96}, kD);
  CHECK(img.width == 96 && img.height == 96);
  const int mid = 6 * kD;
  // Metal inside, the rim's colour a texel round it, clear beyond.
  CHECK(at(img, mid, mid)[0] > 60 && at(img, mid, mid)[3] == 255);
  CHECK(at(img, 3 * kD - 4, mid)[0] == 10 && at(img, 3 * kD - 4, mid)[3] == 255);
  CHECK(at(img, 3 * kD - 12, mid)[3] == 0 && at(img, 9 * kD + 12, mid)[3] == 0);
  // The left side the same on every row of the stem, but for the light.
  for (int y = 4 * kD; y < 8 * kD; y++)
    for (int x = 0; x < 3 * kD - 2; x++) CHECK(at(img, x, y)[3] == at(img, x, mid)[3]);
  // The edge turned up lighter than the flat, the one turned down darker.
  CHECK(at(img, mid, 2 * kD + 4)[0] > at(img, mid, mid)[0] + 15);
  CHECK(at(img, mid, 10 * kD - 4)[0] + 8 < at(img, mid, mid)[0]);
}

TEST(wear_of_a_texel_goes_and_the_stroke_stays) {
  gc::ReliefLetter worn = box();
  worn.in[5 * 12 + 5] = 0;  // a pit inside
  worn.in[5 * 12 + 8] = 0;  // a nick in its right side
  worn.in[0] = 1;           // a speck away from it
  gc::smooth_relief(worn, 3, 3);
  CHECK(worn.in == box().in);
  CHECK(worn.light[5 * 12 + 5] == 80);
  // A notch open upward is where two strokes meet: kept.
  gc::ReliefLetter notch = box();
  notch.in[2 * 12 + 5] = 0;
  const std::vector<uint8_t> was = notch.in;
  gc::smooth_relief(notch, 3, 3);
  CHECK(notch.in == was);
}

TEST(a_letter_in_another_size_keeps_its_rims_width) {
  const auto rim = [](const Image& img, int y) {
    int n = 0;
    for (int x = 0; x < img.width / 2; x++)
      n += at(img, x, y)[3] == 255 && at(img, x, y)[0] == 10 ? 1 : 0;
    return n;
  };
  const Image one = gc::draw_relief(box(), look(), 96, 96, {0, 0, 96, 96}, kD);
  const Image wide = gc::draw_relief(box(), look(), 144, 96, {0, 0, 144, 96}, kD);
  CHECK(std::abs(rim(one, 48) - rim(wide, 48)) <= 1);
}

TEST(quake_iis_capitals_stand_on_one_line) {
  for (char c = 'A'; c <= 'Z'; c++) {
    const int w = c == 'W' ? 36 : 25;
    const gc::ReliefLetter l = shooters_edge::menu::steel_letter(c, 4, w, 32);
    CHECK(l.w == w * 8 && l.h == 32 * 8);
    int top = l.h, foot = 0, left = l.w, right = 0;
    for (int y = 0; y < l.h; y++)
      for (int x = 0; x < l.w; x++)
        if (l.in[size_t(y) * size_t(l.w) + size_t(x)] != 0)
          top = std::min(top, y), foot = std::max(foot, y + 1), left = std::min(left, x),
          right = std::max(right, x + 1);
    CHECK(top >= 6 * 8 && top <= 7 * 8);
    CHECK(c == 'Q' ? foot == 26 * 8 : foot >= 23 * 8 && foot <= 24 * 8);
    CHECK(left >= 4 * 8 && right <= (w - 2) * 8);  // its cell, a serif a little past it
  }
  CHECK(shooters_edge::menu::steel_letter('!', 4, 25, 32).in.empty());
}

TEST(quakes_capitals_fill_their_boxes_in_whole_pieces) {
  // How many pieces each capital is cut in, A to Z: a stem parted from its bowl, a serif apart.
  const int pieces[26] = {1, 1, 3, 2, 3, 2, 3, 2, 1, 1, 2, 2, 1,
                          1, 2, 2, 1, 2, 3, 3, 2, 1, 1, 1, 1, 1};
  for (char c = 'A'; c <= 'Z'; c++) {
    gc::ReliefLetter l = shooters_edge::menu::copper_letter(c);
    const auto in = [&](int x, int y) -> uint8_t& {
      return l.in[size_t(y) * size_t(l.w) + size_t(x)];
    };
    int left = l.w, right = 0, top = l.h, foot = 0;  // where the metal reaches
    for (int y = 0; y < l.h; y++)
      for (int x = 0; x < l.w; x++)
        if (in(x, y) != 0)
          left = std::min(left, x), right = std::max(right, x + 1), top = std::min(top, y),
          foot = std::max(foot, y + 1);
    CHECK(left <= 2 && right >= l.w - 2 && top <= 2 && foot >= l.h - 2);
    int found = 0;
    for (int y = 0; y < l.h; y++)
      for (int x = 0; x < l.w; x++) {
        if (in(x, y) == 0) continue;
        std::vector<std::pair<int, int>> todo{{x, y}};
        int size = 0;
        in(x, y) = 0;
        while (!todo.empty()) {
          const auto [px, py] = todo.back();
          todo.pop_back();
          size++;
          for (int dy = -1; dy <= 1; dy++)
            for (int dx = -1; dx <= 1; dx++) {
              const int qx = px + dx, qy = py + dy;
              if (qx < 0 || qy < 0 || qx >= l.w || qy >= l.h || in(qx, qy) == 0) continue;
              in(qx, qy) = 0;
              todo.push_back({qx, qy});
            }
        }
        CHECK(size > 200);  // no specks: three px of the pack at least
        found++;
      }
    CHECK(found == pieces[c - 'A']);
  }
  CHECK(shooters_edge::menu::copper_letter('!').in.empty());
}
