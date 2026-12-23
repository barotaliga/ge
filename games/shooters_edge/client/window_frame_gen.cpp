// The window's frame generation (window_frame_gen.hpp).
//
// ge:summary The window's frame generation: opened at start, a frame's target, pack, show, present
// ge:keywords vid_framegen frame-generation open_frame_gen frame_gen_show frame_gen_stand_in
// ge:skill render shooter
#include "shooters_edge/client/window_frame_gen.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <limits>
#include <string>
#include <utility>

#include "core/output.hpp"
#include "prof/zones.hpp"

namespace shooters_edge::client {

namespace {

namespace out = ge::core::output;
namespace gr = ge::render;

constexpr double kFarM = 10000;            // the interpolator's far plane (the depth's is infinite)
constexpr double kIntervalMostS = 0.1;     // a longer gap is a hitch, not the frame rate
constexpr double kIntervalFollow = 0.125;  // how fast the smoothed interval follows
constexpr double kSlowerThanRefresh = 1.25;    // made frames must show this many times the frames
constexpr uint64_t kRetestNs = 5'000'000'000;  // made frames this long, then the rate learnt again
constexpr int kRetestFrames = 16;              // frames shown alone to learn it

void say_once(WindowFrameGen& g, const std::string& why) {
  if (std::exchange(g.said, true)) return;
  out::warn("shooters_edge: frame generation made no frame (" + why +
            "), so the drawn frames are shown alone; vid_framegen 0 turns it off; skill: render.");
}

}  // namespace

std::unique_ptr<WindowFrameGen> open_frame_gen(ge::gpu::Device& device, int maker, bool classic,
                                               bool side_present, bool hdr,
                                               wgpu::TextureFormat surface_format) {
  if (maker <= 0) return nullptr;
  // What keeps the frames as drawn before the side device is asked, first match wins.
  const std::pair<bool, const char*> held[] = {
      {classic, "classic mode (vid_classic 1) shows the frames as drawn"},
      {hdr, "the interpolator makes 8-bit frames and vid_hdr shows 16-bit ones"},
      {side_present, "vid_sidepresent shows the frames through the Vulkan swap chain"},
  };
  std::string why;
  for (const auto& [when, words] : held)
    if (when && why.empty()) why = words;
  std::unique_ptr<WindowFrameGen> g;
  if (why.empty()) {
    g = std::make_unique<WindowFrameGen>();
    const bool made = gr::create_frame_gen(device, g->pipelines, surface_format, g->fg, &why,
                                           {.own = maker == 2});
    if (made && g->pipelines.finish(device)) {
      g->want = true;
      out::info("shooters_edge: frame generation on (" + std::string(gr::frame_gen_maker(g->fg)) +
                ")");
      return g;
    }
    if (why.empty()) why = "its passes did not compile";
  }
  out::info("shooters_edge: vid_framegen " + std::to_string(maker) +
            ", but frames are shown as drawn (" + why + ")");
  return nullptr;
}

wgpu::TextureFormat world_format(const WindowFrameGen* fg, wgpu::TextureFormat surface) {
  return fg != nullptr ? wgpu::TextureFormat::RGBA8Unorm : surface;
}

const wgpu::TextureView& frame_gen_target(ge::gpu::Device& device, WindowFrameGen& g,
                                          const gr::FrameTargets& targets, uint32_t width,
                                          uint32_t height) {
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

bool frame_gen_pays(double alone_s, double side_s, double refresh_hz) {
  if (alone_s <= 0) return false;
  const double cap = refresh_hz > 0 ? refresh_hz : std::numeric_limits<double>::infinity();
  const double alone = std::min(1 / alone_s, cap);
  const double with = std::min(2 / (alone_s + std::max(0.0, side_s)), cap);
  return with > kSlowerThanRefresh * alone;
}

bool frame_gen_worth(WindowFrameGen& g, double gap_s, uint64_t now_ns) {
  if (g.refresh_hz <= 0) return true;  // no refresh known: always worth it
  // The drawn rate is learnt from frames shown alone only: with made frames between, the drawn
  // frames come slower and would say it is always worth it.
  if (!g.made_last && gap_s > 0 && gap_s < kIntervalMostS)
    g.alone_s = g.alone_s == 0 ? gap_s : g.alone_s + ((gap_s - g.alone_s) * kIntervalFollow);
  if (g.retest > 0) {  // a short run of frames shown alone to learn the rate again
    --g.retest;
    return false;
  }
  if (g.made_last && now_ns - g.decided_ns > kRetestNs) {
    g.decided_ns = now_ns;
    g.retest = kRetestFrames;
    return false;
  }
  const double side_ms = std::isnan(g.fg.side_gpu_ms) ? 0 : g.fg.side_gpu_ms;
  const bool worth = frame_gen_pays(g.alone_s, side_ms * 1e-3, g.refresh_hz);
  if (worth && !g.made_last) g.decided_ns = now_ns;
  return worth;
}

wgpu::TextureView frame_gen_stand_in(ge::gpu::Device& device, WindowFrameGen& g, uint32_t width,
                                     uint32_t height, wgpu::TextureFormat format) {
  g.late = false;
  if (!g.want || !g.allowed || !g.acquire || !g.present || width == 0 || height == 0) return {};
  if (g.stand.width != width || g.stand.height != height || g.stand.format != format)
    g.stand = ge::gpu::create_target(device, "frame generation's stand-in", width, height, format);
  g.late = true;
  return g.stand.view;
}

namespace {

void show_in(ge::gpu::Device& device, WindowFrameGen& g, const wgpu::TextureView& source,
             const wgpu::TextureView& target) {
  wgpu::CommandEncoder e = device.device.CreateCommandEncoder();
  gr::encode_frame_gen_show(device, g.fg, g.pipelines, e, source, target);
  const wgpu::CommandBuffer c = e.Finish();
  device.queue.Submit(1, &c);
}

}  // namespace

void frame_gen_show(ge::gpu::Device& device, WindowFrameGen& g, const gr::FrameView& view,
                    const wgpu::TextureView& target) {
  const auto now = static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(
                                             std::chrono::steady_clock::now().time_since_epoch())
                                             .count());
  double gap = 0;
  if (g.shown_ns != 0) {
    gap = static_cast<double>(now - g.shown_ns) * 1e-9;
    if (gap > 0 && gap < kIntervalMostS) g.interval_s += (gap - g.interval_s) * kIntervalFollow;
  }
  g.shown_ns = now;
  const bool late = std::exchange(g.late, false) && target && target.Get() == g.stand.view.Get();
  bool made = false;
  const bool may = late && !g.on_plain && g.packed && g.allowed && g.want;
  if (may && frame_gen_worth(g, gap, now)) {
    gr::FrameGenView fv;
    fv.delta_time = static_cast<float>(g.interval_s);
    fv.near_plane = static_cast<float>(view.near_m);
    fv.far_plane = static_cast<float>(kFarM);
    fv.fov_y_degrees = static_cast<float>(view.fov_y * 57.29577951308232);
    fv.aspect = static_cast<float>(g.fg.width) / static_cast<float>(std::max(1u, g.fg.height));
    std::string why;
    GE_ZONE("framegen.make");  // the images handed to the maker and back, the frame made
    made = gr::run_frame_gen(device, g.fg, fv, &why);
    if (!made && !why.empty()) say_once(g, why);
  } else if (!g.on_plain) {
    gr::reset_frame_gen(g.fg);  // the next made frame starts from a drawn one shown alone
  }
  g.made_last = made;
  const wgpu::TextureView& drawn = g.on_plain ? g.plain.view : gr::frame_gen_drawn(g.fg);
  g.stand_shown = late;
  if (!late) {
    if (target) {
      GE_ZONE("framegen.show");
      show_in(device, g, drawn, target);
    } else {  // no image to show in: the frame is kept for the next one alone
      gr::reset_frame_gen(g.fg);
    }
  } else {
    // The images asked for only now, the scene already submitted: the made frame, then the drawn.
    GE_ZONE("framegen.show");
    if (made) {
      if (const wgpu::TextureView image = g.acquire(true)) {
        show_in(device, g, gr::frame_gen_made(g.fg), image);
        g.present();
      }
    }
    if (const wgpu::TextureView image = g.acquire(!made)) {
      show_in(device, g, drawn, image);
      g.present();
    }
    show_in(device, g, drawn, g.stand.view);  // kept for a screenshot of this frame
    g.shown_inside = true;
  }
  if (!g.on_plain) gr::advance_frame_gen(g.fg);
}

bool frame_gen_presented(WindowFrameGen* g) {
  return g != nullptr && std::exchange(g->shown_inside, false);
}

ge::gpu::Target shown_target(const WindowFrameGen* g, const ge::gpu::Surface& surface) {
  if (g != nullptr && g->stand_shown && g->stand.texture) return g->stand;
  return surface.frame_target();
}

}  // namespace shooters_edge::client
