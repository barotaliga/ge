// The relief's solve (relief.hpp).
//
// ge:summary Paint edges removed by a gradient solve, the lamp picked by evidence, height solved
// ge:keywords relief retinex gradient poisson lamp-direction shape-from-shading joints blueprint
// ge:skill textures
#include "blueprint/relief.hpp"

#include <algorithm>
#include <cmath>

namespace ge::blueprint {
namespace {

// What a noise of size one leaves after `undithered`'s averaging.
constexpr float kResidue = 0.8f;

// The lightness with the steps that come with a change of hue left out.
Plane shade_of(const LabPlanes& p) {
  const int w = p.l.w, h = p.l.h;
  Plane gx(w, h), gy(w, h);
  const auto step = [&](size_t i, size_t j) {
    const Lab d = p.get(j) - p.get(i);
    const float hue = d.a * d.a + d.b * d.b, light = d.l * d.l;
    // A shaded paint keeps its hue, and its chroma falls with its lightness: that much is light.
    const float paint = std::max(0.0f, hue - 0.12f * light);
    return d.l * light / (light + 6.0f * paint + 1e-9f);
  };
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x) {
      const size_t i = p.l.index(x, y);
      gx.v[i] = step(i, p.l.index(wrap(x + 1, w), y));
      gy.v[i] = step(i, p.l.index(x, wrap(y + 1, h)));
    }
  return integrated(gx, gy);
}

// Averaged dither leaves faint waves a few texels long. Shade no larger than those waves would be
// is taken for paint on a flat face; shade that stands clear of them is left as it is.
void settle(Plane& shade, const Plane& noise, int scale) {
  const float k = static_cast<float>(scale);
  Plane power = shade;
  for (float& s : power.v) s *= s;
  power = blurred(power, 1.6f * k);
  for (int y = 0; y < shade.h; ++y)
    for (int x = 0; x < shade.w; ++x) {
      const size_t i = shade.index(x, y);
      const float wave = kResidue * noise.v[noise.index(x / scale, y / scale)] + 0.002f;
      const float clear = ramp(1.0f, 2.6f, std::sqrt(power.v[i]) / wave);
      shade.v[i] *= mix(0.15f, 1.0f, clear);
    }
}

}  // namespace

Relief read_relief(const LabPlanes& p, const Plane& noise, int scale) {
  Relief r;
  const float k = static_cast<float>(scale);
  const Plane raw = shade_of(p);
  // Slow changes across the tile are stains and falloff, not depth.
  const Plane slow = blurred(raw, 9.0f * k);
  r.shade = raw;
  for (size_t i = 0; i < raw.v.size(); ++i) r.shade.v[i] -= slow.v[i];
  settle(r.shade, noise, scale);
  // The lamp: of the ways a painter lights a wall, the one along which the shade cancels itself
  // best (what a slope lights on one side it darkens on the other).
  const Plane wide = blurred(r.shade, 0.8f * k);
  constexpr Point kLamps[3] = {{0.0f, 1.0f}, {0.6f, 0.8f}, {-0.6f, 0.8f}};
  constexpr float kPrior[3] = {1.0f, 1.06f, 0.85f};
  float best = -1;
  for (int c = 0; c < 3; ++c) {
    double with = 0, across = 0;
    const int dx = static_cast<int>(std::lround(kLamps[c].x * 2.0f * k)),
              dy = static_cast<int>(std::lround(kLamps[c].y * 2.0f * k));
    for (int y = 0; y < wide.h; ++y)
      for (int x = 0; x < wide.w; ++x) {
        const float s = wide.at(x, y);
        const float a = s - wide.wrapped(x + dx, y + dy), b = s - wide.wrapped(x - dy, y + dx);
        with += static_cast<double>(a * a);
        across += static_cast<double>(b * b);
      }
    const float score = static_cast<float>(with / (with + across + 1e-12)) * kPrior[c];
    if (score > best) best = score, r.lamp = kLamps[c], r.lit = score;
  }
  r.lit = ramp(0.40f, 0.62f, r.lit);
  // Lightness to slope: a painter's full light-to-dark step is about a 45 degree edge.
  Plane slope = height_from_shade(r.shade, r.lamp.x, r.lamp.y, 0.35f,
                                  0.02f / (k * k));
  const float gain = 4.5f / k;  // a height in pixels to one in texels, times the slope
  Plane joints = r.shade;
  const Plane fine = blurred(r.shade, 0.25f * k), mid = blurred(r.shade, 4.0f * k);
  for (size_t i = 0; i < joints.v.size(); ++i) {
    const float d = fine.v[i] - mid.v[i];
    joints.v[i] = d < 0 ? d : 0.35f * d;
  }
  r.height = Plane(p.l.w, p.l.h);
  for (size_t i = 0; i < r.height.v.size(); ++i)
    r.height.v[i] = gain * slope.v[i] * mix(0.35f, 1.0f, r.lit) +
                    8.0f * joints.v[i] * mix(1.0f, 0.55f, r.lit);
  const float m = mean_of(r.height);
  for (float& x : r.height.v) x -= m;
  return r;
}

}  // namespace ge::blueprint
