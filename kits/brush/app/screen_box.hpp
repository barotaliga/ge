// The box of pixels a picture shows of some triangles: what the software look's see-through layers
// are ordered by and cut to (bsp_draw_prepare.cpp's over_layers).
//
// ge:summary The box of pixels a picture shows of a triangle, cut at the eye's plane and the edges
// ge:keywords screen-box scissor clip-space polygon-clip see-through layer overdraw
// ge:skill brush render
// ge:test tests/brush_screen_box_test.cpp
#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

namespace ge::brush::app {

// A box of pixels, its corners not rounded; empty when `lo` lies past `hi`.
struct ScreenBox {
  double lo[2] = {1e30, 1e30}, hi[2] = {-1e30, -1e30};
  bool empty() const { return lo[0] >= hi[0] || lo[1] >= hi[1]; }
  bool meets(const ScreenBox& o) const {
    return lo[0] < o.hi[0] && o.lo[0] < hi[0] && lo[1] < o.hi[1] && o.lo[1] < hi[1];
  }
  // Grows by what a `width` x `height` picture shows of a triangle whose corners are `c` in clip
  // space: cut at the eye's plane and the picture's four edges, so a face that runs past the eye
  // counts only where it is seen.
  void add(const std::array<double, 4> (&c)[3], int32_t width, int32_t height) {
    std::array<double, 4> now[9], next[9];  // a triangle cut five times has eight corners at most
    size_t n = 3;
    for (size_t k = 0; k < 3; ++k) now[k] = c[k];
    const auto inside = [](const std::array<double, 4>& p, int side) {
      return side == 0
                 ? p[3] - 1e-4
                 : p[3] + (side % 2 == 1 ? p[size_t(side - 1) / 2] : -p[size_t(side - 1) / 2]);
    };
    for (int side = 0; side < 5 && n > 0; ++side) {
      size_t kept = 0;
      for (size_t k = 0; k < n; ++k) {
        const auto &p = now[k], &q = now[(k + 1) % n];
        const double in = inside(p, side), out = inside(q, side);
        if (in >= 0) next[kept++] = p;
        if ((in >= 0) == (out >= 0)) continue;
        const double t = in / (in - out);
        for (size_t a = 0; a < 4; ++a) next[kept][a] = p[a] + t * (q[a] - p[a]);
        ++kept;
      }
      std::copy(next, next + kept, now);
      n = kept;
    }
    for (size_t k = 0; k < n; ++k) {
      const double at[2] = {(0.5 + 0.5 * now[k][0] / now[k][3]) * width,
                            (0.5 - 0.5 * now[k][1] / now[k][3]) * height};
      for (int a = 0; a < 2; ++a) lo[a] = std::min(lo[a], at[a]), hi[a] = std::max(hi[a], at[a]);
    }
  }
};

}  // namespace ge::brush::app
