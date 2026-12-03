// A liquid face cut on the map's grid (genres/brush/app/warp_grid.hpp): the pieces cover the
// face, no piece is wider than a cell, a cut near an edge is left out, and each piece is fanned
// from its first corner or from its middle.
//
// ge:summary Tests of the grid cut of a liquid's face for the GL look's ripple
// ge:keywords warp grid subdivide liquid test pieces fan centre
// ge:skill brush testing
#include <algorithm>
#include <cmath>
#include <vector>

#include "brush/app/warp_grid.hpp"
#include "check.hpp"

namespace ba = ge::brush::app;

namespace {

std::vector<ba::WarpPoint> rectangle(float x0, float y0, float x1, float y1) {
  constexpr float kHeight = -148;
  // Round the corners; the texels follow the place, turned.
  const auto corner = [&](float x, float y) {
    ba::WarpPoint p{};
    const float pos[3] = {x, y, kHeight}, st[2] = {y, x};
    std::copy(pos, pos + 3, p.pos);
    std::copy(st, st + 2, p.st);
    return p;
  };
  return {corner(x0, y0), corner(x1, y0), corner(x1, y1), corner(x0, y1)};
}

double area(const std::vector<ba::WarpPoint>& p, const std::vector<uint32_t>& idx) {
  double sum = 0;
  for (size_t i = 0; i + 2 < idx.size(); i += 3) {
    const float* a = p[idx[i]].pos;
    const float* b = p[idx[i + 1]].pos;
    const float* c = p[idx[i + 2]].pos;
    sum +=
        0.5 * std::fabs(double(b[0] - a[0]) * (c[1] - a[1]) - double(b[1] - a[1]) * (c[0] - a[0]));
  }
  return sum;
}

}  // namespace

TEST(a_face_is_cut_at_the_grid_s_lines_and_the_pieces_cover_it) {
  // 160 x 228 units, its edges off the grid on two sides: lines at -1024 and -960; 192, 256, 320.
  const auto face = rectangle(-1056, 156, -896, 384);
  std::vector<ba::WarpPoint> points;
  std::vector<uint32_t> indices;
  ba::warp_grid(face, 64, false, &points, &indices);
  CHECK(points.size() == 48U);  // twelve pieces, four corners each
  CHECK(indices.size() == 72U);
  CHECK(std::fabs(area(points, indices) - 160.0 * 228.0) < 1e-3);
  for (const ba::WarpPoint& p : points) {
    CHECK(p.st[0] == p.pos[1] && p.st[1] == p.pos[0]);  // a cut's corner carries its texels
    CHECK(p.pos[2] == -148);
  }
  // No piece wider than a cell.
  for (size_t i = 0; i < points.size(); i += 4) {
    float lo[2] = {1e9f, 1e9f}, hi[2] = {-1e9f, -1e9f};
    for (size_t k = 0; k < 4; ++k)
      for (int a = 0; a < 2; ++a) {
        lo[a] = std::fmin(lo[a], points[i + k].pos[a]);
        hi[a] = std::fmax(hi[a], points[i + k].pos[a]);
      }
    CHECK(hi[0] - lo[0] <= 64 && hi[1] - lo[1] <= 64);
  }
}

TEST(a_piece_fanned_from_its_middle_gains_a_point_there) {
  const auto face = rectangle(0, 0, 64, 64);
  std::vector<ba::WarpPoint> points;
  std::vector<uint32_t> indices;
  ba::warp_grid(face, 64, true, &points, &indices);
  CHECK(points.size() == 5 && indices.size() == 12);
  CHECK(points[0].pos[0] == 32 && points[0].pos[1] == 32 && points[0].st[0] == 32);
  for (size_t i = 0; i < indices.size(); i += 3) CHECK(indices[i] == 0);
  CHECK(std::fabs(area(points, indices) - 64.0 * 64.0) < 1e-3);
  // From its first corner: the face's own four corners, two triangles.
  points.clear();
  indices.clear();
  ba::warp_grid(face, 64, false, &points, &indices);
  CHECK(points.size() == 4 && indices.size() == 6);
  CHECK(indices[0] == 0 && indices[3] == 0);
}

TEST(a_cut_nearer_than_eight_units_to_an_edge_is_left_out) {
  // 70 wide: the line at 64 is 6 from the far edge, so the piece stays whole.
  const auto face = rectangle(0, 0, 70, 32);
  std::vector<ba::WarpPoint> points;
  std::vector<uint32_t> indices;
  ba::warp_grid(face, 64, false, &points, &indices);
  CHECK(points.size() == 4);
  // Nothing from a polygon of two corners or a grid of no size.
  points.clear();
  indices.clear();
  ba::warp_grid(std::span(face).first(2), 64, false, &points, &indices);
  ba::warp_grid(face, 0, false, &points, &indices);
  CHECK(points.empty() && indices.empty());
}
