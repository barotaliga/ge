// The window's frame generation (window_frame_gen.hpp).
//
// ge:summary The window's frame generation: opened at start, a frame's target, pack, show, present
// ge:keywords vid_framegen frame-generation open_frame_gen frame_gen_show frame_gen_second
// ge:skill render shooter
#include "shooters_edge/client/window_frame_gen.hpp"

#include <algorithm>
#include <chrono>
#include <string>
#include <thread>
#include <utility>

#include "core/output.hpp"

namespace shooters_edge::client {

namespace {

namespace out = ge::core::output;
namespace gr = ge::render;

constexpr double kFarM = 10000;            // the interpolator's far plane (the depth's is infinite)
constexpr double kSecondMostS = 0.025;     // the longest wait before the drawn frame's present
constexpr double kIntervalMostS = 0.1;     // a longer gap is a hitch, not the frame rate
constexpr double kIntervalFollow = 0.125;  // how fast the smoothed interval follows

void say_once(WindowFrameGen& g, const std::string& why) {
  if (std::exchange(g.said, true)) return;
  out::warn("shooters_edge: frame generation made no frame (" + why +
            "), so the drawn frames are shown alone; vid_framegen 0 turns it off; skill: render.");
}

}  // namespace

std::unique_ptr<WindowFrameGen> open_frame_gen(ge::gpu::Device& device, bool on, bool classic,
                                               bool side_present, bool hdr,
                                               wgpu::TextureFormat surface_format) {
  if (!on) return nullptr;
  std::string why;
  if (classic) {
    why = "classic mode (vid_classic 1) shows the frames as drawn";
  } else if (hdr) {
    why = "the interpolator makes 8-bit frames and vid_hdr shows 16-bit ones";
  } else if (side_present) {
    why = "vid_sidepresent shows the frames through the Vulkan swap chain";
  } else {
    auto g = std::make_unique<WindowFrameGen>();
    if (gr::create_frame_gen(device, g->pipelines, surface_format, g->fg, &why) &&
        g->pipelines.finish(device)) {
      g->want = true;
      out::info("shooters_edge: frame generation on (MetalFX's frame interpolator)");
      return g;
    }
    if (why.empty()) why = "its passes did not compile";
  }
  out::info("shooters_edge: vid_framegen 1, but frames are shown as drawn (" + why + ")");
  return nullptr;
}

wgpu::TextureFormat world_format(const WindowFrameGen* fg, wgpu::TextureFormat surface) {
  return fg != nullptr ? wgpu::TextureFormat::RGBA8Unorm : surface;
}

const wgpu::TextureView& frame_gen_target(ge::gpu::Device& device, WindowFrameGen& g,
                                          const gr::FrameTargets& targets, uint32_t width,
                                          uint32_t height) {
  if (std::exchange(g.pending, false)) gr::advance_frame_gen(g.fg);  // a second present missed
  g.packed = false;
  g.on_plain = false;
  if (targets.depth_view && targets.motion_view) {
    if (g.tried_w != width || g.tried_h != height) {
      g.tried_w = width;
      g.tried_h = height;
      gr::FrameTargets sized = targets;  // the shared images at the window's size
      sized.width = width;
      sized.height = height;
      std::string why;
      g.images = gr::create_frame_gen_targets(device, g.fg, sized, &why);
      if (!g.images) say_once(g, why);
      g.bound = targets.depth_view.Get();
    } else if (g.bound != targets.depth_view.Get()) {  // another world, or its targets made again
      gr::bind_frame_gen_targets(device, g.fg, targets);
      gr::reset_frame_gen(g.fg);
      g.bound = targets.depth_view.Get();
    }
    if (g.images) return gr::frame_gen_target(g.fg);
  }
  if (g.plain.width != width || g.plain.height != height)
    g.plain = ge::gpu::create_target(device, "frame generation's plain frame", width, height);
  g.on_plain = true;
  return g.plain.view;
}

void frame_gen_pack(ge::gpu::Device& device, WindowFrameGen& g, const gr::FrameTargets& targets,
                    gr::FrameRecorder& rec, wgpu::CommandEncoder& encoder) {
  (void)device;
  if (g.on_plain || !g.images || targets.width != g.fg.width || targets.height != g.fg.height ||
      targets.depth_view.Get() != g.bound)
    return;
  gr::encode_frame_gen_inputs(g.fg, g.pipelines, rec, encoder);
  g.packed = true;
}

void frame_gen_show(ge::gpu::Device& device, WindowFrameGen& g, const gr::FrameView& view,
                    const wgpu::TextureView& target) {
  const auto now = static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(
                                             std::chrono::steady_clock::now().time_since_epoch())
                                             .count());
  if (g.shown_ns != 0) {
    const double gap = static_cast<double>(now - g.shown_ns) * 1e-9;
    if (gap > 0 && gap < kIntervalMostS) g.interval_s += (gap - g.interval_s) * kIntervalFollow;
  }
  g.shown_ns = now;
  bool made = false;
  if (!g.on_plain && g.packed && g.allowed && g.want) {
    gr::FrameGenView fv;
    fv.delta_time = static_cast<float>(g.interval_s);
    fv.near_plane = static_cast<float>(view.near_m);
    fv.far_plane = static_cast<float>(kFarM);
    fv.fov_y_degrees = static_cast<float>(view.fov_y * 57.29577951308232);
    fv.aspect = static_cast<float>(g.fg.width) / static_cast<float>(std::max(1u, g.fg.height));
    std::string why;
    made = gr::run_frame_gen(device, g.fg, fv, &why);
    if (!made && !why.empty()) say_once(g, why);
  } else if (!g.on_plain) {
    gr::reset_frame_gen(g.fg);  // the next made frame starts from a drawn one shown alone
  }
  if (!target) {  // no image to show in: the frame is kept for the next one alone
    gr::reset_frame_gen(g.fg);
    if (!g.on_plain) gr::advance_frame_gen(g.fg);
    return;
  }
  const wgpu::TextureView& source =
      g.on_plain ? g.plain.view : (made ? gr::frame_gen_made(g.fg) : gr::frame_gen_drawn(g.fg));
  wgpu::CommandEncoder e = device.device.CreateCommandEncoder();
  gr::encode_frame_gen_show(device, g.fg, g.pipelines, e, source, target);
  const wgpu::CommandBuffer c = e.Finish();
  device.queue.Submit(1, &c);
  g.pending = made;
  if (!made && !g.on_plain) gr::advance_frame_gen(g.fg);
}

void frame_gen_second(ge::gpu::Device& device, WindowFrameGen& g,
                      const std::function<wgpu::TextureView()>& acquire,
                      const std::function<void()>& present) {
  if (!std::exchange(g.pending, false)) return;
  const double wait = std::min(g.interval_s * 0.5, kSecondMostS);
  std::this_thread::sleep_for(std::chrono::duration<double>(wait));
  if (const wgpu::TextureView target = acquire()) {
    wgpu::CommandEncoder e = device.device.CreateCommandEncoder();
    gr::encode_frame_gen_show(device, g.fg, g.pipelines, e, gr::frame_gen_drawn(g.fg), target);
    const wgpu::CommandBuffer c = e.Finish();
    device.queue.Submit(1, &c);
    present();
  }
  gr::advance_frame_gen(g.fg);
}

}  // namespace shooters_edge::client
