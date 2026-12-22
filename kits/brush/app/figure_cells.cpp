// The cells a figure's shadow can fall in (figure_cells.hpp).
//
// ge:summary The cells a figure's shadow can fall in, marked a light and a caster at a time
// ge:keywords figure cells mask caster-cone sphere-in-cone mark_figure_cells search_reach
// ge:skill brush render
// ge:test tests/brush_figure_cells_test.cpp
#include "brush/app/figure_cells.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

#include "brush/app/face_reach.hpp"
#include "brush/survey.hpp"

namespace ge::brush::app {

namespace {

constexpr std::array<uint32_t, 3> kDims = {kFigureCellsX, kFigureCellsY, kFigureCellsZ};
// Shadow edges are kept this far inside what is marked, m: over any rounding of a pixel's place.
constexpr double kHair = 0.02;
constexpr double kHalfTurn = 3.14159;  // a caster this wide is round the light: every way

using Vec = std::array<double, 3>;
struct Box {
  Vec lo, hi;
};

// An angle as its cosine and sine, so two are added with no arc function.
struct Angle {
  double cosine = 1, sine = 0;
  Angle plus(const Angle& b) const {
    return {cosine * b.cosine - sine * b.sine, sine * b.cosine + cosine * b.sine};
  }
};
Angle angle(double radians) { return {std::cos(radians), std::sin(radians)}; }

// The search's reach by distance: kSteps of a light's reach, each the widest within it.
constexpr size_t kSteps = 24;
struct Widening {
  std::array<Angle, kSteps + 1> by_step;
  double steps_a_m = 0;
  explicit Widening(const FigureLight& l) : steps_a_m(kSteps / double(l.reach)) {
    for (size_t i = 0; i <= kSteps; ++i)
      by_step[i] = angle(search_reach(l.source, double(i) / steps_a_m));
  }
  const Angle& past(double metres) const {
    return by_step[size_t(std::clamp(metres * steps_a_m, 0.0, double(kSteps)))];
  }
};

// The furthest along axis `k` (times `sign`) of what lies within `wide` of `way`, `near` to `far`
// along it.
double furthest(const CasterWay& way, const Angle& wide, size_t k, double sign, double near,
                double far) {
  const double along = sign * way.axis[k];
  const double most =
      along >= wide.cosine
          ? 1.0
          : along * wide.cosine + std::sqrt(std::max(1 - along * along, 0.0)) * wide.sine;
  return most * (most >= 0 ? far : near);
}

Box box_of(const FigureLight& l, const CasterWay& way, const Widening& widening) {
  const bool all_round = way.half >= kHalfTurn;
  const Angle wide = angle(way.half).plus(widening.past(way.nearest));
  Box b;
  for (size_t k = 0; k < 3; ++k) {
    const double up = all_round ? l.reach : furthest(way, wide, k, 1, way.nearest, l.reach);
    const double down = all_round ? l.reach : furthest(way, wide, k, -1, way.nearest, l.reach);
    b.hi[k] = l.at[k] + up + kHair;
    b.lo[k] = l.at[k] - down - kHair;
  }
  return b;
}

bool in_view(const FigureView& view, const Box& b) {
  if (view.planes == nullptr) return true;
  const float lo[3] = {float(b.lo[0]), float(b.lo[1]), float(b.lo[2])};
  const float hi[3] = {float(b.hi[0]), float(b.hi[1]), float(b.hi[2])};
  return box_may_show(view.planes, view.eye, lo, hi);
}

// The stretch of a row along x that a cone round `axis` can meet, widened by a ball: the row passes
// `q` (from the light, x aside) and `cosine` is the cone's. Never too short.
struct Stretch {
  double from, to;
};
constexpr double kEndless = 1e9;
Stretch stretch_of(const Vec& axis, const Angle& wide, double ball, double y, double z) {
  constexpr Stretch kAll{-kEndless, kEndless}, kNone{kEndless, -kEndless};
  if (wide.cosine <= 0.05 || wide.sine <= 1e-4) return kAll;
  // The cone moved back along its middle until the ball fits inside it.
  const double back = ball / wide.sine;
  const double qx = axis[0] * back, qy = y + axis[1] * back, qz = z + axis[2] * back;
  // Where (q + x) . axis = |q + x| cosine: a square in the way from the moved tip.
  const double c2 = wide.cosine * wide.cosine;
  const double a = axis[0] * axis[0] - c2;
  const double flat = qy * axis[1] + qz * axis[2];
  const double b = axis[0] * flat;
  const double c = flat * flat - c2 * (qy * qy + qz * qz);
  if (std::abs(a) < 1e-6) return kAll;
  const double root2 = b * b - a * c;
  if (root2 < 0) return a < 0 ? kNone : kAll;
  const double root = std::sqrt(root2);
  const double low = std::min((-b - root) / a, (-b + root) / a) - qx - kHair;
  const double high = std::max((-b - root) / a, (-b + root) / a) - qx + kHair;
  if (a > 0)
    return axis[0] > 0 ? Stretch{high - 2 * kHair, kEndless} : Stretch{-kEndless, low + 2 * kHair};
  // Between the two, ahead of the tip or all behind it.
  const double middle = (low + high) / 2 + qx;
  return axis[0] * middle + flat >= 0 ? Stretch{low, high} : kNone;
}

struct Strip {
  uint32_t light;
  const CasterWay* way;
  Box box;
};

}  // namespace

namespace {

bool wet(const Map& map, uint32_t leaf) {
  const Cell c = leaf_cell(map, map.leaves[leaf]);
  return c == Cell::water || c == Cell::slime || c == Cell::lava;
}

// World metres in the map's own frame (map.hpp's to_engine, back).
std::array<float, 3> in_map(const float p[3]) {
  return {float(p[0] / kUnitM), float(p[2] / kUnitM), float(p[1] / kUnitM)};
}

}  // namespace

CasterRooms::CasterRooms(const Map& map, std::span<const CasterBox> boxes) : map_(&map) {
  if (map.leaves.empty() || map.clusters <= 0) return;
  std::array<uint32_t, 64> leaves;
  for (const CasterBox& b : boxes) {
    const std::array<float, 3> lo = in_map(b.lo), hi = in_map(b.hi);
    const uint32_t n =
        box_leaves(map, lo.data(), hi.data(), leaves.data(), uint32_t(leaves.size()));
    const std::span<const uint32_t> in =
        std::span(leaves).first(std::min<size_t>(n, leaves.size()));
    const size_t before = clusters_.size();
    for (const uint32_t leaf : in)
      if (map.leaves[leaf].cluster >= 0) clusters_.push_back(map.leaves[leaf].cluster);
    anywhere_.push_back(n > leaves.size() || clusters_.size() == before ||
                        std::ranges::any_of(in, [&](uint32_t leaf) { return wet(map, leaf); }));
    ends_.push_back(clusters_.size());
  }
}

void CasterRooms::boxes_seen(const float at[3], std::span<const CasterBox> boxes,
                             std::vector<CasterBox>* out) const {
  out->assign(boxes.begin(), boxes.end());
  if (ends_.size() != boxes.size()) return;
  const std::array<float, 3> p = in_map(at);
  if (wet(*map_, leaf_at(*map_, p.data()))) return;
  std::vector<uint8_t> seen;
  clusters_seen_from(*map_, p.data(), 8, seen);
  out->clear();
  for (size_t i = 0; i < boxes.size(); ++i) {
    const std::span<const int32_t> rooms =
        std::span(clusters_).first(ends_[i]).subspan(i == 0 ? 0 : ends_[i - 1]);
    if (anywhere_[i] != 0 || std::ranges::any_of(rooms, [&](int32_t c) {
          return size_t(c) / 8 >= seen.size() || (seen[size_t(c) / 8] >> (c % 8) & 1) != 0;
        }))
      out->push_back(boxes[i]);
  }
}

double search_reach(double source, double far) {
  constexpr double kTexel = 0.012;  // the cube's texel a tap reads, and a hair
  return std::min(4 * std::max(source, 0.01) / std::max(far, 0.1), 0.15) + kTexel;
}

FigureCells mark_figure_cells(std::span<const FigureLight> lights, const FigureView& view,
                              std::span<uint32_t, kFigureCellWords> words) {
  std::ranges::fill(words, 0u);
  FigureCells out;
  thread_local std::vector<Strip> strips;
  thread_local std::vector<Widening> widenings;
  strips.clear();
  widenings.clear();
  constexpr double kFar = std::numeric_limits<double>::max();
  Box all{{kFar, kFar, kFar}, {-kFar, -kFar, -kFar}};
  for (uint32_t i = 0; i < lights.size(); ++i) {
    widenings.emplace_back(lights[i]);
    for (const CasterWay& way : lights[i].casters) {
      const Box b = box_of(lights[i], way, widenings.back());
      if (!in_view(view, b)) continue;
      strips.push_back({i, &way, b});
      for (size_t k = 0; k < 3; ++k) {
        all.lo[k] = std::min(all.lo[k], b.lo[k]);
        all.hi[k] = std::max(all.hi[k], b.hi[k]);
      }
    }
  }
  if (strips.empty()) return out;
  Vec cell;
  double across = 0;
  for (size_t k = 0; k < 3; ++k) {
    cell[k] = (all.hi[k] - all.lo[k]) / kDims[k];
    out.corner[k] = float(all.lo[k]);
    out.per_m[k] = float(1 / cell[k]);
    across += cell[k] * cell[k];
  }
  const double ball = std::sqrt(across) / 2 + kHair;  // round a cell
  for (const Strip& s : strips) {
    const FigureLight& l = lights[s.light];
    std::array<uint32_t, 3> first, last;
    Vec start;  // the first cell's middle from the light
    for (size_t k = 0; k < 3; ++k) {
      const double most = kDims[k] - 1;
      first[k] = uint32_t(std::clamp((s.box.lo[k] - all.lo[k]) / cell[k], 0.0, most));
      last[k] = uint32_t(std::clamp((s.box.hi[k] - all.lo[k]) / cell[k], 0.0, most));
      start[k] = all.lo[k] + (first[k] + 0.5) * cell[k] - l.at[k];
    }
    const bool all_round = s.way->half >= kHalfTurn;
    const Angle half = angle(s.way->half);
    const double least = std::max(s.way->nearest - ball, 0.0), most = l.reach + ball;
    const double least2 = least * least, most2 = most * most;
    const Widening& widening = widenings[s.light];
    // A row of cells at a time: the cone where the row is nearest the light, a ball round a cell
    // wider, and the light's reach.
    double z = start[2];
    for (uint32_t iz = first[2]; iz <= last[2]; ++iz, z += cell[2]) {
      double y = start[1];
      for (uint32_t iy = first[1]; iy <= last[1]; ++iy, y += cell[1]) {
        const double flat2 = y * y + z * z;
        if (flat2 >= most2) continue;
        const double out_to = std::sqrt(most2 - flat2);
        Stretch met{-out_to, out_to};
        if (!all_round) {
          const Angle wide = half.plus(widening.past(std::max(least, std::sqrt(flat2) - ball)));
          const Stretch cone = stretch_of(s.way->axis, wide, ball, y, z);
          met = {std::max(met.from, cone.from), std::min(met.to, cone.to)};
        }
        const auto cell_at = [&](double x) {  // cells from the first to a place along the row
          return std::clamp((x - start[0]) / cell[0], -1.0, double(kDims[0]));
        };
        const auto from = first[0] + uint32_t(std::ceil(std::max(cell_at(met.from), 0.0)));
        const auto end =
            std::min(first[0] + uint32_t(std::floor(cell_at(met.to)) + 1), last[0] + 1);
        const uint32_t row = kDims[0] * (iy + kDims[1] * iz);
        for (uint32_t ix = from; ix < end; ++ix) {
          const double x = start[0] + (ix - first[0]) * cell[0];
          if (x * x + flat2 < least2) continue;  // between the light and the figure
          words[(row + ix) / 2] |= 1u << (s.light + 16 * ((row + ix) % 2));
        }
      }
    }
  }
  return out;
}

void mark_figure_ways(const FigureLight& light, const FigureView& view,
                      std::span<uint32_t, kWayWords> words) {
  std::ranges::fill(words, 0xffffffffu);
  const Widening widening(light);
  // A texel's corner is at most this far from its middle, radians (the face's middle ones').
  const double corner = std::sqrt(2.0) / kWaySide;
  const auto edge_of = [](double t) {  // the texel a tangent -1..1 lies in
    return uint32_t(std::clamp((0.5 + 0.5 * t) * kWaySide, 0.0, double(kWaySide - 1)));
  };
  for (const CasterWay& way : light.casters) {
    if (!in_view(view, box_of(light, way, widening))) continue;
    const auto near = uint32_t(std::clamp(way.nearest / light.reach, 0.0, 1.0) * (kNoCaster - 1));
    const bool all_round = way.half >= kHalfTurn;
    const Angle wide = angle(way.half).plus(widening.past(way.nearest)).plus(angle(corner));
    const bool half_round = all_round || wide.cosine <= 0;
    for (size_t face = 0; face < 6; ++face) {
      const size_t m = face / 2, u = (m + 1) % 3, v = (m + 2) % 3;
      const double sign = face % 2 == 0 ? 1 : -1;
      const double ahead = sign * way.axis[m];
      // The tangents of the face the cone falls between, each way: its outline seen along the
      // other. A cone that wraps past the face's side has none, and is asked a texel at a time.
      std::array<uint32_t, 2> first = {0, 0}, last = {kWaySide - 1, kWaySide - 1};
      if (!half_round) {
        const std::array<double, 2> across = {way.axis[u], way.axis[v]};
        bool off = false;
        for (size_t k = 0; k < 2; ++k) {
          const double flat2 = ahead * ahead + across[k] * across[k];
          const double s2 = wide.sine * wide.sine;
          if (flat2 <= s2) continue;  // round the other axis: any tangent
          // The outline's two ways: the middle's turned by the angle whose sine is sine / flat.
          const double c = std::sqrt(flat2 - s2);
          const double low_z = ahead * c + across[k] * wide.sine;
          const double low_x = across[k] * c - ahead * wide.sine;
          const double high_z = ahead * c - across[k] * wide.sine;
          const double high_x = across[k] * c + ahead * wide.sine;
          if (low_z <= 0 && high_z <= 0) {
            off = true;  // all of it behind the face
            break;
          }
          const double low = low_z > 0 ? low_x / low_z : -2;
          const double high = high_z > 0 ? high_x / high_z : 2;
          if (low > 1 || high < -1) {
            off = true;
            break;
          }
          first[k] = edge_of(low);
          last[k] = edge_of(high);
        }
        if (off) continue;
      }
      const auto middle = [](uint32_t n) { return (2.0 * n + 1) / kWaySide - 1; };
      for (uint32_t row = first[1]; row <= last[1]; ++row) {
        const double y = middle(row);
        for (uint32_t col = first[0]; col <= last[0]; ++col) {
          const double x = middle(col);
          const double along = ahead + way.axis[u] * x + way.axis[v] * y;
          if (!all_round && along < wide.cosine * std::sqrt(1 + x * x + y * y)) continue;
          const uint32_t at =
              uint32_t(face) * kWaySide * kWaySide + (kWaySide - 1 - row) * kWaySide + col;
          uint32_t& word = words[at / 2];
          const uint32_t shift = 16 * (at % 2);
          if (near < (word >> shift & 0xffffu)) word = (word & ~(0xffffu << shift)) | near << shift;
        }
      }
    }
  }
}

bool reaches_pool(const FigureLight& light, const float plan[4], float level) {
  const double x = std::clamp(double(light.at[0]), double(plan[0]), double(plan[2])) - light.at[0];
  const double z = std::clamp(double(light.at[2]), double(plan[1]), double(plan[3])) - light.at[2];
  const double y = std::max(double(light.at[1]) - level, 0.0);
  return x * x + y * y + z * z < double(light.reach) * light.reach;
}

}  // namespace ge::brush::app
