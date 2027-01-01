// Following an ink's outline, cutting its steps, and filling it (letters_traced.hpp).
//
// ge:summary The letter tracer: inks told apart, outlines followed and cut, filled and shaded
// ge:keywords trace_glyph trace_glyph_sheet outline ring side step corner cut coverage shade ink
// ge:skill classic enhance
// ge:test tests/shooters_edge_enhance_letters_test.cpp
#include "shooters_edge/classic/letters_traced.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <span>
#include <utility>
#include <vector>

#include "shooters_edge/classic/letters_cursor.hpp"

namespace ge::classic {

namespace {

constexpr int kSide = 16;        // glyphs across a sheet, and down it
constexpr int kFine = 4;         // samples across a drawn pixel, and down it
constexpr float kTip = 0.10f;    // how much of a corner's tip is taken off, in texels
constexpr float kBend = 0.5f;    // how far along a side a slight turn starts to bend
constexpr float kReach = 1.5f;   // how far a texel's shade spreads, in texels
constexpr float kNotch = 0.9f;   // a notch's texel is darker than this share of those beside it
constexpr float kShadow = 0.6f;  // a shadow is darker than this share of its letter's darkest texel

struct Point {
  float x = 0, y = 0;
};
Point operator+(Point a, Point b) { return {a.x + b.x, a.y + b.y}; }
Point operator-(Point a, Point b) { return {a.x - b.x, a.y - b.y}; }
Point operator*(Point a, float k) { return {a.x * k, a.y * k}; }
float length(Point a) { return std::sqrt(a.x * a.x + a.y * a.y); }

// The texels of one ink in a glyph, with a margin of `kMargin` texels that say what lies past it.
constexpr int kMargin = 2;
struct Shape {
  int w = 0, h = 0;  // the glyph's
  std::vector<uint8_t> in;
  Shape(int width, int height)
      : w(width), h(height), in(size_t(width + 2 * kMargin) * size_t(height + 2 * kMargin)) {}
  size_t at(int x, int y) const {
    return size_t(y + kMargin) * size_t(w + 2 * kMargin) + size_t(x + kMargin);
  }
  bool has(int x, int y) const {
    if (x < -kMargin || y < -kMargin || x >= w + kMargin || y >= h + kMargin) return false;
    return in[at(x, y)] != 0;
  }
};

// Whether a glyph goes on past each of its sides.
struct Joins {
  bool across = false, down = false;
};

void run_on(Shape& s, Joins joins) {
  for (int y = -kMargin; y < s.h + kMargin; y++)
    for (int x = -kMargin; x < s.w + kMargin; x++) {
      const int cx = std::clamp(x, 0, s.w - 1), cy = std::clamp(y, 0, s.h - 1);
      if (cx == x && cy == y) continue;
      if ((cx != x && !joins.across) || (cy != y && !joins.down)) continue;
      s.in[s.at(x, y)] = s.in[s.at(cx, cy)];
    }
}

// A straight side of an outline: which way it goes (0 east, 1 south, 2 west, 3 north; the ink on
// its right), and how many texels.
struct Side {
  int way = 0, length = 0;
};
struct Ring {
  int x = 0, y = 0;  // where the first side starts
  std::vector<Side> sides;
};
constexpr int kDx[4] = {1, 0, -1, 0}, kDy[4] = {0, 1, 0, -1};

// Every outline of `s`. Two texels that touch by a corner alone are one stroke.
std::vector<Ring> outlines(const Shape& s) {
  const int x0 = -kMargin, y0 = -kMargin, across = s.w + 2 * kMargin + 1,
            down = s.h + 2 * kMargin + 1;
  // Whether a side one texel long leaves lattice point (x, y) that way.
  const auto leaves = [&](int x, int y, int way) {
    switch (way) {
      case 0:
        return s.has(x, y) && !s.has(x, y - 1);
      case 1:
        return s.has(x - 1, y) && !s.has(x, y);
      case 2:
        return s.has(x - 1, y - 1) && !s.has(x - 1, y);
      default:
        return s.has(x, y - 1) && !s.has(x - 1, y - 1);
    }
  };
  std::vector<uint8_t> walked(size_t(across) * size_t(down) * 4);
  const auto mark = [&](int x, int y, int way) -> uint8_t& {
    return walked[(size_t(y - y0) * size_t(across) + size_t(x - x0)) * 4 + size_t(way)];
  };
  std::vector<Ring> rings;
  for (int y = y0; y < y0 + down; y++)
    for (int x = x0; x < x0 + across; x++)
      for (int first = 0; first < 4; first++) {
        // Started at a corner, so its first side is whole.
        if (!leaves(x, y, first) || mark(x, y, first) != 0) continue;
        if (leaves(x - kDx[first], y - kDy[first], first)) continue;
        Ring ring{x, y, {}};
        int px = x, py = y, way = first;
        while (mark(px, py, way) == 0) {
          mark(px, py, way) = 1;
          if (ring.sides.empty() || ring.sides.back().way != way) ring.sides.push_back({way, 0});
          ring.sides.back().length++;
          px += kDx[way], py += kDy[way];
          // Left first: across a corner two texels share, the stroke goes on.
          for (const int turn : {3, 0, 1})
            if (leaves(px, py, (way + turn) % 4)) {
              way = (way + turn) % 4;
              break;
            }
        }
        rings.push_back(std::move(ring));
      }
  return rings;
}

// How deep a notch that is told by its shade alone goes into each texel of a letter, in texels; 0
// in most. Row after row, as wide as the glyph.
using Notches = std::vector<float>;

// The outline with its steps cut and its slight turns bent.
std::vector<Point> cut(const Ring& ring, const Shape& s, const Notches& notches) {
  const size_t n = ring.sides.size();
  const auto side = [&](size_t i) { return ring.sides[i % n]; };
  // Which way the outline turns after side `i`: true to the right, round the ink.
  const auto right = [&](size_t i) { return (side(i + 1).way - side(i).way + 4) % 4 == 1; };
  const auto between = [&](size_t i) { return right(i) != right(i + n - 1); };
  const auto one = [&](size_t i) { return side(i).length == 1 && between(i); };
  // The step up to a serif or a stub a texel thick is no slope: `end` is the stub's end, `past` the
  // side beyond it, `root` the one the stub stands on, `then` the side after `past`.
  const auto stub = [&](size_t end, size_t past, size_t root, size_t then) {
    const bool sticks_out = side(end).length == 1 && !between(end) && right(end);
    return sticks_out && !one(root) && (one(past) || (!between(past) && !one(then)));
  };
  // Nor are the sides of a stroke's end that stands out square. `end` is that end, `root` the side
  // it stands out from and `back` its other side, `over` and `on` the sides past those two:
  //   - a FOOT, past a side longer than itself (the stem of a p below its bowl): round a bend the
  //     sides grow shorter away from its end. One a texel wide has a straight back, else it is the
  //     tip of a slope (a comma's tail, the arm of a K);
  //   - a DROP, one texel left over at the end of a straight stroke two wide (under a T).
  const auto stands = [&](size_t end, size_t root, size_t back, size_t over, size_t on) {
    if (between(end) || !right(end)) return false;
    const int wide = side(end).length;
    if (side(root).length > wide) return wide > 1 || (side(back).length > 1 && !one(on));
    return wide == 1 && side(root).length == 1 && side(over).length > 2 && side(back).length > 2;
  };
  // A texel standing out ALONE from a straight side (the bar of a 4 past its stem) is square too,
  // and so is what goes on beside it.
  const auto alone = [&](size_t end) {
    return side(end).length == 1 && !between(end) && right(end) && one(end + 1) &&
           one(end + n - 1) && (side(end + 2).length > 1 || side(end + n - 2).length > 1);
  };
  const auto square = [&](size_t i) {
    const size_t back = i + 2 * n;  // so that sides before the first count from the last
    return stands(i + 1, back - 1, i + 2, back - 2, i + 3) ||
           stands(back - 1, i + 1, back - 2, i + 2, back - 3) || alone(i + 1) || alone(i + 2) ||
           alone(back - 1) || alone(back - 2);
  };
  const auto single = [&](size_t i) {
    return one(i) && !square(i) && !stub(i + 1, i + 2, i + n - 1, i + 3) &&
           !stub(i + n - 1, i + 2 * n - 2, i + 1, i + 2 * n - 3);
  };
  // A longer side between two single ones is a step too: a flatter stair.
  const auto step = [&](size_t i) {
    return single(i) || (side(i).length <= 3 && between(i) && single(i + 1) && single(i + n - 1));
  };
  // How much of side `i` goes to its corner with a step whose far side is `far`: in a stair as much
  // as the stair is flat, at a lone notch half a texel.
  const auto gives = [&](size_t i, size_t far) {
    const float most = step(far) ? 1.0f : 0.5f;
    return std::min({float(side(i).length) / 2, float(side(far).length) / 2, most});
  };
  // How far the slot that side `i` closes, from `from` on, goes on into the texel past its end: one
  // between a straight wall and a slope only, whose meeting is the point.
  const auto notch = [&](size_t i, Point from) {
    if (side(i).length > 2 || between(i) || right(i)) return 0.0f;
    const size_t back = i + n - 1;
    if (step(i + 1) == step(back) || side(step(back) ? i + 1 : back).length < 2) return 0.0f;
    const int way = side(i).way;
    // The texel past the end's own last one beside the straight wall.
    if (step(back))
      from = from + Point{float(kDx[way]), float(kDy[way])} * float(side(i).length - 1);
    const int x = int(from.x) - (way == 1 || way == 2), y = int(from.y) - (way == 2 || way == 3);
    if (x < 0 || y < 0 || x >= s.w || y >= s.h) return 0.0f;
    // A bar one texel thick is never cut into.
    if (!s.has(x + kDx[(way + 1) % 4], y + kDy[(way + 1) % 4])) return 0.0f;
    return notches[size_t(y) * size_t(s.w) + size_t(x)] * float(side(i).length);
  };
  std::vector<Point> corners;
  Point at{float(ring.x), float(ring.y)};
  for (size_t i = 0; i < n; i++) {
    const Point along{float(kDx[side(i).way]), float(kDy[side(i).way])};
    const Point next{float(kDx[side(i + 1).way]), float(kDy[side(i + 1).way])};
    at = at + along * float(side(i).length);
    float before = kTip, after = kTip;
    if (step(i) || step(i + 1)) {
      before = step(i) ? float(side(i).length) / 2 : gives(i, i + 2);
      after = step(i + 1) ? float(side(i + 1).length) / 2 : gives(i + 1, i + n - 1);
    }
    // A slot with a notch past its end comes to a point there, against its straight wall; the slope
    // that is its other wall runs on to it.
    const float ends = notch(i, at - along * float(side(i).length)), starts = notch(i + 1, at);
    if (ends <= 0) corners.push_back(at - along * before);
    if (ends > 0 && !step(i + 1)) after = 0;
    if (starts > 0) {
      if (!step(i)) before = 0;
      if (ends <= 0) corners.back() = at - along * before;
      corners.push_back(at + next * (step(i) ? float(side(i + 1).length) : 0.0f) + along * starts);
      continue;
    }
    corners.push_back(at + next * after);
  }
  // Points on top of each other go.
  std::vector<Point> line;
  for (const Point p : corners)
    if (line.empty() || length(p - line.back()) > 0.01f) line.push_back(p);
  while (line.size() > 1 && length(line.front() - line.back()) <= 0.01f) line.pop_back();
  if (line.size() < 3) return {};
  // A turn of less than about sixty degrees bends.
  std::vector<Point> out;
  for (size_t i = 0; i < line.size(); i++) {
    const Point p = line[i], in = p - line[(i + line.size() - 1) % line.size()],
                away = line[(i + 1) % line.size()] - p;
    const float a = length(in), b = length(away);
    const float straight = (in.x * away.x + in.y * away.y) / (a * b);
    const float reach = kBend * std::min(a, b);
    if (straight < 0.45f || straight > 0.999f || reach < 0.05f) {
      out.push_back(p);
      continue;
    }
    const Point from = p - in * (reach / a), to = p + away * (reach / b);
    for (int k = 0; k <= 4; k++) {
      const float t = float(k) / 4;
      out.push_back(from * ((1 - t) * (1 - t)) + p * (2 * t * (1 - t)) + to * (t * t));
    }
  }
  return out;
}

// How much of each pixel `s` covers, 0..1, the glyph drawn over `w` x `h` pixels.
std::vector<float> coverage(const Shape& s, const Notches& notches, int w, int h) {
  std::vector<float> out(size_t(w) * size_t(h));
  std::vector<std::vector<Point>> lines;
  for (const Ring& ring : outlines(s)) lines.push_back(cut(ring, s, notches));
  const float across = float(w) / float(s.w), fine = float(s.h) / float(h * kFine);
  std::vector<float> crossings;
  for (int row = 0; row < h * kFine; row++) {
    const float y = (float(row) + 0.5f) * fine;
    crossings.clear();
    for (const std::vector<Point>& line : lines)
      for (size_t i = 0; i < line.size(); i++) {
        const Point a = line[i], b = line[(i + 1) % line.size()];
        if ((a.y <= y) == (b.y <= y)) continue;
        crossings.push_back(a.x + (b.x - a.x) * (y - a.y) / (b.y - a.y));
      }
    std::sort(crossings.begin(), crossings.end());
    float* to = &out[size_t(row / kFine) * size_t(w)];
    for (size_t i = 0; i + 1 < crossings.size(); i += 2) {
      // Exact along the row, in pixels.
      const float from = std::clamp(crossings[i] * across, 0.0f, float(w)),
                  till = std::clamp(crossings[i + 1] * across, 0.0f, float(w));
      for (int x = int(from); x < w && float(x) < till; x++)
        to[x] += (std::min(till, float(x + 1)) - std::max(from, float(x))) / float(kFine);
    }
  }
  return out;
}

using Colour = std::array<float, 3>;

// The shade of an ink at a place: its texels' colours, the near ones most.
struct Shades {
  const assets::Image* from = nullptr;
  int x0 = 0, y0 = 0;
  const Shape* ink = nullptr;
  // False when no texel of the ink is near.
  bool at(float x, float y, Colour* out) const {
    Colour sum{};
    float all = 0;
    for (float reach : {kReach, 2 * kReach}) {
      const int r = int(reach) + 1, cx = int(std::floor(x)), cy = int(std::floor(y));
      for (int ty = std::max(cy - r, 0); ty <= std::min(cy + r, ink->h - 1); ty++)
        for (int tx = std::max(cx - r, 0); tx <= std::min(cx + r, ink->w - 1); tx++) {
          if (!ink->has(tx, ty)) continue;
          const float dx = float(tx) + 0.5f - x, dy = float(ty) + 0.5f - y;
          const float near = 1 - (dx * dx + dy * dy) / (reach * reach);
          if (near <= 0) continue;
          const float weight = near * near;
          const uint8_t* c =
              &from->rgba[(size_t(y0 + ty) * size_t(from->width) + size_t(x0 + tx)) * 4];
          for (size_t k = 0; k < 3; k++) sum[k] += weight * float(c[k]);
          all += weight;
        }
      if (all > 0) break;
    }
    if (all <= 0) return false;
    for (size_t k = 0; k < 3; k++) (*out)[k] = sum[k] / all;
    return true;
  }
};

float lightness(const uint8_t* c) {
  return 0.3f * float(c[0]) + 0.59f * float(c[1]) + 0.11f * float(c[2]);
}

// The lightness that parts the letter from its shadow: the middle of the widest gap between two
// neighbours whose darker one is a shadow's, else below every texel (one ink).
float parting(std::vector<float> lights) {
  std::sort(lights.begin(), lights.end());
  float widest = 0, at = -1;
  for (size_t i = 0; i + 1 < lights.size(); i++) {
    const float gap = lights[i + 1] - lights[i];
    if (gap > widest && lights[i] < kShadow * lights[i + 1])
      widest = gap, at = (lights[i + 1] + lights[i]) / 2;
  }
  return at;
}

// The notches of a letter whose texels are as light as `light` says. The hand that placed them had
// no half texel, so where a slot's point falls inside one (the armpit of an M) it is a shade
// between the letter's and the dark's: darker than every texel of the letter beside it, by as much
// of it as the point takes. Only one at a slot's end is read so (`cut`); elsewhere it is the
// metal's mottling.
Notches notches_of(const Shape& letter, const std::vector<float>& light, float dark) {
  Notches out(light.size());
  for (int y = 0; y < letter.h; y++)
    for (int x = 0; x < letter.w; x++) {
      if (!letter.has(x, y)) continue;
      const size_t i = size_t(y) * size_t(letter.w) + size_t(x);
      float least = 256;
      for (int k = 0; k < 4; k++) {
        const int nx = x + kDx[k], ny = y + kDy[k];
        if (nx < 0 || ny < 0 || nx >= letter.w || ny >= letter.h || !letter.has(nx, ny)) continue;
        least = std::min(least, light[size_t(ny) * size_t(letter.w) + size_t(nx)]);
      }
      if (least > 255 || light[i] > kNotch * least) continue;
      // A point's area is half its depth.
      const float taken = (least - light[i]) / std::max(least - dark, 1.0f);
      out[i] = std::clamp(2 * taken, 0.5f, 0.9f);
    }
  return out;
}

// A glyph's two inks: the letter, and the shadow it lies on when it has one (`two`).
struct Inks {
  Shape all, letter, shadow;
  bool two = false;
  bool empty() const {
    return std::ranges::none_of(all.in, [](uint8_t t) { return t != 0; });
  }
};

Inks inks_of(const assets::Image& from, int x0, int y0, int w, int h) {
  const auto texel = [&](int x, int y) {
    return &from.rgba[(size_t(y0 + y) * size_t(from.width) + size_t(x0 + x)) * 4];
  };
  Inks out{Shape(w, h), Shape(w, h), Shape(w, h)};
  std::vector<float> lights;
  for (int y = 0; y < h; y++)
    for (int x = 0; x < w; x++)
      if (texel(x, y)[3] > 127) lights.push_back(lightness(texel(x, y)));
  const float apart = parting(std::move(lights));
  for (int y = 0; y < h; y++)
    for (int x = 0; x < w; x++) {
      if (texel(x, y)[3] <= 127) continue;
      const bool dark = lightness(texel(x, y)) < apart;
      out.all.in[out.all.at(x, y)] = 1;
      (dark ? out.shadow : out.letter).in[out.all.at(x, y)] = 1;
      out.two = out.two || dark;
    }
  return out;
}

// The glyph of `from` at (x0, y0), `w` x `h` texels of `inks`, drawn into `to`.
void trace_into(const assets::Image& from, int x0, int y0, int w, int h, Inks inks, Joins joins,
                int scale, assets::Image* to) {
  const auto texel = [&](int x, int y) {
    return &from.rgba[(size_t(y0 + y) * size_t(from.width) + size_t(x0 + x)) * 4];
  };
  if (inks.empty()) return;
  auto& [all, letter, shadow, two] = inks;
  std::vector<float> light_of(size_t(w) * size_t(h));
  float darkest = 256;
  for (int y = 0; y < h; y++)
    for (int x = 0; x < w; x++) {
      const float light = lightness(texel(x, y));
      light_of[size_t(y) * size_t(w) + size_t(x)] = light;
      if (shadow.has(x, y)) darkest = std::min(darkest, light);
    }
  // A letter with no dark beside it has no shade between the two: its shades are its bevel's.
  const Notches notches = two ? notches_of(letter, light_of, darkest) : Notches(light_of.size());
  const Shades of_letter{&from, x0, y0, &letter}, of_shadow{&from, x0, y0, &shadow};
  run_on(all, joins);
  run_on(letter, joins);
  const std::vector<float> top = coverage(letter, notches, w * scale, h * scale);
  const std::vector<float> whole =
      two ? coverage(all, Notches(light_of.size()), w * scale, h * scale) : top;
  for (int y = 0; y < h * scale; y++)
    for (int x = 0; x < w * scale; x++) {
      const size_t i = size_t(y) * size_t(w * scale) + size_t(x);
      const float px = (float(x) + 0.5f) / float(scale), py = (float(y) + 0.5f) / float(scale);
      const float cover = std::max(top[i], whole[i]);
      Colour light{}, dark{};
      float share = 1;  // of the letter's ink in what is seen here
      const bool lit = of_letter.at(px, py, &light);
      if (two) {
        // Where the two outlines cut a step apart, what the letter leaves of its own texel is its.
        const bool own = letter.has(int(px), int(py));
        const bool shaded = of_shadow.at(px, py, &dark);
        share = cover > 0 ? top[i] / cover : (own ? 1.0f : 0.0f);
        if (!shaded) share = 1;
        if (!lit) share = 0;
      } else if (!lit) {
        continue;
      }
      uint8_t* out =
          &to->rgba[(size_t(y0 * scale + y) * size_t(to->width) + size_t(x0 * scale + x)) * 4];
      for (size_t k = 0; k < 3; k++)
        out[k] = uint8_t(std::lround(light[k] * share + dark[k] * (1 - share)));
      out[3] = uint8_t(std::lround(255 * std::clamp(cover, 0.0f, 1.0f)));
    }
}

// Whether a glyph's side meets the next one's: the pieces lines, boxes and sliders are built from
// are the sheet's first sixteen and the slider's three, in both of its sets; any other glyph that
// runs from one side of its cell to the other in the same rows (an underscore) goes on too.
Joins joins_of(const assets::Image& sheet, int code, int cw, int ch) {
  if ((code & 127) < 16) return {true, true};
  if (code >= 128 && code < 131) return {true, false};
  const int x0 = code % kSide * cw, y0 = code / kSide * ch;
  const auto seen = [&](int x, int y) {
    return sheet.rgba[(size_t(y0 + y) * size_t(sheet.width) + size_t(x0 + x)) * 4 + 3] > 127;
  };
  bool any = false, same = true;
  for (int y = 0; y < ch; y++) {
    any = any || seen(0, y);
    same = same && seen(0, y) == seen(cw - 1, y);
    for (int x = 0; x < cw; x++) same = same && seen(x, y) == seen(0, y);
  }
  return {any && same, false};
}

constexpr float kEdge = 0.75f;  // how wide a smooth letter's side is drawn, in drawn pixels

// The four weights of a cubic past four samples, `t` of the way between the middle two: near them
// rather than through them, so a slope's grey texels are one straight side and no scallops.
std::array<float, 4> cubic(float t) {
  const float u = 1 - t;
  const auto far = [](float v) { return v * v * (7.0f / 18 * v - 1.0f / 3); };
  const auto near = [](float v) { return 8.0f / 9 + v * v * (7.0f / 6 * v - 2); };
  return {far(u), near(t), near(u), far(t)};
}

// 0 to 1 with no speed at either end, and 0 below: a texel keeps its own colour over most of
// itself.
float eased(float v) { return v > 0 ? v * v * (3 - 2 * v) : 0; }

// A cell of a sheet whose letters fade at their sides: how much of a texel the letter covers says
// where in it the side runs, so the side is where the coverage between the texels crosses halfway
// from what is around it to what the stroke reaches.
void sharpen_into(const assets::Image& from, int x0, int y0, int w, int h, int scale,
                  assets::Image* to) {
  const auto texel = [&](int x, int y) {
    x = std::clamp(x, 0, w - 1), y = std::clamp(y, 0, h - 1);
    return &from.rgba[(size_t(y0 + y) * size_t(from.width) + size_t(x0 + x)) * 4];
  };
  // The least and the most a texel's neighbourhood covers.
  std::vector<float> least(size_t(w) * size_t(h)), most(least.size());
  for (int y = 0; y < h; y++)
    for (int x = 0; x < w; x++) {
      uint8_t lo = 255, hi = 0;
      for (int dy = -1; dy <= 1; dy++)
        for (int dx = -1; dx <= 1; dx++) {
          const uint8_t a = texel(x + dx, y + dy)[3];
          lo = std::min(lo, a), hi = std::max(hi, a);
        }
      const size_t i = size_t(y) * size_t(w) + size_t(x);
      least[i] = lo, most[i] = hi;
    }
  const auto smooth = [&](const std::vector<float>& of, int x, int y, float tx, float ty) {
    const auto at = [&](int ax, int ay) {
      return of[size_t(std::clamp(ay, 0, h - 1)) * size_t(w) + size_t(std::clamp(ax, 0, w - 1))];
    };
    return (at(x, y) * (1 - tx) + at(x + 1, y) * tx) * (1 - ty) +
           (at(x, y + 1) * (1 - tx) + at(x + 1, y + 1) * tx) * ty;
  };
  for (int y = 0; y < h * scale; y++)
    for (int x = 0; x < w * scale; x++) {
      const float px = (float(x) + 0.5f) / float(scale) - 0.5f,
                  py = (float(y) + 0.5f) / float(scale) - 0.5f;
      const int tx = int(std::floor(px)), ty = int(std::floor(py));
      const std::array<float, 4> across = cubic(px - float(tx)), down = cubic(py - float(ty));
      const std::array<float, 4> slope_x = cubic(px - float(tx) + 0.01f),
                                 slope_y = cubic(py - float(ty) + 0.01f);
      float cover = 0, gx = 0, gy = 0, weight = 0;
      Colour sum{}, plain{};
      for (int k = 0; k < 16; k++) {
        const size_t i = size_t(k % 4), j = size_t(k / 4);
        const int cx = tx - 1 + k % 4, cy = ty - 1 + k / 4;
        const uint8_t* c = texel(cx, cy);
        const float a = float(c[3]), share = across[i] * down[j];
        cover += share * a;
        gx += (slope_x[i] - across[i]) * down[j] * a * 100;
        gy += across[i] * (slope_y[j] - down[j]) * a * 100;
        // The colour of what is seen: the four texels around, so a pattern in the letter stays as
        // fine as it was painted, and those further off only where the four are clear.
        const float dx = std::fabs(float(cx) - px), dy = std::fabs(float(cy) - py);
        const float close =
            eased(1 - dx) * eased(1 - dy) + 0.01f * std::max(0.0f, 1 - (dx * dx + dy * dy) / 4);
        weight += close * a;
        for (size_t c3 = 0; c3 < 3; c3++) {
          sum[c3] += close * a * float(c[c3]);
          plain[c3] += share * float(c[c3]);
        }
      }
      const float lo = smooth(least, tx, ty, px - float(tx), py - float(ty)),
                  hi = smooth(most, tx, ty, px - float(tx), py - float(ty));
      float a = std::clamp(cover, 0.0f, 255.0f);
      // How far the side is, in drawn pixels.
      const float steep = std::sqrt(gx * gx + gy * gy) / float(scale);
      if (hi - lo > 24) {
        const float away = (cover - (lo + hi) / 2) / std::max(steep, 1.0f);
        const float part = std::clamp(0.5f + away / (2 * kEdge), 0.0f, 1.0f);
        a = lo + (hi - lo) * part;
      }
      uint8_t* out =
          &to->rgba[(size_t(y0 * scale + y) * size_t(to->width) + size_t(x0 * scale + x)) * 4];
      for (size_t k = 0; k < 3; k++)
        out[k] =
            uint8_t(std::lround(std::clamp(weight > 0 ? sum[k] / weight : plain[k], 0.0f, 255.0f)));
      out[3] = uint8_t(std::lround(a));
    }
}

// Whether a picture's letters fade at their sides: more than a few texels part seen through.
bool fades(const assets::Image& i) {
  size_t part = 0, seen = 0;
  for (size_t t = 3; t < i.rgba.size(); t += 4) {
    part += i.rgba[t] > 24 && i.rgba[t] < 232;
    seen += i.rgba[t] > 24;
  }
  return part * 20 > seen;
}

// A cell's rim, one drawn pixel wide, cleared on the sides the glyph does not run on past. A cell
// is drawn filtered, which mixes half a pixel of the cells around it into its own sides: a letter
// that stands on its cell's top would show as a thin line under the letter above it in the sheet.
constexpr int kLeastRim = 4;  // below, a pixel is too much of a texel to give up

struct Cell {
  int x = 0, y = 0, w = 0, h = 0;
};

void clear_rim(const Cell& cell, Joins joins, assets::Image* out) {
  const auto clear = [&](int x, int y) {
    out->rgba[(size_t(y) * size_t(out->width) + size_t(x)) * 4 + 3] = 0;
  };
  for (int x = cell.x; x < cell.x + cell.w && !joins.down; x++)
    clear(x, cell.y), clear(x, cell.y + cell.h - 1);
  for (int y = cell.y; y < cell.y + cell.h && !joins.across; y++)
    clear(cell.x, y), clear(cell.x + cell.w - 1, y);
}

// THE SHEET'S SECOND SET, its lower half: the same letters over again in another colour, each
// redrawn by hand, so now and then a texel of one is a shade off and parts its letter from its
// shadow elsewhere, or not at all. The first set is the plainer one, and both are drawn by its
// shape: a word and its highlight differ in colour alone.
constexpr int kSecond = kSide * kSide / 2;
constexpr int kFirstLetter = 33;  // the signs before it differ from set to set
constexpr int kRedrawn = 6;       // more texels apart than this, and it is another glyph

// The second set's letter parted from its shadow as its twin's is, when it is the same letter.
void part_as(const Inks& twin, Inks* own) {
  int apart = 0;
  for (size_t i = 0; i < own->all.in.size(); i++) {
    apart += (own->all.in[i] != 0) != (twin.all.in[i] != 0);
    if (twin.letter.in[i] != 0 && own->all.in[i] == 0) return;
  }
  if (apart > kRedrawn || twin.empty()) return;
  own->letter = twin.letter;
  own->two = false;
  for (size_t i = 0; i < own->all.in.size(); i++) {
    own->shadow.in[i] = own->all.in[i] != 0 && own->letter.in[i] == 0 ? 1 : 0;
    own->two = own->two || own->shadow.in[i] != 0;
  }
}

// The brackets round a chosen word, the sheet's 16 and 17 (and the second set's): a bright bar with
// two short arms round a dark inside, shaded from one to the other. Told apart, the bar keeps its
// edge.
constexpr int kBracket = 16, kCursor = 13;  // and the arrowhead (letters_cursor.hpp)

void part_bracket(bool opens, Inks* own) {
  const Shape& all = own->all;
  int top = all.h, bottom = -1, left = all.w, right = -1;
  for (int y = 0; y < all.h; y++)
    for (int x = 0; x < all.w; x++)
      if (all.has(x, y))
        top = std::min(top, y), bottom = y, left = std::min(left, x), right = std::max(right, x);
  const int bar = opens ? left : right, arm = opens ? right : left;
  if (bottom - top < 4 || right - left < 4 || all.has(arm, (top + bottom) / 2)) return;
  for (int y = top; y <= bottom; y++)
    if (!all.has(bar, y)) return;
  own->two = true;
  for (int y = 0; y < all.h; y++)
    for (int x = 0; x < all.w; x++) {
      const bool bright = all.has(x, y) && (x == bar || y == top || y == bottom);
      own->letter.in[all.at(x, y)] = bright ? 1 : 0;
      own->shadow.in[all.at(x, y)] = all.has(x, y) && !bright ? 1 : 0;
    }
}

// The second set's letters are one colour, lighter and darker, and so are their shadows; a texel of
// another (the nearest the palette had) is a stain when it is large, and one much lighter than the
// rest a spot. Such a one takes its ink's colour at its own lightness.
constexpr float kStain = 0.035f;  // how far a colour's shares may lie from its ink's
constexpr float kOther = 0.16f;   // a letter further off than this is meant to be another colour
constexpr float kSpot = 1.35f;    // how many times as light as its ink a texel may be

void even_out(std::span<const Inks> second, Shape Inks::*ink, int cw, int ch,
              assets::Image* sheet) {
  const auto each = [&](auto what) {
    for (size_t k = 0; k < second.size(); k++) {
      const int code = kSecond + kFirstLetter + int(k);
      for (int y = 0; y < ch; y++)
        for (int x = 0; x < cw; x++)
          if ((second[k].*ink).has(x, y))
            what(&sheet->rgba[(size_t(code / kSide * ch + y) * size_t(sheet->width) +
                               size_t(code % kSide * cw + x)) *
                              4]);
    }
  };
  Colour mean{};
  float count = 0;
  each([&](const uint8_t* c) {
    for (size_t k = 0; k < 3; k++) mean[k] += float(c[k]);
    count += 1;
  });
  const float whole = mean[0] + mean[1] + mean[2];
  if (whole <= 0) return;
  const float light = (0.3f * mean[0] + 0.59f * mean[1] + 0.11f * mean[2]) / count;
  each([&](uint8_t* c) {
    const float own = lightness(c), all = std::max(float(c[0]) + float(c[1]) + float(c[2]), 1.0f);
    float off = 0;
    for (size_t k = 0; k < 3; k++)
      off = std::max(off, std::fabs(float(c[k]) / all - mean[k] / whole));
    if (ink == &Inks::letter && off > kOther) return;
    if (off <= kStain && own <= kSpot * light) return;
    for (size_t k = 0; k < 3; k++)
      c[k] = uint8_t(std::lround(std::min(
          255.0f, mean[k] / count / std::max(light, 1.0f) * std::min(own, kSpot * light))));
  });
}

}  // namespace

assets::Image trace_glyph_sheet(const assets::Image& painted, int scale) {
  assets::Image sheet = painted;
  assets::Image out{sheet.width * scale, sheet.height * scale, {}};
  out.rgba.assign(size_t(out.width) * size_t(out.height) * 4, 0);
  const int cw = sheet.width / kSide, ch = sheet.height / kSide;
  const bool soft = fades(sheet);
  std::vector<Inks> inks;
  if (!soft) {
    for (int code = 0; code < kSide * kSide; code++)
      inks.push_back(inks_of(sheet, code % kSide * cw, code / kSide * ch, cw, ch));
    for (size_t code = kSecond + kFirstLetter; code < inks.size(); code++)
      part_as(inks[code - kSecond], &inks[code]);
    for (const int code : {kBracket, kBracket + 1, kSecond + kBracket, kSecond + kBracket + 1})
      part_bracket(code % 2 == 0, &inks[size_t(code)]);
    for (Shape Inks::*ink : {&Inks::letter, &Inks::shadow})
      even_out(std::span(inks).subspan(kSecond + kFirstLetter), ink, cw, ch, &sheet);
  }
  for (int code = 0; code < kSide * kSide; code++) {
    const int x = code % kSide * cw, y = code / kSide * ch;
    const Joins joins = joins_of(sheet, code, cw, ch);
    if (!soft && code % kSecond == kCursor && cw == ch && draw_cursor(sheet, x, y, cw, scale, &out))
      continue;
    if (soft)
      sharpen_into(sheet, x, y, cw, ch, scale, &out);
    else
      trace_into(sheet, x, y, cw, ch, std::move(inks[size_t(code)]), joins, scale, &out);
    if (scale >= kLeastRim) clear_rim({x * scale, y * scale, cw * scale, ch * scale}, joins, &out);
  }
  return out;
}

assets::Image trace_glyph(const assets::Image& glyph, int scale) {
  assets::Image out{glyph.width * scale, glyph.height * scale, {}};
  out.rgba.assign(size_t(out.width) * size_t(out.height) * 4, 0);
  if (fades(glyph))
    sharpen_into(glyph, 0, 0, glyph.width, glyph.height, scale, &out);
  else
    trace_into(glyph, 0, 0, glyph.width, glyph.height,
               inks_of(glyph, 0, 0, glyph.width, glyph.height), {}, scale, &out);
  return out;
}

std::vector<float> trace_shape(std::span<const uint8_t> in, int w, int h, int out_w, int out_h) {
  Shape s(w, h);
  for (int y = 0; y < h; y++)
    for (int x = 0; x < w; x++) s.in[s.at(x, y)] = in[size_t(y) * size_t(w) + size_t(x)];
  return coverage(s, Notches(size_t(w) * size_t(h)), out_w, out_h);
}

}  // namespace ge::classic
