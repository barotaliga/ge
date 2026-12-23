// The wrapping planes' blurs, resampling and frequency-space solves (plane.hpp).
//
// ge:summary The planes' definitions: separable blur, cubic grow, mixed-radix FFT, solves
// ge:keywords plane blur fft mixed-radix poisson periodic-solve cubic blueprint
// ge:skill textures
// ge:test tests/blueprint_grow_test.cpp
#include "blueprint/plane.hpp"

#include <algorithm>
#include <complex>

#include "core/libm/libm.hpp"
#include "core/parallel.hpp"

namespace ge::blueprint {
namespace {

using C = std::complex<double>;
constexpr double kTau = 6.283185307179586;

size_t n_of(int i) { return static_cast<size_t>(i); }

// The discrete Fourier transform of n values `stride` apart, by its smallest factor.
void fft(const C* in, C* out, size_t n, size_t stride, const std::vector<C>& turn, size_t step) {
  if (n == 1) {
    out[0] = in[0];
    return;
  }
  size_t p = 2;
  while (n % p != 0) ++p;
  const size_t m = n / p, total = turn.size();
  for (size_t k = 0; k < p; ++k) fft(in + k * stride, out + k * m, m, stride * p, turn, step * p);
  std::vector<C> t(p);
  for (size_t i = 0; i < m; ++i) {
    for (size_t k = 0; k < p; ++k) t[k] = out[k * m + i] * turn[(i * k * step) % total];
    for (size_t q = 0; q < p; ++q) {
      C sum = t[0];
      for (size_t k = 1; k < p; ++k) sum += t[k] * turn[(q * k * m * step) % total];
      out[q * m + i] = sum;
    }
  }
}

std::vector<C> turns(int n, bool back) {
  std::vector<C> t(n_of(n));
  for (int i = 0; i < n; ++i) {
    const double a = (back ? kTau : -kTau) * i / n;
    t[n_of(i)] = {core::libm::cos(a), core::libm::sin(a)};
  }
  return t;
}

void fft2(std::vector<C>& a, int w, int h, bool back) {
  const std::vector<C> tw = turns(w, back), th = turns(h, back);
  core::parallel_bands(n_of(h), [&](size_t lo, size_t hi) {
    std::vector<C> row(n_of(w));
    for (size_t y = lo; y < hi; ++y) {
      fft(&a[y * n_of(w)], row.data(), n_of(w), 1, tw, 1);
      std::copy(row.begin(), row.end(), &a[y * n_of(w)]);
    }
  });
  core::parallel_bands(n_of(w), [&](size_t lo, size_t hi) {
    std::vector<C> col(n_of(h));
    for (size_t x = lo; x < hi; ++x) {
      fft(&a[x], col.data(), n_of(h), n_of(w), th, 1);
      for (size_t y = 0; y < n_of(h); ++y) a[y * n_of(w) + x] = col[y];
    }
  });
}

std::vector<C> spectrum(const Plane& p) {
  std::vector<C> a(p.v.size());
  for (size_t i = 0; i < a.size(); ++i) a[i] = {static_cast<double>(p.v[i]), 0.0};
  fft2(a, p.w, p.h, false);
  return a;
}

Plane back(std::vector<C>& a, int w, int h) {
  fft2(a, w, h, true);
  Plane out(w, h);
  const double k = 1.0 / (static_cast<double>(w) * h);
  for (size_t i = 0; i < a.size(); ++i) out.v[i] = static_cast<float>(a[i].real() * k);
  return out;
}

// The angular frequency of bin i of n.
double bin(int i, int n) { return kTau * (i <= n / 2 ? i : i - n) / n; }

}  // namespace

Plane blurred(const Plane& p, float sigma) {
  if (sigma < 0.05f) return p;
  const int r = std::max(1, static_cast<int>(std::ceil(sigma * 3.0f)));
  std::vector<float> k(n_of(2 * r + 1));
  double sum = 0;
  for (int i = -r; i <= r; ++i) {
    const double g = core::libm::exp(-0.5 * i * i / (static_cast<double>(sigma) * sigma));
    k[n_of(i + r)] = static_cast<float>(g);
    sum += g;
  }
  for (float& g : k) g = static_cast<float>(g / sum);
  Plane t(p.w, p.h), out(p.w, p.h);
  core::parallel_bands(n_of(p.h), [&](size_t lo, size_t hi) {
    std::vector<float> row(n_of(p.w + 2 * r));
    for (size_t y = lo; y < hi; ++y) {
      const float* src = &p.v[y * n_of(p.w)];
      for (int x = -r; x < p.w + r; ++x) row[n_of(x + r)] = src[wrap(x, p.w)];
      float* dst = &t.v[y * n_of(p.w)];
      for (int i = 0; i <= 2 * r; ++i) {
        const float* from = &row[n_of(i)];
        const float g = k[n_of(i)];
        for (int x = 0; x < p.w; ++x) dst[x] += g * from[x];
      }
    }
  });
  core::parallel_bands(n_of(p.h), [&](size_t lo, size_t hi) {
    for (size_t y = lo; y < hi; ++y) {
      float* dst = &out.v[y * n_of(p.w)];
      for (int i = -r; i <= r; ++i) {
        const float* src = &t.v[n_of(wrap(static_cast<int>(y) + i, p.h)) * n_of(p.w)];
        const float g = k[n_of(i + r)];
        for (int x = 0; x < p.w; ++x) dst[x] += g * src[x];
      }
    }
  });
  return out;
}

Plane shrunk(const Plane& p, int k) {
  Plane out(p.w / k, p.h / k);
  const float inv = 1.0f / static_cast<float>(k * k);
  for (int y = 0; y < out.h; ++y)
    for (int x = 0; x < out.w; ++x) {
      float s = 0;
      for (int j = 0; j < k; ++j)
        for (int i = 0; i < k; ++i) s += p.at(x * k + i, y * k + j);
      out.at(x, y) = s * inv;
    }
  return out;
}

Plane grown(const Plane& p, int k) {
  if (k == 1) return p;
  std::vector<float> w4(n_of(4 * k));
  std::vector<int> base(n_of(k));
  for (int i = 0; i < k; ++i) {
    const float x = (static_cast<float>(i) + 0.5f) / static_cast<float>(k) - 0.5f;
    const float f = std::floor(x), t = x - f;
    base[n_of(i)] = static_cast<int>(f) - 1;
    float* w = &w4[n_of(4 * i)];
    w[0] = (1 - t) * (1 - t) * (1 - t) / 6;
    w[1] = (3 * t * t * t - 6 * t * t + 4) / 6;
    w[2] = (-3 * t * t * t + 3 * t * t + 3 * t + 1) / 6;
    w[3] = t * t * t / 6;
  }
  Plane mid(p.w * k, p.h), out(p.w * k, p.h * k);
  for (int y = 0; y < p.h; ++y)
    for (int x = 0; x < mid.w; ++x) {
      const int i = x % k, b = x / k + base[n_of(i)];
      float s = 0;
      for (int j = 0; j < 4; ++j) s += w4[n_of(4 * i + j)] * p.wrapped(b + j, y);
      mid.at(x, y) = s;
    }
  core::parallel_bands(n_of(out.h), [&](size_t lo, size_t hi) {
    for (size_t yy = lo; yy < hi; ++yy) {
      const int y = static_cast<int>(yy), i = y % k, b = y / k + base[n_of(i)];
      for (int j = 0; j < 4; ++j) {
        const float g = w4[n_of(4 * i + j)];
        const float* src = &mid.v[mid.index(0, wrap(b + j, p.h))];
        float* dst = &out.v[out.index(0, y)];
        for (int x = 0; x < out.w; ++x) dst[x] += g * src[x];
      }
    }
  });
  return out;
}

float sampled(const Plane& p, float x, float y) {
  x -= 0.5f;
  y -= 0.5f;
  const float fx = std::floor(x), fy = std::floor(y);
  const int ix = static_cast<int>(fx), iy = static_cast<int>(fy);
  const float tx = x - fx, ty = y - fy;
  return mix(mix(p.wrapped(ix, iy), p.wrapped(ix + 1, iy), tx),
             mix(p.wrapped(ix, iy + 1), p.wrapped(ix + 1, iy + 1), tx), ty);
}

float mean_of(const Plane& p) {
  double s = 0;
  for (float x : p.v) s += static_cast<double>(x);
  return static_cast<float>(s / static_cast<double>(std::max<size_t>(p.v.size(), 1)));
}

float deviation_of(const Plane& p) {
  const double m = static_cast<double>(mean_of(p));
  double s = 0;
  for (float x : p.v) s += (static_cast<double>(x) - m) * (static_cast<double>(x) - m);
  return static_cast<float>(std::sqrt(s / static_cast<double>(std::max<size_t>(p.v.size(), 1))));
}

float quantile(const Plane& p, float share) {
  std::vector<float> s = p.v;
  const size_t k =
      std::min(s.size() - 1, static_cast<size_t>(share * static_cast<float>(s.size())));
  std::nth_element(s.begin(), s.begin() + static_cast<std::ptrdiff_t>(k), s.end());
  return s[k];
}

Plane height_from_shade(const Plane& shade, float dx, float dy, float cross, float floor_) {
  std::vector<C> a = spectrum(shade);
  for (int y = 0; y < shade.h; ++y)
    for (int x = 0; x < shade.w; ++x) {
      const double u = bin(x, shade.w), v = bin(y, shade.h);
      const double along = u * static_cast<double>(dx) + v * static_cast<double>(dy);
      const double over = u * static_cast<double>(dy) - v * static_cast<double>(dx);
      const double d =
          along * along + static_cast<double>(cross) * over * over + static_cast<double>(floor_);
      a[shade.index(x, y)] *= C(0.0, -along) / d;
    }
  a[0] = 0;
  return back(a, shade.w, shade.h);
}

Plane integrated(const Plane& gx, const Plane& gy) {
  std::vector<C> a = spectrum(gx), b = spectrum(gy);
  for (int y = 0; y < gx.h; ++y)
    for (int x = 0; x < gx.w; ++x) {
      const double u = bin(x, gx.w), v = bin(y, gx.h);
      const C du(core::libm::cos(u) - 1, core::libm::sin(u)),
          dv(core::libm::cos(v) - 1, core::libm::sin(v));
      const double d = std::norm(du) + std::norm(dv);
      const size_t i = gx.index(x, y);
      a[i] = d < 1e-12 ? C(0.0, 0.0) : (std::conj(du) * a[i] + std::conj(dv) * b[i]) / d;
    }
  return back(a, gx.w, gx.h);
}

}  // namespace ge::blueprint
