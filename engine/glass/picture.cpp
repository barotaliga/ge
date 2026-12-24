// The window pictures' reader (picture.hpp).
//
// ge:summary Defines read_picture: coat, etching, streaks and slopes off a painted window
// ge:keywords glass read_picture median-colour chroma streak-field mask-smoothing piece-labels
// ge:skill render textures
// ge:test tests/glass_picture_test.cpp
#include "glass/picture.hpp"

#include <algorithm>
#include <cmath>

namespace ge::glass {

namespace {

double ease(double a, double b, double v) {
  const double t = std::clamp((v - a) / (b - a), 0.0, 1.0);
  return t * t * (3 - 2 * t);
}

<<<<<<< HEAD
=======
// Where column `x` of row `y` lies in rows of `w`.
size_t cell(int x, int y, int w) {
  return static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x);
}

>>>>>>> origin/main
// A field over the picture, wrapping round at its edges.
struct Field {
  int w = 0, h = 0;
  std::vector<double> v;
<<<<<<< HEAD
  Field(int w_, int h_, double fill = 0) : w(w_), h(h_), v(static_cast<size_t>(w_ * h_), fill) {}
  static int wrap(int i, int n) { return ((i % n) + n) % n; }
  double& at(int x, int y) { return v[static_cast<size_t>(wrap(y, h) * w + wrap(x, w))]; }
  double at(int x, int y) const { return v[static_cast<size_t>(wrap(y, h) * w + wrap(x, w))]; }
=======
  Field(int w_, int h_, double fill = 0) : w(w_), h(h_), v(cell(0, h_, w_), fill) {}
  static int wrap(int i, int n) { return ((i % n) + n) % n; }
  double& at(int x, int y) { return v[cell(wrap(x, w), wrap(y, h), w)]; }
  double at(int x, int y) const { return v[cell(wrap(x, w), wrap(y, h), w)]; }
>>>>>>> origin/main
};

template <class F>
Field each(const Field& like, F&& f) {
  Field out(like.w, like.h);
  for (int y = 0; y < like.h; y++)
    for (int x = 0; x < like.w; x++) out.at(x, y) = f(x, y);
  return out;
}

// The mean over (2 rx + 1) x (2 ry + 1) texels.
Field mean(const Field& f, int rx, int ry) {
  const Field rows = each(f, [&](int x, int y) {
    double sum = 0;
    for (int i = -rx; i <= rx; i++) sum += f.at(x + i, y);
    return sum / (2 * rx + 1);
  });
  return each(f, [&](int x, int y) {
    double sum = 0;
    for (int j = -ry; j <= ry; j++) sum += rows.at(x, y + j);
    return sum / (2 * ry + 1);
  });
}

// The largest (or the least) within `r`.
Field widest(const Field& f, int r, bool most) {
  auto pick = [&](double a, double b) { return most ? std::max(a, b) : std::min(a, b); };
  const Field rows = each(f, [&](int x, int y) {
    double m = f.at(x, y);
    for (int i = -r; i <= r; i++) m = pick(m, f.at(x + i, y));
    return m;
  });
  return each(f, [&](int x, int y) {
    double m = rows.at(x, y);
    for (int j = -r; j <= r; j++) m = pick(m, rows.at(x, y + j));
    return m;
  });
}

double median(std::vector<double> v) {
  const auto mid = v.begin() + static_cast<std::ptrdiff_t>(v.size() / 2);
  std::nth_element(v.begin(), mid, v.end());
  return *mid;
}

// `kGrow` times larger, through a cubic B-spline: no texel's corner is left in it.
Field grown(const Field& f) {
  constexpr int g = kGrow;
  auto weights = [](double t, double w[4]) {
    const double u = 1 - t;
    w[0] = u * u * u / 6;
    w[1] = (3 * t * t * t - 6 * t * t + 4) / 6;
    w[2] = (3 * u * u * u - 6 * u * u + 4) / 6;
    w[3] = t * t * t / 6;
  };
  Field rows(f.w * g, f.h), out(f.w * g, f.h * g);
  for (int k = 0; k < g; k++) {
    const double at = (k + 0.5) / g - 0.5;
    const int base = at < 0 ? -1 : 0;
    double w[4];
    weights(at - base, w);
    for (int y = 0; y < f.h; y++)
      for (int x = 0; x < f.w; x++)
        for (int i = 0; i < 4; i++) rows.at(x * g + k, y) += w[i] * f.at(x + base + i - 1, y);
  }
  for (int k = 0; k < g; k++) {
    const double at = (k + 0.5) / g - 0.5;
    const int base = at < 0 ? -1 : 0;
    double w[4];
    weights(at - base, w);
    for (int y = 0; y < f.h; y++)
      for (int x = 0; x < out.w; x++)
        for (int i = 0; i < 4; i++) out.at(x, y * g + k) += w[i] * rows.at(x, y + base + i - 1);
  }
  return out;
}

// A grown mask with its outline drawn sharp again, where it is `at` (lower keeps a lone texel).
Field sharp(const Field& mask, double soft = 0.22, double at = 0.5) {
  const Field g = grown(mask);
  return each(g, [&](int x, int y) { return ease(at - soft, at + soft, g.at(x, y)); });
}

uint8_t byte(double v) {
  return static_cast<uint8_t>(std::floor(std::clamp(v, 0.0, 1.0) * 255 + 0.5));
}

double to_linear(double c) { return c <= 0.04045 ? c / 12.92 : c * c * (0.75 + 0.25 * c); }

// The slopes of a grown height field, into the form map's rg.
void slopes_into(std::vector<uint8_t>& form, const Field& height, double steep) {
  for (int y = 0; y < height.h; y++) {
    for (int x = 0; x < height.w; x++) {
      const double sx = (height.at(x + 1, y) - height.at(x - 1, y)) * steep;
      const double sy = (height.at(x, y + 1) - height.at(x, y - 1)) * steep;
<<<<<<< HEAD
      uint8_t* o = &form[static_cast<size_t>(y * height.w + x) * 4];
=======
      uint8_t* o = &form[cell(x, y, height.w) * 4];
>>>>>>> origin/main
      o[0] = byte(0.5 - sx / (2 * kSteepest));
      o[1] = byte(0.5 - sy / (2 * kSteepest));
    }
  }
}

struct Source {
  Field r, g, b, light;
  Source(std::span<const uint8_t> px, int w, int h) : r(w, h), g(w, h), b(w, h), light(w, h) {
    for (size_t i = 0; i < r.v.size(); i++) {
      r.v[i] = px[i * 4] / 255.0;
      g.v[i] = px[i * 4 + 1] / 255.0;
      b.v[i] = px[i * 4 + 2] / 255.0;
      light.v[i] = 0.3 * r.v[i] + 0.59 * g.v[i] + 0.11 * b.v[i];
    }
  }
};

void coat_into(Picture& p, const Source& s, const Field& cover) {
  const Field r = grown(s.r), g = grown(s.g), b = grown(s.b);
  p.coat.resize(size_t{p.width} * p.height * 4);
  for (size_t i = 0; i < r.v.size(); i++) {
    p.coat[i * 4] = byte(r.v[i]);
    p.coat[i * 4 + 1] = byte(g.v[i]);
    p.coat[i * 4 + 2] = byte(b.v[i]);
    p.coat[i * 4 + 3] = byte(cover.v[i]);
  }
}

double chroma_gap(const double a[3], const double b[3]) {
  const double sa = a[0] + a[1] + a[2] + 0.06, sb = b[0] + b[1] + b[2] + 0.06;
  double gap = 0;
  for (int k = 0; k < 3; k++) gap = std::max(gap, std::fabs(a[k] / sa - b[k] / sb));
  return gap;
}

double saturation(const double c[3]) {
  const double hi = std::max({c[0], c[1], c[2]}), lo = std::min({c[0], c[1], c[2]});
  return (hi - lo) / (hi + 0.03);
}

// a / b to the nearest whole number, halves away from 0, so both ends of a slanted way step alike.
int nearest(int a, int b) { return (a < 0 ? a - b / 2 : a + b / 2) / b; }

// THE LINES DRAWN IN A FIELD: how far a texel's own line stands out of what is round it, along
// whichever of eight ways it stands out most. A scratch, a wire or a crack one texel wide keeps its
// depth, and a dither, which has no way of its own, comes to nothing.
Field drawn_lines(const Field& f) {
  constexpr int kReach = 4;
  constexpr int kWays[8][2] = {{4, 0}, {4, 2}, {4, 4}, {2, 4}, {0, 4}, {-2, 4}, {-4, 4}, {-4, 2}};
  const Field round = mean(f, kReach, kReach);
  return each(f, [&](int x, int y) {
    double best = 0;
    for (const auto& way : kWays) {
      double sum = 0;
      for (int i = -kReach; i <= kReach; i++) {
        sum += f.at(x + nearest(way[0] * i, kReach), y + nearest(way[1] * i, kReach));
      }
      const double out = sum / (2 * kReach + 1) - round.at(x, y);
      if (std::fabs(out) > std::fabs(best)) best = out;
    }
    return best;
  });
}

// The parts of a mask, side by side or corner to corner, each kept or dropped whole by `keep`
// (its texels' places in the field).
template <class F>
void whole_parts(Field& mask, F&& keep) {
  std::vector<uint8_t> seen(mask.v.size(), 0);
  std::vector<size_t> part;
  for (size_t start = 0; start < mask.v.size(); start++) {
    if (seen[start] != 0 || mask.v[start] < 0.5) continue;
    part = {start};
    seen[start] = 1;
    for (size_t k = 0; k < part.size(); k++) {
      const int x = static_cast<int>(part[k]) % mask.w, y = static_cast<int>(part[k]) / mask.w;
      for (int j = -1; j <= 1; j++) {
        for (int i = -1; i <= 1; i++) {
<<<<<<< HEAD
          const auto at =
              static_cast<size_t>(Field::wrap(y + j, mask.h) * mask.w + Field::wrap(x + i, mask.w));
=======
          const size_t at = cell(Field::wrap(x + i, mask.w), Field::wrap(y + j, mask.h), mask.w);
>>>>>>> origin/main
          if (seen[at] != 0 || mask.v[at] < 0.5) continue;
          seen[at] = 1;
          part.push_back(at);
        }
      }
    }
    if (!keep(part))
      for (const size_t i : part) mask.v[i] = 0;
  }
}

void read_clear(Picture& p, const Source& raw, int h) {
  const Field r = mean(raw.r, 1, 1), g = mean(raw.g, 1, 1), b = mean(raw.b, 1, 1);
  const double body[3] = {median(r.v), median(g.v), median(b.v)};
  const double body_sat = saturation(body);
  const double body_light = 0.3 * body[0] + 0.59 * body[1] + 0.11 * body[2];
  // THE TINT: the body's own hue, most of its depth left out (a pane is paler than its paint).
  const double top = std::max({body[0], body[1], body[2], 1e-3});
  for (int k = 0; k < 3; k++)
    p.tint[k] = static_cast<float>(0.62 + 0.38 * to_linear(body[k] / top));

  // PAINT: a hue of its own, deep where the glass is not; a drop of it may be one texel.
  const Field paint = each(r, [&](int x, int y) {
    const double c[3] = {raw.r.at(x, y), raw.g.at(x, y), raw.b.at(x, y)};
    return ease(0.11, 0.19, chroma_gap(c, body)) *
           ease(body_sat + 0.15, body_sat + 0.35, saturation(c));
  });
  // STREAKS run down the picture: what a column keeps over a long way (the paint left out). What
  // is left is drawn on it.
  const Field bare = each(r, [&](int x, int y) {
    return raw.light.at(x, y) * (1 - paint.at(x, y)) + body_light * paint.at(x, y);
  });
  const Field run = mean(bare, 0, std::max(2, h / 5));
  const double run_mid = median(run.v);
  const Field left = each(run, [&](int x, int y) { return bare.at(x, y) - run.at(x, y); });
  // ETCHED: lines drawn in the glass, and a greyer patch in coloured glass with such lines in it.
  const Field lines = drawn_lines(left);
  std::vector<double> size;
<<<<<<< HEAD
=======
  size.reserve(lines.v.size());
>>>>>>> origin/main
  for (const double v : lines.v) size.push_back(std::fabs(v));
  const double busy = std::max(median(std::move(size)) * 2.4, 0.01 + body_light * 0.03);
  const Field drawn = each(run, [&](int x, int y) {
    return ease(busy, busy * 1.6, std::fabs(lines.at(x, y))) * (1 - paint.at(x, y));
  });
  Field patch = each(run, [&](int x, int y) {
    const double c[3] = {r.at(x, y), g.at(x, y), b.at(x, y)};
    return body_sat > 0.2 && saturation(c) < 0.55 * body_sat ? 1.0 : 0.0;
  });
  patch = widest(widest(patch, 1, false), 1, true);  // threads between spots cut
  whole_parts(patch, [&](const std::vector<size_t>& part) {
    double lined = 0;
    for (const size_t i : part) lined += drawn.v[i];
    return part.size() > 24 && lined > 0.25 * static_cast<double>(part.size());
  });
  // ITS OUTLINE. A carved shape is painted embossed: grey, with a dark stroke along one side and a
  // light one along the other. The dark stroke is the glass's own again, so the shape ends at it.
  std::vector<double> greys;
  for (size_t i = 0; i < patch.v.size(); i++)
    if (patch.v[i] > 0.5) greys.push_back(raw.light.v[i]);
  const size_t crumb = 11 + greys.size() / 90;  // what is smaller is dither, not a stroke
  const double grey = greys.empty() ? 1 : median(std::move(greys));
  const Field near_patch = widest(patch, 5, true), room = widest(patch, 1, true);
  Field shape = each(run, [&](int x, int y) {
    const double c[3] = {raw.r.at(x, y), raw.g.at(x, y), raw.b.at(x, y)};
    return room.at(x, y) * ease(0.62, 0.86, raw.light.at(x, y) / grey) *
           (1 - ease(0.6, 0.9, saturation(c) / std::max(body_sat, 0.05)));
  });
  whole_parts(shape, [&](const std::vector<size_t>& part) { return part.size() > crumb; });
  const Field round_it = mean(shape, 1, 1);  // its stair steps drawn out into slants
  shape = each(run, [&](int x, int y) { return 0.45 * shape.at(x, y) + 0.55 * round_it.at(x, y); });
  const Field etched = each(run, [&](int x, int y) {
    return std::max(shape.at(x, y), drawn.at(x, y) * (1 - near_patch.at(x, y)));
  });
  const Field coat = sharp(paint, 0.14, 0.32), runs = grown(run), ground = sharp(etched, 0.3);
  p.form.resize(size_t{p.width} * p.height * 4);
  // The form: the drawn lines as heights, and the paint standing on top.
  // A carved shape is cut at a slant all round, and its light strokes are ridges.
  const Field cut = mean(shape, 1, 1);
  const Field height = grown(each(run, [&](int x, int y) {
    const double line = std::clamp(lines.at(x, y) / (body_light + 0.12), -0.6, 0.6);
    return line * etched.at(x, y) * (1 - 0.5 * shape.at(x, y)) + 0.45 * cut.at(x, y) +
           0.25 * paint.at(x, y);
  }));
  slopes_into(p.form, height, 1.5);
  for (size_t i = 0; i < ground.v.size(); i++) {
    p.form[i * 4 + 2] = byte(ground.v[i]);
    p.form[i * 4 + 3] = byte(std::max(runs.v[i] - run_mid, 0.0) * 4 + 0.12);
  }
  coat_into(p, raw, coat);
}

constexpr double kOneGlass = 0.13;  // two texels of one piece differ in hue by less

// The pieces of glass between a painted window's leads, numbered from 1; 0: lead, frame or wall.
std::vector<uint32_t> pieces_of(const Source& s, const Field& bright, uint32_t& count) {
  const int w = bright.w, h = bright.h;
  std::vector<uint32_t> label(bright.v.size(), 0);
  std::vector<int> walk;
  count = 0;
  for (int y0 = 0; y0 < h; y0++) {
    for (int x0 = 0; x0 < w; x0++) {
<<<<<<< HEAD
      const auto start = static_cast<size_t>(y0 * w + x0);
=======
      const size_t start = cell(x0, y0, w);
>>>>>>> origin/main
      if (label[start] != 0 || bright.v[start] < 0.5) continue;
      const uint32_t mark = ++count;
      bool border = false;
      walk = {static_cast<int>(start)};
      label[start] = mark;
      for (size_t k = 0; k < walk.size(); k++) {
        const int x = walk[k] % w, y = walk[k] / w;
        border = border || x == 0 || y == 0 || x == w - 1 || y == h - 1;
        const int next[4][2] = {{x + 1, y}, {x - 1, y}, {x, y + 1}, {x, y - 1}};
        for (const auto& q : next) {
          if (q[0] < 0 || q[1] < 0 || q[0] >= w || q[1] >= h) continue;
          const int i = q[1] * w + q[0];
          const auto at = static_cast<size_t>(i);
          if (label[at] != 0 || bright.v[at] < 0.5) continue;
          const auto from = static_cast<size_t>(walk[k]);
          const double a[3] = {s.r.v[from], s.g.v[from], s.b.v[from]};
          const double b[3] = {s.r.v[at], s.g.v[at], s.b.v[at]};
          if (chroma_gap(a, b) > kOneGlass) continue;
          label[at] = mark;
          walk.push_back(i);
        }
      }
      // What reaches the picture's edge is the frame round the window or the wall it is set in.
      if (border || walk.size() < 4)
        for (const int i : walk) label[static_cast<size_t>(i)] = ~0u;
    }
  }
  for (uint32_t& l : label)
    if (l == ~0u) l = 0;
  return label;
}

double scatter(uint32_t n, uint32_t salt) {  // -1 .. 1, a piece's own
  uint32_t v = n * 2654435761u ^ (salt * 2246822519u + 0x9e3779b9u);
  v = (v ^ (v >> 15)) * 2246822519u;
  v = (v ^ (v >> 13)) * 3266489917u;
  return ((v ^ (v >> 16)) & 0xffff) / 32767.5 - 1;
}

void read_painted(Picture& p, const Source& s, int w, int h) {
  // A lead is nearly black whatever stands beside it; a deep red piece is dark but not that dark.
  const Field value = each(
      s.light, [&](int x, int y) { return std::max({s.r.at(x, y), s.g.at(x, y), s.b.at(x, y)}); });
  const Field most = widest(value, 3, true);
  const Field bright = each(most, [&](int x, int y) {
    return value.at(x, y) > std::clamp(0.42 * most.at(x, y), 0.06, 0.2) ? 1.0 : 0.0;
  });
  uint32_t count = 0;
  std::vector<uint32_t> label = pieces_of(s, bright, count);
  // The pieces of one window lie a lead apart. Bright spots of the frame's carving lie by
  // themselves: only the great clusters are windows.
<<<<<<< HEAD
  Field near = each(
      most, [&](int x, int y) { return label[static_cast<size_t>(y * w + x)] != 0 ? 1.0 : 0.0; });
=======
  Field near = each(most, [&](int x, int y) { return label[cell(x, y, w)] != 0 ? 1.0 : 0.0; });
>>>>>>> origin/main
  near = widest(near, 2, true);
  size_t greatest = 0;
  whole_parts(near, [&](const std::vector<size_t>& part) {
    greatest = std::max(greatest, part.size());
    return true;
  });
  whole_parts(near, [&](const std::vector<size_t>& part) { return part.size() * 4 > greatest; });
  for (size_t i = 0; i < label.size(); i++)
    if (near.v[i] < 0.5) label[i] = 0;
  Field glass(w, h);
  std::vector<uint8_t> seen(size_t{count} + 1, 0);
  for (size_t i = 0; i < label.size(); i++) {
    glass.v[i] = label[i] != 0 ? 1.0 : 0.0;
    if (label[i] != 0) seen[label[i]] = 1;
  }
  for (const uint8_t f : seen) p.pieces += f;
  const Field pane = sharp(glass, 0.28);
  // Each piece a little domed toward its leads, and set in them askew.
  const Field height = grown(mean(glass, 1, 1));
  p.form.resize(size_t{p.width} * p.height * 4);
  slopes_into(p.form, height, 0.55);
  for (int y = 0; y < pane.h; y++) {
    for (int x = 0; x < pane.w; x++) {
      // The piece this texel is in, or the nearest one's: the leads cover the seam.
      const int cx = x / static_cast<int>(kGrow), cy = y / static_cast<int>(kGrow);
<<<<<<< HEAD
      uint32_t mark = label[static_cast<size_t>(cy * w + cx)];
      for (int j = -1; j <= 1 && mark == 0; j++)
        for (int i = -1; i <= 1 && mark == 0; i++)
          mark = label[static_cast<size_t>(Field::wrap(cy + j, h) * w + Field::wrap(cx + i, w))];
      uint8_t* o = &p.form[static_cast<size_t>(y * pane.w + x) * 4];
=======
      uint32_t mark = label[cell(cx, cy, w)];
      for (int j = -1; j <= 1 && mark == 0; j++)
        for (int i = -1; i <= 1 && mark == 0; i++)
          mark = label[cell(Field::wrap(cx + i, w), Field::wrap(cy + j, h), w)];
      uint8_t* o = &p.form[cell(x, y, pane.w) * 4];
>>>>>>> origin/main
      if (mark != 0) {
        for (uint32_t k = 0; k < 2; k++) {
          const double lean = scatter(mark, k + 1) * 0.02;
          o[k] = byte(o[k] / 255.0 + lean / (2 * kSteepest));
        }
      }
      o[2] = byte(0.5 + 0.5 * scatter(mark, 3));
      o[3] = byte(pane.at(x, y));
    }
  }
  coat_into(p, s, Field(pane.w, pane.h));
}

}  // namespace

Picture read_picture(std::span<const uint8_t> rgba, uint32_t width, uint32_t height, Read how) {
  Picture p;
  if (width == 0 || height == 0 || rgba.size() < size_t{width} * height * 4) return p;
  p.width = width * kGrow;
  p.height = height * kGrow;
  const int w = static_cast<int>(width), h = static_cast<int>(height);
  const Source s(rgba, w, h);
  if (how == Read::clear)
    read_clear(p, s, h);
  else
    read_painted(p, s, w, h);
  return p;
}

}  // namespace ge::glass
