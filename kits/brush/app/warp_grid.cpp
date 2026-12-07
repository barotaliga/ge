// A liquid's face cut on the map's grid (warp_grid.hpp).
//
// ge:summary A liquid face cut on the map's grid into fanned pieces, for the GL look's ripple
// ge:keywords warp grid subdivide liquid ripple gl-look fan centre polygon cut pieces
// ge:skill brush render
// ge:test tests/brush_warp_grid_test.cpp
#include "brush/app/warp_grid.hpp"

#include <cmath>

namespace ge::brush::app {

namespace {

// A cut this near a piece's edge is not made.
constexpr float kNearEdge = 8;

struct Cutter {
  float size;
  bool centre;
  std::vector<WarpPoint>* points;
  std::vector<uint32_t>* indices;

  void emit(const std::vector<WarpPoint>& piece) const {
    const auto base = uint32_t(points->size());
    const auto n = uint32_t(piece.size());
    if (centre) {
      WarpPoint mid;
      for (const WarpPoint& p : piece) {
        for (int k = 0; k < 3; ++k) mid.pos[k] += p.pos[k];
        for (int k = 0; k < 2; ++k) mid.st[k] += p.st[k];
      }
      for (float& x : mid.pos) x /= float(n);
      for (float& x : mid.st) x /= float(n);
      points->push_back(mid);
      points->insert(points->end(), piece.begin(), piece.end());
      for (uint32_t i = 0; i < n; ++i) {
        indices->push_back(base);
        indices->push_back(base + 1 + i);
        indices->push_back(base + 1 + (i + 1) % n);
      }
      return;
    }
    points->insert(points->end(), piece.begin(), piece.end());
    for (uint32_t i = 1; i + 1 < n; ++i) {
      indices->push_back(base);
      indices->push_back(base + i);
      indices->push_back(base + i + 1);
    }
  }

  void cut(const std::vector<WarpPoint>& piece, int depth) const {
    if (piece.size() < 3) return;
    for (int axis = 0; axis < 3 && depth < 64; ++axis) {
      float lo = piece[0].pos[axis], hi = lo;
      for (const WarpPoint& p : piece) {
        lo = std::fmin(lo, p.pos[axis]);
        hi = std::fmax(hi, p.pos[axis]);
      }
      const float at = size * std::floor((lo + hi) * 0.5f / size + 0.5f);
      if (hi - at < kNearEdge || at - lo < kNearEdge) continue;
      // Each corner goes to its side (one on the cut to both); an edge that crosses the cut
      // gives both sides the point where it does.
      std::vector<WarpPoint> front, back;
      const size_t n = piece.size();
      for (size_t j = 0; j < n; ++j) {
        const WarpPoint& a = piece[j];
        const WarpPoint& b = piece[(j + 1) % n];
        const float da = a.pos[axis] - at, db = b.pos[axis] - at;
        if (da >= 0) front.push_back(a);
        if (da <= 0) back.push_back(a);
        if (da == 0 || db == 0 || (da > 0) == (db > 0)) continue;
        const float f = da / (da - db);
        WarpPoint mid;
        for (int k = 0; k < 3; ++k) mid.pos[k] = a.pos[k] + f * (b.pos[k] - a.pos[k]);
        for (int k = 0; k < 2; ++k) mid.st[k] = a.st[k] + f * (b.st[k] - a.st[k]);
        front.push_back(mid);
        back.push_back(mid);
      }
      cut(front, depth + 1);
      cut(back, depth + 1);
      return;
    }
    emit(piece);
  }
};

}  // namespace

void warp_grid(std::span<const WarpPoint> polygon, float size, bool centre,
               std::vector<WarpPoint>* points, std::vector<uint32_t>* indices) {
  if (polygon.size() < 3 || !(size >= 1)) return;
  const Cutter c{size, centre, points, indices};
  c.cut({polygon.begin(), polygon.end()}, 0);
}

}  // namespace ge::brush::app
