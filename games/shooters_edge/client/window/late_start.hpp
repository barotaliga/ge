// THE LATE START'S COST OF A FRAME, never waited for (vid_vsync_lagfix): the CPU's time from the
// frame's start (`pace`) to its present, less the acquire's wait (the display's, not the frame's),
// and the GPU's busy time on the world's passes (`gpu_busy.hpp`: the drawable wait left out), which
// arrives a frame or two late (NaN or 0 when nothing was timed). Waiting for an idle GPU to measure
// it would serialize the CPU and the GPU; `platform/pacing.hpp` § frame_cost.
//
// ge:summary The window's frame cost for the late start: CPU to present plus the GPU span
// ge:keywords late-start frame-cost vid_vsync_lagfix gpu-span late_start_cost
// ge:skill platform
#pragma once

#include <cmath>
#include <cstdint>

#include "platform/pacing.hpp"
#include "shooters_edge/client/window/gpu_busy.hpp"  // what main.cpp gives as the GPU's part

namespace shooters_edge::client {

inline void late_start_cost(ge::platform::Pacing& p, uint64_t start_ns, uint64_t submit_ns,
                            double gpu_ms) {
  if (!ge::platform::late_start_on(p) || start_ns == 0 || submit_ns <= start_ns + p.acquire_ns)
    return;
  const bool timed = std::isfinite(gpu_ms) && gpu_ms > 0;
  ge::platform::frame_cost(p, submit_ns - start_ns - p.acquire_ns,
                           timed ? static_cast<uint64_t>(gpu_ms * 1e6) : 0);
}

}  // namespace shooters_edge::client
