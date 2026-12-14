// The letter kit's numbers (letter_walk.hpp): cells, the second set, walks, colour levels,
// labels.
//
// ge:summary The letter kit's numbers: cells, the second set, walks, colour levels, labels
// ge:keywords letter-kit glyph-sheet letter-walk gap frame colour-level luma label
// ge:skill ui
// ge:test tests/charset_letter_walk_test.cpp
#include "charset/letter_walk.hpp"

#include <algorithm>
#include <cstddef>

namespace ge::charset {

SheetCell sheet_cell(uint8_t code, float density) {
  const float side = kCellUnits * density;
  const auto across = static_cast<float>(code % kSheetSide);
  const int row = code / kSheetSide;
  const auto down = static_cast<float>(row);
  return {.x = across * side, .y = down * side, .side = side};
}

uint8_t second_set(uint8_t code) { return code >= 128 ? code : static_cast<uint8_t>(code | 0x80); }

bool leaves_no_mark(uint8_t code) { return code == 0 || code == ' '; }

WordSpan walk_letters(std::string_view word, const WidthOf& width_of, const GapRule& gap,
                      bool want_edges) {
  WordSpan span;
  if (want_edges) span.edges.assign(word.size(), 0.0f);
  float x = 0;
  bool placed_one = false;
  bool spaced = false;
  for (size_t at = 0; at < word.size(); ++at) {
    const char c = word[at];
    if (c == ' ') {
      spaced = true;
      continue;
    }
    const std::optional<float> w = width_of(c);
    if (!w) return {};
    if (placed_one) x += gap(c, spaced);
    if (want_edges) span.edges[at] = x;
    x += *w;
    placed_one = true;
    spaced = false;
  }
  span.width = x;
  return span;
}

WordSpan walk_on_frame(std::string_view word, const WidthOf& cell_of, const FrameSpec& frame,
                       bool want_edges) {
  WordSpan span;
  if (want_edges) span.edges.assign(word.size() + 1, 0.0f);
  float x = frame.left_end;
  for (size_t at = 0; at < word.size(); ++at) {
    if (word[at] == ' ') {
      x += frame.space_cell;
      continue;
    }
    const std::optional<float> cell = cell_of(word[at]);
    if (!cell) return {};
    if (want_edges) span.edges[at] = x;
    x += *cell;
  }
  if (want_edges) span.edges.back() = x;
  span.width = x + frame.right_end;
  return span;
}

namespace {
// The share of colour each level keeps.
double colour_share(ColourLevel level) { return level == ColourLevel::half ? 0.5 : 0.0; }

uint8_t to_byte(double v) {
  const double rounded = v < 0 ? 0.0 : v + 0.5;
  return static_cast<uint8_t>(std::min(255.0, rounded));
}
}  // namespace

void reduce_colour(std::span<uint8_t> rgba, ColourLevel level) {
  if (level == ColourLevel::full) return;
  const double share = colour_share(level);
  for (size_t px = 0; px + 3 < rgba.size(); px += 4) {
    std::span<uint8_t> p = rgba.subspan(px, 3);
    const double luma = 0.2126 * p[0] + 0.7152 * p[1] + 0.0722 * p[2];
    for (uint8_t& channel : p) channel = to_byte(luma + share * (channel - luma));
  }
}

std::string first_capital_only(std::string_view label) {
  std::string out(label);
  const size_t first = out.find_first_not_of(' ');
  if (first == std::string::npos) return out;
  for (size_t at = first + 1; at < out.size(); ++at)
    if (out[at] >= 'A' && out[at] <= 'Z') out[at] = static_cast<char>(out[at] + ('a' - 'A'));
  return out;
}

}  // namespace ge::charset
