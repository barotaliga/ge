// GPU TIME PER PASS: a pair of timestamp queries around each pass, resolved after the passes
// and read back a frame or more later (docs/rendering.md § Measurement). Without the
// `timestamp-query` tier the timer is inert: `writes` hands back nullptr, so a pass descriptor
// takes no timestamps, and every reading is NaN (the frame's stats print "gpu ms: n/a").
//
// The readback's callback can run after the timer is gone (the device's teardown completes any
// map still in flight), so it writes only into state it shares, never into the timer itself.
//
// Times from a software adapter say nothing about a real GPU: never make a performance
// claim from them (perf skill).
//
// ge:summary GPU time per pass from timestamp query pairs, read back a frame late
// ge:keywords gpu timer timestamp timestamp-query query-set resolve gpu-ms per-pass profile
// ge:keywords pass-timestamp-writes measurement start_ms gpu-timeline gaps begin_ns
// ge:skill gpu perf
// ge:test tests/gpu_timer_test.cpp
#pragma once

#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

#include "gpu/device.hpp"

namespace ge::gpu {

// The readings' conversion: `stamps` holds each pass's begin and end (2 × `passes`, GPU ns);
// `own` is each pass's time past the latest end before it (PassTimer::ms), `span` its raw span,
// `start` its begin after the first pass's, all ms; NaN where a pass's end is before its begin.
void pass_times(const uint64_t* stamps, size_t passes, std::vector<double>& own,
                std::vector<double>& span, std::vector<double>& start);

class PassTimer {
 public:
  // Room for `passes` passes. False (and inert) without the timestamp-query tier.
  bool init(Device& device, std::string_view label, uint32_t passes);
  bool active() const { return static_cast<bool>(queries_); }

  // The timestamp writes for pass `i`, to set on its pass descriptor; nullptr when inert.
  const wgpu::PassTimestampWrites* writes(uint32_t i) const;
  // After the passes, in the same encoder: resolve the queries and copy them out. False when this
  // frame goes unmeasured: inert, or the last readings are still on their way.
  bool resolve(wgpu::CommandEncoder& encoder);
  // After the submit: start reading them back, when `resolve` copied them.
  void request(Device& device);
  // Whether the readings have arrived (never blocks); `wait` blocks (tests and labs only).
  bool ready(Device& device);
  void wait(Device& device);
  // How many readings have arrived: a change says the last frame resolved is the one `ms` tells of.
  uint64_t reads() const { return readings_->reads; }

  // The last readings' time for pass `i`, ms: its own, from its start or the latest end of the
  // passes before it, whichever is later, to its end. A tiled GPU (Apple's) starts a pass's
  // vertex work while earlier passes still shade, so a pass's raw span reaches back over theirs
  // and every pass after a heavy one would read about as long as it; this charges each the time
  // it added. The passes' times sum to the frame's GPU span. NaN when inert or not yet read.
  double ms(uint32_t i) const;
  // Its raw span, start stamp to end stamp, overlap included; NaN as `ms`.
  double span_ms(uint32_t i) const;
  // When pass `i` began, ms after the first pass began, on the GPU's own clock (its gaps are the
  // GPU's idle between passes; no offset to the CPU's clock is known); NaN as `ms`.
  double start_ms(uint32_t i) const;
  // The GPU's clock (ns) when the last readings' first pass began; 0 when inert or not yet read.
  // A calibrated clock (gpu/clock.hpp) places it on the CPU's: `start_ms` counts from it.
  uint64_t begin_ns() const { return readings_->begin_ns; }
  // Its query set (null when inert): a clock calibrated on it (gpu/clock.hpp) reads the same
  // time base as its passes, which on Metal a fresh query set does not.
  const wgpu::QuerySet& query_set() const { return queries_; }

 private:
  wgpu::QuerySet queries_;
  wgpu::Buffer resolved_, readback_;
  std::vector<wgpu::PassTimestampWrites> writes_;
  // What the readback's callback writes: shared with it, so it outlives the timer.
  struct Readings {
    std::vector<double> ms;
    std::vector<double> start_ms;
    std::vector<double> span_ms;
    uint64_t begin_ns = 0;
    uint64_t reads = 0;
    bool pending = false;
  };
  std::shared_ptr<Readings> readings_ = std::make_shared<Readings>();
  wgpu::Future future_{};
  bool resolved_now_ = false;  // this frame's stamps were copied out and wait for `request`
};

}  // namespace ge::gpu
