// The pass timer's readings (engine/gpu/timer.hpp) on made stamps: passes one after another keep
// their spans, and passes a tiled GPU overlaps are charged only the time each added.
//
// ge:summary Tests for the pass timer's conversion: own time past earlier passes, raw spans, starts
// ge:keywords test gpu timer pass-timestamp-writes overlap tiled own-time span start_ms
// ge:skill gpu testing
#include <cmath>
#include <cstdint>
#include <vector>

#include "check.hpp"
#include "gpu/timer.hpp"

namespace {

bool near(double a, double b) { return std::fabs(a - b) < 1e-9; }

}  // namespace

TEST(passes_one_after_another_keep_their_whole_spans) {
  // 1 ms, a 0.5 ms gap, 2 ms.
  const std::vector<uint64_t> t = {1'000'000, 2'000'000, 2'500'000, 4'500'000};
  std::vector<double> own, span, start;
  ge::gpu::pass_times(t.data(), 2, own, span, start);
  CHECK(near(own[0], 1.0) && near(own[1], 2.0));
  CHECK(near(span[0], 1.0) && near(span[1], 2.0));
  CHECK(near(start[0], 0.0) && near(start[1], 1.5));
}

TEST(passes_that_overlap_a_heavy_one_are_charged_only_what_they_add) {
  // The world's pass 0..1.2 ms; the next two start early (vertex work beside its shading) and end
  // 0.02 and 0.05 ms after it: each raw span reads about 1.2 ms, their own times are small.
  const std::vector<uint64_t> t = {0,      1'200'000, 10'000,    1'220'000,
                                   20'000, 1'270'000, 1'300'000, 1'300'000};
  std::vector<double> own, span, start;
  ge::gpu::pass_times(t.data(), 4, own, span, start);
  CHECK(near(own[0], 1.2) && near(own[1], 0.02) && near(own[2], 0.05) && near(own[3], 0.0));
  CHECK(near(span[1], 1.21) && near(span[2], 1.25));
  CHECK(near(own[0] + own[1] + own[2] + own[3], 1.27));  // the frame's GPU span, gaps aside
}

TEST(a_pass_left_unstamped_reads_nan_and_moves_nothing) {
  const std::vector<uint64_t> t = {0, 1'000'000, 5, 3, 1'000'000, 1'500'000};
  std::vector<double> own, span, start;
  ge::gpu::pass_times(t.data(), 3, own, span, start);
  CHECK(std::isnan(own[1]) && std::isnan(span[1]));
  CHECK(near(own[2], 0.5));
}
