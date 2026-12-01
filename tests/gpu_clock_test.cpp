// The GPU's clock tied to the CPU's (engine/gpu/clock.hpp): the bound's arithmetic on made samples,
// then a calibration on the device, whose offset places a later submit's timestamp between the
// steady clock's reading before that submit and after its work was done.
//
// ge:summary Tests for the GPU clock's calibration: the offset's bounds, and a timestamp placed
// ge:keywords test gpu clock calibration offset spread drift timestamp clock-rate
// ge:skill gpu testing
#include <array>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <thread>

#include "check.hpp"
#include "gpu/clock.hpp"
#include "gpu/pipeline.hpp"
#include "gpu/target.hpp"
#include "gpu/test_scene.hpp"
#include "gpu/timer.hpp"
#include "gpu_support.hpp"

namespace {

int64_t steady_ns() {
  return std::chrono::duration_cast<std::chrono::nanoseconds>(
             std::chrono::steady_clock::now().time_since_epoch())
      .count();
}

}  // namespace

TEST(the_offset_is_the_tightest_upper_bound_and_the_spread_its_width) {
  // gpu - before: 1000, 900, 950 (the upper bounds); gpu - after: 700, 600, 820 (the lower).
  const std::array<ge::gpu::ClockSample, 3> s{{
      {.cpu_before_ns = 100, .cpu_after_ns = 400, .gpu_ns = 1100},
      {.cpu_before_ns = 1000, .cpu_after_ns = 1300, .gpu_ns = 1900},
      {.cpu_before_ns = 2000, .cpu_after_ns = 2130, .gpu_ns = 2950},
  }};
  const ge::gpu::GpuClock c = ge::gpu::clock_from(s);
  CHECK(c.valid);
  CHECK(c.offset_ns == 900);
  CHECK(c.spread_ns == 80);  // 900 - 820
  CHECK(c.samples == 3);
  // Every sample's timestamp maps to the CPU's clock at or after its submit.
  for (const auto& x : s) CHECK(c.to_cpu_ns(x.gpu_ns) >= x.cpu_before_ns);
}

TEST(a_sample_whose_clocks_run_backwards_or_without_a_stamp_gives_no_clock) {
  CHECK(!ge::gpu::clock_from({}).valid);
  const std::array<ge::gpu::ClockSample, 1> back{
      {{.cpu_before_ns = 50, .cpu_after_ns = 40, .gpu_ns = 90}}};
  CHECK(!ge::gpu::clock_from(back).valid);
  const std::array<ge::gpu::ClockSample, 1> none{
      {{.cpu_before_ns = 50, .cpu_after_ns = 60, .gpu_ns = 0}}};
  CHECK(!ge::gpu::clock_from(none).valid);
}

TEST(samples_that_disagree_give_no_negative_spread) {
  const std::array<ge::gpu::ClockSample, 2> s{{
      {.cpu_before_ns = 0, .cpu_after_ns = 10, .gpu_ns = 100},     // offset in [90, 100]
      {.cpu_before_ns = 500, .cpu_after_ns = 505, .gpu_ns = 700},  // in [195, 200]: drifted
  }};
  const ge::gpu::GpuClock c = ge::gpu::clock_from(s);
  CHECK(c.valid && c.offset_ns == 100 && c.spread_ns == 0);
}

TEST(drift_is_the_offsets_difference) {
  ge::gpu::GpuClock a, b;
  a.valid = b.valid = true;
  a.offset_ns = 1000;
  b.offset_ns = 1250;
  CHECK(ge::gpu::drift_ns(a, b) == 250);
  b.valid = false;
  CHECK(ge::gpu::drift_ns(a, b) == 0);
}

TEST(the_rate_is_the_gpu_time_that_passed_for_the_cpu_time) {
  const ge::gpu::ClockSample a[] = {{1000, 1100, 5000}, {2000, 2050, 5990}};
  const ge::gpu::GpuClock ca = ge::gpu::clock_from(a);
  CHECK(ca.valid && ca.at_cpu_ns == 2000 && ca.at_gpu_ns == 5990);  // the tightest sample
  ge::gpu::GpuClock b = ca;
  b.at_cpu_ns += 1'000'000;
  b.at_gpu_ns += 1'000'000;
  CHECK(ge::gpu::rate_between(ca, b) == 1.0);
  b.at_gpu_ns = ca.at_gpu_ns + 24'000;  // stamps that count a 24 MHz clock's ticks, not ns
  CHECK(ge::gpu::rate_between(ca, b) == 0.024);
  b.valid = false;
  CHECK(ge::gpu::rate_between(ca, b) == 0.0);
}

TEST(samples_that_jump_give_no_clock) {
  // Two submits 1 ms apart on the CPU whose stamps are 48 s apart backwards: not one clock.
  const std::array<ge::gpu::ClockSample, 2> s{{
      {1'000'000, 1'100'000, 50'000'000'000},
      {2'000'000, 2'100'000, 2'000'000'000},
  }};
  const ge::gpu::GpuClock c = ge::gpu::clock_from(s);
  CHECK(!c.valid && c.jumped);
  // Within the bound: a cross of half a millisecond (a coarse stamp) still gives a clock.
  const std::array<ge::gpu::ClockSample, 2> near{{
      {1'000'000, 1'100'000, 1'600'000},
      {2'000'000, 2'100'000, 2'000'000},
  }};
  CHECK(ge::gpu::clock_from(near).valid);
  ge::gpu::GpuClock a, b;
  a.valid = b.valid = true;
  b.at_cpu_ns = 1'000'000'000;
  b.at_gpu_ns = 1'005'000'000;
  CHECK(ge::gpu::steady(a, b));
  b.at_gpu_ns = 1'020'000'000;
  CHECK(!ge::gpu::steady(a, b));
}

TEST(a_calibrated_clock_places_a_later_pass_inside_its_submit_and_its_wait) {
  auto d = ge::test::test_device();
  if (!d) return;
  if (!d->features.has(ge::gpu::Feature::timestamp_query)) return;  // nothing to tie
  ge::gpu::PipelineSet manifest;
  const uint32_t scene = ge::gpu::add_test_scene(*d, manifest, wgpu::TextureFormat::RGBA8Unorm);
  CHECK(manifest.finish(*d));
  ge::gpu::end_load(*d);
  const ge::gpu::Target target = ge::gpu::create_target(*d, "clock.final", 64, 32);
  ge::gpu::PassTimer timer;
  CHECK(timer.init(*d, "clock.pass", 1));
  // Calibrated on the timer's own query set, whose stamps the pass below writes (on Metal another
  // set's may count from another base).
  const ge::gpu::GpuClock clock = ge::gpu::calibrate_clock(*d, timer.query_set(), 6);
  // An adapter whose stamps jump between submits (Metal on a Mac) is refused a clock, never given
  // a wrong one; nothing below can then be placed by it.
  CHECK(clock.valid != clock.jumped);
  if (!clock.valid) return;
  CHECK(clock.samples == 6);
  CHECK(clock.spread_ns >= 0);
  // A second calibration a tenth of a second later: the two agree on the rate, or the stamps are
  // not one clock and no reader may place by them (gpu-load then lays each frame by its wait).
  std::this_thread::sleep_for(std::chrono::milliseconds(100));
  const ge::gpu::GpuClock again = ge::gpu::calibrate_clock(*d, timer.query_set(), 6);
  if (!again.valid || !ge::gpu::steady(clock, again)) return;
  CHECK(ge::gpu::drift_ns(clock, again) < 1'000'000);

  wgpu::CommandEncoder encoder = d->device.CreateCommandEncoder();
  ge::gpu::draw_test_scene(encoder, manifest.render(scene), target.view, timer.writes(0));
  timer.resolve(encoder);
  const wgpu::CommandBuffer commands = encoder.Finish();
  const int64_t before = steady_ns();
  d->queue.Submit(1, &commands);
  timer.request(*d);
  timer.wait(*d);
  const int64_t after = steady_ns();
  CHECK(timer.begin_ns() != 0);
  // Placed by the newer calibration. The offset is an upper bound, so the pass is placed no
  // earlier than it ran: at or after the submit, give or take how far the two calibrations a tenth
  // of a second apart moved (a loaded machine's clocks drift by microseconds between them). It
  // ran before the readback came back, and the placement may be late by the spread.
  const int64_t began = again.to_cpu_ns(timer.begin_ns());
  const int64_t drift = std::abs(ge::gpu::drift_ns(clock, again));
  CHECK(began >= before - drift);
  CHECK(began <= after + again.spread_ns + drift);
  CHECK(began + static_cast<int64_t>(timer.ms(0) * 1e6) <= after + again.spread_ns + drift);
}
