// The calibration submits and the bound they give (gpu/clock.hpp).
//
// ge:summary Calibration submits of an empty timestamped pass, and the offset's tightest bound
// ge:keywords gpu clock calibration offset timestamp steady-clock
// ge:skill gpu perf
// ge:test tests/gpu_clock_test.cpp
#include "gpu/clock.hpp"

#include <algorithm>
#include <chrono>
#include <limits>
#include <vector>

namespace ge::gpu {
namespace {

int64_t steady_ns() {
  return std::chrono::duration_cast<std::chrono::nanoseconds>(
             std::chrono::steady_clock::now().time_since_epoch())
      .count();
}

void wait_idle(Device& device) {
  wait(device,
       device.queue.OnSubmittedWorkDone(wgpu::CallbackMode::WaitAnyOnly,
                                        [](wgpu::QueueWorkDoneStatus, wgpu::StringView) {}));
}

}  // namespace

GpuClock clock_from(std::span<const ClockSample> samples) {
  GpuClock c;
  if (samples.empty()) return c;
  int64_t upper = std::numeric_limits<int64_t>::max();
  int64_t lower = std::numeric_limits<int64_t>::min();
  for (const ClockSample& s : samples) {
    if (s.cpu_after_ns < s.cpu_before_ns || s.gpu_ns == 0) return c;
    const auto gpu = static_cast<int64_t>(s.gpu_ns);
    upper = std::min(upper, gpu - s.cpu_before_ns);
    lower = std::max(lower, gpu - s.cpu_after_ns);
  }
  c.valid = true;
  c.offset_ns = upper;
  // Samples that disagree (the clocks drifted, or a timestamp was quantized coarser than the
  // submit) can leave the lower bound above the upper: the spread is then 0, not negative.
  c.spread_ns = std::max<int64_t>(upper - lower, 0);
  c.samples = static_cast<int>(samples.size());
  c.last_gpu_ns = samples.back().gpu_ns;
  c.last_cpu_ns = samples.back().cpu_before_ns;
  return c;
}

GpuClock calibrate_clock(Device& device, int count) {
  if (!device.features.has(Feature::timestamp_query) || count <= 0) return {};
  wgpu::QuerySetDescriptor qd{};
  qd.label = "clock.calibration";
  qd.type = wgpu::QueryType::Timestamp;
  qd.count = 2;
  const wgpu::QuerySet queries = device.device.CreateQuerySet(&qd);
  wgpu::BufferDescriptor bd{};
  bd.label = "clock.resolved";
  bd.size = 2 * sizeof(uint64_t);
  bd.usage = wgpu::BufferUsage::QueryResolve | wgpu::BufferUsage::CopySrc;
  const wgpu::Buffer resolved = device.device.CreateBuffer(&bd);
  bd.label = "clock.readback";
  bd.usage = wgpu::BufferUsage::MapRead | wgpu::BufferUsage::CopyDst;
  const wgpu::Buffer readback = device.device.CreateBuffer(&bd);
  wgpu::PassTimestampWrites writes{};
  writes.querySet = queries;
  writes.beginningOfPassWriteIndex = 0;
  writes.endOfPassWriteIndex = 1;
  // The pass clears one texel and keeps it: an empty pass, or one whose result is thrown away,
  // may be dropped by the driver with its timestamps (Metal writes none for an empty compute pass).
  wgpu::TextureDescriptor td{};
  td.label = "clock.texel";
  td.size = {1, 1, 1};
  td.format = wgpu::TextureFormat::RGBA8Unorm;
  td.usage = wgpu::TextureUsage::RenderAttachment;
  const wgpu::Texture texel = device.device.CreateTexture(&td);
  const wgpu::TextureView texel_view = texel.CreateView();

  std::vector<ClockSample> samples;
  samples.reserve(static_cast<size_t>(count));
  for (int i = 0; i < count; ++i) {
    wait_idle(device);  // an idle queue: the pass runs as soon as it is submitted
    wgpu::CommandEncoder encoder = device.device.CreateCommandEncoder();
    wgpu::RenderPassColorAttachment colour{};
    colour.view = texel_view;
    colour.loadOp = wgpu::LoadOp::Clear;
    colour.storeOp = wgpu::StoreOp::Store;
    colour.clearValue = {0, 0, 0, static_cast<double>(i)};
    wgpu::RenderPassDescriptor pd{};
    pd.label = "clock.calibration";
    pd.colorAttachmentCount = 1;
    pd.colorAttachments = &colour;
    pd.timestampWrites = &writes;
    wgpu::RenderPassEncoder pass = encoder.BeginRenderPass(&pd);
    pass.End();
    encoder.ResolveQuerySet(queries, 0, 2, resolved, 0);
    encoder.CopyBufferToBuffer(resolved, 0, readback, 0, 2 * sizeof(uint64_t));
    const wgpu::CommandBuffer commands = encoder.Finish();
    ClockSample s;
    s.cpu_before_ns = steady_ns();
    device.queue.Submit(1, &commands);
    wait_idle(device);
    s.cpu_after_ns = steady_ns();
    uint64_t stamp = 0;
    wait(device, readback.MapAsync(
                     wgpu::MapMode::Read, 0, 2 * sizeof(uint64_t), wgpu::CallbackMode::WaitAnyOnly,
                     [&](wgpu::MapAsyncStatus status, wgpu::StringView) {
                       if (status != wgpu::MapAsyncStatus::Success) return;
                       stamp = static_cast<const uint64_t*>(readback.GetConstMappedRange())[0];
                       readback.Unmap();
                     }));
    if (stamp == 0) return {};  // the adapter wrote no timestamp: no clock
    s.gpu_ns = stamp;
    samples.push_back(s);
  }
  return clock_from(samples);
}

}  // namespace ge::gpu
