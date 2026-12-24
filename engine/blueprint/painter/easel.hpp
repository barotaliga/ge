// THE EASEL: what the painter works on. A tile of kTexels a side held kFine times finer, with the
// height, the paint and the material of every point, and the marks that change them: shapes given
// as distances, raised or sunk with a bevel, and dressed in a material. Everything wraps.
//
// ge:summary The painter's canvas: distance shapes raised, sunk and dressed on a wrapping tile
// ge:keywords easel painter canvas sdf shape bevel emboss groove material noise bank synthetic
// ge:skill textures
// ge:test tests/blueprint_painter_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "blueprint/colour.hpp"
#include "blueprint/material.hpp"
#include "blueprint/plane.hpp"
#include "core/prng.hpp"

namespace ge::blueprint::painter {

inline constexpr int kTexels = 64, kFine = 8, kSide = kTexels * kFine;
inline constexpr float kPixel = 1.0f / kFine;  // texels

// Two draws never share a call's arguments or a product: C++ leaves which comes first to the
// compiler, and a seed's texture would differ by machine. Braces go left to right: paint({...}).
struct Dice {
  core::Rng rng;
  float unit() { return static_cast<float>(core::next(rng)); }
  float in(float lo, float hi) { return lo + (hi - lo) * unit(); }
  // Log-even between the two: small sizes as often as large ones.
  float size(float lo, float hi);
  int whole(int lo, int hi) { return core::int_in(rng, lo, hi); }
  bool chance(float p) { return unit() < p; }
};

float sine(float turns);
float cosine(float turns);
// A colour by lightness, chroma and hue (degrees, OKLab's circle).
struct Shade {
  float light, chroma, hue;
};
Lab paint(const Shade& c);

// Tiling noises made once and dipped into at random places: zero mean, unit deviation.
struct Cells {
  Plane near;      // distance to the cell's middle, texels
  Plane gap;       // distance to the border, texels
  Plane tone;      // 0..1, one value a cell
  Plane lean;      // a plane through each cell, tilted its own way
  float size = 0;  // texels
};
struct Bank {
  std::vector<Plane> cloud;   // broad to fine
  std::vector<Plane> grit;    // texel size and finer
  std::vector<Plane> streak;  // long down the tile, narrow across
  std::vector<Plane> ridge;   // sharp crests
  std::vector<Cells> cells;
};
const Bank& bank();

// A place in one of the bank's planes: shifted, and turned a quarter when asked.
struct Dip {
  const Plane* plane = nullptr;
  int dx = 0, dy = 0;
  bool turned = false;
  float at(int x, int y) const {
    const int u = (x + dx) & (kSide - 1), v = (y + dy) & (kSide - 1);
    return turned ? plane->v[plane->index(v, u)] : plane->v[plane->index(u, v)];
  }
};
Dip dip(Dice& d, const std::vector<Plane>& from);

enum class Form : uint8_t { box, cut, ellipse, stroke, wedge, star, gear };

struct Shape {
  Form form = Form::box;
  float x = 0, y = 0;    // the middle, texels
  float hx = 1, hy = 1;  // half its size; a stroke: hx half its length, hy half its width
  float r = 0;           // corner: rounded (box) or cut off (cut); a star's or gear's inner share
  float turn = 0;        // turns
  int points = 5;        // a star's tips, a gear's teeth
  float ragged = 0;      // texels its outline strays by the noise
  Dip stray;
  float distance(float px, float py) const;  // from the middle; negative inside
  float reach() const;                       // the half side of a square round it
  float c = 1, s = 0;                        // set by `settled`
};
Shape settled(Shape s);

struct Rect {
  float x0, y0, x1, y1;
  float w() const { return x1 - x0; }
  float h() const { return y1 - y0; }
  Rect inset(float d) const { return {x0 + d, y0 + d, x1 - d, y1 - d}; }
};
Shape box_of(const Rect& r, float corner, Form form = Form::box);

enum class Bevel : uint8_t { chamfer, round, cove, soft, step };
float bevelled(Bevel b, float t);

// A surface: its colours, how they lie over one another, its bumps and how it takes light.
struct Coat {
  Kind kind = Kind::unknown;
  Lab base, second, third;
  Dip first_at, second_at, tone_at, fine_at;
  float first_from = 9, second_from = 9, soft = 0.3f;  // where the noise passes this, that colour
  float tone = 0, fine = 0;                            // lightness, by the noises
  float bump = 0, fine_bump = 0, second_bump = 0;      // texels
  float rough = 0.7f, metal = 0;
  float second_rough = 0.9f, second_metal = 0;
};

struct Easel {
  Plane z, rough, metal, shine;  // shine: a lamp, lit by itself
  LabPlanes colour;
  std::vector<uint8_t> kind;
  Easel();

  // Calls f(index, distance, px, py) on every point within `margin` texels of the shape.
  template <class F>
  void each(const Shape& s, float margin, const F& f);

  // Lifts (or sinks) the shape by `h` with a bevel `width` wide inside its outline. `level`: its
  // top is made flat again, whatever lay under it.
  void raise(const Shape& s, float h, float width, Bevel b, bool level);
  // A line of `half` width along the outline, `depth` deep.
  void groove(const Shape& s, float half, float depth);
  void dress(const Shape& s, const Coat& c, float tone = 0);
  // Paint alone: no height, no change of what it is made of but the metal under it is hidden.
  void stencil(const Shape& s, Lab c, float strength);
};

template <class F>
void Easel::each(const Shape& s, float margin, const F& f) {
  const float reach = s.reach() + margin;
  int half = static_cast<int>(reach * kFine) + 1;
  int from = -half, to = half;
  if (half * 2 >= kSide) from = -kSide / 2, to = kSide / 2 - 1;
  const int mx = static_cast<int>(std::floor(s.x * kFine)),
            my = static_cast<int>(std::floor(s.y * kFine));
  const float ox = (static_cast<float>(mx) + 0.5f) * kPixel - s.x,
              oy = (static_cast<float>(my) + 0.5f) * kPixel - s.y;
  for (int j = from; j <= to; ++j)
    for (int i = from; i <= to; ++i) {
      const float d =
          s.distance(ox + static_cast<float>(i) * kPixel, oy + static_cast<float>(j) * kPixel);
      if (d > margin) continue;
      const int x = (mx + i) & (kSide - 1), y = (my + j) & (kSide - 1);
      const float stray = s.ragged > 0 ? s.ragged * s.stray.at(x, y) : 0.0f;
      f(static_cast<size_t>(y) * kSide + static_cast<size_t>(x), d + stray, x, y);
    }
}

}  // namespace ge::blueprint::painter
