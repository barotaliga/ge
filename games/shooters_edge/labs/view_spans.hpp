// ONE VIEW TIMED for the labs: what a spot a player reports costs the GPU, with no demo that
// passes it. The view is drawn over and over as the window would, its clock running, one frame in
// flight; the first frames (the histories filling, the pipelines first used) are left out. The
// answer is `se-timedemo`'s: the span's median, then each pass, the dearest first.
//
// ge:summary Labs' helper: the GPU span and the passes of one staged view, drawn many times
// ge:keywords lab view spans gpu-span pass-times slow-spot price staged-view time_view
// ge:skill perf labs
#pragma once

#include <string>

#include "gpu/target.hpp"
#include "lab/lab.hpp"
#include "shooters_edge/client/timedemo.hpp"
#include "shooters_edge/client/world_draw.hpp"
#include "shooters_edge/client/world_fx.hpp"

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
  wgpu::Future in_flight{};
  for (int f = 0; f < kWarm + frames; ++f) {
    ge::render::FrameView on = view;
    on.time_s = view.time_s + f * kStep;
    client::draw_world(device, world, on, fx, hand, kStep, {}, out.view);
    if (f >= kWarm) client::record_span(world, times);
    const wgpu::Future done = device.queue.OnSubmittedWorkDone(
        wgpu::CallbackMode::WaitAnyOnly, [](wgpu::QueueWorkDoneStatus, wgpu::StringView) {});
    if (in_flight.id != 0) ge::gpu::wait(device, in_flight);
    in_flight = done;
  }
  if (in_flight.id != 0) ge::gpu::wait(device, in_flight);
  lab.note(id + ": " + client::span_report(times));
  for (const std::string& line : client::pass_report(times, times.span_ms.size())) lab.note(line);
  if (!times.span_ms.empty())
    lab.metric("gpu.span." + id, client::median_of(times.span_ms), "ms", ge::lab::Det::measured);
}

}  // namespace shooters_edge::labs
