// A glyph sheet's cursor drawn large (letters_cursor.hpp).
//
// ge:summary The arrowhead found by its rows' widths, its sides' colours, the sides drawn
// ge:keywords cursor arrowhead glyph pyramid facet triangle cover
// ge:skill classic enhance
// ge:test tests/shooters_edge_enhance_letters_test.cpp
#include "shooters_edge/classic/letters_cursor.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace ge::classic {

namespace {

using Colour = std::array<float, 3>;

struct Spot {
  float x, y;
};

// Whether `p` is inside the triangle, whichever way round its corners go.
bool inside(const std::array<Spot, 3>& t, Spot p) {
  const auto turn = [&p](Spot a, Spot b) {
    return (b.x - a.x) * (p.y - a.y) - (b.y - a.y) * (p.x - a.x);
  };
  const float a = turn(t[0], t[1]), b = turn(t[1], t[2]), c = turn(t[2], t[0]);
  return (a >= 0 && b >= 0 && c >= 0) || (a <= 0 && b <= 0 && c <= 0);
}

float light_of(const uint8_t* c) {
  return 0.3f * float(c[0]) + 0.59f * float(c[1]) + 0.11f * float(c[2]);
}

// The mean colour of the texels from the `from`th to the `to`th share of them, darkest first.
Colour mean_of(const std::vector<const uint8_t*>& by_light, float from, float to) {
  const auto n = float(by_light.size());
  const auto first = size_t(from * n), last = std::max(first + 1, size_t(to * n));
  Colour sum{};
  for (size_t i = first; i < last; i++)
    for (size_t k = 0; k < 3; k++) sum[k] += float(by_light[i][k]) / float(last - first);
  return sum;
}

}  // namespace

bool draw_cursor(const assets::Image& sheet, int x0, int y0, int side, int scale,
                 assets::Image* out) {
  const auto texel = [&](int x, int y) {
    return &sheet.rgba[(size_t(y0 + y) * size_t(sheet.width) + size_t(x0 + x)) * 4];
  };
  // An arrowhead: one run a row, all from about the same column, longer towards the middle.
  int top = side, bottom = -1, left = side, right = 0, widest = 0, tip = 0;
  std::vector<int> ends(size_t(side), 0);
  std::vector<const uint8_t*> seen;
  for (int y = 0; y < side; y++) {
    int first = side, end = 0, count = 0;
    for (int x = 0; x < side; x++)
      if (texel(x, y)[3] > 127) {
        first = std::min(first, x), end = x + 1, count++;
        seen.push_back(texel(x, y));
      }
    if (count == 0) continue;
    if (count != end - first || first > side / 4) return false;
    top = std::min(top, y), bottom = y, left = std::max(left == side ? 0 : left, first);
    right = std::max(right, end), ends[size_t(y)] = end;
    if (end > widest) widest = end, tip = y;
  }
  if (bottom - top + 1 < side * 3 / 4 || right - left < side / 2) return false;
  for (int y = top; y < bottom; y++) {
    const int step = ends[size_t(y) + 1] - ends[size_t(y)];
    if (y < tip ? step < 0 : step > 0) return false;
  }
  if (ends[size_t(top)] > side / 2 || ends[size_t(bottom)] > side / 2) return false;

  std::ranges::stable_sort(seen, [](auto a, auto b) { return light_of(a) < light_of(b); });
  const Colour shadow = mean_of(seen, 0, .15f), back = mean_of(seen, .3f, .5f),
               under = mean_of(seen, .45f, .7f), lit = mean_of(seen, .8f, 1);
  // The head keeps the height its texels have, less the shadow's share under it.
  const float drop = float(side) * .08f;
  const Spot a{float(left), float(top)}, c{float(left), float(bottom + 1) - drop};
  const Spot b{float(right) - drop, (a.y + c.y) / 2};
  const Spot peak{a.x + (b.x - a.x) * .24f, b.y};
  const std::array<std::array<Spot, 3>, 3> sides = {{{a, b, peak}, {b, c, peak}, {c, a, peak}}};
  const std::array<Colour, 3> shades = {lit, under, back};
  constexpr int kFine = 4;  // samples a pixel, each way
  for (int y = 0; y < side * scale; y++)
    for (int x = 0; x < side * scale; x++) {
      Colour sum{};
      int hit = 0;
      for (int s = 0; s < kFine * kFine; s++) {
        const int down = s / kFine;
        const Spot p{(float(x) + (float(s % kFine) + .5f) / kFine) / float(scale),
                     (float(y) + (float(down) + .5f) / kFine) / float(scale)};
        const Colour* of = nullptr;
        for (size_t i = 0; i < sides.size() && of == nullptr; i++)
          if (inside(sides[i], p)) of = &shades[i];
        if (of == nullptr && inside({a, b, c}, {p.x - drop, p.y - drop})) of = &shadow;
        if (of == nullptr) continue;
        for (size_t k = 0; k < 3; k++) sum[k] += (*of)[k];
        hit++;
      }
      uint8_t* to =
          &out->rgba[(size_t(y0 * scale + y) * size_t(out->width) + size_t(x0 * scale + x)) * 4];
      for (size_t k = 0; k < 3; k++)
        to[k] = uint8_t(std::lround(hit > 0 ? sum[k] / float(hit) : shadow[k]));
      to[3] = uint8_t(std::lround(255.0f * float(hit) / (kFine * kFine)));
    }
  return true;
}

}  // namespace ge::classic
