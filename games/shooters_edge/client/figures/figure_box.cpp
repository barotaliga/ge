// A drawn figure measured for the liquids (figure_box.hpp): its bounds, and its length cut across.
//
// ge:summary A figure's points to its box and to the pieces along a lying body
// ge:keywords measure_figure figure-box principal-axis lying-body pieces
// ge:skill shooter render
// ge:test tests/shooters_edge_acid_things_test.cpp
#include "shooters_edge/client/figures/figure_box.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

namespace shooters_edge::client {

namespace {

constexpr float kPieceM = 0.5f;     // about how long a piece of a lying body is
constexpr float kLongM = 0.7f;      // shorter than this is one piece, however it lies
constexpr float kLying = 1.3f;      // this many times as long as it is tall: it lies
constexpr float kThinnest = 0.02f;  // m: the least radius, a nail's
constexpr float kWidest = 0.9f;     // m: and the most, a great beast's

}  // namespace

const FigureBox* FigureMemo::find(const Stand& s) {
  for (size_t k = 0; k < was.size(); ++k) {
    const size_t i = (next + k) % was.size();
    if (was[i].stand != s) continue;
    next = i + 1;
    return &was[i].box;
  }
  return nullptr;
}

bool measure_figure(std::span<const float> points, FigureBox& box,
                    std::span<const uint32_t> corners) {
  const size_t n = points.size() / 3;
  // How many corners each point is, a corner past the points no one's.
  thread_local std::vector<uint32_t> named;
  named.assign(n, corners.empty() ? 1 : 0);
  for (const uint32_t c : corners)
    if (c < n) ++named[c];
  double count = 0;
  double mean_x = 0, mean_z = 0;
  float lo[3] = {1e30f, 1e30f, 1e30f}, hi[3] = {-1e30f, -1e30f, -1e30f};
  for (size_t i = 0; i < n; ++i) {
    if (named[i] == 0) continue;
    for (size_t a = 0; a < 3; ++a) {
      lo[a] = std::min(lo[a], points[3 * i + a]);
      hi[a] = std::max(hi[a], points[3 * i + a]);
    }
    count += named[i];
    mean_x += named[i] * double(points[3 * i]);
    mean_z += named[i] * double(points[3 * i + 2]);
  }
  if (count == 0) return false;
  std::copy(lo, lo + 3, box.lo);
  std::copy(hi, hi + 3, box.hi);
  mean_x /= count;
  mean_z /= count;
  // The way it is longest on the plan: the first axis of its points' spread.
  double xx = 0, zz = 0, xz = 0;
  for (size_t i = 0; i < n; ++i) {
    const double x = points[3 * i] - mean_x, z = points[3 * i + 2] - mean_z;
    xx += named[i] * x * x;
    zz += named[i] * z * z;
    xz += named[i] * x * z;
  }
  const double turn = 0.5 * std::atan2(2 * xz, xx - zz);
  const auto ax = float(std::cos(turn)), az = float(std::sin(turn));
  struct Span {
    float side_lo = 1e30f, side_hi = -1e30f, lo = 1e30f, hi = -1e30f;
  };
  float from = 1e30f, to = -1e30f;
  Span whole{.lo = box.lo[1], .hi = box.hi[1]};
  for (size_t i = 0; i < n; ++i) {
    if (named[i] == 0) continue;
    const float x = points[3 * i], z = points[3 * i + 2];
    const float along = x * ax + z * az, side = z * ax - x * az;
    from = std::min(from, along);
    to = std::max(to, along);
    whole.side_lo = std::min(whole.side_lo, side);
    whole.side_hi = std::max(whole.side_hi, side);
  }
  const float length = to - from, tall = box.hi[1] - box.lo[1];
  const bool lies = length > kLongM && length > kLying * tall;
  const int cuts = lies ? std::clamp(int(std::lround(length / kPieceM)), 2, kFigureParts) : 1;
  std::array<Span, kFigureParts> spans{};
  if (cuts == 1) spans[0] = whole;  // what stands is one piece, measured already
  for (size_t i = 0; cuts > 1 && i < n; ++i) {
    if (named[i] == 0) continue;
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
