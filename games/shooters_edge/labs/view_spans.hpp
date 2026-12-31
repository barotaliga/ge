// ONE VIEW TIMED for the labs: what a spot a player reports costs the GPU, with no demo that
// passes it. The view is drawn over and over, its clock running, each frame waited for so that its
// times are read: with one in flight every second frame's were lost, and with them all of what runs
// on an even beat (a kept room's face every sixth frame). The first frames (the histories filling,
// the pipelines first used) are left out. The answer is `se-timedemo`'s: the span's median, then
// each pass, the dearest first; and the dearest frame's span, which such work is seen by.
//
// ge:summary Labs' helper: the GPU span and the passes of one staged view, drawn many times
// ge:keywords lab view spans gpu-span pass-times slow-spot price staged-view time_view
// ge:skill perf labs
#pragma once

#include <algorithm>
#include <string>

#include "gpu/target.hpp"
#include "lab/lab.hpp"
#include "shooters_edge/client/demos/timedemo.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/world/world_draw.hpp"

namespace shooters_edge::labs {

// `frames` of `view` timed in `world` with `hand` in hand (null: none), as metrics and notes named
// by `id`.
inline void time_view(ge::lab::Lab& lab, ge::gpu::Device& device, client::WorldDraw& world,
                      const ge::gpu::Target& out, const ge::render::FrameView& view,
                      const client::FxFrame& fx, const view::HandFrame* hand, int frames,
                      const std::string& id) {
  constexpr int kWarm = 20;
  constexpr double kStep = 1.0 / 60;
  client::PassTimes times;
  for (int f = 0; f < kWarm + frames; ++f) {
    ge::render::FrameView on = view;
    on.time_s = view.time_s + f * kStep;
    client::draw_world(device, world, on, fx, hand, kStep, {}, out.view);
    if (f >= kWarm) client::record_span(world, times);
    const wgpu::Future done = device.queue.OnSubmittedWorkDone(
        wgpu::CallbackMode::WaitAnyOnly, [](wgpu::QueueWorkDoneStatus, wgpu::StringView) {});
    ge::gpu::wait(device, done);
  }
  lab.note(id + ": " + client::span_report(times));
  for (const std::string& line : client::pass_report(times, times.span_ms.size())) lab.note(line);
  if (times.span_ms.empty()) return;
  lab.metric("gpu.span." + id, client::median_of(times.span_ms), "ms", ge::lab::Det::measured);
  lab.metric("gpu.span-most." + id, std::ranges::max(times.span_ms), "ms", ge::lab::Det::measured);
}

}  // namespace shooters_edge::labs
