// A drawn figure measured for the liquids (figure_box.hpp): its bounds, and its length cut across.
//
// ge:summary A figure's points to its box and to the pieces along a lying body
// ge:keywords measure_figure figure-box principal-axis lying-body pieces
// ge:skill shooter render
// ge:test tests/shooters_edge_acid_things_test.cpp
#include "shooters_edge/client/figure_box.hpp"

#include <algorithm>
#include <cmath>

namespace shooters_edge::client {

namespace {

constexpr float kPieceM = 0.5f;     // about how long a piece of a lying body is
constexpr float kLongM = 0.7f;      // shorter than this is one piece, however it lies
constexpr float kLying = 1.3f;      // this many times as long as it is tall: it lies
constexpr float kThinnest = 0.02f;  // m: the least radius, a nail's
constexpr float kWidest = 0.9f;     // m: and the most, a great beast's

}  // namespace

bool measure_figure(std::span<const float> points, FigureBox& box) {
  const size_t n = points.size() / 3;
  if (n == 0) return false;
  for (size_t a = 0; a < 3; ++a) box.lo[a] = box.hi[a] = points[a];
  double mean_x = 0, mean_z = 0;
  for (size_t i = 0; i < n; ++i) {
    for (size_t a = 0; a < 3; ++a) {
      box.lo[a] = std::min(box.lo[a], points[3 * i + a]);
      box.hi[a] = std::max(box.hi[a], points[3 * i + a]);
    }
    mean_x += points[3 * i];
    mean_z += points[3 * i + 2];
  }
  mean_x /= double(n);
  mean_z /= double(n);
  // The way it is longest on the plan: the first axis of its points' spread.
  double xx = 0, zz = 0, xz = 0;
  for (size_t i = 0; i < n; ++i) {
    const double x = points[3 * i] - mean_x, z = points[3 * i + 2] - mean_z;
    xx += x * x;
    zz += z * z;
    xz += x * z;
  }
  const double turn = 0.5 * std::atan2(2 * xz, xx - zz);
  const auto ax = float(std::cos(turn)), az = float(std::sin(turn));
  float from = 1e30f, to = -1e30f;
  for (size_t i = 0; i < n; ++i) {
    const float s = points[3 * i] * ax + points[3 * i + 2] * az;
    from = std::min(from, s);
    to = std::max(to, s);
  }
  const float length = to - from, tall = box.hi[1] - box.lo[1];
  const bool lies = length > kLongM && length > kLying * tall;
  const int cuts = lies ? std::clamp(int(std::lround(length / kPieceM)), 2, kFigureParts) : 1;
  struct Span {
    float side_lo = 1e30f, side_hi = -1e30f, lo = 1e30f, hi = -1e30f;
  };
  std::array<Span, kFigureParts> spans{};
  for (size_t i = 0; i < n; ++i) {
    const float x = points[3 * i], y = points[3 * i + 1], z = points[3 * i + 2];
    const float along = (x * ax + z * az - from) / std::max(length, 1e-6f);
    Span& s = spans[size_t(std::clamp(int(along * float(cuts)), 0, cuts - 1))];
    const float side = z * ax - x * az;
    s.side_lo = std::min(s.side_lo, side);
    s.side_hi = std::max(s.side_hi, side);
    s.lo = std::min(s.lo, y);
    s.hi = std::max(s.hi, y);
  }
  box.parts = 0;
  for (int i = 0; i < cuts; ++i) {
    const Span& s = spans[size_t(i)];
    if (s.lo > s.hi) continue;  // nothing of it there
    const float along = from + (float(i) + 0.5f) * length / float(cuts);
    const float side = 0.5f * (s.side_lo + s.side_hi), wide = s.side_hi - s.side_lo;
    FigurePart& p = box.part[size_t(box.parts++)];
    p.x = along * ax - side * az;
    p.z = along * az + side * ax;
    // Halfway between the circle inside its plan and the one of its longer way.
    p.radius = std::clamp(0.25f * (length / float(cuts) + wide), kThinnest, kWidest);
    p.lo = s.lo;
    p.hi = s.hi;
  }
  return true;
}

FigureBox small_figure(int entity, const double at[3], double radius, ge::water::Matter matter) {
  FigureBox b;
  b.entity = entity;
  b.crate = true;
  b.matter = matter;
  for (size_t a = 0; a < 3; ++a) {
    b.lo[a] = float(at[a] - radius);
    b.hi[a] = float(at[a] + radius);
  }
  b.parts = 1;
  b.part[0] = {float(at[0]), float(at[2]), float(radius), b.lo[1], b.hi[1]};
  return b;
}

}  // namespace shooters_edge::client
