// The GPU's busy time on a frame: passes in a row add up, an overlap counts once, an idle gap (a
// drawable wait) is left out, untimed and empty passes are skipped, nothing timed is NaN.
//
// ge:summary Tests gpu_busy_ms: overlaps once, idle gaps out, untimed passes skipped
// ge:keywords test gpu_busy_ms gpu-busy drawable-wait
// ge:skill testing render
#include <array>
#include <cmath>
#include <limits>

#include "check.hpp"
#include "shooters_edge/client/window/gpu_busy.hpp"

namespace {

struct Pass {
  double gpu_ms = 0;
  double gpu_start_ms = 0;
  unsigned draws = 1;
  unsigned dispatches = 0;
};

constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();

}  // namespace

TEST(passes_in_a_row_add_up_and_a_gap_is_left_out) {
  // 2 ms, 1 ms, then 6 ms idle for a drawable, then the 1 ms pass onto it: 4 ms of work, 10 of
  // span.
  const std::array<Pass, 8> p{{{2, 0}, {1, 2}, {1, 9}}};
  CHECK(shooters_edge::client::gpu_busy_ms(p, 3) == 4);
}

TEST(an_overlap_counts_once_whatever_the_order) {
  const std::array<Pass, 8> p{{{3, 2}, {3, 0}, {1, 1}}};  // [2,5) [0,3) [1,2): 0 to 5
  CHECK(shooters_edge::client::gpu_busy_ms(p, 3) == 5);
}

TEST(untimed_empty_and_unused_passes_are_skipped) {
  std::array<Pass, 8> p{{{2, 0}, {kNaN, 3}, {5, 4}, {1, 2}}};
  p[2].draws = 0;  // empty: its timestamps may not be written
  p[4] = {50, 0};  // past count
  CHECK(shooters_edge::client::gpu_busy_ms(p, 4) == 3);
  CHECK(std::isnan(shooters_edge::client::gpu_busy_ms(p, 0)));
}
