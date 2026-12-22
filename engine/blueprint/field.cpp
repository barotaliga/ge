// The region-bound growing (field.hpp).
//
// ge:summary Coverage from the filled labels, and the plane fits weighted by region
// ge:keywords field coverage moving-least-squares gaussian region weight blueprint
// ge:skill textures
// ge:test tests/blueprint_grow_test.cpp
#include "blueprint/field.hpp"

#include <algorithm>
#include <cmath>

#include "core/libm/libm.hpp"
#include "core/parallel.hpp"

namespace ge::blueprint {
namespace {
size_t n_of(int i) { return static_cast<size_t>(i); }
constexpr int kSub = 3;    // samples a pixel, each way
constexpr int kReach = 3;  // texels each way a fit reads
}  // namespace

std::vector<Cover> cover_of(const Shapes& s, int scale) {
  const std::vector<int> fine = fill_regions(s, scale, kSub);
  const int w = s.w * scale, h = s.h * scale;
  std::vector<Cover> out(n_of(w) * n_of(h));
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x) {
      Cover& c = out[n_of(y) * n_of(w) + n_of(x)];
      for (int j = 0; j < kSub; ++j)
        for (int i = 0; i < kSub; ++i) {
          const int r = fine[n_of(y * kSub + j) * n_of(w * kSub) + n_of(x * kSub + i)];
          for (int k = 0; k < 3; ++k) {
            if (c.region[k] < 0) c.region[k] = r;
            if (c.region[k] == r) {
              c.share[k] += 1.0f;
              break;
            }
          }
        }
      const float sum = c.share[0] + c.share[1] + c.share[2];
      for (float& q : c.share) q /= sum;
    }
  return out;
}

void grow_field(std::span<const Plane* const> in, std::span<Plane* const> out, const Shapes& s,
                const std::vector<Cover>& cover, int scale, float reach, float soft) {
  const int w = s.w * scale, h = s.h * scale;
  const size_t planes = in.size();
  for (Plane* p : out) *p = Plane(w, h);
  // The Gaussian by the squared distance, in 1/64 texel.
  const int r = std::min(kReach, static_cast<int>(std::ceil(reach * 2.2f)));
  std::vector<float> g(n_of(2 * (r + 1) * (r + 1) * 64 + 64));
  for (size_t i = 0; i < g.size(); ++i)
    g[i] = static_cast<float>(core::libm::exp(-static_cast<double>(i) / 64.0 /
                                              (2.0 * static_cast<double>(reach * reach))));
  core::parallel_bands(n_of(h), [&](size_t lo, size_t hi) {
    std::vector<float> sum(planes), sx(planes), sy(planes);
    for (size_t yy = lo; yy < hi; ++yy)
      for (int x = 0; x < w; ++x) {
        const size_t at = yy * n_of(w) + n_of(x);
        const float px = (static_cast<float>(x) + 0.5f) / static_cast<float>(scale),
                    py = (static_cast<float>(yy) + 0.5f) / static_cast<float>(scale);
        const int cx = static_cast<int>(px), cy = static_cast<int>(py);
        const Cover& c = cover[at];
        for (int k = 0; k < 3 && c.region[k] >= 0; ++k) {
          const Region& home = s.regions[n_of(c.region[k])];
          float w0 = 0, wx = 0, wy = 0, wxx = 0, wxy = 0, wyy = 0;
          std::fill(sum.begin(), sum.end(), 0.0f);
          std::fill(sx.begin(), sx.end(), 0.0f);
          std::fill(sy.begin(), sy.end(), 0.0f);
          for (int j = -r; j <= r; ++j)
            for (int i = -r; i <= r; ++i) {
              const float dx = static_cast<float>(cx + i) + 0.5f - px,
                          dy = static_cast<float>(cy + j) + 0.5f - py;
              const size_t t = n_of(wrap(cy + j, s.h) * s.w + wrap(cx + i, s.w));
              float q = g[static_cast<size_t>((dx * dx + dy * dy) * 64.0f)];
              if (s.label[t] != c.region[k] && !s.shades(s.label[t], c.region[k])) {
                const Lab d = s.regions[n_of(s.label[t])].colour - home.colour;
                const float e = dot(d, d) / soft;
                if (e > 4.0f) continue;
                q *= 0.5f * (1.0f - e * 0.25f) * (1.0f - e * 0.25f);
              }
              w0 += q, wx += q * dx, wy += q * dy;
              wxx += q * dx * dx, wxy += q * dx * dy, wyy += q * dy * dy;
              for (size_t p = 0; p < planes; ++p) {
                const float v = in[p]->v[t] * q;
                sum[p] += v, sx[p] += v * dx, sy[p] += v * dy;
              }
            }
          if (w0 < 1e-6f) {
            // A sliver no texel's centre is near: the region's own nearest reading is its colour's,
            // so take the texel under the pixel.
            const size_t t = n_of(cy * s.w + cx);
            for (size_t p = 0; p < planes; ++p) out[p]->v[at] += c.share[k] * in[p]->v[t];
            continue;
          }
          // Solve for the plane's value here, its slope held back where few texels carry it.
          const float ridge = 0.10f * reach * reach * (w0 + 0.5f);
          const float mx = wx / w0, my = wy / w0;
          const float a = wxx - wx * mx + ridge, b = wxy - wx * my, d = wyy - wy * my + ridge;
          const float det = a * d - b * b;
          for (size_t p = 0; p < planes; ++p) {
            const float m = sum[p] / w0, ux = sx[p] - sum[p] * mx, uy = sy[p] - sum[p] * my;
            const float gx = (ux * d - uy * b) / det, gy = (uy * a - ux * b) / det;
            out[p]->v[at] += c.share[k] * (m - gx * mx - gy * my);
          }
        }
      }
  });
}

}  // namespace ge::blueprint
