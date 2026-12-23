// The bend's sharing: the corners put in a grid of `reach` cells, each averaged over the ones near
// it that a gentle bend joins.
//
// ge:summary Defines share_round_bends: a grid of tile corners, the bend's test, the weighted mean
// ge:keywords relight bend share_round_bends grid neighbours facets weighted-mean
// ge:skill render
// ge:test tests/relight_field_test.cpp
#include "relight/bend.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>

#include "relight/crew.hpp"

namespace ge::relight {
namespace {

using Cell = std::array<int32_t, 3>;

constexpr double kTurned = 0.8;  // the least two corners' ways agree (cosine) to be one curve
constexpr double kFlat = 0.999;  // over this they lie on one flat wall
constexpr int kRounds = 2;

Cell cell_of(const float p[3], double reach) {
  return {static_cast<int32_t>(std::floor(p[0] / reach)),
          static_cast<int32_t>(std::floor(p[1] / reach)),
          static_cast<int32_t>(std::floor(p[2] / reach))};
}

struct Near {
  uint32_t node;
  float weight;
};

}  // namespace

void share_round_bends(std::span<const Node> nodes, double reach, size_t workers,
                       const std::atomic<bool>* stop, std::vector<float>& gain,
                       std::vector<std::array<float, 3>>& left) {
  std::vector<std::pair<Cell, uint32_t>> grid(nodes.size());
  for (size_t i = 0; i < nodes.size(); i++)
    grid[i] = {cell_of(nodes[i].p, reach), static_cast<uint32_t>(i)};
  std::sort(grid.begin(), grid.end());

  // Who each corner shares with; its last entry's weight is how much it keeps of its own.
  std::vector<std::vector<Near>> near(nodes.size());
  crew(nodes.size(), workers, stop, [&](size_t from, size_t to) {
    for (size_t i = from; i < to; i++) {
      const Node& a = nodes[i];
      const Cell c = cell_of(a.p, reach);
      double bend = 0, all = 0;
      std::vector<Near>& mine = near[i];
      for (int32_t x = c[0] - 1; x <= c[0] + 1; x++)
        for (int32_t y = c[1] - 1; y <= c[1] + 1; y++) {
          const std::pair<Cell, uint32_t> first{{x, y, c[2] - 1}, 0};
          for (auto at = std::lower_bound(grid.begin(), grid.end(), first);
               at != grid.end() && at->first <= Cell{x, y, c[2] + 1}; ++at) {
            const Node& b = nodes[at->second];
            double d2 = 0, turned = 0, off_a = 0, off_b = 0;
            for (size_t k = 0; k < 3; k++) {
              const double d = double{b.p[k]} - a.p[k];
              d2 += d * d;
              turned += double{a.n[k]} * b.n[k];
              off_a += d * a.n[k];
              off_b += d * b.n[k];
            }
            if (d2 >= reach * reach || turned < kTurned) continue;
            // Round one bend, neither stands far off the other's plane; a step up or a wall
            // behind does.
            const double most = 0.45 * std::sqrt(d2) + 0.02;
            if (std::abs(off_a) > most || std::abs(off_b) > most) continue;
            const double s = 1 - d2 / (reach * reach);
            const double w = s * s;
            all += w;
            if (turned < kFlat) bend += w;
            mine.push_back({at->second, static_cast<float>(w)});
          }
        }
      if (bend <= 0) {
        mine.clear();
        continue;
      }
      // A corner at the bend shares wholly, one a reach away hardly at all: no line where it ends.
      const double share = std::min(4 * bend / all, 1.0);
      for (Near& n : mine) n.weight = static_cast<float>(n.weight * share / all);
      mine.push_back({static_cast<uint32_t>(i), static_cast<float>(1 - share)});
    }
  });

  for (int round = 0; round < kRounds; round++) {
    std::vector<float> g = gain;
    std::vector<std::array<float, 3>> l = left;
    crew(nodes.size(), workers, stop, [&](size_t from, size_t to) {
      for (size_t i = from; i < to; i++) {
        if (near[i].empty()) continue;
        double sum = 0, rest[3] = {0, 0, 0};
        for (const Near& n : near[i]) {
          sum += double{n.weight} * gain[n.node];
          for (size_t k = 0; k < 3; k++) rest[k] += double{n.weight} * left[n.node][k];
        }
        g[i] = static_cast<float>(sum);
        for (size_t k = 0; k < 3; k++) l[i][k] = static_cast<float>(rest[k]);
      }
    });
    gain.swap(g);
    left.swap(l);
  }
}

}  // namespace ge::relight
