// The structure's steps (structure.hpp).
//
// ge:summary Region fields grown, standout texels cored back in, lines redrawn, the grain left over
// ge:keywords structure coring residual back-projection grain deviation blueprint
// ge:skill textures
// ge:test tests/blueprint_grow_test.cpp
#include "blueprint/structure.hpp"

#include <algorithm>
#include <cmath>

#include "blueprint/field.hpp"
#include "blueprint/flow.hpp"
#include "core/libm/libm.hpp"
#include "core/parallel.hpp"

namespace ge::blueprint {
namespace {
LabPlanes left_over(const LabPlanes& source, const LabPlanes& drawing, int scale) {
  LabPlanes r(source.l.w, source.l.h);
  const Plane small[3] = {shrunk(drawing.l, scale), shrunk(drawing.a, scale),
                          shrunk(drawing.b, scale)};
  for (size_t i = 0; i < r.l.v.size(); ++i) {
    r.l.v[i] = source.l.v[i] - small[0].v[i];
    r.a.v[i] = source.a.v[i] - small[1].v[i];
    r.b.v[i] = source.b.v[i] - small[2].v[i];
  }
  return r;
}

// Grown so that shrinking it gives `p` back: the smooth growing's loss put in beforehand.
Plane grown_true(const Plane& p, int scale) {
  Plane ask = p;
  for (int pass = 0; pass < 4; ++pass) {
    const Plane got = shrunk(grown(ask, scale), scale);
    for (size_t i = 0; i < ask.v.size(); ++i) ask.v[i] += 0.9f * (p.v[i] - got.v[i]);
  }
  return grown(ask, scale);
}

// The middle value of the 7 x 7 texels around each: what is usual there, whatever stands in it.
Plane usual(const Plane& p) {
  Plane out(p.w, p.h);
  float box[49];
  for (int y = 0; y < p.h; ++y)
    for (int x = 0; x < p.w; ++x) {
      int n = 0;
      for (int j = -3; j <= 3; ++j)
        for (int i = -3; i <= 3; ++i) box[n++] = p.wrapped(x + i, y + j);
      std::nth_element(box, box + 24, box + 49);
      out.at(x, y) = box[24];
    }
  return out;
}

// A texel's line was a thinner, stronger one before it was averaged into the texel: each ridge of
// what is added is drawn in towards its crest and deepened there.
void add_thin(LabPlanes& to, const LabPlanes& what, int scale) {
  const Plane l = grown_true(what.l, scale), a = grown_true(what.a, scale),
              b = grown_true(what.b, scale);
  Plane power(l.w, l.h);
  for (size_t i = 0; i < power.v.size(); ++i) power.v[i] = l.v[i] * l.v[i];
  power = blurred(power, 0.75f * static_cast<float>(scale));
  for (size_t i = 0; i < power.v.size(); ++i) {
    const float crest = std::fabs(l.v[i]) / (std::sqrt(power.v[i]) + 0.006f);
    const float k = std::min(2.2f, 0.25f + 0.85f * crest * crest);
    to.l.v[i] += l.v[i] * k;
    to.a.v[i] += a.v[i] * mix(1.0f, k, 0.4f);
    to.b.v[i] += b.v[i] * mix(1.0f, k, 0.4f);
  }
}

Plane size_of(const LabPlanes& r) {
  Plane size(r.l.w, r.l.h);
  for (size_t i = 0; i < size.v.size(); ++i) {
    const Lab d = r.get(i);
    size.v[i] = std::sqrt(dot(d, d));
  }
  return size;
}

// What of `r` the grain is unlikely to have made: a texel by its own size, or a row of texels by
// its mean (a mean of n grains is sqrt(n) smaller), which then stands for the texel. The rest 0.
LabPlanes drawn_by_hand(const LabPlanes& r, const Plane& noise, int arm) {
  const int w = noise.w, h = noise.h;
  LabPlanes out(w, h);
  constexpr int kWays = 8;
  constexpr float kWay[kWays][2] = {{1, 0}, {1, 0.5f},  {1, 1},  {0.5f, 1},
                                    {0, 1}, {-0.5f, 1}, {-1, 1}, {-1, 0.5f}};
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x) {
      const size_t i = noise.index(x, y);
      const Lab here = r.get(i);
      const float unit = noise.v[i] + 0.004f;
      float most = 0;
      Lab row{0, 0, 0};
      for (const auto& way : kWay) {
        Lab sum = here;
        for (int k = -arm; k <= arm; ++k) {
          if (k == 0) continue;
          const float t = static_cast<float>(k);
          sum = sum + r.get(noise.index(wrap(x + static_cast<int>(std::lround(t * way[0])), w),
                                        wrap(y + static_cast<int>(std::lround(t * way[1])), h)));
        }
        const float n = static_cast<float>(2 * arm + 1);
        const float size = std::sqrt(dot(sum, sum) / n) / unit;
        // The texel itself must lean the row's way.
        const float with = dot(sum, here) / (std::sqrt(dot(sum, sum) * dot(here, here)) + 1e-9f);
        const float score = size * ramp(-0.2f, 0.5f, with);
        if (score > most) most = score, row = sum * (1.0f / n);
      }
      const float alone = ramp(2.4f, 4.0f, std::sqrt(dot(here, here)) / unit);
      const float lined = ramp(2.2f, 3.4f, most);
      out.set(i, here * alone + row * ((1 - alone) * lined));
    }
  return out;
}
}  // namespace

LabPlanes undithered(const LabPlanes& source) {
  const int w = source.l.w, h = source.l.h;
  const Plane guide = blurred(source.l, 0.45f);
  // Hue averaged near and wide, never across a strong step of light.
  LabPlanes near = source, wide = source;
  constexpr int kReach = 4;
  float near_fall[kReach + 1], wide_fall[kReach + 1];
  for (int i = 0; i <= kReach; ++i) {
    const double d = i;
    near_fall[i] = static_cast<float>(core::libm::exp(-d * d / (2 * 0.85 * 0.85)));
    wide_fall[i] = static_cast<float>(core::libm::exp(-d * d / (2 * 2.2 * 2.2)));
  }
  core::parallel_bands(static_cast<size_t>(h), [&](size_t lo, size_t hi) {
    for (int y = static_cast<int>(lo); y < static_cast<int>(hi); ++y)
      for (int x = 0; x < w; ++x) {
        const size_t i = source.l.index(x, y);
        float a[2] = {0, 0}, b[2] = {0, 0}, n[2] = {0, 0};
        for (int j = -kReach; j <= kReach; ++j)
          for (int k = -kReach; k <= kReach; ++k) {
            const size_t t = source.l.index(wrap(x + k, w), wrap(y + j, h));
            const float d = guide.v[t] - guide.v[i];
            const float like = 1.0f / (1.0f + d * d * 900.0f);
            const float q[2] = {like * near_fall[std::abs(j)] * near_fall[std::abs(k)],
                                like * wide_fall[std::abs(j)] * wide_fall[std::abs(k)]};
            for (int c = 0; c < 2; ++c)
              a[c] += q[c] * source.a.v[t], b[c] += q[c] * source.b.v[t], n[c] += q[c];
          }
        near.a.v[i] = a[0] / n[0], near.b.v[i] = b[0] / n[0];
        wide.a.v[i] = a[1] / n[1], wide.b.v[i] = b[1] / n[1];
      }
  });
  // A patch of its own hue is paint when averaged dither would hardly stray so far; a texel of a
  // hue found nowhere near it is no dither either: a nail, a lamp, a chip.
  LabPlanes lost(w, h);
  for (size_t i = 0; i < lost.l.v.size(); ++i) lost.set(i, source.get(i) - near.get(i));
  const Plane size = size_of(lost), noise = blurred(usual(size), 1.5f);
  LabPlanes out = source;
  for (size_t i = 0; i < out.l.v.size(); ++i) {
    const Lab n = near.get(i), v = wide.get(i), patch = n - v;
    const float paint =
        ramp(0.5f, 1.3f, std::sqrt(dot(patch, patch)) / (0.45f * noise.v[i] + 0.004f));
    const float own = ramp(2.5f, 4.0f, size.v[i] / (noise.v[i] + 0.006f));
    out.set(i, v + patch * paint + lost.get(i) * own);
  }
  return out;
}

LabPlanes combed(const LabPlanes& source) {
  LabPlanes soft(source.l.w, source.l.h), r(source.l.w, source.l.h);
  soft.l = blurred(source.l, 1.6f);
  soft.a = blurred(source.a, 1.6f);
  soft.b = blurred(source.b, 1.6f);
  for (size_t i = 0; i < r.l.v.size(); ++i) r.set(i, source.get(i) - soft.get(i));
  const LabPlanes kept = drawn_by_hand(r, usual(size_of(r)), 2);
  LabPlanes out = source;
  for (size_t i = 0; i < r.l.v.size(); ++i) {
    const Lab k = kept.get(i), d = r.get(i);
    const float sure = clamp01(1.4f * std::sqrt(dot(k, k)) / (std::sqrt(dot(d, d)) + 0.01f));
    out.set(i, source.get(i) * (1 - sure) + (soft.get(i) + k) * sure);
  }
  return out;
}

Structure build_structure(const LabPlanes& source, const Shapes& shapes, int scale) {
  Structure s;
  const std::vector<Cover> cover = cover_of(shapes, scale);
  const Plane* in[] = {&source.l, &source.a, &source.b};
  Plane* out[] = {&s.drawing.l, &s.drawing.a, &s.drawing.b};
  grow_field(in, out, shapes, cover, scale, 0.8f, 0.002f);
  LabPlanes r = left_over(source, s.drawing, scale);
  s.noise = usual(size_of(r));
  for (int pass = 0; pass < 2; ++pass) {
    const LabPlanes kept = drawn_by_hand(r, s.noise, 3);
    add_thin(s.drawing, kept, scale);
    r = left_over(source, s.drawing, scale);
  }
  s.noise = blurred(s.noise, 1.2f);
  redraw_lines(s.drawing, scale, {}, mean_of(s.noise));
  s.grain = left_over(source, s.drawing, scale);
  return s;
}

}  // namespace ge::blueprint
