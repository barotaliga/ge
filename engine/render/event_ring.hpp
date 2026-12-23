// EVENTS KEPT ON THE GPU, EACH WRITTEN ONCE, for a pass whose every picture is worked out from an
// event and the clock (render/splat.hpp, render/swipe.hpp): the ring of records, what of it is new
// and still to be sent, what of it is over, and the clock kept small enough for a float.
//
// A record has a `born` in seconds since the ring's epoch. A ring that is full writes over its
// oldest. A record is never changed once sent: the GPU ages it.
//
// THE SEE-THROUGH PIPELINE such a pass draws with is here too (`add_over_pipeline`): premultiplied
// colour over the picture (`colour.rgb + picture x (1 - colour.a)`), the strongest reactive mark
// kept in the motion target's blue, tested against the depth and writing none.
//
// ge:summary A ring of events each uploaded once and aged on the GPU, and the see-through pipeline
// ge:keywords render event ring record upload once epoch clock over pipeline premultiplied reactive
// ge:keywords add_event send_events draw_events add_over_pipeline event-ring event-clock
// ge:skill render
// ge:test tests/render_event_ring_test.cpp
#pragma once

#include <algorithm>
#include <cstdint>
#include <string_view>
#include <vector>

#include "core/size.hpp"
#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "render/frame.hpp"

namespace ge::render {

// How long an epoch runs before the clock is set back, s: a float still counts tenths of a
// millisecond then.
inline constexpr double kEventEpochS = 1000;

template <class Record>
struct EventRing {
  std::vector<Record> ring;  // its size is the most kept at once
  uint64_t added = 0;        // ever
  uint64_t sent = 0;         // of those, on the GPU
  uint64_t from = 0;         // the oldest that may still show
  double epoch = 0;          // the records' zero, s
  wgpu::Buffer buffer;
};

template <class Record>
void clear_events(EventRing<Record>& r) {
  r.added = r.sent = r.from = 0;
}

template <class Record>
bool events_live(const EventRing<Record>& r) {
  return r.from < r.added;
}

// Takes one in; `born_s` on the game's clock.
template <class Record>
Record& add_event(EventRing<Record>& r, Record g, double born_s) {
  if (r.added == 0) r.epoch = born_s;
  g.born = static_cast<float>(born_s - r.epoch);
  Record& at = r.ring[core::to_size(r.added % r.ring.size())];
  at = g;
  ++r.added;
  r.from = std::max(r.from, r.added > r.ring.size() ? r.added - r.ring.size() : 0);
  return at;
}

// Lets go of the oldest once `over(record, age)`; sets the epoch back when it has run long. The
// records' clock at `now_s`.
template <class Record, class Over>
float age_events(EventRing<Record>& r, double now_s, Over over) {
  if (now_s - r.epoch > kEventEpochS && events_live(r)) {
    const auto by = static_cast<float>(now_s - r.epoch);
    for (Record& g : r.ring) g.born -= by;
    r.epoch = now_s;
    r.sent = r.from;
  }
  const auto now = static_cast<float>(now_s - r.epoch);
  while (r.from < r.added) {
    const Record& g = r.ring[core::to_size(r.from % r.ring.size())];
    if (!over(g, now - g.born)) break;
    ++r.from;
  }
  return now;
}

// Writes what is new to the buffer.
template <class Record>
void send_events(gpu::Device& device, EventRing<Record>& r) {
  const uint64_t cap = r.ring.size();
  r.sent = std::max(r.sent, r.from);
  while (r.sent < r.added) {
    const uint64_t first = r.sent % cap;
    const uint64_t n = std::min<uint64_t>(r.added - r.sent, cap - first);
    device.queue.WriteBuffer(r.buffer, first * sizeof(Record), &r.ring[core::to_size(first)],
                             core::to_size(n * sizeof(Record)));
    r.sent += n;
  }
}

// The live ones as one draw, or two where the ring turns over; an instance's index is its place in
// the buffer.
template <class Record>
void draw_events(const EventRing<Record>& r, OverPass& over, uint32_t vertices) {
  const uint64_t cap = r.ring.size();
  for (uint64_t at = r.from; at < r.added;) {
    const auto first = static_cast<uint32_t>(at % cap);
    const auto n = static_cast<uint32_t>(std::min<uint64_t>(r.added - at, cap - first));
    over.open().Draw(vertices, n, 0, first);
    ++over.rec.current().draws;
    at += n;
  }
}

struct OverPipeline {
  std::string_view label;
  wgpu::ShaderModule module;
  const char* vertex = nullptr;
  const char* fragment = nullptr;
  wgpu::PipelineLayout layout;
  wgpu::CullMode cull = wgpu::CullMode::None;
};
uint32_t add_over_pipeline(gpu::Device& device, gpu::PipelineSet& pipelines, const OverPipeline& p);

// A pixel's height one metre off, m.
float pixel_at_metre(const FrameView& view, uint32_t height);

}  // namespace ge::render
