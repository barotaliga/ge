// A pool cut to where the map has it (pool_cut.hpp).
//
// ge:summary A pool's plan in wet, hidden and dry cells, and the rectangles that cover the wet
// ge:keywords pool cut liquid dry floor corridor rectangles greedy histogram cut_to_liquid
// ge:skill brush water
// ge:test tests/brush_pool_cut_test.cpp
#include "brush/app/pool_cut.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

#include "brush/survey.hpp"

namespace ge::brush::app {

namespace {

enum class Spot : uint8_t { hidden, wet, dry };

struct Plan {
  int nx = 0, nz = 0;
  double dx = 0, dz = 0;
  std::vector<Spot> spots;  // x fastest
  size_t at(int i, int j) const { return size_t(j) * size_t(nx) + size_t(i); }
};

// The map's own tops at a pool's level as triangles over the plan (x, z of each corner, m).
using Tri = std::array<double, 6>;
std::vector<Tri> tops_of(const Map& map, const LiquidPatch& p) {
  std::vector<Tri> out;
  for (const Surface& sf : map.surfaces) {
    if (sf.texture >= map.textures.size() || map.textures[sf.texture].liquid == Liquid::none)
      continue;
    for (uint32_t i = sf.first; i + 2 < sf.first + sf.count; i += 3) {
      Tri t;
      bool level = true;
      for (size_t k = 0; k < 3; ++k) {
        const float* v = map.vertices[map.indices[i + k]].pos;
        level = level && std::fabs(v[2] * kUnitM - p.level) < 0.03;
        t[2 * k] = v[0] * kUnitM;
        t[2 * k + 1] = v[1] * kUnitM;
      }
      if (level) out.push_back(t);
    }
  }
  return out;
}

bool over(const Tri& t, double x, double z) {
  bool left = true, right = true;
  for (size_t k = 0; k < 3; ++k) {
    const size_t n = (k + 1) % 3;
    const double side =
        (t[2 * n] - t[2 * k]) * (z - t[2 * k + 1]) - (t[2 * n + 1] - t[2 * k + 1]) * (x - t[2 * k]);
    left = left && side >= -1e-6;
    right = right && side <= 1e-6;
  }
  return left || right;
}

Plan plan_of(const Map& map, const LiquidPatch& p) {
  const double w = p.box[2] - p.box[0], d = p.box[3] - p.box[1];
  const double cell = std::max(kCutCellM, std::sqrt(w * d / kCutCells));
  Plan plan;
  plan.nx = std::max(1, int(std::ceil(w / cell - 1e-6)));
  plan.nz = std::max(1, int(std::ceil(d / cell - 1e-6)));
  plan.dx = w / plan.nx;
  plan.dz = d / plan.nz;
  plan.spots.assign(size_t(plan.nx) * size_t(plan.nz), Spot::hidden);
  // The tops first, so the map's tree is asked only about the cells they leave.
  for (const Tri& t : tops_of(map, p)) {
    const auto cells = [](double lo, double hi, double from, double step, int n) {
      return std::pair{std::clamp(int(std::floor((lo - from) / step)), 0, n),
                       std::clamp(int(std::ceil((hi - from) / step)), 0, n)};
    };
    const auto [i0, i1] = cells(std::min({t[0], t[2], t[4]}), std::max({t[0], t[2], t[4]}),
                                p.box[0], plan.dx, plan.nx);
    const auto [j0, j1] = cells(std::min({t[1], t[3], t[5]}), std::max({t[1], t[3], t[5]}),
                                p.box[1], plan.dz, plan.nz);
    for (int j = j0; j < j1; ++j)
      for (int i = i0; i < i1; ++i)
        if (over(t, p.box[0] + (i + 0.5) * plan.dx, p.box[1] + (j + 0.5) * plan.dz))
          plan.spots[plan.at(i, j)] = Spot::wet;
  }
  for (int j = 0; j < plan.nz; ++j) {
    for (int i = 0; i < plan.nx; ++i) {
      Spot& s = plan.spots[plan.at(i, j)];
      if (s == Spot::wet) continue;
      const auto cell_by = [&](double up) {
        const float at[3] = {float((p.box[0] + (i + 0.5) * plan.dx) / kUnitM),
                             float((p.box[1] + (j + 0.5) * plan.dz) / kUnitM),
                             float((p.level + up) / kUnitM)};
        return cell_at(map, at);
      };
      if (cell_by(0.05) != Cell::empty) continue;
      const Cell under = cell_by(-0.1);
      if (under == Cell::empty || under == Cell::solid) s = Spot::dry;
    }
  }
  return plan;
}

// Only the dry places three cells across or more are kept dry; the rest may be drawn over. Returns
// whether any is left.
bool keep_dry_places(Plan& plan) {
  std::vector<uint8_t> place(plan.spots.size(), 0);
  bool any = false;
  for (int j = 0; j + 2 < plan.nz; ++j) {
    for (int i = 0; i + 2 < plan.nx; ++i) {
      bool all = true;
      for (int k = 0; k < 9 && all; ++k)
        all = plan.spots[plan.at(i + k % 3, j + k / 3)] == Spot::dry;
      if (!all) continue;
      any = true;
      for (int k = 0; k < 9; ++k) place[plan.at(i + k % 3, j + k / 3)] = 1;
    }
  }
  for (size_t k = 0; k < place.size(); ++k)
    if (plan.spots[k] == Spot::dry && place[k] == 0) plan.spots[k] = Spot::hidden;
  return any;
}

struct Piece {
  int i0 = 0, j0 = 0, i1 = 0, j1 = 0;  // cells, the last past the end
  int gain = 0;                        // cells it lays that were still to lay
};

// The rectangle over no `closed` cell that takes in the most of `want`: every row in turn the foot
// of a histogram of the open cells over it, each bar's widest rectangle weighed by `want`'s sums.
Piece best_piece(const Plan& plan, const std::vector<uint8_t>& closed,
                 const std::vector<uint8_t>& want) {
  const int nx = plan.nx, nz = plan.nz;
  std::vector<int> sum(size_t(nx + 1) * size_t(nz + 1), 0);
  const auto at = [&](int i, int j) -> int& { return sum[size_t(j) * size_t(nx + 1) + size_t(i)]; };
  for (int j = 0; j < nz; ++j)
    for (int i = 0; i < nx; ++i)
      at(i + 1, j + 1) = at(i, j + 1) + at(i + 1, j) - at(i, j) + want[plan.at(i, j)];
  Piece best;
  std::vector<int> tall(size_t(nx) + 1, 0);
  std::vector<std::pair<int, int>> bars;  // from which column, how tall
  for (int j = 0; j < nz; ++j) {
    bars.clear();
    for (int i = 0; i <= nx; ++i) {
      int& t = tall[size_t(i)];
      t = i < nx && closed[plan.at(i, j)] == 0 ? t + 1 : 0;
      int from = i;
      while (!bars.empty() && bars.back().second >= t) {
        const auto [i0, high] = bars.back();
        bars.pop_back();
        const int j0 = j + 1 - high;
        const int gain = at(i, j + 1) - at(i0, j + 1) - at(i, j0) + at(i0, j0);
        if (gain > best.gain) best = {i0, j0, i, j + 1, gain};
        from = i0;
      }
      if (t > 0) bars.push_back({from, t});
    }
  }
  return best;
}

}  // namespace

std::vector<LiquidPatch> cut_to_liquid(const Map& map, const LiquidPatch& pool, int most) {
  const double box = (pool.box[2] - pool.box[0]) * (pool.box[3] - pool.box[1]);
  if (!(box > 0) || pool.model != 0) return {pool};
  Plan plan = plan_of(map, pool);
  if (!keep_dry_places(plan)) return {pool};
  // What is to be laid: the wet cells, and the hidden ones beside them (a wall that stands in half
  // a cell leaves the water in its other half).
  std::vector<uint8_t> want(plan.spots.size(), 0), closed(plan.spots.size(), 0);
  int wet = 0;
  for (int j = 0; j < plan.nz; ++j) {
    for (int i = 0; i < plan.nx; ++i) {
      const size_t here = plan.at(i, j);
      closed[here] = plan.spots[here] == Spot::dry;
      if (plan.spots[here] != Spot::wet) continue;
      ++wet;
      for (int b = std::max(0, j - 1); b <= std::min(plan.nz - 1, j + 1); ++b)
        for (int a = std::max(0, i - 1); a <= std::min(plan.nx - 1, i + 1); ++a)
          want[plan.at(a, b)] |= plan.spots[plan.at(a, b)] != Spot::dry;
    }
  }
  std::vector<LiquidPatch> out;
  int laid = 0;
  while (int(out.size()) < most) {
    Piece p = best_piece(plan, closed, want);
    if (p.gain == 0) break;
    // No later piece lays more than this one: a shore too ragged for the pieces left is told early.
    if (wet - laid - (most - int(out.size())) * p.gain > kCutLeftOut * wet) return {pool};
    // Drawn in to what it lays, off what is only hidden.
    int i0 = p.i1, i1 = p.i0, j0 = p.j1, j1 = p.j0, here = 0;
    for (int j = p.j0; j < p.j1; ++j) {
      for (int i = p.i0; i < p.i1; ++i) {
        const size_t k = plan.at(i, j);
        if (want[k] == 0) continue;
        i0 = std::min(i0, i), i1 = std::max(i1, i + 1);
        j0 = std::min(j0, j), j1 = std::max(j1, j + 1);
        want[k] = 0;
        if (plan.spots[k] == Spot::wet) closed[k] = 1, ++here;
      }
    }
    if (here == 0) continue;  // a wall's own cells
    laid += here;
    LiquidPatch piece = pool;
    piece.box[0] = pool.box[0] + i0 * plan.dx, piece.box[2] = pool.box[0] + i1 * plan.dx;
    piece.box[1] = pool.box[1] + j0 * plan.dz, piece.box[3] = pool.box[1] + j1 * plan.dz;
    piece.area = piece.largest = here * plan.dx * plan.dz;
    if (pool.kind == kLava &&
        std::min(piece.box[2] - piece.box[0], piece.box[3] - piece.box[1]) < kCutLavaLeastM)
      return {pool};
    double nearest = 1e300;  // its centre: the wet cell nearest its middle
    for (int j = j0; j < j1; ++j) {
      for (int i = i0; i < i1; ++i) {
        const double di = i + 0.5 - 0.5 * (i0 + i1), dj = j + 0.5 - 0.5 * (j0 + j1);
        if (plan.spots[plan.at(i, j)] != Spot::wet || di * di + dj * dj >= nearest) continue;
        nearest = di * di + dj * dj;
        piece.centre[0] = pool.box[0] + (i + 0.5) * plan.dx;
        piece.centre[1] = pool.box[1] + (j + 0.5) * plan.dz;
      }
    }
    out.push_back(piece);
  }
  if (wet == 0 || wet - laid > kCutLeftOut * wet) return {pool};
  return out;
}

}  // namespace ge::brush::app
