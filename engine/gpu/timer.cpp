// The timer's query set, its resolve and copy, and the readings' conversion to ms.
//
// ge:summary Timestamp query set, resolve, readback and conversion to milliseconds
// ge:keywords gpu timestamp resolve-query-set nanoseconds
// ge:skill gpu perf
// ge:test tests/gpu_timer_test.cpp
#include "gpu/timer.hpp"

#include <algorithm>
#include <limits>
#include <string>

#include "core/size.hpp"

namespace ge::gpu {

bool PassTimer::init(Device& device, std::string_view label, uint32_t passes) {
  readings_->ms.assign(passes, std::numeric_limits<double>::quiet_NaN());
  readings_->start_ms.assign(passes, std::numeric_limits<double>::quiet_NaN());
  readings_->span_ms.assign(passes, std::numeric_limits<double>::quiet_NaN());
  if (!device.features.has(Feature::timestamp_query) || passes == 0) return false;
  const std::string name(label);
  wgpu::QuerySetDescriptor qd{};
  qd.label = wgpu::StringView(name.data(), name.size());
  qd.type = wgpu::QueryType::Timestamp;
  qd.count = passes * 2;
  queries_ = device.device.CreateQuerySet(&qd);
  const uint64_t bytes = uint64_t{passes} * 2 * sizeof(uint64_t);
  wgpu::BufferDescriptor bd{};
  bd.size = bytes;
  bd.usage = wgpu::BufferUsage::QueryResolve | wgpu::BufferUsage::CopySrc;
  resolved_ = device.device.CreateBuffer(&bd);
  bd.usage = wgpu::BufferUsage::MapRead | wgpu::BufferUsage::CopyDst;
  readback_ = device.device.CreateBuffer(&bd);
  writes_.resize(passes);
  for (uint32_t i = 0; i < passes; ++i) {
    writes_[i].querySet = queries_;
    writes_[i].beginningOfPassWriteIndex = i * 2;
    writes_[i].endOfPassWriteIndex = i * 2 + 1;
  }
  return true;
}

void pass_times(const uint64_t* stamps, size_t passes, std::vector<double>& own,
                std::vector<double>& span, std::vector<double>& start) {
  constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();
  own.assign(passes, kNaN);
  span.assign(passes, kNaN);
  start.assign(passes, kNaN);
  uint64_t latest_end = 0;
  for (size_t i = 0; i < passes; ++i) {
    const uint64_t begin = stamps[i * 2], end = stamps[i * 2 + 1];
    if (begin >= stamps[0]) start[i] = static_cast<double>(begin - stamps[0]) / 1e6;
    if (end < begin) continue;  // not read: a pass left unstamped
    span[i] = static_cast<double>(end - begin) / 1e6;
    const uint64_t from = std::max(begin, latest_end);
    own[i] = end > from ? static_cast<double>(end - from) / 1e6 : 0.0;
    latest_end = std::max(latest_end, end);
  }
}

const wgpu::PassTimestampWrites* PassTimer::writes(uint32_t i) const {
  return active() && i < writes_.size() ? &writes_[i] : nullptr;
}

bool PassTimer::resolve(wgpu::CommandEncoder& encoder) {
  resolved_now_ = active() && !readings_->pending;
  if (!resolved_now_) return false;  // the last readings are still on their way: skip a frame
  const uint32_t count = static_cast<uint32_t>(writes_.size() * 2);
  encoder.ResolveQuerySet(queries_, 0, count, resolved_, 0);
  encoder.CopyBufferToBuffer(resolved_, 0, readback_, 0, uint64_t{count} * sizeof(uint64_t));
  return true;
}

void PassTimer::request(Device&) {
  if (!resolved_now_) return;
  resolved_now_ = false;
  readings_->pending = true;
  future_ = readback_.MapAsync(
      wgpu::MapMode::Read, 0, core::to_size(readback_.GetSize()),
      wgpu::CallbackMode::AllowProcessEvents,
      [r = readings_, buffer = readback_](wgpu::MapAsyncStatus status, wgpu::StringView) {
        if (status == wgpu::MapAsyncStatus::Success) {
          const auto* t = static_cast<const uint64_t*>(buffer.GetConstMappedRange());
          r->begin_ns = t[0];
          pass_times(t, r->ms.size(), r->ms, r->span_ms, r->start_ms);
          ++r->reads;
          buffer.Unmap();
        }
        r->pending = false;
      });
}

bool PassTimer::ready(Device& device) {
  if (readings_->pending) device.instance.ProcessEvents();
  return !readings_->pending;
}

void PassTimer::wait(Device& device) {
  if (readings_->pending) gpu::wait(device, future_);
}

double PassTimer::start_ms(uint32_t i) const {
  return i < readings_->start_ms.size() ? readings_->start_ms[i]
                                        : std::numeric_limits<double>::quiet_NaN();
}

double PassTimer::span_ms(uint32_t i) const {
  return i < readings_->span_ms.size() ? readings_->span_ms[i]
                                       : std::numeric_limits<double>::quiet_NaN();
}

double PassTimer::ms(uint32_t i) const {
  return i < readings_->ms.size() ? readings_->ms[i] : std::numeric_limits<double>::quiet_NaN();
}

}  // namespace ge::gpu
