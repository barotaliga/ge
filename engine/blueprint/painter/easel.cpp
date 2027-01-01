// The easel's noises, shapes and marks (easel.hpp).
//
// ge:summary The painter's noise bank, its shapes as distances, and raising, grooving, dressing
// ge:keywords easel noise bank voronoi cells streak ridge sdf box star gear bevel dress stencil
// ge:skill textures
// ge:test tests/blueprint_painter_test.cpp
#include "blueprint/painter/easel.hpp"

#include <algorithm>
#include <cmath>

#include "core/libm/libm.hpp"
#include "core/parallel.hpp"

namespace ge::blueprint::painter {

namespace libm = core::libm;

float sine(float turns) {
  return static_cast<float>(libm::sin(static_cast<double>(turns) * 6.283185307179586));
}
float cosine(float turns) {
  return static_cast<float>(libm::cos(static_cast<double>(turns) * 6.283185307179586));
}

float Dice::size(float lo, float hi) {
  const double a = libm::log(static_cast<double>(lo)), b = libm::log(static_cast<double>(hi));
  return static_cast<float>(libm::exp(a + (b - a) * core::next(rng)));
}

Lab paint(const Shade& c) {
  return {c.light, c.chroma * cosine(c.hue / 360.0f), c.chroma * sine(c.hue / 360.0f)};
}

namespace {

float hash01(uint32_t x, uint32_t y, uint32_t seed) {
  uint32_t h = x * 0x8da6b343u ^ y * 0xd8163841u ^ seed * 0xcb1ab31fu;
  h = (h ^ (h >> 13)) * 0x5bd1e995u;
  h = (h ^ (h >> 15)) * 0x27d4eb2fu;
  return static_cast<float>((h ^ (h >> 14)) & 0xffffffu) / 16777216.0f;
}

// One octave of value noise, `px` by `py` texels a cell.
void octave(Plane& p, float px, float py, float amount, uint32_t seed) {
  const int nx = std::max(1, static_cast<int>(kTexels / px)),
            ny = std::max(1, static_cast<int>(kTexels / py));
  std::vector<int> ix(kSide);
  std::vector<float> fx(kSide);
  for (int x = 0; x < kSide; ++x) {
    const float u = (static_cast<float>(x) + 0.5f) * static_cast<float>(nx) / kSide;
    ix[static_cast<size_t>(x)] = static_cast<int>(u);
    const float t = u - std::floor(u);
    fx[static_cast<size_t>(x)] = t * t * (3 - 2 * t);
  }
  for (int y = 0; y < kSide; ++y) {
    const float v = (static_cast<float>(y) + 0.5f) * static_cast<float>(ny) / kSide;
    const int j = static_cast<int>(v);
    float t = v - std::floor(v);
    t = t * t * (3 - 2 * t);
    std::vector<float> row(static_cast<size_t>(nx) + 1);
    for (int i = 0; i <= nx; ++i)
      row[static_cast<size_t>(i)] =
          mix(hash01(static_cast<uint32_t>(i % nx), static_cast<uint32_t>(j), seed),
              hash01(static_cast<uint32_t>(i % nx), static_cast<uint32_t>((j + 1) % ny), seed), t);
    for (int x = 0; x < kSide; ++x) {
      const size_t i = static_cast<size_t>(ix[static_cast<size_t>(x)]);
      p.at(x, y) += amount * (mix(row[i], row[i + 1], fx[static_cast<size_t>(x)]) - 0.5f);
    }
  }
}

void even_out(Plane& p) {
  const float m = mean_of(p), d = deviation_of(p) + 1e-6f;
  for (float& x : p.v) x = (x - m) / d;
}

Cells cells_of(float size, float crooked, uint32_t seed) {
  Cells c;
  c.size = size;
  c.near = c.gap = c.tone = c.lean = Plane(kSide, kSide);
  const int n = std::max(2, static_cast<int>(kTexels / size));
  const float cell = static_cast<float>(kTexels) / static_cast<float>(n);
  for (int y = 0; y < kSide; ++y)
    for (int x = 0; x < kSide; ++x) {
      const float px = (static_cast<float>(x) + 0.5f) * kPixel,
                  py = (static_cast<float>(y) + 0.5f) * kPixel;
      const int cx = static_cast<int>(px / cell), cy = static_cast<int>(py / cell);
      float best = 1e9f, bx = 0, by = 0;
      uint32_t bi = 0, bj = 0;
      const auto middle = [&](int i, int j, float& mx, float& my) {
        const uint32_t u = static_cast<uint32_t>(wrap(i, n)), v = static_cast<uint32_t>(wrap(j, n));
        mx = (static_cast<float>(i) + 0.5f + crooked * (hash01(u, v, seed) - 0.5f)) * cell - px;
        my = (static_cast<float>(j) + 0.5f + crooked * (hash01(u, v, seed + 7) - 0.5f)) * cell - py;
      };
      for (int j = cy - 1; j <= cy + 1; ++j)
        for (int i = cx - 1; i <= cx + 1; ++i) {
          float mx, my;
          middle(i, j, mx, my);
          const float d = mx * mx + my * my;
          if (d < best)
            best = d, bx = mx, by = my, bi = static_cast<uint32_t>(wrap(i, n)),
            bj = static_cast<uint32_t>(wrap(j, n));
        }
      float gap = 1e9f;
      for (int j = cy - 2; j <= cy + 2; ++j)
        for (int i = cx - 2; i <= cx + 2; ++i) {
          float mx, my;
          middle(i, j, mx, my);
          const float ex = mx - bx, ey = my - by, e = ex * ex + ey * ey;
          if (e < 1e-6f) continue;
          gap = std::min(gap, 0.5f * ((mx + bx) * ex + (my + by) * ey) / std::sqrt(e));
        }
      const size_t k = c.near.index(x, y);
      c.near.v[k] = std::sqrt(best);
      c.gap.v[k] = gap;
      c.tone.v[k] = hash01(bi, bj, seed + 13);
      c.lean.v[k] =
          -(bx * (hash01(bi, bj, seed + 17) - 0.5f) + by * (hash01(bi, bj, seed + 19) - 0.5f)) * 2;
    }
  return c;
}

Bank make_bank() {
  Bank b;
  b.cloud.resize(12, Plane(kSide, kSide));
  b.grit.resize(6, Plane(kSide, kSide));
  b.streak.resize(8, Plane(kSide, kSide));
  b.ridge.resize(6, Plane(kSide, kSide));
  b.cells.resize(14);
  core::parallel_bands(
      b.cloud.size() + b.grit.size() + b.streak.size() + b.ridge.size() + b.cells.size(),
      [&](size_t lo, size_t hi) {
        for (size_t k = lo; k < hi; ++k) {
          size_t i = k;
          const uint32_t seed = static_cast<uint32_t>(k) * 101 + 5;
          if (i < b.cloud.size()) {
            float a = 1, p = i % 3 == 0 ? 32.0f : (i % 3 == 1 ? 16.0f : 8.0f);
            const float gain = 0.5f + 0.1f * static_cast<float>(i % 4);
            while (p >= 0.5f) {
              octave(b.cloud[i], p, p, a, seed + static_cast<uint32_t>(p * 4));
              p /= 2, a *= gain;
            }
            even_out(b.cloud[i]);
            continue;
          }
          i -= b.cloud.size();
          if (i < b.grit.size()) {
            float a = 1, p = i % 2 ? 2.0f : 4.0f;
            while (p >= 0.25f) {
              octave(b.grit[i], p, p, a, seed + static_cast<uint32_t>(p * 4));
              p /= 2, a *= 0.75f;
            }
            even_out(b.grit[i]);
            continue;
          }
          i -= b.grit.size();
          if (i < b.streak.size()) {
            float a = 1, p = 1;
            const float across = i % 2 ? 4.0f : 8.0f, along = i % 4 < 2 ? 64.0f : 16.0f;
            while (p <= across * 4) {
              octave(b.streak[i], across / p, along / (p > 4 ? 4.0f : p), a,
                     seed + static_cast<uint32_t>(p));
              p *= 2, a *= 0.75f;
            }
            even_out(b.streak[i]);
            continue;
          }
          i -= b.streak.size();
          if (i < b.ridge.size()) {
            float a = 1, p = i % 2 ? 16.0f : 8.0f;
            while (p >= 0.5f) {
              Plane one(kSide, kSide);
              octave(one, p, p, 1, seed + static_cast<uint32_t>(p * 4));
              for (size_t q = 0; q < one.v.size(); ++q) b.ridge[i].v[q] -= a * std::fabs(one.v[q]);
              p /= 2, a *= 0.55f;
            }
            even_out(b.ridge[i]);
            continue;
          }
          i -= b.ridge.size();
          constexpr float kSizes[7] = {2.6f, 4.0f, 5.5f, 8.0f, 11.0f, 16.0f, 22.0f};
          b.cells[i] = cells_of(kSizes[i % 7], i < 7 ? 0.95f : 0.55f, seed);
        }
      });
  return b;
}

}  // namespace

const Bank& bank() {
  static const Bank& b = *new Bank(make_bank());  // never destroyed, like Reader::standard
  return b;
}

Dip dip(Dice& d, const std::vector<Plane>& from) {
  return {&from[static_cast<size_t>(d.whole(0, static_cast<int>(from.size()) - 1))],
          d.whole(0, kSide - 1), d.whole(0, kSide - 1), false};
}

Shape settled(Shape s) {
  s.c = cosine(s.turn);
  s.s = sine(s.turn);
  return s;
}

Shape box_of(const Rect& r, float corner, Form form) {
  Shape s;
  s.form = form;
  s.x = 0.5f * (r.x0 + r.x1), s.y = 0.5f * (r.y0 + r.y1);
  s.hx = 0.5f * r.w(), s.hy = 0.5f * r.h();
  s.r = std::min(corner, 0.999f * std::min(s.hx, s.hy));
  return s;
}

float Shape::reach() const {
  if (form == Form::stroke) return hx + hy;
  if (turn == 0 || form == Form::ellipse) return std::max(hx, hy);
  return std::sqrt(hx * hx + hy * hy);
}

float Shape::distance(float px, float py) const {
  const float u = c * px + s * py, v = c * py - s * px;
  switch (form) {
    case Form::box: {
      const float qx = std::fabs(u) - hx + r, qy = std::fabs(v) - hy + r;
      const float ax = std::max(qx, 0.0f), ay = std::max(qy, 0.0f);
      return std::sqrt(ax * ax + ay * ay) + std::min(std::max(qx, qy), 0.0f) - r;
    }
    case Form::cut: {
      const float qx = std::fabs(u) - hx, qy = std::fabs(v) - hy;
      return std::max(std::max(qx, qy), (qx + qy + r) * 0.70710678f);
    }
    case Form::ellipse: {
      const float k = std::sqrt((u / hx) * (u / hx) + (v / hy) * (v / hy));
      const float g = std::sqrt(u * u / (hx * hx * hx * hx) + v * v / (hy * hy * hy * hy)) + 1e-6f;
      return k * (k - 1) / g;
    }
    case Form::stroke: {
      const float ax = std::max(std::fabs(u) - hx, 0.0f);
      return std::sqrt(ax * ax + v * v) - hy;
    }
    case Form::wedge: {  // a trapezium: full width at the bottom, `r` of it at the top
      const float t = clamp01((v + hy) / (2 * hy));
      const float half = hx * mix(r, 1.0f, t), lean = hx * (1 - r) / (2 * hy);
      return std::max((std::fabs(u) - half) / std::sqrt(1 + lean * lean), std::fabs(v) - hy);
    }
    case Form::star:
    case Form::gear: {
      const float far = std::sqrt(u * u + v * v);
      const float n = static_cast<float>(points);
      const float t =
          static_cast<float>(libm::atan2(static_cast<double>(u), static_cast<double>(-v))) /
          6.2831853f * n;
      const float f = std::fabs(t - std::floor(t + 0.5f)) * 2;  // 0 on a tip, 1 between
      if (form == Form::gear) return (far - hx * mix(1.0f, r, ramp(0.4f, 0.6f, f)));
      return (far - 1 / mix(1 / hx, 1 / (hx * r), f)) * mix(0.5f, 1.0f, r);
    }
  }
  return 1;
}

float bevelled(Bevel b, float t) {
  t = clamp01(t);
  switch (b) {
    case Bevel::chamfer:
      return t;
    case Bevel::round:
      return std::sqrt(std::max(0.0f, 1 - (1 - t) * (1 - t)));
    case Bevel::cove:
      return 1 - std::sqrt(std::max(0.0f, 1 - t * t));
    case Bevel::soft:
      return t * t * (3 - 2 * t);
    case Bevel::step:
      return 0.5f * ramp(0.0f, 0.3f, t) + 0.5f * ramp(0.7f, 1.0f, t);
  }
  return t;
}

Easel::Easel()
    : z(kSide, kSide),
      rough(kSide, kSide, 0.7f),
      metal(kSide, kSide),
      shine(kSide, kSide),
      colour(kSide, kSide),
      kind(static_cast<size_t>(kSide) * kSide, 0) {}

void Easel::raise(const Shape& s, float h, float width, Bevel b, bool level) {
  width = std::max(width, 1.5f * kPixel);
  float floor_ = 0;
  if (level) {
    const int x = static_cast<int>(s.x * kFine) & (kSide - 1),
              y = static_cast<int>(s.y * kFine) & (kSide - 1);
    floor_ = z.at(x, y);
  }
  each(s, s.ragged * 3, [&](size_t i, float d, int, int) {
    if (d >= 0) return;
    const float t = bevelled(b, -d / width);
    z.v[i] = level ? mix(z.v[i], floor_ + h, t) : z.v[i] + h * t;
  });
}

void Easel::groove(const Shape& s, float half, float depth) {
  each(s, half + 3 * s.ragged, [&](size_t i, float d, int, int) {
    const float t = std::fabs(d) / half;
    if (t < 1) z.v[i] -= depth * (1 - t * t);
  });
}

void Easel::dress(const Shape& s, const Coat& c, float tone) {
  each(s, kPixel + 3 * s.ragged, [&](size_t i, float d, int x, int y) {
    const float in = clamp01(0.5f - d * kFine);
    if (in <= 0) return;
    const float w1 = c.first_from > 5
                         ? 0
                         : ramp(c.first_from - c.soft, c.first_from + c.soft, c.first_at.at(x, y));
    const float w2 = c.second_from > 5 ? 0
                                       : ramp(c.second_from - c.soft, c.second_from + c.soft,
                                              c.second_at.at(x, y));
    Lab p = c.base + (c.second - c.base) * w1;
    p = p + (c.third - p) * w2;
    const float broad = c.tone_at.at(x, y), fine = c.fine_at.at(x, y);
    const float k =
        std::max(0.15f, 1 + (tone + c.tone * broad + c.fine * fine) / std::max(0.2f, p.l));
    p = p * k;
    colour.set(i, colour.get(i) * (1 - in) + p * in);
    z.v[i] += in * (c.bump * broad + c.fine_bump * fine + c.second_bump * w2);
    rough.v[i] =
        mix(rough.v[i], clamp01(mix(c.rough, c.second_rough, w2) - 0.4f * c.fine * fine), in);
    metal.v[i] = mix(metal.v[i], mix(c.metal, c.second_metal, w2), in);
    if (in > 0.5f) kind[i] = static_cast<uint8_t>(c.kind), shine.v[i] = 0;
  });
}

void Easel::stencil(const Shape& s, Lab c, float strength) {
  each(s, kPixel + 3 * s.ragged, [&](size_t i, float d, int, int) {
    const float in = clamp01(0.5f - d * kFine) * strength;
    if (in <= 0) return;
    const Lab was = colour.get(i);
    // Paint keeps the grain that shows through it.
    colour.set(i, was * (1 - in) + (c + Lab{0.3f * (was.l - 0.4f), 0, 0}) * in);
    metal.v[i] *= 1 - 0.8f * in;
  });
}

}  // namespace ge::blueprint::painter
