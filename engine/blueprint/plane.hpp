// THE PLANES a blueprint is read from and drawn into: one float a texel, wrapped at the edges,
// because every texture here repeats. Blurs, gradients, resampling and the periodic Poisson
// solve the relief is found with.
//
// ge:summary Wrapping float planes: blur, box shrink, cubic grow, FFT and the relief's solve
// ge:keywords plane wrap periodic blur gaussian downsample box upsample cubic bspline fft poisson
// ge:keywords blueprint shape-from-shading
// ge:skill textures
// ge:test tests/blueprint_grow_test.cpp
#pragma once

#include <cmath>
#include <cstddef>
#include <vector>

namespace ge::blueprint {

inline int wrap(int i, int n) {
  i %= n;
  return i < 0 ? i + n : i;
}
inline float clamp01(float x) { return x < 0.0f ? 0.0f : x > 1.0f ? 1.0f : x; }
inline float mix(float a, float b, float t) { return a + (b - a) * t; }
// 0 below `a`, 1 above `b`, smooth between.
inline float ramp(float a, float b, float x) {
  const float t = clamp01((x - a) / (b - a));
  return t * t * (3.0f - 2.0f * t);
}

struct Plane {
  int w = 0, h = 0;
  std::vector<float> v;

  Plane() = default;
  Plane(int w_, int h_, float fill = 0.0f)
      : w(w_), h(h_), v(static_cast<size_t>(w_) * static_cast<size_t>(h_), fill) {}
  size_t index(int x, int y) const {
    return static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x);
  }
  float& at(int x, int y) { return v[index(x, y)]; }
  float at(int x, int y) const { return v[index(x, y)]; }
  float wrapped(int x, int y) const { return v[index(wrap(x, w), wrap(y, h))]; }
};

// A Gaussian blur, `sigma` in texels, wrapping.
Plane blurred(const Plane& p, float sigma);
// Each output texel the mean of the `k` x `k` block under it.
Plane shrunk(const Plane& p, int k);
// `k` times larger through a cubic B-spline over the texel centres: smooth, never ringing.
Plane grown(const Plane& p, int k);
// The bilinear value at (x, y) in texels, texel (0, 0)'s centre at (0.5, 0.5).
float sampled(const Plane& p, float x, float y);

float mean_of(const Plane& p);
float deviation_of(const Plane& p);
// The value `share` of the texels lie below.
float quantile(const Plane& p, float share);

// The height whose slope along the unit direction (dx, dy) explains `shade`, the smoothest one
// that does (a periodic least-squares solve in frequency space). `cross` weighs the slope across
// the direction, `floor_` how fast the long waves are let go. Mean 0.
Plane height_from_shade(const Plane& shade, float dx, float dy, float cross, float floor_);
// The plane whose gradient is nearest (gx, gy) (forward differences), mean 0.
Plane integrated(const Plane& gx, const Plane& gy);

}  // namespace ge::blueprint
