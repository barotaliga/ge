// THE GPU'S OWN WORK ON A FRAME: the time its passes ran, overlaps counted once (on a tiled GPU one
// pass's vertex work runs under the last one's fragments) and the gaps between them left out. A
// gap is the GPU idle, waiting for a free drawable on Metal (on the Mac most of a 120 Hz frame),
// never the frame's work: the span from the first pass to the last read it as cost and sank
// `r_quality auto` to level 1 at 5 ms of real work, and lengthened the late start's estimate
// (`late_start.hpp`). What `r_quality auto` and the late start read (`client/window/main.cpp`).
//
// ge:summary The GPU's busy time on a frame's passes, the idle gaps (drawable waits) left out
// ge:keywords gpu_busy_ms gpu-busy drawable-wait gpu-span r_quality late-start pass-timestamps
// ge:skill render
// ge:test tests/shooters_edge_client_gpu_busy_test.cpp
#pragma once

#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <utility>

namespace shooters_edge::client {

// `passes`: an array of the frame's pass rows (render::FrameStats::passes: draws, dispatches,
// gpu_ms, gpu_start_ms), the first `count` used. NaN when no pass that drew was timed.
template <class Pass, size_t N>
double gpu_busy_ms(const std::array<Pass, N>& passes, int count) {
  std::array<std::pair<double, double>, N> run{};  // [start, end), sorted by start
  size_t n = 0;
  for (size_t i = 0; i < N && static_cast<int>(i) < count; ++i) {
    const Pass& p = passes[i];
    if (p.draws + p.dispatches == 0 || !std::isfinite(p.gpu_ms) || !std::isfinite(p.gpu_start_ms))
      continue;
    size_t at = n++;
    for (; at > 0 && run[at - 1].first > p.gpu_start_ms; --at) run[at] = run[at - 1];
    run[at] = {p.gpu_start_ms, p.gpu_start_ms + p.gpu_ms};
  }
  if (n == 0) return std::numeric_limits<double>::quiet_NaN();
  double busy = 0;
  double end = run[0].first;
  for (size_t i = 0; i < n; ++i) {  // each pass's time past the end of those before it
    const auto& [from, to] = run[i];
    if (to > end) {
      busy += to - (from > end ? from : end);
      end = to;
    }
  }
  return busy;
}

}  // namespace shooters_edge::client
