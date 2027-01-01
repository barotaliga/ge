// Quake II's capitals as strokes (q2_steel_letters.hpp).
//
// ge:summary The stroke table of Quake II's menu capitals and the strokes filled in
// ge:keywords menu q2 letters strokes slab-serif ring slant bar table capitals
// ge:skill ui
// ge:test tests/shooters_edge_letters_relief_test.cpp
#include "shooters_edge/games/q2/menu/q2_steel_letters.hpp"

#include <algorithm>
#include <cstddef>
#include <vector>

namespace shooters_edge::menu {

namespace {

// A stroke in its letter's cell, classic px from the cell's left and the tag's top. The capitals
// stand on row 23 and reach up to row 7.
enum Kind : uint8_t {
  kBar,    // the box
  kSlant,  // from the box's first corner to its second, `a` wide along the rows
  kRing,   // the ellipse in the box less one `a` in from its sides and `b` from its top and foot
};
// The quarters of a ring that are drawn.
constexpr uint8_t kTL = 1, kTR = 2, kBL = 4, kBR = 8, kRight = kTR | kBR, kFoot = kBL | kBR,
                  kAll = 15;
struct Stroke {
  Kind kind = kBar;
  float x0 = 0, y0 = 0, x1 = 0, y1 = 0, a = 3, b = 2;
  uint8_t quarters = kAll;
};
constexpr Stroke bar(float x0, float y0, float x1, float y1) { return {kBar, x0, y0, x1, y1}; }
constexpr Stroke slant(float x0, float y0, float x1, float y1, float wide = 3.2f) {
  return {kSlant, x0, y0, x1, y1, wide};
}
constexpr Stroke ring(float x0, float y0, float x1, float y1, uint8_t quarters = kAll) {
  return {kRing, x0, y0, x1, y1, 3, 2.2f, quarters};
}
// A serif along the top line or the foot line.
constexpr Stroke head(float x0, float x1) { return bar(x0, 7, x1, 9); }
constexpr Stroke foot(float x0, float x1) { return bar(x0, 21, x1, 23); }

std::vector<Stroke> strokes_of(char c) {
  switch (c) {
    case 'A':
      return {head(4, 10),
              slant(7.6f, 7.5f, 3.6f, 22),
              slant(9, 7.5f, 13.4f, 22),
              bar(5.5f, 15, 12, 17),
              foot(0.5f, 6.5f),
              foot(10.5f, 16.5f)};
    case 'B':
      return {head(2, 10),           bar(4, 7, 7, 23),
              foot(2, 10.8f),        ring(5, 7, 14.5f, 16, kRight),
              bar(5, 14, 10.8f, 16), ring(5, 14, 16, 23, kRight)};
    case 'C':
      return {ring(1, 6.5f, 15, 23.5f, kTL | kFoot), ring(1, 6.5f, 15, 17, kTR),
              bar(12.2f, 7.5f, 14.6f, 12.5f)};
    case 'D':
      return {head(1, 8), bar(3, 7, 6, 23), foot(1, 8), ring(0, 7, 15, 23, kRight)};
    case 'E':
      return {head(0.5f, 13.5f),        bar(2.5f, 7, 5.5f, 23),    foot(0.5f, 13.5f),
              bar(11.2f, 7, 13.5f, 12), bar(11.2f, 17, 13.5f, 23), bar(5, 14, 9, 16),
              bar(8, 12.5f, 10, 17.5f)};
    case 'F':
      return {head(0.5f, 13.5f),        bar(2.5f, 7, 5.5f, 23), foot(0.5f, 8.5f),
              bar(11.2f, 7, 13.5f, 12), bar(5, 14, 9, 16),      bar(8, 12.5f, 10, 17.5f)};
    case 'G':
      return {ring(1, 6.5f, 15, 23.5f, kTL | kFoot), ring(1, 6.5f, 15, 17, kTR),
              bar(12.2f, 7.5f, 14.6f, 12), bar(9, 15, 16, 17), bar(12, 15, 15, 22)};
    case 'H':
      return {head(1, 7),       head(10, 16),       foot(1, 7),        foot(10, 16),
              bar(3, 7, 6, 23), bar(11, 7, 14, 23), bar(5, 14, 12, 16)};
    case 'I':
      return {head(3.5f, 14.5f), bar(7.5f, 7, 10.5f, 23), foot(3.5f, 14.5f)};
    case 'J':
      return {head(6.5f, 14.8f), bar(10, 7, 13, 17), ring(1.5f, 10, 13, 23.5f, kFoot)};
    case 'K':
      return {head(1, 8),
              head(10, 15.5f),
              foot(1, 8),
              foot(10.5f, 16.3f),
              bar(3, 7, 6, 23),
              slant(13, 8.5f, 5.5f, 16.5f),
              slant(8.2f, 13.5f, 13.6f, 21.5f, 3.6f)};
    case 'L':
      return {head(1.5f, 10), bar(4, 7, 7, 23), foot(1.5f, 15.5f), bar(13.2f, 16.5f, 15.5f, 23)};
    case 'M':
      return {head(1, 5.5f),         head(12.5f, 17),        foot(1, 7),
              foot(11, 17),          bar(2.5f, 7, 5.3f, 23), bar(12.7f, 7, 15.5f, 23),
              slant(4.4f, 7, 9, 17), slant(13.6f, 7, 9, 17)};
    case 'N':
      return {head(0.5f, 5.5f),    head(8.7f, 15.5f),        foot(0.5f, 7),
              bar(2.2f, 7, 5, 23), bar(10.7f, 7, 13.5f, 23), slant(4, 7, 12, 23, 3.4f)};
    case 'O':
      return {ring(1, 6.5f, 15.5f, 23.5f)};
    case 'P':
      return {head(2, 9.5f), bar(4, 7, 7, 23), foot(2, 10), ring(3, 7, 15, 17, kRight),
              bar(5, 14.8f, 9.5f, 17)};
    case 'Q':
      return {ring(0.5f, 6.5f, 15, 22.5f), slant(8.5f, 21, 5.5f, 25, 3), bar(4, 24, 14, 26),
              bar(12, 23, 14, 25)};
    case 'R':
      return {head(0.5f, 9),
              bar(2.5f, 7, 5.5f, 23),
              foot(0.5f, 8),
              foot(11.5f, 16.5f),
              ring(2, 7, 14.5f, 16, kRight),
              bar(4, 13.8f, 9, 16),
              slant(8.4f, 14.5f, 13.4f, 22)};
    case 'S':
      return {ring(1.5f, 6.5f, 13.5f, 16, kTL | kTR | kBL), ring(1, 13.8f, 14, 23.5f, kRight | kBL),
              bar(11.2f, 7.5f, 13.5f, 12), bar(1, 17.8f, 3.3f, 22.5f)};
    case 'T':
      return {head(3.5f, 16.5f), bar(8.5f, 7, 11.5f, 23), foot(6, 14), bar(3.5f, 7, 5.8f, 12),
              bar(14.2f, 7, 16.5f, 12)};
    case 'U':
      return {head(1, 7), head(10.5f, 16.5f), bar(2.5f, 7, 5.5f, 17), bar(12, 7, 15, 17),
              ring(2.5f, 10, 15, 23.5f, kFoot)};
    case 'V':
      return {head(1, 7.5f), head(11, 17.5f), slant(4.2f, 7, 9.2f, 23), slant(14.3f, 7, 9.2f, 23)};
    case 'W':
      return {head(1, 7.5f),          head(10.5f, 18),        head(22, 28.5f),
              slant(4.2f, 7, 9, 23),  slant(14.2f, 7, 9, 23), slant(15, 7, 20, 23),
              slant(25.3f, 7, 20, 23)};
    case 'X':
      return {head(1, 7),
              head(10, 16),
              foot(1, 7),
              foot(10, 16),
              slant(4.2f, 8, 12.8f, 22, 3.5f),
              slant(12.8f, 8, 4.2f, 22, 3.5f)};
    case 'Y':
      return {head(0.5f, 7),
              head(10, 16.5f),
              slant(3.8f, 7, 8.5f, 16),
              slant(13.2f, 7, 8.5f, 16),
              bar(7, 14.5f, 10, 23),
              foot(4.5f, 12.5f)};
    case 'Z':
      return {head(2, 15), foot(2, 15), bar(2, 7, 4.3f, 11.5f), bar(12.7f, 17.5f, 15, 23),
              slant(12.6f, 8, 4.4f, 22, 3.8f)};
    default:
      return {};
  }
}

bool covers(const Stroke& s, float x, float y) {
  if (x < s.x0 && s.kind != kSlant) return false;
  if (y < s.y0 || y > s.y1 || (x > s.x1 && s.kind != kSlant)) return false;
  if (s.kind == kBar) return true;
  if (s.kind == kSlant) {
    const float mid = s.x0 + (s.x1 - s.x0) * (y - s.y0) / (s.y1 - s.y0);
    return x >= mid - s.a / 2 && x <= mid + s.a / 2;
  }
  const float cx = (s.x0 + s.x1) / 2, cy = (s.y0 + s.y1) / 2;
  const float rx = (s.x1 - s.x0) / 2, ry = (s.y1 - s.y0) / 2;
  const uint8_t quarter = y < cy ? (x < cx ? kTL : kTR) : (x < cx ? kBL : kBR);
  if ((s.quarters & quarter) == 0) return false;
  const auto within = [&](float a, float b) {
    const float u = (x - cx) / a, v = (y - cy) / b;
    return u * u + v * v <= 1;
  };
  return within(rx, ry) && !within(rx - s.a, ry - s.b);
}

}  // namespace

ge::classic::ReliefLetter steel_letter(char c, int left, int width, int height) {
  constexpr int kFine = 8;
  const std::vector<Stroke> strokes = strokes_of(c);
  ge::classic::ReliefLetter out;
  if (strokes.empty()) return out;
  out.w = width * kFine;
  out.h = height * kFine;
  out.in.assign(static_cast<size_t>(out.w) * static_cast<size_t>(out.h), 0);
  for (int y = 0; y < out.h; y++)
    for (int x = 0; x < out.w; x++) {
      const float px = (static_cast<float>(x) + 0.5f) / kFine - static_cast<float>(left),
                  py = (static_cast<float>(y) + 0.5f) / kFine;
      const bool in = std::any_of(strokes.begin(), strokes.end(),
                                  [&](const Stroke& s) { return covers(s, px, py); });
      out.in[static_cast<size_t>(y) * static_cast<size_t>(out.w) + static_cast<size_t>(x)] = in;
    }
  return out;
}

}  // namespace shooters_edge::menu
