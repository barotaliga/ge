// THE GPU'S CLOCK ON THE CPU'S: a timestamp query reads the GPU's own clock, which has no known
// offset to the CPU's steady clock, so a pass's time cannot be placed beside the CPU's work
// without one. `calibrate_clock` measures it: with the GPU idle, it notes the steady clock, submits
// a command buffer holding only a render pass that clears one texel and writes a timestamp (a pass
// with work in it: Metal writes no timestamp for an empty compute pass, and its stamp reads 0),
// and notes the clock again once that work is done. The timestamp was written between the two, so
// each sample bounds the offset (gpu - cpu) from both sides:
//
//   gpu - after  <=  offset  <=  gpu - before
//
// `clock_from` keeps the tightest upper bound (the smallest gpu - before), so every sample's
// timestamp maps to a CPU time at or after its submit: a GPU lane drawn with it never starts
// before the work was handed over. `spread_ns` is how far the true offset may lie below it (the
// largest gpu - after): the placement's uncertainty, which is the submit's latency on an idle GPU.
//
// ONE QUERY SET. On Metal, stamps from two query sets need not share a time base (a Mac's run read
// a second calibration's stamps 48 s before the first's, 2.8 s later on the CPU, while the frames'
// passes agreed with the first), so a clock that places a timer's passes is calibrated on that
// timer's own query set (`calibrate_clock(device, timer.query_set())`).
//
// The two clocks drift apart slowly (each runs on its own crystal); calibrate again before a long
// recording is read, and compare the two (`drift_ns`). Their RATE (`rate_between`: the GPU's ns
// that passed for each of the CPU's between two calibrations) says whether the timestamps count
// the CPU's nanoseconds at all: a drift of seconds over a run of seconds is a rate far from 1 (a
// driver whose stamps are ticks of another clock), which no offset can place. Without the
// `timestamp-query` tier the clock is invalid and nothing is placed by it.
//
// ge:summary The GPU's timestamp clock tied to the CPU's steady clock by a calibration submit
// ge:keywords gpu clock calibration offset timestamp steady-clock gpu-lane queue-time drift
// ge:keywords calibrate_clock clock_from to_cpu_ns load-monitor clock-rate rate_between metal
// ge:keywords query-set time-base
// ge:skill gpu perf
// ge:test tests/gpu_clock_test.cpp
#pragma once

#include <cstdint>
#include <span>

#include "gpu/device.hpp"

namespace ge::gpu {

// One calibration submit: the steady clock (ns) just before it and once its work was done, and
// the timestamp the GPU wrote in between (ns on the GPU's clock).
struct ClockSample {
  int64_t cpu_before_ns = 0;
  int64_t cpu_after_ns = 0;
  uint64_t gpu_ns = 0;
};

struct GpuClock {
  bool valid = false;
  int64_t offset_ns = 0;  // gpu - cpu: the tightest upper bound the samples give
  int64_t spread_ns = 0;  // the true offset lies in [offset_ns - spread_ns, offset_ns]
  int samples = 0;
  bool jumped = false;  // refused: the samples disagree by more than kJumpNs (see above)
  // The sample that gave the offset: the steady clock just before its submit, and its timestamp
  // (the points `rate_between` measures two calibrations' clocks between).
  int64_t at_cpu_ns = 0;
  uint64_t at_gpu_ns = 0;
  // A GPU timestamp as the CPU's steady clock read it (ns, the clock prof::now_ns reads).
  int64_t to_cpu_ns(uint64_t gpu_ns) const { return static_cast<int64_t>(gpu_ns) - offset_ns; }
};

// The most two samples' bounds may cross (a later sample's lower bound above an earlier one's
// upper, from drift or a coarse stamp) before the stamps are taken to jump.
constexpr int64_t kJumpNs = 1'000'000;

// The clock from its samples (pure: the calibration's arithmetic, tested without a GPU). Invalid
// when there is none, a sample whose clocks run backwards (after before before), or samples whose
// bounds cross by more than kJumpNs (then `jumped` too).
GpuClock clock_from(std::span<const ClockSample> samples);

// Measures the offset on `device` by `count` calibration submits (8 by default), each waited for,
// writing its stamps into the first two slots of `on` (a timer's query set, whose passes the clock
// will place; its readings are overwritten, so call it between frames) or of a query set of its
// own when `on` is null. For load and labs only: it blocks. Invalid without the timestamp-query
// tier.
GpuClock calibrate_clock(Device& device, const wgpu::QuerySet& on, int count = 8);
GpuClock calibrate_clock(Device& device, int count = 8);

// How far the offset moved between two calibrations (b's offset minus a's), ns; 0 when either is
// invalid.
inline int64_t drift_ns(const GpuClock& a, const GpuClock& b) {
  return a.valid && b.valid ? b.offset_ns - a.offset_ns : 0;
}

// The GPU's nanoseconds that passed for each of the CPU's between calibrations `a` and `b` (1: the
// timestamps count the CPU's time; 1 + drift / elapsed in general); 0 when either is invalid or no
// CPU time passed between them.
inline double rate_between(const GpuClock& a, const GpuClock& b) {
  if (!a.valid || !b.valid || b.at_cpu_ns == a.at_cpu_ns) return 0;
  const double gpu = static_cast<double>(static_cast<int64_t>(b.at_gpu_ns - a.at_gpu_ns));
  return gpu / static_cast<double>(b.at_cpu_ns - a.at_cpu_ns);
}

// Whether two calibrations a moment apart agree that the stamps count the CPU's time (a rate
// within 1%): only then may a reader place work by either.
inline bool steady(const GpuClock& a, const GpuClock& b) {
  const double r = rate_between(a, b);
  return r > 0.99 && r < 1.01;
}

}  // namespace ge::gpu
