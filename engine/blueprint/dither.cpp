// The palette's dither taken out, and the grain measured (dither.hpp).
//
// ge:summary Hue averaged over its near likeness, lone texels kept, and a picture's usual grain
// ge:keywords dither palette hue average likeness median grain noise deviation blueprint
// ge:skill textures
// ge:test tests/blueprint_grow_test.cpp
#include "blueprint/dither.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "core/libm/libm.hpp"
#include "core/parallel.hpp"

namespace ge::blueprint {
namespace {
// The value `nth` of the 7 x 7 texels around each lie below. The middle one is what is usual
// there, whatever stands in it.
Plane usual(const Plane& p, int nth = 24) {
  Plane out(p.w, p.h);
  float box[49];
  for (int y = 0; y < p.h; ++y)
    for (int x = 0; x < p.w; ++x) {
      int n = 0;
      for (int j = -3; j <= 3; ++j)
        for (int i = -3; i <= 3; ++i) box[n++] = p.wrapped(x + i, y + j);
      std::nth_element(box, box + nth, box + 49);
      out.at(x, y) = box[nth];
    }
  return out;
}

}  // namespace

static Plane size_of(const LabPlanes& r) {
  Plane size(r.l.w, r.l.h);
  for (size_t i = 0; i < size.v.size(); ++i) {
    const Lab d = r.get(i);
    size.v[i] = std::sqrt(dot(d, d));
  }
  return size;
}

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

// Among crowded edges half the texels hold an edge's miss, not grain; the quietest quarter tells.
Plane grain_size(const LabPlanes& grain) {
  const Plane size = size_of(grain), quiet = usual(size, 12);
  Plane out = usual(size);
  for (size_t i = 0; i < out.v.size(); ++i) out.v[i] = std::min(out.v[i], 1.8f * quiet.v[i]);
  return out;
}

}  // namespace ge::blueprint
