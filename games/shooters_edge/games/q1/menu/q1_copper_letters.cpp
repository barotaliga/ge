// Quake's carved capitals as outlines (q1_copper_letters.hpp).
//
// ge:summary The outlines of the twenty-six, a small path reader and the even-odd fill
// ge:keywords menu q1 carved-letters copper outline path quadratic fill even-odd
// ge:skill ui
// ge:test tests/shooters_edge_letters_relief_test.cpp
#include "shooters_edge/games/q1/menu/q1_copper_letters.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <string_view>
#include <vector>

namespace shooters_edge::menu {

namespace {

// Each letter's outlines, in px of the pack's small capitals (y 0 the top of a face, 11 its foot):
// M starts an outline, L a line, H and V one along a row or a column, Q a curve by its handle and
// its end, Z closes it. Where two outlines lie over each other it is open: a B's bowls.
constexpr std::array<std::string_view, 26> kOutlines = {
    // A
    "M8.3 -1 H9.1 L15 9.4 Q15.5 10.1 16.5 10.3 V11 H9.3 V10.3 Q10.7 10.2 10.2 9.2 L9.5 7.7 H4.9 "
    "L4 9.2 Q3.7 10.2 5.2 10.3 V11 H0 V10.3 Q1.2 10 1.7 9.2 Z M7.4 3 L5.5 6.7 H9 Z",
    // B
    "M0 0 H9 Q12.6 .4 12.6 2.9 Q12.6 4.8 10 5.3 Q14 5.9 14 8 Q14 10.8 9.5 11 H0 V10.1 "
    "Q1 9.8 1 8.8 V2.2 Q1 1.2 0 .9 Z M6 1 V4.7 H7.2 Q8.9 4.5 8.9 2.9 Q8.9 1.1 7.2 1 Z "
    "M6 5.9 V10 H7.5 Q9.9 9.9 9.9 8 Q9.9 6 7.5 5.9 Z",
    // C
    "M7 0 Q4.8 1.8 4.8 5.3 Q4.8 8.8 7.6 11 H6.6 Q3.6 10.8 1.6 8.8 Q0 7.2 0 5.3 Q0 3 1.8 1.6 "
    "Q3.6 0 7 0 Z M8.2 0 H13 V3.2 Q11.8 1.1 8.2 .8 Z M8.8 11 V10.2 Q11.8 9.7 12.6 7.8 H13 V11 Z",
    // D
    "M0 0 H6 V.9 Q5 1.2 5 2.2 V8.8 Q5 9.8 6 10.1 V11 H0 V10.1 Q1 9.8 1 8.8 V2.2 Q1 1.2 0 .9 Z "
    "M7.6 0 H9 Q14.6 .4 14.6 5.4 Q14.6 10.6 9 11 H7.6 Q10.2 8.6 10.2 5.4 Q10.2 2.4 7.6 0 Z",
    // E
    "M0 0 H6.3 V.8 Q4.8 1 4.8 2.5 V4.1 Q5.2 5 7.4 5.2 V5.9 Q5.2 6.1 4.9 7.2 Q5 9.6 7.4 11 H5.8 "
    "Q1 10.6 .8 7 V2.4 Q.8 1.1 0 .8 Z M8.4 0 H13 V3.2 Q11.9 1.1 8.4 .8 Z "
    "M8.8 11 V10.2 Q11.8 9.7 12.6 7.6 H13 V11 Z",
    // F
    "M0 0 H6.3 V.8 Q4.8 1 4.8 2.5 V4.1 Q5.2 5 7.4 5.2 V5.9 Q5.2 6.1 4.8 7.2 V8.8 Q4.8 9.8 6 10.1 "
    "V11 H0 V10.1 Q.8 9.8 .8 8.8 V2.4 Q.8 1.1 0 .8 Z M8.4 0 H13.4 V3.2 Q12.3 1.1 8.4 .8 Z",
    // G
    "M7.6 0 Q4.8 1.8 4.8 5.3 Q4.8 8.8 8 11 H6.8 Q3.6 10.8 1.6 8.8 Q0 7.2 0 5.3 Q0 3 1.8 1.6 "
    "Q3.6 0 7.6 0 Z M10.8 0 H16 V3.2 Q14.9 1.1 10.8 .8 Z M9.8 5.3 H17 V6.1 Q16 6.4 16 7.6 V10.5 "
    "Q16 14.6 10.4 16 V15.2 Q12 13.6 12 10.5 V7.6 Q12 6.4 9.8 6.1 Z",
    // H
    "M0 0 H6 V.9 Q5 1.2 5 2.2 V4 Q5.3 4.9 7.2 5.2 V5.8 Q5.3 6.1 5 7 V8.8 Q5 9.8 6 10.1 V11 H0 "
    "V10.1 Q1 9.8 1 8.8 V2.2 Q1 1.2 0 .9 Z M10 0 H15.6 V.9 Q14.6 1.2 14.6 2.2 V8.8 "
    "Q14.6 9.8 15.6 10.1 V11 H10 V10.1 Q11 9.8 11 8.8 V7 Q10.7 6.1 8.8 5.8 V5.2 Q10.7 4.9 11 4 "
    "V2.2 Q11 1.2 10 .9 Z",
    // I
    "M0 0 H6 V.9 Q5 1.2 5 2.2 V8.8 Q5 9.8 6 10.1 V11 H0 V10.1 Q1 9.8 1 8.8 V2.2 Q1 1.2 0 .9 Z",
    // J
    "M2 0 H7.5 V.9 Q6.6 1.2 6.6 2.2 V9 Q6.6 13 0 14 V13.2 Q3 12 3 9 V2.2 Q3 1.2 2 .9 Z",
    // K
    "M0 0 H7 V.9 Q6 1.2 6 2.2 V8.8 Q6 9.8 7 10.1 V11 H0 V10.1 Q1 9.8 1 8.8 V2.2 Q1 1.2 0 .9 Z "
    "M9 0 H14.6 V.8 Q12.6 1 11.2 2.4 L9.5 4.3 L13.8 9 Q15 10.1 16 10.3 V11 H9.4 V10.3 "
    "Q10.4 10.1 9.7 9.3 L6.9 5.6 L10.2 2 Q11 1 9 .8 Z",
    // L
    "M0 0 H6 V.9 Q5 1.2 5 2.2 V8.8 Q5 9.8 6 10.1 V11 H0 V10.1 Q1 9.8 1 8.8 V2.2 Q1 1.2 0 .9 Z "
    "M7.6 11 V10.2 Q12.6 9.6 13.8 6 H14.6 V11 Z",
    // M
    "M0 0 H6.2 L9.9 5.8 L13.2 0 H18.4 V.9 Q17.5 1.2 17.5 2.2 V8.8 Q17.5 9.8 18.4 10.1 V11 H12.2 "
    "V10.1 Q13.4 9.8 13.4 8.8 V3.4 L9.1 11 H8.5 L3.1 2.8 V8.8 Q3.1 9.8 4.5 10.1 V11 H0 V10.1 "
    "Q1.2 9.8 1.2 8.8 V2.2 Q1.2 1.2 0 .9 Z",
    // N
    "M0 0 H5.4 L12 7 V2.2 Q12 1.2 10.6 .9 V0 H15.3 V.9 Q13.9 1.2 13.9 2.2 V12 H13.1 L3 2.6 V8.8 "
    "Q3 9.8 4.4 10.1 V11 H0 V10.1 Q1.2 9.8 1.2 8.8 V2.2 Q1.2 1.2 0 .9 Z",
    // O
    "M7.4 0 Q5 2 5 5.5 Q5 9 7.4 11 H6.4 Q0 10.4 0 5.5 Q0 .6 6.4 0 Z "
    "M10 0 H11 Q17.4 .6 17.4 5.5 Q17.4 10.4 11 11 H10 Q12.4 9 12.4 5.5 Q12.4 2 10 0 Z",
    // P
    "M0 0 H6 V.9 Q5 1.2 5 2.2 V8.8 Q5 9.8 6 10.1 V11 H0 V10.1 Q1 9.8 1 8.8 V2.2 Q1 1.2 0 .9 Z "
    "M7.6 0 H9.6 Q15.6 .4 15.6 4 Q15.6 7.8 7.6 8 V7.2 Q11 6.8 11 4 Q11 1.6 7.6 0 Z",
    // Q
    "M6 0 Q0 2 0 7 Q0 13 8.2 13.4 L9.2 19 H10.8 L11.8 13.4 Q20 13 20 7 Q20 2 14 0 "
    "Q16.8 3 16.8 6.4 Q16.8 10.2 11.7 10.8 V8.7 Q11.9 7.8 13.2 7.7 V6.7 H6.8 V7.7 "
    "Q8.1 7.8 8.3 8.7 V10.8 Q3.2 10.2 3.2 6.4 Q3.2 3 6 0 Z",
    // R
    "M0 0 H6 V.9 Q5 1.2 5 2.2 V8.8 Q5 9.8 6 10.1 V11 H0 V10.1 Q1 9.8 1 8.8 V2.2 Q1 1.2 0 .9 Z "
    "M7.8 0 H12 Q15 .2 15 2.4 Q15 4.4 12.8 5 Q14.6 6 16 8.4 Q17 10.2 17.6 11 Q15.6 10.8 13.6 8.2 "
    "Q11.6 5.6 8.6 5.2 V4.4 Q11 4.2 11 2.4 Q11 .9 7.8 .8 Z",
    // S
    "M7.6 0 H5.4 Q.6 .3 .6 3.2 Q.6 5.4 4.6 6.2 L8 6.9 Q9.8 7.4 9.8 8.6 Q9.8 10 7.4 11 H9 "
    "Q14.4 10.5 14.4 7.6 Q14.4 5.2 10.4 4.4 L6.8 3.7 Q5.2 3.3 5.2 2.2 Q5.2 .9 7.6 0 Z "
    "M9 0 H13.6 V3.2 Q12.5 1.1 9 .8 Z M.6 7.4 H1.1 Q2 9.8 5.8 10.2 V11 H.6 Z",
    // T
    "M5.2 0 H12 V.9 Q10.7 1.2 10.7 2.4 V10 Q10.6 12 8.9 14 H8.3 Q6.6 12 6.6 10 V2.4 "
    "Q6.6 1.2 5.2 .9 Z M0 0 H4.4 V.8 Q1.4 1 .7 3.4 H0 Z M12.8 0 H17.2 V3.4 H16.5 "
    "Q15.8 1 12.8 .8 Z",
    // U
    "M0 0 H6.6 V.9 Q5.2 1.2 5.2 2.4 V6.6 Q5.2 9 7.4 11 H6.2 Q1 10.4 1 6.4 V2.4 Q1 1.2 0 .9 Z "
    "M9.6 0 H16.2 V.9 Q15.2 1.2 15.2 2.4 V6.4 Q15.2 10.4 10 11 H8.8 Q11 9 11 6.6 V2.4 "
    "Q11 1.2 9.6 .9 Z",
    // V
    "M0 0 H7 V.9 Q5.9 1.1 6.4 2.2 L9.4 8 L12 2.2 Q12.4 1.1 10.9 .9 V0 H16 V.9 Q14.6 1.1 14 2.2 "
    "L8.8 12 H8.2 L2.2 2.2 Q1.6 1.1 0 .9 Z",
    // W
    "M0 0 H6.4 V.9 Q5.4 1.1 5.8 2.2 L8.6 8 L10.4 4.6 L9.4 2.2 Q8.9 1.1 8 .9 V0 H14.4 V.9 "
    "Q13.3 1.1 13.7 2.2 L16.5 8 L19.2 2.2 Q19.6 1.1 18.4 .9 V0 H23.5 V.9 Q22 1.1 21.4 2.2 L16 12 "
    "H15.4 L11.6 6 L8 12 H7.4 L2 2.2 Q1.4 1.1 0 .9 Z",
    // X
    "M0 0 H6.6 V.9 Q5.6 1.1 6.3 2 L8.2 4.4 L10 2.2 Q10.8 1.1 9 .9 V0 H14 V.9 Q12.4 1 11.2 2.2 "
    "L8.9 5.2 L12.6 9.4 Q13.6 10.1 14.4 10.1 V11 H7.4 V10.1 Q8.6 9.9 7.9 9 L6 6.7 L4 9.1 "
    "Q3.3 9.9 5 10.1 V11 H0 V10.1 Q1.6 9.9 2.7 8.8 L5.2 5.8 L1.8 1.8 Q1 1 0 .9 Z",
    // Y
    "M0 0 H3.6 Q5.4 2 6.4 4.8 L9.2 1.6 Q9.6 .9 8.8 .8 V0 H13.4 V.8 Q11.6 1 10.4 2.2 L6.8 6.6 V8.8 "
    "Q6.8 9.8 8 10.1 V11 H1.4 V10.1 Q2.6 9.8 2.6 8.8 V6 Q2.4 3 0 .8 Z",
    // Z
    "M1 0 H12.6 V.7 L4.9 10 H8.6 Q11.4 9.8 12.2 7.4 H13 V11 H0 V10.3 L8 1 H4.4 Q2 1.1 1.5 3.4 "
    "H.9 Z",
};

struct Point {
  float x = 0, y = 0;
};
using Outline = std::vector<Point>;

// The outlines `path` tells, their curves in short lines.
std::vector<Outline> outlines_of(std::string_view path) {
  constexpr int kSteps = 12;
  std::vector<Outline> out;
  size_t at = 0;
  const auto number = [&] {
    while (at < path.size() && path[at] == ' ') at++;
    const bool below = at < path.size() && path[at] == '-';
    at += below ? 1 : 0;
    float v = 0, place = 0;  // place: what the next digit after the point is worth
    for (; at < path.size(); at++) {
      const char c = path[at];
      if (c == '.')
        place = 0.1f;
      else if (c < '0' || c > '9')
        break;
      else if (place > 0)
        v += static_cast<float>(c - '0') * place, place *= 0.1f;
      else
        v = v * 10 + static_cast<float>(c - '0');
    }
    return below ? -v : v;
  };
  while (at < path.size()) {
    const char op = path[at++];
    if (op == 'M') {
      const float x = number();
      out.push_back({{x, number()}});
    }
    if (out.empty() || op == 'M' || op == 'Z' || op == ' ') continue;
    Outline& o = out.back();
    const Point from = o.back();
    if (op == 'H') o.push_back({number(), from.y});
    if (op == 'V') o.push_back({from.x, number()});
    if (op == 'L') {
      const float x = number();
      o.push_back({x, number()});
    }
    if (op == 'Q') {
      Point by, to;
      by.x = number(), by.y = number(), to.x = number(), to.y = number();
      for (int k = 1; k <= kSteps; k++) {
        const float t = static_cast<float>(k) / kSteps, u = 1 - t;
        o.push_back({u * u * from.x + 2 * u * t * by.x + t * t * to.x,
                     u * u * from.y + 2 * u * t * by.y + t * t * to.y});
      }
    }
  }
  return out;
}

}  // namespace

ge::classic::ReliefLetter copper_letter(char c) {
  constexpr float kFine = 8;  // texels a px of the pack
  ge::classic::ReliefLetter out;
  if (c < 'A' || c > 'Z') return out;
  const std::vector<Outline> lines = outlines_of(kOutlines[static_cast<size_t>(c - 'A')]);
  Point low{99, 99}, high{-99, -99};
  for (const Outline& o : lines)
    for (const Point& p : o) {
      low = {std::min(low.x, p.x), std::min(low.y, p.y)};
      high = {std::max(high.x, p.x), std::max(high.y, p.y)};
    }
  out.w = static_cast<int>(std::lround((high.x - low.x) * kFine));
  out.h = static_cast<int>(std::lround((high.y - low.y) * kFine));
  out.in.reserve(static_cast<size_t>(out.w) * static_cast<size_t>(out.h));
  for (int y = 0; y < out.h; y++) {
    const float py = low.y + (static_cast<float>(y) + 0.5f) / kFine;
    std::vector<float> cuts;  // where the row crosses an outline
    for (const Outline& o : lines)
      for (size_t k = 0; k < o.size(); k++) {
        const Point a = o[k], b = o[(k + 1) % o.size()];
        if ((a.y <= py) != (b.y <= py))
          cuts.push_back(a.x + (b.x - a.x) * (py - a.y) / (b.y - a.y));
      }
    std::sort(cuts.begin(), cuts.end());
    for (int x = 0; x < out.w; x++) {
      const float px = low.x + (static_cast<float>(x) + 0.5f) / kFine;
      const auto over =
          std::count_if(cuts.begin(), cuts.end(), [px](float cut) { return cut < px; });
      out.in.push_back(over % 2 != 0 ? 1 : 0);
    }
  }
  return out;
}

std::vector<float> outline_cover(std::string_view path, int w, int h, float d) {
  constexpr int kRows = 8;  // lines a pixel; along a line the cover is exact
  std::vector<float> out(static_cast<size_t>(w) * static_cast<size_t>(h), 0);
  const std::vector<Outline> lines = outlines_of(path);
  std::vector<float> cuts;
  for (int s = 0; s < h * kRows; s++) {
    const float py = (static_cast<float>(s) + 0.5f) / kRows / d;
    cuts.clear();
    for (const Outline& o : lines)
      for (size_t k = 0; k < o.size(); k++) {
        const Point a = o[k], b = o[(k + 1) % o.size()];
        if ((a.y <= py) != (b.y <= py))
          cuts.push_back((a.x + (b.x - a.x) * (py - a.y) / (b.y - a.y)) * d);
      }
    std::sort(cuts.begin(), cuts.end());
    float* row = &out[static_cast<size_t>(s / kRows) * static_cast<size_t>(w)];
    for (size_t k = 0; k + 1 < cuts.size(); k += 2) {
      const float from = std::max(0.0f, cuts[k]), to = std::min(static_cast<float>(w), cuts[k + 1]);
      for (int x = static_cast<int>(from); static_cast<float>(x) < to; x++)
        row[x] += std::max(0.0f, std::min(to, static_cast<float>(x + 1)) -
                                     std::max(from, static_cast<float>(x))) /
                  kRows;
    }
  }
  return out;
}

}  // namespace shooters_edge::menu
